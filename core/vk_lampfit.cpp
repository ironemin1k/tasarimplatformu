#include <unordered_set>
#include <cstdlib>
#include <cstdio>
#include <chrono>
// vk_lampfit.cpp - fitting a far atölyesi lamp into a body (see vk_lampfit.h)
#include "vk_lampfit.h"
#include "../third_party/meshoptimizer/meshoptimizer.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <list>
#include <map>
#include <mutex>
#include <unordered_map>

namespace vg {
namespace {

// ------------------------------------------------------------------ 2D helpers
using DP = std::array<double, 2>;
template <class A, class B, class C> inline double orient(const A& a, const B& b, const C& c) {
    return (double(b[0]) - a[0]) * (double(c[1]) - a[1]) - (double(b[1]) - a[1]) * (double(c[0]) - a[0]);
}
inline double orient(const P2& a, const P2& b, const P2& c) { return orient<P2, P2, P2>(a, b, c); }
double areaOf(const std::vector<P2>& L) {
    double s = 0;
    for (size_t i = 0; i < L.size(); ++i) { const P2 &a = L[i], &b = L[(i + 1) % L.size()]; s += double(a[0]) * b[1] - double(b[0]) * a[1]; }
    return 0.5 * s;
}
bool inside(const std::vector<P2>& L, float x, float y) {
    bool in = false;
    for (size_t i = 0, j = L.size() - 1; i < L.size(); j = i++)
        if ((L[i][1] > y) != (L[j][1] > y) && x < (L[j][0] - L[i][0]) * (y - L[i][1]) / (L[j][1] - L[i][1]) + L[i][0]) in = !in;
    return in;
}
double ptSeg2(const P2& p, const P2& a, const P2& b) {
    double dx = double(b[0]) - a[0], dy = double(b[1]) - a[1], l2 = dx * dx + dy * dy;
    double t = l2 > 0 ? ((double(p[0]) - a[0]) * dx + (double(p[1]) - a[1]) * dy) / l2 : 0;
    t = std::max(0.0, std::min(1.0, t));
    double ex = a[0] + t * dx - p[0], ey = a[1] + t * dy - p[1];
    return ex * ex + ey * ey;
}
double segSeg2(const P2& a, const P2& b, const P2& c, const P2& d) {
    if ((orient(a, b, c) > 0) != (orient(a, b, d) > 0) && (orient(c, d, a) > 0) != (orient(c, d, b) > 0)) return 0;
    return std::min(std::min(ptSeg2(a, c, d), ptSeg2(b, c, d)), std::min(ptSeg2(c, a, b), ptSeg2(d, a, b)));
}

using Tri = std::array<int, 3>;

// edge flips towards Delaunay; edges with one triangle (the outline and the cut) stay. Lawson's algorithm: one edge
// table, a work list of edges to check, and the four outer edges of every flip go back on the list.
void delaunayFlips(const std::vector<P2>& P, std::vector<Tri>& out) {
    auto key = [](int a, int b) { return (uint64_t(uint32_t(std::min(a, b))) << 32) | uint32_t(std::max(a, b)); };
    std::unordered_map<uint64_t, std::array<int, 2>> E;
    E.reserve(out.size() * 2);
    for (int t = 0; t < int(out.size()); ++t) for (int e = 0; e < 3; ++e) {
        auto it = E.emplace(key(out[t][e], out[t][(e + 1) % 3]), std::array<int, 2>{t, -1});
        if (!it.second) it.first->second[1] = t;
    }
    std::vector<uint64_t> work;
    work.reserve(E.size());
    for (int t = 0; t < int(out.size()); ++t) for (int e = 0; e < 3; ++e) {   // in triangle order: deterministic
        uint64_t k = key(out[t][e], out[t][(e + 1) % 3]);
        auto it = E.find(k);
        if (it->second[1] >= 0 && it->second[0] == t) work.push_back(k);
    }
    std::reverse(work.begin(), work.end());
    auto has = [&](int t, int v) { return out[t][0] == v || out[t][1] == v || out[t][2] == v; };
    auto swapOwner = [&](int a, int b, int from, int to) {
        auto it = E.find(key(a, b));
        if (it == E.end()) return;
        if (it->second[0] == from) it->second[0] = to; else if (it->second[1] == from) it->second[1] = to;
    };
    size_t budget = out.size() * 40 + 64;
    while (!work.empty() && budget--) {
        uint64_t k = work.back(); work.pop_back();
        auto it = E.find(k);
        if (it == E.end()) continue;
        int t0 = it->second[0], t1 = it->second[1];
        if (t1 < 0) continue;
        int a = int(k >> 32), b = int(uint32_t(k)), c = -1, d = -1;
        if (!has(t0, a) || !has(t0, b) || !has(t1, a) || !has(t1, b)) continue;
        for (int v : out[t0]) if (v != a && v != b) c = v;
        for (int v : out[t1]) if (v != a && v != b) d = v;
        if (c < 0 || d < 0 || c == d) continue;
        {   // sin(alpha + beta) clearly above zero: the opposite angles sum to less than pi
            auto sc = [&](int o, double& sn, double& cs) {
                double ux = double(P[a][0]) - P[o][0], uy = double(P[a][1]) - P[o][1], vx = double(P[b][0]) - P[o][0], vy = double(P[b][1]) - P[o][1];
                double l = std::sqrt((ux * ux + uy * uy) * (vx * vx + vy * vy));
                if (l < 1e-300) return false;
                sn = std::fabs(ux * vy - uy * vx) / l; cs = (ux * vx + uy * vy) / l;
                return true;
            };
            double s1, c1, s2, c2;
            if (sc(c, s1, c1) && sc(d, s2, c2) && s1 * c2 + c1 * s2 > 1e-9) continue;
        }
        auto ang = [&](int o, int p, int q) {
            double ux = double(P[p][0]) - P[o][0], uy = double(P[p][1]) - P[o][1], vx = double(P[q][0]) - P[o][0], vy = double(P[q][1]) - P[o][1];
            return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy);
        };
        if (ang(c, a, b) + ang(d, a, b) <= 3.14159265358979 + 1e-6) continue;
        double o1 = orient(P[c], P[d], P[b]), o2 = orient(P[d], P[c], P[a]);
        if (o1 * o2 <= 0 || std::fabs(o1) < 1e-13 || std::fabs(o2) < 1e-13) continue;
        if (E.count(key(c, d))) continue;                // c-d is already an edge elsewhere: flipping would fold the sheet
        Tri n0{c, d, b}, n1{d, c, a};
        if (o1 < 0) { std::swap(n0[0], n0[1]); std::swap(n1[0], n1[1]); }
        out[t0] = n0; out[t1] = n1;
        E.erase(it);
        E[key(c, d)] = {t0, t1};
        // t0 now holds b-c (had it) and b-d (was t1's); t1 holds a-d (had it) and a-c (was t0's)
        swapOwner(b, d, t1, t0);
        swapOwner(a, c, t0, t1);
        for (uint64_t q : {key(a, c), key(c, b), key(b, d), key(d, a)}) work.push_back(q);
    }
}

// Triangulates an outer loop (CCW) with holes (CW), all given as indices into P: ear clipping over hole
// bridges, then edge flips towards Delaunay.
bool triangulate(const std::vector<P2>& P0, std::vector<int> poly, std::vector<std::vector<int>> holes, std::vector<Tri>& out) {
    // grilles are full of points in exact rows and columns; a shift far below a micron takes the ties away
    std::vector<DP> P(P0.size());
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < P0.size(); ++i) {
        for (int k = 0; k < 2; ++k) { h = (h ^ uint32_t(i * 2 + k)) * 16777619u; h ^= h >> 13; P[i][k] = double(P0[i][k]) + 4e-8 * (double(h & 0xFFFF) / 65535.0 - 0.5); }
    }
    auto maxX = [&](const std::vector<int>& h) { size_t b = 0; for (size_t i = 1; i < h.size(); ++i) if (P[h[i]][0] > P[h[b]][0]) b = i; return b; };
    std::sort(holes.begin(), holes.end(), [&](const std::vector<int>& a, const std::vector<int>& b) { return P[a[maxX(a)]][0] > P[b[maxX(b)]][0]; });
    for (size_t hi = 0; hi < holes.size(); ++hi) {
        const std::vector<int>& h = holes[hi];
        size_t m = maxX(h);
        const DP M = P[h[m]];
        // nearest polygon vertex that M can see
        std::vector<std::pair<double, size_t>> cand;
        for (size_t i = 0; i < poly.size(); ++i) {
            double dx = double(P[poly[i]][0]) - M[0], dy = double(P[poly[i]][1]) - M[1];
            cand.push_back({dx * dx + dy * dy, i});
        }
        std::sort(cand.begin(), cand.end());
        size_t best = size_t(-1);
        for (auto& c : cand) {
            size_t i = c.second; int vi = poly[i]; const DP Q = P[vi];
            // M must lie inside the wedge of the polygon at Q
            const DP &A = P[poly[(i + poly.size() - 1) % poly.size()]], &B = P[poly[(i + 1) % poly.size()]];
            bool convex = orient(A, Q, B) > 0;
            bool l1 = orient(A, Q, M) > 0, l2 = orient(Q, B, M) > 0;
            if (convex ? !(l1 && l2) : !(l1 || l2)) continue;
            bool clear = true;
            auto hits = [&](const std::vector<int>& L) {
                for (size_t k = 0; k < L.size() && clear; ++k) {
                    int a = L[k], b = L[(k + 1) % L.size()];
                    if (P[a] == Q || P[b] == Q || P[a] == M || P[b] == M) continue;
                    if ((orient(M, Q, P[a]) > 0) != (orient(M, Q, P[b]) > 0) && (orient(P[a], P[b], M) > 0) != (orient(P[a], P[b], Q) > 0)) clear = false;
                }
            };
            hits(poly);
            for (size_t j = hi; j < holes.size() && clear; ++j) hits(holes[j]);
            if (clear) { best = i; break; }
        }
        if (best == size_t(-1)) return false;
        std::vector<int> np(poly.begin(), poly.begin() + best + 1);
        for (size_t i = 0; i <= h.size(); ++i) np.push_back(h[(m + i) % h.size()]);
        np.insert(np.end(), poly.begin() + best, poly.end());
        poly.swap(np);
    }
    // ear clipping on a linked list, compact ears first
    int n = int(poly.size());
    std::vector<int> nx(n), pv(n);
    for (int i = 0; i < n; ++i) { nx[i] = (i + 1) % n; pv[i] = (i + n - 1) % n; }
    auto quality = [&](int i) -> double {
        const DP &a = P[poly[pv[i]]], &b = P[poly[i]], &c = P[poly[nx[i]]];
        double ar = orient(a, b, c);
        if (ar <= 1e-14) return -1;
        for (int j = nx[nx[i]]; j != pv[i]; j = nx[j]) {
            const DP& q = P[poly[j]];
            if (q == a || q == b || q == c) continue;
            if (orient(P[poly[pv[j]]], q, P[poly[nx[j]]]) > 0) continue;   // only reflex points can lie inside
            if (orient(a, b, q) >= 0 && orient(b, c, q) >= 0 && orient(c, a, q) >= 0) return -1;
        }
        double l = std::max(std::max(std::hypot(a[0] - b[0], a[1] - b[1]), std::hypot(b[0] - c[0], b[1] - c[1])), std::hypot(a[0] - c[0], a[1] - c[1]));
        return ar / (l * l);
    };
    std::vector<double> Q(n);
    for (int i = 0; i < n; ++i) Q[i] = quality(i);
    int left = n, cur = 0;
    while (left > 3) {
        int best = -1; double bq = 0;
        for (int pass = 0; pass < 2 && best < 0; ++pass) {
            if (pass) for (int i = cur, c = 0; c < left; ++c, i = nx[i]) Q[i] = quality(i);   // removed points may have freed far ears
            for (int i = cur, c = 0; c < left; ++c, i = nx[i]) if (Q[i] > bq) { bq = Q[i]; best = i; if (bq > 0.7) break; }
        }
        if (best < 0) {
            for (int i = cur, c = 0; c < left && best < 0; ++c, i = nx[i])                    // a collinear corner has no area
                if (std::fabs(orient(P[poly[pv[i]]], P[poly[i]], P[poly[nx[i]]])) < 1e-12) best = i;
            if (best < 0) return false;
        } else out.push_back({poly[pv[best]], poly[best], poly[nx[best]]});
        int a = pv[best], b = nx[best];
        nx[a] = b; pv[b] = a; --left; cur = b;
        for (int j : {a, b, pv[a], nx[b]}) Q[j] = quality(j);
    }
    if (orient(P[poly[pv[cur]]], P[poly[cur]], P[poly[nx[cur]]]) > 1e-14) out.push_back({poly[pv[cur]], poly[cur], poly[nx[cur]]});
    delaunayFlips(P0, out);
    return true;
}

