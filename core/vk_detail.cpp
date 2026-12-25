// vk_detail.cpp - scanned and computed surface patterns and their texture coordinates.
#include "vk_detail.h"
#include "vk_format.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "../third_party/stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace vg {
namespace {
const float kPi = 3.14159265358979f;
const int kSize = 512;
bool has(const std::string& s, const char* p) { return s.find(p) != std::string::npos; }

uint32_t hash(int x, int y, int s) { uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(s) * 2147483647u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
float rnd(int x, int y, int s) { return float(hash(x, y, s) & 0xffffff) / 16777215.f; }
int wrap(int a, int n) { a %= n; return a < 0 ? a + n : a; }
float smooth(float a, float b, float x) { float t = std::min(1.f, std::max(0.f, (x - a) / (b - a))); return t * t * (3 - 2 * t); }
// value noise and cell noise on an n x m lattice that repeats
float noise(float u, float v, int n, int m, int s) {
    float x = u * n, y = v * m; int i = int(std::floor(x)), j = int(std::floor(y)); float a = x - i, b = y - j; a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b);
    auto r = [&](int p, int q) { return rnd(wrap(p, n), wrap(q, m), s); };
    return (r(i, j) * (1 - a) + r(i + 1, j) * a) * (1 - b) + (r(i, j + 1) * (1 - a) + r(i + 1, j + 1) * a) * b;
}
void cells(float u, float v, int n, int s, float* f1, float* f2) {
    float x = u * n, y = v * n; int i = int(std::floor(x)), j = int(std::floor(y)); float a = 9, b = 9;
    for (int q = -1; q <= 1; ++q) for (int p = -1; p <= 1; ++p) {
        int ci = wrap(i + p, n), cj = wrap(j + q, n);
        float dx = i + p + 0.15f + 0.7f * rnd(ci, cj, s) - x, dy = j + q + 0.15f + 0.7f * rnd(ci, cj, s + 1) - y, d = std::sqrt(dx * dx + dy * dy);
        if (d < a) { b = a; a = d; } else if (d < b) b = d;
    }
    *f1 = a; *f2 = b;
}

// height in millimetres, roughness factor and occlusion of one texel
struct H { float h, r, o; };
H sample(int kind, float u, float v) {
    switch (kind) {
    case DK_LEATHER: {   // pebbles with soft valleys, a second finer set, a few pores
        float w = 0.012f * (noise(u, v, 9, 9, 5) - 0.5f), a, b, c, d;
        cells(u + w, v - w, 34, 11, &a, &b); cells(u, v, 71, 17, &c, &d);
        float peb = smooth(0.f, 0.34f, b - a), fine = smooth(0.f, 0.4f, d - c), pore = smooth(0.10f, 0.f, c) * (rnd(int(u * 71), int(v * 71), 3) > 0.7f ? 1.f : 0.f);
        return {0.075f * peb + 0.018f * fine - 0.03f * pore + 0.03f * noise(u, v, 6, 6, 2), 1.f - 0.16f * peb, 0.74f + 0.26f * peb};
    }
    case DK_CLOTH: {     // suede: short fibres combed in patches
        float n = noise(u, v, 128, 128, 21), m = noise(u, v, 256, 200, 22), p = noise(u, v, 7, 7, 23);
        return {0.05f * n + 0.05f * m + 0.02f * p, 0.90f + 0.10f * p, 0.82f + 0.18f * n};
    }
    case DK_CARPET: {    // loops standing close together
        float a, b; cells(u, v, 58, 31, &a, &b);
        float loop = std::sqrt(std::max(0.f, 1.f - std::min(1.f, a * 1.5f) * std::min(1.f, a * 1.5f))), f = noise(u, v, 230, 230, 33);
        return {0.42f * loop + 0.10f * f, 1.f, 0.45f + 0.55f * loop};
    }
    case DK_SOFT: {      // moulded dash skin: fine even grain
        float a, b; cells(u, v, 60, 41, &a, &b); float g = smooth(0.f, 0.3f, b - a);
        return {0.045f * g + 0.012f * noise(u, v, 12, 12, 43), 1.f - 0.10f * g, 0.86f + 0.14f * g};
    }
    case DK_TYRE: {      // v 0..0.5 sidewall from the bead outwards, 0.5..1 tread from edge to edge
        if (v < 0.5f) {
            float s = v * 2, h = 0, o = 1, r = 1;
            h += 0.7f * smooth(0.10f, 0.12f, s) * smooth(0.17f, 0.15f, s);                                  // rim protector
            for (float c : {0.24f, 0.27f, 0.80f}) h += 0.35f * smooth(0.006f, 0.002f, std::fabs(s - c));    // moulding rings
            float band = smooth(0.32f, 0.33f, s) * smooth(0.74f, 0.73f, s);                                 // fine radial serration
            h += band * 0.16f * (0.5f + 0.5f * std::sin(2 * kPi * u * 72));
            r -= 0.12f * band;
            float blk = smooth(0.86f, 0.90f, s) * (0.5f + 0.5f * std::sin(2 * kPi * u * 6) > 0.18f ? 1.f : 0.f);   // shoulder blocks
            h += 1.2f * blk; o -= 0.25f * smooth(0.86f, 0.90f, s) * (1 - blk);
            return {h + 0.02f * noise(u, v, 90, 90, 51), r, o};
        }
        float t = (v - 0.5f) * 2, g = 0;
        for (float c : {0.22f, 0.41f, 0.59f, 0.78f}) g = std::max(g, smooth(0.030f, 0.018f, std::fabs(t - c)));   // four long grooves
        float side = std::fabs(t - 0.5f) * 2, skew = 0.35f * (t - 0.5f);
        float ph = u * 6 + skew * (t < 0.5f ? 1.f : -1.f) * 2, sip = std::fabs(ph - std::floor(ph) - 0.5f);
        float sh = smooth(0.66f, 0.70f, side);
        g = std::max(g, smooth(0.060f, 0.035f, sip) * sh);                                                         // shoulder slots
        float p2 = u * 12 - skew * 3, s2 = std::fabs(p2 - std::floor(p2) - 0.5f);
        g = std::max(g, 0.45f * smooth(0.045f, 0.02f, s2) * (1 - sh));                                             // sipes
        return {-3.2f * g + 0.03f * noise(u, v, 120, 120, 53), 1.f, 1.f - 0.72f * g};
    }
    case DK_DISC: {      // v over the radius: turning marks and three staggered rows of drilled holes
        float ring = noise(0.5f, v, 1, 256, 61) * 0.6f + noise(0.5f, v, 1, 97, 62) * 0.4f, hole = 0;
        const float rows[3] = {0.58f, 0.72f, 0.86f};
        for (int k = 0; k < 3; ++k) {
            float du = u - (0.2f + 0.3f * k); du -= std::floor(du + 0.5f);
            float dx = du * 0.105f, dy = (v - rows[k]) * 0.115f, d = std::sqrt(dx * dx + dy * dy);   // about metres on a common disc
            hole = std::max(hole, smooth(0.0040f, 0.0030f, d));
        }
        return {0.014f * ring - 1.2f * hole, 0.80f + 0.20f * ring, 1.f - 0.93f * hole};
    }
    case DK_CARBON: {    // 2x2 twill: four tows a repeat each way, each tow over two and under two, shifted one a row
        const int nt = 4; const float x = u * nt, y = v * nt; const int i = int(std::floor(x)), j = int(std::floor(y));
        const float a = x - i, b = y - j;
        const bool warp = wrap(i - j, nt) < 2;           // the tow on top here runs along v (warp) or along u (weft)
        const float across = warp ? a : b, along = warp ? b : a;
        const float bulge = std::sin(kPi * across);       // round over its width, a little lower where it dives under
        const float dive = 0.75f + 0.25f * std::sin(kPi * along);
        const int fib = warp ? int(a * 40) : int(b * 40); // the filaments: fine ridges along the tow
        const float fil = 0.5f + 0.5f * std::sin(2 * kPi * (warp ? a : b) * 22) + 0.15f * (rnd(fib, warp ? i : j, 71) - 0.5f);
        const float gapEdge = smooth(0.0f, 0.10f, across) * smooth(1.0f, 0.90f, across);
        // light runs along the filaments: the two directions glint at different angles, which is what reads as the weave
        return {0.020f * bulge * dive + 0.0025f * fil, warp ? 0.55f : 1.60f, (warp ? 1.0f : 0.80f) * (0.70f + 0.30f * gapEdge)};
    }
    default: return {0, 1, 1};
    }
}

DetailTexture make(int kind) {
    DetailTexture t; t.size = kSize;
    const int n = kSize;
    std::vector<H> h(size_t(n) * n);
    for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) h[size_t(j) * n + i] = sample(kind, (i + 0.5f) / n, (j + 0.5f) / n);
    // millimetres per texel along u and v
    float mu = 1000.f * detailTile(kind) / n, mv = mu;
    if (kind == DK_TYRE) { mu = 1000.f * 2.1f / detailTurns(kind) / n; mv = 0.6f; }
    if (kind == DK_DISC) { mu = 1000.f * 0.9f / detailTurns(kind) / n; mv = 0.23f; }
    const bool round = detailTurns(kind) > 0;
    t.px.resize(size_t(n) * n * 4);
    for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
        auto at = [&](int a, int b) { return h[size_t(round ? std::min(n - 1, std::max(0, b)) : wrap(b, n)) * n + wrap(a, n)].h; };
        float dx = (at(i + 1, j) - at(i - 1, j)) / (2 * mu), dy = (at(i, j + 1) - at(i, j - 1)) / (2 * mv);
        float l = 1.f / std::sqrt(dx * dx + dy * dy + 1);
        const H& c = h[size_t(j) * n + i];
        uint8_t* q = &t.px[(size_t(j) * n + i) * 4];
        auto u8 = [](float x) { return uint8_t(std::lround(255.f * std::min(1.f, std::max(0.f, x)))); };
        q[0] = u8(0.5f - 0.5f * dx * l); q[1] = u8(0.5f - 0.5f * dy * l); q[2] = u8(c.r); q[3] = u8(c.o);
    }
    return t;
}

