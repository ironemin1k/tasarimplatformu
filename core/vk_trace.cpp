// vk_trace.cpp - see vk_trace.h. A box tree with four children a node, walked with SSE2 (every x64 machine has it), and a path tracer
// with the layers a car needs: varnish over flakes over pigment, turned and brushed metal, woven fibre, cloth, thin panes, solid lenses.
#include "vk_trace.h"
#include <array>
#include "vk_detail.h"
#include "vk_shade.h"
#include "vk_life_shade.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <mutex>
#include <thread>
#include <unordered_map>
#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#define VG_SSE 1
#endif

namespace vg {
namespace {
using namespace shade;
const float kInf = 1e30f;

void parallel(int n, int threads, const std::function<void(int)>& f) {
    threads = std::max(1, std::min(threads, n)); std::atomic<int> next{0};
    auto work = [&] { for (int i; (i = next++) < n;) f(i); };
    std::vector<std::thread> t; for (int i = 1; i < threads; ++i) t.emplace_back(work); work(); for (auto& q : t) q.join();
}

// ------------------------------------------------------------------ box tree
struct alignas(16) Node { float b[6][4]; int c[4]; };      // boxes: min x y z, max x y z of four children; c: node, or ~packet, or kNone
struct alignas(16) Tri4 { float v[3][4], e1[3][4], e2[3][4]; uint32_t id[4]; };
const int kNone = -2147483647 - 1;
struct Box { float lo[3] = {kInf, kInf, kInf}, hi[3] = {-kInf, -kInf, -kInf};
    void add(const float* a, const float* b) { for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], a[k]); hi[k] = std::max(hi[k], b[k]); } }
    void add(const Box& o) { add(o.lo, o.hi); }
    float area() const { const float x = hi[0] - lo[0], y = hi[1] - lo[1], z = hi[2] - lo[2]; return x < 0 ? 0 : x * y + y * z + z * x; } };

struct Tree {
    std::vector<Node> node; std::vector<Tri4> leaf; Box all;
    void build(const std::vector<V3>& P, const std::vector<uint32_t>& I, int threads) {
        const int n = int(I.size() / 3); node.clear(); leaf.clear(); all = Box(); if (!n) return;
        std::vector<Box> box(static_cast<size_t>(n)); std::vector<V3> mid(static_cast<size_t>(n)); std::vector<int> order(static_cast<size_t>(n));
        parallel(64, threads, [&](int c) { for (int i = int(int64_t(n) * c / 64), e = int(int64_t(n) * (c + 1) / 64); i < e; ++i) { for (int k = 0; k < 3; ++k) { const V3& p = P[I[size_t(3 * i + k)]]; const float q[3] = {p.x, p.y, p.z}; box[size_t(i)].add(q, q); } const Box& b = box[size_t(i)]; mid[size_t(i)] = {b.lo[0] + b.hi[0], b.lo[1] + b.hi[1], b.lo[2] + b.hi[2]}; order[size_t(i)] = i; } });
        struct Range { int a, b; Box box; }; auto boxOf = [&](int a, int b) { Box o; for (int i = a; i < b; ++i) o.add(box[size_t(order[size_t(i)])]); return o; };
        auto split = [&](const Range& r, Range& l, Range& u) {      // binned surface area
            const int B = 14; float lo[3] = {kInf, kInf, kInf}, hi[3] = {-kInf, -kInf, -kInf}; for (int i = r.a; i < r.b; ++i) { const V3& m = mid[size_t(order[size_t(i)])]; const float q[3] = {m.x, m.y, m.z}; for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], q[k]); hi[k] = std::max(hi[k], q[k]); } }
            float best = kInf; int axis = -1, at = 0;
            Box bb[3][B]; int nn[3][B] = {}; float sc[3]; for (int k = 0; k < 3; ++k) sc[k] = hi[k] > lo[k] ? B * .9999f / (hi[k] - lo[k]) : 0;
            for (int i = r.a; i < r.b; ++i) { const int t = order[size_t(i)]; const V3& m = mid[size_t(t)]; const float q[3] = {m.x, m.y, m.z}; for (int k = 0; k < 3; ++k) if (sc[k] > 0) { const int s = int((q[k] - lo[k]) * sc[k]); bb[k][s].add(box[size_t(t)]); ++nn[k][s]; } }
            for (int k = 0; k < 3; ++k) if (sc[k] > 0) { float right[B]; Box o; int c = 0; for (int s = B - 1; s > 0; --s) { o.add(bb[k][s]); c += nn[k][s]; right[s] = o.area() * float((c + 3) / 4); } o = Box(); c = 0; for (int s = 1; s < B; ++s) { o.add(bb[k][s - 1]); c += nn[k][s - 1]; if (!c || c == r.b - r.a) continue; const float cost = o.area() * float((c + 3) / 4) + right[s]; if (cost < best) { best = cost; axis = k; at = s; } } }
            int m = (r.a + r.b) / 2;
            if (axis >= 0) { auto it = std::partition(order.begin() + r.a, order.begin() + r.b, [&](int t) { const V3& q = mid[size_t(t)]; const float x = axis == 0 ? q.x : axis == 1 ? q.y : q.z; return int((x - lo[axis]) * sc[axis]) < at; }); m = int(it - order.begin()); }
            if (m == r.a || m == r.b) m = (r.a + r.b) / 2;
            l = {r.a, m, boxOf(r.a, m)}; u = {m, r.b, boxOf(m, r.b)};
        };
        struct Out { std::vector<Node> node; std::vector<Tri4> leaf; };
        auto packet = [&](Out& o, const Range& r) { Tri4 t{}; for (int k = 0; k < 4; ++k) { const int i = order[size_t(std::min(r.a + k, r.b - 1))]; const V3 a = P[I[size_t(3 * i)]], b = P[I[size_t(3 * i + 1)]] - a, c = P[I[size_t(3 * i + 2)]] - a; t.v[0][k] = a.x; t.v[1][k] = a.y; t.v[2][k] = a.z; t.e1[0][k] = b.x; t.e1[1][k] = b.y; t.e1[2][k] = b.z; t.e2[0][k] = c.x; t.e2[1][k] = c.y; t.e2[2][k] = c.z; t.id[k] = uint32_t(i); } o.leaf.push_back(t); return ~int(o.leaf.size() - 1); };
        auto fan = [&](const Range& r, Range* c) { int m = 1; c[0] = r; while (m < 4) { int w = -1; float most = -1; for (int i = 0; i < m; ++i) if (c[i].b - c[i].a > 4) { const float a = c[i].box.area() * float(c[i].b - c[i].a); if (a > most) { most = a; w = i; } } if (w < 0) break; Range l, u; split(c[w], l, u); c[w] = l; c[m++] = u; } return m; };
        auto fill = [&](Node& q, const Range* c, int m) { for (int i = 0; i < 4; ++i) for (int k = 0; k < 3; ++k) { q.b[k][i] = i < m ? c[i].box.lo[k] : kInf; q.b[3 + k][i] = i < m ? c[i].box.hi[k] : -kInf; } for (int i = m; i < 4; ++i) q.c[i] = kNone; };
        std::function<int(Out&, const Range&)> grow = [&](Out& o, const Range& r) -> int { if (r.b - r.a <= 4) return packet(o, r); Range c[4]; const int m = fan(r, c), at = int(o.node.size()); o.node.emplace_back(); fill(o.node[size_t(at)], c, m); for (int i = 0; i < m; ++i) { const int q = grow(o, c[i]); o.node[size_t(at)].c[i] = q; } return at; };
        // the upper levels by one thread, what hangs below them by all
        const Range root{0, n, boxOf(0, n)}; all = root.box; struct Job { Range r; int node, slot; Out out; int top = 0; }; std::vector<Job> job; std::vector<Job> open{{root, -1, 0, {}, 0}}; node.reserve(size_t(n) / 2);
        while (!open.empty()) { Job j = std::move(open.back()); open.pop_back(); if (j.r.b - j.r.a < std::max(4096, n / 48)) { job.push_back(std::move(j)); continue; } Range c[4]; const int m = fan(j.r, c), at = int(node.size()); node.emplace_back(); fill(node[size_t(at)], c, m); if (j.node >= 0) node[size_t(j.node)].c[j.slot] = at; for (int i = 0; i < m; ++i) open.push_back({c[i], at, i, {}, 0}); }
        parallel(int(job.size()), threads, [&](int i) { Job& j = job[size_t(i)]; j.top = grow(j.out, j.r); });
        for (Job& j : job) { const int a = int(node.size()), b = int(leaf.size()); auto move = [&](int q) { return q == kNone ? q : q >= 0 ? q + a : ~(~q + b); }; for (Node& q : j.out.node) { for (int& c : q.c) c = move(c); node.push_back(q); } leaf.insert(leaf.end(), j.out.leaf.begin(), j.out.leaf.end()); const int t = move(j.top); if (j.node >= 0) node[size_t(j.node)].c[j.slot] = t; else if (t < 0) { Range c[4]; c[0] = j.r; node.emplace_back(); fill(node.back(), c, 1); node.back().c[0] = t; } }
    }
    struct Ray { V3 o, d; float tmin, tmax; };
    struct Hit { float t = kInf, u = 0, v = 0; uint32_t id = 0xffffffffu; };
    // F(packet, lanes that hit, t, u, v) -> true: stop here
    template <class F> void walk(const Ray& r, float& far, F&& f) const {
        if (node.empty()) return; const float o[3] = {r.o.x, r.o.y, r.o.z}, dd[3] = {r.d.x, r.d.y, r.d.z}; float inv[3]; int neg[3]; for (int k = 0; k < 3; ++k) { inv[k] = std::fabs(dd[k]) > 1e-12f ? 1 / dd[k] : (dd[k] < 0 ? -1e12f : 1e12f); neg[k] = inv[k] < 0; }
        struct Item { int n; float t; } st[96]; int sp = 0; st[sp++] = {0, r.tmin};
#ifdef VG_SSE
        const __m128 ox = _mm_set1_ps(o[0]), oy = _mm_set1_ps(o[1]), oz = _mm_set1_ps(o[2]), ix = _mm_set1_ps(inv[0]), iy = _mm_set1_ps(inv[1]), iz = _mm_set1_ps(inv[2]), t0 = _mm_set1_ps(r.tmin), dx = _mm_set1_ps(dd[0]), dy = _mm_set1_ps(dd[1]), dz = _mm_set1_ps(dd[2]);
#endif
        while (sp) {
            const Item it = st[--sp]; if (it.t > far) continue; int n = it.n;
            while (n >= 0) {
                const Node& q = node[size_t(n)]; alignas(16) float tn[4]; int hit = 0;
#ifdef VG_SSE
                const __m128 ax = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(q.b[neg[0] ? 3 : 0]), ox), ix), bx = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(q.b[neg[0] ? 0 : 3]), ox), ix), ay = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(q.b[neg[1] ? 4 : 1]), oy), iy), by = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(q.b[neg[1] ? 1 : 4]), oy), iy), az = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(q.b[neg[2] ? 5 : 2]), oz), iz), bz = _mm_mul_ps(_mm_sub_ps(_mm_load_ps(q.b[neg[2] ? 2 : 5]), oz), iz);
                const __m128 a = _mm_max_ps(_mm_max_ps(ax, ay), _mm_max_ps(az, t0)), b = _mm_min_ps(_mm_min_ps(bx, by), _mm_min_ps(bz, _mm_set1_ps(far))); hit = _mm_movemask_ps(_mm_cmple_ps(a, _mm_mul_ps(b, _mm_set1_ps(1.0000004f)))); _mm_store_ps(tn, a);