// ------------------------------------------------------------------ simplification for lower LODs
void simplifyPart(Part& p, float ratio, float err) {
    if (p.verts.empty()) return;
    std::vector<uint32_t> idx; std::vector<Submesh> subs;
    for (const Submesh& sm : p.submeshes) {
        std::vector<uint32_t> in(p.indices.begin() + sm.firstIndex, p.indices.begin() + sm.firstIndex + sm.indexCount), o(in.size());
        size_t target = std::max<size_t>(36, size_t(in.size() * ratio) / 3 * 3);
        float e = 0;
        size_t n = meshopt_simplify(o.data(), in.data(), in.size(), p.verts[0].pos, p.verts.size(), sizeof(Vertex), target, err, meshopt_SimplifyErrorAbsolute, &e);
        if (!n) continue;
        subs.push_back({sm.material, uint32_t(idx.size()), uint32_t(n)});
        idx.insert(idx.end(), o.begin(), o.begin() + n);
    }
    std::vector<int> map(p.verts.size(), -1); std::vector<Vertex> nv;
    for (uint32_t& i : idx) { if (map[i] < 0) { map[i] = int(nv.size()); nv.push_back(p.verts[i]); } i = uint32_t(map[i]); }
    p.verts.swap(nv); p.indices.swap(idx); p.submeshes.swap(subs);
}
}  // namespace

bool triangulateLoops(const std::vector<P2>& P, std::vector<int> outer, std::vector<std::vector<int>> holes, std::vector<std::array<int, 3>>& out) {
    return triangulate(P, std::move(outer), std::move(holes), out);
}
void splitLongEdges(std::vector<P2>& P, std::vector<std::array<int, 3>>& T, float maxLen) {
    for (int pass = 0; pass < 12; ++pass) {
        std::map<std::pair<int, int>, std::array<int, 2>> E;
        for (int t = 0; t < int(T.size()); ++t) for (int e = 0; e < 3; ++e) {
            auto it = E.emplace(std::minmax(int(T[t][e]), int(T[t][(e + 1) % 3])), std::array<int, 2>{t, -1});
            if (!it.second) it.first->second[1] = t;
        }
        std::vector<char> used(T.size(), 0); int splits = 0;
        for (auto& kv : E) {
            int t0 = kv.second[0], t1 = kv.second[1], a = kv.first.first, b = kv.first.second;
            if (t1 < 0 || used[t0] || used[t1] || std::hypot(P[a][0] - P[b][0], P[a][1] - P[b][1]) <= maxLen) continue;
            int n = int(P.size()); P.push_back({0.5f * (P[a][0] + P[b][0]), 0.5f * (P[a][1] + P[b][1])});
            for (int t : {t0, t1}) {
                Tri o = T[t], x = o, y = o;
                for (int k = 0; k < 3; ++k) { if (o[k] == a) x[k] = n; if (o[k] == b) y[k] = n; }
                T[t] = x; T.push_back(y); used[t] = 1;
            }
            ++splits;
        }
        if (!splits) break;
        delaunayFlips(P, T);
    }
}

// ------------------------------------------------------------------ building, with a small cache
bool selectHeadlamp(Spec& car, int choice) {
    car.seti(P_HEADLAMP, choice);
    if (!grilleHidesLamps(car.geti(P_GRILLE))) return false;
    car.seti(P_GRILLE, 3);  // Gömülü Muscle, separate pockets on both sides
    return true;
}

std::shared_ptr<const LampBuild> lampForCar(int choice, const std::vector<uint8_t>& own, int lod, std::string* err) {
    int nt = lampTemplateCount();
    LampSpec s;
    bool have = false;
    if (choice >= nt) have = !own.empty() && loadLamp(own.data(), own.size(), s, err);
    if (!have) s = lampTemplate(choice >= nt ? 6 : choice);
    std::vector<uint8_t> key = saveLamp(s);
    key.push_back(uint8_t(std::max(0, std::min(3, lod))));
    static std::mutex mtx;
    static std::list<std::pair<std::vector<uint8_t>, std::shared_ptr<const LampBuild>>> cache;
    {
        std::lock_guard<std::mutex> g(mtx);
        for (auto it = cache.begin(); it != cache.end(); ++it) if (it->first == key) { cache.splice(cache.begin(), cache, it); return cache.front().second; }
    }
    std::shared_ptr<LampBuild> b;
    if (lod > 0) {
        auto full = lampForCar(choice, own, 0, err);
        if (!full) return nullptr;
        b = std::make_shared<LampBuild>(*full);
        static const float ratio[4] = {1, 0.40f, 0.14f, 0.06f}, e[4] = {0, 0.0006f, 0.0022f, 0.005f};
        for (auto& p : b->mesh.parts) if (p.name.compare(0, 4, "Bay_") != 0) simplifyPart(p, ratio[std::min(3, lod)], e[std::min(3, lod)]);
    } else {
        b = std::make_shared<LampBuild>();
        if (!buildLamp(s, *b, err, false, false, true)) return nullptr;
    }
    std::lock_guard<std::mutex> g(mtx);
    cache.push_front({key, b});
    while (cache.size() > 24) cache.pop_back();
    return b;
}

