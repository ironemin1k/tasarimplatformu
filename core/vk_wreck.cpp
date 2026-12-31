// vk_wreck.cpp - the meshes of a wrecked car: every piece bent with the body, held or hanging, broken glass, open ends, debris.
#include "vk_break.h"
#include "vk_detail.h"
#include <atomic>
#include <chrono>
#include <map>
#include <unordered_map>
#include <unordered_set>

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
    F3 place(F3 x, CrushPoint* c, float wave = 1, float* push = nullptr) const {      // push: how far a tyre pressed it aside, and to where: whole numbers 10 sideways, 20 round it, 30 off the road
        const float p[3] = {x.x, x.y, x.z}; const CrushPoint q = field->at(p, wave * folds * chain[0].folds); F3 y = v3(q.pos); if (c) *c = q;
        for (size_t i = 0; i < chain.size(); ++i) { const Mover& m = chain[i]; if (m.stiff > 0 && i == 0) { F3 d = (m.own(x) - y) * m.stiff; const float l = len(d); if (!away && l > .014f) d = d * (.014f / l); y = y + d; } if (m.tent.any) y = y + m.tent.n * m.tent.at(x); for (auto& b : m.bends) y = bent(b, y, x); }
        if (hubs) for (auto& h : *hubs) {
            const F3 e = y - h.now; const float a = dot(e, h.axis); if (std::fabs(a) > h.half) continue; const F3 rad = e - h.axis * a; const float r = len(rad); if (r > h.r || r < .3f * h.r) continue; const F3 e0 = x - h.was; const float a0 = dot(e0, h.axisWas); if (std::fabs(a0) < h.half && len(e0 - h.axisWas * a0) < h.r) continue;
            const float in = h.half - std::fabs(a), up = h.r - r; if (push) *push = in < .8f * up ? 10 + std::min(in, 1.f) : (rad.y < -.45f * r ? 30 : 20) + std::min(up, 1.f); if (in < .8f * up) y = y + h.axis * (a > 0 ? in : -in); else if (rad.y < -.45f * r) {      // under it is the road: out to the side it came from
                F3 way = cross(h.axis, F3{0, 1, 0}); way = unit(way) * (dot(way, F3{e0.x, 0, e0.z}) < 0 ? -1.f : 1.f); y = y + way * (std::sqrt(std::max(0.f, h.r * h.r - rad.y * rad.y)) - dot(rad, way)); }
            else y = y + rad * (up / r);
        }
        return y;
    }
    // the way out of the sheet as it lies now, its folds left aside
    F3 facing(F3 x, F3 o) const { const float w = .016f; const F3 t = unit(std::fabs(o.y) < .8f ? cross(o, F3{0, 1, 0}) : cross(o, F3{1, 0, 0})), u = cross(o, t); return unit(cross(place(x + t * w, nullptr, 0) - place(x - t * w, nullptr, 0), place(x + u * w, nullptr, 0) - place(x - u * w, nullptr, 0))); }
    // the same with its folds, and how far one may go in behind it before the far side of the fold is reached
    F3 behind(F3 x, F3 o, F3 at, float want) const {
        const float w = .007f; const F3 t = unit(std::fabs(o.y) < .8f ? cross(o, F3{0, 1, 0}) : cross(o, F3{1, 0, 0})), u = cross(o, t), a = place(x + t * w, nullptr), b = place(x - t * w, nullptr), c = place(x + u * w, nullptr), d = place(x - u * w, nullptr); const F3 n = unit(cross(a - b, c - d));
        const float up = std::max({0.f, dot(at - (a + b) * .5f, n) * 8 / std::max(1e-8f, dot(a - b, a - b)), dot(at - (c + d) * .5f, n) * 8 / std::max(1e-8f, dot(c - d, c - d))}); return at - n * std::min(want, up > 1e-3f ? .45f / up : want);
    }
    // which way `o` points once the piece has swung, bends or come off
    F3 swung(F3 x, F3 o) const { F3 y = x; for (auto& m : chain) for (auto& b : m.bends) { const F3 z = bent(b, y, x); o = bent(b, y + o, x) - z; y = z; } return unit(o); }
    enum Layer : uint8_t { SKIN, LINING, UNDER, DEEP, OVER, TRIM };      // TRIM: the card and handles inside a door; UNDER: whatever lies under a lid; DEEP: the floor of a load bed; OVER: a plate or badge on the sheet
    void vertex(Vertex& v, CrushPoint* c, uint8_t layer = SKIN, const Skin* skin = nullptr, float* push = nullptr, const float* known = nullptr) const {
        const F3 x = v3(v.pos), N = unit(v3(v.nrm)), a = unit(std::fabs(N.y) < .8f ? cross(N, F3{0, 1, 0}) : cross(N, F3{1, 0, 0})), b = cross(N, a); const float e = .003f; CrushPoint q{}; F3 y = place(x, &q, 1, push); if (c) *c = q;
        F3 r = cross(place(x + a * e, nullptr) - place(x - a * e, nullptr), place(x + b * e, nullptr) - place(x - b * e, nullptr)); const float l = len(r); r = l > 1e-13f ? r * (1 / l) : N;
        // Of two layers close together the inner one follows the outer one at the distance it had, however hard they are pressed together.
        if (layer == OVER) y = y + facing(x, outward(x, q)) * (.008f * smooth(.004f, .10f, q.squeeze));
        else if (q.squeeze > .01f && (layer != SKIN || skin)) {
            const F3 o = outward(x, q); const float back = 1.5f * q.fold * folds * chain[0].folds, much = smooth(.01f, .20f, q.squeeze);
            if (layer == UNDER) y = y - o * ((.05f + back) * much); else if (layer == DEEP) { const float up = y.y; y = y - facing(x, o) * ((.10f + back) * much); y.y = std::min(y.y, up); y.z += .16f * much * smooth(from, from - .5f, x.z); }
            else if (skin && (layer == LINING || layer == TRIM || dot(N, o) < -.25f)) { const float d = known ? *known : skin->depth(x, o); if (layer == TRIM && d < .002f) {} else if (d >= 0) { const F3 top = x + o * d; const float press = smooth(.06f, .30f, q.squeeze), least = layer == TRIM ? .034f : .006f + .08f * std::max(0.f, d - .006f); const float far = std::min(d, .004f) + d + press * (std::min(d, least) - d); const F3 T = place(top, nullptr), z = layer == TRIM ? T - facing(top, o) * far : behind(top, o, T, far); y = y + (z - y) * smooth(.01f, .08f, q.squeeze); } else y = y - o * ((.018f + back) * much); }
        }
        put(v.pos, y); put(v.nrm, r);
    }
};
float foldsOf(const std::string& n) { return cabinPart(n) || n == "Engine" || starts(n, "Wiper") ? 0 : starts(n, "Bumper") || starts(n, "Grille") || starts(n, "Tail_Vent") ? .60f : starts(n, "Headlamp") || starts(n, "Tail") || starts(n, "Lamp_") || starts(n, "Trunk_Tail") ? .35f : starts(n, "Mirror") || starts(n, "Badge") || starts(n, "Plate") || starts(n, "Exhaust") ? .10f : n == "Crash_Rear" ? .75f : starts(n, "Crash_") ? .30f : 1; }