#else
                for (int i = 0; i < 4; ++i) { float a = r.tmin, b = far; for (int k = 0; k < 3; ++k) { a = std::max(a, (q.b[neg[k] ? 3 + k : k][i] - o[k]) * inv[k]); b = std::min(b, (q.b[neg[k] ? k : 3 + k][i] - o[k]) * inv[k]); } tn[i] = a; if (a <= b * 1.0000004f) hit |= 1 << i; }
#endif
                Item c[4]; int m = 0; for (int i = 0; i < 4; ++i) if (hit >> i & 1 && q.c[i] != kNone) { int j = m++; while (j > 0 && c[j - 1].t < tn[i]) { c[j] = c[j - 1]; --j; } c[j] = {q.c[i], tn[i]}; }
                if (!m) { n = kNone; break; } for (int i = 0; i + 1 < m; ++i) st[sp++] = c[i]; n = c[m - 1].n; if (sp > 90) break;
            }
            if (n == kNone || n >= 0) continue;
            const Tri4& q = leaf[size_t(~n)]; alignas(16) float T[4], U[4], W[4]; int hit = 0;
#ifdef VG_SSE
            const __m128 e1x = _mm_load_ps(q.e1[0]), e1y = _mm_load_ps(q.e1[1]), e1z = _mm_load_ps(q.e1[2]), e2x = _mm_load_ps(q.e2[0]), e2y = _mm_load_ps(q.e2[1]), e2z = _mm_load_ps(q.e2[2]);
            const __m128 px = _mm_sub_ps(_mm_mul_ps(dy, e2z), _mm_mul_ps(dz, e2y)), py = _mm_sub_ps(_mm_mul_ps(dz, e2x), _mm_mul_ps(dx, e2z)), pz = _mm_sub_ps(_mm_mul_ps(dx, e2y), _mm_mul_ps(dy, e2x)), det = _mm_add_ps(_mm_add_ps(_mm_mul_ps(e1x, px), _mm_mul_ps(e1y, py)), _mm_mul_ps(e1z, pz)), id = _mm_div_ps(_mm_set1_ps(1), det);
            const __m128 sx = _mm_sub_ps(ox, _mm_load_ps(q.v[0])), sy = _mm_sub_ps(oy, _mm_load_ps(q.v[1])), sz = _mm_sub_ps(oz, _mm_load_ps(q.v[2])), u = _mm_mul_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(sx, px), _mm_mul_ps(sy, py)), _mm_mul_ps(sz, pz)), id);
            const __m128 qx = _mm_sub_ps(_mm_mul_ps(sy, e1z), _mm_mul_ps(sz, e1y)), qy = _mm_sub_ps(_mm_mul_ps(sz, e1x), _mm_mul_ps(sx, e1z)), qz = _mm_sub_ps(_mm_mul_ps(sx, e1y), _mm_mul_ps(sy, e1x)), v = _mm_mul_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(dx, qx), _mm_mul_ps(dy, qy)), _mm_mul_ps(dz, qz)), id), t = _mm_mul_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(e2x, qx), _mm_mul_ps(e2y, qy)), _mm_mul_ps(e2z, qz)), id);
            const __m128 lo = _mm_set1_ps(-1e-5f), hi = _mm_set1_ps(1.00001f); hit = _mm_movemask_ps(_mm_and_ps(_mm_and_ps(_mm_cmpge_ps(u, lo), _mm_cmpge_ps(v, lo)), _mm_and_ps(_mm_cmple_ps(_mm_add_ps(u, v), hi), _mm_and_ps(_mm_cmpgt_ps(t, t0), _mm_cmplt_ps(t, _mm_set1_ps(far)))))); if (!hit) continue; _mm_store_ps(T, t); _mm_store_ps(U, u); _mm_store_ps(W, v);
#else
            for (int i = 0; i < 4; ++i) { const V3 e1{q.e1[0][i], q.e1[1][i], q.e1[2][i]}, e2{q.e2[0][i], q.e2[1][i], q.e2[2][i]}, p = cross(r.d, e2), s = r.o - V3{q.v[0][i], q.v[1][i], q.v[2][i]}, w = cross(s, e1); const float id = 1 / dot(e1, p); U[i] = dot(s, p) * id; W[i] = dot(r.d, w) * id; T[i] = dot(e2, w) * id; if (U[i] >= -1e-5f && W[i] >= -1e-5f && U[i] + W[i] <= 1.00001f && T[i] > r.tmin && T[i] < far) hit |= 1 << i; }
            if (!hit) continue;
#endif
            for (int i = 0; i < 4; ++i) if (hit >> i & 1 && (i == 0 || q.id[i] != q.id[i - 1])) if (T[i] < far && f(q.id[i], T[i], U[i], W[i])) return;
        }
    }
    Hit first(const Ray& r) const { Hit h; float far = r.tmax; walk(r, far, [&](uint32_t id, float t, float u, float v) { h = {t, u, v, id}; far = t; return false; }); return h; }
};

// ------------------------------------------------------------------ numbers that cover a square evenly (Owen scrambled Sobol, Burley 2020)
uint32_t rev(uint32_t x) { x = (x >> 16) | (x << 16); x = ((x & 0x00ff00ffu) << 8) | ((x & 0xff00ff00u) >> 8); x = ((x & 0x0f0f0f0fu) << 4) | ((x & 0xf0f0f0f0u) >> 4); x = ((x & 0x33333333u) << 2) | ((x & 0xccccccccu) >> 2); return ((x & 0x55555555u) << 1) | ((x & 0xaaaaaaaau) >> 1); }
uint32_t owen(uint32_t x, uint32_t s) { x = rev(x); x ^= x * 0x3d20adeau; x += s; x *= (s >> 16) | 1u; x ^= x * 0x05526c56u; x ^= x * 0x53a22864u; return rev(x); }
uint32_t mix32(uint32_t a, uint32_t b) { uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu; h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ (h >> 15); }
struct Dice {
    uint32_t px, i, dim = 0; uint64_t s;
    Dice(uint32_t pixel, uint32_t index) : px(pixel), i(index), s((uint64_t(mix32(pixel, index)) << 32) | mix32(index ^ 0x5bd1e995u, pixel)) {}
    float one() { s = s * 6364136223846793005ull + 1442695040888963407ull; const uint32_t x = uint32_t(((s >> 18u) ^ s) >> 27u), r = uint32_t(s >> 59u); return float(((x >> r) | (x << ((32 - r) & 31))) >> 8) * 5.9604645e-8f; }
    void two(float& a, float& b) {
        if (dim >= 10) { a = one(); b = one(); return; }
        const uint32_t h = mix32(px, 0x1000u + dim++), k = owen(i, h); uint32_t x = rev(k), y = 0; for (uint32_t v = 1u << 31, q = k; q; q >>= 1, v ^= v >> 1) if (q & 1) y ^= v;
        a = float(owen(x, mix32(h, 1)) >> 8) * 5.9604645e-8f; b = float(owen(y, mix32(h, 2)) >> 8) * 5.9604645e-8f;
    }
};

