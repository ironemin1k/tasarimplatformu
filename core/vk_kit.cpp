// vk_kit.cpp - .vkit v1..v3 reader, self-adjusting automotive proportion solver,
// conformal C1 fascia bay mapper, and vehicle assembly
#include "vk_levriero.h"
#include "vk_hand.h"
#include "vk_spoiler.h"
#include "vk_taillamp.h"
#include "vk_mirror.h"
#include "vk_wheel.h"
#include "vk_trim.h"
#include "vk_bodymesh.h"
#include "vk_lampfit.h"
#include "vk_fascia.h"
#include "vehgen.h"
#include "vk_format.h"
#include "vk_shape.h"
#include "vk_chassis.h"
#include "vk_kit_internal.h"
#include "vk_detail.h"
#include "vk_drawing.h"
#include "vk_pages.h"
#include "vk_extras.h"
#include "../third_party/meshoptimizer/meshoptimizer.h"
#include <future>
#include <atomic>
#include <chrono>
#include <memory>
#include <list>
#include <mutex>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <unordered_map>

namespace vg {

static bool readMesh(ByteReader& r, KMesh& m) {
    m.nv = r.u32();
    for (float& f : m.qmin) f = r.f32();
    for (float& f : m.qext) f = r.f32();
    m.vb = r.bytes(m.vbLen);
    int nl = r.u8();
    for (int l = 0; l < nl && !r.bad; ++l) {
        KMesh::Lod L;
        L.ic = r.u32();
        int ns = r.u16();
        for (int s = 0; s < ns; ++s) { Submesh sm; sm.material = r.u16(); sm.firstIndex = r.u32(); sm.indexCount = r.u32(); L.subs.push_back(sm); }
        L.ib = r.bytes(L.ibLen);
        m.lods.push_back(L);
    }
    return !r.bad;
}
static bool readPart(ByteReader& r, KPart& p) {
    p.name = r.str(); p.kind = r.u8(); p.category = r.u8();
    for (float& f : p.pivot) f = r.f32();
    for (float& f : p.axis) f = r.f32();
    p.openAngle = r.f32();
    return readMesh(r, p.mesh);
}

std::shared_ptr<Kit> loadKit(const uint8_t* d, size_t n, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return std::shared_ptr<Kit>(); };
    if (n < 16 || std::memcmp(d, "VKIT", 4) != 0) return fail("VKIT dosyası değil");
    int kver = d[4];
    if (kver < 1 || kver > 3) return fail("Bilinmeyen kütüphane sürümü");
    int fileSlots = (kver >= 3) ? d[5] : 0;
    ByteReader hr(d, n); hr.i = 8;
    uint32_t nb = hr.u32(), nw = hr.u32();
    if (nb > 256 || nw > 1024 || fileSlots > 32) return fail("Kütüphane başlığı bozuk");
    uint32_t modCounts[32] = {};
    uint32_t totalMods = 0;
    for (int s = 0; s < fileSlots; ++s) { modCounts[s] = hr.u16(); totalMods += modCounts[s]; }
    if (totalMods > 4096) return fail("Modül sayısı geçersiz");

    auto kit = std::make_shared<Kit>();
    static std::atomic<uint64_t> nextId{1};
    kit->cacheId = nextId.fetch_add(1, std::memory_order_relaxed);
    kit->fileSize = n;
    uint32_t totalBlobs = nb + nw + totalMods;
    for (uint32_t k = 0; k < totalBlobs; ++k) {
        uint32_t off = hr.u32(), sz = hr.u32(), raw = hr.u32();
        if (hr.bad || size_t(off) + sz > n) return fail("Kütüphane kısa veya bozuk");
        std::vector<uint8_t> b;
        if (!lzDecompress(d + off, sz, b, raw)) return fail("Kütüphane sıkıştırması bozuk");
        kit->blobs.push_back(std::move(b));
    }
    for (uint32_t k = 0; k < nb; ++k) {
        auto& b = kit->blobs[k];
        ByteReader r(b.data(), b.size());
        KBody B;
        B.name = r.str(); B.desc = r.str();
        if (B.name == "Strale") B.name = "Ruvera";      // kits packed before the rename: the old name was a real car's
        std::memset(B.anchors, 0, sizeof(B.anchors));
        int na = kver >= 2 ? r.u8() : int(A_RIDE_UP) + 1;
        for (int i = 0; i < na; ++i) { float a = r.f32(); if (i < A_COUNT) B.anchors[i] = a; }
        B.hasShape = na >= A_COUNT;
        for (auto& h : B.hubs) for (float& f : h) f = r.f32();
        B.tyreR[0] = r.f32(); B.tyreR[1] = r.f32(); B.tyreW[0] = r.f32(); B.tyreW[1] = r.f32();
        B.rimR[0] = r.f32(); B.rimR[1] = r.f32(); B.rimX0[0] = r.f32(); B.rimX1[0] = r.f32(); B.rimX0[1] = r.f32(); B.rimX1[1] = r.f32();
        int nf = kver >= 2 ? r.u8() : 19;
        { Spec def; std::memcpy(B.factory, def.q, P_COUNT); }
        if (kver <= 2) {
            // Legacy v1/v2 kits stored 19 or 41 factory bytes; keep 0..18 and leave new v4 sliders at 128 (0)
            for (int i = 0; i < nf; ++i) { uint8_t f = r.u8(); if (i < 19) B.factory[i] = f; }
        } else {
            for (int i = 0; i < nf; ++i) { uint8_t f = r.u8(); if (i < P_COUNT) B.factory[i] = f; }
        }
        if (kver >= 3) {
            int nbay = r.u8();
            for (int i = 0; i < nbay; ++i) {
                BayPatch bp = readBayPatch(r);
                if (i < BAY_COUNT) { B.bays[i] = bp; if (bp.valid) B.hasBays = true; }
            }
        }
        int nm = r.u16();
        for (int i = 0; i < nm && !r.bad; ++i) B.mats.push_back(readMaterial(r));
        int ns = r.u16();
        for (int i = 0; i < ns && !r.bad; ++i) { Socket s; s.name = r.str(); for (float& f : s.pos) f = r.f32(); B.sockets.push_back(s); }
        int np = r.u16();
        for (int i = 0; i < np && !r.bad; ++i) { KPart p; if (!readPart(r, p)) break; B.parts.push_back(std::move(p)); }
        if (r.bad) return fail("Gövde verisi bozuk");
        kit->bodies.push_back(std::move(B));
    }
    for (uint32_t k = 0; k < nw; ++k) {
        auto& b = kit->blobs[nb + k];
        ByteReader r(b.data(), b.size());
        KWheel W;
        W.name = r.str(); W.radius = r.f32(); W.x0 = r.f32(); W.x1 = r.f32();
        int nm = r.u16();
        for (int i = 0; i < nm && !r.bad; ++i) W.mats.push_back(readMaterial(r));
        int np = r.u16();
        if (np < 1 || !readPart(r, W.rim) || r.bad) return fail("Jant verisi bozuk");
        kit->wheels.push_back(std::move(W));
    }
    for (int i = 0; i < rimCount(); ++i) { KWheel W; W.name = rimName(i); W.radius = RIM_R; W.x0 = RIM_X0; W.x1 = RIM_X1; W.mats = rimMaterials(i); W.design = i; kit->wheels.push_back(std::move(W)); }
    uint32_t blobIdx = nb + nw;
    for (int s = 0; s < fileSlots; ++s) {
        for (uint32_t m = 0; m < modCounts[s]; ++m, ++blobIdx) {
            auto& b = kit->blobs[blobIdx];
            ByteReader r(b.data(), b.size());
            KMod M;
            M.name = r.str(); M.slot = r.u8(); M.flags = r.u8();
            M.refSpanU = r.f32(); M.refSpanV = r.f32(); M.refDepth = r.f32();
            int nm = r.u16();
            for (int i = 0; i < nm && !r.bad; ++i) M.mats.push_back(readMaterial(r));
            int np = r.u16();
            for (int i = 0; i < np && !r.bad; ++i) { KPart p; if (!readPart(r, p)) break; M.parts.push_back(std::move(p)); }
            if (r.bad) return fail("Modül verisi bozuk");
            if (s < MS_COUNT) kit->mods[s].push_back(std::move(M));
        }
    }
    loadDetailScans(d, n);
    return kit;
}

std::shared_ptr<Kit> loadKitFile(const char* path, std::string* err) {
    FILE* f = std::fopen(path, "rb");
    if (!f) { if (err) *err = "Kütüphane dosyası açılamadı"; return nullptr; }
    std::vector<uint8_t> b;
    std::fseek(f, 0, SEEK_END); long sz = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    if (sz > 0) { b.resize(size_t(sz)); if (std::fread(b.data(), 1, b.size(), f) != b.size()) b.clear(); }
    std::fclose(f);
    return loadKit(b.data(), b.size(), err);
}

int kitBodyCount(const Kit& k) { return int(k.bodies.size()); }
const char* kitBodyName(const Kit& k, int i) { return (i >= 0 && i < kitBodyCount(k)) ? k.bodies[i].name.c_str() : ""; }
const char* kitBodyDesc(const Kit& k, int i) { return (i >= 0 && i < kitBodyCount(k)) ? k.bodies[i].desc.c_str() : ""; }
int kitWheelCount(const Kit& k) { return int(k.wheels.size()); }
const char* kitWheelName(const Kit& k, int i) { return (i >= 0 && i < kitWheelCount(k)) ? k.wheels[i].name.c_str() : ""; }
int kitModCount(const Kit& k, int slot) { if (slot == MS_HEADLAMP) return lampTemplateCount(); if (slot == MS_GRILLE) return grilleCount(); if (slot == MS_BUMPER_F || slot == MS_BUMPER_R) return fasciaCount(slot == MS_BUMPER_R); if (slot == MS_TAILLAMP) return tailLampCount(); if (slot == MS_MIRROR) return mirrorCount(); return (slot >= 0 && slot < MS_COUNT) ? int(k.mods[slot].size()) : 0; }
const char* kitModName(const Kit& k, int slot, int i) {
    if (slot == MS_HEADLAMP) return (i >= 0 && i < lampTemplateCount()) ? lampTemplateName(i) : "";
    if (slot == MS_BUMPER_F || slot == MS_BUMPER_R) return (i >= 0 && i < fasciaCount(slot == MS_BUMPER_R)) ? fasciaName(slot == MS_BUMPER_R, i) : "";
    if (slot == MS_GRILLE) return (i >= 0 && i < grilleCount()) ? grilleName(i) : "";
    if (slot == MS_TAILLAMP) return tailLampName(i);
    if (slot == MS_MIRROR) return mirrorName(i);
    return (slot >= 0 && slot < MS_COUNT && i >= 0 && i < int(k.mods[slot].size())) ? k.mods[slot][i].name.c_str() : "";
}
size_t kitByteSize(const Kit& k) { return k.fileSize; }

static ShapeBody makeShapeBody(const KBody& B) {
    ShapeBody sb{};
    sb.anchors = B.anchors;
    sb.hasBays = B.hasBays;
    std::memcpy(sb.hubs, B.hubs, sizeof(sb.hubs));
    for (int a = 0; a < 2; ++a) { sb.tyreR[a] = B.tyreR[a]; sb.tyreW[a] = B.tyreW[a]; }
    return sb;
}

float shapeScale(const Kit& k, const Spec& s) {
    if (k.bodies.empty()) return 1;
    const KBody& B = k.bodies[std::min<int>(s.geti(P_BODY), int(k.bodies.size()) - 1)];
    if (!B.hasShape) return 1;
    ShapeBody sb = makeShapeBody(B);
    if (B.shapeL.empty()) B.shapeL = ShapeField::measure(sb);
    float vals[P_REGION_COUNT];
    for (int i = 0; i < P_REGION_COUNT; ++i) vals[i] = s.get(P_REGION_FIRST + i);
    ShapeField f; f.build(sb, vals, &B.shapeL);
    return f.scale();
}
float shapeTravel(const Kit& k, const Spec& s, int param) {
    if (k.bodies.empty() || param < P_REGION_FIRST || param >= P_REGION_END) return 0;
    const KBody& B = k.bodies[std::min<int>(s.geti(P_BODY), int(k.bodies.size()) - 1)];
    if (!B.hasShape) return 0;
    ShapeBody sb = makeShapeBody(B);
    if (B.shapeL.empty()) B.shapeL = ShapeField::measure(sb);
    return ShapeField::travel(B.shapeL, param - P_REGION_FIRST);
}
float shapeStretch(const Kit& k, const Spec& s) {
    if (k.bodies.empty()) return 0;
    const KBody& B = k.bodies[std::min<int>(s.geti(P_BODY), int(k.bodies.size()) - 1)];
    if (!B.hasShape) return 0;
    ShapeBody sb = makeShapeBody(B);
    if (B.shapeL.empty()) B.shapeL = ShapeField::measure(sb);
    float vals[P_REGION_COUNT];
    for (int i = 0; i < P_REGION_COUNT; ++i) vals[i] = s.get(P_REGION_FIRST + i);
    ShapeField f; f.build(sb, vals, &B.shapeL);
    return f.raw();
}

