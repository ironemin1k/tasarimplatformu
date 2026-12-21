// vk_format.h - .vkit part library layout (v3: adds conformal surface bays & modular parts),
// shared by the kit builder (tools/) and the runtime reader (core/). Little endian.
//
//   "VKIT" u8 version(3) u8 modSlotCount(MS_COUNT) u8[2] 0
//   u32 bodyCount, u32 wheelCount
//   if version >= 3: u16 modCounts[MS_COUNT]
//   (bodyCount + wheelCount + sum(modCounts)) x { u32 offset, u32 storedSize, u32 rawSize }
//   blobs, each LZ-compressed (see lzCompress)
//
// Body blob (v3):
//   str name, str desc, u8 anchorCount, f32 anchors[anchorCount],
//   f32 hubs[4][3] (FL FR RL RR), f32 tyreR[2], tyreW[2], rimR[2], rimX0[2], rimX1[2],
//   u8 factoryCount, u8 factory[factoryCount],
//   if version >= 3: u8 bayCount(BAY_COUNT), BayPatch bays[bayCount]
//   u16 n + materials, u16 n + sockets (str, f32[3]), u16 n + parts
//
// Mod blob (v3):
//   str name, u8 slot, u8 flags (MODF_MIRRORED, MODF_FULL_WIDTH, MODF_ROOF_MOUNT),
//   f32 refSpanU, f32 refSpanV, f32 refDepth,
//   u16 n + materials, u16 n + parts (authored in normalized bay space: x=u in [-1,1], y=v in [-1,1], z=w in metres)
#pragma once
#include "vehgen.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace vg {

enum KitCategory : uint8_t { KC_EXTERIOR = 0, KC_INTERIOR = 1, KC_UNDERBODY = 2 };

// Conformal attachment bays sampled directly on each body's authored surface in rest space.
// Each bay stores a smooth kBayGrid x kBayGrid grid of 3D points S(u, v) and outward unit normals N(u, v)
// over (u, v) in [-1, 1] x [-1, 1].
enum BayId : int {
    BAY_HEADLAMP = 0,   // left front headlamp fascia patch (mirrored to right)
    BAY_GRILLE,         // centre front upper/main grille fascia patch
    BAY_BUMPER_F,       // centre front lower intake / splitter / bumper blade patch
    BAY_BUMPER_R,       // centre rear lower valance / diffuser / bumper blade patch
    BAY_TAILLAMP,       // left rear taillamp fascia patch (mirrored to right)
    BAY_TAILBAR,        // full-width rear lightbar fascia patch (u in [-1, 1] across tail)
    BAY_HOOD,           // centre hood surface patch (moves with PK_HOOD)
    BAY_SPOILER_DECK,   // rear decklid / trunk edge patch (moves with PK_TRUNK)
    BAY_SPOILER_ROOF,   // upper rear roof / hatch edge patch
    BAY_MIRROR,         // left front door mirror mount patch (mirrored to right, moves with PK_DOOR)
    BAY_COUNT
};

enum ModFlags : uint8_t {
    MODF_NONE       = 0,
    MODF_MIRRORED   = 1,   // authored for left (+X), automatically mirrored for right (-X)
    MODF_FULL_WIDTH = 2,   // uses BAY_TAILBAR instead of BAY_TAILLAMP
    MODF_ROOF_MOUNT = 4,   // spoiler prefers BAY_SPOILER_ROOF when available (hatch/SUV)
    MODF_EMPTY      = 8    // "Yok / Düz" option with zero geometry
};

constexpr int kBayGrid = 5;
struct BayPatch {
    uint8_t valid = 0;
    uint8_t hostKind = PK_STATIC;               // PK_STATIC, PK_HOOD, PK_TRUNK, PK_DOOR
    float pos[kBayGrid][kBayGrid][3] = {};      // rest-space surface points S(u, v)
    float nrm[kBayGrid][kBayGrid][3] = {};      // outward unit normals N(u, v)