struct Pattern { const DetailTexture* t = nullptr; float tile = 1; int turns = 0, kind = 0; };
struct Mat { Look look; Pattern pat; V3 emit; bool see = false, solid = false; int kind = 0; V3 tint; float haze = 0; };
struct Place { int mat = 0; float sec[4] = {}; V3 r[3]; uint8_t what = 0; };      // what: 1 a wheel, 2 glass at the back, 4 cabin side only      // r: rows of the turn from the part's own space

}  // namespace

struct Tracer::Impl {
    Tree tree; std::vector<V3> P, N, O; std::vector<uint32_t> I; std::vector<uint16_t> at; std::vector<Place> place; std::vector<Mat> mat; double secs = 0; std::vector<std::string> name; std::vector<std::array<uint8_t, 4>> L; std::vector<Wipe> wipes; LifeAmount life; bool lived = false;
    TraceSky sky; std::vector<float> cdfRow, cdf; int cw = 0, ch = 0; double skySum = 0; float skyFlat[3] = {}, sunFlat[3] = {}; float decode[256] = {}; bool sun = false; V3 sunDir, sunL; float sunCos = 1;
    int w = 0, h = 0, n = 0; TraceView view; std::vector<float> sum, sq, alb, nor; V3 eye, ax, ay, az; float tanY = 1, focus = 1;
    int cores(int t) const { return t > 0 ? t : std::max(1, int(std::thread::hardware_concurrency())); }

    // ---- sky
    V3 texel(int x, int y) const { x %= sky.w; if (x < 0) x += sky.w; y = std::max(0, std::min(sky.h - 1, y)); const size_t i = (size_t(y) * size_t(sky.w) + size_t(x)) * 3; if (!sky.light.empty()) return {sky.light[i], sky.light[i + 1], sky.light[i + 2]}; return {decode[sky.px[i]], decode[sky.px[i + 1]], decode[sky.px[i + 2]]}; }
    V3 seen(V3 d) const { if (!sky.w) return {0, 0, 0}; const float u = sky.turn + (sky.flip ? 1.f : -1.f) * std::atan2(d.x, d.z) * .15915494f, v = std::acos(std::max(-1.f, std::min(1.f, d.y))) * .31830989f, x = (u - std::floor(u)) * float(sky.w) - .5f, y = v * float(sky.h) - .5f; const int i = int(std::floor(x)), j = int(std::floor(y)); const float a = x - float(i), b = y - float(j); const V3 c = (texel(i, j) * (1 - a) + texel(i + 1, j) * a) * (1 - b) + (texel(i, j + 1) * (1 - a) + texel(i + 1, j + 1) * a) * b; return {c.x * sky.gain[0], c.y * sky.gain[1], c.z * sky.gain[2]}; }
    V3 centre() const { return {0, sky.eye, 0}; }
    // from p along d to the dome: what the camera saw in that direction. far: distance
    V3 onDome(V3 p, V3 d, float& far) const { const V3 o = p - centre(); const float R = std::max(sky.dome, std::sqrt(dot(o, o)) + 2.f), b = dot(o, d); far = std::sqrt(std::max(b * b - dot(o, o) + R * R, 0.f)) - b; return unit(o + d * far); }
    float pdfDir(V3 D) const {      // of the table, per solid angle about the middle of the dome
        if (cdf.empty() || D.y <= 0) return 0; const float u = sky.turn + (sky.flip ? 1.f : -1.f) * std::atan2(D.x, D.z) * .15915494f; const int x = std::min(cw - 1, int((u - std::floor(u)) * float(cw))), y = std::min(ch - 1, int(std::acos(std::min(1.f, D.y)) * .31830989f * float(ch)));
        const float row = cdfRow[size_t(y) + 1] - cdfRow[size_t(y)], col = cdf[size_t(y) * size_t(cw + 1) + size_t(x) + 1] - cdf[size_t(y) * size_t(cw + 1) + size_t(x)]; return row * col * float(cw) * float(ch) / (19.7392088f * std::max(1e-4f, std::sqrt(std::max(0.f, 1 - D.y * D.y)))); }
    float pdfFrom(V3 p, V3 d) const { float far; const V3 D = onDome(p, d, far); const float R = std::max(sky.dome, len(p - centre()) + 2.f); return pdfDir(D) * far * far / (R * R * std::max(.05f, dot(D, d))); }
    V3 sampleSky(V3 p, float a, float b, V3& L, float& pdf) const {
        const int y = int(std::upper_bound(cdfRow.begin(), cdfRow.end(), a) - cdfRow.begin()) - 1, yy = std::max(0, std::min(ch - 1, y)); const float* row = &cdf[size_t(yy) * size_t(cw + 1)]; const int x = std::max(0, std::min(cw - 1, int(std::upper_bound(row, row + cw + 1, b) - row) - 1));
        const float fy = (a - cdfRow[size_t(yy)]) / std::max(1e-12f, cdfRow[size_t(yy) + 1] - cdfRow[size_t(yy)]), fx = (b - row[x]) / std::max(1e-12f, row[x + 1] - row[x]), th = (float(yy) + fy) / float(ch) * kPi, ph = ((float(x) + fx) / float(cw) - sky.turn) * (sky.flip ? 1.f : -1.f) * 6.2831853f, s = std::sin(th);
        const V3 D{s * std::sin(ph), std::cos(th), s * std::cos(ph)}; const float R = std::max(sky.dome, len(p - centre()) + 2.f); const V3 q = centre() + D * R - p; const V3 d = unit(q); pdf = pdfDir(D) * dot(q, q) / (R * R * std::max(.05f, dot(D, d))); L = seen(D); return d;
    }
    void table() {      // where the light of the upper half comes from
        cdf.clear(); cdfRow.clear(); skySum = 0; for (float& k : skyFlat) k = 0; if (!sky.w) return; for (int i = 0; i < 256; ++i) { const float c = float(i) / 255.f, q = c * c; decode[i] = q / (1.004f - q); }
        cw = std::min(1024, sky.w); ch = cw / 2; cdf.assign(size_t(ch) * size_t(cw + 1), 0); cdfRow.assign(size_t(ch) + 1, 0); std::vector<float> row(static_cast<size_t>(ch)); std::vector<V3> flat(static_cast<size_t>(ch)); const int sx = std::max(1, sky.w / cw), sy = std::max(1, sky.h / ch);
        parallel(ch, cores(0), [&](int y) { const float th = (float(y) + .5f) / float(ch) * kPi, s = std::sin(th), c = std::cos(th); float* q = &cdf[size_t(y) * size_t(cw + 1)]; if (c > 0) for (int x = 0; x < cw; ++x) { V3 m{0, 0, 0}; for (int j = 0; j < sy; ++j) for (int i = 0; i < sx; ++i) m = m + texel(x * sx + i, y * sy + j); m = m * (1.f / float(sx * sy)); m = {m.x * sky.gain[0], m.y * sky.gain[1], m.z * sky.gain[2]}; q[x + 1] = q[x] + (lum(m) + 1e-4f) * s; flat[size_t(y)] = flat[size_t(y)] + m * (s * c * (kPi / float(ch)) * (2 * kPi / float(cw))); } row[size_t(y)] = q[cw]; for (int x = 1; x <= cw; ++x) q[x] = q[cw] > 0 ? q[x] / q[cw] : float(x) / float(cw); });
        double t = 0; for (int y = 0; y < ch; ++y) { t += row[size_t(y)]; cdfRow[size_t(y) + 1] = float(t); skyFlat[0] += flat[size_t(y)].x; skyFlat[1] += flat[size_t(y)].y; skyFlat[2] += flat[size_t(y)].z; } for (float& k : cdfRow) k = float(k / std::max(t, 1e-20)); skySum = t;
        sunDir = unit({sky.sun[0], sky.sun[1], sky.sun[2]}); sun = sky.sunLight[0] + sky.sunLight[1] + sky.sunLight[2] > 0; sunCos = std::cos(sky.sunSize); const float s2 = kPi * std::sin(sky.sunSize) * std::sin(sky.sunSize); sunL = {sky.sunLight[0] / s2, sky.sunLight[1] / s2, sky.sunLight[2] / s2}; sunFlat[0] = sky.sunLight[0] * std::max(0.f, sunDir.y); sunFlat[1] = sky.sunLight[1] * std::max(0.f, sunDir.y); sunFlat[2] = sky.sunLight[2] * std::max(0.f, sunDir.y);
    }
    V3 floorColour(V3 p) const {
        V3 c; if (sky.floor[0] >= 0) c = {sky.floor[0], sky.floor[1], sky.floor[2]}; else { const V3 L = seen(unit(p - centre())); c = {L.x * kPi / std::max(1e-4f, skyFlat[0] + sunFlat[0]), L.y * kPi / std::max(1e-4f, skyFlat[1] + sunFlat[1]), L.z * kPi / std::max(1e-4f, skyFlat[2] + sunFlat[2])}; }
        if (sky.grit) { const int S = sky.gritSize; const float fade = std::max(0.f, 1 - len(p) / 9.f); if (fade > 0) { const float u = p.x / sky.gritMetres * float(S), v = p.z / sky.gritMetres * float(S); const int i = int(std::floor(u)), j = int(std::floor(v)); const float a = u - float(i), b = v - float(j); auto g = [&](int x, int y) { x = ((x % S) + S) % S; y = ((y % S) + S) % S; const uint8_t* q = &(*sky.grit)[(size_t(y) * size_t(S) + size_t(x)) * 3]; return V3{float(q[0]), float(q[1]), float(q[2])} * (1 / 128.f); }; const V3 t = (g(i, j) * (1 - a) + g(i + 1, j) * a) * (1 - b) + (g(i, j + 1) * (1 - a) + g(i + 1, j + 1) * a) * b; c = {c.x * (1 + (t.x - 1) * fade), c.y * (1 + (t.y - 1) * fade), c.z * (1 + (t.z - 1) * fade)}; } }
        return {std::min(.85f, c.x), std::min(.85f, c.y), std::min(.85f, c.z)};
    }

