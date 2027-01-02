// vk_mud.cpp - a crust with real thickness over the lower body, the wheels and what lies behind them (see vk_mud.h)
//
// How much sticks at a place is read off the car's own shape, as in vk_life.cpp. How high it stands there is one function of the place in space, so two
// panels that meet carry the same lumps on both sides of their gap. The skin's own triangles are divided until they are small enough, those that carry
// mud are lifted by its height, and where it ends the triangle is cut along the end, so the crust has a clean edge and lies on the lacquer.
#include "vk_mud.h"
#include "vk_life_shade.h"
#include "../third_party/meshoptimizer/meshoptimizer.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <thread>
#include <unordered_map>

namespace vg {
namespace {
using shade::V3; using shade::dot; using shade::lifeGrit; using shade::lifeHash; using shade::lifeRamp;
V3 cross3(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; } float length(V3 a) { return std::sqrt(dot(a, a)); } V3 one(V3 a) { const float l = length(a); return l > 0 ? a * (1 / l) : a; }
bool has(const std::string& s, const char* k) { return s.find(k) != std::string::npos; } bool starts(const std::string& s, const char* k) { return s.rfind(k, 0) == 0; }

// drops that hit and stayed: flat cakes with a round shoulder, each its own size; `dense` how many cells hold one
float drops(V3 p, float cell, float dense, float flat, V3 shift) {
    p = (p + shift) * (1 / cell); const V3 i{std::floor(p.x), std::floor(p.y), std::floor(p.z)}; float best = 0; const V3 f = p - i; const auto gap = [](float x, int a) { const float g = a < 0 ? x + .2f : a > 0 ? 1.2f - x : std::max(0.f, std::max(.2f - x, x - .8f)); return g * g; };      // how near a drop of that cell can lie at all
    for (int a = -1; a <= 1; ++a) for (int b = -1; b <= 1; ++b) for (int c = -1; c <= 1; ++c) { if (gap(f.x, a) + .72f * gap(f.y, b) + 1.1f * gap(f.z, c) > .3844f) continue; const V3 k = i + V3{float(a), float(b), float(c)}; if (lifeHash(k + V3{3.1f, 9.7f, 1.3f}) > dense) continue; const V3 o = k + V3{.2f + .6f * lifeHash(k), .2f + .6f * lifeHash(k + V3{7.7f, 0, 0}), .2f + .6f * lifeHash(k + V3{0, 5.9f, 0})} - p; const float r = .16f + .46f * std::pow(lifeHash(k + V3{0, 0, 11.3f}), 2.2f), d2 = (o.x * o.x + o.y * o.y * .72f + o.z * o.z * 1.1f) / (r * r); if (d2 < 1) best = std::max(best, r * std::pow(1 - d2, .55f)); }
    return best * cell * flat; }

struct Field {      // height of the crust (m) at a place of the car, w: how much is thrown there, 0..1
    V3 shift; float amount;
    float at(V3 p, float w) const {
        if (w <= .02f) return 0; const V3 q = p + shift, wob{.010f * (lifeGrit(q * 38.f) - .5f), .010f * (lifeGrit((q + V3{5, 1, 3}) * 38.f) - .5f), .010f * (lifeGrit((q + V3{2, 7, 4}) * 38.f) - .5f)};
        const float few = lifeRamp(.10f, .75f, w), big = lifeGrit(q * 7.f), mid = lifeGrit((q + wob) * 21.f), small = lifeGrit((q + wob) * 58.f), grain = lifeGrit(q * 170.f);
        // the cake: only where much is thrown; it breaks up towards its end into islands
        const float body = 1.55f * w - .62f + .62f * (big - .5f) + .46f * (mid - .5f) + .26f * (small - .5f); float h = body > 0 ? (.0062f * std::min(1.f, body * 1.5f) * (.35f + .65f * body) + .0030f * lifeRamp(0, .35f, body) * (small - .35f) + .0011f * lifeRamp(0, .2f, body) * (grain - .4f)) : 0;
        // what flew: cakes of a few centimetres near the wheel, drops beyond
        if (body > .9f) return h;      // under so much no single drop shows
        h = std::max(h, drops(p + wob, .052f, .46f * few, .16f, shift) * (.75f + .5f * small)); h = std::max(h, drops(p + wob * .5f, .024f, .10f + .42f * few, .17f, shift + V3{1.7f, .3f, .9f}) * lifeRamp(.04f, .25f, w) * (.8f + .4f * small)); h = std::max(h, drops(p, .011f, .05f + .34f * few, .17f, shift + V3{.4f, 1.9f, .2f}) * lifeRamp(.03f, .16f, w));
        return h; }
};
struct Corner { V3 p, n; float w; };
struct Crust { std::vector<Vertex> v; std::vector<uint32_t> f; };
constexpr float kLift = .00016f, kEnd = .00022f;      // it lies this far over the lacquer, and ends where it is thinner than this

// a part's outer skin with weights at its corners; lays the crust on it
void lay(const std::vector<Corner>& c, const std::vector<std::array<uint32_t, 3>>& t, const Field& field, float edge, Crust& out) {
    std::vector<Corner> P = c; std::vector<std::array<uint32_t, 3>> T, N; T.reserve(t.size()); const auto live = [&](const std::array<uint32_t, 3>& k) { return std::max(P[k[0]].w, std::max(P[k[1]].w, P[k[2]].w)) > .03f; }; for (auto& k : t) if (live(k)) T.push_back(k);
    for (int pass = 0; pass < 9; ++pass) { std::unordered_map<uint64_t, uint32_t> half; N.clear(); bool any = false; const auto cut = [&](uint32_t a, uint32_t b) -> int64_t { const V3 d = P[a].p - P[b].p; if (dot(d, d) <= edge * edge) return -1; const uint64_t k = a < b ? uint64_t(a) << 32 | b : uint64_t(b) << 32 | a; auto it = half.find(k); if (it != half.end()) return it->second; Corner m; m.p = (P[a].p + P[b].p) * .5f; m.n = one(P[a].n + P[b].n); m.w = .5f * (P[a].w + P[b].w); P.push_back(m); half.emplace(k, uint32_t(P.size() - 1)); return int64_t(P.size() - 1); };
        for (auto& k : T) { const int64_t m[3] = {cut(k[0], k[1]), cut(k[1], k[2]), cut(k[2], k[0])}; const int n = (m[0] >= 0) + (m[1] >= 0) + (m[2] >= 0); if (!n) { N.push_back(k); continue; } any = true;
            if (n == 3) { const uint32_t a = uint32_t(m[0]), b = uint32_t(m[1]), d = uint32_t(m[2]); N.push_back({k[0], a, d}); N.push_back({a, k[1], b}); N.push_back({d, b, k[2]}); N.push_back({a, b, d}); continue; }
            for (uint32_t s = 0; s < 3; ++s) { const uint32_t a = k[s], b = k[(s + 1) % 3], d = k[(s + 2) % 3]; const int64_t x = m[s], y = m[(s + 1) % 3], z = m[(s + 2) % 3]; if (n == 1 && x >= 0) { N.push_back({a, uint32_t(x), d}); N.push_back({uint32_t(x), b, d}); break; } if (n == 2 && z < 0) { N.push_back({a, uint32_t(x), uint32_t(y)}); N.push_back({uint32_t(x), b, uint32_t(y)}); N.push_back({a, uint32_t(y), d}); break; } } }
        T.swap(N); if (!any) break; N.clear(); for (auto& k : T) if (live(k)) N.push_back(k); T.swap(N); }
    std::vector<float> h(P.size(), -1); const auto high = [&](uint32_t i) { if (h[i] < 0) h[i] = field.at(P[i].p, P[i].w); return h[i]; }; std::vector<int64_t> at(P.size(), -1); std::unordered_map<uint64_t, uint32_t> brim;
    const auto top = [&](uint32_t i) { if (at[i] >= 0) return uint32_t(at[i]); const Corner& q = P[i]; const float H = high(i); V3 x = std::fabs(q.n.y) < .9f ? one(cross3({0, 1, 0}, q.n)) : one(cross3({1, 0, 0}, q.n)), y = cross3(q.n, x); const float e = std::max(.0011f, .28f * edge), gx = (field.at(q.p + x * e, q.w) - H) / e, gy = (field.at(q.p + y * e, q.w) - H) / e; const V3 n = one(q.n - x * gx - y * gy), p = q.p + q.n * (kLift + H); Vertex v{}; v.pos[0] = p.x; v.pos[1] = p.y; v.pos[2] = p.z; v.nrm[0] = n.x; v.nrm[1] = n.y; v.nrm[2] = n.z; v.uv[0] = std::min(1.f, H / .006f); v.uv[1] = q.w; out.v.push_back(v); at[i] = int64_t(out.v.size() - 1); return uint32_t(at[i]); };
    const auto end = [&](uint32_t a, uint32_t b) { const uint64_t k = a < b ? uint64_t(a) << 32 | b : uint64_t(b) << 32 | a; auto it = brim.find(k); if (it != brim.end()) return it->second; if (a > b) std::swap(a, b); const float ha = high(a), hb = high(b), s = std::max(.02f, std::min(.98f, (kEnd - ha) / (hb - ha))); const V3 n = one(P[a].n * (1 - s) + P[b].n * s), p = P[a].p * (1 - s) + P[b].p * s + n * kLift, in = ha > hb ? P[a].p - P[b].p : P[b].p - P[a].p, slope = one(n * .8f - one(in) * .6f); Vertex v{}; v.pos[0] = p.x; v.pos[1] = p.y; v.pos[2] = p.z; v.nrm[0] = slope.x; v.nrm[1] = slope.y; v.nrm[2] = slope.z; v.uv[1] = P[a].w; out.v.push_back(v); brim.emplace(k, uint32_t(out.v.size() - 1)); return uint32_t(out.v.size() - 1); };
    for (auto& k : T) { const bool u[3] = {high(k[0]) > kEnd, high(k[1]) > kEnd, high(k[2]) > kEnd}; const int n = u[0] + u[1] + u[2]; if (!n) continue; const auto tri = [&](uint32_t a, uint32_t b, uint32_t d) { out.f.push_back(a); out.f.push_back(b); out.f.push_back(d); };
        if (n == 3) { tri(top(k[0]), top(k[1]), top(k[2])); continue; } for (int s = 0; s < 3; ++s) { const uint32_t a = k[size_t(s)], b = k[size_t((s + 1) % 3)], d = k[size_t((s + 2) % 3)]; if (n == 1 && u[s]) { tri(top(a), end(a, b), end(a, d)); break; } if (n == 2 && !u[s]) { const uint32_t x = end(a, b), y = end(a, d), B = top(b), D = top(d); tri(x, B, D); tri(x, D, y); break; } } }
}
// flat places need no small triangles: every place may move by `err`, the edge of the crust stays
void thin(Crust& c, float err) { if (c.f.size() < 300) return; static const float nw[3] = {.0035f, .0035f, .0035f}; std::vector<uint32_t> o(c.f.size()); float e = 0; const size_t n = meshopt_simplifyWithAttributes(o.data(), c.f.data(), c.f.size(), c.v[0].pos, c.v.size(), sizeof(Vertex), c.v[0].nrm, sizeof(Vertex), nw, 3, nullptr, 0, err, meshopt_SimplifyErrorAbsolute | meshopt_SimplifyRegularizeLight, &e); o.resize(n); std::vector<uint32_t> to(c.v.size(), UINT32_MAX); std::vector<Vertex> v; for (uint32_t& i : o) { if (to[i] == UINT32_MAX) { to[i] = uint32_t(v.size()); v.push_back(c.v[i]); } i = to[i]; } c.v.swap(v); c.f.swap(o); }
void join(Part& p, int mat, const Crust& c) { if (c.f.empty()) return; const uint32_t b = uint32_t(p.verts.size()), first = uint32_t(p.indices.size()); p.verts.insert(p.verts.end(), c.v.begin(), c.v.end()); for (uint32_t i : c.f) p.indices.push_back(b + i); p.submeshes.push_back({mat, first, uint32_t(c.f.size())}); if (!p.restPos.empty()) for (auto& v : c.v) p.restPos.insert(p.restPos.end(), v.pos, v.pos + 3); }
}  // namespace

void washed(VehicleMesh& m) {
    int mat = -1; for (size_t i = 0; i < m.materials.size(); ++i) if (m.materials[i].name == "Mud") mat = int(i); if (mat < 0) return;
    for (auto* l : {&m.parts, &m.wheel, &m.wheelRear}) for (Part& p : *l) { bool any = false; for (auto& s : p.submeshes) any = any || s.material == mat; if (!any) continue; std::vector<uint32_t> idx; std::vector<Submesh> sub; for (auto& s : p.submeshes) if (s.material != mat) { const uint32_t f = uint32_t(idx.size()); idx.insert(idx.end(), p.indices.begin() + s.firstIndex, p.indices.begin() + s.firstIndex + s.indexCount); sub.push_back({s.material, f, s.indexCount}); } uint32_t top = 0; for (uint32_t i : idx) top = std::max(top, i + 1); p.indices.swap(idx); p.submeshes.swap(sub); p.verts.resize(top); if (!p.restPos.empty()) p.restPos.resize(size_t(top) * 3); }
}

size_t layMud(VehicleMesh& m, const MudOptions& how) {
    washed(m); const float k = std::max(0.f, std::min(1.f, how.amount)); if (k <= 0) return 0;
    int mat = -1; for (size_t i = 0; i < m.materials.size(); ++i) if (m.materials[i].name == "Mud") mat = int(i); if (mat < 0) { mat = int(m.materials.size()); m.materials.push_back({}); } Material& q = m.materials[size_t(mat)]; q = Material{}; q.name = "Mud"; const float w = std::max(0.f, std::min(1.f, how.wet)); const float dry[3] = {.205f, .158f, .108f}, wet[3] = {.062f, .045f, .030f}; for (int i = 0; i < 3; ++i) q.base[i] = dry[i] + (wet[i] - dry[i]) * std::pow(w, .6f); q.roughness = .95f - .42f * w; q.opacity = 1; q.clearcoat = .55f * std::max(0.f, w - .25f) / .75f; q.clearcoatRoughness = .22f;
    float ax[2] = {1.4f, -1.4f}, R = .33f, half = .8f; for (auto& i : m.wheels) { ax[i.front ? 0 : 1] = i.pos[2]; R = i.pos[1]; half = std::fabs(i.pos[0]); } const float back = m.bmin[2], front = m.bmax[2];
    const Field field{{1.37f * float(how.seed % 97), .71f * float(how.seed % 53), 2.13f * float(how.seed % 31)}, k};
    // how much is thrown where: a skirt along the sills, a fan behind each wheel, the lips of the arches, the lower tail
    const auto thrown = [&](V3 p, V3 n) { const float side = lifeRamp(.25f, .7f, std::fabs(n.x)), low = 1 - lifeRamp(.14f, .58f, p.y), down = lifeRamp(-.15f, -.8f, n.y); const auto fan = [&](float z, float far) { const float d = (z - R * .72f) - p.z, y = p.y - .20f; return std::exp(-(d * d) / (d > 0 ? far : .012f)) * (1 - lifeRamp(.10f + .34f * std::exp(-std::max(0.f, d) * 1.9f), .62f, y)); }; const auto lip = [&](float z) { const float d = std::hypot(p.z - z, p.y - R); return lifeRamp(R + .125f, R + .045f, d) * .55f; };
        float s = .66f * low * low * (.35f + .65f * side) + .95f * std::max(fan(ax[0], .26f), .95f * fan(ax[1], .34f)) * (.30f + .70f * side) + std::max(lip(ax[0]), lip(ax[1])) * side; const float tail = lifeRamp(.35f, .9f, -n.z) * lifeRamp(back + .6f, back + .12f, p.z); s = std::max(s, tail * (.80f * (1 - lifeRamp(.22f, .95f, p.y)) + .10f)); const float nose = lifeRamp(.3f, .9f, n.z) * lifeRamp(front - .6f, front - .1f, p.z); s = std::max(s, nose * .62f * (1 - lifeRamp(.16f, .60f, p.y))); s = std::max(s, .55f * down * low); s += .07f * side * (1 - lifeRamp(.35f, 1.05f, p.y)); return std::min(1.f, s); };
    struct Job { Part* p; bool wheel; float coarse; };      // coarse: an arch is dark and deep, its lumps may be wider
     std::vector<Job> jobs; for (Part& p : m.parts) { const std::string& n = p.name; if (starts(n, "Interior") || starts(n, "Seat") || starts(n, "Engine") || starts(n, "Under") || starts(n, "Link") || starts(n, "Spring") || has(n, "Exhaust") || has(n, "Glass") || has(n, "Lamp") || has(n, "lamp") || has(n, "Light") || p.kind == PK_WIPER || p.kind == PK_STEER || p.kind == PK_NEEDLE || p.kind == PK_PEDAL || p.kind == PK_LINK || p.kind == PK_SPRING) continue; jobs.push_back({&p, false, has(n, "Wheelhouse") ? 2.4f : 1.f}); } for (auto* l : {&m.wheel, &m.wheelRear}) for (Part& p : *l) if (p.kind != PK_WHEEL_FIXED) jobs.push_back({&p, true, 1.2f});
    std::vector<std::vector<Corner>> C(jobs.size()); std::vector<std::vector<std::array<uint32_t, 3>>> T(jobs.size()); double area = 0;
    for (size_t j = 0; j < jobs.size(); ++j) { const Part& p = *jobs[j].p; float tyre = 0, rim = 0; if (jobs[j].wheel) for (auto& s : p.submeshes) for (uint32_t i = 0; i < s.indexCount; ++i) { const float* r = p.verts[p.indices[s.firstIndex + i]].pos; const float d = std::hypot(r[1], r[2]); tyre = std::max(tyre, d); if (starts(m.materials[size_t(s.material)].name, "Rim")) rim = std::max(rim, d); }
        std::vector<int64_t> to(p.verts.size(), -1); std::map<std::array<int, 6>, uint32_t> same;
        for (auto& s : p.submeshes) { const Material& mt = m.materials[size_t(s.material)]; const std::string& n = mt.name; const bool tread = starts(n, "Tyre"); if (jobs[j].wheel) { if (!tread && !starts(n, "Rim")) continue; } else if (!(mt.role == R_PAINT || mt.role == R_PAINT2 || starts(n, "Plastic") || starts(n, "Wheelhouse") || starts(n, "Carbon") || has(n, "Trim_Body")) || has(n, "Carpet")) continue;
            for (uint32_t i = s.firstIndex; i + 2 < s.firstIndex + s.indexCount; i += 3) { std::array<uint32_t, 3> f; bool ok = true; V3 v[3]; for (int a = 0; a < 3; ++a) { const uint32_t g = p.indices[i + uint32_t(a)]; const Vertex& x = p.verts[g]; v[a] = {x.pos[0], x.pos[1], x.pos[2]};
                    if (to[g] < 0) { const V3 nn = one({x.nrm[0], x.nrm[1], x.nrm[2]}); Corner c{v[a], nn, 0}; if (jobs[j].wheel) { const float d = std::hypot(v[a].y, v[a].z); c.w = tread ? k * (.34f + .50f * lifeRamp(.90f * tyre, .985f * tyre, d)) : k * (.10f + .34f * lifeRamp(.72f * rim, rim, d)); } else { c.w = k * 1.12f * thrown(v[a], nn); const float out = v[a].x * nn.x > 0 ? std::fabs(nn.x) : -std::fabs(nn.x); if (out < -.35f && !has(n, "Wheelhouse")) c.w = 0; const float across = std::fabs(v[a].x); if (has(n, "Wheelhouse")) c.w = k * (.40f + .25f * lifeRamp(.6f * half, half, across)); } c.w = std::min(1.f, c.w);
                        const auto key = std::array<int, 6>{int(std::lround(v[a].x * 2e4f)), int(std::lround(v[a].y * 2e4f)), int(std::lround(v[a].z * 2e4f)), int(std::lround(nn.x * 6)), int(std::lround(nn.y * 6)), int(std::lround(nn.z * 6))}; auto it = same.find(key); if (it == same.end()) { C[j].push_back(c); it = same.emplace(key, uint32_t(C[j].size() - 1)).first; } to[g] = it->second; }
                    f[size_t(a)] = uint32_t(to[g]); }
                if (f[0] == f[1] || f[1] == f[2] || f[2] == f[0]) ok = false; const float most = ok ? std::max(C[j][f[0]].w, std::max(C[j][f[1]].w, C[j][f[2]].w)) : 0; if (most <= .03f) continue; T[j].push_back(f); area += .5 * length(cross3(v[1] - v[0], v[2] - v[0])) * std::min(1.f, .15f + 1.1f * most) / (jobs[j].coarse * jobs[j].coarse); } } }
    static const float finest[4] = {.0060f, .0095f, .017f, .036f}, share[4] = {1, .36f, .12f, .04f}, slack[4] = {.00007f, .00020f, .0006f, .0016f}; const int L = std::max(0, std::min(3, how.lod)); const double room = std::max(600.0, double(how.most) * share[L]); const float edge = std::max(finest[L], float(std::sqrt(area / (room * 4) * 5.1)));      // what is laid is thinned to about a quarter
    std::vector<Crust> out(jobs.size()); std::vector<size_t> order(jobs.size()); for (size_t i = 0; i < order.size(); ++i) order[i] = i; std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return T[a].size() > T[b].size(); });
    const int th = how.threads > 0 ? how.threads : std::max(1, std::min(8, int(std::thread::hardware_concurrency()))); const auto each = [&](auto f) { std::atomic<size_t> next{0}; const auto work = [&]() { for (size_t i; (i = next++) < order.size();) f(order[i]); }; std::vector<std::thread> t; for (int i = 1; i < th; ++i) t.emplace_back(work); work(); for (auto& x : t) x.join(); };
    if (std::getenv("HAND_DEBUG")) std::printf("mud: edge %.4f area %.2f m2\n", edge, area);
    const auto tick = [] { return std::chrono::steady_clock::now(); }; const auto t0 = tick(); std::vector<double> took(jobs.size()); each([&](size_t i) { const auto q = tick(); lay(C[i], T[i], field, edge * jobs[i].coarse, out[i]); took[i] = std::chrono::duration<double>(tick() - q).count(); }); if (std::getenv("HAND_DEBUG")) { std::printf("laid %.2f s\n", std::chrono::duration<double>(tick() - t0).count()); for (size_t i = 0; i < jobs.size(); ++i) if (took[i] > .15) std::printf("    %s %.2f s, %zu in, %zu out\n", jobs[i].p->name.c_str(), took[i], T[i].size(), out[i].f.size() / 3); } const auto count = [&]() { size_t n = 0; for (size_t j = 0; j < jobs.size(); ++j) n += out[j].f.size() / 3 * (jobs[j].wheel ? 2 : 1); return n; };
    float err = slack[L]; for (int pass = 0; pass < 7 && (!pass || double(count()) > room); ++pass, err *= 1.5f) each([&](size_t i) { thin(out[i], err * (jobs[i].wheel ? 1.5f : jobs[i].coarse > 2 ? 4.f : 1.f)); });
    size_t n = 0; for (size_t j = 0; j < jobs.size(); ++j) { join(*jobs[j].p, mat, out[j]); n += out[j].f.size() / 3; } return n;
}
}  // namespace vg