// Cuts edges until the bent mesh follows the bent surface to `tol`. An edge is judged by its two ends alone, so both triangles
// along it, also in another part of the same piece, agree. `fine`: extra wish for the edge length at a place (0 = none).
template <class W> void refine(Part& p, const Way& way, float tol, float least, const W& fine) {
    for (int round = 0; round < 9; ++round) {
        std::vector<F3> at(p.verts.size()); std::vector<uint8_t> have(p.verts.size(), 0); auto moved = [&](uint32_t a) { if (a >= at.size()) return way.place(v3(p.verts[a].pos), nullptr); if (!have[a]) { have[a] = 1; at[a] = way.place(v3(p.verts[a].pos), nullptr); } return at[a]; };
        if (!cutEdges(p, [&](uint32_t a, uint32_t b) {
            const F3 x = v3(p.verts[a].pos), y = v3(p.verts[b].pos); const float l = len(y - x); if (l > least) { const F3 X = moved(a), Y = moved(b); const int n = l > .06f ? 7 : l > .03f ? 3 : 1; for (int i = 1; i <= n; ++i) { const float t = float(i) / float(n + 1); if (len(way.place(x + (y - x) * t, nullptr) - (X + (Y - X) * t)) > tol) return true; } }
            const float f = fine((x + y) * .5f); return f > 0 && l > f; })) break;
    }
}
// Whatever lies behind a sheet stays behind it: after the bending every point of the lining is held against the sheet as it now lies
// and put back `gap` behind it where it came through; where a fold is too tight even for that, the lining is gone.
struct Tuck {
    struct Near { int64_t key; uint32_t tri; F3 mid; float r; }; float g; std::vector<Near> cell; std::unordered_map<int64_t, std::pair<uint32_t, uint32_t>> box; const Part& p;
    static int64_t key(int a, int b, int c) { return (int64_t(a + 65536) << 40) | (int64_t(b + 65536) << 20) | int64_t(c + 65536); }
    int at(float x) const { return int(std::floor(x / g)); }
    Tuck(const Part& part, const std::vector<uint8_t>& outer, const std::vector<float>& much, float size) : g(size), p(part) {
        float a0[3] = {1e9f, 1e9f, 1e9f}, a1[3] = {-1e9f, -1e9f, -1e9f}; for (size_t v = 0; v < p.verts.size(); ++v) if (outer[v] && much[v] > .01f) for (int k = 0; k < 3; ++k) { a0[k] = std::min(a0[k], p.verts[v].pos[k] - .30f); a1[k] = std::max(a1[k], p.verts[v].pos[k] + .30f); }
        for (uint32_t t = 0; t + 2 < p.indices.size(); t += 3) {
            const uint32_t* e = &p.indices[t]; if (e[0] == e[1] || !(outer[e[0]] && outer[e[1]] && outer[e[2]]) ) continue;
            int lo[3], hi[3]; bool big = false; for (int k = 0; k < 3; ++k) big = big || p.verts[e[0]].pos[k] < a0[k] || p.verts[e[0]].pos[k] > a1[k]; for (int k = 0; k < 3; ++k) { const float a = p.verts[e[0]].pos[k], b = p.verts[e[1]].pos[k], c = p.verts[e[2]].pos[k]; lo[k] = at(std::min({a, b, c})); hi[k] = at(std::max({a, b, c})); big = big || hi[k] - lo[k] > 24; } if (big) continue; const F3 A = v3(p.verts[e[0]].pos), B = v3(p.verts[e[1]].pos), C = v3(p.verts[e[2]].pos), M = (A + B + C) * (1.f / 3); const float R = std::max({len(A - M), len(B - M), len(C - M)});
            for (int x = lo[0]; x <= hi[0]; ++x) for (int y = lo[1]; y <= hi[1]; ++y) for (int z = lo[2]; z <= hi[2]; ++z) cell.push_back({key(x, y, z), t, M, R});
        }
        std::sort(cell.begin(), cell.end(), [](const Near& a, const Near& b) { return a.key != b.key ? a.key < b.key : a.tri < b.tri; });
        box.reserve(cell.size() / 4); for (uint32_t i = 0, j; i < cell.size(); i = j) { for (j = i; j < cell.size() && cell[j].key == cell[i].key; ++j) {} box[cell[i].key] = {i, j}; }
    }
    static F3 nearest(F3 q, F3 a, F3 b, F3 c, float w[3]) {
        const F3 ab = b - a, ac = c - a, ap = q - a; const float d1 = dot(ab, ap), d2 = dot(ac, ap); w[0] = 1; w[1] = w[2] = 0; if (d1 <= 0 && d2 <= 0) return a;
        const F3 bp = q - b; const float d3 = dot(ab, bp), d4 = dot(ac, bp); if (d3 >= 0 && d4 <= d3) { w[0] = 0; w[1] = 1; return b; }
        const float vc = d1 * d4 - d3 * d2; if (vc <= 0 && d1 >= 0 && d3 <= 0) { const float v = d1 / std::max(1e-20f, d1 - d3); w[0] = 1 - v; w[1] = v; return a + ab * v; }
        const F3 cp = q - c; const float d5 = dot(ab, cp), d6 = dot(ac, cp); if (d6 >= 0 && d5 <= d6) { w[0] = 0; w[2] = 1; return c; }
        const float vb = d5 * d2 - d1 * d6; if (vb <= 0 && d2 >= 0 && d6 <= 0) { const float v = d2 / std::max(1e-20f, d2 - d6); w[0] = 1 - v; w[2] = v; return a + ac * v; }
        const float va = d3 * d6 - d5 * d4; if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) { const float v = (d4 - d3) / std::max(1e-20f, (d4 - d3) + (d5 - d6)); w[0] = 0; w[1] = 1 - v; w[2] = v; return b + (c - b) * v; }
        const float f = 1 / std::max(1e-20f, va + vb + vc); w[1] = vb * f; w[2] = vc * f; w[0] = 1 - w[1] - w[2]; return a + ab * w[1] + ac * w[2];
    }
    // how often a line from `q` leaves through the sheet, less how often it comes back in: 1 for whatever lies under it. Where the two
    // sides of a tall fold have passed through each other the fold is inside out, and what lay under the sheet would stand outside.
    int through(F3 q, F3 d, float far) const {
        int c[3] = {at(q.x), at(q.y), at(q.z)}, st[3], sum = 0; const float o[3] = {q.x, q.y, q.z}, v[3] = {d.x, d.y, d.z}; float next[3], add[3], t0 = 0; for (int k = 0; k < 3; ++k) { st[k] = v[k] > 0 ? 1 : -1; const bool flat = std::fabs(v[k]) < 1e-6f; add[k] = flat ? 1e9f : g / std::fabs(v[k]); next[k] = flat ? 1e9f : (float(c[k] + (v[k] > 0)) * g - o[k]) / v[k]; }
        while (t0 < far) {
            const int k = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : next[1] < next[2] ? 1 : 2; const float t1 = next[k]; const auto it = box.find(key(c[0], c[1], c[2]));
            if (it != box.end()) for (uint32_t m = it->second.first; m < it->second.second; ++m) {
                const Near& N = cell[m]; const F3 w = N.mid - q; const float s = dot(w, d); if (dot(w, w) - s * s > N.r * N.r * 1.01f + 1e-10f) continue;
                const uint32_t* e = &p.indices[N.tri]; const F3 A = v3(p.verts[e[0]].pos), ab = v3(p.verts[e[1]].pos) - A, ac = v3(p.verts[e[2]].pos) - A, h = cross(d, ac); const float a = dot(ab, h); if (std::fabs(a) < 1e-14f) continue; const F3 r = q - A; const float u = dot(r, h) / a; if (u < 0 || u > 1) continue; const F3 x = cross(r, ab); const float z = dot(d, x) / a; if (z < 0 || u + z > 1) continue; const float t = dot(ac, x) / a; if (t < t0 || t >= t1 || t < 0) continue;
                const F3 n = v3(p.verts[e[0]].nrm) + v3(p.verts[e[1]].nrm) + v3(p.verts[e[2]].nrm), f = cross(ab, ac); sum += (dot(f, n) > 0) == (dot(f, d) > 0) ? 1 : -1;
            }
            t0 = t1; next[k] += add[k]; c[k] += st[k];
        }
        return sum;
    }
    // how far a point lies behind the sheet (negative: in front of it) and the point of the sheet it belongs to
    bool behind(F3 q, float& deep, F3& on, F3& n) const {
        float best = g; const Near* got = nullptr; float at3[3] = {1, 0, 0}; const int c[3] = {at(q.x), at(q.y), at(q.z)}; const float in[3] = {q.x - float(c[0]) * g, q.y - float(c[1]) * g, q.z - float(c[2]) * g};
        static const int8_t step[3] = {0, -1, 1};      // its own box first
        for (int i : step) for (int j : step) for (int k : step) {
            const float dx = i < 0 ? in[0] : i > 0 ? g - in[0] : 0, dy = j < 0 ? in[1] : j > 0 ? g - in[1] : 0, dz = k < 0 ? in[2] : k > 0 ? g - in[2] : 0; if (dx * dx + dy * dy + dz * dz > best * best) continue;
            const auto it = box.find(key(c[0] + i, c[1] + j, c[2] + k)); if (it == box.end()) continue;
            for (uint32_t m = it->second.first; m < it->second.second; ++m) {
                const Near& N = cell[m]; const F3 far = q - N.mid; const float lim = best + N.r; if (dot(far, far) > lim * lim) continue;
                const uint32_t* e = &p.indices[N.tri]; float w[3]; const F3 y = nearest(q, v3(p.verts[e[0]].pos), v3(p.verts[e[1]].pos), v3(p.verts[e[2]].pos), w), r = q - y; const float d = dot(r, r); if (d >= best * best) continue; best = std::sqrt(d); got = &N; on = y; std::memcpy(at3, w, 12);
            }
        }
        if (!got) return false; const uint32_t* e = &p.indices[got->tri]; n = unit(v3(p.verts[e[0]].nrm) * at3[0] + v3(p.verts[e[1]].nrm) * at3[1] + v3(p.verts[e[2]].nrm) * at3[2]); const F3 r = q - on; deep = -dot(r, n); return len(r + n * deep) < .6f * std::fabs(deep) + .0015f;      // beside its edge: nothing to say
    }
};
// ---- what keeps its shape while the body around it gives way: brackets and horns are carried along whole, beams, pipes and looms
// A block of foam does not come away with square ends: it tears across, corners stay behind and the beads leave a rough face, only what was moulded
// is still flat. A new lump of half size h about mid, torn from the block with those half sizes; the first vertex only says which side it lies on.
int foamy(const VehicleMesh& m, const Part& p) { for (auto& s : p.submeshes) if (m.materials[size_t(s.material)].name == "Crash_Foam") return s.material; return -1; }      // the push rivet through it goes its own way
Part tornFoam(F3 mid, F3 h, int material, int lod, bool crumb, uint32_t seed) {
    Dice d{mixed(seed ^ 0x5f0au)}; const int n = crumb ? (lod ? 3 : 7) : lod ? 9 : 24; const uint32_t s0 = mixed(seed + 77u);
    auto grain = [&](F3 q, float per) { const F3 x = q * per; const int c[3] = {int(std::floor(x.x)), int(std::floor(x.y)), int(std::floor(x.z))}; float w[3] = {x.x - float(c[0]), x.y - float(c[1]), x.z - float(c[2])}, r = 0; for (float& e : w) e = e * e * (3 - 2 * e); for (int k = 0; k < 8; ++k) { const int a = k & 1, b = k >> 1 & 1, e = k >> 2; r += float(mixed(s0 + uint32_t(c[0] + a) * 73856093u + uint32_t(c[1] + b) * 19349663u + uint32_t(c[2] + e) * 83492791u) & 0xffff) / 32768.f * (a ? w[0] : 1 - w[0]) * (b ? w[1] : 1 - w[1]) * (e ? w[2] : 1 - w[2]); } return r - 1; };
    struct Tear { F3 n; float at, wave; }; std::vector<Tear> T; const int lng = h.x > h.y && h.x > h.z ? 0 : h.y > h.z ? 1 : 2; const float small = std::min({h.x, h.y, h.z}); auto tear = [&](F3 v, float deep) { v = unit(v); T.push_back({v, (std::fabs(v.x) * h.x + std::fabs(v.y) * h.y + std::fabs(v.z) * h.z) * deep, small * (crumb ? .30f : .22f)}); };
    for (int e = -1; e <= 1; e += 2) { F3 v{d(-.7f, .7f), d(-.7f, .7f), d(-.7f, .7f)}; (&v.x)[lng] = float(e); tear(v, d(.40f, .66f)); } for (int k = crumb ? 4 : 1 + int(d() * 2); k > 0; --k) tear({d() < .5f ? -d(.4f, 1) : d(.4f, 1), d() < .5f ? -d(.4f, 1) : d(.4f, 1), d() < .5f ? -d(.4f, 1) : d(.4f, 1)}, crumb ? d(.35f, .6f) : d(.42f, .68f));
    Part p; p.name = "Foam"; p.verts.emplace_back(); auto at = [&](int a, int side, int i, int j) { F3 c; (&c.x)[a] = float(side); (&c.x)[(a + 1) % 3] = -1 + 2.f * float(i) / float(n); (&c.x)[(a + 2) % 3] = -1 + 2.f * float(j) / float(n); const float r = 1 - .06f * std::max(0.f, dot(c, c) - 2); F3 q{c.x * h.x * r, c.y * h.y * r, c.z * h.z * r}; for (int turn = 0; turn < 2; ++turn) for (auto& t : T) { const float over = dot(q, t.n) - t.at - t.wave * (grain(q, .45f / small) + .4f * grain(q, 1.3f / small)) - .0016f * grain(q + F3{3, 1, 2}, 190); if (over > 0) q = q - t.n * over; } return q; };
    float most = -1; F3 lie{0, 1, 0}; for (int a = 0; a < 3; ++a) for (int side = -1; side <= 1; side += 2) {
        std::vector<F3> q(size_t((n + 1) * (n + 1))); for (int i = 0; i <= n; ++i) for (int j = 0; j <= n; ++j) q[size_t(i * (n + 1) + j)] = at(a, side, i, j); auto g = [&](int i, int j) { return q[size_t(std::clamp(i, 0, n) * (n + 1) + std::clamp(j, 0, n))]; }; F3 all{0, 0, 0}; const uint32_t v0 = uint32_t(p.verts.size());
        for (int i = 0; i <= n; ++i) for (int j = 0; j <= n; ++j) { const F3 x = g(i, j), m = cross(g(i + 1, j) - g(i - 1, j), g(i, j + 1) - g(i, j - 1)) * float(side); const float l = len(m); F3 o{0, 0, 0}; (&o.x)[a] = float(side); Vertex v{}; put(v.pos, mid + x); put(v.nrm, l > 1e-9f ? m * (1 / l) : o); v.uv[0] = (&x.x)[(a + 1) % 3]; v.uv[1] = (&x.x)[(a + 2) % 3]; p.verts.push_back(v); }
        for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) for (int k = 0; k < 2; ++k) { const int c[3][2] = {{i, j}, {i + 1, k ? j + 1 : j}, {k ? i : i + 1, j + 1}}; uint32_t t[3]; for (int e = 0; e < 3; ++e) t[e] = v0 + uint32_t(c[e][0] * (n + 1) + c[e][1]); if (side < 0) std::swap(t[1], t[2]); const F3 m = cross(v3(p.verts[t[1]].pos) - v3(p.verts[t[0]].pos), v3(p.verts[t[2]].pos) - v3(p.verts[t[0]].pos)); if (len(m) < 1e-9f) continue; all = all + m; p.indices.insert(p.indices.end(), t, t + 3); }
        if (len(all) > most) { most = len(all); lie = unit(all); }
    }
    put(p.verts[0].pos, mid); put(p.verts[0].nrm, lie); p.submeshes.push_back({material, 0, uint32_t(p.indices.size())}); return p;
}
// break into straight lengths with sharp bends between them, foam and moulded plastic snap there instead
struct Slab {      // the coolers stand one behind the other: whatever happens to the face of the first one, the rest keeps its distance to it
    const Way* way; float side, z; F3 operator()(F3 x, CrushPoint* c, F3* n) const {
        const F3 f{x.x, x.y, z}; CrushPoint q; const F3 y = way->place(f, &q), o = way->outward(f, q); if (c) *c = q; const float w = .008f, back = 1.5f * q.fold * way->folds * way->chain[0].folds, much = smooth(.01f, .20f, q.squeeze), thin = 1 - .30f * smooth(.10f, .45f, q.squeeze);
        const F3 X = (way->place(f + F3{w, 0, 0}, nullptr) - way->place(f - F3{w, 0, 0}, nullptr)) * (.5f / w), Y = (way->place(f + F3{0, w, 0}, nullptr) - way->place(f - F3{0, w, 0}, nullptr)) * (.5f / w), N = unit(cross(X, Y)), Z = N * thin; if (n) *n = unit(cross(Y, Z) * n->x + cross(Z, X) * n->y + cross(X, Y) * n->z); return y - o * ((.05f + back) * much) + Z * (x.z - z);
    }
};
struct Straight { F3 a, b, A; float R[9], k, len; F3 dir; size_t i0, i1; F3 operator()(F3 x) const { F3 d = x - a; d = d + dir * (dot(d, dir) * (k - 1)); return A + turn(d); } F3 turn(F3 d) const { return {R[0] * d.x + R[1] * d.y + R[2] * d.z, R[3] * d.x + R[4] * d.y + R[5] * d.z, R[6] * d.x + R[7] * d.y + R[8] * d.z}; } };
template <class Go> Straight straight(const std::vector<F3>& L, const std::vector<F3>& Q, size_t i, size_t j, const CrushField& field, const Go&) {
    Straight s; s.i0 = i; s.i1 = j; s.a = L[i]; s.b = L[j]; s.A = Q[i]; const F3 d = L[j] - L[i], D = Q[j] - Q[i]; s.len = len(d); float R[9], t[3]; const F3 c = (L[i] + L[j]) * .5f; const float m[3] = {c.x, c.y, c.z}; field.rigid(m, .07f, R, t); s.dir = s.len > 1e-4f ? d * (1 / s.len) : F3{0, 1, 0}; s.k = s.len > 1e-4f ? std::clamp(len(D) / s.len, .3f, 1.6f) : 1;
    const F3 T1 = len(D) > 1e-4f ? unit(D) : s.dir, U0 = unit(std::fabs(s.dir.y) < .8f ? cross(s.dir, F3{0, 1, 0}) : cross(s.dir, F3{1, 0, 0})), W0 = cross(s.dir, U0), r{R[0] * U0.x + R[1] * U0.y + R[2] * U0.z, R[3] * U0.x + R[4] * U0.y + R[5] * U0.z, R[6] * U0.x + R[7] * U0.y + R[8] * U0.z}; F3 U1 = r - T1 * dot(r, T1); U1 = len(U1) > .05f ? unit(U1) : unit(std::fabs(T1.y) < .8f ? cross(T1, F3{0, 1, 0}) : cross(T1, F3{1, 0, 0})); const F3 W1 = cross(T1, U1);
    const float n[3][3] = {{T1.x, U1.x, W1.x}, {T1.y, U1.y, W1.y}, {T1.z, U1.z, W1.z}}, o[3][3] = {{s.dir.x, s.dir.y, s.dir.z}, {U0.x, U0.y, U0.z}, {W0.x, W0.y, W0.z}}; for (int e = 0; e < 3; ++e) for (int f = 0; f < 3; ++f) { s.R[3 * e + f] = 0; for (int g = 0; g < 3; ++g) s.R[3 * e + f] += n[e][g] * o[g][f]; } return s;
}
void carry(Part& p, const Inner::Bind& b, const Way& way, uint8_t layer, float side, float packZ, std::vector<DamagePaint>& paint, std::vector<uint16_t>& piece) {
    auto go = [&](F3 x, CrushPoint* q) { if (b.pack) return Slab{&way, side, packZ}(x, q, nullptr); Vertex v{}; put(v.pos, x); v.nrm[2] = side; way.vertex(v, q, layer); return v3(v.pos); }; auto B = [](float x) { return uint8_t(std::clamp(x, 0.f, 1.f) * 255.f + .5f); };
    auto mark = [&](const CrushPoint& q, float crease) { return DamagePaint{B(smooth(.12f, 1.5f, q.scrape)), B(crease), 0, B(.5f * smooth(.03f, .45f, q.squeeze + .15f * q.scrape))}; };
    if (b.hold == 1 || b.line.size() < 2) { CrushPoint q; const F3 c = v3(b.mid), C = go(c, &q); float t[3]; Rigid R; way.field->rigid(b.mid, std::max(.05f, b.half), R.R, t); const DamagePaint m = mark(q, 0); float over = 0; for (uint32_t v = b.v0; v < b.v1; v += std::max(1u, (b.v1 - b.v0) / 160u)) { const F3 x = v3(p.verts[v].pos); over = std::max(over, side * (C.z + R.turn(x - c).z - way.place(x, nullptr).z)); } const F3 in{0, 0, -side * std::min(over, .20f)};      // it does not give way itself, so what is in front of it pushes it in
        for (uint32_t v = b.v0; v < b.v1; ++v) { Vertex& e = p.verts[v]; put(e.pos, C + in + R.turn(v3(e.pos) - c)); put(e.nrm, R.turn(v3(e.nrm))); paint[v] = m; } return; }
    std::vector<F3> L, Q; std::vector<DamagePaint> marks; for (auto& x : b.line) { const F3 y{x[0], x[1], x[2]}; if (!L.empty() && len(y - L.back()) < 1e-4f) continue; CrushPoint q; L.push_back(y); Q.push_back(go(y, &q)); marks.push_back(mark(q, 0)); } if (L.size() < 2) return;
    std::vector<Straight> S; std::vector<std::pair<size_t, size_t>> todo{{0, L.size() - 1}}; while (!todo.empty()) { const auto r = todo.back(); todo.pop_back(); const Straight s = straight(L, Q, r.first, r.second, *way.field, go); size_t worst = 0; float most = b.soft; for (size_t i = r.first + 1; i < r.second; ++i) { const float e = len(s(L[i]) - Q[i]); if (e > most) { most = e; worst = i; } } if (worst) { todo.push_back({worst, r.second}); todo.push_back({r.first, worst}); } else S.push_back(s); }
    // the turn at each bend, and whether it broke there
    std::vector<float> turn(S.size(), 0); std::vector<uint8_t> broke(S.size(), 0); for (size_t i = 1; i < S.size(); ++i) { const F3 d0 = S[i - 1].turn(S[i - 1].dir), d1 = S[i].turn(S[i].dir); turn[i] = std::fabs(std::acos(std::clamp(dot(d0, d1), -1.f, 1.f)) - std::acos(std::clamp(dot(S[i - 1].dir, S[i].dir), -1.f, 1.f))); broke[i] = b.snaps && turn[i] > .16f; }
    auto seat = [&](F3 x, size_t* sg, float* at, size_t* s) { float best = 1e9f; *at = 0; *sg = 0; for (size_t i = 0; i + 1 < L.size(); ++i) { const F3 d = L[i + 1] - L[i]; const float t = std::clamp(dot(x - L[i], d) / dot(d, d), 0.f, 1.f); const F3 r = x - L[i] - d * t; const float q = dot(r, r); if (q < best) { best = q; *at = t; *sg = i; } } *s = 0; while (*s + 1 < S.size() && S[*s].i1 <= *sg) ++*s; };
    // its section does not give way, so what is in front of it pushes each length in
    { std::vector<float> over(S.size(), 0.f); for (uint32_t v = b.v0; v < b.v1; v += 3) { const F3 x = v3(p.verts[v].pos); size_t sg, i; float at; seat(x, &sg, &at, &i); over[i] = std::max(over[i], side * (S[i](x).z - way.place(x, nullptr).z)); } for (size_t i = 0; i < S.size(); ++i) S[i].A.z -= side * std::min(over[i], .15f); }
    for (uint32_t v = b.v0; v < b.v1; ++v) {
        Vertex& e = p.verts[v]; const F3 x = v3(e.pos), n = v3(e.nrm); float at; size_t sg, i; seat(x, &sg, &at, &i); const float s = float(sg) + at; F3 y = S[i](x), m = S[i].turn(n); float crease = 0; uint16_t gone = 0; for (size_t j = 1; j <= i; ++j) gone = uint16_t(gone + broke[j]);
        for (int side2 = 0; side2 < 2; ++side2) {      // near a bend both lengths have a say, so the section folds in on itself
            const size_t j = side2 ? i + 1 : i; if (j == 0 || j >= S.size() || broke[j]) continue; const float J = float(S[j].i0), step = len(L[S[j].i0] - L[S[j].i0 - 1]), wide = std::min({.022f, .45f * S[j].len, .45f * S[j - 1].len}), off = (s - J) * step; if (std::fabs(off) >= wide) continue; const float k = smooth(-wide, wide, off), other = side2 ? k : 1 - k; const Straight& O = side2 ? S[j] : S[j - 1]; y = y + (O(x) - y) * other; m = m + (O.turn(n) - m) * other; crease = std::max(crease, (1 - std::fabs(off) / wide) * std::min(1.f, 1.6f * turn[j]));
        }
        put(e.pos, y); put(e.nrm, unit(m)); paint[v] = marks[std::min(marks.size() - 1, size_t(s + .5f))]; paint[v].crease = B(crease); piece[v] = gone;
    }
}
// brittle plastic breaks out in pieces: which piece a point belongs to, and that piece's luck
float luck(F3 x, float size, uint32_t seed) {
    const float q[3] = {x.x / size, x.y / size, x.z / size}; const int b[3] = {int(std::floor(q[0])), int(std::floor(q[1])), int(std::floor(q[2]))}; float best = 1e9f, r = 0;
    for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) for (int k = -1; k <= 1; ++k) { uint32_t h = mixed(uint32_t(b[0] + i) * 73856093u ^ uint32_t(b[1] + j) * 19349663u ^ uint32_t(b[2] + k) * 83492791u ^ seed); float d = 0; const int c[3] = {b[0] + i, b[1] + j, b[2] + k}; for (int a = 0; a < 3; ++a) { h = mixed(h + 77u); const float e = float(c[a]) + float(h & 0xffff) / 65536.f - q[a]; d += e * e; } if (d < best) { best = d; r = float(mixed(h) & 0xffff) / 65536.f; } }
    return r;
}
int addMaterial(std::vector<Material>& M, const char* n, float r, float g, float b, float met, float ro, float op) { for (size_t i = 0; i < M.size(); ++i) if (M[i].name == n) return int(i); Material q{}; q.name = n; q.base[0] = r; q.base[1] = g; q.base[2] = b; q.metallic = met; q.roughness = ro; q.opacity = op; q.clearcoatRoughness = .2f; M.push_back(q); return int(M.size()) - 1; }