// ---------------------------------------------------------------- scans
struct Scan { std::string name; bool wood = false; int size = 0; float metres = 1; std::vector<uint8_t> a, b; };
// Which scan a kind wears: metres per repeat (a piece of furniture leather has a coarser grain than a car seat's, so some are laid on smaller
// than life), strength of the relief and of the tone.
struct Wear { int kind; const char* scan; float tile, relief, tone; int without; };      // without: the kind that stands in while there are no scans
const Wear kWear[] = {
    {DK_LEATHER, "leather_red_02",        0.300f, 0.80f, 0.30f, DK_LEATHER},
    {DK_NAPPA,   "leather_white",         0.200f, 1.60f, 1.00f, DK_LEATHER},
    {DK_AGED,    "fabric_leather_02",     0.380f, 0.90f, 0.70f, DK_LEATHER},
    {DK_SOFT,    "leather_red_02",        0.200f, 0.80f, 0.12f, DK_SOFT},
    {DK_PLASTIC, "leather_white",         0.110f, 1.80f, 0.50f, DK_NONE},
    {DK_CLOTH,   "scuba_suede",           0.220f, 1.10f, 1.30f, DK_CLOTH},
    {DK_KNIT,    "cotton_jersey",         0.264f, 1.40f, 1.50f, DK_CLOTH},
    {DK_WEAVE,   "poly_wool_herringbone", 0.230f, 1.10f, 1.20f, DK_CLOTH},
    {DK_BELT,    "poly_wool_herringbone", 0.120f, 1.00f, 0.60f, DK_NONE},
    {DK_CARPET,  "caban",                 0.160f, 1.50f, 1.20f, DK_CARPET},
    {DK_LOOP,    "dirty_carpet",          0.170f, 1.30f, 0.70f, DK_CARPET},
    {DK_WALNUT,  "smoked_walnut_veneer",  0.700f, 2.00f, 1.60f, DK_NONE},
    {DK_BURL,    "natural_walnut_veneer", 0.560f, 0.30f, 1.60f, DK_NONE},
};
const Wear* wear(int kind) { for (auto& w : kWear) if (w.kind == kind) return &w; return nullptr; }
std::mutex gScanLock;
std::vector<std::shared_ptr<const Scan>> gScans;
std::shared_ptr<const Scan> scanOf(const char* name) {
    std::lock_guard<std::mutex> l(gScanLock);
    for (auto& s : gScans) if (s->name == name) return s;
    return nullptr;
}
bool dress(const Wear& w, const Scan& s, DetailTexture& t) {
    int aw = 0, ah = 0, bw = 0, bh = 0, c = 0;
    using Img = std::unique_ptr<uint8_t, void (*)(void*)>;
    Img a(stbi_load_from_memory(s.a.data(), int(s.a.size()), &aw, &ah, &c, 3), stbi_image_free), b(stbi_load_from_memory(s.b.data(), int(s.b.size()), &bw, &bh, &c, 3), stbi_image_free);
    if (!a || !b || aw != ah || bw != bh || aw < 4 || bw < 4 || aw % bw) return false;
    auto u8 = [](float x) { return uint8_t(std::lround(255.f * std::min(1.f, std::max(0.f, x)))); };
    // slope -> slope * relief, by table over the coded normal
    t.size = aw; t.px.resize(size_t(aw) * size_t(aw) * 4);
    const int up = aw / bw;
    for (int j = 0; j < aw; ++j) for (int i = 0; i < aw; ++i) {
        const uint8_t* q = a.get() + 3 * (size_t(j) * size_t(aw) + size_t(i)); uint8_t* o = &t.px[4 * (size_t(j) * size_t(aw) + size_t(i))];
        const float x = q[0] / 127.5f - 1, y = q[1] / 127.5f - 1, z = std::sqrt(std::max(0.04f, 1 - x * x - y * y)), sx = x / z * w.relief, sy = -y / z * w.relief, l = 1 / std::sqrt(1 + sx * sx + sy * sy);
        o[0] = u8(0.5f + 0.5f * sx * l); o[1] = u8(0.5f + 0.5f * sy * l); o[2] = q[2];      // the picture's rows run down, v runs up them
        o[3] = 255;
        if (!s.wood) {
            const float fx = (i + 0.5f) / up - 0.5f, fy = (j + 0.5f) / up - 0.5f; const int ix = int(std::floor(fx)), iy = int(std::floor(fy)); const float ax = fx - ix, ay = fy - iy;
            auto g = [&](int p, int r) { return float(b.get()[3 * (size_t(wrap(iy + r, bw)) * size_t(bw) + size_t(wrap(ix + p, bw))) + 1]); };
            o[3] = uint8_t((g(0, 0) * (1 - ax) + g(1, 0) * ax) * (1 - ay) + (g(0, 1) * (1 - ax) + g(1, 1) * ax) * ay + 0.5f);
        }
    }
    uint8_t lut[256];
    for (int i = 0; i < 256; ++i) { const float f = 2 * (i / 255.f) * (i / 255.f); lut[i] = u8(std::sqrt(0.5f * std::max(0.02f, 1 + (f - 1) * w.tone))); }
    t.toneSize = bw; t.tone.resize(size_t(bw) * size_t(bw) * 4);
    for (size_t i = 0; i < size_t(bw) * size_t(bw); ++i) { const uint8_t* q = b.get() + 3 * i; uint8_t* o = &t.tone[4 * i]; for (int k = 0; k < 3; ++k) o[k] = lut[q[s.wood ? k : 0]]; o[3] = 255; }
    return true;
}
}  // namespace

