// vk_shade.h - what light does on the surfaces of a car, once, for everything that draws one: the path tracer (vk_trace) uses these functions,
// the studio's and the game's shaders carry the same maths as text (vk_shade_glsl.h).
//
//   varnish     clear lacquer (index 1.5) that waves a little, as every sprayed skin does (orange peel): 8 mm and 2.5 mm waves, 2 to 3 thousandths steep
//   mid coat    tinted lacquer: the deeper the light runs, the richer the colour
//   flakes      aluminium flakes of .2 mm lying nearly level, each a small mirror of its own; the rest of them blurred into a metallic lobe
//   metal       stretched highlight where a tool left grooves: turned discs and rim faces, brushed strips
//   fibre       carbon: every tow mirrors across its filaments, so warp and weft light up in turn
//   cloth       pile that lights up at its edge
#pragma once
#include "vehgen.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace vg::shade {

struct V3 { float x = 0, y = 0, z = 0; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline V3 mul(V3 a, V3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 unit(V3 a) { const float l = len(a); return l > 1e-20f ? a * (1 / l) : V3{0, 1, 0}; }
inline float lum(V3 c) { return .2126f * c.x + .7152f * c.y + .0722f * c.z; }
inline V3 lerp(V3 a, V3 b, float t) { return a * (1 - t) + b * t; }
inline float sat(float x) { return std::max(0.f, std::min(1.f, x)); }
inline float smooth01(float a, float b, float x) { const float t = sat((x - a) / (b - a)); return t * t * (3 - 2 * t); }
constexpr float kPi = 3.14159265358979f;
inline void basis(V3 n, V3& x, V3& y) { const float s = n.z >= 0 ? 1.f : -1.f, a = -1 / (s + n.z), b = n.x * n.y * a; x = {1 + s * n.x * n.x * a, s * b, -s * n.x}; y = {b, s + n.y * n.y * a, -n.y}; }

// ---- noise that is the same on every machine
inline uint32_t hash3(int x, int y, int z) { uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 1274126177u; h = (h ^ (h >> 13)) * 1103515245u; h ^= h >> 16; h *= 0x2c1b3c6du; return h ^ (h >> 14); }
inline float rnd3(int x, int y, int z) { return float(hash3(x, y, z) >> 8) * 5.9604645e-8f; }
// value noise with its slope
inline float swell(V3 p, V3& g) {
    const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z); const int i = int(fx), j = int(fy), k = int(fz); const float x = p.x - fx, y = p.y - fy, z = p.z - fz; auto e = [](float t) { return t * t * t * (t * (t * 6 - 15) + 10); }; auto de = [](float t) { return 30 * t * t * (t * (t - 2) + 1); };
    const float a = rnd3(i, j, k), b = rnd3(i + 1, j, k), c = rnd3(i, j + 1, k), d = rnd3(i + 1, j + 1, k), q = rnd3(i, j, k + 1), f = rnd3(i + 1, j, k + 1), h = rnd3(i, j + 1, k + 1), l = rnd3(i + 1, j + 1, k + 1), u = e(x), v = e(y), w = e(z);
    const float k0 = a, k1 = b - a, k2 = c - a, k3 = q - a, k4 = a - b - c + d, k5 = a - c - q + h, k6 = a - b - q + f, k7 = -a + b + c - d + q - f - h + l;
    g = {de(x) * (k1 + k4 * v + k6 * w + k7 * v * w), de(y) * (k2 + k5 * w + k4 * u + k7 * w * u), de(z) * (k3 + k6 * u + k5 * v + k7 * u * v)}; return k0 + k1 * u + k2 * v + k3 * w + k4 * u * v + k5 * v * w + k6 * w * u + k7 * u * v * w;
}

// ------------------------------------------------------------------ a material in the terms of this file
struct Look {
    V3 base; float metal = 0, rough = .5f, spec = .04f, edge = 1;      // spec: mirror of the bare surface seen square on; edge: seen flat (stones that stand up hide the rest)
    float coat = 0, coatRough = .02f, peel = 0;              // peel: how much the varnish waves (1: a good factory finish)
    float flakes = 0, pearl = 0, mid = 0;                    // mid: depth of the tinted lacquer
    float aniso = 0;                                         // stretch of the highlight across the grooves (0..1)
    V3 sheen; float sheenRough = .5f;
};
enum Kind : int { K_PLAIN, K_TYRE, K_CABIN, K_TAIL_LENS, K_LAMP_COVER, K_PROJECTOR, K_CRYSTAL, K_MIRROR };
// patterns without a picture: grooves of a tool
enum Extra : int { X_TURNED = 101, X_BRUSHED = 102 };
inline bool in(const std::string& s, const char* p) { return s.find(p) != std::string::npos; }
inline bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

inline int kindOf(const Material& m) {
    const std::string& n = m.name; if (starts(n, "Tyre")) return K_TYRE; if (starts(n, "Tail_Lens_")) return K_TAIL_LENS; if (starts(n, "Glass_Lamp")) return K_LAMP_COVER; if (starts(n, "Glass_Projector")) return K_PROJECTOR; if (starts(n, "Glass_Crystal")) return K_CRYSTAL; if (n == "Mirror_Pane" || n == "Dash_Mirror") return K_MIRROR;
    return m.role == R_LEATHER || in(n, "Carpet") || in(n, "Alcantara") || in(n, "Headliner") || in(n, "Dash") || in(n, "Floor_Mat") ? K_CABIN : K_PLAIN;
}
inline int extraPattern(const Material& m) { return starts(m.name, "Rim_Machined") || in(m.name, "_Turned") ? int(X_TURNED) : in(m.name, "_Brushed") ? int(X_BRUSHED) : 0; }
inline Look lookOf(const Material& m) {
    Look k; k.base = {m.base[0], m.base[1], m.base[2]}; k.metal = m.metallic; k.rough = m.roughness; k.coat = m.clearcoat; k.coatRough = std::max(.012f, m.clearcoatRoughness); const std::string& n = m.name; const bool paint = (m.flags & MF_PAINT) != 0;
    if (paint) { k.peel = m.clearcoat > .5f ? 1.f : 0.f; k.flakes = m.flags & MF_FLAKES ? m.flakes : 0; k.pearl = (m.flags & MF_FLAKES) && m.flakes > .8f ? 1.f : 0.f; k.mid = m.clearcoat > .5f && k.metal > .1f ? .55f : m.clearcoat > .5f ? .25f : 0; }
    if (starts(n, "Tyre")) { k.spec = .026f; k.base = k.base * .42f; k.sheen = {.0085f, .0085f, .0085f}; k.sheenRough = .5f; }
    if (extraPattern(m)) k.aniso = .80f;
    if (in(n, "Suede") || in(n, "Alcantara")) { k.sheen = k.base * .9f + V3{.02f, .02f, .02f}; k.sheenRough = .45f; k.spec = .02f; }
    else if (in(n, "Carpet") || in(n, "Floor_Mat") || in(n, "Headliner") || in(n, "Wool") || in(n, "Cloth") || in(n, "Felt")) { k.sheen = k.base * .5f; k.sheenRough = .6f; k.spec = .015f; }
    if (k.coat <= 0 && k.metal < .5f) k.edge = 1 - .85f * sat((k.rough - .30f) / .30f);      // a rough dull skin seen flat shades itself: it does not flare up like water
    return k;
}
// how strongly a lamp shines
inline float lampLight(const Material& m, bool on, bool brake, bool reverse, bool hazards) {
    float k = 0; if (m.flags & MF_LIGHT_DRL) k = 6; if (m.flags & MF_LIGHT_HEAD) k = on ? 14.f : 0.f; if (m.flags & MF_LIGHT_TAIL) k = on ? 5.f : .12f; if (m.flags & MF_LIGHT_BRAKE) k = brake ? 14.f : on ? 2.f : 0.f; if (m.flags & MF_LIGHT_INDICATOR) k = hazards ? 9.f : 0.f; if (m.flags & MF_LIGHT_REVERSE) k = reverse ? 7.f : 0.f; if (m.flags & MF_SCREEN) k = .45f;
    if ((m.flags & MF_LIGHT_HEAD) && m.emissiveStrength > 0) k *= m.emissiveStrength; return m.flags & (MF_EMISSIVE | MF_SCREEN) ? k : 0;
}

// ------------------------------------------------------------------ panes and lenses
inline float fresnelGlass(float c, float n) { c = std::min(1.f, c); const float g2 = n * n - 1 + c * c; if (g2 <= 0) return 1; const float g = std::sqrt(g2), a = (g - c) / (g + c), b = (c * (g + c) - 1) / (c * (g - c) + 1); return .5f * a * a * (1 + b * b); }
inline bool solidGlass(const Material& m) { return starts(m.name, "Lens_"); }      // a closed body of clear plastic or glass: light bends in it
inline V3 paneTint(const Material& m) {
    const float clear = 1 - m.opacity, top = std::max(m.base[0], std::max(m.base[1], std::max(m.base[2], 1e-4f))); const V3 hue{m.base[0] / top, m.base[1] / top, m.base[2] / top}; if (solidGlass(m)) return lerp({1, 1, 1}, hue, m.opacity);
    switch (kindOf(m)) { case K_LAMP_COVER: { const float t = clear * .25f + .75f; return {t, t, t}; } case K_TAIL_LENS: return lerp({.99f, .96f, .94f}, {.55f * (.4f + .6f * hue.x), .45f * (.1f + .9f * hue.y), .42f * (.1f + .9f * hue.z)}, m.opacity); case K_PROJECTOR: return V3{.91f, .98f, 1} * clear; default: return lerp({.94f, 1, .97f}, hue, smooth01(.012f, .03f, m.base[0])) * clear; }
}
inline float paneHaze(const Material& m) { return in(m.name, "Fluted") ? .5f : 0; }
inline V3 throughPane(V3 t, float c) { const float e = .75f + .25f / std::max(c, .25f), F = fresnelGlass(c, 1.5f), T = (1 - F) / (1 + F); return V3{std::pow(std::max(t.x, 1e-4f), e), std::pow(std::max(t.y, 1e-4f), e), std::pow(std::max(t.z, 1e-4f), e)} * T; }

// ------------------------------------------------------------------ patterns
struct Frame { V3 t, b; };
// place on the pattern and its directions in the part's own space (the same as detailUVs in vk_detail.cpp)
inline Frame detailFrame(int kind, int turns, float tile, const float sec[4], V3 o, V3 n, float& u, float& v) {
    const V3 a{std::fabs(n.x), std::fabs(n.y), std::fabs(n.z)};
    if (!turns) { if (a.x >= a.y && a.x >= a.z) { u = o.z / tile; v = o.y / tile; return {{0, 0, 1}, {0, 1, 0}}; } if (a.y >= a.z) { u = o.x / tile; v = o.z / tile; return {{1, 0, 0}, {0, 0, 1}}; } u = o.x / tile; v = o.y / tile; return {{1, 0, 0}, {0, 1, 0}}; }
    const float r = std::max(1e-4f, std::sqrt(o.y * o.y + o.z * o.z)), dy = o.y / r, dz = o.z / r; Frame f{{0, -dz, dy}, {0, dy, dz}}; v = (r - sec[0]) / std::max(1e-4f, sec[1] - sec[0]);
    if (kind == 5 || kind == 29) { if (v > .85f && a.x < .75f) { v = .5f + .5f * std::max(.001f, std::min(.999f, (o.x - sec[2]) / std::max(1e-4f, sec[3] - sec[2]))); f.b = {1, 0, 0}; } else v = .5f * std::min(v, .999f); }
    u = std::atan2(o.z, o.y) * .15915494f * float(turns); return f;
}
// what a pattern changes besides its picture: the way of its grooves or fibres. t, b: world directions of growing u and v, turned in place
inline void patternLook(int kind, float u, float v, V3 o, const float sec[4], Look& k, V3& t, V3& b) {
    (void)sec;
    if (kind == 6) k.aniso = .86f;                                          // brake disc: grooves run round
    else if (kind == X_BRUSHED) k.aniso = .80f;
    else if (kind == X_TURNED) { const float r = std::sqrt(o.y * o.y + o.z * o.z) * 2600; const float w = rnd3(int(std::floor(r)), 7, 3) - .5f; k.rough *= 1 + .30f * w; }
    else if (kind == 7) {                                                    // carbon, 2 x 2 twill: the tow on top runs along v (warp) or u (weft)
        const float x = u * 16, y = v * 16; const int i = int(std::floor(x)), j = int(std::floor(y)); const bool warp = ((i - j) % 4 + 4) % 4 < 2; if (warp) { const V3 q = t; t = b; b = q; }
        k.aniso = .90f; k.metal = 1; k.base = {.105f, .107f, .112f}; k.rough = .34f;      // graphite
    }
    else if (kind == 30) {                                                   // engine turning: the grooves run round the middle of the spot that lies on top
        const float x = u * 4, y = v * 4; const int bi = int(std::floor(x)), bj = int(std::floor(y)); for (int s = 2 * 4 + 1 + 4; s >= -5; --s) { const int q = int(std::floor((s + 1) / 4.f)), p = s - 4 * q; if (q > 2 || q < -1) continue; const float dx = x - (bi + p), dy = y - (bj + q), d = std::sqrt(dx * dx + dy * dy); if (d >= .80f) continue; if (d > .03f) { const V3 a = (t * -dy + b * dx) * (1 / d), c = (t * dx + b * dy) * (1 / d); t = a; b = c; } break; }
        k.aniso = .90f;
    }
    if (kind == 6 || kind == X_TURNED || kind == 7) { const float s = dot(t, t) > 0 ? 1.f : 0.f; (void)s; }
}

// ------------------------------------------------------------------ the layers at one point, in world space
struct Layers { float edge = 1;
    V3 n, g, nc, nf, t, b;                                   // base, sheet, varnish, flake; along and across the grooves
    V3 kd, f0, ff, sheen, albedo; V3 mid; float ax = .1f, ay = .1f, af = .1f, cc = 0, ac = .001f, sr = .5f;
    float wc = 0, ws = 0, wf = 0, wd = 1;                    // how often each is tried
};
inline float schlick(float c) { const float k = 1 - sat(c), q = k * k; return q * q * k; }
inline float coatF(float c) { return .04f + .96f * schlick(c); }
inline Layers layers(Look k, int kind, V3 n, V3 smoothN, V3 t, V3 wo, V3 o, V3 on) {
    (void)kind; Layers l; l.n = n; l.nc = smoothN; l.cc = k.coat; const float cr = std::max(.012f, k.coatRough); l.ac = std::max(.0006f, cr * cr);
    if (k.coat > 0 && dot(n, smoothN) < .99999f) l.nc = unit(lerp(smoothN, n, .04f));      // lacquer fills the grain under it
    if (k.peel > 0) { V3 a, b; swell(o * 125.f, a); swell(o * 410.f + V3{7.3f, 1.7f, 4.1f}, b); V3 s = a * .0050f + b * .0032f; s = s - on * dot(s, on); (void)t; l.nc = l.nc + V3{s.x, s.y, s.z} * k.peel; l.nc = unit(l.nc); }
    V3 q = t - n * dot(t, n); if (dot(q, q) < 1e-6f) { V3 y; basis(n, q, y); } l.t = unit(q); l.b = cross(n, l.t);
    const float a = std::max(.0012f, k.rough * k.rough), s = std::sqrt(1 - .9f * k.aniso); l.ax = std::max(.0012f, a * s); l.ay = std::min(1.f, a / std::max(.05f, s)); if (k.aniso <= 0) l.ax = l.ay = a;
    V3 base = k.base; const float nv = std::max(.02f, dot(n, wo));
    if (k.mid > 0) {      // light crosses the tinted lacquer on its way in and out
        const float path = 1 / std::sqrt(1 - (1 - nv * nv) / 2.25f); const float e = k.mid * (path - .55f); const float m = std::max(base.x, std::max(base.y, std::max(base.z, 1e-4f))); const V3 h{std::max(.02f, base.x / m), std::max(.02f, base.y / m), std::max(.02f, base.z / m)}; base = mul(base, {std::pow(h.x, e), std::pow(h.y, e), std::pow(h.z, e)});
    }
    const float ks = k.coat > .5f ? k.spec * .1f : k.spec; l.kd = base * (1 - k.metal); l.f0 = lerp({ks, ks, ks}, base, k.metal); l.ff = {0, 0, 0}; l.nf = n; l.af = .10f;
    if (k.pearl > 0) { const float L = lum(base); const V3 film{.5f + .5f * std::cos(6.2831853f * (.02f + .95f * nv)), .5f + .5f * std::cos(6.2831853f * (.36f + .95f * nv)), .5f + .5f * std::cos(6.2831853f * (.68f + .95f * nv))}; l.f0 = lerp(l.f0, (V3{.35f, .35f, .35f} + film * 1.5f) * (.30f * L + .05f), .26f * k.pearl); }
    if (k.flakes > 0) {      // a cell of the skin holds one flake, tilted by its own luck
        const V3 a2{std::fabs(on.x), std::fabs(on.y), std::fabs(on.z)}; const float c = 1 / .00020f; float u, v; int ax; if (a2.x >= a2.y && a2.x >= a2.z) { u = o.z; v = o.y; ax = 0; } else if (a2.y >= a2.z) { u = o.x; v = o.z; ax = 1; } else { u = o.x; v = o.y; ax = 2; }
        const int i = int(std::floor(u * c)), j = int(std::floor(v * c)); const float r1 = rnd3(i, j, ax * 7 + 1), r2 = rnd3(i, j, ax * 7 + 2), r3 = rnd3(i, j, ax * 7 + 3); const float tilt = .17f * std::sqrt(-std::log(std::max(1e-4f, 1 - r1 * .995f))), ph = 6.2831853f * r2; V3 x, y; basis(n, x, y); l.nf = unit(n + x * (tilt * std::cos(ph)) + y * (tilt * std::sin(ph))); if (dot(l.nf, wo) < .02f) l.nf = n;
        const V3 metal = lerp(l.f0, V3{1, 1, 1} * (lum(l.f0) + .02f), .25f); const float share = .45f * std::min(1.f, k.flakes); l.ff = metal * (share * (.35f + 1.3f * r3)); l.f0 = l.f0 * (1 - share); l.af = .09f;
    }
    l.edge = k.edge * (k.coat > .5f ? .1f : 1); l.sheen = k.sheen; l.sr = std::max(.1f, k.sheenRough); l.albedo = l.kd + l.f0 + l.ff; l.g = smoothN;
    const float fc = l.cc * coatF(std::max(.02f, dot(l.nc, wo))), sF = schlick(nv), ls = lum(l.f0) + (1 - lum(l.f0)) * sF * (1 - k.rough) * l.edge, lf = lum(l.ff), ld = lum(l.kd) + lum(l.sheen); const float all = fc * 1.5f + ls + lf + ld + 1e-6f;
    l.wc = l.cc > 0 ? std::max(.22f, fc * 1.5f / all) : 0; const float rest = (1 - l.wc) / (ls + lf + ld + 1e-6f); l.ws = ls * rest; l.wf = lf * rest; l.wd = 1 - l.wc - l.ws - l.wf; return l;
}
inline float D_aniso(V3 h, V3 n, V3 t, V3 b, float ax, float ay) { const float x = dot(h, t) / ax, y = dot(h, b) / ay, z = dot(h, n), d = x * x + y * y + z * z; return z > 0 ? 1 / (kPi * ax * ay * d * d) : 0; }
inline float lambda(V3 w, V3 n, V3 t, V3 b, float ax, float ay) { const float z = dot(w, n), x = dot(w, t) * ax, y = dot(w, b) * ay; return .5f * (std::sqrt(1 + (x * x + y * y) / std::max(1e-9f, z * z)) - 1); }
struct Lobe { V3 n, t, b; float ax, ay; };
inline float lobeValue(const Lobe& q, V3 wo, V3 wi, V3 h) { const float nl = dot(q.n, wi), nv = dot(q.n, wo); if (nl <= 0 || nv <= 0) return 0; return D_aniso(h, q.n, q.t, q.b, q.ax, q.ay) / ((1 + lambda(wo, q.n, q.t, q.b, q.ax, q.ay) + lambda(wi, q.n, q.t, q.b, q.ax, q.ay)) * 4 * nv); }      // times the cosine of wi
inline float lobeDensity(const Lobe& q, V3 wo, V3 h) { const float nv = dot(q.n, wo); if (nv <= 0) return 0; return D_aniso(h, q.n, q.t, q.b, q.ax, q.ay) / ((1 + lambda(wo, q.n, q.t, q.b, q.ax, q.ay)) * 4 * nv); }
inline V3 lobeSample(const Lobe& q, V3 wo, float u, float v) {      // normals as they are seen (Heitz 2018)
    const V3 w{dot(wo, q.t), dot(wo, q.b), dot(wo, q.n)}; const V3 e = unit({w.x * q.ax, w.y * q.ay, w.z}); const float l2 = e.x * e.x + e.y * e.y; const V3 x = l2 > 1e-9f ? V3{-e.y, e.x, 0} * (1 / std::sqrt(l2)) : V3{1, 0, 0}, y = cross(e, x); const float r = std::sqrt(u), ph = 6.2831853f * v, a = r * std::cos(ph), s = .5f * (1 + e.z), b = (1 - s) * std::sqrt(std::max(0.f, 1 - a * a)) + s * r * std::sin(ph);
    const V3 h = x * a + y * b + e * std::sqrt(std::max(0.f, 1 - a * a - b * b)), m = unit({h.x * q.ax, h.y * q.ay, std::max(0.f, h.z)}), hw = q.t * m.x + q.b * m.y + q.n * m.z; return unit(hw * (2 * dot(wo, hw)) - wo);
}
inline Lobe coatLobe(const Layers& l) { Lobe q; q.n = l.nc; basis(l.nc, q.t, q.b); q.ax = q.ay = l.ac; return q; }
inline Lobe baseLobe(const Layers& l) { return {l.n, l.t, l.b, l.ax, l.ay}; }
inline Lobe flakeLobe(const Layers& l) { Lobe q; q.n = l.nf; basis(l.nf, q.t, q.b); q.ax = q.ay = l.af; return q; }
// light thrown from wi to wo, with the cosine
inline V3 value(const Layers& l, V3 wo, V3 wi) {
    const float nl = dot(l.n, wi), nv = std::max(1e-3f, dot(l.n, wo)); if (dot(l.g, wi) <= 0) return {0, 0, 0}; const V3 h = unit(wo + wi); const float vh = sat(dot(wo, h)), fh = schlick(vh); V3 o{0, 0, 0}; float down = 1;
    if (l.cc > 0) { down = (1 - l.cc * coatF(dot(l.nc, wo))) * (1 - l.cc * coatF(dot(l.nc, wi))); const float c = lobeValue(coatLobe(l), wo, wi, h) * l.cc * (.04f + .96f * fh); o = {c, c, c}; }
    if (nl > 0) {
        const float s = lobeValue(baseLobe(l), wo, wi, h), edge = l.edge; V3 q = (l.f0 + (V3{1, 1, 1} - l.f0) * (fh * edge)) * s; if (l.wf > 0) q = q + (l.ff + (V3{1, 1, 1} * lum(l.ff) - l.ff) * fh) * lobeValue(flakeLobe(l), wo, wi, h);
        q = q + l.kd * ((1 - schlick(nv) * .5f) * nl / kPi);
        if (l.sheen.x + l.sheen.y + l.sheen.z > 0) { const float c = dot(l.n, h), sn = std::sqrt(std::max(0.f, 1 - c * c)), D = (2 + 1 / l.sr) * std::pow(std::max(sn, 1e-4f), 1 / l.sr) / 6.2831853f; q = q + l.sheen * (D * nl / (4 * (nl + nv - nl * nv) + 1e-4f) * 3.f); }
        o = o + q * down;
    }
    return o;
}
inline float density(const Layers& l, V3 wo, V3 wi) { const V3 h = unit(wo + wi); float p = l.wd * std::max(0.f, dot(l.n, wi)) / kPi; if (l.wc > 0) p += l.wc * lobeDensity(coatLobe(l), wo, h); if (l.ws > 0) p += l.ws * lobeDensity(baseLobe(l), wo, h); if (l.wf > 0) p += l.wf * lobeDensity(flakeLobe(l), wo, h); return p; }
inline V3 sample(const Layers& l, V3 wo, float u, float v, float pick) {
    if (pick < l.wc) return lobeSample(coatLobe(l), wo, u, v); pick -= l.wc; if (pick < l.ws) return lobeSample(baseLobe(l), wo, u, v); pick -= l.ws; if (pick < l.wf) return lobeSample(flakeLobe(l), wo, u, v);
    V3 x, y; basis(l.n, x, y); const float r = std::sqrt(u), ph = 6.2831853f * v; return unit(x * (r * std::cos(ph)) + y * (r * std::sin(ph)) + l.n * std::sqrt(std::max(0.f, 1 - u)));
}

// ------------------------------------------------------------------ from light to the screen: a film's shoulder and toe; bright colours pale instead of turning neon
inline V3 film(V3 x) {
    x = x * .80f; const float l = .30f * x.x + .55f * x.y + .15f * x.z; x = lerp(x, {l, l, l}, .06f); auto c = [](float q) { return sat((q * (2.51f * q + .03f)) / (q * (2.43f * q + .59f) + .14f)); }; x = {c(x.x), c(x.y), c(x.z)}; const float m = .30f * x.x + .55f * x.y + .15f * x.z; x = lerp({m, m, m}, x, 1.07f); return {std::max(0.f, x.x), std::max(0.f, x.y), std::max(0.f, x.z)};
}
inline float toScreen(float c) { return c <= .0031308f ? 12.92f * c : 1.055f * std::pow(c, 1 / 2.4f) - .055f; }

}  // namespace vg::shade