Spec factorySpec(const Kit& k, int body) {
    Spec s;
    if (body < 0 || body >= kitBodyCount(k)) return s;
    std::memcpy(s.q, k.bodies[body].factory, P_COUNT);
    std::snprintf(s.name, sizeof(s.name), "Valtorre %s", k.bodies[body].name.c_str());
    return s;
}

// decode one LOD of a kit mesh into a Part (positions/normals in kit space)
bool decodeMesh(const KMesh& m, int lod, Part& out) {
    if (m.lods.empty()) return false;
    lod = std::min(lod, int(m.lods.size()) - 1);
    const KMesh::Lod& L = m.lods[lod];
    if (L.ic == 0) return false;
    std::vector<QVertex> qv(m.nv);
    if (meshopt_decodeVertexBuffer(qv.data(), m.nv, sizeof(QVertex), m.vb, m.vbLen) != 0) return false;
    out.indices.resize(L.ic);
    if (meshopt_decodeIndexBuffer(out.indices.data(), L.ic, sizeof(uint32_t), L.ib, L.ibLen) != 0) return false;
    std::vector<uint32_t> remap(m.nv, ~0u);
    out.verts.clear();
    for (auto& i : out.indices) {
        if (i >= m.nv) return false;
        if (remap[i] == ~0u) {
            remap[i] = uint32_t(out.verts.size());
            Vertex v{};
            for (int c = 0; c < 3; ++c) v.pos[c] = m.qmin[c] + m.qext[c] * (qv[i].p[c] / 65535.f);
            octDecode(qv[i].n, v.nrm);
            out.verts.push_back(v);
        }
        i = remap[i];
    }
    out.submeshes = L.subs;
    return true;
}

// ------------------------------------------------------------------ proportion bend
struct Bend {
    float sx = 1;
    float z0 = 0, dz = 1; std::vector<float> fz, sz;
    float y0 = 0, dy = 1; std::vector<float> gy, sy;
    float rideDy = 0;
    static float smooth(float a, float b, float x) {
        float t = (x - a) / (b - a); t = t < 0 ? 0 : (t > 1 ? 1 : t);
        return t * t * (3 - 2 * t);
    }
    static void build(std::vector<float>& F, std::vector<float>& S, float lo, float hi, float anchor, float anchorValue,
                      const std::function<float(float)>& slope, float& o0, float& od) {
        const int N = 4096;
        F.resize(N); S.resize(N);
        o0 = lo; od = (hi - lo) / (N - 1);
        for (int i = 0; i < N; ++i) S[i] = slope(lo + od * i);
        F[0] = 0;
        for (int i = 1; i < N; ++i) F[i] = F[i - 1] + 0.5f * (S[i - 1] + S[i]) * od;
        float t = (anchor - lo) / od; int k = std::max(0, std::min(N - 2, int(t))); float fr = t - k;
        float fa = F[k] + (F[k + 1] - F[k]) * fr;
        for (auto& f : F) f += anchorValue - fa;
    }
    static float look(const std::vector<float>& F, const std::vector<float>& S, float o0, float od, float x, float* slope) {
        int N = int(F.size());
        float t = (x - o0) / od;
        if (t <= 0) { if (slope) *slope = S[0]; return F[0] + (x - o0) * S[0]; }
        if (t >= N - 1) { if (slope) *slope = S[N - 1]; return F[N - 1] + (x - (o0 + od * (N - 1))) * S[N - 1]; }
        int k = int(t); float fr = t - k;
        if (slope) *slope = S[k] + (S[k + 1] - S[k]) * fr;
        return F[k] + (F[k + 1] - F[k]) * fr;
    }
    void apply(float p[3], float n[3]) const {
        float dfz, dgy;
        float z = look(fz, sz, z0, dz, p[2], &dfz);
        float y = look(gy, sy, y0, dy, p[1], &dgy);
        p[0] *= sx; p[1] = y + rideDy; p[2] = z;
        if (n) {
            n[0] /= sx; n[1] /= dgy; n[2] /= dfz;
            float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (l > 0) { n[0] /= l; n[1] /= l; n[2] /= l; }
        }
    }
    void slopes(const float p[3], float D[3]) const {
        D[0] = sx; look(gy, sy, y0, dy, p[1], &D[1]); look(fz, sz, z0, dz, p[2], &D[2]);
    }
    void applyDir(const float p[3], float a[3]) const {
        float dfz, dgy;
        look(fz, sz, z0, dz, p[2], &dfz);
        look(gy, sy, y0, dy, p[1], &dgy);
        a[0] *= sx; a[1] *= dgy; a[2] *= dfz;
        float l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        if (l > 0) { a[0] /= l; a[1] /= l; a[2] /= l; }
    }
};

// ------------------------------------------------------------------ materials
static float s2l(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }

static void applyFinish(Material& m, int finish) {
    m.flags &= ~uint32_t(MF_FLAKES); m.flakes = 0;
    switch (finish) {
    case 0: m.metallic = 0.0f; m.roughness = 0.24f; m.clearcoat = 1; m.clearcoatRoughness = 0.02f; break;            // parlak
    case 1: m.metallic = 0.72f; m.roughness = 0.30f; m.clearcoat = 1; m.clearcoatRoughness = 0.02f; m.flakes = 0.6f; m.flags |= MF_FLAKES; break;
    case 2: m.metallic = 0.48f; m.roughness = 0.28f; m.clearcoat = 1; m.clearcoatRoughness = 0.02f; m.flakes = 1.0f; m.flags |= MF_FLAKES; break;
    case 3: m.metallic = 0.22f; m.roughness = 0.62f; m.clearcoat = 0; break;                                           // mat
    default: m.metallic = 0.38f; m.roughness = 0.42f; m.clearcoat = 0.35f; m.clearcoatRoughness = 0.26f; break;       // saten
    }
}

static void recolour(std::vector<Material>& mats, const Spec& s) {
    float paint[3] = {s2l(s.get(P_PAINT_R)), s2l(s.get(P_PAINT_G)), s2l(s.get(P_PAINT_B))};
    for (auto& m : mats) {
        switch (m.role) {
        case R_PAINT:
            for (int i = 0; i < 3; ++i) m.base[i] = paint[i];
            applyFinish(m, s.geti(P_FINISH));
            break;
        case R_PAINT2:
            for (int i = 0; i < 3; ++i) m.base[i] = s2l(s.get(P_PAINT2_R + i));
            applyFinish(m, s.geti(P_FINISH));
            break;
        case R_RIM: {
            int c = s.geti(P_RIM_COLOR);
            if (c == 0) break;
            if (c == 6) { for (int i = 0; i < 3; ++i) m.base[i] = paint[i]; m.metallic = 0.5f; m.roughness = 0.3f; m.clearcoat = 1; m.flags |= MF_PAINT; break; }
            float rgb[3]; paletteColor(P_RIM_COLOR, c, rgb);
            for (int i = 0; i < 3; ++i) m.base[i] = s2l(rgb[i]);
            m.metallic = (c == 1 || c == 5) ? 0.0f : 1.0f;
            m.roughness = c == 1 || c == 8 ? 0.10f : (c == 3 ? 0.35f : 0.25f);
            m.clearcoat = (c == 1 || c == 5) ? 1.f : 0.5f; m.clearcoatRoughness = 0.04f;
            break;
        }
        case R_CALIPER: {
            int c = s.geti(P_CALIPER);
            if (c == 0) break;
            float rgb[3]; paletteColor(P_CALIPER, c, rgb);
            for (int i = 0; i < 3; ++i) m.base[i] = s2l(rgb[i]);
            m.metallic = 0; m.roughness = 0.25f; m.clearcoat = 1; m.clearcoatRoughness = 0.05f;
            break;
        }
        case R_BRIGHT: {
            int c = s.geti(P_BRIGHT);
            if (c == 0) break;
            static const float col[5][3] = {{0, 0, 0}, {0.006f, 0.006f, 0.007f}, {0.012f, 0.012f, 0.013f}, {0.20f, 0.20f, 0.21f}, {0.55f, 0.56f, 0.57f}};
            for (int i = 0; i < 3; ++i) m.base[i] = col[c][i];
            m.metallic = (c == 3 || c == 4) ? 1.f : 0.f;
            m.roughness = c == 1 ? 0.08f : (c == 2 ? 0.45f : (c == 3 ? 0.08f : 0.30f));
            m.clearcoat = c == 1 ? 1.f : 0.f;
            break;
        }
        case R_GLASS: {
            float t = s.get(P_GLASS_TINT);
            m.opacity = m.opacity + (0.88f - m.opacity) * t;
            for (int i = 0; i < 3; ++i) m.base[i] = m.base[i] * (1 - 0.85f * t);
            break;
        }
        case R_LEATHER: {
            int c = s.geti(P_INTERIOR);
            if (c != 0) {
                float rgb[3]; paletteColor(P_INTERIOR, c, rgb);
                float lum = 0.2126f * m.base[0] + 0.7152f * m.base[1] + 0.0722f * m.base[2];
                float k = lum < 0.02f ? 0.45f : 1.0f;
                for (int i = 0; i < 3; ++i) m.base[i] = s2l(rgb[i]) * k;
            }
            for (int i = 0; i < 3; ++i) m.base[i] = 0.016f + 0.984f * m.base[i];      // the blackest leather still gives back two parts in a hundred
            break;
        }
        case R_BODY_TRIM: {
            int c = s.geti(P_BODY_TRIM);
            if (c == 0) break;
            if (c == 3) {   // body-colour matched lower trim!
                for (int i = 0; i < 3; ++i) m.base[i] = paint[i];
                applyFinish(m, s.geti(P_FINISH));
                break;
            }
            float rgb[3]; paletteColor(P_BODY_TRIM, c, rgb);
            for (int i = 0; i < 3; ++i) m.base[i] = s2l(rgb[i]);
            m.metallic = (c == 5) ? 0.85f : (c == 4 ? 0.25f : 0.05f);
            m.roughness = (c == 2) ? 0.10f : (c == 5 ? 0.28f : (c == 4 ? 0.34f : 0.52f));
            m.clearcoat = (c == 2 || c == 4) ? 0.9f : 0.f;
            m.clearcoatRoughness = 0.04f;
            break;
        }
        default: break;
        }
    }
}

void recolourFor(std::vector<Material>& mats, const Spec& s) { recolour(mats, s); }