void loadDetailScans(const uint8_t* d, size_t n) {
    if (n < 12 || std::memcmp(d + n - 12, "DOKU", 4) != 0) return;
    ByteReader tail(d, n); tail.i = n - 8;
    const uint32_t count = tail.u32(), at = tail.u32();
    if (at >= n - 12 || count > 64) return;
    ByteReader r(d, n - 12); r.i = at;
    std::vector<std::shared_ptr<const Scan>> L;
    for (uint32_t i = 0; i < count; ++i) {
        auto s = std::make_shared<Scan>(); s->name = r.str(); s->wood = r.u8() != 0; s->size = r.u16(); s->metres = r.f32();
        for (auto* v : {&s->a, &s->b}) { uint32_t len = 0; const uint8_t* p = r.bytes(len); if (!p) return; v->assign(p, p + len); }
        L.push_back(std::move(s));
    }
    std::lock_guard<std::mutex> l(gScanLock);
    if (gScans.empty()) gScans = std::move(L);      // every kit carries the same ones: textures already handed out stay valid
}
bool roadScan(RoadScan& r) {
    std::shared_ptr<const Scan> s; { std::lock_guard<std::mutex> l(gScanLock); for (auto& q : gScans) if (q->name.rfind("road:", 0) == 0) s = q; }
    float f[12]; if (!s || s->b.size() != sizeof f) return false;
    int c = 0; uint8_t* p = stbi_load_from_memory(s->a.data(), int(s->a.size()), &r.w, &r.h, &c, 3); if (!p) return false;
    r.px.assign(p, p + size_t(r.w) * size_t(r.h) * 3); stbi_image_free(p); r.eye = s->metres;
    std::memcpy(f, s->b.data(), sizeof f); for (int k = 0; k < 3; ++k) { r.sun[k] = f[k]; r.sunLight[k] = f[3 + k]; r.skyLight[k] = f[6 + k]; } r.turn = f[9]; r.flip = f[10];
    return true;
}
bool detailScanned(int kind) { const Wear* w = wear(kind); return w && scanOf(w->scan) != nullptr; }