    // ---- surfaces
    struct Spot { V3 p, g, n, o, on, rise; const Mat* m; const Place* pl; bool back; float u[4]; };
    void spot(const Tree::Ray& r, const Tree::Hit& h, Spot& s) const {
        const uint32_t *q = &I[size_t(h.id) * 3], a = q[0], b = q[1], c = q[2]; const float w0 = 1 - h.u - h.v; s.p = P[a] * w0 + P[b] * h.u + P[c] * h.v; s.g = unit(cross(P[b] - P[a], P[c] - P[a])); s.n = unit(N[a] * w0 + N[b] * h.u + N[c] * h.v); s.o = O[a] * w0 + O[b] * h.u + O[c] * h.v; s.pl = &place[at[h.id]]; s.m = &mat[size_t(s.pl->mat)];
        if (dot(s.g, s.n) < 0) s.g = s.g * -1.f; s.back = dot(s.g, r.d) > 0; const Place& k = *s.pl; s.on = {k.r[0].x * s.n.x + k.r[1].x * s.n.y + k.r[2].x * s.n.z, k.r[0].y * s.n.x + k.r[1].y * s.n.y + k.r[2].y * s.n.z, k.r[0].z * s.n.x + k.r[1].z * s.n.y + k.r[2].z * s.n.z};
        // the rounded skin the triangle stands for lies a hair above it (Hanika, "Hacking the shadow terminator"): light is asked for from there, or low sun draws the triangles' own shadows on a smooth panel
        s.rise = {0, 0, 0}; if (!s.back) { const uint32_t k3[3] = {a, b, c}; const float w3[3] = {w0, h.u, h.v}; for (int j = 0; j < 3; ++j) { const V3 m = N[k3[j]]; if (dot(m, s.n) < .5f) { s.rise = {0, 0, 0}; break; } const float d = dot(s.p - P[k3[j]], m); if (d < 0) s.rise = s.rise - m * (d * w3[j]); } const float l = std::sqrt(dot(s.rise, s.rise)); if (l > .0012f) s.rise = s.rise * (.0012f / l); }
        if (s.back) { s.g = s.g * -1.f; s.n = s.n * -1.f; }
        if (lived) { const float k4[4] = {life.dust, life.road, life.swirl, life.chip}; for (int j = 0; j < 4; ++j) s.u[j] = (float(L[a][size_t(j)]) * w0 + float(L[b][size_t(j)]) * h.u + float(L[c][size_t(j)]) * h.v) * k4[j] * (1 / 255.f); }
    }
    static V3 turn(const Place& p, V3 v) { return {dot(p.r[0], v), dot(p.r[1], v), dot(p.r[2], v)}; }
    static void bilinear(const uint8_t* px, int S, float u, float v, float* c) { u = (u - std::floor(u)) * float(S) - .5f; v = (v - std::floor(v)) * float(S) - .5f; const int i = int(std::floor(u)), j = int(std::floor(v)); const float a = u - float(i), b = v - float(j); auto g = [&](int x, int y) { return px + (size_t(((y % S) + S) % S) * size_t(S) + size_t(((x % S) + S) % S)) * 4; }; const uint8_t *p = g(i, j), *q = g(i + 1, j), *r = g(i, j + 1), *t = g(i + 1, j + 1); for (int k = 0; k < 4; ++k) c[k] = ((float(p[k]) * (1 - a) + float(q[k]) * a) * (1 - b) + (float(r[k]) * (1 - a) + float(t[k]) * a) * b) * (1 / 255.f); }
    // the pattern a material wears, then its layers in world space
    Layers dress(const Spot& s, V3 wo) const {
        const Mat& m = *s.m; Look k = m.look; V3 T{1, 0, 0}, B{0, 1, 0}; V3 n = s.n; float occ = 1; V3 on = s.on;
        if (m.pat.kind) {
            float u, v; Frame f = detailFrame(m.pat.kind, m.pat.turns, m.pat.tile, s.pl->sec, s.o, on, u, v); T = turn(*s.pl, f.t); B = turn(*s.pl, f.b);
            if (m.pat.t && m.pat.t->size) { float c[4]; bilinear(m.pat.t->px.data(), m.pat.t->size, u, v, c); const float x = c[0] * 2 - 1, y = c[1] * 2 - 1; n = unit(s.n * std::sqrt(std::max(.05f, 1 - x * x - y * y)) + T * x + B * y); k.rough *= c[2]; occ = c[3];
                if (m.pat.t->toneSize) { bilinear(m.pat.t->tone.data(), m.pat.t->toneSize, u, v, c); k.base = {k.base.x * 2 * c[0] * c[0], k.base.y * 2 * c[1] * c[1], k.base.z * 2 * c[2] * c[2]}; } }
            patternLook(m.pat.kind, u, v, s.o, s.pl->sec, k, T, B);
        }
        k.base = k.base * (.4f + .6f * occ);
        if (dot(n, wo) < .02f) n = unit(n + wo * (.02f - dot(n, wo)));
        if (!lived) return layers(k, m.kind, n, s.n, T, wo, s.o, on);
        V3 tilt{0, 0, 0}; lifeLook(s.u, s.o, on, k.coat > .5f, (s.pl->what & 1) != 0, k, tilt); Layers l = layers(k, m.kind, n, s.n, T, wo, s.o, on); if (dot(tilt, tilt) > 0) { const V3 q = turn(*s.pl, tilt); l.nc = unit(l.nc + q - s.n * dot(q, s.n)); if (dot(l.nc, wo) < .01f) l.nc = s.n; } return l;
    }