// ------------------------------------------------------------------ refinement + mapping
using MapFn = std::function<void(const float*, float*, float*)>;
static const float kMaxEdge = 0.25f;
static void mapPart(Part& p, const MapFn& FJ, float tol, int passes, std::vector<float>& rest) {
    std::vector<float> M, J;
    auto evalFrom = [&](size_t from) {
        M.resize(p.verts.size() * 3); J.resize(p.verts.size() * 9);
        for (size_t i = from; i < p.verts.size(); ++i) FJ(p.verts[i].pos, &M[3 * i], &J[9 * i]);
    };
    evalFrom(0);
    size_t fresh = 0;
    for (int pass = 0; tol > 0 && pass < passes; ++pass) {
        size_t nv0 = p.verts.size();
        std::vector<uint32_t> start(nv0 + 1, 0), adj;
        auto live = [&](uint32_t a, uint32_t b) { return pass == 0 || std::max(a, b) >= fresh; };
        for (size_t i = 0; i < p.indices.size(); i += 3)
            for (int e = 0; e < 3; ++e) { uint32_t a = p.indices[i + e], b = p.indices[i + (e + 1) % 3]; if (live(a, b)) start[std::min(a, b) + 1]++; }
        for (size_t v = 0; v < nv0; ++v) start[v + 1] += start[v];
        adj.resize(start[nv0]);
        { std::vector<uint32_t> fill(start.begin(), start.end() - 1);
          for (size_t i = 0; i < p.indices.size(); i += 3)
              for (int e = 0; e < 3; ++e) { uint32_t a = p.indices[i + e], b = p.indices[i + (e + 1) % 3]; if (live(a, b)) adj[fill[std::min(a, b)]++] = std::max(a, b); } }
        std::vector<uint32_t> result(adj.size(), 0xFFFFFFFEu);
        auto midOf = [&](uint32_t a, uint32_t b) -> uint32_t {
            if (a > b) std::swap(a, b);
            if (!live(a, b)) return ~0u;
            uint32_t id = start[a];
            while (adj[id] != b) ++id;
            if (result[id] != 0xFFFFFFFEu) return result[id];
            uint32_t r = ~0u;
            if (pass == 0 || b >= fresh) {
                uint32_t ea = a, eb = b;
                {
                    const float *qa = p.verts[a].pos, *qb = p.verts[b].pos;
                    if (qb[0] < qa[0] || (qb[0] == qa[0] && (qb[1] < qa[1] || (qb[1] == qa[1] && qb[2] < qa[2])))) std::swap(ea, eb);
                }
                const float *pa = p.verts[ea].pos, *pb = p.verts[eb].pos, *Ja = &J[9 * ea], *Jb = &J[9 * eb], *Ma = &M[3 * ea], *Mb = &M[3 * eb];
                float e[3] = {pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]};
                float len2 = e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
                bool split = len2 > kMaxEdge * kMaxEdge;
                if (!split && len2 > 16.f * tol * tol) {
                    float pm[3] = {pa[0] + 0.5f * e[0], pa[1] + 0.5f * e[1], pa[2] + 0.5f * e[2]}, Mm[3], Jm[9];
                    FJ(pm, Mm, Jm);
                    float err = 0, h1 = 0, h2 = 0;
                    for (int r2 = 0; r2 < 3; ++r2) {
                        float c = Mm[r2] - 0.5f * (Ma[r2] + Mb[r2]); err += c * c;
                        float u = (Jm[3 * r2] - Ja[3 * r2]) * e[0] + (Jm[3 * r2 + 1] - Ja[3 * r2 + 1]) * e[1] + (Jm[3 * r2 + 2] - Ja[3 * r2 + 2]) * e[2];
                        float w = (Jb[3 * r2] - Jm[3 * r2]) * e[0] + (Jb[3 * r2 + 1] - Jm[3 * r2 + 1]) * e[1] + (Jb[3 * r2 + 2] - Jm[3 * r2 + 2]) * e[2];
                        h1 += u * u; h2 += w * w;
                    }
                    split = err > tol * tol || h1 > 256.f * tol * tol || h2 > 256.f * tol * tol;
                    if (!split && len2 > 0.15f * 0.15f) {
                        for (float t : {0.25f, 0.75f}) {
                            float pq[3] = {pa[0] + t * e[0], pa[1] + t * e[1], pa[2] + t * e[2]}, Mq[3], Jq[9];
                            FJ(pq, Mq, Jq);
                            float eq = 0;
                            for (int r2 = 0; r2 < 3; ++r2) { float c = Mq[r2] - ((1 - t) * Ma[r2] + t * Mb[r2]); eq += c * c; }
                            if (eq > tol * tol) { split = true; break; }
                        }
                    }
                }
                if (split) {
                    const Vertex &va = p.verts[ea], &vb = p.verts[eb];
                    Vertex v = va;
                    for (int c = 0; c < 3; ++c) { v.pos[c] = 0.5f * (va.pos[c] + vb.pos[c]); v.nrm[c] = va.nrm[c] + vb.nrm[c]; }
                    float l = std::sqrt(v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2]);
                    if (l > 1e-12f) for (float& c : v.nrm) c /= l; else std::memcpy(v.nrm, va.nrm, sizeof(v.nrm));
                    r = uint32_t(p.verts.size());
                    p.verts.push_back(v);
                }
            }
            result[id] = r;
            return r;
        };
        std::vector<uint32_t> idx;
        idx.reserve(p.indices.size() + p.indices.size() / 4);
        std::vector<Submesh> subs;
        for (const Submesh& sm : p.submeshes) {
            Submesh ns = sm; ns.firstIndex = uint32_t(idx.size());
            for (uint32_t i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; i += 3) {
                uint32_t v[3] = {p.indices[i], p.indices[i + 1], p.indices[i + 2]};
                if (pass > 0 && v[0] < fresh && v[1] < fresh && v[2] < fresh) { idx.push_back(v[0]); idx.push_back(v[1]); idx.push_back(v[2]); continue; }
                uint32_t m[3] = {midOf(v[0], v[1]), midOf(v[1], v[2]), midOf(v[2], v[0])};
                int n = (m[0] != ~0u) + (m[1] != ~0u) + (m[2] != ~0u);
                auto tri = [&](uint32_t a, uint32_t b, uint32_t c) { idx.push_back(a); idx.push_back(b); idx.push_back(c); };
                if (n == 0) { tri(v[0], v[1], v[2]); continue; }
                if (n == 3) {
                    tri(v[0], m[0], m[2]); tri(m[0], v[1], m[1]); tri(m[2], m[1], v[2]); tri(m[0], m[1], m[2]);
                    continue;
                }
                int r = 0;
                if (n == 1) { while (m[r] == ~0u) ++r; }
                else { while (!(m[r] != ~0u && m[(r + 1) % 3] != ~0u)) ++r; }
                uint32_t a = v[r], b = v[(r + 1) % 3], c = v[(r + 2) % 3], mab = m[r], mbc = m[(r + 1) % 3];
                if (n == 1) { tri(a, mab, c); tri(mab, b, c); }
                else { tri(mab, b, mbc); tri(a, mab, mbc); tri(a, mbc, c); }
            }
            ns.indexCount = uint32_t(idx.size()) - ns.firstIndex;
            subs.push_back(ns);
        }
        if (p.verts.size() == nv0) break;
        p.indices.swap(idx);
        p.submeshes.swap(subs);
        evalFrom(nv0);
        fresh = nv0;
    }
    rest.resize(p.verts.size() * 3);
    for (size_t i = 0; i < p.verts.size(); ++i) {
        Vertex& v = p.verts[i];
        std::memcpy(&rest[3 * i], v.pos, 12);
        const float* A = &J[9 * i];
        float C[9] = {A[4] * A[8] - A[5] * A[7], A[5] * A[6] - A[3] * A[8], A[3] * A[7] - A[4] * A[6],
                      A[2] * A[7] - A[1] * A[8], A[0] * A[8] - A[2] * A[6], A[1] * A[6] - A[0] * A[7],
                      A[1] * A[5] - A[2] * A[4], A[2] * A[3] - A[0] * A[5], A[0] * A[4] - A[1] * A[3]};
        float n[3] = {C[0] * v.nrm[0] + C[1] * v.nrm[1] + C[2] * v.nrm[2], C[3] * v.nrm[0] + C[4] * v.nrm[1] + C[5] * v.nrm[2],
                      C[6] * v.nrm[0] + C[7] * v.nrm[1] + C[8] * v.nrm[2]};
        float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l > 1e-20f) for (int c = 0; c < 3; ++c) v.nrm[c] = n[c] / l;
        std::memcpy(v.pos, &M[3 * i], 12);
    }
}

// ------------------------------------------------------------------ conformal bay layout & mapping
struct BayLayout {
    float cu = 0, cv = 0;           // translation in normalized bay UV
    float su = 1, sv = 1, sw = 1;   // scale in U, V, normal depth W
    float kuv = 0, kvu = 0;         // shear (e.g. headlamp angry/classic slant: v' += kvu * u)
    bool isIdentity() const {
        return std::fabs(cu) < 1e-5f && std::fabs(cv) < 1e-5f &&
               std::fabs(su - 1.f) < 1e-5f && std::fabs(sv - 1.f) < 1e-5f && std::fabs(sw - 1.f) < 1e-5f &&
               std::fabs(kuv) < 1e-5f && std::fabs(kvu) < 1e-5f;
    }
};

// Maps a vertex from normalized bay coordinates (u, v, w) onto the curved C1 BayPatch S(u', v') + w' N(u', v')
static void evalBayPoint(const BayPatch& bay, const BayLayout& lay, const float uvw[3], const float n_uvw[3],
                         float outP[3], float outN[3]) {
    float u = lay.cu + lay.su * uvw[0] + lay.kuv * uvw[1];
    float v = lay.cv + lay.kvu * uvw[0] + lay.sv * uvw[1];
    float w = lay.sw * uvw[2];
    float S[3], N[3], dSu[3], dSv[3];
    bay.eval(u, v, S, N, dSu, dSv);
    for (int c = 0; c < 3; ++c) outP[c] = S[c] + w * N[c];
    if (outN && n_uvw) {
        // Columns of Jacobian B = [dP/du_0, dP/dv_0, dP/dw_0]
        float b0[3], b1[3], b2[3];
        for (int c = 0; c < 3; ++c) {
            b0[c] = lay.su * dSu[c] + lay.kvu * dSv[c];
            b1[c] = lay.kuv * dSu[c] + lay.sv * dSv[c];
            b2[c] = lay.sw * N[c];
        }
        // Cofactor matrix of B (rows = b1 x b2, b2 x b0, b0 x b1 in column convention -> B^-T * det)
        float c0[3] = {b1[1] * b2[2] - b1[2] * b2[1], b1[2] * b2[0] - b1[0] * b2[2], b1[0] * b2[1] - b1[1] * b2[0]};
        float c1[3] = {b2[1] * b0[2] - b2[2] * b0[1], b2[2] * b0[0] - b2[0] * b0[2], b2[0] * b0[1] - b2[1] * b0[0]};
        float c2[3] = {b0[1] * b1[2] - b0[2] * b1[1], b0[2] * b1[0] - b0[0] * b1[2], b0[0] * b1[1] - b0[1] * b1[0]};
        float det = b0[0] * c0[0] + b0[1] * c0[1] + b0[2] * c0[2];
        float sgn = det < 0 ? -1.f : 1.f;
        float n[3] = {
            (c0[0] * n_uvw[0] + c1[0] * n_uvw[1] + c2[0] * n_uvw[2]) * sgn,
            (c0[1] * n_uvw[0] + c1[1] * n_uvw[1] + c2[1] * n_uvw[2]) * sgn,
            (c0[2] * n_uvw[0] + c1[2] * n_uvw[1] + c2[2] * n_uvw[2]) * sgn
        };
        float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l > 1e-12f) { outN[0] = n[0] / l; outN[1] = n[1] / l; outN[2] = n[2] / l; }
        else { outN[0] = N[0]; outN[1] = N[1]; outN[2] = N[2]; }
    }
}

// Fewer triangles for a part seen from afar. Edges of a part and of each material stay as they are, so panels keep
// closing against each other; the normals count too, so highlights keep their shape. `err` in metres.
static void thinOut(Part& p, float err, float normalWeight) {
    if (p.indices.size() < 900 || !p.restPos.empty()) return;
    const size_t nv = p.verts.size(); const float w[3] = {normalWeight, normalWeight, normalWeight};
    std::vector<uint32_t> idx; idx.reserve(p.indices.size()); std::vector<unsigned int> tmp;
    for (auto& sm : p.submeshes) {
        tmp.resize(sm.indexCount); float e = 0;
        size_t n = meshopt_simplifyWithAttributes(tmp.data(), p.indices.data() + sm.firstIndex, sm.indexCount, p.verts[0].pos, nv, sizeof(Vertex), p.verts[0].nrm, sizeof(Vertex), w, 3, nullptr, 0, err,
                                                  meshopt_SimplifyLockBorder | meshopt_SimplifyErrorAbsolute | meshopt_SimplifySparse, &e);
        sm.firstIndex = uint32_t(idx.size()); sm.indexCount = uint32_t(n); idx.insert(idx.end(), tmp.begin(), tmp.begin() + long(n));
    }
    std::vector<uint32_t> to(nv, UINT32_MAX); std::vector<Vertex> v; v.reserve(nv);
    for (uint32_t& i : idx) { if (to[i] == UINT32_MAX) { to[i] = uint32_t(v.size()); v.push_back(p.verts[i]); } i = to[i]; }
    p.verts.swap(v); p.indices.swap(idx);
    p.submeshes.erase(std::remove_if(p.submeshes.begin(), p.submeshes.end(), [](const Submesh& q) { return q.indexCount == 0; }), p.submeshes.end());
}