int detailKind(const Material& m) {
    const std::string& n = m.name;
    if (has(n, "Tyre")) return DK_TYRE;
    if (has(n, "Brake_Disc")) return DK_DISC;
    if (has(n, "Alcantara")) return DK_CLOTH;
    if (has(n, "Headliner")) return has(n, "Suede") ? DK_CLOTH : DK_KNIT;
    if (m.role == R_LEATHER || has(n, "Leather")) return (m.flags & MF_AGED) ? DK_AGED : (m.flags & MF_NAPPA) || has(n, "Secondary") ? DK_NAPPA : DK_LEATHER;
    if (has(n, "Carpet")) return DK_CARPET;
    if (has(n, "Floor_Mat")) return DK_LOOP;
    if (has(n, "Dash_Soft")) return DK_SOFT;
    if (has(n, "Carbon")) return DK_CARBON;
    int k = DK_NONE;
    if (has(n, "Dash_Plastic") || has(n, "Trim_Plastic")) k = DK_PLASTIC;
    else if (has(n, "Dash_Webbing")) k = DK_BELT;
    else if (has(n, "Trim_Walnut")) k = DK_WALNUT;
    else if (has(n, "Trim_Burl")) k = DK_BURL;
    else if (has(n, "Trim_Weave")) k = DK_WEAVE;
    return k && !detailScanned(k) && wear(k)->without == DK_NONE ? int(DK_NONE) : k;
}
float detailTile(int k) {
    const Wear* w = wear(k);
    if (w && scanOf(w->scan)) return w->tile;
    if (w) k = w->without;
    return k == DK_LEATHER ? 0.085f : k == DK_CLOTH ? 0.09f : k == DK_CARPET ? 0.11f : k == DK_SOFT ? 0.07f : k == DK_CARBON ? 0.0110f : 1.f;
}
int detailTurns(int k) { return k == DK_TYRE ? 10 : k == DK_DISC ? 9 : 0; }
const DetailTexture& detailTexture(int kind) {
    static DetailTexture t[DK_COUNT]; static std::once_flag f[DK_COUNT];
    kind = std::max(0, std::min(DK_COUNT - 1, kind));
    std::call_once(f[kind], [&] {
        const Wear* w = wear(kind); std::shared_ptr<const Scan> s = w ? scanOf(w->scan) : nullptr;
        if (!s || !dress(*w, *s, t[kind])) t[kind] = make(w ? w->without : kind);
        double sum = 0; const auto& px = t[kind].px;
        for (size_t i = 0; i < px.size(); i += 4) { const float x = px[i] / 127.5f - 1, y = px[i + 1] / 127.5f - 1, r = x * x + y * y; sum += r / std::max(0.05f, 1 - r); }
        t[kind].slope2 = float(sum / std::max<size_t>(1, px.size() / 4));
    });
    return t[kind];
}

