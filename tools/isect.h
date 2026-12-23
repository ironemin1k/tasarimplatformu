// Triangle-triangle intersection counter used to measure "parts poking
// through each other". Header only, no dependencies.
//
// Every triangle carries an object id. A pair counts when the two triangles
// belong to different objects, share no vertex position, and one triangle's
// edge passes through the other's interior by more than `eps` (touching and
// coplanar contact do not count). Pairs inside one object are counted
// separately (self intersections).
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include <map>
#include <algorithm>

namespace isect {

struct P3 { float x, y, z; };
static inline P3 sub(P3 a, P3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static inline P3 crs(P3 a, P3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static inline float dt(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

struct Tri { P3 v[3]; int obj; };

struct Soup {
    std::vector<Tri> tris;
    std::vector<std::string> names;
    int addObject(const std::string& n) { names.push_back(n); return (int)names.size() - 1; }
};

// segment p->q crosses triangle t strictly (both endpoints clearly on
// opposite sides and the hit point clearly inside)
static inline bool segHits(P3 p, P3 q, const Tri& t, float eps, P3* out = nullptr) {
    P3 n = crs(sub(t.v[1], t.v[0]), sub(t.v[2], t.v[0]));
    float nl = std::sqrt(dt(n, n));
    if (nl < 1e-12f) return false;
    n = {n.x / nl, n.y / nl, n.z / nl};
    float dp = dt(n, sub(p, t.v[0])), dq = dt(n, sub(q, t.v[0]));
    if (!((dp > eps && dq < -eps) || (dp < -eps && dq > eps))) return false;
    float s = dp / (dp - dq);
    P3 h = {p.x + (q.x - p.x) * s, p.y + (q.y - p.y) * s, p.z + (q.z - p.z) * s};
    for (int i = 0; i < 3; i++) {
        P3 a = t.v[i], b = t.v[(i + 1) % 3];
        P3 e = sub(b, a);
        P3 c = crs(e, sub(h, a));
        float el = std::sqrt(dt(e, e));
        if (el < 1e-12f) return false;
        if (dt(c, n) / el < eps) return false;  // distance inside edge must exceed eps
    }
    if (out) *out = h;
    return true;
}

static inline bool sharesVertex(const Tri& a, const Tri& b, float e2) {
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            P3 d = sub(a.v[i], b.v[j]);
            if (dt(d, d) < e2) return true;
        }
    return false;
}

static inline bool triHit(const Tri& a, const Tri& b, float eps, P3* h = nullptr) {
    for (int i = 0; i < 3; i++)
        if (segHits(a.v[i], a.v[(i + 1) % 3], b, eps, h) || segHits(b.v[i], b.v[(i + 1) % 3], a, eps, h))
            return true;
    return false;
}

struct Result {
    size_t crossPairs = 0, selfPairs = 0;
    std::map<std::pair<int, int>, size_t> byPair;  // object pair -> count
    struct Hit { P3 p; int a, b; uint32_t ta, tb; };
    std::vector<Hit> hits;                          // cross-object hit points
    std::vector<Hit> selfHits;                      // hit points inside one object
};

// cell: grid cell size in metres; eps: penetration tolerance in metres
static inline Result count(const Soup& s, float cell = 0.03f, float eps = 0.0005f, bool self = true) {
    struct Key { int x, y, z; bool operator==(const Key& o) const { return x == o.x && y == o.y && z == o.z; } };
    struct KH { size_t operator()(const Key& k) const { return (size_t)k.x * 73856093u ^ (size_t)k.y * 19349663u ^ (size_t)k.z * 83492791u; } };
    std::unordered_map<Key, std::vector<uint32_t>, KH> grid;
    auto lo = [&](float v) { return (int)std::floor(v / cell); };
    std::vector<int> bb(s.tris.size() * 6);
    // A grid cell can contain hundreds of adjacent optical surfaces. Reject
    // disjoint triangle bounds before running six segment/triangle tests.
    struct Bounds { float lo[3], hi[3]; };
    std::vector<Bounds> bounds(s.tris.size());
    for (size_t i = 0; i < s.tris.size(); i++) {
        const Tri& t = s.tris[i];
        float mn[3] = {1e9f, 1e9f, 1e9f}, mx[3] = {-1e9f, -1e9f, -1e9f};
        for (int k = 0; k < 3; k++) {
            float c[3] = {t.v[k].x, t.v[k].y, t.v[k].z};
            for (int a = 0; a < 3; a++) { mn[a] = std::min(mn[a], c[a]); mx[a] = std::max(mx[a], c[a]); }
        }
        int* B = &bb[i * 6];
        for (int a=0; a<3; ++a) {
            bounds[i].lo[a]=mn[a]-1e-6f;
            bounds[i].hi[a]=mx[a]+1e-6f;
        }
        for (int a = 0; a < 3; a++) { B[a] = lo(mn[a]); B[3 + a] = lo(mx[a]); }
        if ((B[3] - B[0] + 1) * (B[4] - B[1] + 1) * (B[5] - B[2] + 1) > (1 << 20)) continue;  // broken triangle (kilometres long)
        for (int x = B[0]; x <= B[3]; x++)
            for (int y = B[1]; y <= B[4]; y++)
                for (int z = B[2]; z <= B[5]; z++) grid[{x, y, z}].push_back((uint32_t)i);
    }
    Result r;
    float e2 = 1e-10f;
    for (auto& kv : grid) {
        auto& v = kv.second;
        for (size_t i = 0; i < v.size(); i++)
            for (size_t j = i + 1; j < v.size(); j++) {
                uint32_t a = v[i], b = v[j];
                const Tri &A = s.tris[a], &B = s.tris[b];
                bool same = A.obj == B.obj;
                if (same && !self) continue;
                // test each pair once: only in the min cell of the bbox overlap
                const int *BA = &bb[a * 6], *BB = &bb[b * 6];
                Key k{std::max(BA[0], BB[0]), std::max(BA[1], BB[1]), std::max(BA[2], BB[2])};
                if (!(k == kv.first)) continue;
                const auto &p=bounds[a], &q=bounds[b];
                if (p.hi[2]<q.lo[2] || q.hi[2]<p.lo[2] || p.hi[1]<q.lo[1] ||
                    q.hi[1]<p.lo[1] || p.hi[0]<q.lo[0] || q.hi[0]<p.lo[0]) continue;
                if (sharesVertex(A, B, e2)) continue;
                P3 hp;
                if (!triHit(A, B, eps, &hp)) continue;
                if (same) { r.selfPairs++; r.selfHits.push_back({hp, A.obj, B.obj, std::min(a, b), std::max(a, b)}); }
                else {
                    r.crossPairs++;
                    r.hits.push_back({hp, A.obj, B.obj, std::min(a, b), std::max(a, b)});
                    r.byPair[{std::min(A.obj, B.obj), std::max(A.obj, B.obj)}]++;
                }
            }
    }
    return r;
}


// Visibility of hit points: orthographic depth buffers from `views` directions
// spread over the sphere. Objects flagged in `seeThrough` (glass) do not
// occlude. A point counts as visible when it is within `tol` of the front
// surface in at least one view, i.e. a viewer outside the car can see it.
// maxUp: skip views that look up at the car more steeply than this (d.y > maxUp); a car stands
// on the ground, so a viewer below it does not exist. 1 keeps every view.
static inline std::vector<char> visible(const Soup& s, const std::vector<Result::Hit>& hits,
                                        const std::vector<char>& seeThrough, int views = 96, int res = 900, float tol = 0.004f,
                                        float maxUp = 1.f) {
    std::vector<char> vis(hits.size(), 0);
    float mn[3] = {1e9f, 1e9f, 1e9f}, mx[3] = {-1e9f, -1e9f, -1e9f};
    for (auto& t : s.tris) for (auto& v : t.v) { float c[3] = {v.x, v.y, v.z}; for (int a = 0; a < 3; a++) { mn[a] = std::min(mn[a], c[a]); mx[a] = std::max(mx[a], c[a]); } }
    P3 ctr = {(mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, (mn[2] + mx[2]) / 2};
    float rad = 0.5f * std::sqrt((mx[0]-mn[0])*(mx[0]-mn[0]) + (mx[1]-mn[1])*(mx[1]-mn[1]) + (mx[2]-mn[2])*(mx[2]-mn[2]));
    std::vector<float> zb((size_t)res * res);
    for (int vi = 0; vi < views; vi++) {
        // fibonacci sphere
        float yy = 1 - 2 * (vi + 0.5f) / views, rr = std::sqrt(std::max(0.f, 1 - yy * yy)), ph = vi * 2.39996323f;
        P3 d = {rr * std::cos(ph), yy, rr * std::sin(ph)};          // view direction (towards the car)
        if (d.y > maxUp) continue;
        P3 up = std::fabs(d.y) > 0.9f ? P3{1, 0, 0} : P3{0, 1, 0};
        P3 ax = crs(up, d); float l = std::sqrt(dt(ax, ax)); ax = {ax.x / l, ax.y / l, ax.z / l};
        P3 ay = crs(d, ax);
        auto proj = [&](P3 p, float& u, float& v, float& z) {
            P3 q = sub(p, ctr);
            u = (dt(q, ax) / rad * 0.5f + 0.5f) * res; v = (dt(q, ay) / rad * 0.5f + 0.5f) * res; z = dt(q, d);
        };
        std::fill(zb.begin(), zb.end(), 1e9f);
        for (auto& t : s.tris) {
            if (seeThrough[t.obj]) continue;
            float u[3], v[3], z[3];
            for (int k = 0; k < 3; k++) proj(t.v[k], u[k], v[k], z[k]);
            int x0 = std::max(0, (int)std::floor(std::min({u[0], u[1], u[2]}))), x1 = std::min(res - 1, (int)std::ceil(std::max({u[0], u[1], u[2]})));
            int y0 = std::max(0, (int)std::floor(std::min({v[0], v[1], v[2]}))), y1 = std::min(res - 1, (int)std::ceil(std::max({v[0], v[1], v[2]})));
            float area = (u[1] - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (v[1] - v[0]);
            if (std::fabs(area) < 1e-9f) continue;
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    float px = x + 0.5f, py = y + 0.5f;
                    float w0 = ((u[1] - px) * (v[2] - py) - (u[2] - px) * (v[1] - py)) / area;
                    float w1 = ((u[2] - px) * (v[0] - py) - (u[0] - px) * (v[2] - py)) / area;
                    float w2 = 1 - w0 - w1;
                    if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                    float zz = w0 * z[0] + w1 * z[1] + w2 * z[2];
                    float& b = zb[(size_t)y * res + x];
                    if (zz < b) b = zz;
                }
        }
        for (size_t i = 0; i < hits.size(); i++) {
            if (vis[i]) continue;
            float u, v, z; proj(hits[i].p, u, v, z);
            int x = (int)u, y = (int)v;
            if (x < 0 || y < 0 || x >= res || y >= res) continue;
            // nearest depth in a 3x3 neighbourhood (thin features)
            float best = 1e9f;
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                int xx = x + dx, yy2 = y + dy;
                if (xx < 0 || yy2 < 0 || xx >= res || yy2 >= res) continue;
                best = std::min(best, zb[(size_t)yy2 * res + xx]);
            }
            if (z <= best + tol) vis[i] = 1;
        }
    }
    return vis;
}

}  // namespace isect
