// vk_wreck.cpp - the meshes of a wrecked car: every piece bent with the body, held or hanging, broken glass, open ends, debris.
#include "vk_crash_move.h"
#include <atomic>
#include <chrono>
#include <map>
#include <unordered_map>

namespace vg {
using namespace wreck;
namespace {
struct Hub { F3 was, now, axis, axisWas; float r, half; };      // a tyre: the sheet around it may not enter it

// the outer face of a part, to tell how far behind it something lies
struct Skin {
    static constexpr float g = .03f; std::unordered_map<int64_t, std::vector<F3>> cell; static int64_t key(int a, int b, int c) { return (int64_t(a + 2048) << 24) | (int64_t(b + 2048) << 12) | int64_t(c + 2048); }
    void add(F3 p) { auto& q = cell[key(int(std::floor(p.x / g)), int(std::floor(p.y / g)), int(std::floor(p.z / g)))]; for (auto& e : q) if (len(e - p) < .006f) return; q.push_back(p); }
    float depth(F3 x, F3 o) const {      // along o, -1: nothing there within a foot
        float best = 1e9f, at = -1; for (float s = 0; s < .32f; s += (s < .12f ? .5f : 1.f) * g) { const F3 p = x + o * s; const int c[3] = {int(std::floor(p.x / g)), int(std::floor(p.y / g)), int(std::floor(p.z / g))};
            for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) for (int k = -1; k <= 1; ++k) { auto it = cell.find(key(c[0] + i, c[1] + j, c[2] + k)); if (it != cell.end()) for (auto& v : it->second) { const F3 e = v - x; if (len(e) < .0065f) return 0; const float t = dot(e, o); if (t < -.002f || t > .33f) continue; const float away = len(e - o * t) + .15f * t; if (away < best) { best = away; at = t; } } } if (best < .012f) break; }
        return best < .06f ? std::max(0.f, at) : -1;
    }
};
struct Way {      // everything that happens to one piece, its parents included
    const CrushField* field = nullptr; std::vector<Mover> chain;      // own first
    const std::vector<Hub>* hubs = nullptr; float folds = 1; bool away = false;      // off the car
    float from = -1, to = 1;      // the middle line of the car
    // away from the car: what the lattice says, or away from the middle line where a wall stands alone (the tailgate of a load bed)
    F3 outward(F3 x, const CrushPoint& q) const { const F3 o = v3(q.out), r = unit(x - F3{0, .6f, std::clamp(x.z, from, to)}); return len(o) > .35f && dot(o, r) > .2f * len(o) ? unit(o) : r; }
    F3 place(F3 x, CrushPoint* c, float wave = 1) const {
        const float p[3] = {x.x, x.y, x.z}; const CrushPoint q = field->at(p, wave * folds * chain[0].folds); F3 y = v3(q.pos); if (c) *c = q;
        for (size_t i = 0; i < chain.size(); ++i) { const Mover& m = chain[i]; if (m.stiff > 0 && i == 0) { F3 d = (m.own(x) - y) * m.stiff; const float l = len(d); if (!away && l > .014f) d = d * (.014f / l); y = y + d; } if (m.tent.any) y = y + m.tent.n * m.tent.at(x); if (m.posed) y = m.pose(y); }
        if (hubs) for (auto& h : *hubs) {
            const F3 e = y - h.now; const float a = dot(e, h.axis); if (std::fabs(a) > h.half) continue; const F3 rad = e - h.axis * a; const float r = len(rad); if (r > h.r || r < .3f * h.r) continue; const F3 e0 = x - h.was; const float a0 = dot(e0, h.axisWas); if (std::fabs(a0) < h.half && len(e0 - h.axisWas * a0) < h.r) continue;
            const float in = h.half - std::fabs(a), up = h.r - r; if (in < .8f * up) y = y + h.axis * (a > 0 ? in : -in); else y = y + rad * (up / r);
        }
        return y;
    }
    // the way out of the sheet as it lies now, its folds left aside
    F3 facing(F3 x, F3 o) const { const float w = .016f; const F3 t = unit(std::fabs(o.y) < .8f ? cross(o, F3{0, 1, 0}) : cross(o, F3{1, 0, 0})), u = cross(o, t); return unit(cross(place(x + t * w, nullptr, 0) - place(x - t * w, nullptr, 0), place(x + u * w, nullptr, 0) - place(x - u * w, nullptr, 0))); }
    enum Layer : uint8_t { SKIN, LINING, UNDER, DEEP, OVER };      // UNDER: whatever lies under a lid; DEEP: the floor of a load bed; OVER: a plate or badge on the sheet
    void vertex(Vertex& v, CrushPoint* c, uint8_t layer = SKIN, const Skin* skin = nullptr) const {
        const F3 x = v3(v.pos), N = unit(v3(v.nrm)), a = unit(std::fabs(N.y) < .8f ? cross(N, F3{0, 1, 0}) : cross(N, F3{1, 0, 0})), b = cross(N, a); const float e = .003f; CrushPoint q{}; F3 y = place(x, &q); if (c) *c = q;
        F3 r = cross(place(x + a * e, nullptr) - place(x - a * e, nullptr), place(x + b * e, nullptr) - place(x - b * e, nullptr)); const float l = len(r); r = l > 1e-13f ? r * (1 / l) : N;
        // Of two layers close together the inner one follows the outer one at the distance it had, however hard they are pressed together.
        if (layer == OVER) y = y + facing(x, outward(x, q)) * (.008f * smooth(.004f, .10f, q.squeeze));
        else if (q.squeeze > .01f && (layer != SKIN || skin)) {
            const F3 o = outward(x, q); const float back = 1.5f * q.fold * folds * chain[0].folds, much = smooth(.01f, .20f, q.squeeze);
            if (layer == UNDER) y = y - o * ((.05f + back) * much); else if (layer == DEEP) { const float up = y.y; y = y - facing(x, o) * ((.10f + back) * much); y.y = std::min(y.y, up); y.z += .16f * much * smooth(from, from - .5f, x.z); }
            else if (skin && (layer == LINING || dot(N, o) < -.25f)) { const float d = skin->depth(x, o); if (d >= 0) { const F3 top = x + o * d; const float press = smooth(.06f, .30f, q.squeeze); const F3 z = place(top, nullptr) - facing(top, o) * (std::min(d, .004f) + d + press * (std::min(d, .006f) - d)); y = y + (z - y) * smooth(.01f, .08f, q.squeeze); } else y = y - o * ((.018f + back) * much); }
        }
        put(v.pos, y); put(v.nrm, r);
    }
};
float foldsOf(const std::string& n) { return n == "Interior" || n == "Engine" || starts(n, "Wiper") ? 0 : starts(n, "Bumper") || starts(n, "Grille") || starts(n, "Tail_Vent") ? .60f : starts(n, "Headlamp") || starts(n, "Tail") || starts(n, "Lamp_") || starts(n, "Trunk_Tail") ? .35f : starts(n, "Mirror") || starts(n, "Badge") || starts(n, "Plate") || starts(n, "Exhaust") ? .10f : n == "Crash_Rear" ? .75f : starts(n, "Crash_") ? .30f : 1; }

// Cuts edges until the bent mesh follows the bent surface to `tol`. An edge is judged by its two ends alone, so both triangles
// along it, also in another part of the same piece, agree. `fine`: extra wish for the edge length at a place (0 = none).
template <class W> void refine(Part& p, const Way& way, float tol, float least, const W& fine) {
    for (int round = 0; round < 9; ++round) {
        std::unordered_map<uint64_t, uint32_t> mids; bool any = false; std::vector<uint32_t> idx; idx.reserve(p.indices.size() + p.indices.size() / 4); std::vector<F3> at(p.verts.size()); std::vector<uint8_t> have(p.verts.size(), 0);
        auto moved = [&](uint32_t a) { if (a >= at.size()) return way.place(v3(p.verts[a].pos), nullptr); if (!have[a]) { have[a] = 1; at[a] = way.place(v3(p.verts[a].pos), nullptr); } return at[a]; };
        auto mid = [&](uint32_t a, uint32_t b) -> uint32_t {
            const uint64_t key = (uint64_t(std::min(a, b)) << 32) | std::max(a, b); auto it = mids.find(key); if (it != mids.end()) return it->second;
            const F3 x = v3(p.verts[a].pos), y = v3(p.verts[b].pos); const float l = len(y - x); bool cut = false;
            if (l > least) { const F3 X = moved(a), Y = moved(b); const int n = l > .06f ? 7 : l > .03f ? 3 : 1; for (int i = 1; i <= n && !cut; ++i) { const float t = float(i) / float(n + 1); cut = len(way.place(x + (y - x) * t, nullptr) - (X + (Y - X) * t)) > tol; } }
            if (!cut) { const float f = fine((x + y) * .5f); cut = f > 0 && l > f; }
            if (!cut) return mids[key] = UINT32_MAX;
            Vertex v = p.verts[a]; const Vertex w = p.verts[b]; put(v.pos, (x + y) * .5f); put(v.nrm, unit(v3(v.nrm) + v3(w.nrm))); v.uv[0] = std::max(v.uv[0], w.uv[0]); p.verts.push_back(v); any = true; return mids[key] = uint32_t(p.verts.size() - 1);
        };
        for (auto& s : p.submeshes) {
            const uint32_t first = uint32_t(idx.size());
            for (uint32_t i = s.firstIndex; i + 2 < s.firstIndex + s.indexCount; i += 3) {
                const uint32_t v[3] = {p.indices[i], p.indices[i + 1], p.indices[i + 2]}; if (v[0] == v[1] && v[0] == v[2]) continue; uint32_t e[3]; int n = 0; for (int k = 0; k < 3; ++k) { e[k] = mid(v[k], v[(k + 1) % 3]); n += e[k] != UINT32_MAX; }
                auto T = [&](uint32_t a, uint32_t b, uint32_t c) { idx.push_back(a); idx.push_back(b); idx.push_back(c); };
                if (n == 0) T(v[0], v[1], v[2]); else if (n == 3) { T(v[0], e[0], e[2]); T(e[0], v[1], e[1]); T(e[2], e[1], v[2]); T(e[0], e[1], e[2]); }
                else { int k = 0; if (n == 1) while (e[k] == UINT32_MAX) ++k; else while (e[k] != UINT32_MAX) ++k; const uint32_t a = v[k], b = v[(k + 1) % 3], c = v[(k + 2) % 3]; if (n == 1) { T(a, e[k], c); T(e[k], b, c); } else { const uint32_t x = e[(k + 1) % 3], y = e[(k + 2) % 3]; T(a, b, x); T(a, x, y); T(y, x, c); } }
            }
            s.firstIndex = first; s.indexCount = uint32_t(idx.size()) - first;
        }
        p.indices.swap(idx); if (!any) break;
    }
}
// brittle plastic breaks out in pieces: which piece a point belongs to, and that piece's luck
float luck(F3 x, float size) {
    const float q[3] = {x.x / size, x.y / size, x.z / size}; const int b[3] = {int(std::floor(q[0])), int(std::floor(q[1])), int(std::floor(q[2]))}; float best = 1e9f, r = 0;
    for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) for (int k = -1; k <= 1; ++k) { uint32_t h = mixed(uint32_t(b[0] + i) * 73856093u ^ uint32_t(b[1] + j) * 19349663u ^ uint32_t(b[2] + k) * 83492791u); float d = 0; const int c[3] = {b[0] + i, b[1] + j, b[2] + k}; for (int a = 0; a < 3; ++a) { h = mixed(h + 77u); const float e = float(c[a]) + float(h & 0xffff) / 65536.f - q[a]; d += e * e; } if (d < best) { best = d; r = float(mixed(h) & 0xffff) / 65536.f; } }
    return r;
}
void append(Part& to, const Part& q) {
    const uint32_t base = uint32_t(to.verts.size()); to.verts.insert(to.verts.end(), q.verts.begin(), q.verts.end()); for (auto& s : q.submeshes) { const uint32_t f = uint32_t(to.indices.size()); for (uint32_t i = 0; i < s.indexCount; ++i) to.indices.push_back(base + q.indices[s.firstIndex + i]); to.submeshes.push_back({s.material, f, s.indexCount}); }
}
int addMaterial(std::vector<Material>& M, const char* n, float r, float g, float b, float met, float ro, float op) { for (size_t i = 0; i < M.size(); ++i) if (M[i].name == n) return int(i); Material q{}; q.name = n; q.base[0] = r; q.base[1] = g; q.base[2] = b; q.metallic = met; q.roughness = ro; q.opacity = op; q.clearcoatRoughness = .2f; M.push_back(q); return int(M.size()) - 1; }