// ------------------------------------------------------------------ placement
float SkinGrid::skin(float x, float y, float* dx, float* dy) const {
    // C1 bicubic (Catmull-Rom) on the grid
    float fx = std::max(0.f, std::min(float(gx - 1) - 1e-4f, (x - x0) / hx)), fy = std::max(0.f, std::min(float(gy - 1) - 1e-4f, (y - y0) / hy));
    int ix = int(fx), iy = int(fy); float tx = fx - ix, ty = fy - iy;
    auto w = [](float t, float o[4], float d[4]) {
        float t2 = t * t, t3 = t2 * t;
        o[0] = 0.5f * (-t + 2 * t2 - t3); o[1] = 0.5f * (2 - 5 * t2 + 3 * t3); o[2] = 0.5f * (t + 4 * t2 - 3 * t3); o[3] = 0.5f * (-t2 + t3);
        d[0] = 0.5f * (-1 + 4 * t - 3 * t2); d[1] = 0.5f * (-10 * t + 9 * t2); d[2] = 0.5f * (1 + 8 * t - 9 * t2); d[3] = 0.5f * (-2 * t + 3 * t2);
    };
    float wx[4], ex[4], wy[4], ey[4]; w(tx, wx, ex); w(ty, wy, ey);
    float z = 0, zx = 0, zy = 0;
    for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) {
        int ci = std::max(0, std::min(gx - 1, ix - 1 + i)), cj = std::max(0, std::min(gy - 1, iy - 1 + j));
        float h = H[size_t(cj) * gx + ci];
        z += wx[i] * wy[j] * h; zx += ex[i] * wy[j] * h; zy += wx[i] * ey[j] * h;
    }
    if (dx) *dx = zx / hx;
    if (dy) *dy = zy / hy;
    return z;
}

bool SkinGrid::box(const BayPatch& bay, float& bx0, float& bx1, float& by0, float& by1) {
    bx0 = by0 = -1e9f; bx1 = by1 = 1e9f;
    if (!bay.valid) return false;
    for (int i = 0; i <= 16; ++i) {
        float t = -1.f + i / 8.f, S[3], N[3];
        bay.eval(-1, t, S, N); bx0 = std::max(bx0, S[0]);
        bay.eval(1, t, S, N); bx1 = std::min(bx1, S[0]);
        bay.eval(t, -1, S, N); by0 = std::max(by0, S[1]);
        bay.eval(t, 1, S, N); by1 = std::min(by1, S[1]);
    }
    return bx1 > bx0 && by1 > by0;
}

void SkinGrid::build(const BayPatch& bay, float bx0, float bx1, float by0, float by1, int nx, int ny) {
    // ---- height field of the bay patch over its box (Newton on the patch)
    gx = nx; gy = ny;
    const float pad = 0.03f;
    x0 = bx0 - pad; y0 = by0 - pad; hx = (bx1 - bx0 + 2 * pad) / (gx - 1); hy = (by1 - by0 + 2 * pad) / (gy - 1);
    H.resize(size_t(gx) * gy);
    for (int j = 0; j < gy; ++j) {
        float u = 0, v = -1 + 2.f * j / (gy - 1);
        for (int i = 0; i < gx; ++i) {
            float X = x0 + i * hx, Y = y0 + j * hy, S[3], N[3], a[3], b[3];
            for (int it = 0; it < 40; ++it) {
                bay.eval(u, v, S, N, a, b);
                float ex = X - S[0], ey = Y - S[1], det = a[0] * b[1] - a[1] * b[0];
                if (std::fabs(ex) + std::fabs(ey) < 1e-6f || std::fabs(det) < 1e-9f) break;
                float du = (ex * b[1] - ey * b[0]) / det, dv = (a[0] * ey - a[1] * ex) / det;
                float lim = 0.4f / std::max(0.4f, std::max(std::fabs(du), std::fabs(dv)));
                u = std::max(-1.6f, std::min(1.6f, u + du * lim)); v = std::max(-1.6f, std::min(1.6f, v + dv * lim));
            }
            bay.eval(u, v, S, N, a, b);
            H[size_t(j) * gx + i] = S[2];
        }
    }
}

void SkinGrid::correct(const Part& sheet, float zMin) {
    // the bay patch is only close to the sheet: measure the sheet itself at the grid nodes and correct the
    // patch by the smoothed difference
    {
        std::vector<float> z(H.size(), -1e9f);
        for (size_t i = 0; i + 2 < sheet.indices.size(); i += 3) {
            const float *a = sheet.verts[sheet.indices[i]].pos, *b = sheet.verts[sheet.indices[i + 1]].pos, *c = sheet.verts[sheet.indices[i + 2]].pos;
            if (std::max(a[2], std::max(b[2], c[2])) < zMin) continue;
            double A = orient({a[0], a[1]}, {b[0], b[1]}, {c[0], c[1]});
            if (A <= 1e-12) continue;
            int i0 = std::max(0, int(std::ceil((std::min(a[0], std::min(b[0], c[0])) - x0) / hx))), i1 = std::min(gx - 1, int(std::floor((std::max(a[0], std::max(b[0], c[0])) - x0) / hx)));
            int j0 = std::max(0, int(std::ceil((std::min(a[1], std::min(b[1], c[1])) - y0) / hy))), j1 = std::min(gy - 1, int(std::floor((std::max(a[1], std::max(b[1], c[1])) - y0) / hy)));
            for (int j = j0; j <= j1; ++j) for (int k = i0; k <= i1; ++k) {
                P2 q{x0 + k * hx, y0 + j * hy};
                double w0 = orient({b[0], b[1]}, {c[0], c[1]}, q) / A, w1 = orient({c[0], c[1]}, {a[0], a[1]}, q) / A, w2 = 1 - w0 - w1;
                if (w0 < -1e-6 || w1 < -1e-6 || w2 < -1e-6) continue;
                float& o = z[size_t(j) * gx + k]; o = std::max(o, float(w0 * a[2] + w1 * b[2] + w2 * c[2]));
            }
        }
        std::vector<float> r(z.size(), 0.f), w(z.size(), 0.f);
        for (size_t i = 0; i < z.size(); ++i) if (std::fabs(z[i] - H[i]) < 0.02f) { r[i] = z[i] - H[i]; w[i] = 1; }
        for (int pass = 0; pass < 3; ++pass) {   // normalised blur: nodes without metal take their neighbours' value
            std::vector<float> r2 = r, w2 = w;
            for (int j = 0; j < gy; ++j) for (int k = 0; k < gx; ++k) {
                float sr = 0, sw = 0;
                for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a) {
                    int x = k + a, y = j + b; if (x < 0 || y < 0 || x >= gx || y >= gy) continue;
                    size_t at = size_t(y) * gx + x; float g = float((2 - std::abs(a)) * (2 - std::abs(b))) * w[at];
                    sr += g * r[at]; sw += g;
                }
                size_t at = size_t(j) * gx + k;
                if (sw > 0) { r2[at] = sr / sw; w2[at] = std::min(1.f, sw / 8.f); }
            }
            r.swap(r2); w.swap(w2);
        }
        for (size_t i = 0; i < z.size(); ++i) H[i] += r[i];
    }
}