    // light from a point to the light, dimmed by the panes between
    V3 open(V3 p, V3 d, float far) const { V3 t{1, 1, 1}; bool shut = false; Tree::Ray r{p, d, 4e-5f, far}; float lim = far; tree.walk(r, lim, [&](uint32_t id, float, float u, float v) { const Mat& m = mat[size_t(place[at[id]].mat)]; if (!m.see) { shut = true; return true; } const uint32_t* q = &I[size_t(id) * 3]; const float c = std::fabs(dot(unit(N[q[0]] * (1 - u - v) + N[q[1]] * u + N[q[2]] * v), d)); const V3 k = m.solid ? m.tint * .92f : throughPane(m.tint, c); t = {t.x * k.x, t.y * k.y, t.z * k.z}; return lum(t) < 1e-3f; }); return shut ? V3{0, 0, 0} : t; }
    V3 direct(const Layers& l, V3 p, V3 wo, Dice& dice, float a, float b, float c, float e) const {
        V3 sumL{0, 0, 0};
        if (!cdf.empty()) { V3 L; float pdf; const V3 wi = sampleSky(p, a, b, L, pdf); if (pdf > 0 && dot(wi, l.g) > 0) { const V3 f = value(l, wo, wi); if (lum(f) > 0) { const float q = density(l, wo, wi), w8 = pdf * pdf / (pdf * pdf + q * q); const V3 o = open(p, wi, 1e4f); sumL = sumL + mul(mul(f, L), o) * (w8 / pdf); } } }
        if (sun) { const float ct = 1 - c * (1 - sunCos), st = std::sqrt(std::max(0.f, 1 - ct * ct)), ph = 6.2831853f * e; V3 x, y; basis(sunDir, x, y); const V3 wi = unit(x * (st * std::cos(ph)) + y * (st * std::sin(ph)) + sunDir * ct); if (dot(wi, l.g) > 0) { const V3 f = value(l, wo, wi); if (lum(f) > 0) { const float pdf = 1 / (6.2831853f * (1 - sunCos)), q = density(l, wo, wi), w8 = pdf * pdf / (pdf * pdf + q * q); const V3 o = open(p, wi, 1e4f); sumL = sumL + mul(mul(f, sunL), o) * (w8 / pdf); } } }
        (void)dice; return sumL;
    }
    V3 path(Tree::Ray r, Dice& dice, V3& outA, V3& outN, int depth) const {
        V3 L{0, 0, 0}, th{1, 1, 1}; float pdf = 0; bool mirror = true, noted = false; int panes = 0; V3 from = r.o;
        for (int b = 0; b < depth; ++b) {
            Tree::Hit h = tree.first(r); float floorT = kInf; if (sky.ground && r.d.y < -1e-6f) { const float t = -r.o.y / r.d.y; if (t > r.tmin && t < h.t) { const V3 q = r.o + r.d * t; if (q.x * q.x + q.z * q.z < sky.dome * sky.dome || sky.floor[0] >= 0) floorT = t; } }
            if (h.id == 0xffffffffu && floorT == kInf) {
                float far; const V3 D = onDome(r.o, r.d, far); V3 S = seen(D); float q = mirror || cdf.empty() ? 0 : pdfFrom(from, r.d); const float w8 = mirror || r.d.y <= 0 ? 1 : pdf * pdf / (pdf * pdf + q * q); V3 e = S * w8;
                if (sun && dot(r.d, sunDir) > sunCos) { q = 1 / (6.2831853f * (1 - sunCos)); e = e + sunL * (mirror ? 1 : pdf * pdf / (pdf * pdf + q * q)); }
                e = mul(th, e); if (b > 0) { const float cap = b == 1 && mirror ? 24.f : 5.f, l = lum(e); if (l > cap) e = e * (cap / l); } L = L + e; if (!noted) { outA = {1, 1, 1}; outN = {0, 0, 0}; } break;
            }
            float u, v; Layers l; V3 p, g, gate, rise{0, 0, 0}; const V3 wo = r.d * -1.f;
            if (floorT < h.t) {
                p = r.o + r.d * floorT; g = gate = {0, 1, 0}; Look k; k.base = floorColour(p); k.rough = sky.floorRough; k.spec = .04f * sky.floorGloss; k.edge = sky.floorEdge; l = layers(k, 0, g, g, {1, 0, 0}, wo, p, g);
                if (sky.floor[0] < 0) { const float f = std::sqrt(p.x * p.x + p.z * p.z) / sky.dome, m = std::max(0.f, std::min(1.f, (f - .55f) / .42f)), a = m * m * (3 - 2 * m); if (a > 0) { L = L + mul(th, seen(unit(p - centre()))) * a; th = th * (1 - a); if (a > .995f) { if (!noted) { outA = {1, 1, 1}; outN = {0, 0, 0}; } break; } } }      // far out the ground is the photograph itself
            } else {
                Spot s; spot(r, h, s); const Mat& m = *s.m; p = s.p; g = gate = s.g; if (dot(s.rise, s.rise) > 1e-14f) { rise = s.rise; gate = s.n; }
                if (m.emit.x + m.emit.y + m.emit.z > 0) { V3 e = mul(th, m.emit); if (b > 1 && !mirror) { const float q = lum(e); if (q > 6) e = e * (6 / q); } L = L + e; }
                const bool filmed = lived && m.see && dice.one() < (m.solid ? (s.back ? 0.f : .5f) : 1.f) * lifePane(s.u[0] + .7f * s.u[1], wipes, s.o, (s.pl->what & 2) != 0);
                if (m.see && !filmed) {
                    dice.two(u, v); V3 n = s.n; if (dot(n, wo) < .01f) n = g; const float c = std::max(.01f, dot(n, wo));
                    if (!m.solid) {      // a pane: both faces mirror, the rest goes straight on
                        const float F = fresnelGlass(c, 1.5f), R = 2 * F / (1 + F), q = std::min(.85f, std::max(b == 0 ? .30f : .12f, R));
                        if (u < q) { th = th * (R / q); r.d = unit(n * (2 * c) - wo); if (dot(r.d, g) < 1e-3f) r.d = unit(r.d + g * (1e-3f - dot(r.d, g))); r.o = p; } else { th = mul(th, throughPane(m.tint, c)) * ((1 - R) / (1 - q)); if (m.haze > 0 && v < m.haze) { V3 x, y; basis(r.d, x, y); const float k = 6.2831853f * dice.one(), a = .25f * std::sqrt(dice.one()); r.d = unit(r.d + x * (a * std::cos(k)) + y * (a * std::sin(k))); } r.o = p; if (++panes < 14) --b; }
                        r.tmin = 4e-5f; r.tmax = kInf; continue;
                    }
                    const bool in = s.back; const float eta = in ? 1.49f : 1 / 1.49f; float F = 1; const float k = 1 - eta * eta * (1 - c * c); if (k > 0) F = fresnelGlass(in ? std::sqrt(k) : c, 1.49f); const float q = k <= 0 ? 1 : std::min(.9f, std::max(.1f, F));
                    if (in) th = mul(th, V3{std::pow(m.tint.x, h.t * 40), std::pow(m.tint.y, h.t * 40), std::pow(m.tint.z, h.t * 40)});
                    if (u < q) { th = th * (F / q); r.d = unit(n * (2 * c) - wo); } else { th = th * ((1 - F) / (1 - q)); r.d = unit(r.d * eta + n * (eta * c - std::sqrt(k))); }
                    r.o = p; r.tmin = 3e-5f; r.tmax = kInf; if (++panes < 14) --b; if (++panes > 40) break; continue;
                }
                if (filmed) { Look k; k.base = V3{.30f, .27f, .22f} * (.8f + .4f * lifeGrit(s.o * 190.f)); k.rough = .95f; k.spec = .01f; k.edge = .2f; l = layers(k, 0, s.n, s.n, {1, 0, 0}, wo, s.o, s.on); } else l = dress(s, wo);
            }
            if (!noted) { noted = true; outA = l.albedo; outN = l.n; }
            l.g = gate; float a1, a2, a3, a4; dice.two(a1, a2); dice.two(a3, a4); const V3 q = p + g * 2e-5f + rise; V3 e = mul(th, direct(l, q, wo, dice, a1, a2, a3, a4)); if (b > 0) { const float k = lum(e); if (k > 5) e = e * (5 / k); } L = L + e;
            dice.two(u, v); const V3 wi = sample(l, wo, u, v, dice.one()); if (dot(wi, g) <= 0) break; pdf = density(l, wo, wi); if (!(pdf > 1e-7f)) break; const V3 f = value(l, wo, wi); th = mul(th, f * (1 / pdf)); mirror = false; from = q;
            if (b > 1) { const float k = std::min(.95f, std::max(th.x, std::max(th.y, th.z))); if (dice.one() >= k) break; th = th * (1 / k); }
            if (!(lum(th) > 1e-5f)) break; r = {q, wi, 2e-5f, kInf};
        }
        return L;
    }
};

Tracer::Tracer() : d(new Impl) {}
Tracer::~Tracer() = default;
int Tracer::samples() const { return d->n; }
size_t Tracer::triangles() const { return d->I.size() / 3; }
double Tracer::buildSeconds() const { return d->secs; }
void Tracer::setSky(TraceSky s) { d->sky = std::move(s); d->table(); d->n = 0; }