// a pane in pieces: `web` keeps all of them in place with white cracks between them, otherwise only what still sits in the frame
Part brokenPane(const VehicleMesh& m, const GlassPane& g, const float at[3], bool web, int lod, uint32_t seed, int white) {
    Part out; out.kind = m.parts[size_t(g.part)].kind; ShatterOptions so; so.seed = seed; so.web = web; so.hasImpact = web; std::memcpy(so.impact, at, 12); so.size = web ? (lod == 0 ? .034f : lod == 1 ? .05f : .10f) : std::max(lod > 1 ? .045f : .024f, .72f * std::sqrt(g.area / 900)); so.thickness = web ? .005f : .004f; const auto S = shatterPane(m, g, so);
    auto key = [](F3 q) { return (int64_t(std::lround(q.x * 5000)) * 73856093) ^ (int64_t(std::lround(q.y * 5000)) * 19349663) ^ (int64_t(std::lround(q.z * 5000)) * 83492791); }; std::unordered_map<int64_t, int> twice;
    struct Rim { F3 a, b, n; }; std::vector<std::vector<Rim>> rims(S.size());
    for (size_t i = 0; i < S.size(); ++i) { const Part& q = S[i].mesh; for (size_t v = 2 * size_t(S[i].faceVerts); v + 3 < q.verts.size(); v += 4) { rims[i].push_back({v3(q.verts[v].pos), v3(q.verts[v + 1].pos), v3(q.verts[v].nrm)}); ++twice[key((rims[i].back().a + rims[i].back().b) * .5f)]; } }
    Dice dice{mixed(seed + 11u)};
    for (size_t i = 0; i < S.size(); ++i) {
        Part q = S[i].mesh; const F3 c = v3(S[i].center); bool edge = false; for (auto& r : rims[i]) edge |= twice[key((r.a + r.b) * .5f)] < 2;
        if (!web) { const F3 w = c * 7.f; const float n = .5f + .25f * (std::sin(w.x * 1.3f + w.z * 2.1f + float(seed & 63)) + std::sin(w.y * 2.7f - w.z * 1.7f)); if (!edge || n + dice(-.18f, .18f) < (c.y < g.center[1] ? .46f : .68f)) continue; append(out, q); continue; }
        // every shard leans a little its own way, so each of them mirrors something else
        const F3 lean{dice(-1, 1), dice(-1, 1), dice(-1, 1)}; const float near = std::max(.12f, 1 - 1.4f * len(c - v3(at))); for (auto& v : q.verts) put(v.nrm, unit(v3(v.nrm) + lean * (.045f * near)));
        const F3 up = unit(v3(q.verts[0].nrm)); Submesh s{white, uint32_t(q.indices.size()), 0}; if (lod < 3) for (auto& r : rims[i]) { if (twice[key((r.a + r.b) * .5f)] < 2) continue; const float w = (lod == 0 ? .00035f : .0005f) * (.4f + 1.6f * near) * dice(.5f, 1.4f); const F3 h = up * .0006f, in = r.n * -w; const uint32_t b = uint32_t(q.verts.size()); const F3 p[4] = {r.a + h, r.b + h, r.b + in + h, r.a + in + h}; for (auto& e : p) { Vertex v = q.verts[0]; put(v.pos, e); put(v.nrm, unit(up + r.n * .5f)); q.verts.push_back(v); } const bool turn = dot(cross(p[1] - p[0], p[2] - p[0]), up) < 0; for (int k : {0, turn ? 2 : 1, turn ? 1 : 2, 0, turn ? 3 : 2, turn ? 2 : 3}) q.indices.push_back(b + uint32_t(k)); s.indexCount += 6; }
        if (s.indexCount) q.submeshes.push_back(s); append(out, q);
    }
    // one draw per material
    std::map<int, std::vector<uint32_t>> by; for (auto& s : out.submeshes) by[s.material].insert(by[s.material].end(), out.indices.begin() + s.firstIndex, out.indices.begin() + s.firstIndex + s.indexCount); out.indices.clear(); out.submeshes.clear(); for (auto& b : by) { out.submeshes.push_back({b.first, uint32_t(out.indices.size()), uint32_t(b.second.size())}); out.indices.insert(out.indices.end(), b.second.begin(), b.second.end()); }
    return out;
}
}  // namespace