bool SkinGrid::measure(const Part& sheet, float bx0, float bx1, float by0, float by1, float step) {
    gx = std::max(4, int(std::ceil((bx1 - bx0) / step)) + 1); gy = std::max(4, int(std::ceil((by1 - by0) / step)) + 1);
    x0 = bx0; y0 = by0; hx = (bx1 - bx0) / (gx - 1); hy = (by1 - by0) / (gy - 1);
    H.assign(size_t(gx) * gy, -1e9f);
    for (size_t i = 0; i + 2 < sheet.indices.size(); i += 3) {
        const float *a = sheet.verts[sheet.indices[i]].pos, *b = sheet.verts[sheet.indices[i + 1]].pos, *c = sheet.verts[sheet.indices[i + 2]].pos;
        double A = orient({a[0], a[1]}, {b[0], b[1]}, {c[0], c[1]});
        if (A <= 1e-12) continue;
        int i0 = std::max(0, int(std::ceil((std::min(a[0], std::min(b[0], c[0])) - x0) / hx))), i1 = std::min(gx - 1, int(std::floor((std::max(a[0], std::max(b[0], c[0])) - x0) / hx)));
        int j0 = std::max(0, int(std::ceil((std::min(a[1], std::min(b[1], c[1])) - y0) / hy))), j1 = std::min(gy - 1, int(std::floor((std::max(a[1], std::max(b[1], c[1])) - y0) / hy)));
        for (int j = j0; j <= j1; ++j) for (int k = i0; k <= i1; ++k) {
            P2 q{x0 + k * hx, y0 + j * hy};
            double w0 = orient({b[0], b[1]}, {c[0], c[1]}, q) / A, w1 = orient({c[0], c[1]}, {a[0], a[1]}, q) / A, w2 = 1 - w0 - w1;
            if (w0 < -1e-6 || w1 < -1e-6 || w2 < -1e-6) continue;
            float& o = H[size_t(j) * gx + k]; o = std::max(o, float(w0 * a[2] + w1 * b[2] + w2 * c[2]));
        }
    }
    // holes and the rim outside the sheet: carried on straight from the neighbours
    size_t left = 0; for (float h : H) left += h < -1e8f;
    if (left == H.size()) return false;
    for (int pass = 0; left && pass < gx + gy; ++pass) {
        std::vector<float> o = H;
        for (int j = 0; j < gy; ++j) for (int k = 0; k < gx; ++k) {
            if (H[size_t(j) * gx + k] > -1e8f) continue;
            float s = 0; int n = 0;
            for (auto& dir : {std::array<int, 2>{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                int a = k + dir[0], b = j + dir[1], c = a + dir[0], d = b + dir[1];
                if (a < 0 || b < 0 || a >= gx || b >= gy) continue;
                float h = H[size_t(b) * gx + a]; if (h < -1e8f) continue;
                bool two = c >= 0 && d >= 0 && c < gx && d < gy && H[size_t(d) * gx + c] > -1e8f;
                s += two ? h + 0.8f * (h - H[size_t(d) * gx + c]) : h; ++n;
            }
            if (n) { o[size_t(j) * gx + k] = s / n; --left; }
        }
        H.swap(o);
    }
    return true;
}

void LampMount::place(const float q[3], const float n[3], int side, float p[3], float pn[3]) const {
    float ax = 0, ay = 0, sx = 0, sy = 0;
    float f = build->faceZ(q[0], q[1], &ax, &ay), qz = q[2];
    float X = ox + kx * (c * q[0] - s * q[1]), Y = oy + ky * (s * q[0] + c * q[1]);
    float zs = skin(X, Y, &sx, &sy);
    if (n && pn) {
        // inverse transpose of: rotate, scale, then shear along z from the lamp's face to the skin
        float fx = c * ax - s * ay, fy = s * ax + c * ay;      // slope of the lamp's own face in car axes
        float nx = c * n[0] - s * n[1], ny = s * n[0] + c * n[1], nz = n[2];
        nx = (nx + fx * nz) / kx - sx * nz / kz; ny = (ny + fy * nz) / ky - sy * nz / kz; nz /= kz;
        float l = std::sqrt(nx * nx + ny * ny + nz * nz) + 1e-20f;
        pn[0] = (side ? -nx : nx) / l; pn[1] = ny / l; pn[2] = nz / l;
    }
    p[0] = side ? -X : X; p[1] = Y; p[2] = zs + dz[side] + kz * (qz - f);
}

LampMount mountLamp(std::shared_ptr<const LampBuild> lamp, const BayPatch& bay, const LampLayout2& lay) {
    LampMount m;
    if (!lamp || !bay.valid || lamp->cutLines.empty()) return m;
    m.build = lamp;
    float bx0, bx1, by0, by1;
    if (!SkinGrid::box(bay, bx0, bx1, by0, by1)) return m;
    bx0 = std::max(bx0, lay.grilleEdge + 0.022f);
    if (std::getenv("DBG_LAMP")) std::fprintf(stderr, "LAMP bay x %.3f..%.3f y %.3f..%.3f grille %.3f\n", bx0, bx1, by0, by1, lay.grilleEdge);
    if (bx1 - bx0 < 0.08f || by1 - by0 < 0.05f) return m;
    // ---- rotation, scale and position
    // the bonnet's edge over the lamp: the upper border of the bay
    P2 rim[33];
    for (int i = 0; i <= 32; ++i) { float S[3], N[3]; bay.eval(-1.f + i / 16.f, 1, S, N); rim[i] = {S[0], S[1]}; }
    float tilt = 0;
    if (lay.snug > 0) {
        float n = 0, sx = 0, sy = 0, xx = 0, xy = 0;
        for (auto& q : rim) if (q[0] > bx0 && q[0] < bx0 + 0.85f * (bx1 - bx0)) { n += 1; sx += q[0]; sy += q[1]; xx += q[0] * q[0]; xy += q[0] * q[1]; }
        const float det = n * xx - sx * sx;
        if (n > 3 && det > 1e-6f) tilt = lay.snug * std::max(-0.20f, std::min(0.10f, std::atan((n * xy - sx * sy) / det)));
    }
    float ang = 0.16f * lay.slant + tilt;
    if (lay.box) ang = lay.box[4] * 0.0174532925f + 0.10f * lay.slant;
    m.c = std::cos(ang); m.s = std::sin(ang);
    float mn[2] = {1e9f, 1e9f}, mx[2] = {-1e9f, -1e9f};
    for (auto& L : lamp->cutInner) for (auto& p : L) {
        float x = m.c * p[0] - m.s * p[1], y = m.s * p[0] + m.c * p[1];
        mn[0] = std::min(mn[0], x); mx[0] = std::max(mx[0], x); mn[1] = std::min(mn[1], y); mx[1] = std::max(mx[1], y);
    }
    float w = mx[0] - mn[0], h = mx[1] - mn[1], W = bx1 - bx0, Hh = by1 - by0;
    // lamp sizes are measured along the skin, and the skin turns away at the corner: a wrapped lamp is
    // shorter in the front view than on the car, its height is not
    float arc = 0, P0[3];
    for (int i = 0; i <= 16; ++i) {
        float S[3], N[3]; bay.eval(-1.f + i / 8.f, 0, S, N);
        if (i) arc += std::hypot(S[0] - P0[0], S[2] - P0[2]);
        std::memcpy(P0, S, 12);
    }
    float asp = std::max(1.10f, std::min(1.55f, 1.2f * arc / W)), f = lay.shrink * (1.f + (lay.size > 0 ? 0.28f : 0.34f) * lay.size);
    m.kx = std::min(1.45f, 0.95f * W / w);        // a lamp fills its corner of the car
    m.ky = std::min(std::min(1.45f, 0.92f * Hh / h), m.kx * asp);
    m.kx = std::min(m.kx, m.ky * 1.12f);
    m.kx = std::min(m.kx * f, W / w);
    // On the skin a wrapped lamp is as long as it was drawn when ky / kx = asp (arc / front-view width). Stretching it
    // taller than that (the old limit was 1.75) turned round projectors into ovals and broke the drawn proportions.
    m.ky = std::min(std::min(m.ky * f, Hh / h), m.kx * asp);
    if (lay.box) {      // drawn on this nose: exactly this wide and high in the front view, only smaller where a cut failed
        m.kx = lay.box[2] / w * lay.shrink * (1.f + 0.3f * lay.size); m.ky = lay.box[3] / h * lay.shrink * (1.f + 0.3f * lay.size);
    }
    m.kz = std::min(m.kx, m.ky);
    if (std::getenv("DBG_LAMPK")) std::fprintf(stderr, "LAMPK kx %.3f ky %.3f ratio %.3f asp %.3f\n", m.kx, m.ky, m.ky / m.kx, asp);
    float slackX = std::max(0.f, W - m.kx * w), slackY = std::max(0.f, Hh - m.ky * h);
    // small lamps sit a little outboard and high, where the eye expects them
    float fx = std::max(0.f, std::min(1.f, 0.58f + 0.50f * lay.x)), fy = std::max(0.f, std::min(1.f, 0.62f + 0.50f * lay.y));
    m.ox = bx0 + fx * slackX - m.kx * mn[0];
    m.oy = by0 + fy * slackY - m.ky * mn[1];
    if (lay.snug > 0) {      // up until the first point of the outline comes close to the edge
        float room = 1e9f;
        for (auto& L : lamp->cutInner) for (auto& p : L) {
            const float x = m.ox + m.kx * (m.c * p[0] - m.s * p[1]), y = m.oy + m.ky * (m.s * p[0] + m.c * p[1]);
            for (int i = 0; i < 32; ++i) if (rim[i][0] <= x && x < rim[i + 1][0]) { const float t = (x - rim[i][0]) / std::max(1e-6f, rim[i + 1][0] - rim[i][0]); room = std::min(room, rim[i][1] + t * (rim[i + 1][1] - rim[i][1]) - y); }
        }
        if (room < 0.25f) { const float up = room * (room < 0 ? 1.f : lay.snug * std::max(0.f, std::min(1.f, 1.f + std::min(0.f, lay.y)))); m.oy += up; by1 += std::max(0.f, up); }
    }
    if (lay.box) { m.ox = lay.box[0] - lay.inwards + 0.05f * lay.x - 0.5f * m.kx * (mn[0] + mx[0]); m.oy = lay.box[1] + 0.06f * lay.y - 0.5f * m.ky * (mn[1] + mx[1]); by0 = std::min(by0, lay.box[1] - 0.5f * lay.box[3]); by1 = std::max(by1, lay.box[1] + 0.5f * lay.box[3]); bx0 = std::min(bx0, lay.box[0] - 0.5f * lay.box[2] - 0.01f); }
    if (lay.box && lay.edge >= 0) {      // its upper outline follows the edge: no strip of blank paint between bonnet and lamp
        float room = 1e9f;
        for (auto& L : lamp->cutLines) for (auto& q : L) {
            const float x = m.ox + m.kx * (m.c * q[0] - m.s * q[1]), y = m.oy + m.ky * (m.s * q[0] + m.c * q[1]);
            for (int i = 0; i < 32; ++i) if (rim[i][0] <= x && x < rim[i + 1][0]) { const float t = (x - rim[i][0]) / std::max(1e-6f, rim[i + 1][0] - rim[i][0]); room = std::min(room, rim[i][1] + t * (rim[i + 1][1] - rim[i][1]) - y); }
        }
        if (room < 0.30f) { const float hang = lay.edge - 0.06f * std::min(0.f, lay.y); m.oy += room - hang; by0 = std::min(by0, by0 + room - hang); by1 = std::max(by1, by1 + room - hang); }
    }
    m.oy -= lay.drop;
    m.SkinGrid::build(bay, bx0, bx1, by0, by1, 45, 33);
    auto put = [&](const std::vector<P2>& in) {
        std::vector<P2> o;
        for (auto& q : in) o.push_back({m.ox + m.kx * (m.c * q[0] - m.s * q[1]), m.oy + m.ky * (m.s * q[0] + m.c * q[1])});
        return o;
    };
    for (auto& L : lamp->cutLines) { std::vector<P2> l; for (auto& q : L) l.push_back({q[0], q[1]}); m.cut.push_back(put(l)); }
    for (auto& L : lamp->cutInner) m.cutInner.push_back(put(L));
    m.ok = true;
    return m;
}

// ------------------------------------------------------------------ cutting
// Cuts the prism over `loops` (car x/y, any orientation) out of the triangles that face `face` (+1 front,
// -1 back) ahead of zMin. The triangles that the lines touch are replaced by a new band between their
// outline and the cut. loopZ: height of the old surface at every loop point.
static bool cutLayer(Part& p, const std::vector<std::vector<P2>>& loops, int face, float zMin, std::vector<std::vector<float>>* loopZ, std::string* err, bool frontOnly) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    static const bool prof = std::getenv("VG_PROF") != nullptr;
    auto tp = std::chrono::high_resolution_clock::now();
    auto mark = [&](const char* w) {
        if (!prof) return;
        auto t = std::chrono::high_resolution_clock::now();
        std::fprintf(stderr, "        sheet %-10s %6.1f ms\n", w, std::chrono::duration<double, std::milli>(t - tp).count());
        tp = t;
    };
    float bx0 = 1e9f, bx1 = -1e9f, by0 = 1e9f, by1 = -1e9f;
    for (auto& L : loops) for (auto& q : L) { bx0 = std::min(bx0, q[0]); bx1 = std::max(bx1, q[0]); by0 = std::min(by0, q[1]); by1 = std::max(by1, q[1]); }
    const float eps = 0.0015f;
    bx0 -= eps; bx1 += eps; by0 -= eps; by1 += eps;
    size_t nt = p.indices.size() / 3;
    std::vector<int> cand, behind, matOf(nt);
    for (auto& sm : p.submeshes) for (uint32_t i = 0; i < sm.indexCount; i += 3) matOf[(sm.firstIndex + i) / 3] = sm.material;
    auto V = [&](size_t t, int k) -> const float* { return p.verts[p.indices[3 * t + k]].pos; };
    for (size_t t = 0; t < nt; ++t) {
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, z = -1e9f;
        for (int k = 0; k < 3; ++k) { const float* q = V(t, k); x0 = std::min(x0, q[0]); x1 = std::max(x1, q[0]); y0 = std::min(y0, q[1]); y1 = std::max(y1, q[1]); z = std::max(z, q[2]); }
        if (z < zMin || x1 < bx0 - 0.1f || x0 > bx1 + 0.1f || y1 < by0 - 0.1f || y0 > by1 + 0.1f) continue;
        double A2 = orient({V(t, 0)[0], V(t, 0)[1]}, {V(t, 1)[0], V(t, 1)[1]}, {V(t, 2)[0], V(t, 2)[1]}) * face;
        if (A2 <= 1e-12) {
            // a needle of the simplified levels: its own direction means nothing, the normals say which sheet it belongs to
            float l2 = 0, nz = 0;
            for (int k = 0; k < 3; ++k) { const float *a = V(t, k), *b = V(t, (k + 1) % 3); l2 = std::max(l2, (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1])); nz += p.verts[p.indices[3 * t + k]].nrm[2] * face; }
            if (nz < 0.9f || A2 < -0.0015 * std::sqrt(double(l2))) continue;
        }
        cand.push_back(int(t));
    }
    if (frontOnly) {      // the turned-in edge of a panel hangs behind the skin and covers it in this view: only what is seen is cut
        const int G = 48;
        const float gx = (bx1 - bx0 + 0.2f) / G, gy = (by1 - by0 + 0.2f) / G;
        std::vector<std::vector<int>> cells(size_t(G * G));
        auto cx = [&](float x) { return std::max(0, std::min(G - 1, int((x - bx0 + 0.1f) / gx))); };
        auto cy = [&](float y) { return std::max(0, std::min(G - 1, int((y - by0 + 0.1f) / gy))); };
        for (int t : cand) {
            float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
            for (int k = 0; k < 3; ++k) { const float* q = V(size_t(t), k); x0 = std::min(x0, q[0]); x1 = std::max(x1, q[0]); y0 = std::min(y0, q[1]); y1 = std::max(y1, q[1]); }
            for (int i = cx(x0); i <= cx(x1); ++i) for (int j = cy(y0); j <= cy(y1); ++j) cells[size_t(i * G + j)].push_back(t);
        }
        auto covered = [&](int t) {
            const float *a = V(size_t(t), 0), *b = V(size_t(t), 1), *c = V(size_t(t), 2);
            const P2 m{(a[0] + b[0] + c[0]) / 3, (a[1] + b[1] + c[1]) / 3}; const float z = (a[2] + b[2] + c[2]) / 3;
            for (int o : cells[size_t(cx(m[0]) * G + cy(m[1]))]) {
                if (o == t) continue;
                const float* q[3] = {V(size_t(o), 0), V(size_t(o), 1), V(size_t(o), 2)};
                const double A = orient({q[0][0], q[0][1]}, {q[1][0], q[1][1]}, {q[2][0], q[2][1]});
                if (std::fabs(A) < 1e-10) continue;
                const double u = orient({q[1][0], q[1][1]}, {q[2][0], q[2][1]}, m) / A, v = orient({q[2][0], q[2][1]}, {q[0][0], q[0][1]}, m) / A, w = 1 - u - v;
                if (u < 0 || v < 0 || w < 0) continue;
                if (u * q[0][2] + v * q[1][2] + w * q[2][2] - z > 0.0015) return true;      // of the inner faces, too, the one right behind the skin
            }
            return false;
        };
        std::vector<int> seen;
        for (int t : cand) {
            if (!covered(t)) { seen.push_back(t); continue; }
            for (auto& L : loops) {      // what hangs down behind the opening would show through the lens
                bool in = false;
                for (int k = 0; k < 3; ++k) in = in || inside(L, V(size_t(t), k)[0], V(size_t(t), k)[1]);
                if (in) { behind.push_back(t); break; }
            }
        }
        cand.swap(seen);
    }
    mark("cand");
    if (cand.empty()) return fail("sac bulunamadı");
    // weld by position: normals and materials may split vertices
    std::map<std::array<int, 3>, int> weld; std::vector<P2> P; std::vector<uint32_t> rep;
    auto vid = [&](uint32_t vi) {
        const Vertex& v = p.verts[vi];
        std::array<int, 3> key{int(std::lround(v.pos[0] * 50000)), int(std::lround(v.pos[1] * 50000)), int(std::lround(v.pos[2] * 50000))};
        auto it = weld.emplace(key, int(P.size()));
        if (it.second) { P.push_back({v.pos[0], v.pos[1]}); rep.push_back(vi); }
        return it.first->second;
    };
    std::vector<Tri> T;
    for (int t : cand) T.push_back({vid(p.indices[3 * size_t(t)]), vid(p.indices[3 * size_t(t) + 1]), vid(p.indices[3 * size_t(t) + 2])});
    if (face < 0) for (auto& t : T) std::swap(t[1], t[2]);        // work with CCW triangles in (x, y)
    mark("weld");
    std::vector<char> hit(T.size(), 0);
    for (size_t i = 0; i < T.size(); ++i) {
        const P2 q[3] = {P[T[i][0]], P[T[i][1]], P[T[i][2]]};
        float x0 = std::min(q[0][0], std::min(q[1][0], q[2][0])) - eps, x1 = std::max(q[0][0], std::max(q[1][0], q[2][0])) + eps;
        float y0 = std::min(q[0][1], std::min(q[1][1], q[2][1])) - eps, y1 = std::max(q[0][1], std::max(q[1][1], q[2][1])) + eps;
        if (x1 < bx0 || x0 > bx1 || y1 < by0 || y0 > by1) continue;
        for (auto& L : loops) {
            if (inside(L, q[0][0], q[0][1])) { hit[i] = 1; break; }
            for (size_t k = 0; k < L.size() && !hit[i]; ++k) {
                const P2 &a = L[k], &b = L[(k + 1) % L.size()];
                if (std::max(a[0], b[0]) < x0 || std::min(a[0], b[0]) > x1 || std::max(a[1], b[1]) < y0 || std::min(a[1], b[1]) > y1) continue;
                if (orient(q[0], q[1], a) >= 0 && orient(q[1], q[2], a) >= 0 && orient(q[2], q[0], a) >= 0) hit[i] = 1;
                for (int e = 0; e < 3 && !hit[i]; ++e) if (segSeg2(a, b, q[e], q[(e + 1) % 3]) < double(eps) * eps) hit[i] = 1;
            }
            if (hit[i]) break;
        }
    }
    mark("hit");
    // a needle that points the wrong way overlaps its neighbours: they go together
    {
        std::map<std::pair<int, int>, std::vector<int>> E;
        std::vector<char> bad(T.size(), 0); bool any = false;
        for (size_t i = 0; i < T.size(); ++i) {
            if (orient(P[T[i][0]], P[T[i][1]], P[T[i][2]]) <= 1e-12) { bad[i] = 1; any = true; }
            for (int e = 0; e < 3; ++e) E[std::minmax(T[i][e], T[i][(e + 1) % 3])].push_back(int(i));
        }
        for (int round = 0; any && round < 4; ++round) {
            std::vector<int> more;
            for (auto& kv : E) {
                bool h = false, b = false;
                for (int i : kv.second) { h |= hit[i] != 0; b |= bad[i] != 0; }
                if (h && b) for (int i : kv.second) if (!hit[i]) more.push_back(i);
            }
            for (int i : more) hit[i] = 1;
            if (more.empty()) break;
        }
    }
    mark("needles");
    // outline of the touched triangles; widen it where it pinches to a point
    std::vector<std::vector<int>> chains;
    for (int round = 0; ; ++round) {
        std::map<std::pair<int, int>, int> E;
        for (size_t i = 0; i < T.size(); ++i) if (hit[i]) for (int e = 0; e < 3; ++e) E[{T[i][e], T[i][(e + 1) % 3]}]++;
        std::map<int, std::vector<int>> next;
        std::vector<char> pinch(P.size(), 0); bool any = false;
        for (auto& kv : E) if (!E.count({kv.first.second, kv.first.first})) { auto& v = next[kv.first.first]; v.push_back(kv.first.second); if (v.size() > 1) { pinch[kv.first.first] = 1; any = true; } }
        if (any) {
            if (round == 8) return frontOnly ? fail("kesim çevresi bozuk") : cutLayer(p, loops, face, zMin, loopZ, err, true);
            for (size_t i = 0; i < T.size(); ++i) if (!hit[i]) for (int v : T[i]) if (pinch[v]) hit[i] = 1;
            continue;
        }
        std::vector<char> seen(P.size(), 0);
        for (auto& kv : next) {
            if (seen[kv.first]) continue;
            std::vector<int> c; int v = kv.first;
            while (!seen[v]) { seen[v] = 1; c.push_back(v); auto it = next.find(v); if (it == next.end()) return fail("sacın kenarına taşıyor"); v = it->second[0]; }
            if (v != c[0]) return fail("kesim çevresi kapanmıyor");
            chains.push_back(c);
        }
        break;
    }
    mark("outline");
    // the old sheet at a point: position and normal. The touched triangles are binned on a grid; each cell lists them
    // in index order, so the first hit is the one a scan over all of them would find.
    float gx0 = 1e9f, gy0 = 1e9f, gx1 = -1e9f, gy1 = -1e9f;
    for (size_t i = 0; i < T.size(); ++i) if (hit[i]) for (int k = 0; k < 3; ++k) {
        gx0 = std::min(gx0, P[T[i][k]][0]); gx1 = std::max(gx1, P[T[i][k]][0]); gy0 = std::min(gy0, P[T[i][k]][1]); gy1 = std::max(gy1, P[T[i][k]][1]);
    }
    const float gc = 0.008f;
    const int gnx = std::max(1, std::min(512, int((gx1 - gx0) / gc) + 1)), gny = std::max(1, std::min(512, int((gy1 - gy0) / gc) + 1));
    const float gsx = gnx / std::max(1e-6f, gx1 - gx0), gsy = gny / std::max(1e-6f, gy1 - gy0);
    auto cellX = [&](float x) { return std::max(0, std::min(gnx - 1, int((x - gx0) * gsx))); };
    auto cellY = [&](float y) { return std::max(0, std::min(gny - 1, int((y - gy0) * gsy))); };
    std::vector<std::vector<int>> grid(size_t(gnx) * size_t(gny));
    for (size_t i = 0; i < T.size(); ++i) if (hit[i]) {
        const P2 &a = P[T[i][0]], &b = P[T[i][1]], &c = P[T[i][2]];
        const float pad = 2e-4f;
        int i0 = cellX(std::min(a[0], std::min(b[0], c[0])) - pad), i1 = cellX(std::max(a[0], std::max(b[0], c[0])) + pad);
        int j0 = cellY(std::min(a[1], std::min(b[1], c[1])) - pad), j1 = cellY(std::max(a[1], std::max(b[1], c[1])) + pad);
        for (int j = j0; j <= j1; ++j) for (int k = i0; k <= i1; ++k) grid[size_t(j) * size_t(gnx) + size_t(k)].push_back(int(i));
    }
    auto sample = [&](const P2& q, Vertex& v) {
        bool found = false;
        if (q[0] < gx0 - 1e-3f || q[0] > gx1 + 1e-3f || q[1] < gy0 - 1e-3f || q[1] > gy1 + 1e-3f) return false;
        for (int i : grid[size_t(cellY(q[1])) * size_t(gnx) + size_t(cellX(q[0]))]) if (hit[size_t(i)]) {
            if (found) break;
            const P2 &a = P[T[i][0]], &b = P[T[i][1]], &c = P[T[i][2]];
            double A = orient(a, b, c); if (std::fabs(A) < 1e-11) continue;
            double w0 = orient(b, c, q) / A, w1 = orient(c, a, q) / A, w2 = 1 - w0 - w1;
            if (w0 < -1e-4 || w1 < -1e-4 || w2 < -1e-4) continue;
            const Vertex &x = p.verts[rep[T[i][0]]], &y = p.verts[rep[T[i][1]]], &z = p.verts[rep[T[i][2]]];
            v = x;
            for (int k = 0; k < 3; ++k) { v.pos[k] = float(w0 * x.pos[k] + w1 * y.pos[k] + w2 * z.pos[k]); v.nrm[k] = float(w0 * x.nrm[k] + w1 * y.nrm[k] + w2 * z.nrm[k]); }
            v.pos[0] = q[0]; v.pos[1] = q[1];
            float ln = std::sqrt(v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2]) + 1e-20f;
            for (float& f : v.nrm) f /= ln;
            found = true;
        }
        return found;
    };
    mark("grid");
    // new points along the cut
    size_t nOld = P.size();
    std::vector<Vertex> fresh;
    std::vector<std::vector<int>> rings;
    if (loopZ) loopZ->assign(loops.size(), {});
    for (size_t l = 0; l < loops.size(); ++l) {
        std::vector<int> r;
        for (auto& q : loops[l]) {
            Vertex v{};
            if (!sample(q, v)) {
                if (err) { char at[96]; std::snprintf(at, sizeof(at), "far sacın dışına taşıyor (%s x %.3f y %.3f)", face > 0 ? "dış" : "iç", double(q[0]), double(q[1])); *err = at; }
                return false;
            }
            if (loopZ) (*loopZ)[l].push_back(v.pos[2]);
            r.push_back(int(P.size())); P.push_back(q); fresh.push_back(v);
        }
        if (areaOf(loops[l]) > 0) std::reverse(r.begin(), r.end());   // holes run clockwise
        rings.push_back(r);
    }
    mark("rings");
    // one band per outline
    std::vector<Tri> add; size_t placed = 0;
    std::vector<std::vector<int>> islands;             // untouched metal enclosed by the touched band (V lamps): runs clockwise
    std::vector<std::vector<P2>> chainPts;
    for (auto& c : chains) {
        std::vector<P2> L; for (int v : c) L.push_back(P[v]);
        if (areaOf(L) < 0) islands.push_back(c);
        chainPts.push_back(std::move(L));
    }
    for (size_t ci = 0; ci < chains.size(); ++ci) {
        const std::vector<int>& c = chains[ci];
        const std::vector<P2>& L = chainPts[ci];
        if (areaOf(L) <= 0) continue;
        std::vector<std::vector<int>> hs;
        for (auto& is : islands) if (inside(L, P[is[0]][0], P[is[0]][1])) hs.push_back(is);
        size_t nIsl = hs.size();
        for (size_t l = 0; l < rings.size(); ++l) if (inside(L, loops[l][0][0], loops[l][0][1])) { hs.push_back(rings[l]); ++placed; }
        if (hs.size() == nIsl) {                       // touched by the margin only: this metal stays as it was
            for (size_t i = 0; i < T.size(); ++i) if (hit[i]) {
                const P2 &a = P[T[i][0]], &b = P[T[i][1]], &d = P[T[i][2]];
                if (inside(L, (a[0] + b[0] + d[0]) / 3, (a[1] + b[1] + d[1]) / 3)) hit[i] = 0;
            }
            continue;
        }
        double want = areaOf(L);
        for (auto& h : hs) { std::vector<P2> q; for (int v : h) q.push_back(P[v]); want += areaOf(q); }
        std::vector<Tri> tr;
        mark("band prep");
        if (!triangulate(P, c, hs, tr)) return fail("kesim örülemedi");
        mark("band tri");
        double got = 0; for (auto& t : tr) got += 0.5 * orient(P[t[0]], P[t[1]], P[t[2]]);
        if (std::fabs(got - want) > 1e-6 + 1e-3 * std::fabs(want)) return fail("kesim alanı tutmuyor");
        // a long edge of the new band would cut the corner of a curved sheet: split until the band lies on it.
        // An edge found flat enough (or too short) stays so: its end points never move, so it is not sampled again.
        std::unordered_set<uint64_t> settled;
        double tFlip = 0;
        for (int pass = 0; pass < 10; ++pass) {
            std::map<std::pair<int, int>, std::array<int, 2>> E;
            for (int t = 0; t < int(tr.size()); ++t) for (int e = 0; e < 3; ++e) {
                int a = tr[t][e], b = tr[t][(e + 1) % 3];
                auto it = E.emplace(std::minmax(a, b), std::array<int, 2>{t, -1});
                if (!it.second) it.first->second[1] = t;
            }
            auto zOf = [&](int i) { return i < int(nOld) ? p.verts[rep[i]].pos[2] : fresh[i - nOld].pos[2]; };
            std::vector<char> used(tr.size(), 0); int splits = 0;
            for (auto& kv : E) {
                int t0 = kv.second[0], t1 = kv.second[1], a = kv.first.first, b = kv.first.second;
                if (t1 < 0 || used[t0] || used[t1]) continue;
                const uint64_t ek = (uint64_t(uint32_t(a)) << 32) | uint32_t(b);
                if (settled.count(ek)) continue;
                float za = zOf(a), zb = zOf(b), dev = 0, len = std::hypot(P[a][0] - P[b][0], P[a][1] - P[b][1]);
                if (len < 0.004f) { settled.insert(ek); continue; }
                Vertex mid{}; bool ok = true;
                for (float t : {0.25f, 0.75f, 0.5f}) {
                    P2 q{P[a][0] + t * (P[b][0] - P[a][0]), P[a][1] + t * (P[b][1] - P[a][1])};
                    if (!sample(q, mid)) { ok = false; break; }
                    dev = std::max(dev, std::fabs(mid.pos[2] - (za + t * (zb - za))));
                }
                if (!ok || dev < 0.00006f) { settled.insert(ek); continue; }
                int n = int(P.size()); P.push_back({mid.pos[0], mid.pos[1]}); fresh.push_back(mid);
                for (int t : {t0, t1}) {
                    Tri o = tr[t], x = o, y = o;
                    for (int k = 0; k < 3; ++k) { if (o[k] == a) x[k] = n; if (o[k] == b) y[k] = n; }
                    tr[t] = x; tr.push_back(y); used[t] = 1;
                }
                ++splits;
            }
            if (prof) std::fprintf(stderr, "          split pass %d: %d splits, %zu tris\n", pass, splits, tr.size());
            if (!splits) break;
            auto tf = std::chrono::high_resolution_clock::now();
            delaunayFlips(P, tr);
            tFlip += std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - tf).count();
        }
        if (prof) std::fprintf(stderr, "          flips %.1f ms\n", tFlip);
        mark("band split");
        add.insert(add.end(), tr.begin(), tr.end());
    }
    mark("bands");
    if (placed != rings.size()) return fail("kesim sacla örtüşmüyor");
    // write back
    std::vector<char> gone(nt, 0); int mat = -1;
    for (int t : behind) gone[size_t(t)] = 1;
    for (size_t i = 0; i < T.size(); ++i) if (hit[i]) { gone[cand[i]] = 1; if (mat < 0) mat = matOf[cand[i]]; }
    uint32_t base = uint32_t(p.verts.size());
    p.verts.insert(p.verts.end(), fresh.begin(), fresh.end());
    std::vector<uint32_t> idx; std::vector<Submesh> subs;
    for (auto& sm : p.submeshes) {
        Submesh ns{sm.material, uint32_t(idx.size()), 0};
        for (uint32_t i = 0; i < sm.indexCount; i += 3) {
            size_t t = (sm.firstIndex + i) / 3;
            if (!gone[t]) for (int k = 0; k < 3; ++k) idx.push_back(p.indices[3 * t + k]);
        }
        if (sm.material == mat) {
            for (auto& t : add) {
                uint32_t v[3];
                for (int k = 0; k < 3; ++k) v[k] = t[k] < int(nOld) ? rep[t[k]] : base + uint32_t(t[k] - int(nOld));
                if (face < 0) std::swap(v[1], v[2]);
                idx.insert(idx.end(), v, v + 3);
            }
            add.clear();
        }
        ns.indexCount = uint32_t(idx.size()) - ns.firstIndex;
        if (ns.indexCount) subs.push_back(ns);
    }
    p.indices.swap(idx); p.submeshes.swap(subs);
    mark("write");
    if (prof) std::fprintf(stderr, "        sheet: %zu candidates, %zu loop points\n", T.size(), [&] { size_t n = 0; for (auto& L : loops) n += L.size(); return n; }());
    return true;
}