void detailSection(const Part& p, const Submesh& s, float out[4]) {
    out[0] = 1e9f; out[1] = 0; out[2] = 1e9f; out[3] = -1e9f;
    for (uint32_t i = 0; i < s.indexCount; ++i) {
        const float* q = p.verts[p.indices[s.firstIndex + i]].pos; float r = std::hypot(q[1], q[2]);
        out[0] = std::min(out[0], r); out[1] = std::max(out[1], r); out[2] = std::min(out[2], q[0]); out[3] = std::max(out[3], q[0]);
    }
}

void applyDetailUVs(VehicleMesh& m) {
    auto work = [&](Part& p) {
        std::map<std::pair<uint32_t, int>, uint32_t> split;
        std::vector<char> used(p.verts.size(), 0);
        for (auto& v : p.verts) v.uv[0] = v.uv[1] = 0;
        auto vertex = [&](uint32_t i, int key, float u, float v) {
            auto it = split.find({i, key});
            if (it != split.end()) return it->second;
            uint32_t id = i;
            if (used[i]) { id = uint32_t(p.verts.size()); Vertex c = p.verts[i]; p.verts.push_back(c); if (!p.restPos.empty()) for (size_t k = 0; k < 3; ++k) p.restPos.push_back(p.restPos[3 * size_t(i) + k]); }
            else used[i] = 1;
            p.verts[id].uv[0] = u; p.verts[id].uv[1] = v;
            return split[{i, key}] = id;
        };
        for (auto& s : p.submeshes) {
            int k = detailKind(m.materials[size_t(s.material)]), turns = detailTurns(k);
            float sec[4], tile = detailTile(k);
            if (turns) detailSection(p, s, sec);
            for (uint32_t t = s.firstIndex; t + 2 < s.firstIndex + s.indexCount; t += 3) {
                uint32_t* id = &p.indices[t];
                float P[3][3], n[3] = {0, 0, 0};
                for (int c = 0; c < 3; ++c) { std::memcpy(P[c], p.verts[id[c]].pos, 12); for (int q = 0; q < 3; ++q) n[q] += p.verts[id[c]].nrm[q]; }
                if (k == DK_NONE) { for (int c = 0; c < 3; ++c) id[c] = vertex(id[c], 0, 0, 0); continue; }
                float ax = std::fabs(n[0]), ay = std::fabs(n[1]), az = std::fabs(n[2]);
                if (!turns) {
                    int a = ax >= ay && ax >= az ? 0 : ay >= az ? 1 : 2, iu = a == 0 ? 2 : 0, iv = a == 1 ? 2 : 1;
                    for (int c = 0; c < 3; ++c) id[c] = vertex(id[c], 1 + a, P[c][iu] / tile, P[c][iv] / tile);
                    continue;
                }
                float r = (std::hypot(P[0][1], P[0][2]) + std::hypot(P[1][1], P[1][2]) + std::hypot(P[2][1], P[2][2])) / 3;
                bool tread = k == DK_TYRE && r > sec[0] + 0.85f * (sec[1] - sec[0]) && ax < 0.75f * std::sqrt(ax * ax + ay * ay + az * az);
                float a0 = std::atan2(P[0][2], P[0][1]);
                for (int c = 0; c < 3; ++c) {
                    float a = std::atan2(P[c][2], P[c][1]), w = 0;
                    if (a - a0 > kPi) w = -1; else if (a - a0 < -kPi) w = 1;
                    float rr = std::hypot(P[c][1], P[c][2]), v = (rr - sec[0]) / std::max(1e-4f, sec[1] - sec[0]);
                    if (k == DK_TYRE) v = tread ? 0.5f + 0.5f * std::min(0.999f, std::max(0.001f, (P[c][0] - sec[2]) / (sec[3] - sec[2]))) : 0.5f * std::min(0.999f, v);
                    id[c] = vertex(id[c], 10 + int(tread) + 2 * int(w + 1), (a / (2 * kPi) + w) * turns, v);
                }
            }
        }
    };
    for (auto* l : {&m.parts, &m.wheel, &m.wheelRear}) for (auto& p : *l) work(p);
}

}  // namespace vg