std::vector<Part> wheelParts(const CrashMesh& c, int w) {
    std::vector<Part> out; if (w < 0 || w > 3) return out; const auto& W = c.car.wheels[w]; const std::vector<Part>& T = W.front || c.car.wheelRear.empty() ? c.car.wheel : c.car.wheelRear; const float r0 = W.front ? c.car.wheelRadius : c.car.wheelRadiusRear; static const char* side[4] = {"_FL", "_FR", "_RL", "_RR"};
    for (auto& t : T) { Part p = t; p.name = std::string("Wheel") + side[w] + "_" + t.name; p.kind = PK_STATIC; for (auto& v : p.verts) { F3 x = v3(v.pos), n = v3(v.nrm); if (W.leftSide) { x.x = -x.x; n.x = -n.x; } Rigid R; std::memcpy(R.R, c.wheelPose[w], 36); x = R.turn(x); n = R.turn(n); if (c.flat[w] > 0 && starts(t.name, "Tyre")) flatTyre(&x.x, &n.x, r0, c.flat[w]); put(v.pos, x + v3(W.pos)); put(v.nrm, n); } if (W.leftSide) for (size_t i = 0; i + 2 < p.indices.size(); i += 3) std::swap(p.indices[i + 1], p.indices[i + 2]); out.push_back(std::move(p)); }
    return out;
}
void flatTyre(float x[3], float n[3], float radius, float sink) {
    // the lowest part of the tyre lies on the road; the wall above it bulges sideways
    const float k = std::clamp((x[1] + radius) / (3.2f * sink), 0.f, 1.f); if (k >= 1 || sink <= 0) return; const float lie = sink - radius, bulge = .55f * sink * std::sin(3.1416f * std::sqrt(k));
    x[1] = std::max(lie, lie + 2.2f * sink * k * k * (1.5f - .5f * k)); x[0] += x[0] > 0 ? bulge : -bulge; if (k < .12f) { const F3 q = unit(F3{.3f * n[0], -1, .3f * n[2]}); put(n, q); }
}