bool cutSheet(Part& p, const std::vector<std::vector<P2>>& loops, int face, float zMin, std::vector<std::vector<float>>* loopZ, std::string* err) {
    return cutLayer(p, loops, face, zMin, loopZ, err, false);
}

bool cutBodyForLamp(Part& body, LampMount& m, std::string* err, const std::vector<int>& paint) {
    if (!m.ok) return false;
    static const bool prof = std::getenv("VG_PROF") != nullptr;
    auto tp = std::chrono::high_resolution_clock::now();
    auto mark = [&](const char* w) {
        if (!prof) return;
        auto t = std::chrono::high_resolution_clock::now();
        std::fprintf(stderr, "      lamp %-10s %6.1f ms\n", w, std::chrono::duration<double, std::milli>(t - tp).count());
        tp = t;
    };
    Part work = body;
    mark("copy");
    float zLow = 1e9f;
    for (auto& L : m.cut) for (auto& q : L) zLow = std::min(zLow, m.skin(q[0], q[1]));
    float zMin = zLow - 0.06f;
    m.correct(work, zMin - 0.1f);
    mark("correct");
    for (int side = 0; side < 2; ++side) {
        auto flip = [&](std::vector<std::vector<P2>> v) { if (side) for (auto& L : v) for (auto& q : L) q[0] = -q[0]; return v; };
        if (!cutSheet(work, flip(m.cut), +1, zMin, &m.skinZ[side], err) || !cutSheet(work, flip(m.cutInner), -1, zMin, nullptr, err)) { m.ok = false; return false; }
        double d = 0; size_t n = 0;
        for (size_t l = 0; l < m.cut.size(); ++l)
            for (size_t i = 0; i < m.cut[l].size(); ++i) { d += m.skinZ[side][l][i] - m.skin(m.cut[l][i][0], m.cut[l][i][1]); ++n; }
        m.dz[side] = float(d / double(std::max<size_t>(1, n)));
        // the sheet left standing round the opening
        float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
        for (auto& L : m.cut) for (auto& q : L) for (int c = 0; c < 2; ++c) { const float v = c || !side ? q[size_t(c)] : -q[0]; lo[c] = std::min(lo[c], v - 0.020f); hi[c] = std::max(hi[c], v + 0.020f); }
        m.sheet[side].clear();
        for (auto& sm : work.submeshes) {
            if (std::find(paint.begin(), paint.end(), sm.material) == paint.end()) continue;
            for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) {
                std::array<float, 9> t; for (int k = 0; k < 3; ++k) std::memcpy(&t[size_t(3 * k)], work.verts[work.indices[i + uint32_t(k)]].pos, 12);
                if (std::max({t[2], t[5], t[8]}) < zMin - 0.04f) continue;
                bool in = true; for (int c = 0; c < 2; ++c) in &= std::max({t[size_t(c)], t[size_t(3 + c)], t[size_t(6 + c)]}) > lo[c] && std::min({t[size_t(c)], t[size_t(3 + c)], t[size_t(6 + c)]}) < hi[c];
                if (in) m.sheet[side].push_back(t);
            }
        }
        mark(side ? "side R" : "side L");
    }
    body = std::move(work);
    return true;
}