static void about(const float* axis, float a, const float* piv, float* M) { V3 x = unit({axis[0], axis[1], axis[2]}); const float cs = std::cos(a), s = std::sin(a), t = 1 - cs; const float R[9] = {t * x.x * x.x + cs, t * x.x * x.y - s * x.z, t * x.x * x.z + s * x.y, t * x.x * x.y + s * x.z, t * x.y * x.y + cs, t * x.y * x.z - s * x.x, t * x.x * x.z - s * x.y, t * x.y * x.z + s * x.x, t * x.z * x.z + cs}; std::memcpy(M, R, sizeof R); for (int k = 0; k < 3; ++k) M[9 + k] = piv[k] - (R[3 * k] * piv[0] + R[3 * k + 1] * piv[1] + R[3 * k + 2] * piv[2]); }
static void openTurn(const Part& p, const TracePose& pose, float* M) {      // where a door or lid stands: rotation by rows, then the shift
    const float I[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}; std::memcpy(M, I, sizeof I); const float t = p.kind == PK_DOOR ? pose.doors : p.kind == PK_HOOD ? pose.hood : p.kind == PK_TRUNK ? pose.trunk : 0;
    if (t > 0 && p.openAngle != 0) about(p.axis, p.openAngle * t * t * (3 - 2 * t), p.pivot, M);
}
void Tracer::setCar(const VehicleMesh& m, const TracePose& pose) {
    const auto t0 = std::chrono::steady_clock::now(); Impl& c = *d; c.P.clear(); c.N.clear(); c.O.clear(); c.I.clear(); c.at.clear(); c.place.clear(); c.mat.clear(); c.name.clear(); c.n = 0; c.L.clear(); c.wipes.clear(); c.life = pose.life; c.lived = pose.life.dust + pose.life.road + pose.life.swirl + pose.life.chip > 0; const CarLife life = c.lived ? carLife(m) : CarLife();
    for (const Material& q : m.materials) {
        Mat k; k.look = lookOf(q); k.kind = kindOf(q); k.pat.kind = detailKind(q); c.name.push_back(q.name); if (k.pat.kind) { k.pat.t = &detailTexture(k.pat.kind); k.pat.tile = detailTile(k.pat.kind); k.pat.turns = detailTurns(k.pat.kind); } else if ((k.pat.kind = extraPattern(q)) != 0) { k.pat.turns = 1; }
        const float e = lampLight(q, pose.lights, pose.brake, pose.reverse, pose.hazards) * pose.lamps; k.emit = V3{q.emissive[0], q.emissive[1], q.emissive[2]} * e; k.see = (q.flags & MF_TRANSPARENT) != 0; k.solid = k.see && solidGlass(q); if (k.see) { k.tint = paneTint(q); k.haze = paneHaze(q); if (k.solid) k.emit = {0, 0, 0}; }
        c.mat.push_back(k);
    }
    if (c.lived) c.wipes = life.wipes;
    auto add = [&](const Part& p, const float* M, const std::vector<uint8_t>* mark = nullptr, uint8_t what = 0) {      // M: rotation by rows, then the shift
        const uint32_t base = uint32_t(c.P.size()); const float det = M[0] * (M[4] * M[8] - M[5] * M[7]) - M[1] * (M[3] * M[8] - M[5] * M[6]) + M[2] * (M[3] * M[7] - M[4] * M[6]); (void)det; if (c.lived) for (size_t i = 0; i < p.verts.size(); ++i) c.L.push_back(mark && mark->size() >= 4 * p.verts.size() ? std::array<uint8_t, 4>{(*mark)[4 * i], (*mark)[4 * i + 1], (*mark)[4 * i + 2], (*mark)[4 * i + 3]} : std::array<uint8_t, 4>{0, 0, 0, 0});
        for (const Vertex& v : p.verts) { const V3 q{v.pos[0], v.pos[1], v.pos[2]}, k{v.nrm[0], v.nrm[1], v.nrm[2]}; c.O.push_back(q); c.P.push_back({M[0] * q.x + M[1] * q.y + M[2] * q.z + M[9], M[3] * q.x + M[4] * q.y + M[5] * q.z + M[10], M[6] * q.x + M[7] * q.y + M[8] * q.z + M[11]}); c.N.push_back({M[0] * k.x + M[1] * k.y + M[2] * k.z, M[3] * k.x + M[4] * k.y + M[5] * k.z, M[6] * k.x + M[7] * k.y + M[8] * k.z}); }
        for (const Submesh& s : p.submeshes) { Place q; q.mat = s.material; q.what = what; q.r[0] = {M[0], M[1], M[2]}; q.r[1] = {M[3], M[4], M[5]}; q.r[2] = {M[6], M[7], M[8]}; if (c.mat[size_t(s.material)].pat.turns) detailSection(p, s, q.sec); const uint16_t id = uint16_t(c.place.size()); c.place.push_back(q); for (uint32_t i = 0; i + 2 < s.indexCount; i += 3) { for (uint32_t k = 0; k < 3; ++k) c.I.push_back(base + p.indices[s.firstIndex + i + k]); c.at.push_back(id); } }
    };
    for (size_t i = 0; i < m.parts.size(); ++i) { const Part& p = m.parts[i]; float M[12]; openTurn(p, pose, M); add(p, M, c.lived ? &life.parts[i] : nullptr, p.kind == PK_TRUNK ? 2 : 0); }
    for (const WheelInstance& w : m.wheels) for (const Part& p : w.front || m.wheelRear.empty() ? m.wheel : m.wheelRear) {
        const float ay[3] = {0, 1, 0}, ax[3] = {1, 0, 0}, z[3] = {0, 0, 0}; float S[12], R[12], M[12]; about(ay, w.front ? pose.steer : 0, z, S); about(ax, p.kind == PK_WHEEL_ROT ? pose.spin : 0, z, R); const float f = w.leftSide ? -1.f : 1.f;
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { float s = 0; for (int k = 0; k < 3; ++k) s += S[3 * i + k] * (k == 0 ? f : 1.f) * R[3 * k + j]; M[3 * i + j] = s; } for (int k = 0; k < 3; ++k) M[9 + k] = w.pos[k]; const bool rear = !(w.front || m.wheelRear.empty()); const size_t no = size_t(&p - (rear ? m.wheelRear.data() : m.wheel.data())); add(p, M, c.lived ? &(rear ? life.wheelRear : life.wheel)[no] : nullptr, 1);
    }
    c.tree.build(c.P, c.I, c.cores(threads)); c.secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

void Tracer::begin(int w, int h, const TraceView& v) {
    Impl& c = *d; c.w = w; c.h = h; c.n = 0; c.view = v; const size_t n = size_t(w) * size_t(h); c.sum.assign(n * 3, 0); c.sq.assign(n, 0); c.alb.assign(n * 3, 0); c.nor.assign(n * 3, 0);
    c.eye = {v.eye[0], v.eye[1], v.eye[2]}; const V3 t{v.target[0], v.target[1], v.target[2]}; c.az = unit(t - c.eye); c.ax = unit(cross(c.az, {0, 1, 0})); c.ay = cross(c.ax, c.az); c.tanY = std::tan(v.fov * kPi / 360.f); c.focus = v.focus > 0 ? v.focus : len(t - c.eye);
}

bool Tracer::pass(const std::atomic<bool>* stop) {
    Impl& c = *d; if (!c.w) return false; const int rows = (c.h + 7) / 8; const uint32_t idx = uint32_t(c.n); std::atomic<bool> cut{false};
    parallel(rows, c.cores(threads), [&](int r) {
        if (stop && *stop) { cut = true; return; }
        for (int y = r * 8; y < std::min(c.h, r * 8 + 8); ++y) for (int x = 0; x < c.w; ++x) {
            Dice dice(mix32(uint32_t(x), uint32_t(y) + 77u), idx); float a, b, u, v; dice.two(a, b); dice.two(u, v);
            auto tent = [](float q) { return q < .5f ? std::sqrt(2 * q) - 1 : 1 - std::sqrt(2 - 2 * q); };      // the pixel is a soft spot, not a square
            const float sx = ((float(x) + .5f + .85f * tent(a)) / float(c.w) * 2 - 1 + c.view.shiftX) * c.tanY * float(c.w) / float(c.h), sy = (1 - (float(y) + .5f + .85f * tent(b)) / float(c.h) * 2 + c.view.shiftY) * c.tanY;
            V3 o = c.eye, dir = c.ax * sx + c.ay * sy + c.az; if (c.view.blur > 0) { const float rr = c.view.blur * std::sqrt(u), ph = 6.2831853f * v; const V3 q = o + dir * c.focus; o = o + c.ax * (rr * std::cos(ph)) + c.ay * (rr * std::sin(ph)); dir = q - o; } dir = unit(dir);
            V3 A{0, 0, 0}, N{0, 0, 0}; V3 L = c.path({o, dir, 1e-3f, kInf}, dice, A, N, depth); if (!(L.x >= 0 && L.y >= 0 && L.z >= 0) || !(lum(L) < 1e6f)) L = {0, 0, 0};
            const size_t i = size_t(y) * size_t(c.w) + size_t(x); c.sum[3 * i] += L.x; c.sum[3 * i + 1] += L.y; c.sum[3 * i + 2] += L.z; const float q = lum(L) / (1 + lum(L)); c.sq[i] += q * q; c.alb[3 * i] += A.x; c.alb[3 * i + 1] += A.y; c.alb[3 * i + 2] += A.z; c.nor[3 * i] += N.x; c.nor[3 * i + 1] += N.y; c.nor[3 * i + 2] += N.z;
        }
    });
    if (cut) return false; ++c.n; return true;
}

std::vector<float> Tracer::light() const { std::vector<float> o = d->sum; const float k = 1.f / float(std::max(1, d->n)); for (float& q : o) q *= k; return o; }

void Tracer::picture(std::vector<uint8_t>& rgba, float exposure, bool clean) const {
    const Impl& c = *d; const int W = c.w, H = c.h; const size_t n = size_t(W) * size_t(H); std::vector<float> L = light(); const float inv = 1.f / float(std::max(1, c.n)), ex = exposure * c.sky.exposure; const int T = c.cores(threads);
    if (clean) for (int round = 0; round < 2; ++round) {      // a lone dot far brighter than all around it is one lucky ray, not something to see
        const std::vector<float> R = L; parallel(H, T, [&](int y) { for (int x = 0; x < W; ++x) { float m1 = 0, m2 = 0; for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) { const int xx = x + i, yy = y + j; if ((!i && !j) || xx < 0 || yy < 0 || xx >= W || yy >= H) continue; const float* q = &R[(size_t(yy) * size_t(W) + size_t(xx)) * 3]; const float l = lum({q[0], q[1], q[2]}); if (l > m1) { m2 = m1; m1 = l; } else m2 = std::max(m2, l); }
            float* q = &L[(size_t(y) * size_t(W) + size_t(x)) * 3]; const float l = lum({q[0], q[1], q[2]}), top = (round ? 1.15f : 1.35f) * m2 + .02f / ex; if (l > top) for (int k = 0; k < 3; ++k) q[k] *= top / l; } });
    }
    if (clean && c.n > 1) {      // edge keeping wavelet filter (Dammertz 2010) on the light without the surface's own colour, steered by the noise that is left
        std::vector<float> A(n * 3), N(n * 3), var(n), cur(n * 3), nxt(n * 3), nv(n); auto idx = [&](int x, int y) { return size_t(y) * size_t(W) + size_t(x); };
        for (size_t i = 0; i < n; ++i) for (size_t k = 0; k < 3; ++k) { A[3 * i + k] = c.alb[3 * i + k] * inv; N[3 * i + k] = c.nor[3 * i + k] * inv; cur[3 * i + k] = std::log1p(L[3 * i + k] * ex * 4 / (A[3 * i + k] + .04f)); }
        parallel(H, T, [&](int y) { for (int x = 0; x < W; ++x) { float m = 0, s = 0, k = 0; for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) { const int xx = x + i, yy = y + j; if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue; const size_t q = idx(xx, yy); const float l = lum({cur[3 * q], cur[3 * q + 1], cur[3 * q + 2]}); m += l; s += l * l; k += 1; } m /= k; const float around = std::max(0.f, s / k - m * m); const size_t q = idx(x, y); const float l = L[3 * q] * .3f + L[3 * q + 1] * .6f + L[3 * q + 2] * .1f, z = l / (1 + l), own = std::max(0.f, c.sq[q] * inv - z * z) * inv; const float slope = (1 + l) * (1 + l) * ex * 4 / ((lum({A[3 * q], A[3 * q + 1], A[3 * q + 2]}) + .04f) * (1 + l * ex * 4 / (lum({A[3 * q], A[3 * q + 1], A[3 * q + 2]}) + .04f))); var[q] = std::min(around, own * slope * slope); } });
        const float K[3] = {.375f, .25f, .0625f};
        for (int pass = 0; pass < 4; ++pass) { const int st = 1 << pass; parallel(H, T, [&](int y) { for (int x = 0; x < W; ++x) { const size_t q = idx(x, y); float g = 0, gk = 0; for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) { const int xx = x + i, yy = y + j; if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue; const float w8 = (i ? 1.f : 2.f) * (j ? 1.f : 2.f); g += w8 * var[idx(xx, yy)]; gk += w8; } const float sd = std::sqrt(g / gk) * 1.6f + 1e-3f; const float l0 = lum({cur[3 * q], cur[3 * q + 1], cur[3 * q + 2]}); float s[3] = {}, k = 0, v = 0;
            for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) { const int xx = x + i * st, yy = y + j * st; if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue; const size_t p = idx(xx, yy); const float l = lum({cur[3 * p], cur[3 * p + 1], cur[3 * p + 2]}), na = N[3 * q] * N[3 * q] + N[3 * q + 1] * N[3 * q + 1] + N[3 * q + 2] * N[3 * q + 2], nb = N[3 * p] * N[3 * p] + N[3 * p + 1] * N[3 * p + 1] + N[3 * p + 2] * N[3 * p + 2], dn = na < .01f && nb < .01f ? 0.f : na < .01f || nb < .01f ? 1.f : 1 - (N[3 * q] * N[3 * p] + N[3 * q + 1] * N[3 * p + 1] + N[3 * q + 2] * N[3 * p + 2]) / std::sqrt(na * nb), da = std::fabs(A[3 * q] - A[3 * p]) + std::fabs(A[3 * q + 1] - A[3 * p + 1]) + std::fabs(A[3 * q + 2] - A[3 * p + 2]); const float w8 = K[std::abs(i)] * K[std::abs(j)] * std::exp(-std::fabs(l - l0) / sd - std::max(0.f, dn) * 180 - da * 14); for (size_t a = 0; a < 3; ++a) s[a] += w8 * cur[3 * p + a]; v += w8 * w8 * var[p]; k += w8; }
            for (size_t a = 0; a < 3; ++a) nxt[3 * q + a] = s[a] / k; nv[q] = v / (k * k); } }); cur.swap(nxt); var.swap(nv); }
        for (size_t i = 0; i < n; ++i) for (size_t k = 0; k < 3; ++k) L[3 * i + k] = std::expm1(cur[3 * i + k]) * (A[3 * i + k] + .04f) / (4 * ex);
    }
    // glare of a real lens: a little of what is very bright spreads over its surroundings, in three widths
    std::vector<float> glare(n * 3, 0);
    for (int lv = 0; lv < 3; ++lv) {
        const int f = 2 << lv, w = std::max(1, W / f), h = std::max(1, H / f); std::vector<float> a(size_t(w) * size_t(h) * 3, 0), b(a.size()); parallel(h, T, [&](int y) { for (int x = 0; x < w; ++x) { float s[3] = {}; int k = 0; for (int j = y * f; j < std::min(H, y * f + f); ++j) for (int i = x * f; i < std::min(W, x * f + f); ++i) { const float* p = &L[(size_t(j) * size_t(W) + size_t(i)) * 3]; for (int q = 0; q < 3; ++q) s[q] += std::min(p[q] * ex, 24.f); ++k; } for (int q = 0; q < 3; ++q) a[(size_t(y) * size_t(w) + size_t(x)) * 3 + size_t(q)] = std::max(0.f, s[q] / float(std::max(1, k)) - 1.1f); } });
        const float sg = float(W) / 1600.f * (lv == 0 ? 2.2f : lv == 1 ? 5.f : 12.f), sig = std::max(.8f, sg); const int R = int(sig * 2.6f) + 1; std::vector<float> g(size_t(R) + 1); float gs = 0; for (int i = 0; i <= R; ++i) { g[size_t(i)] = std::exp(-.5f * float(i * i) / (sig * sig)); gs += g[size_t(i)] * (i ? 2 : 1); } for (float& q : g) q /= gs;
        for (int ps = 0; ps < 2; ++ps) { parallel(h, T, [&](int y) { for (int x = 0; x < w; ++x) for (int q = 0; q < 3; ++q) { float s = 0; for (int i = -R; i <= R; ++i) { const int xx = ps ? x : std::max(0, std::min(w - 1, x + i)), yy = ps ? std::max(0, std::min(h - 1, y + i)) : y; s += g[size_t(std::abs(i))] * a[(size_t(yy) * size_t(w) + size_t(xx)) * 3 + size_t(q)]; } b[(size_t(y) * size_t(w) + size_t(x)) * 3 + size_t(q)] = s; } }); a.swap(b); }
        const float amt = lv == 0 ? .050f : lv == 1 ? .030f : .020f; parallel(H, T, [&](int y) { for (int x = 0; x < W; ++x) { const float u = (float(x) + .5f) / float(f) - .5f, v = (float(y) + .5f) / float(f) - .5f; const int i = std::max(0, std::min(w - 1, int(std::floor(u)))), j = std::max(0, std::min(h - 1, int(std::floor(v)))), i1 = std::min(w - 1, i + 1), j1 = std::min(h - 1, j + 1); const float p = std::max(0.f, std::min(1.f, u - float(i))), q = std::max(0.f, std::min(1.f, v - float(j))); for (int k = 0; k < 3; ++k) { auto A = [&](int xx, int yy) { return a[(size_t(yy) * size_t(w) + size_t(xx)) * 3 + size_t(k)]; }; glare[(size_t(y) * size_t(W) + size_t(x)) * 3 + size_t(k)] += amt * ((A(i, j) * (1 - p) + A(i1, j) * p) * (1 - q) + (A(i, j1) * (1 - p) + A(i1, j1) * p) * q); } } });
    }
    rgba.resize(n * 4); parallel(H, T, [&](int y) { for (int x = 0; x < W; ++x) { const size_t i = size_t(y) * size_t(W) + size_t(x); const float qx = (float(x) + .5f) / float(W) - .5f, qy = (float(y) + .5f) / float(H) - .5f, vg = 1 - .28f * (qx * qx + qy * qy); V3 q = film(V3{L[3 * i] * ex + glare[3 * i], L[3 * i + 1] * ex + glare[3 * i + 1], L[3 * i + 2] * ex + glare[3 * i + 2]} * vg); const float dn = float(mix32(uint32_t(x), uint32_t(y)) & 255u) / 255.f - .5f; auto o = [&](float v) { return uint8_t(std::max(0.f, std::min(255.f, toScreen(v) * 255.f + .5f + .7f * dn))); }; rgba[4 * i] = o(q.x); rgba[4 * i + 1] = o(q.y); rgba[4 * i + 2] = o(q.z); rgba[4 * i + 3] = 255; } });
}

