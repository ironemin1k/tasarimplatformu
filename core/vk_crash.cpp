// vk_crash.cpp - what an impact does to a whole car: joints, glass, lamps, wheels, driving; and the meshes of the wreck.
#include "vk_crash_move.h"

namespace vg {
using namespace wreck;

// ---------------------------------------------------------------- once per recipe
int CrashModel::pieceNamed(const std::string& n) const { for (size_t i = 0; i < pieces.size(); ++i) if (pieces[i].name == n) return int(i); return -1; }
namespace {
int64_t cellOf(F3 x, float g, int i = 0, int j = 0, int k = 0) { return ((int64_t(std::floor(x.x / g)) + i + 4096) << 32) | ((int64_t(std::floor(x.y / g)) + j + 4096) << 16) | (int64_t(std::floor(x.z / g)) + k + 4096); }
// A piece may be made of units that do not touch: the headlamp proper and a strip above it, two wipers, a roof rail on each side. Each fails by itself.
void units(const VehicleMesh& m, CrashModel& M) {
    M.unitOf.assign(M.pieces.size(), -1); constexpr float g = .012f; const size_t count = M.pieces.size();
    for (size_t k = 1; k < count; ++k) {
        const std::string name = M.pieces[k].name; const bool lamp = isLamp(name); if (!lamp && !starts(name, "Badge") && !starts(name, "Mudflap") && !starts(name, "Exhaust") && !starts(name, "Roof_") && !starts(name, "Bed_Rail") && !starts(name, "Wiper") && !starts(name, "Tow_") && !starts(name, "Bronze_") && !starts(name, "Fender_Vent")) continue; std::unordered_map<int64_t, int> at; std::vector<F3> mid; std::vector<int> up; auto find = [&](int a) { while (up[size_t(a)] != a) a = up[size_t(a)] = up[size_t(up[size_t(a)])]; return a; };
        for (int i : M.pieces[k].parts) { const Part& p = m.parts[size_t(i)]; for (size_t t = 0; t + 2 < p.indices.size(); t += 3) { const F3 a = v3(p.verts[p.indices[t]].pos), b = v3(p.verts[p.indices[t + 1]].pos), c = v3(p.verts[p.indices[t + 2]].pos); const int s = std::min(40, 1 + int(std::max({len(b - a), len(c - a), len(c - b)}) / g)); for (int u = 0; u <= s; ++u) for (int v = 0; v <= s - u; ++v) { const F3 x = a + (b - a) * (float(u) / float(s)) + (c - a) * (float(v) / float(s)); if (at.emplace(cellOf(x, g), int(mid.size())).second) { mid.push_back(x); up.push_back(int(up.size())); } } } }
        for (size_t i = 0; i < mid.size(); ++i) for (int a = -2; a <= 2; ++a) for (int b = -2; b <= 2; ++b) for (int c = -2; c <= 2; ++c) { auto it = at.find(cellOf(mid[i], g, a, b, c)); if (it != at.end()) { const int p = find(int(i)), q = find(it->second); if (p != q) up[size_t(p)] = q; } }
        std::unordered_map<int, std::vector<F3>> by; for (size_t i = 0; i < mid.size(); ++i) by[find(int(i))].push_back(mid[i]); std::vector<std::vector<F3>> big; for (auto& e : by) if (e.second.size() > std::max<size_t>(6, mid.size() / 9)) big.push_back(e.second); if (big.size() < 2) continue; std::sort(big.begin(), big.end(), [](const std::vector<F3>& a, const std::vector<F3>& b) { return a.size() != b.size() ? a.size() > b.size() : a[0].x > b[0].x; }); if (big.size() > 4) big.resize(4);
        // the unit with the low beam stays the lamp, the others become pieces of their own
        F3 low{0, 0, 0}; int nl = 0; for (int i : M.pieces[k].parts) if (starts(m.parts[size_t(i)].name, "Lamp_Low")) for (auto& v : m.parts[size_t(i)].verts) { low = low + v3(v.pos); ++nl; } if (nl) { low = low * (1.f / float(nl)); size_t best = 0; float d = 9; for (size_t e = 0; e < big.size(); ++e) for (auto& x : big[e]) if (len(x - low) < d) { d = len(x - low); best = e; } std::swap(big[0], big[best]); }
        const DamagePiece whole = M.pieces[k]; size_t all = 0; for (auto& e : big) all += e.size(); for (size_t e = 0; e < big.size(); ++e) {
            DamagePiece q = whole; F3 c{0, 0, 0}; std::vector<float> pts; for (auto& x : big[e]) { c = c + x; for (float w : {x.x, x.y, x.z}) pts.push_back(w); } put(q.center, c * (1.f / float(big[e].size()))); q.mass = whole.mass * float(big[e].size()) / float(all); q.hulls.clear(); Hull h; if (convexHull(pts, 40, .004f, h)) q.hulls.push_back(std::move(h)); q.attach.clear();
            for (auto& a : whole.attach) { size_t near = 0; float d = 9; for (size_t w = 0; w < big.size(); ++w) for (auto& x : big[w]) if (len(x - v3(a.pos)) < d) { d = len(x - v3(a.pos)); near = w; } if (near == e) q.attach.push_back(a); } if (q.attach.empty()) { Attachment a = whole.attach.empty() ? Attachment() : whole.attach[0]; put(a.pos, big[e][0]); if (a.breakForce <= 0) a.breakForce = 900; q.attach.push_back(a); }
            const size_t step = std::max<size_t>(1, big[e].size() / 420); std::vector<float> feel; for (size_t i = 0; i < big[e].size(); i += step) for (float w : {big[e][i].x, big[e][i].y, big[e][i].z}) feel.push_back(w); if (M.feel.size() < M.pieces.size()) M.feel.resize(M.pieces.size());
            if (e == 0) { M.pieces[k] = std::move(q); M.feel[k] = std::move(feel); M.unitOf[k] = int(k); } else { q.name = (!lamp ? whole.name + "_" : starts(whole.name, "Headlamp") ? std::string("Lamp_Front_") : std::string("Lamp_Rear_")) + std::to_string(e + 1) + (q.center[0] > .05f ? "_L" : q.center[0] < -.05f ? "_R" : ""); M.pieces.push_back(std::move(q)); M.feel.push_back(std::move(feel)); M.unitOf.push_back(int(k)); }
        }
    }
}
// Badges, plates, vents and lips sit on something that may leave the car: then they go with it.
void seats(const VehicleMesh& m, CrashModel& M) {
    constexpr float g = .02f; std::vector<std::pair<int64_t, std::pair<int, F3>>> all; for (size_t k = 0; k < M.pieces.size(); ++k) { const std::string& n = M.pieces[k].name; if (M.pieces[k].wheel >= 0 || (k && !starts(n, "Bumper_") && !starts(n, "Grille") && !isLid(n) && n != "Fender_L" && n != "Fender_R" && !starts(n, "Door_"))) continue; for (int i : M.pieces[k].parts) { if (cabinPart(m.parts[size_t(i)].name) || m.parts[size_t(i)].name == "Engine") continue; for (auto& v : m.parts[size_t(i)].verts) all.push_back({cellOf(v3(v.pos), g), {int(k), v3(v.pos)}}); } } std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (size_t k = 1; k < M.pieces.size(); ++k) {
        DamagePiece& q = M.pieces[k]; const std::string& n = q.name; if (q.parent != 0 || q.wheel >= 0 || q.parts.empty() || isLamp(n) || starts(n, "Bumper_") || isLid(n) || starts(n, "Door_") || n == "Fender_L" || n == "Fender_R" || starts(n, "Mirror") || starts(n, "Wiper") || starts(n, "Exhaust")) continue;
        std::vector<int> near(M.pieces.size(), 0); int seen = 0; std::vector<F3> pts; if (M.unitOf[k] >= 0) for (size_t i = 0; i + 2 < M.feel[k].size(); i += 3) pts.push_back(v3(&M.feel[k][i])); else for (int i : q.parts) { const auto& V = m.parts[size_t(i)].verts; const size_t step = std::max<size_t>(1, V.size() / 160); for (size_t v = 0; v < V.size(); v += step) pts.push_back(v3(V[v].pos)); }
        for (const F3 x : pts) { float d = .018f; int who = -1; for (int a = -1; a <= 1; ++a) for (int b = -1; b <= 1; ++b) for (int c = -1; c <= 1; ++c) { const int64_t key = cellOf(x, g, a, b, c); for (auto it = std::lower_bound(all.begin(), all.end(), key, [](const auto& e, int64_t w) { return e.first < w; }); it != all.end() && it->first == key; ++it) if (size_t(it->second.first) != k && len(it->second.second - x) < d) { d = len(it->second.second - x); who = it->second.first; } } ++seen; if (who >= 0) ++near[size_t(who)]; }
        int best = 0; for (size_t e = 1; e < near.size(); ++e) if (near[e] > near[size_t(best)]) best = int(e); if (best > 0 && near[size_t(best)] * 8 > seen) { int up = best; bool loop = false; while (up > 0) { loop |= size_t(up) == k; up = M.pieces[size_t(up)].parent; } if (!loop) q.parent = best; }
    }
}
}  // namespace
std::shared_ptr<const CrashModel> CrashModel::build(const VehicleMesh& m, const CrushOptions& o) {
    auto out = std::make_shared<CrashModel>(); out->electric = m.electric; out->crush = CrushModel::build(m, o); DamageOptions d; d.curbMassKg = o.massKg; out->pieces = buildDamage(m, d); units(m, *out); seats(m, *out); out->feel.resize(out->pieces.size()); out->hem.resize(out->pieces.size()); std::vector<int> owner(m.parts.size(), 0);
    for (size_t k = 0; k < out->pieces.size(); ++k) {
        size_t n = 0; for (int i : out->pieces[k].parts) { if (out->unitOf[k] < 0 || out->unitOf[k] == int(k)) owner[size_t(i)] = int(k); n += m.parts[size_t(i)].verts.size(); } if (!k || !out->feel[k].empty()) continue; const size_t step = std::max<size_t>(1, n / (isLamp(out->pieces[k].name) || starts(out->pieces[k].name, "Mirror") ? 420 : starts(out->pieces[k].name, "Bumper_") ? 260 : 120)); size_t c = 0;
        for (int i : out->pieces[k].parts) for (auto& v : m.parts[size_t(i)].verts) if (c++ % step == 0) for (float q : v.pos) out->feel[k].push_back(q);
        if (out->pieces[k].wheel < 0) { float lo = 9, hi = -9; for (int i : out->pieces[k].parts) for (auto& v : m.parts[size_t(i)].verts) { lo = std::min(lo, v.pos[0]); hi = std::max(hi, v.pos[0]); } const float* low[24] = {}; for (int i : out->pieces[k].parts) for (auto& v : m.parts[size_t(i)].verts) { const float*& e = low[std::clamp(int(24 * (v.pos[0] - lo) / std::max(1e-3f, hi - lo)), 0, 23)]; if (!e || v.pos[1] < e[1]) e = v.pos; } for (auto* e : low) if (e) out->hem[k].insert(out->hem[k].end(), e, e + 3); }
    }
    for (auto& g : findPanes(m)) {
        CrashModel::Pane p; p.part = m.parts[size_t(g.part)].name; p.piece = owner[size_t(g.part)]; p.area = g.area; std::memcpy(p.center, g.center, 12); p.laminated = p.part == "Body" && std::fabs(g.center[0]) < .12f && g.center[2] > .5f * (out->crush->frame.roofFront + out->crush->frame.roofRear) && g.center[1] < out->crush->frame.roofY - .06f;
        const Part& q = m.parts[size_t(g.part)]; const size_t step = std::max<size_t>(1, g.tris.size() / 60); for (size_t i = 0; i < g.tris.size(); i += step) for (float c : q.verts[q.indices[g.tris[i]]].pos) p.rim.push_back(c); out->panes.push_back(std::move(p));
    }
    // ---- the outside, seen from four sides: for every piece the outermost point in squares of 3 cm
    {
        constexpr float g = .03f; std::unordered_map<int64_t, size_t> at; const CarFrame& f = out->crush->frame;
        for (size_t i = 0; i < m.parts.size(); ++i) {
            const Part& p = m.parts[i]; if (axlePart(p) || cabinPart(p.name) || p.name == "Engine" || starts(p.name, "Wheelhouse")) continue; const int k = owner[i]; const std::string& n = out->pieces[size_t(k)].name; const bool door = starts(n, "Door_F") || starts(n, "Fender_");
            for (size_t t = 0; t + 2 < p.indices.size(); t += 3) {
                const F3 a = v3(p.verts[p.indices[t]].pos), b = v3(p.verts[p.indices[t + 1]].pos), c = v3(p.verts[p.indices[t + 2]].pos); const int s = std::min(24, 1 + int(std::max({len(b - a), len(c - a), len(c - b)}) / (.8f * g)));
                for (int u = 0; u <= s; ++u) for (int v = 0; v <= s - u; ++v) { const F3 x = a + (b - a) * (float(u) / float(s)) + (c - a) * (float(v) / float(s)); const float q[3] = {x.x, x.y, x.z};
                    const int view = x.z > f.front - .75f ? 0 : x.z < f.rear + .75f ? 1 : -1; for (int w = 0; w < 2; ++w) { const int side = w ? (door && std::fabs(x.x) > .5f * f.wide ? (x.x > 0 ? 2 : 3) : -1) : view; if (side < 0) continue; const int ax = side < 2 ? 2 : 0, e = side < 2 ? 0 : 2; const float sg = side == 1 || side == 3 ? -1.f : 1.f; const int64_t key = (int64_t(side) << 60) | (int64_t(k) << 40) | (int64_t(int(std::floor(q[e] / g)) + 4096) << 20) | int64_t(int(std::floor(q[1] / g)) + 4096);
                        auto it = at.find(key); if (it == at.end()) { at[key] = out->bumps.size(); out->bumps.push_back({{q[0], q[1], q[2]}, short(k), short(side)}); } else if (float* o = out->bumps[it->second].pos; sg * q[ax] > sg * o[ax]) std::memcpy(o, q, 12); } }
            }
        }
    }
    return out;
}

CrashCar::CrashCar(std::shared_ptr<const CrashModel> m) : crush(m ? m->crush : nullptr), model(std::move(m)) { reset(); }
void CrashCar::reset() {
    pieces.clear(); panes.clear(); drive = DriveDamage(); crush.reset(); crush.seed = 0; stir = 0; openFront = openRear = false; last = Crushed(); if (!model) return;
    for (auto& p : model->pieces) { pieces.emplace_back(); pieces.back().broken.assign(p.attach.size(), 0); } panes.resize(model->panes.size());
}
std::vector<CrashEvent> CrashCar::hit(const Impact& i) { stir = impactLuck(i); if (!crush.hits) crush.seed = mixed(seed * 7919u ^ stir) | 1u; last = vg::crush(crush, i); return settle(last, i.velocity); }

// ---------------------------------------------------------------- car against car
namespace {
// the other car as one thing made of blocks, in the space of `me`; only the blocks near enough to be reached
void asObstacle(const CrashCar& me, const float bodyMe[12], const CrashCar& it, const float bodyIt[12], F3 velocity, Impact& out) {
    const CrashModel& M = *it.model; const CrushField field(it.crush); const CarFrame& f = me.model->crush->frame; const float lo[3] = {-f.wide, 0, f.rear}, hi[3] = {f.wide, f.roofY + .05f, f.front};
    float R[9], t[3]; for (int r = 0; r < 3; ++r) { t[r] = 0; for (int k = 0; k < 3; ++k) { t[r] += bodyMe[3 * k + r] * (bodyIt[9 + k] - bodyMe[9 + k]); R[3 * r + k] = 0; for (int e = 0; e < 3; ++e) R[3 * r + k] += bodyMe[3 * e + r] * bodyIt[3 * e + k]; } }
    for (size_t k = 0; k < M.pieces.size(); ++k) if (it.pieces[k].state == PieceState::Fixed && (k == 0 || M.pieces[k].mass > 1.5f)) for (auto& h : M.pieces[k].hulls) {
        std::vector<float> p(h.points.size()); float a[3] = {1e9f, 1e9f, 1e9f}, b[3] = {-1e9f, -1e9f, -1e9f}; for (size_t i = 0; i + 2 < p.size(); i += 3) { const CrushPoint q = field.at(&h.points[i], 0); for (size_t r = 0; r < 3; ++r) { p[i + r] = R[3 * r] * q.pos[0] + R[3 * r + 1] * q.pos[1] + R[3 * r + 2] * q.pos[2] + t[r]; a[r] = std::min(a[r], p[i + r]); b[r] = std::max(b[r], p[i + r]); } }
        float gap = 0; for (int r = 0; r < 3; ++r) gap = std::max({gap, a[r] - hi[r], lo[r] - b[r]}); if (gap > .9f) continue; Hull small; if (!convexHull(p, 20, .01f, small)) continue;
        Obstacle o; setHull(o, small.points, small.indices); o.mass = M.crush->mass; o.body = 0; o.velocity[0] = velocity.x; o.velocity[1] = velocity.y; o.velocity[2] = velocity.z; out.obstacles.push_back(o);
    }
}
}  // namespace
void carsMeet(const CrashCar& a, const float A[12], const float va[3], const float wa[3], const CrashCar& b, const float B[12], const float vb[3], const float wb[3], Impact& forA, Impact& forB) {
    forA = Impact(); forB = Impact(); if (!a.model || !b.model) return; const float ma = a.model->crush->mass, mb = b.model->crush->mass, half = std::sqrt(.5f); const F3 m = (v3(va) * ma + v3(vb) * mb) * (1 / (ma + mb)), ua = (v3(va) - m) * half, ub = (v3(vb) - m) * half;
    auto into = [](const float* R, F3 v) { return F3{R[0] * v.x + R[3] * v.y + R[6] * v.z, R[1] * v.x + R[4] * v.y + R[7] * v.z, R[2] * v.x + R[5] * v.y + R[8] * v.z}; }; auto put = [](float* o, F3 v) { o[0] = v.x; o[1] = v.y; o[2] = v.z; };
    put(forA.velocity, into(A, ua)); put(forB.velocity, into(B, ub)); put(forA.spin, into(A, v3(wa) * half)); put(forB.spin, into(B, v3(wb) * half)); forA.ground = A[4] > .8f; forB.ground = B[4] > .8f;
    asObstacle(a, A, b, B, into(A, ub), forA); asObstacle(b, B, a, A, into(B, ua), forB);
}
}  // namespace vg
