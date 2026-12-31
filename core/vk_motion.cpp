// vk_motion.cpp - see vk_motion.h
#include "vk_motion.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace vg {
namespace {
struct F3 { float x = 0, y = 0, z = 0; };
F3 operator+(F3 a, F3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
F3 operator-(F3 a, F3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
F3 operator*(F3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(F3 a, F3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
F3 cross(F3 a, F3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
F3 unit(F3 a) { const float l = std::sqrt(dot(a, a)); return l > 1e-9f ? a * (1 / l) : F3{0, 1, 0}; }
F3 v3(const float* p) { return {p[0], p[1], p[2]}; }
struct M3 { float m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; F3 operator*(F3 v) const { return {m[0] * v.x + m[1] * v.y + m[2] * v.z, m[3] * v.x + m[4] * v.y + m[5] * v.z, m[6] * v.x + m[7] * v.y + m[8] * v.z}; } };
M3 operator*(const M3& a, const M3& b) { M3 r; for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) r.m[3 * i + j] = a.m[3 * i] * b.m[j] + a.m[3 * i + 1] * b.m[3 + j] + a.m[3 * i + 2] * b.m[6 + j]; return r; }
M3 about(F3 a, float w) { const float c = std::cos(w), s = std::sin(w), t = 1 - c; M3 r; const float q[9] = {t * a.x * a.x + c, t * a.x * a.y - s * a.z, t * a.x * a.z + s * a.y, t * a.x * a.y + s * a.z, t * a.y * a.y + c, t * a.y * a.z - s * a.x, t * a.x * a.z - s * a.y, t * a.y * a.z + s * a.x, t * a.z * a.z + c}; std::memcpy(r.m, q, sizeof q); return r; }
Rig::Matrix place(const M3& r, F3 from, F3 to) { Rig::Matrix o; std::memcpy(o.data(), r.m, 36); const F3 t = to - r * from; o[9] = t.x; o[10] = t.y; o[11] = t.z; return o; }      // turned about `from`, which comes to lie at `to`
const Rig::Matrix kStill = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
enum What { WHEEL, SPEED, REV, FUEL, HEAT, OIL, PRESSURE, BOOST, VOLT, GO, STOP, CLUTCH, WIPE, HOUR, MINUTE };
bool starts(const std::string& s, const char* t) { return s.rfind(t, 0) == 0; }
}  // namespace

Rig::Rig(const VehicleMesh& m) {
    part.assign(m.parts.size(), kStill); moves.assign(m.parts.size(), 0);
    for (int w = 0; w < 4; ++w) std::memcpy(at[w], m.wheels[w].pos, 12);
    for (size_t i = 0; i < m.parts.size(); ++i) {
        const Part& p = m.parts[i]; if (p.kind < PK_STEER || p.kind > PK_WIPER || p.indices.empty()) continue;
        Thing t{}; t.part = int(i); t.kind = p.kind; t.open = p.openAngle; t.lo = 0; t.hi = 1; std::memcpy(t.pivot, p.pivot, 12); const F3 a = unit(v3(p.axis)); t.axis[0] = a.x; t.axis[1] = a.y; t.axis[2] = a.z;
        if (p.kind == PK_STEER) t.what = WHEEL;
        else if (p.kind == PK_WIPER) { t.what = WIPE; sweep(m, t); }
        else if (p.kind == PK_PEDAL) { t.what = p.name.find("Throttle") != std::string::npos ? GO : p.name.find("Clutch") != std::string::npos ? CLUTCH : STOP; reach(m, t); }
        else {      // the scale stands in the name: Interior_Needle_Speed_260, ..._Heat_40_120
            const std::string n = p.name.substr(std::min(p.name.size(), std::strlen("Interior_Needle_"))); const size_t q = n.find('_'); float v[2] = {0, 1}; int k = 0; for (size_t e = q; e != std::string::npos && k < 2; e = n.find('_', e + 1)) v[k++] = float(std::atof(n.c_str() + e + 1));
            t.what = starts(n, "Speed") ? SPEED : starts(n, "Rev") ? REV : starts(n, "Fuel") ? FUEL : starts(n, "Heat") ? HEAT : starts(n, "Oil") ? (v[1] > 20 ? OIL : PRESSURE) : starts(n, "Boost") ? BOOST : starts(n, "Hour") ? HOUR : starts(n, "Minute") ? MINUTE : VOLT; if (k == 1) { t.lo = 0; t.hi = v[0]; } else if (k == 2) { t.lo = v[0]; t.hi = v[1]; }
        }
        if (t.hi <= t.lo) t.hi = t.lo + 1;
        moves[i] = 1; things.push_back(std::move(t));
    }
    for (const auto& l : m.links) for (size_t i = 0; i < m.parts.size(); ++i) if (m.parts[i].name == l.part) {
        // The rack and rigid arms compensate for wheel travel laterally. A strut
        // telescopes along its axis instead, with the rod pinned at the top.
        const bool slide = l.steers && l.ka <= 0 && l.kb >= 1 && !l.stretch &&
                           l.part.find("_Damper_Rod") == std::string::npos;
        bars.push_back({int(i), l, slide});
        moves[i] = 1;
        break;
    }
    pose(MotionState());
}

// A pedal goes down until it stands just off the carpet, no further.
void Rig::reach(const VehicleMesh& m, Thing& t) {
    const Part& p = m.parts[size_t(t.part)]; const F3 o = v3(t.pivot), n = v3(t.axis); std::vector<F3> pts; float R = 0; const size_t step = std::max<size_t>(1, p.verts.size() / 260); for (size_t i = 0; i < p.verts.size(); i += step) { const F3 q = v3(p.verts[i].pos) - o; R = std::max(R, dot(q, q)); pts.push_back(q); } R = std::sqrt(R) + .02f; if (std::fabs(t.open) < 1e-3f) return;
    std::vector<std::array<F3, 3>> near; for (auto& q : m.parts) { if (!cabinPart(q.name) || q.kind != PK_STATIC) continue; for (size_t i = 0; i + 2 < q.indices.size(); i += 3) { std::array<F3, 3> g; for (size_t k = 0; k < 3; ++k) g[k] = v3(q.verts[q.indices[i + k]].pos) - o; const F3 c = (g[0] + g[1] + g[2]) * (1 / 3.f); float r = 0; for (auto& v : g) r = std::max(r, dot(v - c, v - c)); r = std::sqrt(r) + R; if (dot(c, c) < r * r) near.push_back(g); } }
    float free = 1; int stuck = 0;      // what touches at rest already does not count
    for (auto& q : pts) { if (dot(q, q) < .3f * R * R) continue; F3 a = q; for (int k = 1; k <= 8; ++k) { const F3 b = about(n, t.open * float(k) / 8) * q, d = b - a, lead = d * 1.6f; bool hit = false; for (auto& g : near) { const F3 e1 = g[1] - g[0], e2 = g[2] - g[0], h = cross(lead, e2); const float det = dot(e1, h); if (std::fabs(det) < 1e-14f) continue; const float f = 1 / det; const F3 s = a - g[0]; const float u = f * dot(s, h); if (u < 0 || u > 1) continue; const F3 w = cross(s, e1); const float v = f * dot(lead, w); if (v < 0 || u + v > 1) continue; const float z = f * dot(e2, w); if (z > 0 && z < 1) { hit = true; break; } } if (hit) { if (k == 1 && ++stuck < int(pts.size() / 6)) break; free = std::min(free, (float(k) - 1) / 8); break; } a = b; } }
    t.open *= free;
}

// The blade follows the glass: how far the arm has to tip at each place of its stroke, and how far it can go before it leaves the glass.
void Rig::sweep(const VehicleMesh& m, Thing& t) {
    const Part& p = m.parts[size_t(t.part)]; const F3 o = v3(t.pivot), n = v3(t.axis); constexpr int N = 16; std::vector<F3> pts; F3 mid; for (size_t i = 0; i < p.verts.size(); ++i) mid = mid + v3(p.verts[i].pos) * (1.f / float(p.verts.size()));
    F3 d = mid - o; d = unit(d - n * dot(d, n)); const F3 side = cross(n, d); std::memcpy(t.along, &d, 12); const float reach = [&] { float r = 0; for (auto& v : p.verts) r = std::max(r, dot(v3(v.pos) - o, d)); return r; }();
    // the underside of the blade, some thirty places along it
    std::vector<int> low(32, -1); std::vector<float> h(32, 1e9f); for (size_t i = 0; i < p.verts.size(); ++i) { const F3 r = v3(p.verts[i].pos) - o; const float u = dot(r, d) / reach; if (u < .12f || std::fabs(dot(r, side)) > .5f * reach) continue; const int k = std::min(31, int(u * 32)); const float z = dot(r, n); if (z < h[size_t(k)]) { h[size_t(k)] = z; low[size_t(k)] = int(i); } }
    for (int i : low) if (i >= 0) pts.push_back(v3(p.verts[size_t(i)].pos) - o);
    // what the blade runs on: the glass with its printed border, and whatever else stands near it (frame, seal, bonnet edge)
    struct Tri { F3 p[3]; bool glass; }; std::vector<Tri> near; for (auto& q : m.parts) if ((q.kind == PK_STATIC || q.kind == PK_HOOD) && !cabinPart(q.name)) for (auto& s : q.submeshes) { const Material& mt = m.materials[size_t(s.material)]; const bool gl = mt.role == R_GLASS || (mt.flags & MF_TRANSPARENT); for (uint32_t i = s.firstIndex; i + 2 < s.firstIndex + s.indexCount; i += 3) { Tri g; g.glass = gl; for (int k = 0; k < 3; ++k) g.p[k] = v3(q.verts[q.indices[i + uint32_t(k)]].pos) - o; const F3 c = (g.p[0] + g.p[1] + g.p[2]) * (1 / 3.f), in = c - n * dot(c, n); float size = 0; for (auto& v : g.p) size = std::max(size, dot(v - c, v - c)); size = std::sqrt(size); if (std::fabs(dot(c, n)) < .2f + size && dot(in, in) < (reach + .05f + size) * (reach + .05f + size)) near.push_back(g); } }
    // height over the topmost thing under or just above the place; false where there is no glass, or something stands up from it
    const auto over = [&](F3 x, float& height) { float top = 1e9f, gl = 1e9f; for (auto& g : near) { const F3 e1 = g.p[1] - g.p[0], e2 = g.p[2] - g.p[0], q = cross(n, e2); const float a = dot(e1, q); if (std::fabs(a) < 1e-10f) continue; const float f = 1 / a; const F3 s = x - g.p[0]; const float u = f * dot(s, q); if (u < -.001f || u > 1.001f) continue; const F3 r = cross(s, e1); const float v = f * dot(n, r); if (v < -.001f || u + v > 1.001f) continue; const float z = -f * dot(e2, r); if (std::fabs(z) > .22f) continue; if (g.glass) gl = std::min(gl, z); else if (z > -.05f) top = std::min(top, z); } height = std::min(gl, top); return gl < 1 && top > gl - .009f; };
    std::vector<float> rest(pts.size(), 1e9f); float gap = 1e9f; int on = 0; for (size_t i = 0; i < pts.size(); ++i) if (over(pts[i], rest[i])) { gap = std::min(gap, rest[i]); ++on; }
    t.tilt.assign(N + 1, 0.f); if (on < 4) return;
    float good = 0; std::vector<float> tip; const int M = 24; for (int k = 0; k <= M; ++k) {
        const float w = t.open * float(k) / float(M); const M3 r = about(n, w); float need = -1e9f; int seen = 0; for (size_t i = 0; i < pts.size(); ++i) { const F3 x = r * pts[i]; float z; if (over(x, z)) { ++seen; need = std::max(need, (gap - z) / std::max(.05f, dot(pts[i], d))); } }
        if (k && seen < on) break;
        tip.push_back(k ? std::clamp(need, -.42f, .42f) : 0.f); good = w; }
    if (tip.size() < 4) { good = t.open * .55f; tip.assign(4, 0.f); }
    t.open = good; for (int k = 0; k <= N; ++k) { const float q = float(k) / N * float(tip.size() - 1); const size_t a = std::min(tip.size() - 2, size_t(q)); t.tilt[size_t(k)] = tip[a] + (tip[a + 1] - tip[a]) * (q - float(a)); }
}

void Rig::pose(const MotionState& s) {
    for (int w = 0; w < 4; ++w) { const M3 turn = about({0, 1, 0}, s.steer[w]) * about({0, 0, 1}, s.camber[w]); const F3 to = v3(at[w]) + F3{0, s.travel[w], 0}; hub[w] = place(turn, F3{}, to); wheel[w] = place(turn * about({1, 0, 0}, s.roll[w]), F3{}, to); }
    for (auto& t : things) {
        const F3 o = v3(t.pivot), n = v3(t.axis); const auto share = [&](float v) { return std::clamp((v - t.lo) / (t.hi - t.lo), 0.f, 1.03f); }; float a = 0;
        switch (t.what) {
        case WHEEL: a = s.steeringWheel; break;
        case SPEED: a = share(s.speed); break; case REV: a = share(s.rpm); break; case FUEL: a = share(s.fuel); break; case HEAT: a = share(s.heat); break; case OIL: a = share(s.oil); break;
        case PRESSURE: a = share(s.rpm < 50 ? 0 : 1.2f + 3.6f * std::min(1.f, s.rpm / 4500.f)); break; case BOOST: a = share(s.boost); break; case VOLT: a = share(s.rpm < 50 ? 12.2f : s.volts); break;
        case HOUR: a = s.clock < 0 ? 0 : std::fmod(s.clock * 60 - t.hi, 720.f) / 720; break; case MINUTE: a = s.clock < 0 ? 0 : std::fmod(s.clock * 60 - t.hi, 60.f) / 60; break;      // hi: the minute of the day they were drawn at
        case GO: a = std::clamp(s.throttle, 0.f, 1.f); break; case STOP: a = std::clamp(s.brake, 0.f, 1.f); break; case CLUTCH: a = std::clamp(s.clutch, 0.f, 1.f); break;
        default: a = std::clamp(s.wipers, 0.f, 1.f); }
        if (t.what != WHEEL) a *= t.open;
        M3 r = about(n, a);
        if (t.what == WIPE && !t.tilt.empty()) { const float q = std::clamp(s.wipers, 0.f, 1.f) * float(t.tilt.size() - 1); const size_t k = std::min(t.tilt.size() - 2, size_t(q)); const float tip = t.tilt[k] + (t.tilt[k + 1] - t.tilt[k]) * (q - float(k)); r = about(unit(cross(r * v3(t.along), n)), tip) * r; }
        part[size_t(t.part)] = place(r, o, o);
    }
    for (auto& b : bars) {
        const Link& l = b.l; const F3 a0 = v3(l.a), b0 = v3(l.b), P = v3(l.about); F3 a1 = a0, b1 = b0;
        if (l.steers && l.ka >= 1 && l.kb >= 1 && l.wheel2 < 0) { const int w = l.wheel; part[size_t(b.part)] = lost[w] ? place(about({0, 0, 1}, at[w][0] > 0 ? -.22f : .22f), P, P + F3{0, -.07f, 0}) : place(about({0, 1, 0}, s.steer[w]) * about({0, 0, 1}, s.camber[w]), P, P + F3{0, s.travel[w], 0}); continue; }      // the upright goes with its wheel
        const auto go = [&](F3 p, int w, float k, bool other) { if (k <= 0) return p; if (lost[w]) return p + F3{0, -.07f * k, 0}; if (k >= 1 && l.steers) { F3 h = P; if (other) h.x = -h.x; return h + F3{0, s.travel[w], 0} + about({0, 1, 0}, s.steer[w]) * (p - h); } return p + F3{0, k * s.travel[w], 0}; };
        a1 = go(a0, l.wheel2 >= 0 ? l.wheel2 : l.wheel, l.ka, l.wheel2 >= 0); b1 = go(b0, l.wheel, l.kb, false);
        if (b.slideInner && !lost[l.wheel]) {
            const F3 d = b0 - a0;
            const float q = dot(d, d) - (b1.y - a1.y) * (b1.y - a1.y) - (b1.z - a1.z) * (b1.z - a1.z);
            if (q > 1e-4f) a1.x = b1.x - (d.x > 0 ? 1.f : -1.f) * std::sqrt(q);
        }
        const F3 d0 = b0 - a0, d1 = b1 - a1; const float L0 = std::sqrt(dot(d0, d0)), L1 = std::sqrt(dot(d1, d1)); if (L0 < 1e-5f || L1 < 1e-5f) continue; const F3 u = d0 * (1 / L0), v = d1 * (1 / L1); const F3 c = cross(u, v); const float sn = std::sqrt(dot(c, c)); M3 r = sn > 1e-7f ? about(c * (1 / sn), std::atan2(sn, dot(u, v))) : M3();
        if (l.stretch) { const float k = L1 / L0 - 1; M3 e; const float q[3] = {u.x, u.y, u.z}; for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) e.m[3 * i + j] += k * q[i] * q[j]; r = r * e; }
        part[size_t(b.part)] = place(r, a0, a1);
    }
}
}  // namespace vg
