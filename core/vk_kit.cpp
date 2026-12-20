// vk_kit.cpp - .vkit reader, proportion bend and vehicle assembly
#include "vehgen.h"
#include "vk_format.h"
#include "../third_party/meshoptimizer/meshoptimizer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>

namespace vg {

// ------------------------------------------------------------------ kit structures
struct KMesh {
    uint32_t nv = 0;
    float qmin[3], qext[3];
    const uint8_t* vb = nullptr; uint32_t vbLen = 0;
    struct Lod { uint32_t ic = 0; std::vector<Submesh> subs; const uint8_t* ib = nullptr; uint32_t ibLen = 0; };
    std::vector<Lod> lods;
};
struct KPart {
    std::string name;
    int kind = 0, category = 0;
    float pivot[3], axis[3], openAngle = 0;
    KMesh mesh;
};
struct KBody {
    std::string name, desc;
    float anchors[A_COUNT];
    float hubs[4][3];
    float tyreR[2], tyreW[2], rimR[2], rimX0[2], rimX1[2];
    uint8_t factory[P_COUNT];
    std::vector<Material> mats;
    std::vector<Socket> sockets;
    std::vector<KPart> parts;
};
struct KWheel {
    std::string name;
    float radius, x0, x1;
    std::vector<Material> mats;
    KPart rim;
};
struct Kit {
    std::vector<std::vector<uint8_t>> blobs;   // decompressed
    std::vector<KBody> bodies;
    std::vector<KWheel> wheels;
    size_t fileSize = 0;
};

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
    if (d[4] != 1) return fail("Bilinmeyen kütüphane sürümü");
    ByteReader hr(d, n); hr.i = 8;
    uint32_t nb = hr.u32(), nw = hr.u32();
    if (nb > 256 || nw > 1024) return fail("Kütüphane başlığı bozuk");
    auto kit = std::make_shared<Kit>();
    kit->fileSize = n;
    for (uint32_t k = 0; k < nb + nw; ++k) {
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
        for (float& a : B.anchors) a = r.f32();
        for (auto& h : B.hubs) for (float& f : h) f = r.f32();
        B.tyreR[0] = r.f32(); B.tyreR[1] = r.f32(); B.tyreW[0] = r.f32(); B.tyreW[1] = r.f32();
        B.rimR[0] = r.f32(); B.rimR[1] = r.f32(); B.rimX0[0] = r.f32(); B.rimX1[0] = r.f32(); B.rimX0[1] = r.f32(); B.rimX1[1] = r.f32();
        for (auto& f : B.factory) f = r.u8();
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
size_t kitByteSize(const Kit& k) { return k.fileSize; }

Spec factorySpec(const Kit& k, int body) {
    Spec s;
    if (body < 0 || body >= kitBodyCount(k)) return s;
    std::memcpy(s.q, k.bodies[body].factory, P_COUNT);
    std::snprintf(s.name, sizeof(s.name), "Valtorre %s", k.bodies[body].name.c_str());
    return s;
}

// decode one LOD of a kit mesh into a Part (positions/normals in kit space)
static bool decodeMesh(const KMesh& m, int lod, Part& out) {
    if (m.lods.empty()) return false;
    lod = std::min(lod, int(m.lods.size()) - 1);
    const KMesh::Lod& L = m.lods[lod];
    if (L.ic == 0) return false;
    std::vector<QVertex> qv(m.nv);
    if (meshopt_decodeVertexBuffer(qv.data(), m.nv, sizeof(QVertex), m.vb, m.vbLen) != 0) return false;
    out.indices.resize(L.ic);
    if (meshopt_decodeIndexBuffer(out.indices.data(), L.ic, sizeof(uint32_t), L.ib, L.ibLen) != 0) return false;
    // keep only referenced vertices (LODs use a subset)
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
// A separable, strictly increasing map (x, y, z) -> (sx*x, g(y), f(z)). Because
// each axis map is monotone, the bend is one-to-one: two surfaces that do not
// touch before the bend cannot touch after it. Around the axles f has slope 1,
// so the wheel arches keep their exact shape.
struct Bend {
    float sx = 1;
    float z0 = 0, dz = 1; std::vector<float> fz, sz;   // tables over z
    float y0 = 0, dy = 1; std::vector<float> gy, sy;   // tables over y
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
        // shift so that anchor maps to anchorValue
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
    void applyDir(const float p[3], float a[3]) const {   // tangent direction at point p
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
    case 0: m.metallic = 0.0f; m.roughness = 0.26f; m.clearcoat = 1; m.clearcoatRoughness = 0.02f; break;            // parlak
    case 1: m.metallic = 0.70f; m.roughness = 0.32f; m.clearcoat = 1; m.clearcoatRoughness = 0.02f; m.flakes = 0.6f; m.flags |= MF_FLAKES; break;
    case 2: m.metallic = 0.45f; m.roughness = 0.30f; m.clearcoat = 1; m.clearcoatRoughness = 0.02f; m.flakes = 1.0f; m.flags |= MF_FLAKES; break;
    case 3: m.metallic = 0.20f; m.roughness = 0.62f; m.clearcoat = 0; break;                                           // mat
    default: m.metallic = 0.35f; m.roughness = 0.44f; m.clearcoat = 0.35f; m.clearcoatRoughness = 0.28f; break;       // saten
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
        case R_RIM: {
            int c = s.geti(P_RIM_COLOR);
            if (c == 0) break;
            if (c == 6) { for (int i = 0; i < 3; ++i) m.base[i] = paint[i]; m.metallic = 0.5f; m.roughness = 0.3f; m.clearcoat = 1; break; }
            float rgb[3]; paletteColor(P_RIM_COLOR, c, rgb);
            for (int i = 0; i < 3; ++i) m.base[i] = s2l(rgb[i]);
            m.metallic = (c == 1 || c == 5) ? 0.0f : 1.0f;
            m.roughness = c == 1 ? 0.12f : (c == 3 ? 0.35f : 0.25f);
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
            if (c == 0) break;
            float rgb[3]; paletteColor(P_INTERIOR, c, rgb);
            // keep the authored contrast between main and secondary leather
            float lum = 0.2126f * m.base[0] + 0.7152f * m.base[1] + 0.0722f * m.base[2];
            float k = lum < 0.02f ? 0.45f : 1.0f;
            for (int i = 0; i < 3; ++i) m.base[i] = s2l(rgb[i]) * k;
            break;
        }
        default: break;
        }
    }
}

// ------------------------------------------------------------------ assembly
VehicleMesh assemble(const Kit& kit, const Spec& s, const GenOptions& opt) {
    VehicleMesh out;
    if (kit.bodies.empty()) return out;
    const KBody& B = kit.bodies[std::min<int>(s.geti(P_BODY), int(kit.bodies.size()) - 1)];
    const KWheel* W = kit.wheels.empty() ? nullptr : &kit.wheels[std::min<int>(s.geti(P_WHEEL), int(kit.wheels.size()) - 1)];
    const float* A = B.anchors;

    // ---- bend
    Bend bend;
    bend.sx = 1 + s.get(P_WIDTH);
    float zF = B.hubs[0][2], zR = B.hubs[2][2], aF = A[A_ARCH_F], aR = A[A_ARCH_R];
    const float band = 0.16f;
    float kF = 1 + s.get(P_FRONT_OH), kR = 1 + s.get(P_REAR_OH), kW = 1 + s.get(P_WHEELBASE);
    auto zSlope = [&](float z) {
        float front = Bend::smooth(zF + aF, zF + aF + band, z);
        float rear = 1 - Bend::smooth(zR - aR - band, zR - aR, z);
        float mid = Bend::smooth(zR + aR, zR + aR + band, z) * (1 - Bend::smooth(zF - aF - band, zF - aF, z));
        return 1 + (kF - 1) * front + (kR - 1) * rear + (kW - 1) * mid;
    };
    Bend::build(bend.fz, bend.sz, A[A_TAIL_Z] - 0.6f, A[A_NOSE_Z] + 0.6f, 0.5f * (zF + zR), 0.5f * (zF + zR), zSlope, bend.z0, bend.dz);
    float kRoof = 1 + s.get(P_ROOF), belt = A[A_BELT_Y];
    auto ySlope = [&](float y) { return 1 + (kRoof - 1) * Bend::smooth(belt - 0.04f, belt + 0.12f, y); };
    Bend::build(bend.gy, bend.sy, -0.3f, A[A_ROOF_Y] + 0.6f, 0, 0, ySlope, bend.y0, bend.dy);
    // ride height: lowering is limited by the space above the tyres and under the body
    float ride = s.get(P_RIDE);
    ride = std::max(-A[A_RIDE_DOWN], std::min(A[A_RIDE_UP], ride));   // tested against the tyres when the kit was built
    bend.rideDy = ride;

    // ---- materials: body, then wheel design
    out.materials = B.mats;
    size_t wheelMatBase = out.materials.size();
    if (W) out.materials.insert(out.materials.end(), W->mats.begin(), W->mats.end());
    recolour(out.materials, s);

    // ---- body parts
    for (const KPart& kp : B.parts) {
        if (kp.category >= 3) continue;   // wheel parts below
        if (kp.category == KC_INTERIOR && !opt.interior) continue;
        if (kp.category == KC_UNDERBODY && !opt.underbody) continue;
        Part p;
        if (!decodeMesh(kp.mesh, opt.lod, p)) continue;
        p.name = kp.name; p.kind = kp.kind; p.openAngle = kp.openAngle;
        for (auto& v : p.verts) bend.apply(v.pos, v.nrm);
        std::memcpy(p.pivot, kp.pivot, sizeof(p.pivot));
        std::memcpy(p.axis, kp.axis, sizeof(p.axis));
        float pv[3] = {p.pivot[0], p.pivot[1], p.pivot[2]};
        bend.applyDir(pv, p.axis);
        bend.apply(p.pivot, nullptr);
        out.parts.push_back(std::move(p));
    }

    // ---- wheels: tyre + brake from the body, rim from the chosen design
    float rimK = 1 + s.get(P_WHEEL_SIZE);
    float track = s.get(P_TRACK);
    for (int axle = 0; axle < 2; ++axle) {
        std::vector<Part>& dst = axle == 0 ? out.wheel : out.wheelRear;
        float R = B.tyreR[axle], rimR = B.rimR[axle];
        // keep the rim clear of the tyre tread
        float kMax = (R - 0.035f) / rimR;
        float k = std::min(rimK, kMax);
        for (const KPart& kp : B.parts) {
            if (kp.category != 3 + axle) continue;
            Part p;
            if (!decodeMesh(kp.mesh, opt.lod, p)) continue;
            p.name = kp.name; p.kind = kp.kind;
            if (kp.kind == PK_WHEEL_ROT) {
                // tyre: radial remap so the bead follows the rim, tread stays
                for (auto& v : p.verts) {
                    float r = std::sqrt(v.pos[1] * v.pos[1] + v.pos[2] * v.pos[2]);
                    if (r < 1e-6f || r < rimR * 0.9f) continue;   // brake disc etc. untouched
                    float t = (R - r) / (R - rimR);
                    float r2 = R - t * (R - rimR * k);
                    float sc = r2 / r;
                    v.pos[1] *= sc; v.pos[2] *= sc;
                    // normal: radial component changes with the sidewall slope; approximate by
                    // scaling the axial component (sidewall gets shorter, so steeper)
                    float hs = (R - rimR * k) / (R - rimR);
                    v.nrm[0] /= std::max(0.3f, hs);
                    float l = std::sqrt(v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2]);
                    if (l > 1e-12f) for (float& c : v.nrm) c /= l; else { v.nrm[0] = 0; v.nrm[1] = 1; v.nrm[2] = 0; }
                }
            }
            dst.push_back(std::move(p));
        }
        if (W) {
            Part rp;
            if (decodeMesh(W->rim.mesh, opt.lod, rp)) {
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
                // a rim made for another car can sit deeper than this car's caliper: pull the
                // spoke face outwards inside the caliper's radius (monotone along the axle, so the
                // rim itself cannot fold into itself)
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
        // the width bend scales the wheel across too (keeps every lateral gap in proportion)
        for (auto& p : dst)
            for (auto& v : p.verts) {
                v.pos[0] *= bend.sx; v.nrm[0] /= bend.sx;
                float l = std::sqrt(v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2]);
                if (l > 1e-12f) for (float& c : v.nrm) c /= l; else { v.nrm[0] = 0; v.nrm[1] = 1; v.nrm[2] = 0; }
            }
    }
    out.wheelRadius = B.tyreR[0];
    out.wheelRadiusRear = B.tyreR[1];
    // hubs: FL FR RL RR (left = +X); renderer mirrors the right-side template for left wheels
    for (int k = 0; k < 4; ++k) {
        int axle = k / 2;
        float gapOut = A[axle == 0 ? A_GAP_OUT_F : A_GAP_OUT_R];
        float tr = std::min(track, std::max(0.f, gapOut + 0.004f));
        float p[3] = {B.hubs[k][0], B.hubs[k][1], B.hubs[k][2]};
        float y = p[1];
        bend.apply(p, nullptr);
        p[1] = y;   // wheels stay on the ground; only the body moves with ride height
        p[0] += (p[0] > 0 ? tr : -tr);
        WheelInstance& w = out.wheels[k];
        std::memcpy(w.pos, p, sizeof(p));
        w.leftSide = B.hubs[k][0] > 0;
        w.front = axle == 0;
    }
    for (auto s2 : B.sockets) { bend.apply(s2.pos, nullptr); out.sockets.push_back(s2); }
    // bounds
    for (int c = 0; c < 3; ++c) { out.bmin[c] = 1e9f; out.bmax[c] = -1e9f; }
    for (auto& p : out.parts) for (auto& v : p.verts) for (int c = 0; c < 3; ++c) { out.bmin[c] = std::min(out.bmin[c], v.pos[c]); out.bmax[c] = std::max(out.bmax[c], v.pos[c]); }
    out.bmin[1] = std::min(out.bmin[1], 0.f);
    return out;
}

}  // namespace vg