void standing(const CrashMesh& c, float body[12]) {
    Rigid pose; float y[4]; F3 hub[4]; for (int k = 0; k < 4; ++k) { hub[k] = v3(c.car.wheels[k].pos); const float r = c.car.wheels[k].front || c.car.wheelRear.empty() ? c.car.wheelRadius : c.car.wheelRadiusRear; y[k] = hub[k].y - (c.wheelOff[k] ? .17f : r - c.flat[k]); }      // without the wheel it lies on its disc
    // the plane through the four points it stands on, as close as it goes
    F3 mid{0, 0, 0}; float h = 0; for (int k = 0; k < 4; ++k) { mid = mid + hub[k] * .25f; h += .25f * y[k]; } float xx = 1e-4f, zz = 1e-4f, xy = 0, zy = 0; for (int k = 0; k < 4; ++k) { const float a = hub[k].x - mid.x, b = hub[k].z - mid.z; xx += a * a; zz += b * b; xy += a * (y[k] - h); zy += b * (y[k] - h); }
    const float gx = std::clamp(xy / xx, -.12f, .12f), gz = std::clamp(zy / zz, -.08f, .08f); mid.y = h; pose = after(about(mid, {0, 0, 1}, -std::atan(gx)), about(mid, {1, 0, 0}, std::atan(gz)));
    float low = 9; for (int k = 0; k < 4; ++k) low = std::min(low, pose({hub[k].x, y[k], hub[k].z}).y); pose.t.y -= low * .5f + h * .5f; std::memcpy(body, pose.R, 36); put(body + 9, pose.t);
}