// Compact index ranges in place, retaining even extremely small triangles if
// they have nonzero area. Do not weld vertices across hard/material seams.
static void dropDegenerates(Part& p) {
    uint32_t dst = 0;
    for (auto& sm : p.submeshes) {
        const uint32_t first = sm.firstIndex, end = first + sm.indexCount;
        sm.firstIndex = dst;
        for (uint32_t i = first; i < end; i += 3) {
            const auto* a = p.verts[p.indices[i]].pos;
            const auto* b = p.verts[p.indices[i+1]].pos;
            const auto* c = p.verts[p.indices[i+2]].pos;
            const double x = double(b[0])-a[0], y = double(b[1])-a[1], z = double(b[2])-a[2];
            const double u = double(c[0])-a[0], v = double(c[1])-a[1], w = double(c[2])-a[2];
            if (x*v == y*u && y*w == z*v && z*u == x*w) continue;
            if (dst != i) for (int j = 0; j < 3; ++j) p.indices[dst+j] = p.indices[i+j];
            dst += 3;
        }
        sm.indexCount = dst - sm.firstIndex;
    }
    p.indices.resize(dst);
    p.submeshes.erase(std::remove_if(p.submeshes.begin(), p.submeshes.end(), [](const Submesh& s) { return !s.indexCount; }), p.submeshes.end());
}

// The bay is a mounting hint. The actual low beam can move substantially
// during fitting, especially when the optics live inside a resized grille.
static void alignHeadlights(VehicleMesh& m) {
    for (auto& p : m.parts) {
        if (p.name != "Lamp_Low_L" && p.name != "Lamp_Low_R" &&
            p.name != "Headlamp_Hidden_L" && p.name != "Headlamp_Hidden_R") continue;
        float lo[3] = {1e9f,1e9f,1e9f}, hi[3] = {-1e9f,-1e9f,-1e9f};
        for (auto& sm : p.submeshes) if (m.materials[sm.material].flags & MF_LIGHT_HEAD) {
            for (uint32_t i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; ++i) {
                const auto* v = p.verts[p.indices[i]].pos;
                for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], v[k]); hi[k] = std::max(hi[k], v[k]); }
            }
        }
        if (lo[0] > hi[0]) continue;
        const char* name = p.name.back() == 'L' ? "SKT_Light_Headlamp_L" : "SKT_Light_Headlamp_R";
        for (auto& s : m.sockets) if (s.name == name)
            for (int k = 0; k < 3; ++k) s.pos[k] = 0.5f * (lo[k] + hi[k]);
    }
}

// ------------------------------------------------------------------ assembly
// ---- cut sheet cache (see the body loop in assemble)
namespace {
struct CutCacheEntry { Part body, bed; Part panel[PN_COUNT]; std::vector<Part> trim[2]; std::vector<std::array<float, 3>> pipes; LampMount lamp; GrilleMount grille; float lampShrink = 1, grilleShrink = 1; std::string err; };
std::mutex g_cutMtx;
std::list<std::pair<std::vector<uint8_t>, std::shared_ptr<const CutCacheEntry>>> g_cutCache;
bool cutCacheGet(const std::vector<uint8_t>& key, CutCacheEntry& out) {
    std::shared_ptr<const CutCacheEntry> hit;
    {
        std::lock_guard<std::mutex> g(g_cutMtx);
        for (auto it = g_cutCache.begin(); it != g_cutCache.end(); ++it)
            if (it->first == key) { hit = it->second; g_cutCache.splice(g_cutCache.begin(), g_cutCache, it); break; }
    }
    if (!hit) return false;
    out = *hit;
    return true;
}
void cutCachePut(const std::vector<uint8_t>& key, CutCacheEntry&& e) {
    std::lock_guard<std::mutex> g(g_cutMtx);
    g_cutCache.push_front({key, std::make_shared<const CutCacheEntry>(std::move(e))});
    while (g_cutCache.size() > 12) g_cutCache.pop_back();
}
}   // namespace

void clearAssembleCache() { std::lock_guard<std::mutex> g(g_cutMtx); g_cutCache.clear(); }