namespace {
// Where the skin turns away steeply beside a lamp, the pocket's lip, laid out by depth behind the lamp's face, would come
// out through the paint: what stands above the sheet goes back under it, straight down through the sheet.
struct Tuck {
    static constexpr float kCell = 0.02f, kUnder = 0.0012f;
    const std::vector<std::array<float, 9>>& T;
    std::unordered_map<uint64_t, std::vector<uint32_t>> cell;
    static uint64_t key(int x, int y, int z) { return (uint64_t(uint32_t(x + 4096)) << 40) ^ (uint64_t(uint32_t(y + 4096)) << 20) ^ uint64_t(uint32_t(z + 4096)); }
    static int at(float v) { return int(std::floor(v / kCell)); }
    explicit Tuck(const std::vector<std::array<float, 9>>& t) : T(t) {
        for (size_t i = 0; i < T.size(); ++i) {
            int a[3], b[3]; for (size_t c = 0; c < 3; ++c) { a[c] = at(std::min({T[i][c], T[i][3 + c], T[i][6 + c]})); b[c] = at(std::max({T[i][c], T[i][3 + c], T[i][6 + c]})); }
            for (int x = a[0]; x <= b[0]; ++x) for (int y = a[1]; y <= b[1]; ++y) for (int z = a[2]; z <= b[2]; ++z) cell[key(x, y, z)].push_back(uint32_t(i));
        }
    }
    void operator()(float p[3]) const {
        float best = kCell, h = 0, n[3] = {0, 0, 0};
        for (int x = -1; x <= 1; ++x) for (int y = -1; y <= 1; ++y) for (int z = -1; z <= 1; ++z) {
            auto it = cell.find(key(at(p[0]) + x, at(p[1]) + y, at(p[2]) + z)); if (it == cell.end()) continue;
            for (uint32_t i : it->second) {
                const float* t = T[i].data(); const float u[3] = {t[3] - t[0], t[4] - t[1], t[5] - t[2]}, w[3] = {t[6] - t[0], t[7] - t[1], t[8] - t[2]}, r[3] = {p[0] - t[0], p[1] - t[1], p[2] - t[2]};
                float m[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]}; const float l = std::sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
                if (l < 1e-10f) continue;
                for (float& c : m) c /= l;
                const float d = r[0] * m[0] + r[1] * m[1] + r[2] * m[2]; if (std::fabs(d) >= best) continue;
                const float g[3] = {r[0] - d * m[0], r[1] - d * m[1], r[2] - d * m[2]};
                const float a = ((g[1] * w[2] - g[2] * w[1]) * m[0] + (g[2] * w[0] - g[0] * w[2]) * m[1] + (g[0] * w[1] - g[1] * w[0]) * m[2]) / l;
                const float b = ((u[1] * g[2] - u[2] * g[1]) * m[0] + (u[2] * g[0] - u[0] * g[2]) * m[1] + (u[0] * g[1] - u[1] * g[0]) * m[2]) / l;
                if (a < -0.02f || b < -0.02f || a + b > 1.02f) continue;
                best = std::fabs(d); h = d; for (int c = 0; c < 3; ++c) n[c] = m[c];
            }
        }
        if (best < kCell && h > -kUnder) for (int c = 0; c < 3; ++c) p[c] -= n[c] * (h + kUnder);
    }
};
}  // namespace