    // C1 Catmull-Rom evaluation of S(u, v), N(u, v), dS/du, dS/dv for (u, v) in [-1, 1]^2
    static void crWeights(float f, int& i1, float w[4], float dw[4]) {
        float x = std::max(0.f, std::min(float(kBayGrid - 1) - 1e-6f, f));
        i1 = std::min(kBayGrid - 2, int(x));
        float t = x - i1, t2 = t * t, t3 = t2 * t;
        w[0]  = 0.5f * (-t + 2.f * t2 - t3);
        w[1]  = 0.5f * (2.f - 5.f * t2 + 3.f * t3);
        w[2]  = 0.5f * (t + 4.f * t2 - 3.f * t3);
        w[3]  = 0.5f * (-t2 + t3);
        dw[0] = 0.5f * (-1.f + 4.f * t - 3.f * t2);
        dw[1] = 0.5f * (-10.f * t + 9.f * t2);
        dw[2] = 0.5f * (1.f + 8.f * t - 9.f * t2);
        dw[3] = 0.5f * (-2.f * t + 3.f * t2);
    }
    void eval(float u, float v, float S[3], float N[3], float dSu[3] = nullptr, float dSv[3] = nullptr) const {
        const float scale = 0.5f * (kBayGrid - 1);
        float fu = (u + 1.f) * scale, fv = (v + 1.f) * scale;
        int iu1, iv1; float wu[4], dwu[4], wv[4], dwv[4];
        crWeights(fu, iu1, wu, dwu);
        crWeights(fv, iv1, wv, dwv);
        for (int c = 0; c < 3; ++c) { S[c] = 0; N[c] = 0; if (dSu) dSu[c] = 0; if (dSv) dSv[c] = 0; }
        for (int j = 0; j < 4; ++j) {
            int iv = std::max(0, std::min(kBayGrid - 1, iv1 - 1 + j));
            for (int i = 0; i < 4; ++i) {
                int iu = std::max(0, std::min(kBayGrid - 1, iu1 - 1 + i));
                float wuv = wu[i] * wv[j];
                for (int c = 0; c < 3; ++c) {
                    S[c] += wuv * pos[iv][iu][c];
                    N[c] += wuv * nrm[iv][iu][c];
                    if (dSu) dSu[c] += (dwu[i] * wv[j] * scale) * pos[iv][iu][c];
                    if (dSv) dSv[c] += (wu[i] * dwv[j] * scale) * pos[iv][iu][c];
                }
            }
        }
        // Linear extrapolation outside [-1, 1] keeps the mapping globally smooth and one-to-one
        float exU = (u < -1.f) ? (u + 1.f) : (u > 1.f ? (u - 1.f) : 0.f);
        float exV = (v < -1.f) ? (v + 1.f) : (v > 1.f ? (v - 1.f) : 0.f);
        if ((exU != 0.f || exV != 0.f) && dSu && dSv) {
            for (int c = 0; c < 3; ++c) S[c] += exU * dSu[c] + exV * dSv[c];
        }
        float nl = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]) + 1e-12f;
        N[0] /= nl; N[1] /= nl; N[2] /= nl;
    }
};

// Measured at build time from the authored body, in metres (output axes).
enum KitAnchor : int {
    A_ARCH_F, A_ARCH_R,        // half length (along Z) of the rigid zone around each axle
    A_BELT_Y,                  // lowest point of the side glass (greenhouse starts above)
    A_ROOF_Y, A_NOSE_Z, A_TAIL_Z, A_HALF_W,
    A_GAP_TOP_F, A_GAP_TOP_R,  // free space above the tyre (to wheelhouse / body)
    A_GAP_OUT_F, A_GAP_OUT_R,  // nominal fender outer arch X minus tyre outer face X (tuck clearance)
    A_GAP_IN_F, A_GAP_IN_R,    // free space inside the tyre (to liner, suspension)
    A_GROUND,                  // lowest body point above the ground
    A_RIDE_DOWN, A_RIDE_UP,    // how far the body may move down / up against the tyres (tested)
    // landmarks for region shaping, measured on the glass, paint and lamps
    A_WS_BOT_Z, A_WS_BOT_Y, A_WS_TOP_Z, A_WS_TOP_Y,   // windscreen: base (cowl) and top
    A_RW_TOP_Z, A_RW_BOT_Z, A_RW_BOT_Y,               // rear window: top and base
    A_HOOD_Y, A_DECK_Y,                                // hood and rear deck height on the centre line
    A_LAMP_F_X, A_LAMP_F_Y, A_LAMP_F_Z,                // left headlamp centre
    A_LAMP_R_X, A_LAMP_R_Y, A_LAMP_R_Z,                // left tail lamp centre
    A_COUNT
};

struct ByteWriter {
    std::vector<uint8_t> b;
    void u8(uint8_t v) { b.push_back(v); }
    void u16(uint16_t v) { u8(uint8_t(v)); u8(uint8_t(v >> 8)); }
    void u32(uint32_t v) { for (int i = 0; i < 4; ++i) u8(uint8_t(v >> (8 * i))); }
    void f32(float f) { uint32_t u; std::memcpy(&u, &f, 4); u32(u); }
    void str(const std::string& s) { u8(uint8_t(std::min<size_t>(s.size(), 255))); b.insert(b.end(), s.begin(), s.begin() + std::min<size_t>(s.size(), 255)); }
    void bytes(const std::vector<uint8_t>& v) { u32(uint32_t(v.size())); b.insert(b.end(), v.begin(), v.end()); }
};