static VehicleMesh assembleCar(const Kit& kit, const Spec& s, const GenOptions& opt);
static VehicleMesh assembleAny(const Kit& kit, const Spec& s, const GenOptions& opt);
VehicleMesh assemble(const Kit& kit, const Spec& s, const GenOptions& opt) {
    VehicleMesh m = assembleAny(kit, s, opt);
    const DriveBrief brief = driveBrief(s); m.electric = brief.engine == EngineType::Electric;
    if (opt.runtimeBody && opt.underbody) addChassis(m, brief, std::max(0, opt.lod));
    return m;
}
static VehicleMesh assembleAny(const Kit& kit, const Spec& s, const GenOptions& opt) {
    if (s.geti(P_HAND) > 0) { VehicleMesh m = s.geti(P_HAND) == 1 ? buildLevriero(s, opt) : buildHand(s, opt, handPageText(s.geti(P_HAND) - 1)); if (!m.parts.empty()) { recolour(m.materials, s); return m; } }
    if (s.geti(P_PAGE) > 0 && !s.drawing && (!opt.runtimeBody || !drawn(s))) { Spec t = s; leavePage(t); return assembleCar(kit, t, opt); }      // numbers that mean the page's own parts say nothing on another body
    return assembleCar(kit, s, opt);
}
static VehicleMesh assembleCar(const Kit& kit, const Spec& s, const GenOptions& opt) {
    static const bool vgProf = std::getenv("VG_PROF") != nullptr;
    auto vgT0 = std::chrono::high_resolution_clock::now();
    auto vgMark = [&](const char* what) {
        if (!vgProf) return;
        auto t = std::chrono::high_resolution_clock::now();
        std::fprintf(stderr, "  %-10s %7.1f ms\n", what, std::chrono::duration<double, std::milli>(t - vgT0).count());
        vgT0 = t;
    };
    VehicleMesh out;
    if (kit.bodies.empty()) return out;
    const KBody* Bp = &kit.bodies[std::min<int>(s.geti(P_BODY), int(kit.bodies.size()) - 1)];
    std::shared_ptr<const KBody> genBody;   // keeps a runtime generated body alive for this build
    // the first use of a lamp costs as much as the body: it is made at the same time
    std::string lampErr;
    std::future<std::shared_ptr<const LampBuild>> lampJob;
    if (opt.runtimeBody && !opt.recipeBase) lampJob = std::async(std::launch::async, [&] { return lampForCar(s.geti(P_HEADLAMP), carLamp(s), opt.lod, &lampErr); });
    if (opt.runtimeBody) {
        if (opt.recipeBase) {
            // what the bend field has no term for (style, tyres, box, fenders...) has to be generated even during a drag
            Spec rb = *opt.recipeBase;
            for (int p = 0; p < P_COUNT; ++p) if (recipeOnly(p)) rb.q[p] = s.q[p];
            rb.q[P_BODY] = s.q[P_BODY];
            genBody = generatedBody(kit, rb, opt.lod, opt.lampError);
        } else genBody = generatedBody(kit, s, opt.lod, opt.lampError);
        if (genBody) Bp = genBody.get();
    }
    const KBody& B = *Bp;
    out.curbMassKg = B.curbMassKg;
    const KWheel* W = kit.wheels.empty() ? nullptr : &kit.wheels[std::min<int>(s.geti(P_WHEEL), int(kit.wheels.size()) - 1)];
    const float* A = B.anchors;

    vgMark("stage0");
    // ---- 1. Self-adjusting global proportion solver (keeps ratios within believable automotive envelopes)
    float zF = B.hubs[0][2], zR = B.hubs[2][2], aF = A[A_ARCH_F], aR = A[A_ARCH_R];
    float DW = std::max(0.45f, B.tyreR[0] + B.tyreR[1]);
    float baseWB = std::max(1.5f, zF - zR);
    float baseFOH = std::max(0.3f, A[A_NOSE_Z] - zF);
    float baseROH = std::max(0.3f, zR - A[A_TAIL_Z]);
    float baseH = std::max(0.9f, A[A_ROOF_Y]);
    float belt = A[A_BELT_Y];

    // a body generated from its recipe already has the proportions and region shapes in its geometry
    auto sv = [&](int p) { return (B.recipeShaped && recipeSlider(p)) ? s.get(p) - B.baked[p] : s.get(p); };
    float kW = 1.f + sv(P_WHEELBASE);
    float kF = 1.f + sv(P_FRONT_OH);
    float kR = 1.f + sv(P_REAR_OH);
    float kRoof = 1.f + sv(P_ROOF);

    // Enforce golden wheelbase-to-wheel-diameter envelope [3.20, 4.70]
    float midSpan = std::max(0.25f, baseWB - 2.f * (aF + aR) * 0.5f);
    float targetWB = baseWB + (kW - 1.f) * midSpan;
    float minWB = 3.20f * DW, maxWB = 4.70f * DW;
    if (!B.recipeShaped && targetWB < minWB) kW = 1.f + (minWB - baseWB) / midSpan;
    if (!B.recipeShaped && targetWB > maxWB) kW = 1.f + (maxWB - baseWB) / midSpan;

    // Enforce roof-height-to-wheel-diameter envelope [1.56, 2.72]
    float greenH = std::max(0.20f, baseH - belt);
    float targetH = belt + greenH * kRoof;
    if (!B.recipeShaped && targetH < 1.56f * DW) kRoof = std::max(0.75f, (1.56f * DW - belt) / greenH);
    if (!B.recipeShaped && targetH > 2.72f * DW) kRoof = std::min(1.30f, (2.72f * DW - belt) / greenH);

    Bend bend;
    bend.sx = 1.f + sv(P_WIDTH);
    const float band = 0.16f;
    auto zSlope = [&](float z) {
        float front = Bend::smooth(zF + aF, zF + aF + band, z);
        float rear = 1.f - Bend::smooth(zR - aR - band, zR - aR, z);
        float mid = Bend::smooth(zR + aR, zR + aR + band, z) * (1.f - Bend::smooth(zF - aF - band, zF - aF, z));
        return 1.f + (kF - 1.f) * front + (kR - 1.f) * rear + (kW - 1.f) * mid;
    };
    Bend::build(bend.fz, bend.sz, A[A_TAIL_Z] - 0.7f, A[A_NOSE_Z] + 0.7f, 0.5f * (zF + zR), 0.5f * (zF + zR), zSlope, bend.z0, bend.dz);
    auto ySlope = [&](float y) { return 1.f + (kRoof - 1.f) * Bend::smooth(belt - 0.04f, belt + 0.12f, y); };
    Bend::build(bend.gy, bend.sy, -0.3f, A[A_ROOF_Y] + 0.7f, 0, 0, ySlope, bend.y0, bend.dy);

    float ride = s.get(P_RIDE);
    ride = std::max(-A[A_RIDE_DOWN], std::min(A[A_RIDE_UP], ride));
    bend.rideDy = ride;
    (void)baseFOH; (void)baseROH;

    vgMark("stage1");
    // ---- 2. Coupled region & silhouette field
    ShapeBody sb = makeShapeBody(B);
    ShapeField field;
    float vals[P_REGION_COUNT];
    bool anyRegion = false;
    for (int i = 0; i < P_REGION_COUNT; ++i) { vals[i] = sv(P_REGION_FIRST + i); anyRegion |= vals[i] != 0.f; }
    if (B.hasShape && (anyRegion || !B.recipeShaped)) {   // a recipe body carries its own region shapes: only a difference is bent on
        if (B.shapeL.empty()) B.shapeL = ShapeField::measure(sb);
        field.build(sb, vals, &B.shapeL);
    }
    bool shaped = !field.empty() || bend.sx != 1.f || kF != 1.f || kR != 1.f || kW != 1.f || kRoof != 1.f || bend.rideDy != 0.f;

    vgMark("stage2");
    // ---- 3. Materials: body, wheel, and active modular parts
    out.materials = B.mats;
    const int fasciaMatBase = int(out.materials.size());      // right behind the body's own: the cached cuts carry these numbers
    if (B.seams.ok) { auto fm = fasciaMaterials(); out.materials.insert(out.materials.end(), fm.begin(), fm.end()); }
    size_t wheelMatBase = out.materials.size();
    if (W) out.materials.insert(out.materials.end(), W->mats.begin(), W->mats.end());

    const KMod* chosenMods[MS_COUNT] = {};
    size_t modMatBase[MS_COUNT] = {};
    if (B.hasBays) {
        for (int slot = 0; slot < MS_COUNT; ++slot) {
            if (slot == MS_HEADLAMP || slot == MS_GRILLE || kit.mods[slot].empty()) continue;
            if (B.seams.ok && (slot == MS_BUMPER_F || slot == MS_BUMPER_R)) continue;   // these are built and cut in below
            if (B.seams.ok && B.endR.np > 2 && slot == MS_TAILLAMP) continue;             // drawn on the car's own tail (vk_taillamp)
            int idx = std::max(0, std::min(s.geti(modSlotParam(slot)), int(kit.mods[slot].size()) - 1));
            const KMod& M = kit.mods[slot][idx];
            if (M.flags & MODF_EMPTY) continue;
            chosenMods[slot] = &M;
            modMatBase[slot] = out.materials.size();
            out.materials.insert(out.materials.end(), M.mats.begin(), M.mats.end());
        }
    }
    const bool ownTail = B.seams.ok && B.endR.np > 2;
    const int tailMatBase = int(out.materials.size());
    if (ownTail) { auto tm = tailLampMaterials(); out.materials.insert(out.materials.end(), tm.begin(), tm.end()); }
    // on a generated body the spoiler is made to measure (vk_spoiler); the kit's module only names the design
    gen::SpoilerMats spMats;
    const int spKind = opt.runtimeBody && chosenMods[MS_SPOILER] ? std::min(s.geti(P_SPOILER), int(gen::SP_ROOF)) : 0;
    const bool ownMirror = B.seams.ok && chosenMods[MS_MIRROR];
    MirrorMats miMats;
    if (ownMirror) { miMats.base = int(out.materials.size()); auto mm = mirrorMaterials(); out.materials.insert(out.materials.end(), mm.begin(), mm.end()); }
    if (spKind || ownMirror) {
        auto pick = [&](const char* name) {
            for (size_t i = 0; i < out.materials.size(); ++i) if (out.materials[i].name == name) return int(i);
            for (auto& slot : kit.mods) for (auto& md : slot) for (auto& mt : md.mats) if (mt.name == name) { out.materials.push_back(mt); return int(out.materials.size()) - 1; }
            return 0;
        };
        spMats.paint = pick(spKind == gen::SP_ROOF && s.geti(P_TWOTONE) == 1 ? "Paint_Body_2" : "Paint_Body"); spMats.carbon = pick("Carbon_Fibre"); spMats.black = pick("Plastic_Black_Gloss");
        miMats.paint = pick("Paint_Body"); miMats.black = spMats.black;
    }
    // the headlamp: a far atölyesi lamp fitted to the skin of the nose
    GrilleMount grille;
    int grilleMatBase = int(out.materials.size());
    float grilleShrink = 1.f, grilleNarrow = 1.f;      // narrow: a drawn grille makes room for the lamps beside it
    const Drawing* own = drawn(s);
    const bool hiddenLamps = !(own && own->hasGrille) && grilleHidesLamps(s.geti(P_GRILLE)) && B.wideGrille.valid;
    auto remountGrille = [&]() { grille = mountGrille(s.geti(P_GRILLE), hiddenLamps ? B.wideGrille : B.bays[BAY_GRILLE], s.get(P_GRILLE_W) + (grilleNarrow - 1.f) / 0.3f, s.get(P_GRILLE_H), s.get(P_GRILLE_Y), grilleShrink, opt.lod, B.seams.noseEdge, own); };
    if (B.hasBays && B.bays[BAY_GRILLE].valid) {
        remountGrille();
        auto gm = grilleMaterials(s.geti(P_GRILLE), own);
        if (grille.ok) out.materials.insert(out.materials.end(), gm.begin(), gm.end());
    }
    LampMount lamp;
    LampLayout2 ll;
    int lampMatBase = int(out.materials.size());
    if (B.hasBays && B.bays[BAY_HEADLAMP].valid && !hiddenLamps) {
        ll.size = s.get(P_HEAD_SIZE); ll.x = s.get(P_HEAD_X); ll.y = s.get(P_HEAD_Y); ll.slant = s.get(P_HEAD_SLANT);
        if (grille.ok && !(own && own->hasLampBox)) ll.grilleEdge = grille.halfW;
        ll.snug = B.seams.noseEdge;
        if (own && own->hasLampBox) { ll.box = own->lampBox; ll.edge = own->lampEdge; }
        auto lb = lampJob.valid() ? lampJob.get() : lampForCar(s.geti(P_HEADLAMP), carLamp(s), opt.lod, &lampErr);
        if (opt.lampError && opt.lampError->empty()) *opt.lampError = lampErr;
        lamp = mountLamp(std::move(lb), B.bays[BAY_HEADLAMP], ll);
        if (lamp.ok) out.materials.insert(out.materials.end(), lamp.build->mesh.materials.begin(), lamp.build->mesh.materials.end());
        else if (opt.lampError && opt.lampError->empty()) *opt.lampError = "far bu burna sığmıyor";
    }
    recolour(out.materials, s);

    // Track host hinges in rest space (before shaping) so modular hood/spoiler/mirror parts inherit exact hinges!
    struct HingeInfo { bool found = false; int kind = PK_STATIC; float pivot[3] = {}, axis[3] = {0, 1, 0}, openAngle = 0; };
    HingeInfo hoodHinge, trunkHinge, doorLHinge, doorRHinge;
    for (const KPart& kp : B.parts) {
        if (kp.kind == PK_HOOD && !hoodHinge.found) {
            hoodHinge = {true, PK_HOOD, {kp.pivot[0], kp.pivot[1], kp.pivot[2]}, {kp.axis[0], kp.axis[1], kp.axis[2]}, kp.openAngle};
        } else if (kp.kind == PK_TRUNK && !trunkHinge.found) {
            trunkHinge = {true, PK_TRUNK, {kp.pivot[0], kp.pivot[1], kp.pivot[2]}, {kp.axis[0], kp.axis[1], kp.axis[2]}, kp.openAngle};
        } else if (kp.kind == PK_DOOR) {
            if (kp.name.find("Door_F_L") != std::string::npos)
                doorLHinge = {true, PK_DOOR, {kp.pivot[0], kp.pivot[1], kp.pivot[2]}, {kp.axis[0], kp.axis[1], kp.axis[2]}, kp.openAngle};
            else if (kp.name.find("Door_F_R") != std::string::npos)
                doorRHinge = {true, PK_DOOR, {kp.pivot[0], kp.pivot[1], kp.pivot[2]}, {kp.axis[0], kp.axis[1], kp.axis[2]}, kp.openAngle};
        }
    }

    auto transformHinge = [&](Part& p) {
        float pv[3] = {p.pivot[0], p.pivot[1], p.pivot[2]};
        field.applyDir(pv, p.axis);
        field.apply(p.pivot, nullptr);
        float pv2[3] = {p.pivot[0], p.pivot[1], p.pivot[2]};
        bend.applyDir(pv2, p.axis);
        bend.apply(p.pivot, nullptr);
    };

    auto mapFnBody = [&](const float* q, float* o, float* Jo) {
        float d[3], G[9], D[3];
        field.eval(q, d, G);
        for (int c = 0; c < 3; ++c) o[c] = q[c] + d[c];
        bend.slopes(o, D);
        for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) Jo[3 * r + c] = D[r] * (G[3 * r + c] + (r == c ? 1.f : 0.f));
        bend.apply(o, nullptr);
    };

    float tol = opt.refineTol > 0 ? opt.refineTol * float(1 << std::min(1, std::max(0, opt.lod))) : 0;   // LOD2 and up bend as finely as LOD1

    vgMark("stage3");
    // ---- 4. Body parts
    // Cutting the lamp and grille openings and taking bumpers and fenders out of the shell is by far the slowest step
    // and depends only on the body, the LOD and the lamp / grille choice and layout, never on the shape sliders (the
    // cut is made in the rest shape): the cut sheets are kept for the next build.
    CutCacheEntry cutE;
    bool haveCut = false;
    auto meshOf = [&](const KPart& kp, Part& p) { if (kp.decoded) { p = *kp.decoded; return true; } return decodeMesh(kp.mesh, opt.lod, p); };
    const KPart *kBody = nullptr, *kBed = nullptr;
    for (const KPart& kp : B.parts) if (kp.kind == PK_STATIC && kp.category == KC_EXTERIOR) { if (kp.name == "Body") kBody = &kp; if (kp.name == "Bed") kBed = &kp; }
    if (kBody && (lamp.ok || grille.ok || B.seams.ok)) {
        std::vector<uint8_t> key;
        const uint64_t kid = kit.cacheId;
        key.assign((const uint8_t*)&kid, (const uint8_t*)&kid + sizeof(kid));
        key.push_back(uint8_t(B.genKey ? 255 : &B - kit.bodies.data())); key.push_back(uint8_t(opt.lod));
        key.insert(key.end(), (const uint8_t*)&B.genKey, (const uint8_t*)&B.genKey + sizeof(B.genKey));
        for (int q : {P_HEADLAMP, P_HEAD_SIZE, P_HEAD_X, P_HEAD_Y, P_HEAD_SLANT, P_GRILLE, P_GRILLE_W, P_GRILLE_H, P_GRILLE_Y, P_BUMPER_F, P_BUMPER_R, P_BUMPER_KIND, P_INTAKE, P_DIFFUSER, P_PLATE}) key.push_back(s.q[q]);
        { const auto& l = carLamp(s); key.insert(key.end(), l.begin(), l.end()); }
        { const uint64_t mark = drawnMark(s); key.insert(key.end(), (const uint8_t*)&mark, (const uint8_t*)&mark + sizeof(mark)); }
        CutCacheEntry& e = cutE;
        if (cutCacheGet(key, e)) {
            lamp = e.lamp; grille = e.grille; ll.shrink = e.lampShrink; grilleShrink = e.grilleShrink; haveCut = true;
            if (opt.lampError && !e.err.empty()) *opt.lampError = e.err;
        } else if (meshOf(*kBody, e.body)) {
            Part& p = e.body;
            p.name = "Body";
            std::string errs;
            PanelSeams seams = B.seams;
            seams.wideFace = own && (own->hasGrille || own->hasLampBox);
            if (lamp.ok) {
                // the cut can fail on an unlucky meeting of the lamp's outline and the sheet's triangles: a slightly
                // smaller lamp meets other triangles
                std::string why, first;
                int lampTries = 0;
                const bool placed = ll.box != nullptr;      // a drawn lamp keeps its size and comes down from under the bonnet's edge
                std::vector<int> outer; for (size_t i = 0; i < B.mats.size(); ++i) if (B.mats[i].name == "Paint_Body" || B.mats[i].name == "Paint_Body_2") outer.push_back(int(i));
                const float hungEdge = ll.edge; const bool hung = placed && hungEdge >= 0;   // ... or, hung from that edge, in from the corner of the nose
                for (; !cutBodyForLamp(p, lamp, &why, outer) && lampTries < (hung ? 60 : placed ? 28 : 9); ++lampTries) {
                    if (first.empty()) first = why;
                    if (hung) { ll.edge = hungEdge + 0.010f * float((lampTries + 1) % 3); if (lampTries % 3 == 2) ll.inwards += 0.004f; if (lampTries % 9 == 8) ll.shrink *= 0.98f; lamp = mountLamp(lamp.build, B.bays[BAY_HEADLAMP], ll); continue; }
                    ll.shrink *= placed ? 0.997f : 0.983f; if (lampTries > 0) ll.drop += placed ? 0.004f : 0.003f;
                    lamp = mountLamp(lamp.build, B.bays[BAY_HEADLAMP], ll);
                }
                vgMark(lampTries ? "lampcut (retried)" : "lampcut");
                if (!lamp.ok) errs = why + ", önce: " + first;
                else if (hung && ll.inwards > 0.025f) errs = "far " + std::to_string(int(ll.inwards * 1000 + 0.5f)) + " mm içeri, önce: " + first;
                else if (placed && !hung && lampTries > 1) errs = "far " + std::to_string(int(ll.drop * 1000 + 0.5f)) + " mm indi, önce: " + first;
            }
            if (grille.ok && B.seams.ok) {      // the fenders' inner seam (vk_panels) may not run through the grille: a wide one gets narrower
                const float lim = fenderInner(seams, seams.hoodFront[2]) - 0.016f;
                auto wide = [&] { float w = 0; for (auto& L : grille.cut) for (auto& q : L) w = std::max(w, std::fabs(q[0])); return w; };
                for (int tries = 0; grille.ok && wide() > lim && tries < 24; ++tries) { grilleShrink *= std::max(0.90f, lim / wide()); remountGrille(); }
            }
            if (grille.ok && lamp.ok && own && own->hasGrille) {      // metal between a drawn grille and the lamps, whatever the lamps had to do to fit
                auto tight = [&] {      // the widest the grille may be, as a share of what it is
                    float k = 1;
                    for (auto& G : grille.cut) for (auto& g : G) if (g[0] > 0.02f) for (auto& L : lamp.cut) for (size_t i = 0; i < L.size(); ++i) {
                        const auto &a = L[i], &b = L[(i + 1) % L.size()]; const float y0 = std::min(a[1], b[1]) - 0.022f, y1 = std::max(a[1], b[1]) + 0.022f;
                        if (g[1] > y0 && g[1] < y1) k = std::min(k, (std::min(a[0], b[0]) - 0.030f) / g[0]);
                    }
                    return k;
                };
                for (int t = 0; t < 4; ++t) { const float k = tight(); if (k > 0.999f || k < 0.3f) break; grilleNarrow *= k; remountGrille(); }
            }
            if (grille.ok) {
                std::string why;
                for (int tries = 0; !cutBodyForGrille(p, grille, &why) && tries < 6; ++tries) { grilleShrink *= 0.987f; remountGrille(); }
                vgMark("grillecut");
                if (!grille.ok) errs = "ızgara: " + why;
            }
            if (B.seams.ok) {
                std::vector<std::vector<std::array<float, 3>>> loops;
                float yLow = B.seams.yNose;
                if (lamp.ok) for (size_t l = 0; l < lamp.cut.size(); ++l) {
                    loops.emplace_back();
                    // Use the same measured rim as Bay_Headlamp_L, not the
                    // interpolated nose grid. The latter can miss a crease.
                    for (size_t i = 0; i < lamp.cut[l].size(); ++i) {
                        const auto& q = lamp.cut[l][i];
                        loops.back().push_back({q[0], q[1], lamp.skinZ[0][l][i]});
                        yLow = std::min(yLow, q[1]);
                    }
                }
                if (grille.ok) for (auto& L : grille.cut) for (auto& q : L) yLow = std::min(yLow, q[1]);
                PanelMats pm;
                for (size_t i = 0; i < B.mats.size(); ++i) {
                    const std::string& n = B.mats[i].name; int k = int(i);
                    if (n == "Paint_Body") pm.paint = k; else if (n == "Paint_Body_2") pm.paint2 = k; else if (n == "Door_Jamb_Paint") pm.jamb = k;
                    else if (n == "Panel_Gap") pm.gap = k; else if (n == "Panel_Frame") pm.frame = k;
                }
                bool bed = kBed && meshOf(*kBed, e.bed);
                const PanelSeams& S = seams;
                const int df = s.geti(P_BUMPER_F), kind = s.geti(P_BUMPER_KIND), wish = kind ? kind - 1 : own && own->hasFront ? own->front.band : fasciaBand(df);
                SeamPlan plan = planSeams(S, loops, yLow, wish < 0 ? S.band : wish == 1, own ? own->front.seam : 0, own ? own->rear.seam : 0);
                splitPanels(p, bed ? &e.bed : nullptr, plan, pm, e.panel);
                vgMark("split");
                // ---- the designs of both bumpers
                float yLamp = 1e9f, yGrille = 1e9f, h = S.yNose - S.yChin;
                for (auto& L : loops) for (auto& q : L) yLamp = std::min(yLamp, q[1]);
                if (grille.ok) for (auto& L : grille.cut) for (auto& q : L) yGrille = std::min(yGrille, q[1]);
                float cap = plan.band ? plan.yBand : 1e9f;
                FasciaFit ff;
                ff.archEnd = S.zF + S.archF;
                ff.guide = &B.endF; ff.lod = opt.lod; ff.size = s.get(P_INTAKE); ff.work = 0.5f + 0.5f * s.get(P_FACE); ff.plate = s.geti(P_PLATE) == 1; ff.grilleHalf = grille.ok ? grille.halfW : 0;
                ff.yTopCentre = std::min({cap - 0.026f, yGrille - 0.030f, S.yChin + 0.50f * h});
                ff.yTopSide = std::min({cap - 0.026f, yLamp - 0.030f, S.yChin + 0.64f * h});
                ff.yLamp = yLamp < 1e3f ? yLamp : 0;
                if (own && own->hasFront) ff.own = &own->front;
                ff.yCover = plan.band ? plan.yBand : std::min(yGrille + 0.05f, S.yChin + 0.60f * h);
                bool okF = true, okR = true;
                auto turn = [](Part& q) { for (auto& v : q.verts) { v.pos[0] = -v.pos[0]; v.pos[2] = -v.pos[2]; v.nrm[0] = -v.nrm[0]; v.nrm[2] = -v.nrm[2]; } };
                FasciaFit fr;
                fr.archEnd = -S.zR + S.archR;
                if (own && own->hasRear) fr.own = &own->rear;
                ff.letters = fr.letters = opt.plateLetters;
                fr.guide = &B.endR; fr.lod = opt.lod; fr.size = s.get(P_DIFFUSER); fr.work = ff.work; fr.plate = s.geti(P_PLATE) <= 1;
                fr.yTopCentre = fr.yTopSide = plan.ry1 - 0.028f; fr.yCover = plan.ry1;
                for (const KPart& kp : B.parts) if (kp.category == KC_UNDERBODY || kp.category == KC_INTERIOR) {      // the load bed and the boot floor stand behind a cover too
                    Part u; if (!meshOf(kp, u)) continue;
                    for (size_t i = 0; i + 2 < u.indices.size(); i += 3) {
                        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
                        for (size_t k = 0; k < 3; ++k) { const float* q = u.verts[u.indices[i + k]].pos; for (int c = 0; c < 3; ++c) { lo[c] = std::min(lo[c], q[c]); hi[c] = std::max(hi[c], q[c]); } }
                        if (hi[2] > S.zF + 0.2f) ff.behind.push_back({lo[0], hi[0], lo[1], hi[1], hi[2]});
                        if (lo[2] < S.zR - 0.2f) fr.behind.push_back({-hi[0], -lo[0], lo[1], hi[1], -lo[2]});
                    }
                }
                Part& back = e.panel[PN_BUMPER_R];
                gen::parallelTasks(2, [&](int end) {
                    if (end == 0) { okF = buildFascia(false, df, ff, e.panel[PN_BUMPER_F], fasciaMatBase, pm, e.trim[0], nullptr); return; }
                    turn(back);
                    okR = buildFascia(true, s.geti(P_BUMPER_R), fr, back, fasciaMatBase, pm, e.trim[1], &e.pipes);
                    turn(back); for (auto& q : e.trim[1]) turn(q);
                });
                if (!okF) errs = "ön tampon açıklıkları kesilemedi";
                if (!okR) errs = "arka tampon açıklıkları kesilemedi";
                for (auto& q : e.pipes) q[2] = -q[2];
                vgMark("bumpers");
            }
            if (opt.lampError && !errs.empty()) *opt.lampError = errs;
            if (std::getenv("DBG_LAMP") && !errs.empty()) std::fprintf(stderr, "CUT %s\n", errs.c_str());
            e.lamp = lamp; e.grille = grille; e.lampShrink = ll.shrink; e.grilleShrink = grilleShrink; e.err = errs;
            CutCacheEntry copy = e;
            cutCachePut(key, std::move(copy));
            haveCut = true;
        }
    }
    KPart panelPart; panelPart.kind = PK_STATIC; panelPart.category = KC_EXTERIOR;
    for (int c = 0; c < 3; ++c) { panelPart.pivot[c] = 0; panelPart.axis[c] = c == 1 ? 1.f : 0.f; }
    std::vector<std::pair<const KPart*, Part*>> todo;      // with the cut mesh where there is one
    for (const KPart& kp : B.parts) {
        if (kp.category >= 3) continue;
        if (kp.category == KC_INTERIOR && !opt.interior) continue;
        if (kp.category == KC_UNDERBODY && !opt.underbody) continue;
        todo.push_back({&kp, haveCut && &kp == kBody ? &cutE.body : haveCut && &kp == kBed && !cutE.bed.indices.empty() ? &cutE.bed : nullptr});
    }
    if (haveCut) {
        for (Part& q : cutE.panel) if (!q.indices.empty()) todo.push_back({&panelPart, &q});
        for (auto& t : cutE.trim) for (Part& q : t) if (!q.indices.empty()) todo.push_back({&panelPart, &q});
    }
    std::vector<Part> bent(todo.size());         // bent side by side, kept in order
    std::vector<char> made(todo.size(), 0);
    gen::parallelTasks(int(todo.size()), [&](int ti) {
        auto& job = todo[size_t(ti)];
        const KPart& kp = *job.first;
        Part p;
        if (job.second) p = std::move(*job.second);
        else if (!meshOf(kp, p)) return;
        if (&kp != &panelPart) p.name = kp.name;
        p.kind = kp.kind; p.openAngle = kp.openAngle;
        std::vector<float> rest;
        if (shaped) {
            mapPart(p, mapFnBody, tol, 16, rest);
        } else {
            rest.resize(p.verts.size() * 3);
            for (size_t i = 0; i < p.verts.size(); ++i) std::memcpy(&rest[3 * i], p.verts[i].pos, 12);
        }
        for (size_t i = 0; i < p.verts.size(); ++i) {
            Vertex& v = p.verts[i];
            v.uv[0] = 0;
            v.uv[1] = float(kp.category == KC_INTERIOR ? int(RG_INTERIOR) : (B.hasShape ? shapeRegionAt(sb, &rest[3 * i]) : int(RG_SIDES)));
        }
        if (opt.keepRest) p.restPos.swap(rest);
        std::memcpy(p.pivot, kp.pivot, sizeof(p.pivot));
        std::memcpy(p.axis, kp.axis, sizeof(p.axis));
        transformHinge(p);
        bent[size_t(ti)] = std::move(p); made[size_t(ti)] = 1;
    });
    for (size_t i = 0; i < bent.size(); ++i) if (made[i]) out.parts.push_back(std::move(bent[i]));

    vgMark("stage4");
    // ---- 5. Conformal modular parts (v3+ kits): collision-free layout solver + C1 surface patch + global diffeomorphism
    if (B.hasBays) {
        float ts = s.get(P_TAILL_SIZE), ty = s.get(P_TAILL_Y), tx = s.get(P_TAILL_X);


        auto layoutForSlot = [&](int slot, const KMod& M) -> BayLayout {
            BayLayout L{};
            switch (slot) {
            case MS_TAILLAMP:
                if (M.flags & MODF_FULL_WIDTH) {
                    L.su = 1.f;
                    L.sv = 1.f + 0.18f * ts;
                    L.cv = 0.16f * ty;
                } else {
                    L.su = 1.f + 0.18f * ts;
                    L.sv = 1.f + 0.18f * ts;
                    L.cu = 0.15f * tx;
                    L.cv = 0.16f * ty;
                }
                if (B.seams.ok && !kBed) {      // larger lamps on generated tails, grown away from the bumper seam and the corner
                    const float gu = (M.flags & MODF_FULL_WIDTH) ? 0.f : 0.24f, gv = 0.30f;
                    L.su += gu; L.cu -= gu; L.sv += gv; L.cv += gv;
                }
                break;
            default:
                break;
            }
            return L;
        };

        auto regionForSlot = [](int slot) -> int {
            switch (slot) {
            case MS_HEADLAMP: return RG_HEADLAMPS;
            case MS_GRILLE:
            case MS_BUMPER_F: return RG_NOSE;
            case MS_BUMPER_R:
            case MS_SPOILER:  return RG_TAIL;
            case MS_TAILLAMP: return RG_TAILLAMPS;
            case MS_HOOD:     return RG_HOOD;
            case MS_MIRROR:   return RG_GREENHOUSE;
            default:          return RG_SIDES;
            }
        };

        auto bayForSlot = [&](int slot, const KMod& M) -> const BayPatch* {
            int bid = BAY_GRILLE;
            switch (slot) {
            case MS_HEADLAMP: bid = BAY_HEADLAMP; break;
            case MS_GRILLE:   bid = BAY_GRILLE; break;
            case MS_BUMPER_F: bid = BAY_BUMPER_F; break;
            case MS_BUMPER_R: bid = BAY_BUMPER_R; break;
            case MS_TAILLAMP: bid = ((M.flags & MODF_FULL_WIDTH) && B.bays[BAY_TAILBAR].valid) ? BAY_TAILBAR : BAY_TAILLAMP; break;
            case MS_HOOD:     bid = BAY_HOOD; break;
            case MS_SPOILER:
                if ((M.flags & MODF_ROOF_MOUNT) && B.bays[BAY_SPOILER_ROOF].valid) bid = BAY_SPOILER_ROOF;
                else if (B.bays[BAY_SPOILER_DECK].valid) bid = BAY_SPOILER_DECK;
                else bid = BAY_SPOILER_ROOF;
                break;
            case MS_MIRROR:   bid = BAY_MIRROR; break;
            }
            return B.bays[bid].valid ? &B.bays[bid] : nullptr;
        };

        std::vector<Part> fitted[3];
        gen::parallelTasks(3, [&](int side) { if (side < 2) lampParts(lamp, side, lampMatBase, fitted[side]); else grilleParts(grille, grilleMatBase, fitted[side]); });
        std::vector<std::pair<Part*, int>> fit;
        for (int side = 0; side < 3; ++side) for (Part& p : fitted[side]) fit.push_back({&p, side});
        gen::parallelTasks(int(fit.size()), [&](int fi) {
            {
                Part& p = *fit[size_t(fi)].first; const int side = fit[size_t(fi)].second;
                std::vector<float> rest;
                if (shaped) mapPart(p, mapFnBody, tol, 16, rest);
                else { rest.resize(p.verts.size() * 3); for (size_t i = 0; i < p.verts.size(); ++i) std::memcpy(&rest[3 * i], p.verts[i].pos, 12); }
                for (auto& v : p.verts) { v.uv[0] = 0; v.uv[1] = float(side < 2 ? RG_HEADLAMPS : RG_NOSE); }
                if (opt.keepRest) p.restPos.swap(rest);
                p.kind = PK_STATIC;
            }
        });
        for (auto& f : fit) out.parts.push_back(std::move(*f.first));

        BayLayout identLay{};
        std::vector<std::function<Part()>> modJobs;
        for (int slot = 0; slot < MS_COUNT; ++slot) {
            const KMod* M = chosenMods[slot];
            if (!M) continue;
            const BayPatch* bay = bayForSlot(slot, *M);
            if (!bay) continue;
            BayLayout lay = layoutForSlot(slot, *M);
            bool mirrored = (M->flags & MODF_MIRRORED) != 0 && !(M->flags & MODF_FULL_WIDTH);
            int reg = regionForSlot(slot);

            const bool made = (slot == MS_SPOILER && spKind) || (slot == MS_MIRROR && ownMirror);
            for (const KPart& kp : M->parts) {
                if (made && &kp != &M->parts.front()) break;
                auto baseM = std::make_shared<Part>();
                if (made) {
                    static const double fine[4] = {1.0, 1.5, 2.2, 3.4}; const double fi = fine[std::max(0, std::min(3, opt.lod))];
                    *baseM = slot == MS_MIRROR ? buildMirror(s.geti(P_MIRROR), *bay, miMats, fi) : gen::buildSpoiler(spKind, *bay, spMats, fi);
                }
                else {
                    if (!decodeMesh(kp.mesh, opt.lod, *baseM)) continue;
                    for (auto& sm : baseM->submeshes) sm.material += int(modMatBase[slot]);
                }

                int sides = mirrored ? 2 : 1;
                for (int side = 0; side < sides; ++side) modJobs.push_back([&, baseM, bay, lay, mirrored, made, reg, side, kpp = &kp] {
                    const KPart& kp = *kpp; const Part& baseP = *baseM;
                    bool rightSide = (side == 1);
                    Part p = baseP;
                    p.name = kp.name + (mirrored ? (rightSide ? "_R" : "_L") : "");

                    // Store factory rest 3D positions (for sweep.cpp keepRest) AND active layout 3D positions
                    std::vector<float> factoryRest(p.verts.size() * 3);
                    if (made) for (size_t i = 0; i < p.verts.size(); ++i) { if (rightSide) { p.verts[i].pos[0] = -p.verts[i].pos[0]; p.verts[i].nrm[0] = -p.verts[i].nrm[0]; } std::memcpy(&factoryRest[3 * i], p.verts[i].pos, 12); }
                    else for (size_t i = 0; i < p.verts.size(); ++i) {
                        float uvw[3] = {baseP.verts[i].pos[0], baseP.verts[i].pos[1], baseP.verts[i].pos[2]};
                        float nuvw[3] = {baseP.verts[i].nrm[0], baseP.verts[i].nrm[1], baseP.verts[i].nrm[2]};
                        float fp[3], fn[3], ap[3], an[3];
                        evalBayPoint(*bay, identLay, uvw, nuvw, fp, fn);
                        if (lay.isIdentity()) {
                            std::memcpy(ap, fp, 12); std::memcpy(an, fn, 12);
                        } else {
                            evalBayPoint(*bay, lay, uvw, nuvw, ap, an);
                        }
                        if (rightSide) { fp[0] = -fp[0]; ap[0] = -ap[0]; an[0] = -an[0]; }
                        std::memcpy(&factoryRest[3 * i], fp, 12);
                        std::memcpy(p.verts[i].pos, ap, 12);
                        std::memcpy(p.verts[i].nrm, an, 12);
                    }
                    if (rightSide) {
                        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) std::swap(p.indices[i + 1], p.indices[i + 2]);
                    }

                    // Now deform through the exact same global diffeomorphism (ShapeField + Bend) as the host body!
                    // Note: tol=0 for compact modular parts avoids adding vertices without factoryRest entries while
                    // their triangles are already fine (<3-5 cm).
                    std::vector<float> preShapeRest;
                    if (shaped) {
                        mapPart(p, mapFnBody, 0.f, 0, preShapeRest);
                    }
                    for (auto& v : p.verts) { v.uv[0] = 0; v.uv[1] = float(reg); }
                    if (opt.keepRest) p.restPos.swap(factoryRest);

                    // Inherit host hinge so hood scoops open with hood, spoilers with trunk/tailgate, mirrors with front doors!
                    HingeInfo hi{};
                    if (bay->hostKind == PK_HOOD && hoodHinge.found) hi = hoodHinge;
                    else if (bay->hostKind == PK_TRUNK && trunkHinge.found) hi = trunkHinge;
                    else if (bay->hostKind == PK_DOOR) hi = rightSide ? doorRHinge : doorLHinge;

                    p.kind = hi.found ? hi.kind : PK_STATIC;
                    std::memcpy(p.pivot, hi.pivot, 12);
                    std::memcpy(p.axis, hi.axis, 12);
                    p.openAngle = hi.openAngle;
                    if (hi.found) transformHinge(p);
                    return p;
                });
            }
        }
        if (ownTail) {
            TailLampFit tf; tf.tail = &B.endR; tf.yLow = B.seams.yTail; tf.gateX = B.seams.xGate; tf.bed = kBed != nullptr;
            tf.size = ts; tf.x = tx; tf.y = ty; tf.lod = opt.lod; tf.matBase = tailMatBase; tf.trim = s.geti(P_TAIL_TRIM); tf.lens = s.geti(P_TAIL_LENS);
            auto made = std::make_shared<std::vector<Part>>(buildTailLamps(s.geti(P_TAILLAMP), tf, own && own->hasTail ? &own->tail : nullptr));
            for (size_t i = 0; i < made->size(); ++i) modJobs.push_back([&, made, i] {
                Part p = std::move((*made)[i]); std::vector<float> rest;
                if (shaped) mapPart(p, mapFnBody, 0.f, 0, rest);
                else { rest.resize(p.verts.size() * 3); for (size_t k = 0; k < p.verts.size(); ++k) std::memcpy(&rest[3 * k], p.verts[k].pos, 12); }
                for (auto& v : p.verts) { v.uv[0] = 0; v.uv[1] = float(RG_TAILLAMPS); }
                if (opt.keepRest) p.restPos.swap(rest);
                if (p.kind == PK_TRUNK && trunkHinge.found) { std::memcpy(p.pivot, trunkHinge.pivot, 12); std::memcpy(p.axis, trunkHinge.axis, 12); p.openAngle = trunkHinge.openAngle; transformHinge(p); }
                else p.kind = PK_STATIC;
                return p;
            });
        }
        std::vector<Part> modParts(modJobs.size());
        gen::parallelTasks(int(modJobs.size()), [&](int i) { modParts[size_t(i)] = modJobs[size_t(i)](); });
        for (Part& p : modParts) out.parts.push_back(std::move(p));
    }

    vgMark("stage5");
    // ---- 6. Wheels: tyre + brake from the body, rim from the chosen design, self-adjusting track flushness
    float rimK = 1.f + s.get(P_WHEEL_SIZE);
    float userTrack = s.get(P_TRACK);
    for (int axle = 0; axle < 2; ++axle) {
        std::vector<Part>& dst = axle == 0 ? out.wheel : out.wheelRear;
        float R = B.tyreR[axle], rimR = B.rimR[axle];
        float kMax = (R - 0.035f) / rimR;
        float kMin = std::max(0.72f, 0.48f * R / rimR);
        float wish = rimK;
        if (own && own->hasForm) { wish = rimK * float(axle ? own->form.rimr : own->form.rimf) * R / rimR; kMin = 0.44f * R / rimR; }      // the drawing says how much of the wheel is tyre
        float k = std::max(kMin, std::min(wish, kMax));
        float disc = 0; for (const KPart& kp : B.parts) if (kp.category == 3 + axle && kp.kind == PK_WHEEL_FIXED && kp.decoded) for (auto& v : kp.decoded->verts) disc = std::max(disc, std::hypot(v.pos[1], v.pos[2]));
        // brakes go with the rim: small behind a small one, and they fill a large one as far as its barrel lets them
        const float brakes = own && own->hasForm ? std::min({1.24f, k * 1.08f, disc > 0 ? (0.862f * rimR * k - 0.010f) / disc : k * 1.02f}) : 1.f;
        for (const KPart& kp : B.parts) {
            if (kp.category != 3 + axle) continue;
            Part p;
            if (kp.decoded) p = *kp.decoded;
            else if (!decodeMesh(kp.mesh, opt.lod, p)) continue;
            p.name = kp.name; p.kind = kp.kind;
            if (kp.kind == PK_WHEEL_ROT) {
                for (auto& v : p.verts) {
                    float r = std::sqrt(v.pos[1] * v.pos[1] + v.pos[2] * v.pos[2]);
                    if (r < 1e-6f) continue;
                    if (r < rimR * 0.9f) { v.pos[1] *= brakes; v.pos[2] *= brakes; continue; }
                    float t = (R - r) / std::max(1e-4f, R - rimR);
                    float r2 = R - t * (R - rimR * k);
                    float sc = r2 / r;
                    v.pos[1] *= sc; v.pos[2] *= sc;
                    float hs = (R - rimR * k) / std::max(1e-4f, R - rimR);
                    v.nrm[0] /= std::max(0.3f, hs);
                    float l = std::sqrt(v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2]);
                    if (l > 1e-12f) for (float& c : v.nrm) c /= l; else { v.nrm[0] = 0; v.nrm[1] = 1; v.nrm[2] = 0; }
                }
            } else for (auto& v : p.verts) { v.pos[1] *= brakes; v.pos[2] *= brakes; }
            const bool tyre = kp.name.rfind("Tyre", 0) == 0;
            dst.push_back(std::move(p));
            if (dst.back().kind == PK_WHEEL_FIXED && dst.back().name.rfind("Caliper", 0) == 0) { int steel = 0; for (size_t i = 0; i < out.materials.size(); ++i) if (out.materials[i].name == "Alu_Satin") steel = int(i); Part d = caliperDetail(dst.back(), steel, opt.lod); if (!d.indices.empty()) dst.push_back(std::move(d)); }
            if (tyre) { Part wall = tyreWall(dst.back(), R, rimR * k, opt.lod); if (!wall.indices.empty()) dst.push_back(std::move(wall)); }
        }
        if (W) {
            Part rp;
            if (W->design >= 0) rp = buildRim(W->design, opt.lod);
            if (W->design >= 0 || decodeMesh(W->rim.mesh, opt.lod, rp)) {
                rp.name = "Rim"; rp.kind = PK_WHEEL_ROT;
                for (auto& sm : rp.submeshes) sm.material += int(wheelMatBase);
                float rs = rimR * k / W->radius;
                float ax = (B.rimX1[axle] - B.rimX0[axle]) / std::max(1e-4f, W->x1 - W->x0);
                for (auto& v : rp.verts) {
                    v.pos[0] = B.rimX0[axle] + (v.pos[0] - W->x0) * ax;
                    v.pos[1] *= rs; v.pos[2] *= rs;
                    v.nrm[0] /= ax; v.nrm[1] /= rs; v.nrm[2] /= rs;
                    float l = std::sqrt(v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2]);
                    if (l > 1e-12f) for (float& c : v.nrm) c /= l; else { v.nrm[0] = 0; v.nrm[1] = 1; v.nrm[2] = 0; }
                }
                // Caliper spoke clearance solver (monotone radial blend)
                float calR = 0, calX = 1e9f;
                for (auto& p : dst)
                    if (p.kind == PK_WHEEL_FIXED)
                        for (auto& v : p.verts) { calR = std::max(calR, std::sqrt(v.pos[1] * v.pos[1] + v.pos[2] * v.pos[2])); calX = std::min(calX, v.pos[0]); }
                if (calR > 0) {
                    float rx0 = 1e9f, maxX = -1e9f;
                    for (auto& v : rp.verts) {
                        rx0 = std::min(rx0, v.pos[0]);
                        if (std::sqrt(v.pos[1] * v.pos[1] + v.pos[2] * v.pos[2]) < calR + 0.012f) maxX = std::max(maxX, v.pos[0]);
                    }
                    float limit = calX - 0.004f;
                    if (maxX > limit && maxX > rx0 + 1e-4f) {
                        float c = std::max(0.2f, (limit - rx0) / (maxX - rx0));
                        for (auto& v : rp.verts) {
                            float r = std::sqrt(v.pos[1] * v.pos[1] + v.pos[2] * v.pos[2]);
                            float t = Bend::smooth(calR + 0.012f, calR + 0.045f, r);
                            float cc = c + (1 - c) * t;
                            v.pos[0] = rx0 + (v.pos[0] - rx0) * cc;
                            v.nrm[0] /= cc;
                            float l = std::sqrt(v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2]);
                            if (l > 1e-12f) for (float& q : v.nrm) q /= l;
                        }
                    }
                }
                dst.push_back(std::move(rp));
            }
        }
        for (auto& p : dst)
            for (auto& v : p.verts) {
                v.pos[0] *= bend.sx; v.nrm[0] /= bend.sx;
                float l = std::sqrt(v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2]);
                if (l > 1e-12f) for (float& c : v.nrm) c /= l; else { v.nrm[0] = 0; v.nrm[1] = 1; v.nrm[2] = 0; }
            }
    }
    out.wheelRadius = B.tyreR[0];
    out.wheelRadiusRear = B.tyreR[1];

    // Self-adjusting wheel track: sample actual outward fender flare displacement above each axle
    // so flared fenders automatically widen wheel track to keep an athletic flush stance!
    float autoFlareTrack[2] = {0.f, 0.f};
    if (!field.empty()) {
        for (int axle = 0; axle < 2; ++axle) {
            float probe[3] = {A[A_HALF_W] - 0.04f, B.hubs[axle * 2][1] + B.tyreR[axle] + 0.12f, B.hubs[axle * 2][2]};
            float d[3], G[9];
            field.eval(probe, d, G);
            autoFlareTrack[axle] = std::max(-0.015f, std::min(0.055f, d[0] * bend.sx * 0.80f));
        }
    }
    for (int k = 0; k < 4; ++k) {
        int axle = k / 2;
        float gapOut = A[axle == 0 ? A_GAP_OUT_F : A_GAP_OUT_R] * bend.sx;
        float gapIn  = A[axle == 0 ? A_GAP_IN_F  : A_GAP_IN_R] * bend.sx;
        float maxOut = std::max(0.f, gapOut + autoFlareTrack[axle] - 0.004f);
        float maxIn  = -std::max(0.f, gapIn - 0.010f);
        float tr = std::max(maxIn, std::min(maxOut, userTrack + autoFlareTrack[axle]));
        float p[3] = {B.hubs[k][0], B.hubs[k][1], B.hubs[k][2]};
        float y = p[1];
        bend.apply(p, nullptr);
        p[1] = y;   // wheels stay planted on y=0 ground!
        p[0] += (p[0] > 0 ? tr : -tr);
        WheelInstance& w = out.wheels[k];
        std::memcpy(w.pos, p, sizeof(p));
        w.leftSide = B.hubs[k][0] > 0;
        w.front = axle == 0;
    }
    for (auto s2 : B.sockets) {
        if (!cutE.pipes.empty() && s2.name.compare(0, 13, "SKT_Exhaust_0") == 0) for (int c = 0; c < 3; ++c) s2.pos[c] = c == 0 && s2.name.find("_R_") != std::string::npos ? -cutE.pipes[0][0] : cutE.pipes[0][size_t(c)];
        field.apply(s2.pos, nullptr); bend.apply(s2.pos, nullptr); out.sockets.push_back(s2); }
    for (auto s2 : B.screens) { field.apply(s2.centre, nullptr); bend.apply(s2.centre, nullptr); out.screens.push_back(s2); }
    for (auto* wp : {&out.wheel, &out.wheelRear})
        for (auto& p : *wp) for (auto& v : p.verts) { v.uv[0] = 0; v.uv[1] = float(RG_WHEELS); }
    // the spare wheel stands on the tailgate and opens with it
    if (s.geti(P_SPARE) == 1) for (size_t t = 0; t < out.parts.size(); ++t) if (out.parts[t].name == "Tailgate" && out.parts[t].kind == PK_TRUNK) {
        const Part& g = out.parts[t];
        float R = B.tyreR[1], yLo = 1e9f, yHi = -1e9f, w = 0;
        for (auto& v : g.verts) if (std::fabs(v.pos[0]) < 0.15f) { yLo = std::min(yLo, v.pos[1]); yHi = std::max(yHi, v.pos[1]); }
        if (yHi - yLo < 0.7f) break;      // a boot lid
        const float yc = std::max(yLo + 0.80f * R, std::min(yHi - 1.02f * R, yLo + 0.98f * R));
        float zs = 1e9f;                  // the outermost skin behind the wheel, bumper included
        for (auto& p : out.parts) if (p.name == "Tailgate" || p.name.rfind("Bumper", 0) == 0) for (auto& v : p.verts) if (std::hypot(v.pos[0], v.pos[1] - yc) < R + 0.02f) zs = std::min(zs, v.pos[2]);
        float in = -1e9f; for (auto& p : out.wheelRear) if (p.kind == PK_WHEEL_ROT) for (auto& v : p.verts) in = std::max(in, v.pos[0]), w = std::max(w, std::hypot(v.pos[1], v.pos[2]));
        const float zc = zs - 0.012f - in;
        Part sp; sp.name = "Spare_Wheel"; sp.kind = PK_TRUNK; std::memcpy(sp.pivot, g.pivot, 12); std::memcpy(sp.axis, g.axis, 12); sp.openAngle = g.openAngle;
        for (auto& p : out.wheelRear) if (p.kind == PK_WHEEL_ROT) {      // its outer side looks back
            Part q = p; for (auto& v : q.verts) for (float* a : {v.pos, v.nrm}) { const float x = a[0], z = a[2]; a[0] = -z; a[2] = x; }
            for (auto& v : q.verts) { v.pos[1] += yc; v.pos[2] += zc; }
            gen::appendPart(sp, q);
        }
        int dark = -1; for (size_t i = 0; i < out.materials.size(); ++i) if (out.materials[i].name == "Plastic_Black_Satin") { dark = int(i); break; }
        if (dark >= 0) {                  // carrier between tailgate and hub
            Part c; const float x = 0.11f, y = 0.11f, z0 = zs + 0.05f, z1 = zc + 0.02f;
            const float P[8][3] = {{-x, yc - y, z0}, {x, yc - y, z0}, {x, yc + y, z0}, {-x, yc + y, z0}, {-x * 0.7f, yc - y * 0.7f, z1}, {x * 0.7f, yc - y * 0.7f, z1}, {x * 0.7f, yc + y * 0.7f, z1}, {-x * 0.7f, yc + y * 0.7f, z1}};
            const int F[5][4] = {{0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}, {4, 5, 6, 7}};
            const float N[5][3] = {{0, -1, 0}, {1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, 0, -1}};
            for (int f = 0; f < 5; ++f) {
                const uint32_t b = uint32_t(c.verts.size());
                for (int k : F[f]) { Vertex v{}; std::memcpy(v.pos, P[k], 12); std::memcpy(v.nrm, N[f], 12); c.verts.push_back(v); }
                const float *a = P[F[f][0]], *q = P[F[f][1]], *r = P[F[f][2]]; const float u[3] = {q[0] - a[0], q[1] - a[1], q[2] - a[2]}, w2[3] = {r[0] - a[0], r[1] - a[1], r[2] - a[2]};
                const float d = (u[1] * w2[2] - u[2] * w2[1]) * N[f][0] + (u[2] * w2[0] - u[0] * w2[2]) * N[f][1] + (u[0] * w2[1] - u[1] * w2[0]) * N[f][2];
                for (uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) c.indices.push_back(b + k);
                if (d < 0) for (size_t k = c.indices.size() - 6; k < c.indices.size(); k += 3) std::swap(c.indices[k + 1], c.indices[k + 2]);
            }
            c.submeshes.push_back({dark, 0, uint32_t(c.indices.size())});
            gen::appendPart(sp, c);
        }
        out.parts.push_back(std::move(sp));
        break;
    }
    if (own && opt.runtimeBody) { static const double fine[4] = {1.0, 1.3, 2.2, 3.4}; buildExtras(*own, out, lamp.ok ? &lamp : nullptr, fine[std::max(0, std::min(3, opt.lod))]); vgMark("extras"); }
    if (opt.runtimeBody && !opt.keepRest && !opt.recipeBase && opt.lod > 0) {      // not during a slider drag: there speed counts
        auto trafficSheet = [](const Part& p) {
            return p.name == "Body" || p.name == "Bed" || p.name == "Tailgate" || p.name.rfind("Door_", 0) == 0 ||
                   p.name.rfind("Bumper_Cover_", 0) == 0 || p.name.rfind("Fender_", 0) == 0;
        };
        std::vector<Part*> ps;
        for (auto* l : {&out.parts, &out.wheel, &out.wheelRear}) for (auto& p : *l) {
            bool skin = p.name == "Bed";      // painted panels up close: a coarser mesh would show in the reflections
            for (const char* n : {"Body", "Door_", "Hood", "Trunk", "Tailgate", "Bumper_Cover", "Fender", "Mirror", "Spoiler", "Engine_Cover"}) skin = skin || p.name.rfind(n, 0) == 0;
            // Only large, densely tessellated sheets get a second pass at
            // traffic distance. Keep bonnet ridges, wings and mirrors intact.
            if (!skin || (opt.lod >= 3 && trafficSheet(p))) ps.push_back(&p);
        }
        std::sort(ps.begin(), ps.end(), [](const Part* a, const Part* b) { return a->indices.size() > b->indices.size(); });     // the large ones first: they decide how long this takes
        static const float err[4] = {0, 0.0003f, 0.0010f, 0.0045f}, nw[4] = {0, 0.004f, 0.006f, 0.012f};
        const int l = std::min(3, opt.lod);
        gen::parallelTasks(int(ps.size()), [&](int i) {
            Part& p = *ps[size_t(i)];
            if (trafficSheet(p)) {
                // Lock cut borders, penalise changes of surface normal and
                // keep the geometric error below a millimetre on paint.
                thinOut(p, 0.00025f, 0.048f);
                return;
            }
            // Limit error on narrow painted returns. Frames, patterns and
            // trim can follow the normal LOD schedule all the way to LOD3.
            const bool lip = p.name == "Bumper_F_Bay" || p.name == "Bumper_R_Bay" || p.name == "Bay_Grille";
            const int level = lip ? std::min(l, 2) : l;
            thinOut(p, err[level], nw[level]);
        });
        vgMark("thin");
    }
    if (opt.runtimeBody && !opt.keepRest && !opt.recipeBase)
        for (auto* parts : {&out.parts, &out.wheel, &out.wheelRear})
            for (auto& p : *parts) dropDegenerates(p);
    alignHeadlights(out);
    for (int c = 0; c < 3; ++c) { out.bmin[c] = 1e9f; out.bmax[c] = -1e9f; }
    for (auto& p : out.parts) for (auto& v : p.verts) for (int c = 0; c < 3; ++c) { out.bmin[c] = std::min(out.bmin[c], v.pos[c]); out.bmax[c] = std::max(out.bmax[c], v.pos[c]); }
    out.bmin[1] = std::min(out.bmin[1], 0.f);
    return out;
}

}  // namespace vg