void lampParts(const LampMount& m, int side, int matBase, std::vector<Part>& out) {
    if (!m.ok) return;
    const Tuck tuck(m.sheet[side]);
    // rim of the pocket: exactly on the cut edge of the sheet
    std::map<std::array<int, 2>, float> rim;
    for (size_t l = 0; l < m.build->cutLines.size(); ++l)
        for (size_t i = 0; i < m.build->cutLines[l].size(); ++i) {
            auto& q = m.build->cutLines[l][i];
            rim[{int(std::lround(q[0] * 1e5)), int(std::lround(q[1] * 1e5))}] = m.skinZ[side][l][i];
        }
    for (const Part& src : m.build->mesh.parts) {
        Part p = src;
        bool bay = p.name.compare(0, 4, "Bay_") == 0;
        if (side && p.name.size() > 2 && p.name.compare(p.name.size() - 2, 2, "_L") == 0) p.name.back() = 'R';
        for (auto& sm : p.submeshes) sm.material += matBase;
        for (auto& v : p.verts) {
            float q[3] = {v.pos[0], v.pos[1], v.pos[2]}, n[3] = {v.nrm[0], v.nrm[1], v.nrm[2]};
            if (bay) {   // the lip behind the sheet goes a little deeper than in the workshop: real metal is 10 mm thick
                float d = m.build->faceZ(q[0], q[1]) - q[2];
                if (d > 1e-5f) { d += 0.0045f * std::exp(-d / 0.012f); float t[3] = {q[0], q[1], m.build->faceZ(q[0], q[1]) - d}; m.place(t, n, side, v.pos, v.nrm); }
                else m.place(q, n, side, v.pos, v.nrm);
            } else m.place(q, n, side, v.pos, v.nrm);
            if (bay && m.build->faceZ(q[0], q[1]) - q[2] > 1e-5f && m.build->faceZ(q[0], q[1]) - q[2] < 0.050f) tuck(v.pos);
            if (bay && std::fabs(q[2] - m.build->faceZ(q[0], q[1])) < 1e-5f) {
                int kx = int(std::lround(q[0] * 1e5)), ky = int(std::lround(q[1] * 1e5));
                bool ok = false;
                for (int a = -1; a <= 1 && !ok; ++a) for (int b = -1; b <= 1 && !ok; ++b) {
                    auto it = rim.find({kx + a, ky + b});
                    if (it != rim.end()) { v.pos[2] = it->second; ok = true; }
                }
            }
        }
        if (side) for (size_t i = 0; i + 2 < p.indices.size(); i += 3) std::swap(p.indices[i + 1], p.indices[i + 2]);
        out.push_back(std::move(p));
    }
}

}  // namespace vg