struct ByteReader {
    const uint8_t* p; size_t n, i = 0; bool bad = false;
    ByteReader(const uint8_t* d, size_t s) : p(d), n(s) {}
    uint8_t u8() { if (i >= n) { bad = true; return 0; } return p[i++]; }
    uint16_t u16() { uint16_t a = u8(); return uint16_t(a | (u8() << 8)); }
    uint32_t u32() { uint32_t v = 0; for (int k = 0; k < 4; ++k) v |= uint32_t(u8()) << (8 * k); return v; }
    float f32() { uint32_t u = u32(); float f; std::memcpy(&f, &u, 4); return f; }
    std::string str() { uint8_t l = u8(); if (i + l > n) { bad = true; return {}; } std::string s(reinterpret_cast<const char*>(p + i), l); i += l; return s; }
    const uint8_t* bytes(uint32_t& len) { len = u32(); if (bad || i + len > n) { bad = true; len = 0; return nullptr; } const uint8_t* r = p + i; i += len; return r; }
};

inline void writeBayPatch(ByteWriter& w, const BayPatch& bp) {
    w.u8(bp.valid); w.u8(bp.hostKind);
    if (!bp.valid) return;
    for (int iv = 0; iv < kBayGrid; ++iv)
        for (int iu = 0; iu < kBayGrid; ++iu) {
            for (int c = 0; c < 3; ++c) w.f32(bp.pos[iv][iu][c]);
            for (int c = 0; c < 3; ++c) w.f32(bp.nrm[iv][iu][c]);
        }
}
inline BayPatch readBayPatch(ByteReader& r) {
    BayPatch bp{};
    bp.valid = r.u8(); bp.hostKind = r.u8();
    if (!bp.valid) return bp;
    for (int iv = 0; iv < kBayGrid; ++iv)
        for (int iu = 0; iu < kBayGrid; ++iu) {
            for (int c = 0; c < 3; ++c) bp.pos[iv][iu][c] = r.f32();
            for (int c = 0; c < 3; ++c) bp.nrm[iv][iu][c] = r.f32();
        }
    return bp;
}

inline void writeMaterial(ByteWriter& w, const Material& m) {
    w.str(m.name);
    for (float f : m.base) w.f32(f);
    w.f32(m.metallic); w.f32(m.roughness); w.f32(m.clearcoat); w.f32(m.clearcoatRoughness); w.f32(m.flakes); w.f32(m.opacity);
    for (float f : m.emissive) w.f32(f);
    w.f32(m.emissiveStrength); w.u32(m.flags); w.u8(uint8_t(m.role));
}
inline Material readMaterial(ByteReader& r) {
    Material m{};
    m.name = r.str();
    for (float& f : m.base) f = r.f32();
    m.metallic = r.f32(); m.roughness = r.f32(); m.clearcoat = r.f32(); m.clearcoatRoughness = r.f32(); m.flakes = r.f32(); m.opacity = r.f32();
    for (float& f : m.emissive) f = r.f32();
    m.emissiveStrength = r.f32(); m.flags = r.u32(); m.role = r.u8();
    return m;
}

// octahedral normal encoding, 16 bit per component
inline void octEncode(const float n[3], int16_t out[2]) {
    float x = n[0], y = n[1], z = n[2];
    float l1 = std::fabs(x) + std::fabs(y) + std::fabs(z) + 1e-20f; x /= l1; y /= l1; z /= l1;
    if (z < 0) { float ox = (1 - std::fabs(y)) * (x >= 0 ? 1.f : -1.f), oy = (1 - std::fabs(x)) * (y >= 0 ? 1.f : -1.f); x = ox; y = oy; }
    out[0] = int16_t(std::lround(std::max(-1.f, std::min(1.f, x)) * 32767.f));
    out[1] = int16_t(std::lround(std::max(-1.f, std::min(1.f, y)) * 32767.f));
}
inline void octDecode(const int16_t in[2], float n[3]) {
    float x = in[0] / 32767.f, y = in[1] / 32767.f, z = 1 - std::fabs(x) - std::fabs(y);
    if (z < 0) { float ox = (1 - std::fabs(y)) * (x >= 0 ? 1.f : -1.f), oy = (1 - std::fabs(x)) * (y >= 0 ? 1.f : -1.f); x = ox; y = oy; }
    float l = std::sqrt(x * x + y * y + z * z) + 1e-20f;
    n[0] = x / l; n[1] = y / l; n[2] = z / l;
}
struct QVertex { uint16_t p[3]; uint16_t pad; int16_t n[2]; };
static_assert(sizeof(QVertex) == 12, "QVertex layout");

}  // namespace vg