// a pane in pieces: `web` keeps all of them in place with white cracks between them, otherwise only what still sits in the frame
Part brokenPane(const VehicleMesh& m, const GlassPane& g, const float at[3], bool web, int lod, uint32_t seed, int white, float hurt, Pieces* bits) {
    Part out; out.kind = m.parts[size_t(g.part)].kind; ShatterOptions so; so.seed = seed; so.web = web; so.hasImpact = web; std::memcpy(so.impact, at, 12); so.spokes = 6 + int(mixed(seed + 3u) % 10u); so.size = web ? (lod == 0 ? .034f : lod == 1 ? .05f : .10f) * (hurt < .03f ? 1.7f : 1.f) : std::max(lod > 1 ? .045f : .024f, .72f * std::sqrt(g.area / 900)); so.thickness = web ? .005f : .004f; const auto S = shatterPane(m, g, so);
    auto key = [](F3 q) { return (int64_t(std::lround(q.x * 5000)) * 73856093) ^ (int64_t(std::lround(q.y * 5000)) * 19349663) ^ (int64_t(std::lround(q.z * 5000)) * 83492791); }; std::unordered_map<int64_t, int> twice;
    struct Rim { F3 a, b, n; }; std::vector<std::vector<Rim>> rims(S.size());
    for (size_t i = 0; i < S.size(); ++i) { const Part& q = S[i].mesh; for (size_t v = 2 * size_t(S[i].faceVerts); v + 3 < q.verts.size(); v += 4) { rims[i].push_back({v3(q.verts[v].pos), v3(q.verts[v + 1].pos), v3(q.verts[v].nrm)}); ++twice[key((rims[i].back().a + rims[i].back().b) * .5f)]; } }
    Dice dice{mixed(seed + 11u)};
    for (size_t i = 0; i < S.size(); ++i) {
        Part q = S[i].mesh; const F3 c = v3(S[i].center); bool edge = false; for (auto& r : rims[i]) edge |= twice[key((r.a + r.b) * .5f)] < 2;
        if (!web) { const F3 w = c * 7.f; const float n = .5f + .25f * (std::sin(w.x * 1.3f + w.z * 2.1f + float(seed & 63)) + std::sin(w.y * 2.7f - w.z * 1.7f)); if (!edge || n + dice(-.18f, .18f) < (c.y < g.center[1] ? .46f : .68f)) { if (bits && dice() < 70.f / float(S.size())) { Pieces::Bit b{}; b.vertex = uint32_t(bits->bits.verts.size()); b.vertices = uint32_t(q.verts.size()); b.index = uint32_t(bits->bits.indices.size()); b.id = uint32_t(i); put(b.center, c); for (auto& v : q.verts) b.half = std::max(b.half, len(v3(v.pos) - c)); append(bits->bits, q); b.indices = uint32_t(bits->bits.indices.size()) - b.index; bits->bit.push_back(b); } continue; } append(out, q); continue; }
        // every shard leans a little its own way, so each of them mirrors something else
        const F3 lean{dice(-1, 1), dice(-1, 1), dice(-1, 1)}; const float near = std::max(.12f, 1 - 1.4f * len(c - v3(at))); for (auto& v : q.verts) put(v.nrm, unit(v3(v.nrm) + lean * (.045f * near)));
        const F3 up = unit(v3(q.verts[0].nrm)); Submesh s{white, uint32_t(q.indices.size()), 0}; if (lod < 3) for (auto& r : rims[i]) { if (twice[key((r.a + r.b) * .5f)] < 2) continue; const float w = (lod == 0 ? .00035f : .0005f) * (.4f + 1.6f * near) * dice(.5f, 1.4f); const F3 h = up * .0006f, in = r.n * -w; const uint32_t b = uint32_t(q.verts.size()); const F3 p[4] = {r.a + h, r.b + h, r.b + in + h, r.a + in + h}; for (auto& e : p) { Vertex v = q.verts[0]; put(v.pos, e); put(v.nrm, unit(up + r.n * .5f)); q.verts.push_back(v); } const bool turn = dot(cross(p[1] - p[0], p[2] - p[0]), up) < 0; for (int k : {0, turn ? 2 : 1, turn ? 1 : 2, 0, turn ? 3 : 2, turn ? 2 : 3}) q.indices.push_back(b + uint32_t(k)); s.indexCount += 6; }
        if (s.indexCount) q.submeshes.push_back(s); append(out, q);
    }
    bySameMaterial(out);
    return out;
}
}  // namespace

