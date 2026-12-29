// vk_rub.cpp - contacts that are light but last (CrashCar::rub), and the wreck as a rigid body (wreckBody). See vk_crash.h
#include "vk_crash_move.h"

namespace vg {
using namespace wreck;

std::vector<CrashEvent> CrashCar::rub(const Rub& r, bool* newMesh) {
    if (newMesh) *newMesh = false; if (!model || r.force <= 0 || r.seconds <= 0) return {}; const CrushModel& M = *model->crush; const F3 c = v3(r.pos), n = unit(v3(r.normal)); const float w = std::clamp(r.width, .04f, .6f), out = w + .10f;
    // the load carrying points within reach, how much of the load each takes, and how far this place is dented already
    struct Near { uint32_t i; float share, deep, rest; bool face; };      // face: of the sheet that is touched, wherever it has been pushed to
    std::vector<Near> near; float hold = 0, dent = 0, sum = 0, top = 1;
    for (size_t i = 0; i < M.solid; ++i) { const F3 d = v3(&crush.pos[3 * i]) - c; const float z = dot(d, n); if (z < -.14f || z > .46f) continue; const F3 q = d - n * z; const float l2 = dot(q, q) / (out * out); if (l2 >= 1) continue; const float s = (1 - l2) * (1 - l2), deep = 1 - smooth(.03f, .44f, z), rest = dot(v3(M.nodes[i].rest) - c, n); near.push_back({uint32_t(i), s, deep, rest, false}); if (s > .05f) top = std::min(top, rest); }
    // a hull touches a little in front of a waisted door, so the sheet is the outermost layer there is, not one at a fixed depth
    const float layer = std::max(.11f, top + .06f);
    for (auto& e : near) if (e.rest < layer) { e.face = true; hold += e.share * M.nodes[e.i].strength; dent += e.share * std::max(0.f, dot(v3(&crush.pos[3 * e.i]) - v3(M.nodes[e.i].rest), n)); sum += e.share; }
    if (sum < 1e-4f) return {}; dent /= sum; hold = std::max(1500.f, 1.6f * hold);
    // the outer sheet dents easily until it lies against what is behind it; that yields at `hold`, and every further tenth of a metre takes as much again. It creeps there within a few hundredths of a second and then stands
    const float skin = 3200.f * std::sqrt(w / .12f), want = std::clamp((r.force / skin - 1) * .016f, 0.f, .042f) + std::clamp((r.force / hold - 1) * .10f, 0.f, .26f), step = want > dent ? (want - dent) * (1 - std::exp(-r.seconds / .06f)) : 0; const F3 sl = v3(r.slide) - n * dot(v3(r.slide), n); const float way = len(sl) * r.seconds, press = std::min(1.6f, r.force / 3500.f);
    if (!crush.hits) { const float q[7] = {c.x, c.y, c.z, n.x, n.y, n.z, r.force}; uint32_t h = 17; for (float x : q) { uint32_t b; std::memcpy(&b, &x, 4); h = mixed(h * 31u + b); } stir = h; crush.seed = mixed(seed * 7919u ^ stir) | 1u; crush.hits = 1; }
    float went = 0;
    if (step > 1e-6f) {
        // each place gives by its own weakness; together they give by `step`, no faster than three metres a second
        const auto gives = [&](const Near& e) { return e.share * e.deep * std::min(1.f, 4000.f / std::max(1.f, M.nodes[e.i].strength)); }; float all = 0, most = 0; for (auto& e : near) { const float g = gives(e); most = std::max(most, g); if (e.face) all += e.share * g; }
        const float go = std::min(step / std::max(.10f, all / sum), 3.f * r.seconds / std::max(1e-3f, most));
        std::vector<uint8_t> moved(M.solid, 0); for (auto& e : near) { const float s = go * gives(e); if (s < 1e-7f) continue; went = std::max(went, s); put(&crush.pos[3 * e.i], v3(&crush.pos[3 * e.i]) + n * s); moved[e.i] = 1; }
        for (size_t b = 0; b < M.beams.size() && b < crush.length.size(); ++b) { const auto& q = M.beams[b]; if ((size_t(q.a) < M.solid && moved[size_t(q.a)]) || (size_t(q.b) < M.solid && moved[size_t(q.b)])) crush.length[b] = len(v3(&crush.pos[3 * size_t(q.a)]) - v3(&crush.pos[3 * size_t(q.b)])); }      // it stays bent
        crush.energy += double(r.force * step);
    }
    float worn = 0; { float q = 0; for (auto& e : near) if (e.deep > .7f) { worn += e.share * crush.scrape[e.i]; q += e.share; } if (q > 0) worn /= q; }
    if (way > 0) for (auto& e : near) if (e.deep > .7f) crush.scrape[e.i] += e.share * way * press;
    if (step > 1e-6f || way > 0) for (size_t i = 0; i < M.rim.size(); ++i) { const size_t at = M.solid + i; float u[3] = {0, 0, 0}, s = 0; for (int e = 0; e < 6; ++e) { const size_t q = size_t(M.rim[i].from[e]); const float k = M.rim[i].share[e]; s += k * crush.scrape[q]; for (size_t a = 0; a < 3; ++a) u[a] += k * (crush.pos[3 * q + a] - M.nodes[q].rest[a]); } crush.scrape[at] = s; for (size_t a = 0; a < 3; ++a) crush.pos[3 * at + a] = M.nodes[at].rest[a] + u[a]; }
    // a new mesh is worth its time when there is something new to see: a centimetre more, or clearly more scratches than the place already has
    rubbed += went / .010f + way * press / (.22f + worn); if (rubbed < 1) return {}; rubbed = 0; if (newMesh) *newMesh = true;
    stir = mixed(stir * 31u + 7u); Crushed calm{}; calm.steps = 1; const float still[3] = {0, 0, 0}; return settle(calm, still);
}

WreckBody wreckBody(const CrashCar& c) {
    WreckBody out; if (!c.model) return out; const CrushModel& M = *c.model->crush; const auto& D = c.model->pieces; const CrushField F(c.crush);
    // where its mass is now: the lattice carries the car's mass, so it knows
    double m = 0, a[3] = {}, b[3] = {}; for (size_t i = 0; i < M.solid; ++i) { const double q = M.nodes[i].mass; m += q; for (size_t k = 0; k < 3; ++k) { a[k] += q * M.nodes[i].rest[k]; b[k] += q * c.crush.pos[3 * i + k]; } } if (m <= 0) return out; for (int k = 0; k < 3; ++k) { a[k] /= m; b[k] /= m; }
    double I0[3] = {}, I1[3] = {}; for (size_t i = 0; i < M.solid; ++i) { const double q = M.nodes[i].mass; double d[3], e[3]; for (size_t k = 0; k < 3; ++k) { d[k] = M.nodes[i].rest[k] - a[k]; e[k] = c.crush.pos[3 * i + k] - b[k]; } for (int k = 0; k < 3; ++k) { const int u = (k + 1) % 3, v = (k + 2) % 3; I0[k] += q * (d[u] * d[u] + d[v] * d[v]); I1[k] += q * (e[u] * e[u] + e[v] * e[v]); } }
    double mass = M.mass, com[3], I[3]; for (int k = 0; k < 3; ++k) { com[k] = M.com[k] + (b[k] - a[k]); I[k] = M.inertia[k] * I1[k] / std::max(1e-6, I0[k]); }
    // less what came off
    const auto away = [&](double q, const float* at) { q = std::min(q, .5 * mass); const double rest = mass - q; double d[3], s[3]; for (int k = 0; k < 3; ++k) { d[k] = at[k] - com[k]; s[k] = -q * d[k] / rest; } for (int k = 0; k < 3; ++k) { const int u = (k + 1) % 3, v = (k + 2) % 3; I[k] = std::max(.3 * I[k], I[k] - q * (d[u] * d[u] + d[v] * d[v]) - rest * (s[u] * s[u] + s[v] * s[v])); } for (int k = 0; k < 3; ++k) com[k] += s[k]; mass = rest; };
    std::vector<uint8_t> gone(D.size(), 0); for (size_t k = 1; k < D.size(); ++k) for (int q = int(k); q > 0; q = D[size_t(q)].parent) if (c.pieces[size_t(q)].state == PieceState::Off) gone[k] = 1;
    for (size_t k = 1; k < D.size(); ++k) { if (gone[k]) away(D[k].mass, D[k].center); else for (auto& l : c.pieces[k].lost) away(l.mass, l.center); }
    out.mass = float(mass); for (int k = 0; k < 3; ++k) { out.com[k] = float(com[k]); out.inertia[k] = float(I[k]); }
    for (size_t k = 0; k < D.size(); ++k) if (!gone[k] && D[k].wheel < 0) for (auto& h : D[k].hulls) {
        std::vector<float> p(h.points.size()); for (size_t i = 0; i + 2 < p.size(); i += 3) { const F3 x = v3(&h.points[i]); F3 y = v3(F.at(&h.points[i], 0).pos); for (int q = int(k); q > 0; q = D[size_t(q)].parent) for (auto& e : c.pieces[size_t(q)].bends) y = bent(e, y, x); put(&p[i], y); }
        Hull now; if (convexHull(p, 48, .006f, now)) { out.hulls.push_back(std::move(now)); out.piece.push_back(int(k)); }
    }
    return out;
}
}  // namespace vg