std::vector<uint8_t> Tracer::openness(const std::vector<float>& pos, const std::vector<float>& nrm, int rays, float reach, const std::atomic<bool>* stop) const {
    const Impl& c = *d; const int n = int(pos.size() / 3), B = 2048; std::vector<uint8_t> out(size_t(n) * 4);
    parallel((n + B - 1) / B, c.cores(threads), [&](int b) { if (stop && *stop) return; for (int i = b * B; i < std::min(n, b * B + B); ++i) {
        const V3 p{pos[size_t(3 * i)], pos[size_t(3 * i + 1)], pos[size_t(3 * i + 2)]}, g = unit({nrm[size_t(3 * i)], nrm[size_t(3 * i + 1)], nrm[size_t(3 * i + 2)]}); V3 x, y; basis(g, x, y); float sumO = 0; V3 way{0, 0, 0}; const uint32_t h = mix32(uint32_t(int(p.x * 4000)), mix32(uint32_t(int(p.y * 4000)), uint32_t(int(p.z * 4000))));
        for (int k = 0; k < rays; ++k) { const float a = (float(k) + float(h & 1023u) / 1023.f) / float(rays), ph = 6.2831853f * (float(k) * .61803399f + float(h >> 10 & 1023u) / 1023.f), r = std::sqrt(a); const V3 dir = unit(x * (r * std::cos(ph)) + y * (r * std::sin(ph)) + g * std::sqrt(std::max(0.f, 1 - a))); float o = 1; float lim = reach; if (c.sky.ground && dir.y < 0) lim = std::min(lim, std::max(.01f, -p.y / dir.y)); const float far = lim; float hitT = far; bool shut = false; c.tree.walk({p + g * 6e-4f, dir, 1e-5f, far}, lim, [&](uint32_t id, float t, float, float) { if (c.mat[size_t(c.place[c.at[id]].mat)].see) return false; shut = true; hitT = t; lim = t; return false; }); if (shut) o = std::min(1.f, hitT / reach) * .35f; sumO += o; way = way + dir * o; }
        const float l = len(way); way = l > 1e-5f ? way * (1 / l) : g; auto u8 = [](float v) { return uint8_t(std::max(0.f, std::min(255.f, v * 255.f + .5f))); }; uint8_t* q = &out[size_t(i) * 4]; q[0] = u8(sumO / float(rays)); q[1] = u8(way.x * .5f + .5f); q[2] = u8(way.y * .5f + .5f); q[3] = u8(way.z * .5f + .5f);
    } });
    return out;
}

