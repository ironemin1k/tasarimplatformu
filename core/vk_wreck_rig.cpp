// vk_wreck_rig.cpp - arms, springs and shafts between the body and the wheels of a wreck, and what the driver moves. They are not pressed sheet: an
// arm keeps its thickness, buckles when it is pushed together and lets go of its joint when it is pulled too far. Afterwards the links and pivots in
// VehicleMesh say where the ends are now, so a Rig built on the wreck moves them just as on the intact car.
#include "vk_crash_move.h"
#include <cmath>
#include <cstring>

namespace vg {
using namespace wreck;
namespace {
struct Turn { float R[9]; F3 operator()(F3 v) const { return {R[0] * v.x + R[1] * v.y + R[2] * v.z, R[3] * v.x + R[4] * v.y + R[5] * v.z, R[6] * v.x + R[7] * v.y + R[8] * v.z}; } };
Turn turnAbout(F3 a, float w) { const float c = std::cos(w), s = std::sin(w), t = 1 - c; return {{t * a.x * a.x + c, t * a.x * a.y - s * a.z, t * a.x * a.z + s * a.y, t * a.x * a.y + s * a.z, t * a.y * a.y + c, t * a.y * a.z - s * a.x, t * a.x * a.z - s * a.y, t * a.y * a.z + s * a.x, t * a.z * a.z + c}}; }
uint32_t stir(uint32_t h) { h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16; return h; }
}  // namespace

std::vector<uint8_t> carryRig(VehicleMesh& m, const CrushField& F, const float hubWas[4][3], const float wheelPose[4][9], const bool wheelOff[4], uint32_t seed) {
    std::vector<uint8_t> done(m.parts.size(), 0); if (m.links.empty() && m.parts.empty()) return done;
    Turn bodyAt[4]; F3 bodyNow[4]; for (int w = 0; w < 4; ++w) { float t[3]; F.rigid(hubWas[w], .30f, bodyAt[w].R, t); bodyNow[w] = v3(hubWas[w]) + v3(t); }
    const auto body = [&](F3 p) { return v3(F.at(&p.x, 0).pos); };
    const auto withHub = [&](F3 p, int w) { const F3 d = p - v3(hubWas[w]); if (wheelOff[w]) { const F3 q = turnAbout({0, 0, 1}, hubWas[w][0] > 0 ? -.24f : .24f)(d); return bodyNow[w] + bodyAt[w](q) + F3{0, -.085f, 0}; } Turn R; std::memcpy(R.R, wheelPose[w], 36); return v3(m.wheels[w].pos) + R(d); };      // without its wheel the upright hangs down on its arms
    const auto ends = [&](F3 p, int w, float k) { if (k <= 0) return body(p); const F3 h = withHub(p, w); if (k >= 1) return h; const F3 b = body(p); return b + (h - b) * k; };
    uint32_t nth = 0; for (auto& l : m.links) {
        const uint32_t dice = stir(seed * 7919u + ++nth * 131u); size_t i = 0; while (i < m.parts.size() && m.parts[i].name != l.part) ++i; if (i == m.parts.size()) continue; Part& p = m.parts[i]; done[i] = 1; const F3 a0 = v3(l.a), b0 = v3(l.b), at0 = v3(l.about);
        if (l.steers && l.ka >= 1 && l.kb >= 1 && l.wheel2 < 0) {      // the upright, whole
            const int w = l.wheel; const F3 o = withHub(v3(hubWas[w]), w); if (len(o - v3(hubWas[w])) < 2e-4f && std::fabs(wheelPose[w][0] - 1) + std::fabs(wheelPose[w][4] - 1) + std::fabs(wheelPose[w][8] - 1) < 1e-6f && !wheelOff[w]) continue;
            for (auto& v : p.verts) { const F3 x = v3(v.pos), y = withHub(x, w), n = withHub(x + v3(v.nrm), w) - y; put(v.pos, y); put(v.nrm, unit(n)); }
        } else {
            const F3 a1 = ends(a0, l.wheel2 >= 0 ? l.wheel2 : l.wheel, l.ka); F3 b1 = ends(b0, l.wheel, l.kb); if (len(a1 - a0) + len(b1 - b0) < 3e-4f) continue;
            const F3 d0 = b0 - a0, d1 = b1 - a1; const float L0 = len(d0), L1 = len(d1); if (L0 < 1e-4f || L1 < 1e-4f) continue; const F3 u = d0 * (1 / L0), v = d1 * (1 / L1); const F3 c = cross(u, v); const float s = len(c); const Turn R = s > 1e-6f ? turnAbout(c * (1 / s), std::atan2(s, dot(u, v))) : Turn{{1, 0, 0, 0, 1, 0, 0, 0, 1}};
            const bool slides = p.name.find("Damper") != std::string::npos; float along = l.stretch ? L1 / L0 : 1, bow = 0;      // damper tube and rod slide in each other
            if (!l.stretch && !slides) { if (L1 > 1.05f * L0) b1 = a1 + v * (L0 * 1.02f); else if (L1 < .992f * L0) { along = L1 / L0; bow = std::min(.42f * L0, .5f * std::sqrt(std::max(0.f, L0 * L0 - L1 * L1))); } else along = L1 / L0; }
            // where it buckles and to which side: somewhere in its middle third, mostly down or to one side
            const float where = .36f + .28f * float(dice & 1023) / 1023.f, sharp = .06f; const F3 g{.5f * (float((dice >> 10) & 1023) / 511.5f - 1), -1, .9f * (float((dice >> 20) & 1023) / 511.5f - 1)}; const F3 side = unit(g - v * dot(g, v));
            for (auto& q : p.verts) { const F3 x = v3(q.pos) - a0; const float z = dot(x, u), t = std::clamp(z / L0, 0.f, 1.f); F3 y = R(x) + v * (z * (along - 1)); F3 n = R(v3(q.nrm)); if (bow > 0) { const float e = t < where ? t / where : (1 - t) / (1 - where), k = e > 1 - sharp ? 1 - .5f * sharp - .5f * (1 - e) * (1 - e) / sharp : e; y = y + side * (bow * k); const float slope = bow * (t < where ? 1 / where : -1 / (1 - where)) / L0; n = n - v * (dot(n, side) * slope); } put(q.pos, a1 + y); put(q.nrm, unit(n)); }
            put(l.a, a1); put(l.b, b1); put(p.pivot, a1); put(p.axis, b1 - a1); if (l.steers) put(l.about, withHub(at0, l.wheel)); continue;
        }
        put(l.a, withHub(a0, l.wheel)); put(l.b, withHub(b0, l.wheel)); put(l.about, withHub(at0, l.wheel)); put(p.pivot, v3(l.a)); put(p.axis, v3(l.b) - v3(l.a));
    }
    for (size_t i = 0; i < m.parts.size(); ++i) { Part& p = m.parts[i]; if (p.kind < PK_STEER || p.kind > PK_PEDAL || p.verts.empty()) continue; done[i] = 1; const float r = p.kind == PK_STEER ? .20f : .06f; Turn R; float t[3]; F.rigid(p.pivot, r, R.R, t); const F3 c = v3(p.pivot), o = c + v3(t); if (len(v3(t)) < 1e-5f && std::fabs(R.R[0] - 1) + std::fabs(R.R[4] - 1) < 1e-7f) continue; for (auto& v : p.verts) { put(v.pos, o + R(v3(v.pos) - c)); put(v.nrm, R(v3(v.nrm))); } put(p.pivot, o); put(p.axis, R(v3(p.axis))); }
    return done;
}
}  // namespace vg