CrashMesh wreckMesh(const CrashCar& c, const VehicleMesh& intact, int lod, const WreckOptions& o) {
    const auto t0 = std::chrono::steady_clock::now(); CrashMesh out; VehicleMesh& m = out.car; m = intact; for (int k = 0; k < 4; ++k) for (int i = 0; i < 9; ++i) out.wheelPose[k][i] = i % 4 == 0; if (!c.model) return out;
    const auto& D = c.model->pieces; const size_t P0 = m.parts.size(); std::map<std::string, int> byName; for (size_t k = 0; k < D.size(); ++k) byName[D[k].name] = int(k); std::vector<int> owner(P0, 0); for (auto& g : groupPieces(m)) { auto it = byName.find(g.name); if (it != byName.end()) for (int i : g.parts) owner[size_t(i)] = it->second; }
    // ---- one field for the car, and one for each moment something came off
    std::vector<std::unique_ptr<CrushField>> fields; fields.emplace_back(new CrushField(c.crush)); std::map<const void*, const CrushField*> frozen; static const std::vector<float> none; auto gone = [&](int k) { while (k > 0) { if (c.pieces[size_t(k)].state == PieceState::Off) return k; k = D[size_t(k)].parent; } return 0; };
    std::vector<Hub> hubs; const CarFrame& f = c.model->crush->frame;
    for (int w = 0; w < 4; ++w) {
        int piece = -1; for (size_t k = 0; k < D.size(); ++k) if (D[k].wheel == w) piece = int(k); const bool off = piece > 0 && c.pieces[size_t(piece)].state == PieceState::Off; const CrushField* F = fields[0].get(); if (off && c.pieces[size_t(piece)].frozen) { fields.emplace_back(new CrushField(*c.model->crush, *c.pieces[size_t(piece)].frozen, none)); F = fields.back().get(); }
        float t[3]; F->rigid(f.hub[w], f.tyreR[w], out.wheelPose[w], t); for (int a = 0; a < 3; ++a) m.wheels[w].pos[a] += t[a]; out.wheelOff[w] = off; out.flat[w] = c.drive.burst[w] ? .20f * f.tyreR[w] : 0; if (off) continue;
        Hub h; h.was = v3(f.hub[w]); h.now = h.was + v3(t); h.axisWas = {1, 0, 0}; h.axis = unit(F3{out.wheelPose[w][0], out.wheelPose[w][3], out.wheelPose[w][6]}); h.r = f.tyreR[w] + .007f; h.half = .5f * f.tyreW[w] + .006f; if (len(v3(t)) > .002f || !c.last.steps || true) hubs.push_back(h);
    }
    std::vector<Way> ways(D.size()); std::vector<int> root(D.size(), 0);
    for (size_t k = 0; k < D.size(); ++k) {
        root[k] = gone(int(k)); const CrushField* F = fields[0].get(); if (root[k]) { const auto& q = c.pieces[size_t(root[k])]; if (q.frozen) { auto& e = frozen[q.frozen.get()]; if (!e) { fields.emplace_back(new CrushField(*c.model->crush, *q.frozen, q.frozenScrape ? *q.frozenScrape : none)); e = fields.back().get(); } F = e; } }
        Way& W = ways[k]; W.field = F; W.folds = o.folds ? 1.f : 0.f; W.from = f.rear + .9f; W.to = f.front - .9f; W.chain.emplace_back(); W.chain[0].folds = foldsOf(D[k].name); if (!root[k]) W.hubs = &hubs;
        for (int q = int(k); q > 0; q = D[size_t(q)].parent) { if (q != int(k)) W.chain.emplace_back(); Mover& M = W.chain.back(); if (D[size_t(q)].wheel < 0) { if (q == int(k)) { stiffness(M, D[size_t(q)].name, c.model->feel[size_t(q)], *F); if (root[k]) { const std::string& n = D[k].name; W.away = true; M.stiff = std::max(M.stiff, starts(n, "Bumper") || starts(n, "Grille") || starts(n, "Splitter") || starts(n, "Sill") ? .60f : starts(n, "Door_") ? .30f : isLid(n) || starts(n, "Fender") ? .12f : .50f); } } if (isLid(D[size_t(q)].name)) M.tent.lay(*F, D[size_t(q)], c.model->feel[size_t(q)]); } if (c.pieces[size_t(q)].state == PieceState::Loose) { std::memcpy(M.pose.R, c.pieces[size_t(q)].pose, 36); M.pose.t = v3(c.pieces[size_t(q)].pose + 9); M.posed = true; } if (q == root[k]) break; }
    }
    // ---- glass first: the panes of this level of detail, matched to those of the model by where they are
    std::vector<int> partOf; std::vector<Part> glass; 
    {
        const auto panes = findPanes(m); std::vector<GlassPane> out2; std::vector<std::pair<GlassPane, int>> todo; for (auto& g : panes) { int best = -1; float bd = .15f; for (size_t i = 0; i < c.model->panes.size(); ++i) { const auto& q = c.model->panes[i]; if (q.part != m.parts[size_t(g.part)].name) continue; const float d = len(v3(q.center) - v3(g.center)); if (d < bd) { bd = d; best = int(i); } } if (best >= 0 && c.panes[size_t(best)].state != PaneState::Whole) todo.push_back({g, best}); }
        const int white = todo.empty() ? 0 : addMaterial(m.materials, "Glass_Crack", .74f, .80f, .80f, 0, .38f, 1); glass.resize(todo.size()); std::vector<std::thread> th; if (o.cracks) for (size_t i = 0; i < todo.size(); ++i) th.emplace_back([&, i] { const auto& s = c.panes[size_t(todo[i].second)]; if (lod < 4) glass[i] = brokenPane(m, todo[i].first, s.at, s.state == PaneState::Cracked, lod, c.seed * 31u + uint32_t(todo[i].second), white); glass[i].name = m.parts[size_t(todo[i].first.part)].name + "_Glass" + std::to_string(todo[i].second); }); for (auto& t : th) t.join();
        for (size_t i = 0; i < todo.size(); ++i) { removePane(m, todo[i].first); if (!glass[i].indices.empty()) { partOf.push_back(owner[size_t(todo[i].first.part)]); m.parts.push_back(std::move(glass[i])); } }
    }
    // ---- what stands behind the pieces that came off
    bool behindSheet = false; if (c.openFront || c.openRear) {
        const Inner in = buildInner(intact, f, std::min(lod, 3)); if (!in.parts.empty()) { const int shift = int(m.materials.size()) - int(intact.materials.size()); if (c.openFront) dropTriangles(m, in.front); if (c.openRear) { dropTriangles(m, in.rear); behindWall(m, in.wall); behindSheet = in.wall.behindSheet; } m.materials.insert(m.materials.end(), in.materials.begin(), in.materials.end()); for (auto p : in.parts) if (p.name == "Crash_Front" ? c.openFront : c.openRear) { for (auto& s : p.submeshes) if (s.material >= int(intact.materials.size())) s.material += shift; m.parts.push_back(std::move(p)); partOf.push_back(0); } }
    }
    owner.insert(owner.end(), partOf.begin(), partOf.end()); const size_t P = m.parts.size(); out.paint.resize(P);
    // ---- brittle things chip, sheet is cut fine where it bends, then everything goes where it went
    std::vector<uint8_t> glassy(m.materials.size(), 0); for (size_t i = 0; i < m.materials.size(); ++i) { const std::string& n = m.materials[i].name; glassy[i] = starts(n, "Glass_Lamp") || starts(n, "Tail_Lens") || n == "Lamp_Frit" || n == "Tail_Frame" ? 2 : starts(n, "Grille") || n == "Plastic_Black_Gloss" || n == "Plastic_Black_Satin" ? 1 : 0; }
    std::vector<uint8_t> lining(m.materials.size(), 0); for (size_t i = 0; i < m.materials.size(); ++i) { const std::string& n = m.materials[i].name; lining[i] = n == "Panel_Frame" || n == "Panel_Gap" || n == "Carpet" || n == "Carpet_Light" || n == "Hood_Felt" || n == "Bay_Liner" || n == "Wheelhouse_Liner" || n == "Door_Jamb_Paint" || n == "Undertray"; }
    const float tol = lod == 0 ? .0011f : lod == 1 ? .0022f : lod == 2 ? .005f : lod == 3 ? .012f : .03f, least = lod == 0 ? .011f : lod == 1 ? .018f : lod == 2 ? .04f : .09f;
    std::vector<size_t> order(P); for (size_t i = 0; i < P; ++i) order[i] = i; std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return m.parts[a].indices.size() > m.parts[b].indices.size(); });
    auto work = [&](size_t i) {
        Part& p = m.parts[i]; if (p.verts.empty()) return; const int k = owner[i]; Way way = ways[size_t(k)]; if (k == 0) way.chain[0].folds = foldsOf(p.name); const bool pane = i >= P0 && p.name.find("_Glass") != std::string::npos, tight = p.name == "Interior" || p.name == "Engine"; if (tight || i >= P0) way.hubs = nullptr;
        float lo[3] = {9, 9, 9}, hi[3] = {-9, -9, -9}; for (auto& v : p.verts) for (int a = 0; a < 3; ++a) { lo[a] = std::min(lo[a], v.pos[a]); hi[a] = std::max(hi[a], v.pos[a]); } bool still = !way.field->touched(lo, hi); for (auto& M : way.chain) still = still && !M.posed && M.stiff == 0 && !M.tent.any; if (still) return;
        const std::string& kn = D[size_t(k)].name; const bool lamp = starts(kn, "Headlamp") || starts(kn, "Taillamp") || kn == "Trunk_Taillamp", brittle = lod < 3 && (lamp || kn == "Grille" || starts(p.name, "Grille") || starts(p.name, "Mirror"));
        auto risk = [&](F3 x, int g) { const float q[3] = {x.x, x.y, x.z}; const CrushPoint r = way.field->at(q, 0); return (g == 2 ? 1.f : .55f) * smooth(.10f, .55f, r.squeeze + .9f * r.scrape); };
        if (o.refine && !pane) refine(p, way, tight ? 3 * tol : tol, tight ? 3 * least : least, [&](F3 x) { return brittle && risk(x, 2) > .02f ? (lod == 0 ? .008f : lod == 1 ? .012f : .03f) : 0.f; });
        if (brittle) { for (auto& s : p.submeshes) if (const int g = glassy[size_t(s.material)]) for (uint32_t t = s.firstIndex; t + 2 < s.firstIndex + s.indexCount; t += 3) { const F3 x = (v3(p.verts[p.indices[t]].pos) + v3(p.verts[p.indices[t + 1]].pos) + v3(p.verts[p.indices[t + 2]].pos)) * (1.f / 3); if (luck(x, g == 2 ? .030f : .045f) < risk(x, g)) p.indices[t + 1] = p.indices[t + 2] = p.indices[t]; } }
        std::vector<uint8_t> layer(p.verts.size(), p.name == "Bed" ? Way::DEEP : p.name == "Engine" || p.name == "Crash_Front" || (p.name == "Crash_Rear" && behindSheet) ? Way::UNDER : Way::SKIN); Skin skin; const bool sheet = !pane && !tight && lod < 4 && i < P0 && !lamp && p.name != "Bed" && !starts(p.name, "Mirror") && !starts(p.name, "Wheelhouse") && !starts(p.name, "Underbody");
        if (p.name == "Interior") for (size_t a = 0; a < p.verts.size(); ++a) if (p.verts[a].pos[2] < f.rear + .9f) layer[a] = Way::UNDER;      // the boot stays inside its panels
        if (sheet) {
            for (auto& s : p.submeshes) if (lining[size_t(s.material)]) for (uint32_t t = 0; t < s.indexCount; ++t) layer[p.indices[s.firstIndex + t]] = Way::LINING; for (auto& s : p.submeshes) if (!lining[size_t(s.material)]) for (uint32_t t = 0; t < s.indexCount; ++t) layer[p.indices[s.firstIndex + t]] = Way::SKIN;
            for (size_t a = 0; a < p.verts.size(); ++a) if (layer[a] == Way::SKIN) { const F3 x = v3(p.verts[a].pos); const CrushPoint q = way.field->at(p.verts[a].pos, 0); if (q.squeeze > .004f && dot(unit(v3(p.verts[a].nrm)), way.outward(x, q)) > .3f) skin.add(x); }
        }
        if (p.name == "Bed") for (auto& s : p.submeshes) if (m.materials[size_t(s.material)].role == R_PAINT || m.materials[size_t(s.material)].name == "Door_Jamb_Paint") for (uint32_t t = 0; t < s.indexCount; ++t) layer[p.indices[s.firstIndex + t]] = Way::SKIN;      // its outer walls
        for (auto& s : p.submeshes) if (starts(m.materials[size_t(s.material)].name, "Number_Plate") || (starts(p.name, "Plate") && m.materials[size_t(s.material)].name == "Dash_Trim_Ink")) for (uint32_t t = 0; t < s.indexCount; ++t) layer[p.indices[s.firstIndex + t]] = Way::OVER;
        auto& paint = out.paint[i]; paint.resize(p.verts.size()); for (size_t a = 0; a < p.verts.size(); ++a) { CrushPoint q; Vertex& v = p.verts[a]; way.vertex(v, &q, layer[a], sheet ? &skin : nullptr); auto B = [](float x) { return uint8_t(std::clamp(x, 0.f, 1.f) * 255.f + .5f); }; paint[a] = {B(smooth(.12f, 1.5f, q.scrape)), B(q.crest * way.folds * way.chain[0].folds), 0, B(.5f * smooth(.03f, .45f, q.squeeze + .15f * q.scrape))}; }
    };
    { std::atomic<size_t> next{0}; std::vector<std::thread> th; const unsigned n = std::min(8u, std::max(1u, std::thread::hardware_concurrency())); for (unsigned a = 0; a < n; ++a) th.emplace_back([&] { for (size_t i; (i = next++) < P;) work(order[i]); }); for (auto& t : th) t.join(); }
    // ---- pieces that came off leave the car
    std::map<int, CrashMesh::Debris> heap; for (size_t i = 0; i < P; ++i) { const int r = root[size_t(owner[i])]; if (!r) continue; auto& q = heap[r]; q.piece = r; if (o.debris && !m.parts[i].indices.empty()) { q.parts.push_back(m.parts[i]); q.paint.push_back(out.paint[i]); } Part& p = m.parts[i]; p.verts.clear(); p.indices.clear(); p.submeshes.clear(); out.paint[i].clear(); }
    for (int w = 0; w < 4; ++w) if (out.wheelOff[w]) for (size_t k = 0; k < D.size(); ++k) if (D[k].wheel == w) { auto& q = heap[int(k)]; q.piece = int(k); if (o.debris) { q.parts = wheelParts(out, w); q.paint.resize(q.parts.size()); } }
    if (o.debris) for (auto& h : heap) { auto& q = h.second; const auto& d = D[size_t(h.first)]; q.mass = d.mass; for (size_t k = 1; k < D.size(); ++k) if (int(k) != h.first && root[k] == h.first) q.mass += D[k].mass; std::vector<float> pts; F3 mid{0, 0, 0}; size_t n = 0; for (auto& p : q.parts) { const size_t step = std::max<size_t>(1, p.verts.size() / 2500); for (size_t v = 0; v < p.verts.size(); v += step) { for (float x : p.verts[v].pos) pts.push_back(x); mid = mid + v3(p.verts[v].pos); ++n; } } put(q.center, mid * (1.f / float(std::max<size_t>(1, n)))); Hull H; if (convexHull(pts, 48, .008f, H)) q.hulls.push_back(std::move(H)); out.off.push_back(std::move(q)); }
    out.ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count(); return out;
}
}  // namespace vg
