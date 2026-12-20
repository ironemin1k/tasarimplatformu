// vk_format.h - .vkit part library layout, shared by the kit builder (tools/)
// and the runtime reader (core/). Little endian.
//
//   "VKIT" u8 version(1) u8[3] 0
//   u32 bodyCount, u32 wheelCount
//   (bodyCount + wheelCount) x { u32 offset, u32 storedSize, u32 rawSize }
//   blobs, each LZ-compressed (see lzCompress)
//
// Body blob:  str name, str desc, f32 anchors[A_COUNT], f32 hubs[4][3] (FL FR RL RR),
//             f32 tyreR[2], tyreW[2] (front, rear), u8 factory[P_COUNT],
//             u16 n + materials, u16 n + sockets (str, f32[3]), u16 n + parts
// Wheel blob: str name, f32 radius, f32 width, u16 n + materials, u16 n + parts
// Part:       str name, u8 kind, u8 category, f32 pivot[3], f32 axis[3], f32 openAngle, mesh
// Mesh:       u32 vertexCount, f32 qmin[3], f32 qext[3], u32 n + meshopt vertex stream
//             (12-byte vertex: u16 pos[3], u16 0, i16 octNormal[2]),
//             u8 lodCount, per LOD: u32 indexCount, u16 n + {u16 material, u32 first, u32 count},
//             u32 n + meshopt index stream
// Material:   str name, f32 base[3], metallic, roughness, clearcoat, clearcoatRoughness, flakes,
//             opacity, emissive[3], emissiveStrength, u32 flags, u8 role
#pragma once
#include "vehgen.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace vg {

enum KitCategory : uint8_t { KC_EXTERIOR = 0, KC_INTERIOR = 1, KC_UNDERBODY = 2 };

// Measured at build time from the authored body, in metres (output axes).
enum KitAnchor : int {
    A_ARCH_F, A_ARCH_R,        // half length (along Z) of the rigid zone around each axle
    A_BELT_Y,                  // lowest point of the side glass (greenhouse starts above)
    A_ROOF_Y, A_NOSE_Z, A_TAIL_Z, A_HALF_W,
    A_GAP_TOP_F, A_GAP_TOP_R,  // free space above the tyre (to wheelhouse / body)
    A_GAP_OUT_F, A_GAP_OUT_R,  // how far the tyre can move outwards before passing the fender line
    A_GAP_IN_F, A_GAP_IN_R,    // free space inside the tyre (to liner, suspension)
    A_GROUND,                  // lowest body point above the ground
    A_RIDE_DOWN, A_RIDE_UP,    // how far the body may move down / up against the tyres (tested)
    // v2: landmarks for region shaping, measured on the glass, paint and lamps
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