CarOpenness carOpenness(const VehicleMesh& m, const TracePose& pose, int rays, int threads, const std::atomic<bool>* stop) {
    CarOpenness out; Tracer t; t.threads = threads; const Tracer& ct = t;
    auto bake = [&](const Part& p, const float* M, std::vector<uint8_t>& o) { if (stop && *stop) return;      // points that lie together and face the same way are asked once
        std::vector<float> P, N; std::vector<uint32_t> of(p.verts.size()); std::unordered_map<uint64_t, uint32_t> seen; seen.reserve(p.verts.size());
        for (size_t i = 0; i < p.verts.size(); ++i) { const Vertex& v = p.verts[i]; uint64_t k = 1469598103934665603ull; for (int c = 0; c < 3; ++c) k = (k ^ uint64_t(uint32_t(int(std::lround(v.pos[c] * 700))))) * 1099511628211ull; for (int c = 0; c < 3; ++c) k = (k ^ uint64_t(uint32_t(int(std::lround(v.nrm[c] * 4)) + 9))) * 1099511628211ull;
            auto f = seen.emplace(k, uint32_t(P.size() / 3)); of[i] = f.first->second; if (f.second) for (int c = 0; c < 3; ++c) P.push_back(M[3 * c] * v.pos[0] + M[3 * c + 1] * v.pos[1] + M[3 * c + 2] * v.pos[2] + M[9 + c]), N.push_back(M[3 * c] * v.nrm[0] + M[3 * c + 1] * v.nrm[1] + M[3 * c + 2] * v.nrm[2]); }
        const std::vector<uint8_t> q = ct.openness(P, N, rays, 3.f, stop); const size_t n = P.size() / 3; std::vector<float> a(n * 4), b, w; for (size_t i = 0; i < n * 4; ++i) a[i] = i % 4 ? float(q[i]) / 127.5f - 1 : float(q[i]) / 255;
        for (int round = 0; round < 3; ++round) {      // few rays leave a grain: neighbours that face the same way even it out
            b.assign(n * 4, 0); w.assign(n, 0); auto add = [&](uint32_t i, uint32_t j, float k) { for (size_t c = 0; c < 4; ++c) b[4 * i + c] += k * a[4 * j + c]; w[i] += k; }; for (uint32_t i = 0; i < n; ++i) add(i, i, 2);
            for (size_t i = 0; i + 2 < p.indices.size(); i += 3) for (size_t k = 0; k < 3; ++k) { const uint32_t x = of[p.indices[i + k]], y = of[p.indices[i + (k + 1) % 3]]; if (x == y || std::fabs(P[3 * x] - P[3 * y]) + std::fabs(P[3 * x + 1] - P[3 * y + 1]) + std::fabs(P[3 * x + 2] - P[3 * y + 2]) > .06f || N[3 * x] * N[3 * y] + N[3 * x + 1] * N[3 * y + 1] + N[3 * x + 2] * N[3 * y + 2] < .8f) continue; add(x, y, 1); add(y, x, 1); }
            for (size_t i = 0; i < n * 4; ++i) a[i] = b[i] / w[i / 4];
        }
        o.resize(p.verts.size() * 4); for (size_t i = 0; i < p.verts.size(); ++i) { const float* s = &a[4 * size_t(of[i])]; const float *d = s + 1; o[4 * i] = uint8_t(std::min(255.f, s[0] * 255 + .5f)); for (int c = 0; c < 3; ++c) o[4 * i + 1 + size_t(c)] = uint8_t(std::max(0.f, std::min(255.f, (M[c] * d[0] + M[3 + c] * d[1] + M[6 + c] * d[2]) * 127.5f + 128))); }
    };
    t.setCar(m, pose); for (const Part& p : m.parts) { float M[12]; openTurn(p, pose, M); out.parts.emplace_back(); bake(p, M, out.parts.back()); }
    for (int rear = 0; rear < 2; ++rear) { const std::vector<Part>& w = rear ? m.wheelRear : m.wheel; std::vector<std::vector<uint8_t>>& o = rear ? out.wheelRear : out.wheel; if (w.empty()) continue; VehicleMesh one; one.materials = m.materials; one.parts = w; for (Part& p : one.parts) p.kind = PK_STATIC; for (WheelInstance& i : one.wheels) i = WheelInstance{{0, 0, 0}, false, true};
        const float M[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 50, 0}; for (Part& p : one.parts) for (Vertex& v : p.verts) v.pos[1] += 50; t.setCar(one); for (const Part& p : w) { o.emplace_back(); bake(p, M, o.back()); } }      // high above the floor: a tyre that rolls carries no shadow of the road round with it
    return out;
}

// ------------------------------------------------------------------ places to stand
TraceSky roadSky(float turn) {
    TraceSky s; RoadScan r; if (!roadScan(r)) return s; s.w = r.w; s.h = r.h; s.px = std::move(r.px); s.flip = r.flip > .5f; s.turn = r.turn + (s.flip ? -turn : turn); s.eye = r.eye; s.dome = 14; const float a = turn * 6.2831853f; s.sun[0] = r.sun[0] * std::cos(a) + r.sun[2] * std::sin(a); s.sun[1] = r.sun[1]; s.sun[2] = r.sun[2] * std::cos(a) - r.sun[0] * std::sin(a);
    const float g[3] = {1.02f, 1, .94f}; for (int k = 0; k < 3; ++k) { s.gain[k] = g[k]; s.sunLight[k] = g[k] * 2 * r.sunLight[k]; } s.exposure = .84f; s.floorEdge = .12f; return s;
}
TraceSky studioSky(float warmth) {
    TraceSky s; s.w = 1024; s.h = 512; s.light.assign(size_t(s.w) * size_t(s.h) * 3, 0); s.dome = 9; s.eye = 0; s.floor[0] = s.floor[1] = .030f; s.floor[2] = .032f; s.floorRough = .22f; s.floorGloss = 1;
    auto band = [](float x, float a, float b, float w) { auto q = [](float t) { t = std::max(0.f, std::min(1.f, t)); return t * t * (3 - 2 * t); }; return q((x - a) / w + .5f) * q((b - x) / w + .5f); };
    for (int y = 0; y < s.h; ++y) for (int x = 0; x < s.w; ++x) {
        const float th = (float(y) + .5f) / float(s.h) * kPi, ph = -(float(x) + .5f) / float(s.w) * 2 * kPi; const V3 q{std::sin(th) * std::sin(ph), std::cos(th), std::sin(th) * std::cos(ph)}; float l = .012f + .02f * std::max(0.f, q.y);
        if (q.y > 0) { const float px = q.x / q.y * 4.2f, pz = q.z / q.y * 4.2f; l += 5.5f * band(px, -.75f, .75f, .25f) * band(pz, -4.6f, 4.6f, .7f) * (.65f + .35f * std::cos(pz * .5f)); l += 2.6f * band(std::fabs(px), 2.5f, 3.5f, .4f) * band(pz, -5.5f, 5.5f, .8f); }
        const float side = std::fabs(q.x) > 1e-4f ? q.y / std::fabs(q.x) * 5.f : 99, along = std::fabs(q.x) > 1e-4f ? q.z / std::fabs(q.x) * 5.f : 99; l += 1.5f * band(side, 1.2f, 2.6f, .5f) * band(along, -6.f, 6.f, 1.2f); const float front = std::fabs(q.z) > 1e-4f ? q.y / std::fabs(q.z) * 7.f : 99, across = std::fabs(q.z) > 1e-4f ? q.x / std::fabs(q.z) * 7.f : 99; l += .9f * band(front, .9f, 2.3f, .5f) * band(across, -2.6f, 2.6f, .8f);
        float* o = &s.light[(size_t(y) * size_t(s.w) + size_t(x)) * 3]; o[0] = l * (1 + .06f * warmth); o[1] = l; o[2] = l * (1.02f - .1f * warmth);
    }
    s.exposure = 1.1f; return s;
}
bool readHDR(const uint8_t* p, size_t n, TraceSky& s, std::string* err) {
    auto fail = [&](const char* w) { if (err) *err = w; return false; }; size_t i = 0; auto lineOf = [&] { std::string l; while (i < n && p[i] != '\n') l += char(p[i++]); ++i; return l; }; if (n < 16 || p[0] != '#' || p[1] != '?') return fail("not a Radiance picture"); for (std::string l = lineOf(); !l.empty() && i < n; l = lineOf()) {} int w = 0, h = 0; const std::string res = lineOf(); if (std::sscanf(res.c_str(), "-Y %d +X %d", &h, &w) != 2 || w < 8 || h < 4 || w > 32767 || h > 16384) return fail("size"); s.w = w; s.h = h; s.px.clear(); s.light.assign(size_t(w) * size_t(h) * 3, 0); std::vector<uint8_t> row(size_t(w) * 4);
    for (int y = 0; y < h; ++y) { if (i + 4 > n) return fail("short"); if (p[i] != 2 || p[i + 1] != 2 || ((p[i + 2] << 8) | p[i + 3]) != w) return fail("coding"); i += 4; for (int c = 0; c < 4; ++c) for (int x = 0; x < w;) { if (i >= n) return fail("short"); int k = p[i++]; if (k > 128) { k -= 128; if (i >= n || x + k > w) return fail("run"); const uint8_t v = p[i++]; while (k--) row[size_t(4 * x++ + c)] = v; } else { if (i + size_t(k) > n || x + k > w || !k) return fail("run"); while (k--) row[size_t(4 * x++ + c)] = p[i++]; } }
        for (int x = 0; x < w; ++x) { const uint8_t* q = &row[size_t(4 * x)]; const float f = q[3] ? std::ldexp(1.f, int(q[3]) - 136) : 0; float* o = &s.light[(size_t(y) * size_t(w) + size_t(x)) * 3]; o[0] = float(q[0]) * f; o[1] = float(q[1]) * f; o[2] = float(q[2]) * f; } }
    return true;
}

}  // namespace vg