bool plasticPiece(const std::string& n) { for (const char* s : {"Bumper", "Mirror", "Splitter", "Sill_", "Spoiler", "Grille", "Tail_Vent", "Plate", "Diffuser", "Bay_", "Headlamp", "Taillamp", "Lamp_", "Badge"}) if (starts(n, s)) return true; return false; }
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
        int piece = -1; for (size_t k = 0; k < D.size(); ++k) if (D[k].wheel == w) piece = int(k); const bool off = piece > 0 && c.pieces[size_t(piece)].state == PieceState::Off; const CrushField* F = fields[0].get(); if (off && c.pieces[size_t(piece)].frozen) { fields.emplace_back(new CrushField(*c.model->crush, *c.pieces[size_t(piece)].frozen, none, c.crush.seed)); F = fields.back().get(); }
        float t[3]; F->rigid(f.hub[w], f.tyreR[w], out.wheelPose[w], t); for (int a = 0; a < 3; ++a) m.wheels[w].pos[a] += t[a]; out.wheelOff[w] = off; out.flat[w] = c.drive.burst[w] ? .20f * f.tyreR[w] : 0; if (off) continue;
        Hub h; h.was = v3(f.hub[w]); h.now = h.was + v3(t); h.axisWas = {1, 0, 0}; h.axis = unit(F3{out.wheelPose[w][0], out.wheelPose[w][3], out.wheelPose[w][6]}); h.r = f.tyreR[w] + .007f; h.half = .5f * f.tyreW[w] + .006f; if (len(v3(t)) > .002f || !c.last.steps || true) hubs.push_back(h);
    }
    // ---- how each piece moves; what broke off one of them moves by itself
    std::vector<Way> ways(D.size()); std::vector<int> root(D.size(), 0), base; auto fieldOf = [&](const CrashCar::Frozen& pos, const CrashCar::Frozen& scrape) -> const CrushField* { if (!pos) return fields[0].get(); auto& e = frozen[pos.get()]; if (!e) { fields.emplace_back(new CrushField(*c.model->crush, *pos, scrape ? *scrape : none, c.crush.seed)); e = fields.back().get(); } return e; };
    auto stiffAway = [](const std::string& n) { return starts(n, "Bumper") || starts(n, "Grille") || starts(n, "Splitter") || starts(n, "Sill") ? .60f : isLamp(n) ? .92f : starts(n, "Mirror") || starts(n, "Plate") ? .93f : starts(n, "Door_") ? .30f : isLid(n) || starts(n, "Fender") ? .12f : .50f; };
    for (size_t k = 0; k < D.size(); ++k) {
        base.push_back(int(k)); root[k] = gone(int(k)); const CrushField* F = root[k] ? fieldOf(c.pieces[size_t(root[k])].frozen, c.pieces[size_t(root[k])].frozenScrape) : fields[0].get();
        Way& W = ways[k]; W.field = F; W.folds = o.folds ? 1.f : 0.f; W.from = f.rear + .9f; W.to = f.front - .9f; W.chain.emplace_back(); W.chain[0].folds = foldsOf(D[k].name); if (!root[k]) W.hubs = &hubs;
        for (int q = int(k); q > 0; q = D[size_t(q)].parent) {
            if (q != int(k)) W.chain.emplace_back(); Mover& M = W.chain.back(); const auto& P = c.pieces[size_t(q)]; if (D[size_t(q)].wheel < 0) {
                if (q == int(k)) { stiffness(M, D[size_t(q)].name, c.model->feel[size_t(q)], *F); const bool wires = P.harm == Harm::OnWires; if (root[k] || wires) { W.away = true; M.stiff = std::max(M.stiff, stiffAway(D[k].name)); if (wires) { M.folds *= .25f; W.hubs = nullptr; } } else if (P.harm == Harm::Dragging) { W.away = true; M.stiff = std::max(M.stiff, .45f); } else if (P.state == PieceState::Loose && starts(D[k].name, "Plate")) { W.away = true; M.stiff = .93f; } }
                if (isLid(D[size_t(q)].name)) M.tent.lay(*F, D[size_t(q)], c.model->feel[size_t(q)]); }
            M.bends = P.bends; if (q == root[k]) break; }
    }
    std::vector<std::vector<int>> broke(D.size()); for (size_t k = 1; k < D.size(); ++k) for (size_t i = 0; i < c.pieces[k].lost.size(); ++i) { const auto& g = c.pieces[k].lost[i]; Way W; W.field = fieldOf(g.frozen, g.frozenScrape); W.folds = o.folds ? 1.f : 0.f; W.from = f.rear + .9f; W.to = f.front - .9f; W.chain.emplace_back(); stiffness(W.chain[0], D[k].name, c.model->feel[k], *W.field); W.chain[0].folds = foldsOf(D[k].name); W.away = true; W.chain[0].stiff = std::max(W.chain[0].stiff, stiffAway(D[k].name)); broke[k].push_back(int(ways.size())); root.push_back(int(ways.size())); base.push_back(int(k)); ways.push_back(std::move(W)); }
    // lamps whose second unit went its own way: their parts are told apart
    for (size_t k = 1; k < D.size(); ++k) if (c.model->unitOf[k] >= 0 && c.model->unitOf[k] != int(k)) {
        const int first = c.model->unitOf[k]; bool moved = false; for (size_t e = 1; e < D.size(); ++e) if (c.model->unitOf[e] == first && (c.pieces[e].harm != Harm::None || c.pieces[e].state != PieceState::Fixed)) moved = true; if (!moved) continue; const size_t n = m.parts.size();
        for (size_t i = 0; i < n; ++i) { if (owner[i] != first || m.parts[i].indices.empty()) continue; auto away = [&](const std::vector<float>& f, F3 x) { float d = 9; for (size_t e = 0; e + 2 < f.size(); e += 3) { const F3 r = v3(&f[e]) - x; d = std::min(d, dot(r, r)); } return d; };
            Part q; q.name = m.parts[i].name + "_2"; q.kind = m.parts[i].kind; std::memcpy(q.pivot, m.parts[i].pivot, 12); std::memcpy(q.axis, m.parts[i].axis, 12); q.openAngle = m.parts[i].openAngle; Part& p = m.parts[i]; std::vector<uint32_t> to(p.verts.size(), UINT32_MAX); std::vector<int8_t> mine(p.verts.size(), -1);
            auto here = [&](uint32_t v) { if (mine[v] < 0) { const F3 x = v3(p.verts[v].pos); const float d = away(c.model->feel[k], x); bool best = true; for (size_t e = 1; e < D.size() && best; ++e) if (e != k && c.model->unitOf[e] == first && away(c.model->feel[e], x) < d) best = false; mine[v] = best; } return mine[v] == 1; };
            for (auto& s : p.submeshes) { const uint32_t f0 = uint32_t(q.indices.size()); for (uint32_t t = s.firstIndex; t + 2 < s.firstIndex + s.indexCount; t += 3) { if (p.indices[t] == p.indices[t + 1] || !here(p.indices[t])) continue; for (uint32_t e = 0; e < 3; ++e) { const uint32_t v = p.indices[t + e]; if (to[v] == UINT32_MAX) { to[v] = uint32_t(q.verts.size()); q.verts.push_back(p.verts[v]); } q.indices.push_back(to[v]); } p.indices[t + 1] = p.indices[t + 2] = p.indices[t]; } if (q.indices.size() > f0) q.submeshes.push_back({s.material, f0, uint32_t(q.indices.size()) - f0}); }
            if (!q.indices.empty()) { m.parts.push_back(std::move(q)); owner.push_back(int(k)); } }
    }
    const size_t P1 = m.parts.size();
    enum Tag : uint8_t { OWN, PANE, INNER, MADE, PLACED, CARRIED }; std::vector<uint8_t> tag(P1, OWN); std::vector<std::vector<uint8_t>> holds(P1);      // OWN: from the car itself; MADE: added to the intact car; PLACED: stands where it belongs already
    auto add = [&](Part&& p, int who, uint8_t t) { m.parts.push_back(std::move(p)); owner.push_back(who); tag.push_back(t); holds.emplace_back(); return m.parts.size() - 1; };
    { const std::vector<uint8_t> done = carryRig(m, *fields[0], f.hub, out.wheelPose, out.wheelOff, c.crush.seed + 1); for (size_t i = 0; i < done.size(); ++i) if (done[i]) tag[i] = CARRIED; }      // arms, springs, steering wheel and pedals keep their shape
    struct Scatter { Pieces p; int who; uint32_t key; }; std::vector<Scatter> scatter; const bool litter = o.litter && lod < 2;
    // ---- glass first: the panes of this level of detail, matched to those of the model by where they are
    {
        const auto panes = findPanes(m); std::vector<std::pair<GlassPane, int>> todo; for (auto& g : panes) { int best = -1; float bd = .15f; for (size_t i = 0; i < c.model->panes.size(); ++i) { const auto& q = c.model->panes[i]; if (q.part != m.parts[size_t(g.part)].name) continue; const float d = len(v3(q.center) - v3(g.center)); if (d < bd) { bd = d; best = int(i); } } if (best >= 0 && c.panes[size_t(best)].state != PaneState::Whole) todo.push_back({g, best}); }
        const int white = todo.empty() ? 0 : addMaterial(m.materials, "Glass_Crack", .74f, .80f, .80f, 0, .38f, 1); std::vector<Part> glass(todo.size()); std::vector<Pieces> bits(todo.size()); std::vector<std::thread> th;
        if (o.cracks) for (size_t i = 0; i < todo.size(); ++i) th.emplace_back([&, i] { const auto& s = c.panes[size_t(todo[i].second)]; if (lod < 4) glass[i] = brokenPane(m, todo[i].first, s.at, s.state == PaneState::Cracked, lod, c.crush.seed * 31u + uint32_t(todo[i].second), white, s.hurt, litter ? &bits[i] : nullptr); glass[i].name = m.parts[size_t(todo[i].first.part)].name + "_Glass" + std::to_string(todo[i].second); }); for (auto& t : th) t.join();
        for (size_t i = 0; i < todo.size(); ++i) { const int who = owner[size_t(todo[i].first.part)]; removePane(m, todo[i].first); if (!glass[i].indices.empty()) add(std::move(glass[i]), who, PANE); if (!bits[i].bit.empty()) scatter.push_back({std::move(bits[i]), who, uint32_t(todo[i].second + 1) << 16}); }
    }
    // ---- lamps and mirrors: the back they show once they are out, their lenses in shards
    Paints paints{}; const int steel = [&] { for (auto& q : c.pieces) for (auto& g : q.gashes) if (g.metal) return addMaterial(m.materials, "Torn_Steel", .47f, .46f, .45f, 1, .40f, 1); return 0; }(); { bool any = false; for (auto& q : c.pieces) any = any || q.wires.state || q.chips > 0 || !q.lost.empty() || !q.gashes.empty() || q.harm == Harm::Crooked || q.harm == Harm::PushedIn; if (any) { auto& M = m.materials; paints.black = addMaterial(M, "Broken_Plastic", .018f, .019f, .021f, 0, .55f, 1); paints.raw = addMaterial(M, "Broken_Edge", .055f, .056f, .058f, 0, .72f, 1); paints.wire[0] = addMaterial(M, "Wire_Red", .30f, .018f, .012f, 0, .42f, 1); paints.wire[1] = addMaterial(M, "Wire_Yellow", .42f, .27f, .02f, 0, .42f, 1); paints.wire[2] = addMaterial(M, "Wire_Blue", .02f, .06f, .26f, 0, .42f, 1); paints.wire[3] = addMaterial(M, "Wire_Sleeve", .014f, .014f, .015f, 0, .62f, 1); paints.pin = addMaterial(M, "Wire_Copper", .72f, .36f, .20f, 1, .35f, 1); paints.pin2 = addMaterial(M, "Crash_Screw", .42f, .42f, .44f, 1, .38f, 1); } }
    const int crack = addMaterial(m.materials, "Glass_Crack", .74f, .80f, .80f, 0, .38f, 1);
    struct Seat { int host = -1; F3 root, lip; }; std::vector<Seat> seats(D.size());      // openings made for lamps that sat on whole sheet
    std::vector<F3> plugs(D.size()); for (size_t k = 0; k < D.size(); ++k) plugs[k] = v3(c.pieces[k].wires.plug);
    if (lod < 4) for (size_t k = 1; k < D.size(); ++k) {
        const auto& q = c.pieces[k]; const bool lampy = isLamp(D[k].name), mirror = starts(D[k].name, "Mirror"); if (!lampy && !mirror) continue; std::vector<size_t> mine; for (size_t i = 0; i < m.parts.size(); ++i) if (owner[i] == int(k) && tag[i] == OWN && !m.parts[i].indices.empty()) mine.push_back(i); if (mine.empty()) continue;
        const bool out = q.harm == Harm::OnWires || q.harm == Harm::Gone || q.harm == Harm::Crooked;
        if (lampy && lod < 3 && out) { std::vector<const Part*> all; for (size_t i : mine) all.push_back(&m.parts[i]); plugs[k] = q.wires.state ? v3(q.wires.plug) : v3(D[k].center); Part back = lampBack(all, D[k].center[2] > 0 ? 1.f : -1.f, plugs[k], lod, q.seed, paints); const Part& like = m.parts[mine[0]]; back.kind = like.kind; std::memcpy(back.pivot, like.pivot, 12); std::memcpy(back.axis, like.axis, 12); back.openAngle = like.openAngle; if (!back.indices.empty()) add(std::move(back), int(k), MADE); }
        if (lampy && lod < 3 && (out || q.harm == Harm::PushedIn || q.chips > .25f)) {
            // the sheet it sat on may run on behind it: there it gets its opening
            std::vector<uint8_t> outer(m.materials.size(), 0); for (size_t i = 0; i < outer.size(); ++i) { const std::string& n = m.materials[i].name; outer[i] = m.materials[i].role == R_PAINT || (starts(n, "Plastic_") && n.find("Chrome") == std::string::npos) || n == "Carbon_Fibre"; }
            std::vector<Part*> hosts; std::vector<int> who; for (size_t i = 0; i < P1; ++i) { const std::string& n = m.parts[i].name; if (tag[i] == OWN && size_t(owner[i]) < D.size() && !m.parts[i].indices.empty() && (starts(n, "Shell") || starts(n, "Body") || starts(n, "Bumper") || starts(n, "Hood") || starts(n, "Trunk_Lid") || starts(n, "Tailgate") || starts(n, "Fender") || starts(n, "Quarter") || starts(n, "Engine_Cover"))) { hosts.push_back(&m.parts[i]); who.push_back(int(i)); } }
            std::vector<const Part*> lamp; for (size_t i : mine) lamp.push_back(&m.parts[i]); int on = -1; const int up = D[k].parent; Seat& at = seats[k]; Part tray = openSocket(hosts, lamp, D[k].center[2] > 0 ? 1.f : -1.f, lod, q.seed, paints, outer, !starts(D[size_t(std::max(0, up))].name, "Bumper"), out ? 0.f : .035f, on, at.root, at.lip); if (on >= 0 && !tray.indices.empty()) { const Part& like2 = m.parts[size_t(who[size_t(on)])]; tray.kind = like2.kind; std::memcpy(tray.pivot, like2.pivot, 12); std::memcpy(tray.axis, like2.axis, 12); tray.openAngle = like2.openAngle; at.host = owner[size_t(who[size_t(on)])]; add(std::move(tray), at.host, MADE); } }
        if (q.chips > 0 && o.cracks) for (size_t i : mine) {
            std::vector<uint32_t> tris; float area = 0; for (auto& s : m.parts[i].submeshes) { const std::string& n = m.materials[size_t(s.material)].name; if (mirror ? n != "Mirror_Pane" : !(starts(n, "Glass_Lamp") || starts(n, "Tail_Lens") || n == "Glass_Sari" || n == "Lamp_Frit" || n == "Tail_Frame")) continue; for (uint32_t t = s.firstIndex; t + 2 < s.firstIndex + s.indexCount; t += 3) { const Part& p = m.parts[i]; if (p.indices[t] == p.indices[t + 1]) continue; tris.push_back(t); area += .5f * len(cross(v3(p.verts[p.indices[t + 1]].pos) - v3(p.verts[p.indices[t]].pos), v3(p.verts[p.indices[t + 2]].pos) - v3(p.verts[p.indices[t]].pos))); } }
            if (tris.empty() || area < 2e-4f) continue; Pieces b = brittle(m, m.parts[i], tris, v3(q.star), q.chips, mirror ? .022f : .030f, mirror ? .0018f : .0026f, lod, mixed(q.seed + uint32_t(i)), crack, litter ? 46 : 0); b.stays.name = m.parts[i].name + "_Shards";
            if (mirror) {      // behind the mirror a black plate; the shards are a mirror of their own, too broken to show the road
                Part plate; plate.name = m.parts[i].name + "_Plate"; plate.kind = m.parts[i].kind; std::memcpy(plate.pivot, m.parts[i].pivot, 12); std::memcpy(plate.axis, m.parts[i].axis, 12); plate.openAngle = m.parts[i].openAngle; for (uint32_t t : tris) for (uint32_t e = 0; e < 3; ++e) { Vertex v = m.parts[i].verts[m.parts[i].indices[t + e]]; put(v.pos, v3(v.pos) - unit(v3(v.nrm)) * .0035f); plate.indices.push_back(uint32_t(plate.verts.size())); plate.verts.push_back(v); } plate.submeshes.push_back({paints.black, 0, uint32_t(plate.indices.size())});
                int broken = -1; for (size_t e = 0; e < m.materials.size(); ++e) if (m.materials[e].name == "Mirror_Broken") broken = int(e); if (broken < 0) { Material n{}; for (auto& e : m.materials) if (e.name == "Mirror_Pane") n = e; n.name = "Mirror_Broken"; n.roughness = std::max(n.roughness, .03f); broken = int(m.materials.size()); m.materials.push_back(n); } for (Part* e : {&b.stays, &b.bits}) for (auto& s : e->submeshes) if (m.materials[size_t(s.material)].name == "Mirror_Pane") s.material = broken; for (uint32_t t : tris) m.parts[i].indices[t + 1] = m.parts[i].indices[t + 2] = m.parts[i].indices[t]; add(std::move(plate), int(k), MADE);
            } else for (uint32_t t : tris) m.parts[i].indices[t + 1] = m.parts[i].indices[t + 2] = m.parts[i].indices[t];
            if (!b.stays.indices.empty()) add(std::move(b.stays), int(k), PANE); if (!b.bit.empty()) scatter.push_back({std::move(b), int(k), uint32_t(k) << 24 | uint32_t(i) << 12});
        }
    }
    // ---- lamps that no longer light: their own copy of whatever glows
    { constexpr uint32_t kLights = MF_LIGHT_HEAD | MF_LIGHT_DRL | MF_LIGHT_TAIL | MF_LIGHT_BRAKE | MF_LIGHT_INDICATOR | MF_LIGHT_REVERSE; std::map<int, int> off; for (size_t i = 0; i < m.parts.size(); ++i) { const int k = owner[i]; if (k <= 0 || size_t(k) >= D.size() || !c.pieces[size_t(k)].dark) continue; for (auto& s : m.parts[i].submeshes) { const Material& was = m.materials[size_t(s.material)]; if (!(was.flags & (MF_EMISSIVE | kLights)) && !starts(was.name, "Glass_Projector")) continue; auto it = off.find(s.material); if (it == off.end()) { Material n = was; n.name += "_Off"; n.flags &= ~(uint32_t(MF_EMISSIVE) | kLights); std::memset(n.emissive, 0, sizeof(n.emissive)); n.emissiveStrength = 0; for (float& b : n.base) b = std::min(b, .30f); it = off.emplace(s.material, int(m.materials.size())).first; m.materials.push_back(n); } s.material = it->second; } } }
    // ---- covers: gashes and what broke off
    {
        std::vector<uint8_t> outer(m.materials.size(), 0); for (size_t i = 0; i < outer.size(); ++i) { const std::string& n = m.materials[i].name; outer[i] = m.materials[i].role == R_PAINT || starts(n, "Plastic_") || n == "Carbon_Fibre"; } const float fine = lod == 0 ? .009f : lod == 1 ? .015f : lod == 2 ? .035f : .09f;
        for (size_t k = 1; k < D.size(); ++k) {
            const auto& q = c.pieces[k]; if (q.gashes.empty() && q.lost.empty()) continue; const size_t n = m.parts.size();
            for (size_t i = 0; i < n; ++i) {
                const int w = owner[i]; if (size_t(w) >= D.size() || tag[i] != OWN || m.parts[i].indices.empty() || (w != int(k) && !(D[size_t(w)].parent == int(k) && !root[size_t(w)]))) continue; Part& p = m.parts[i];
                if (lod < 3 && w == int(k)) for (auto& g : q.gashes) openGash(p, g, g.metal ? .8f * fine : fine, g.metal ? steel : paints.raw, g.metal ? .0014f : .0035f, outer);
                for (size_t e = 0; e < q.lost.size(); ++e) {
                    const auto& g = q.lost[e]; if (g.paint) {      // the painted shell of a mirror: a black one shows under it
                        if (w != int(k)) continue; Part cap, core; cap.name = core.name = m.parts[i].name + "_Cap"; core.name = m.parts[i].name + "_Core"; for (Part* c2 : {&cap, &core}) { c2->kind = m.parts[i].kind; std::memcpy(c2->pivot, m.parts[i].pivot, 12); std::memcpy(c2->axis, m.parts[i].axis, 12); c2->openAngle = m.parts[i].openAngle; }
                        for (auto& s : m.parts[i].submeshes) if (m.materials[size_t(s.material)].role == R_PAINT) for (uint32_t t = 0; t < s.indexCount; ++t) { const uint32_t v = m.parts[i].indices[s.firstIndex + t]; cap.indices.push_back(uint32_t(cap.verts.size())); cap.verts.push_back(m.parts[i].verts[v]); Vertex u = m.parts[i].verts[v]; put(u.pos, v3(u.pos) - unit(v3(u.nrm)) * .0045f); core.indices.push_back(uint32_t(core.verts.size())); core.verts.push_back(u); if (t % 3 == 2) for (uint32_t a = 1; a < 3; ++a) m.parts[i].indices[s.firstIndex + t - 2 + a] = m.parts[i].indices[s.firstIndex + t - 2]; }
                        if (cap.indices.empty()) continue; int mat = 0; for (auto& s : m.parts[i].submeshes) if (m.materials[size_t(s.material)].role == R_PAINT) mat = s.material; cap.submeshes.push_back({mat, 0, uint32_t(cap.indices.size())}); core.submeshes.push_back({paints.black, 0, uint32_t(core.indices.size())}); add(std::move(cap), broke[k][e], MADE); add(std::move(core), int(k), MADE); continue; }
                    if (root[k] && !q.frozen) continue; Part away; cutThrough(m.parts[i], g.cut, away, fine, paints.raw, .0035f, outer); if (!away.indices.empty()) add(std::move(away), broke[k][e], OWN);
                }
            }
        }
    }
    // ---- wires, where they are now
    if (lod < 3) for (size_t k = 1; k < D.size(); ++k) {
        const auto& q = c.pieces[k]; if (!q.wires.state) continue; int on = D[k].parent; if (q.wires.state == 1 && root[k]) continue; const float s = D[k].center[2] > 0 ? 1.f : -1.f; const bool side = starts(D[k].name, "Mirror"); const F3 out0 = side ? F3{D[k].center[0] > 0 ? 1.f : -1.f, 0, 0} : F3{0, 0, s}, plug = plugs[k], at = ways[k].place(plug, nullptr), in = unit(ways[k].place(plug - out0 * .02f, nullptr) - at); CrashCar::Wires w = q.wires; F3 a = v3(w.root), b = v3(w.lip); for (int e = on; e > 0; e = D[size_t(e)].parent) for (auto& x : c.pieces[size_t(e)].bends) { a = bent(x, a, plug); b = bent(x, b, plug); } if (seats[k].host >= 0) { const Way& W = ways[size_t(seats[k].host)]; a = W.place(seats[k].root, nullptr); b = W.place(seats[k].lip, nullptr); } put(w.root, a); put(w.lip, b);
        Part p; p.name = "Crash_Wires_" + D[k].name; std::vector<uint8_t> h; wiring(p, h, w, at, in, out0, lod, q.seed, paints); if (p.indices.empty()) continue; bySameMaterial(p); holds[add(std::move(p), std::max(0, on), PLACED)] = std::move(h);
    }
    std::vector<uint8_t> studded(m.parts.size(), 0); if (c.openFront) { std::vector<uint8_t> wall(m.materials.size(), 0); for (size_t i = 0; i < wall.size(); ++i) { const std::string& n = m.materials[i].name; wall[i] = n == "Radiator" || n == "Bay_Liner" || n == "Panel_Gap"; } for (size_t i = 0; i < m.parts.size(); ++i) if (starts(m.parts[i].name, "Grille")) studded[i] = studsOnWall(m.parts[i], wall); }
    // ---- what stands behind the pieces that came off
    bool behindSheet = false; std::map<size_t, std::vector<Inner::Bind>> held; float packZ = 0; if (c.openFront || c.openRear) {
        Inner in = buildInner(intact, f, std::min(lod, 3), o.detailUV); packZ = in.packZ; if (!in.parts.empty()) {
            const int shift = int(m.materials.size()) - int(intact.materials.size()); if (c.openFront) { std::vector<Inner::Backing> walls = in.front; walls.erase(std::remove_if(walls.begin(), walls.end(), [&](const Inner::Backing& b) { return studded[size_t(b.part)] != 0; }), walls.end()); dropTriangles(m, walls); } if (c.openRear) { dropTriangles(m, in.rear); behindWall(m, in.wall); behindSheet = in.wall.behindSheet; }
            m.materials.insert(m.materials.end(), in.materials.begin(), in.materials.end()); for (size_t i = 0; i < in.parts.size(); ++i) if (starts(in.parts[i].name, "Crash_Front") ? c.openFront : c.openRear) { Part& p = in.parts[i]; for (auto& s : p.submeshes) if (s.material >= int(intact.materials.size())) s.material += shift; std::vector<Inner::Bind> mine; for (auto& b : in.binds) if (b.part == int(i)) mine.push_back(std::move(b)); held[add(std::move(p), 0, INNER)] = std::move(mine); }
        }
        // foam, guides and brackets that did not survive: they lie about in chunks, or left with what hit them
        uint32_t nth = 0; for (auto& h : held) { const uint32_t salt = 0x1000u * nth++; Part& p = m.parts[h.first]; const float side = starts(p.name, "Crash_Front") ? 1.f : -1.f; std::vector<uint8_t> lost(p.verts.size(), 0); bool any = false; Pieces chunks; for (size_t e = 0; e < h.second.size(); ++e) { const auto& b = h.second[e]; if (b.frail <= 0) continue; const CrushPoint q = fields[0]->at(b.mid, 0); const uint32_t dice = mixed(c.crush.seed * 977u + (salt + uint32_t(e)) * 131u); if (float(dice & 0xffff) / 65536.f > b.frail * smooth(.05f, .42f, q.squeeze + .25f * q.scrape)) continue; any = true; std::fill(lost.begin() + b.v0, lost.begin() + b.v1, uint8_t(1));
                if (litter && b.half < .16f && (dice >> 16) % 5 < 2) { Pieces::Bit t{}; t.vertex = uint32_t(chunks.bits.verts.size()); t.vertices = b.v1 - b.v0; t.index = uint32_t(chunks.bits.indices.size()); t.id = uint32_t(e); std::memcpy(t.center, b.mid, 12); t.half = b.half; Part one; one.verts.assign(p.verts.begin() + b.v0, p.verts.begin() + b.v1); F3 lo{9, 9, 9}, hi{-9, -9, -9}; for (auto& v : one.verts) for (int a = 0; a < 3; ++a) { (&lo.x)[a] = std::min((&lo.x)[a], v.pos[a]); (&hi.x)[a] = std::max((&hi.x)[a], v.pos[a]); } const F3 d = hi - lo; Vertex flat_ = one.verts[0]; put(flat_.nrm, d.z < d.y && d.z < d.x ? F3{0, 0, 1} : d.y < d.x ? F3{0, 1, 0} : F3{1, 0, 0}); one.verts.insert(one.verts.begin(), flat_); t.vertices += 1;      // the first one only says which side is flat
                    for (auto& s : p.submeshes) { const uint32_t i0 = uint32_t(one.indices.size()); for (uint32_t i = s.firstIndex; i < s.firstIndex + s.indexCount; ++i) if (p.indices[i] >= b.v0 && p.indices[i] < b.v1) one.indices.push_back(p.indices[i] - b.v0 + 1); if (one.indices.size() > i0) one.submeshes.push_back({s.material, i0, uint32_t(one.indices.size()) - i0}); } if (const int foam = foamy(m, one); foam >= 0) {      // the lump itself and the crumbs that broke off with it
                        Dice k{mixed(dice + 5u)}; const F3 half = d * .5f; const int more = 2 + int(k() * 4); for (int c = 0; c <= more; ++c) { const float by = c ? k(.012f, .030f) : 0; const F3 H = c ? F3{by, by * k(.6f, 1), by * k(.5f, .9f)} : F3{std::min(half.x, .085f), std::min(half.y, .052f), std::min(half.z, .030f)}, o = v3(b.mid) + (c ? F3{k(-1, 1) * half.x, k(-1, 1) * half.y, k(-1, 1) * half.z} : F3{0, 0, 0}); const Part lump = tornFoam(o, H, foam, lod, c > 0, dice + uint32_t(c) * 977u); Pieces::Bit u{}; u.vertex = uint32_t(chunks.bits.verts.size()); u.vertices = uint32_t(lump.verts.size()); u.index = uint32_t(chunks.bits.indices.size()); u.id = uint32_t(e) + 0x200u * uint32_t(c); put(u.center, o); u.half = len(H); append(chunks.bits, lump); u.indices = uint32_t(chunks.bits.indices.size()) - u.index; chunks.bit.push_back(u); } continue; }
                    append(chunks.bits, one); t.indices = uint32_t(chunks.bits.indices.size()) - t.index; chunks.bit.push_back(t); } }
            if (any) for (size_t i = 0; i + 2 < p.indices.size(); i += 3) if (lost[p.indices[i]]) p.indices[i + 1] = p.indices[i + 2] = p.indices[i]; if (!chunks.bit.empty()) scatter.push_back({std::move(chunks), 0, 0x7e0000u + salt}); }
    }
    if (o.detailUV) for (size_t i = 0; i < m.parts.size(); ++i) if (tag[i] != INNER && tag[i] != PLACED) detailUVs(m.parts[i], m.materials, int(intact.materials.size()));
    const size_t P = m.parts.size(); out.paint.resize(P);
    // ---- who swings with whom, and how firmly each point is held
    std::vector<int> swing(P, -1); for (size_t i = 0; i < P; ++i) { if (size_t(owner[i]) >= D.size()) continue; int k = owner[i]; if (tag[i] == PLACED) for (size_t e = 1; e < D.size(); ++e) if (m.parts[i].name == "Crash_Wires_" + D[e].name && c.pieces[e].wires.state == 1) k = int(e); if (root[size_t(k)]) continue; for (; k > 0; k = D[size_t(k)].parent) if (c.pieces[size_t(k)].swing.on) { swing[i] = k; break; } }
    // ---- brittle things chip, sheet is cut fine where it bends, then everything goes where it went
    std::vector<uint8_t> glassy(m.materials.size(), 0); for (size_t i = 0; i < m.materials.size(); ++i) { const std::string& n = m.materials[i].name; glassy[i] = starts(n, "Grille") || n == "Plastic_Black_Gloss" || n == "Plastic_Black_Satin" ? 1 : 0; }
    std::vector<uint8_t> solid(m.materials.size(), 0); for (size_t i = 0; i < solid.size(); ++i) { const std::string& n = m.materials[i].name; solid[i] = m.materials[i].role == R_PAINT || n == "Radiator" || n == "Bay_Liner" || n == "Panel_Gap" || n == "Panel_Frame"; }
    std::vector<uint8_t> lining(m.materials.size(), 0); for (size_t i = 0; i < m.materials.size(); ++i) { const std::string& n = m.materials[i].name; lining[i] = n == "Panel_Frame" || n == "Panel_Gap" || n == "Carpet" || n == "Carpet_Light" || n == "Hood_Felt" || n == "Bay_Liner" || n == "Wheelhouse_Liner" || n == "Door_Jamb_Paint" || n == "Undertray"; }
    std::vector<uint8_t> trim(m.materials.size(), 0); for (size_t i = 0; i < trim.size(); ++i) { const std::string& n = m.materials[i].name; trim[i] = starts(n, "Leather") || starts(n, "Dash_") || starts(n, "Suede") || starts(n, "Cloth") || starts(n, "Headliner") || starts(n, "Seat_"); }
    const float tol = lod == 0 ? .0011f : lod == 1 ? .0022f : lod == 2 ? .005f : lod == 3 ? .012f : .03f, least = lod == 0 ? .011f : lod == 1 ? .018f : lod == 2 ? .04f : .09f;
    std::vector<size_t> order(P); for (size_t i = 0; i < P; ++i) order[i] = i; std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return m.parts[a].indices.size() > m.parts[b].indices.size(); });
    auto work = [&](size_t i) {
        Part& p = m.parts[i]; if (p.verts.empty() || tag[i] == CARRIED) return; const int k = owner[i]; if (tag[i] == PLACED) { auto& paint = out.paint[i]; paint.resize(p.verts.size()); for (size_t a = 0; a < paint.size(); ++a) paint[a] = {0, 0, holds[i][a], 40}; return; }
        Way way = ways[size_t(k)]; if (k == 0) way.chain[0].folds = foldsOf(p.name); const bool pane = tag[i] == PANE, tight = cabinPart(p.name) || p.name == "Engine"; if (tight || tag[i] != OWN) way.hubs = nullptr; const PieceBend* arc = nullptr; if (swing[i] >= 0) { const auto& q = c.pieces[size_t(swing[i])]; if (!q.bends.empty() && q.bends.back().to > q.bends.back().from) arc = &q.bends.back(); }
        float lo[3] = {9, 9, 9}, hi[3] = {-9, -9, -9}; for (auto& v : p.verts) for (int a = 0; a < 3; ++a) { lo[a] = std::min(lo[a], v.pos[a]); hi[a] = std::max(hi[a], v.pos[a]); } bool still = !way.field->touched(lo, hi); for (auto& M : way.chain) still = still && M.bends.empty() && M.stiff == 0 && !M.tent.any; if (still) return;
        if (tag[i] == INNER && p.name.size() > 5 && p.name.compare(p.name.size() - 5, 5, "_Hard") == 0) {
            way.chain[0].folds = 0; const bool front = starts(p.name, "Crash_Front"); auto& paint = out.paint[i]; paint.resize(p.verts.size()); std::vector<uint16_t> piece(p.verts.size(), 0); for (auto& b : held[i]) carry(p, b, way, front || behindSheet ? Way::UNDER : Way::SKIN, front ? 1.f : -1.f, packZ, paint, piece);
            for (size_t t = 0; t + 2 < p.indices.size(); t += 3) if (piece[p.indices[t]] != piece[p.indices[t + 1]] || piece[p.indices[t]] != piece[p.indices[t + 2]]) p.indices[t + 1] = p.indices[t + 2] = p.indices[t]; return;
        }
        const std::string& kn = D[size_t(base[size_t(k)])].name; const auto& state = c.pieces[size_t(base[size_t(k)])]; const bool lamp = isLamp(kn), brittle = lod < 3 && tag[i] == OWN && (kn == "Grille" || starts(p.name, "Grille")); const bool grille = kn == "Grille"; const uint32_t salt = c.crush.seed * 13u;
        auto risk = [&](F3 x, int g) { const float q[3] = {x.x, x.y, x.z}; const CrushPoint r = way.field->at(q, 0); return std::max((g == 2 ? .6f : .30f) * smooth(.30f, .85f, r.squeeze + .5f * r.scrape), state.chips * .95f * (1 - smooth(.03f, .50f, len(x - v3(state.star))))); };
        if (o.refine && !pane) refine(p, way, tight ? 3 * tol : tol, tight ? 3 * least : least, [&](F3 x) { return brittle && risk(x, 2) > .02f ? (lod == 0 ? .008f : lod == 1 ? .012f : .03f) : 0.f; });
        if (brittle) { const std::vector<uint32_t> before = p.indices; for (auto& s : p.submeshes) if (const int g = grille && (!solid[size_t(s.material)] || (i < studded.size() && studded[i])) ? 1 : glassy[size_t(s.material)]) for (uint32_t t = s.firstIndex; t + 2 < s.firstIndex + s.indexCount; t += 3) { const F3 x = (v3(p.verts[p.indices[t]].pos) + v3(p.verts[p.indices[t + 1]].pos) + v3(p.verts[p.indices[t + 2]].pos)) * (1.f / 3); if (luck(x, .045f, salt) < risk(x, g)) p.indices[t + 1] = p.indices[t + 2] = p.indices[t]; } dropFloating(p, before); }
        if (p.name == "Crash_Front_Pack") { const Slab slab{&way, 1.f, packZ}; auto& paint = out.paint[i]; paint.resize(p.verts.size()); auto B = [](float x) { return uint8_t(std::clamp(x, 0.f, 1.f) * 255.f + .5f); }; for (size_t a = 0; a < p.verts.size(); ++a) { CrushPoint q; F3 n = v3(p.verts[a].nrm); put(p.verts[a].pos, slab(v3(p.verts[a].pos), &q, &n)); put(p.verts[a].nrm, n); paint[a] = {B(smooth(.12f, 1.5f, q.scrape)), B(q.crest * way.folds * way.chain[0].folds), 0, B(.5f * smooth(.03f, .45f, q.squeeze + .15f * q.scrape))}; } return; }
        std::vector<uint8_t> layer(p.verts.size(), p.name == "Bed" ? Way::DEEP : p.name == "Engine" || p.name == "Crash_Front" || (p.name == "Crash_Rear" && behindSheet) ? Way::UNDER : Way::SKIN); Skin skin; const bool sheet = !pane && !tight && lod < 4 && tag[i] == OWN && !lamp && p.name != "Bed" && !starts(p.name, "Mirror") && !starts(p.name, "Wheelhouse") && !starts(p.name, "Underbody");
        if (cabinPart(p.name)) for (size_t a = 0; a < p.verts.size(); ++a) if (p.verts[a].pos[2] < f.rear + .9f) layer[a] = Way::UNDER;      // the boot stays inside its panels
        std::vector<uint8_t> outer, inner; std::vector<float> much, depth; if (sheet) { outer.assign(p.verts.size(), 0); inner = outer; much.assign(p.verts.size(), 0.f); depth = much; }
        if (sheet) {
            for (auto& s : p.submeshes) if (lining[size_t(s.material)]) for (uint32_t t = 0; t < s.indexCount; ++t) layer[p.indices[s.firstIndex + t]] = Way::LINING; for (auto& s : p.submeshes) if (!lining[size_t(s.material)]) for (uint32_t t = 0; t < s.indexCount; ++t) layer[p.indices[s.firstIndex + t]] = trim[size_t(s.material)] && starts(p.name, "Door_") ? Way::TRIM : Way::SKIN;
            for (size_t a = 0; a < p.verts.size(); ++a) if (layer[a] != Way::TRIM) { const F3 x = v3(p.verts[a].pos); const CrushPoint q = way.field->at(p.verts[a].pos, 0); const float up = dot(unit(v3(p.verts[a].nrm)), way.outward(x, q)); much[a] = q.squeeze; outer[a] = layer[a] == Way::SKIN && up > .3f; inner[a] = layer[a] == Way::LINING || up < -.25f; if (outer[a] && q.squeeze > .004f) skin.add(x); }
            for (size_t a = 0; a < p.verts.size(); ++a) if (inner[a] && much[a] > .01f) { const F3 x = v3(p.verts[a].pos); depth[a] = skin.depth(x, way.outward(x, way.field->at(p.verts[a].pos, 0))); }
        }
        if (p.name == "Bed") for (auto& s : p.submeshes) if (m.materials[size_t(s.material)].role == R_PAINT || m.materials[size_t(s.material)].name == "Door_Jamb_Paint") for (uint32_t t = 0; t < s.indexCount; ++t) layer[p.indices[s.firstIndex + t]] = Way::SKIN;      // its outer walls
        for (auto& s : p.submeshes) if (starts(m.materials[size_t(s.material)].name, "Number_Plate") || (starts(p.name, "Plate") && m.materials[size_t(s.material)].name == "Dash_Trim_Ink")) for (uint32_t t = 0; t < s.indexCount; ++t) layer[p.indices[s.firstIndex + t]] = Way::OVER;
        // the paint lets go along a break
        std::vector<const Rip*> rips; if (tag[i] == OWN && size_t(k) != 0) { for (auto& g : state.gashes) rips.push_back(&g); for (auto& g : state.lost) rips.push_back(&g.cut); } auto torn = [&](F3 x) { float e = 0; for (auto* r : rips) if (r->reach <= 0 || len(x - v3(r->point)) < r->reach + .012f) e = std::max(e, r->metal ? 1.5f * (1 - std::fabs(ripAt(*r, x)) / .020f) : 1 - std::fabs(ripAt(*r, x)) / .013f); return std::min(e, 1.f); };
        const bool arch = starts(p.name, "Wheelhouse"), nearTyre = (sheet || arch) && way.hubs; std::vector<float> push(nearTyre ? p.verts.size() : 0, 0.f); std::vector<F3> from; if (nearTyre || sheet) for (auto& v : p.verts) from.push_back(v3(v.pos)); const std::vector<F3>& was = from;
        auto& paint = out.paint[i]; paint.resize(p.verts.size()); for (size_t a = 0; a < p.verts.size(); ++a) { CrushPoint q; Vertex& v = p.verts[a]; const F3 was = v3(v.pos); way.vertex(v, &q, layer[a], sheet ? &skin : nullptr, nearTyre ? &push[a] : nullptr, sheet && inner[a] && much[a] > .01f ? &depth[a] : nullptr); auto B = [](float x) { return uint8_t(std::clamp(x, 0.f, 1.f) * 255.f + .5f); }; paint[a] = {B(smooth(.12f, 1.5f, q.scrape)), B(std::max(q.crest * way.folds * way.chain[0].folds, torn(was))), arc ? B(1 - bendShare(*arc, was)) : uint8_t(0), B(.5f * smooth(.03f, .45f, q.squeeze + .15f * q.scrape))}; }
        if (sheet) {
            bool some = false; for (size_t a = 0; a < layer.size() && !some; ++a) some = inner[a] && much[a] > .01f;
            if (some) {
                const Tuck tuck(p, outer, much, lod == 0 ? .02f : lod == 1 ? .03f : lod == 2 ? .05f : .10f); const float gap = 2.6f * tol;
                std::vector<float> room(p.verts.size(), 1.f); for (int round = 0; round < 2; ++round) for (size_t a = 0; a < p.verts.size(); ++a) if (inner[a] && much[a] > .01f && (round == 0 || room[a] < 0)) { float deep; F3 on, n; const float want = std::min(gap, .3f * std::max(0.f, depth[a]) + .0012f) * smooth(.01f, .05f, much[a]); if (!tuck.behind(v3(p.verts[a].pos), deep, on, n)) continue; room[a] = deep; if (deep < want) { put(p.verts[a].pos, on - n * want); room[a] = round ? want : -1.f; } }
                std::vector<uint8_t> bare(p.verts.size(), 0); for (size_t a = 0; a < p.verts.size(); ++a) if (inner[a] && much[a] > .08f && depth[a] > .003f) {
                    const F3 x = was[a], q = v3(p.verts[a].pos), o = way.outward(x, way.field->at(&x.x, 0)), t = unit(std::fabs(o.y) < .8f ? cross(o, F3{0, 1, 0}) : cross(o, F3{1, 0, 0})), u = cross(o, t); if (tuck.through(q, way.swung(x, o), .5f) > 0) continue;
                    bool under = false; for (int k = 0; k < 4 && !under; ++k) under = tuck.through(q, way.swung(x, unit(o + (k < 2 ? t : u) * (k & 1 ? .55f : -.55f))), .5f) > 0; bare[a] = !under;
                }
                std::unordered_set<int64_t> gone; auto spot_ = [&](uint32_t v) { const F3 x = was[v]; return (int64_t(std::lround(x.x * 5000) + 65536) << 40) | (int64_t(std::lround(x.y * 5000) + 65536) << 20) | int64_t(std::lround(x.z * 5000) + 65536); }; auto drop = [&](uint32_t* e) { for (int k = 0; k < 3; ++k) gone.insert(spot_(e[k])); e[1] = e[2] = e[0]; };
                for (size_t t = 0; t + 2 < p.indices.size(); t += 3) { uint32_t* e = &p.indices[t]; if (e[0] == e[1] || !(inner[e[0]] && inner[e[1]] && inner[e[2]]) || std::max({much[e[0]], much[e[1]], much[e[2]]}) < .03f) continue; if (bare[e[0]] || bare[e[1]] || bare[e[2]]) { drop(e); continue; } const F3 A = v3(p.verts[e[0]].pos), B = v3(p.verts[e[1]].pos), C = v3(p.verts[e[2]].pos); if (std::min({room[e[0]], room[e[1]], room[e[2]]}) > .6f * std::max({len(A - B), len(B - C), len(C - A)})) continue; const F3 at[4] = {(A + B) * .5f, (B + C) * .5f, (C + A) * .5f, (A + B + C) * (1.f / 3)}; bool out_ = false; for (int k = 0; k < 4 && !out_; ++k) { float deep; F3 on, n; out_ = tuck.behind(at[k], deep, on, n) && deep < 0; } if (out_) drop(e); }
                for (int round = 0; round < 2 && !gone.empty(); ++round) { std::vector<uint32_t> rag; for (uint32_t t = 0; t + 2 < p.indices.size(); t += 3) { const uint32_t* e = &p.indices[t]; if (e[0] == e[1] || !(inner[e[0]] && inner[e[1]] && inner[e[2]])) continue; int n = 0; for (int k = 0; k < 3; ++k) n += int(gone.count(spot_(e[k]))); if (n > 1) rag.push_back(t); } for (uint32_t t : rag) drop(&p.indices[t]); }      // no saw teeth, no loose shreds
            }
        }
        if (nearTyre) {      // what a tyre would have had to press aside a long way, or to both sides of it, has been torn off by it: covers break there, sheet only where it would be drawn out like a net
            const bool plastic = arch || plasticPiece(p.name); const std::vector<uint32_t> before = p.indices; bool any = false; for (size_t t = 0; t + 2 < p.indices.size(); t += 3) { const uint32_t* e = &p.indices[t]; int kind = 0; bool mixed_ = false; float far = 0; for (int b = 0; b < 3; ++b) { const float s = push[e[b]]; const int q = int(s) / 10; const float d = s - float(q * 10); if (q && d > .006f) { mixed_ = mixed_ || (kind && kind != q); kind = q; } if (q) far = std::max(far, d); } if (!kind) continue; float drawn = 0; for (int b = 0; b < 3; ++b) { const uint32_t u = e[b], v = e[(b + 1) % 3]; const float l = len(from[u] - from[v]); if (l > 1e-5f) drawn = std::max(drawn, len(v3(p.verts[u].pos) - v3(p.verts[v].pos)) / l); } if (plastic ? mixed_ || far > .045f || drawn > 2.2f : drawn > 2.6f) { any = true; p.indices[t + 1] = p.indices[t + 2] = p.indices[t]; } } if (any && plastic) dropFloating(p, before);
        }
    };
    { std::atomic<size_t> next{0}; std::vector<std::thread> th; const unsigned n = std::min(8u, std::max(1u, std::thread::hardware_concurrency())); for (unsigned a = 0; a < n; ++a) th.emplace_back([&] { for (size_t i; (i = next++) < P;) work(order[i]); }); for (auto& t : th) t.join(); }
    // ---- pieces that came off leave the car
    std::vector<int> fragmentOf(ways.size(), -1); for (size_t k = 0; k < broke.size(); ++k) for (size_t e = 0; e < broke[k].size(); ++e) fragmentOf[size_t(broke[k][e])] = int(e);
    std::map<int, CrashMesh::Debris> heap; for (size_t i = 0; i < P; ++i) { const int r = root[size_t(owner[i])]; if (!r) continue; auto& q = heap[r]; q.piece = base[size_t(r)]; q.fragment = fragmentOf[size_t(r)]; if (o.debris && !m.parts[i].indices.empty()) { q.parts.push_back(m.parts[i]); q.paint.push_back(out.paint[i]); } Part& p = m.parts[i]; p.verts.clear(); p.indices.clear(); p.submeshes.clear(); out.paint[i].clear(); }
    for (int w = 0; w < 4; ++w) if (out.wheelOff[w]) for (size_t k = 0; k < D.size(); ++k) if (D[k].wheel == w) { auto& q = heap[int(k)]; q.piece = int(k); if (o.debris) { q.parts = wheelParts(out, w); q.paint.resize(q.parts.size()); } }
    if (o.debris) for (auto& h : heap) { auto& q = h.second; if (q.parts.empty()) continue; const auto& d = D[size_t(q.piece)]; const auto& lost = c.pieces[size_t(q.piece)].lost; if (q.fragment >= 0) q.mass = lost[size_t(q.fragment)].mass; else { q.mass = d.mass; for (auto& l : lost) q.mass = std::max(.05f * d.mass, q.mass - l.mass); for (size_t k = 1; k < D.size(); ++k) if (int(k) != h.first && root[k] == h.first) q.mass += D[k].mass; }
        std::vector<float> pts; F3 mid{0, 0, 0}; size_t n = 0; for (auto& p : q.parts) { const size_t step = std::max<size_t>(1, p.verts.size() / 2500); for (size_t v = 0; v < p.verts.size(); v += step) { for (float x : p.verts[v].pos) pts.push_back(x); mid = mid + v3(p.verts[v].pos); ++n; } } put(q.center, mid * (1.f / float(std::max<size_t>(1, n)))); Hull H; if (convexHull(pts, 48, .008f, H)) q.hulls.push_back(std::move(H)); out.off.push_back(std::move(q)); }
    // ---- what swings, and the crumbs on the road
    for (size_t i = 0; i < P; ++i) if (swing[i] >= 0 && !m.parts[i].indices.empty()) { CrashMesh::Hanging* h = nullptr; for (auto& e : out.hanging) if (e.piece == swing[i]) h = &e; if (!h) { out.hanging.push_back({swing[i], {}, c.pieces[size_t(swing[i])].swing, c.pieces[size_t(swing[i])].seed}); h = &out.hanging.back(); for (int e = D[size_t(swing[i])].parent; e > 0; e = D[size_t(e)].parent) for (auto& x : c.pieces[size_t(e)].bends) { const F3 at = v3(D[size_t(swing[i])].center), z = bent(x, v3(h->swing.pivot), at); for (auto& a : h->swing.axis) put(a, unit(bent(x, v3(h->swing.pivot) + v3(a) * .1f, at) - z)); put(h->swing.pivot, z); } } h->parts.push_back(int(i)); }
    for (size_t i = 0; i < P; ++i) if (m.parts[i].indices.empty()) { m.parts[i].verts.clear(); m.parts[i].submeshes.clear(); out.paint[i].clear(); }      // broken out to the last bit
    out.litter.name = "Litter"; for (auto& s : scatter) {
        const Way& way = ways[size_t(s.who)]; const F3 lost = v3(c.last.velocity); (void)lost; Dice dice{mixed(s.key + c.crush.seed)}; Part& B = s.p.bits; const uint32_t v0 = uint32_t(out.litter.verts.size()), i0 = uint32_t(out.litter.indices.size());
        for (auto& b : s.p.bit) { const F3 x = v3(b.center); CrushPoint q; const F3 y = way.place(x, &q), dir = unit(way.outward(x, q) + F3{dice(-.6f, .6f), dice(0, .6f), dice(-.6f, .6f)}); for (uint32_t v = b.vertex; v < b.vertex + b.vertices; ++v) put(B.verts[v].pos, v3(B.verts[v].pos) - x + y); CrashMesh::Bit t{}; t.key = s.key + b.id; t.piece = base[size_t(s.who)]; t.vertex = v0 + b.vertex; t.vertices = b.vertices; t.index = i0 + b.index; t.indices = b.indices; put(t.center, y); put(t.velocity, dir * (dice(.4f, 2.6f)) + F3{0, dice(0, .9f), 0}); t.half = b.half; out.bits.push_back(t); }
        append(out.litter, B);
    }
    out.ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count(); return out;
}
}  // namespace vg
