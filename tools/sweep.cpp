// sweep - assembles every body with random and extreme slider settings and checks each
// result against the factory car, triangle by triangle:
//   flipped    triangles at least 0.5 mm across whose facing turned over by more than 0.2 mm
//              (a fold); slivers thinner than that which turn are counted but cannot be seen
//   stretch    edges longer than 3x or shorter than 0.3x their factory length
//   gaps       vertices that touched in the factory car (seams, glass in its seal) and
//              moved apart by more than 0.5 mm
//   crossings  places (1 cm cells) where two parts pass through each other and did not
//              within 2 cm in the factory car; 3 or more cells for a pair fail
//   ground     body lower than 2 cm off the ground
// Exit code 1 when any setting fails.
//   sweep <kit.vkit> [random per body (default 12)] [lod (default 1)] [seed] [--csv out.csv]
#include "../core/vehgen.h"
#include "isect.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <tuple>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>
using namespace vg;

struct Flat {                       // all triangles of a car, in assembly order
    std::vector<float> pos;         // xyz per vertex
    std::vector<float> rest;        // xyz per vertex before shaping (body parts; wheels: = pos)
    std::vector<uint32_t> tri;      // 3 per triangle (into pos)
    std::vector<int> triObj;        // object per triangle (part/material)
    std::vector<std::string> objName;
    float minBodyY = 1e9f;
};

// objects are numbered by name for the whole run: the grille and the lamps have more or fewer pieces from one
// setting to the next, and a number that shifts would compare a part with some other part
static std::map<std::string, int> gObjId;
static std::vector<std::string> gObjName;
static int objectId(const std::string& n) {
    auto it = gObjId.emplace(n, int(gObjName.size()));
    if (it.second) gObjName.push_back(n);
    return it.first->second;
}
// parts that are placed as one rigid drawing of their own (checked by lamptest and fittest)
static int assembly(const std::string& n) {
    if (n.find("Headlamp") != std::string::npos) return n.find("_R/") != std::string::npos ? 2 : 1;
    return n.find("Grille_") == 0 || n.find("Bay_Grille") == 0 ? 3 : 0;
}

static Flat flattenCar(const VehicleMesh& m) {
    Flat f;
    auto add = [&](const Part& p, bool mir, const float* off, const std::string& tag, bool body) {
        uint32_t base = uint32_t(f.pos.size() / 3);
        for (size_t i = 0; i < p.verts.size(); ++i) {
            const Vertex& v = p.verts[i];
            float x = mir ? -v.pos[0] : v.pos[0], y = v.pos[1], z = v.pos[2];
            if (off) { x += off[0]; y += off[1]; z += off[2]; }
            f.pos.push_back(x); f.pos.push_back(y); f.pos.push_back(z);
            if (body && p.restPos.size() == p.verts.size() * 3) for (int c = 0; c < 3; ++c) f.rest.push_back(p.restPos[3 * i + c]);
            else {   // wheels: their own frame (a crossing inside a wheel moves with the wheel), apart per wheel
                float wx = (mir ? -v.pos[0] : v.pos[0]) + 10.f * float(tag.empty() ? 0 : tag[2] == 'L' ? 1 : 2) + (tag.size() > 1 && tag[1] == 'R' ? 20.f : 0.f);
                f.rest.push_back(wx); f.rest.push_back(v.pos[1]); f.rest.push_back(v.pos[2]);
            }
            if (body) f.minBodyY = std::min(f.minBodyY, y);
        }
        for (auto& sm : p.submeshes) {
            int ob = objectId(tag + p.name + "/" + m.materials[sm.material].name);
            for (uint32_t i = 0; i < sm.indexCount; i += 3) {
                for (int k = 0; k < 3; ++k) {
                    uint32_t a = p.indices[sm.firstIndex + i + k];
                    f.tri.push_back(base + a);
                }
                if (mir) std::swap(f.tri[f.tri.size() - 1], f.tri[f.tri.size() - 2]);
                f.triObj.push_back(ob);
            }
        }
    };
    for (auto& p : m.parts) add(p, false, nullptr, "", true);
    static const char* wn[4] = {"WFL:", "WFR:", "WRL:", "WRR:"};
    for (int k = 0; k < 4; ++k)
        for (auto& p : (m.wheels[k].front || m.wheelRear.empty()) ? m.wheel : m.wheelRear) add(p, m.wheels[k].leftSide, m.wheels[k].pos, wn[k], false);
    f.objName = gObjName;
    return f;
}

static isect::Soup soupOf(const Flat& f) {
    isect::Soup s;
    s.names = f.objName;
    s.tris.resize(f.triObj.size());
    for (size_t t = 0; t < f.triObj.size(); ++t) {
        s.tris[t].obj = f.triObj[t];
        for (int k = 0; k < 3; ++k) { const float* p = &f.pos[3 * f.tri[3 * t + k]]; s.tris[t].v[k] = {p[0], p[1], p[2]}; }
    }
    return s;
}

// crossings are compared as 1 cm cells per object pair, so splitting triangles does not
// count as new crossings
struct CellKey { int a, b, x, y, z; bool operator==(const CellKey& o) const { return a == o.a && b == o.b && x == o.x && y == o.y && z == o.z; } };
struct CellHash { size_t operator()(const CellKey& k) const { return size_t(k.a) * 1315423911u ^ size_t(k.b) * 2654435761u ^ size_t(k.x) * 73856093u ^ size_t(k.y) * 19349663u ^ size_t(k.z) * 83492791u; } };
using CellSet = std::unordered_map<CellKey, int, CellHash>;
static CellKey cellOf(const isect::Result::Hit& h) {
    int a = std::min(h.a, h.b), b = std::max(h.a, h.b);
    return {a, b, int(std::floor(h.p.x * 100)), int(std::floor(h.p.y * 100)), int(std::floor(h.p.z * 100))};
}
// where a crossing sits on the unshaped car (body: factory position, wheels: their own frame):
// the shaping moves both parts, and a crossing the factory car already had moves with them
static void toRest(const Flat& f, isect::Result::Hit& h) {
    // barycentric position on whichever of the two triangles is better shaped (a sliver gives
    // an unstable answer)
    float best = -1, bu = 0, bw = 0; uint32_t bt = h.ta;
    for (uint32_t t : {h.ta, h.tb}) {
        const uint32_t* T = &f.tri[3 * size_t(t)];
        const float *a = &f.pos[3 * T[0]], *b = &f.pos[3 * T[1]], *c = &f.pos[3 * T[2]];
        float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]}, q[3] = {h.p.x - a[0], h.p.y - a[1], h.p.z - a[2]};
        float d11 = e1[0] * e1[0] + e1[1] * e1[1] + e1[2] * e1[2], d12 = e1[0] * e2[0] + e1[1] * e2[1] + e1[2] * e2[2], d22 = e2[0] * e2[0] + e2[1] * e2[1] + e2[2] * e2[2];
        float q1 = q[0] * e1[0] + q[1] * e1[1] + q[2] * e1[2], q2 = q[0] * e2[0] + q[1] * e2[1] + q[2] * e2[2];
        float den = d11 * d22 - d12 * d12;
        float quality = (d11 > 0 && d22 > 0) ? den / (d11 * d22) : 0;   // sin^2 of the corner angle
        if (quality <= best || std::fabs(den) <= 1e-20f) continue;
        best = quality; bt = t;
        bu = (d22 * q1 - d12 * q2) / den; bw = (d11 * q2 - d12 * q1) / den;
    }
    if (best < 0) return;
    const uint32_t* T = &f.tri[3 * size_t(bt)];
    const float *ra = &f.rest[3 * T[0]], *rb = &f.rest[3 * T[1]], *rc = &f.rest[3 * T[2]];
    h.p = {ra[0] + bu * (rb[0] - ra[0]) + bw * (rc[0] - ra[0]), ra[1] + bu * (rb[1] - ra[1]) + bw * (rc[1] - ra[1]), ra[2] + bu * (rb[2] - ra[2]) + bw * (rc[2] - ra[2])};
}

struct Base {                                     // factory reference for one body
    Flat f;
    CellSet cells;                                // crossing cells in the factory car, grown by 2 cm
    CellSet layers;                               // cells where two parts lie on top of each other (< 1 mm)
    std::map<std::pair<int, int>, size_t> pairs;
};

// cells where a vertex of one part lies within 1 mm of a triangle of another part: surfaces
// that overlap in the factory car (the model draws one over the other). Any shaping that is not
// exactly rigid changes which one wins there, so a crossing in such a cell is the model's own.
static void markLayers(const Flat& f, CellSet& out) {
    const float G = 0.02f, D = 0.001f;
    struct K { int x, y, z; bool operator==(const K& o) const { return x == o.x && y == o.y && z == o.z; } };
    struct H { size_t operator()(const K& k) const { return size_t(k.x) * 73856093u ^ size_t(k.y) * 19349663u ^ size_t(k.z) * 83492791u; } };
    std::unordered_map<K, std::vector<uint32_t>, H> grid;
    size_t nt = f.triObj.size();
    for (uint32_t t = 0; t < nt; ++t) {
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        for (int k = 0; k < 3; ++k) for (int c = 0; c < 3; ++c) { float v = f.pos[3 * f.tri[3 * t + k] + c]; lo[c] = std::min(lo[c], v); hi[c] = std::max(hi[c], v); }
        for (int x = int(std::floor((lo[0] - D) / G)); x <= int(std::floor((hi[0] + D) / G)); ++x)
            for (int y = int(std::floor((lo[1] - D) / G)); y <= int(std::floor((hi[1] + D) / G)); ++y)
                for (int z = int(std::floor((lo[2] - D) / G)); z <= int(std::floor((hi[2] + D) / G)); ++z) grid[{x, y, z}].push_back(t);
    }
    std::vector<int> vObj(f.pos.size() / 3, -1);
    for (uint32_t t = 0; t < nt; ++t) for (int k = 0; k < 3; ++k) vObj[f.tri[3 * t + k]] = f.triObj[t];
    auto dist2 = [&](const float* p, uint32_t t) {   // point - triangle squared distance
        const float *a = &f.pos[3 * f.tri[3 * t]], *b = &f.pos[3 * f.tri[3 * t + 1]], *c = &f.pos[3 * f.tri[3 * t + 2]];
        float ab[3], ac[3], ap[3];
        for (int i = 0; i < 3; ++i) { ab[i] = b[i] - a[i]; ac[i] = c[i] - a[i]; ap[i] = p[i] - a[i]; }
        auto dot = [](const float* u, const float* v) { return u[0] * v[0] + u[1] * v[1] + u[2] * v[2]; };
        float d1 = dot(ab, ap), d2 = dot(ac, ap);
        float q[3];
        auto at = [&](float u, float w) { for (int i = 0; i < 3; ++i) q[i] = a[i] + u * ab[i] + w * ac[i]; };
        float bp[3] = {p[0] - b[0], p[1] - b[1], p[2] - b[2]}, cp[3] = {p[0] - c[0], p[1] - c[1], p[2] - c[2]};
        float d3 = dot(ab, bp), d4 = dot(ac, bp), d5 = dot(ab, cp), d6 = dot(ac, cp);
        float va = d3 * d6 - d5 * d4, vb = d5 * d2 - d1 * d6, vc = d1 * d4 - d3 * d2;
        if (d1 <= 0 && d2 <= 0) at(0, 0);
        else if (d3 >= 0 && d4 <= d3) at(1, 0);
        else if (vc <= 0 && d1 >= 0 && d3 <= 0) at(d1 / (d1 - d3), 0);
        else if (d6 >= 0 && d5 <= d6) at(0, 1);
        else if (vb <= 0 && d2 >= 0 && d6 <= 0) at(0, d2 / (d2 - d6));
        else if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) { float w = (d4 - d3) / ((d4 - d3) + (d5 - d6)); for (int i = 0; i < 3; ++i) q[i] = b[i] + w * (c[i] - b[i]); }
        else { float den = 1 / (va + vb + vc); at(vb * den, vc * den); }
        float d[3] = {p[0] - q[0], p[1] - q[1], p[2] - q[2]};
        return dot(d, d);
    };
    // sample every triangle at about 1 cm, so big triangles that touch in their middle count too
    for (uint32_t t = 0; t < nt; ++t) {
        const float *a = &f.pos[3 * f.tri[3 * t]], *b = &f.pos[3 * f.tri[3 * t + 1]], *c = &f.pos[3 * f.tri[3 * t + 2]];
        const float *ra = &f.rest[3 * f.tri[3 * t]], *rb = &f.rest[3 * f.tri[3 * t + 1]], *rc = &f.rest[3 * f.tri[3 * t + 2]];
        float L = 0;
        const float* P[3] = {a, b, c};
        for (int k = 0; k < 3; ++k) { const float *x = P[k], *y = P[(k + 1) % 3]; L = std::max(L, std::sqrt((x[0] - y[0]) * (x[0] - y[0]) + (x[1] - y[1]) * (x[1] - y[1]) + (x[2] - y[2]) * (x[2] - y[2]))); }
        int n = std::min(64, 1 + int(L / 0.01f));
        int o = f.triObj[t];
        for (int i = 0; i <= n; ++i) for (int j = 0; i + j <= n; ++j) {
            float u = float(i) / n, w = float(j) / n;
            float p[3], r[3];
            for (int k = 0; k < 3; ++k) { p[k] = a[k] + u * (b[k] - a[k]) + w * (c[k] - a[k]); r[k] = ra[k] + u * (rb[k] - ra[k]) + w * (rc[k] - ra[k]); }
            auto it = grid.find({int(std::floor(p[0] / G)), int(std::floor(p[1] / G)), int(std::floor(p[2] / G))});
            if (it == grid.end()) continue;
            for (uint32_t t2 : it->second) {
                int o2 = f.triObj[t2];
                if (o2 == o) continue;
                if (dist2(p, t2) > D * D) continue;
                int lo = std::min(o, o2), hi = std::max(o, o2);
                int cx = int(std::floor(r[0] * 100)), cy = int(std::floor(r[1] * 100)), cz = int(std::floor(r[2] * 100));
                for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy) for (int dz = -1; dz <= 1; ++dz) out[{lo, hi, cx + dx, cy + dy, cz + dz}] = 1;
            }
        }
    }
    (void)vObj;
}

static Base makeBase(const Kit& kit, const Spec& s, const GenOptions& o) {
    Base b;
    b.f = flattenCar(assemble(kit, s, o));
    auto r = isect::count(soupOf(b.f), 0.03f, 0.0005f, false);
    b.pairs = r.byPair;
    markLayers(b.f, b.layers);
    isect::Soup soup = soupOf(b.f);
    for (auto h0 : r.hits) {
        // the whole crossing segment of the two triangles, not only the one point the test
        // reports: a big factory triangle crosses its neighbour along a line
        const isect::Tri &A = soup.tris[h0.ta], &B = soup.tris[h0.tb];
        std::vector<isect::P3> pts;
        for (int e = 0; e < 3; ++e) {
            isect::P3 q;
            if (isect::segHits(A.v[e], A.v[(e + 1) % 3], B, 0.f, &q)) pts.push_back(q);
            if (isect::segHits(B.v[e], B.v[(e + 1) % 3], A, 0.f, &q)) pts.push_back(q);
        }
        pts.push_back(h0.p);
        isect::P3 p0 = pts[0], p1 = pts[0];
        float best = -1;
        for (auto& u : pts) for (auto& w : pts) { float d = (u.x - w.x) * (u.x - w.x) + (u.y - w.y) * (u.y - w.y) + (u.z - w.z) * (u.z - w.z); if (d > best) { best = d; p0 = u; p1 = w; } }
        int n = 1 + int(std::sqrt(best) / 0.005f);
        for (int i = 0; i <= n; ++i) {
            float t = float(i) / n;
            isect::Result::Hit h = h0;
            h.p = {p0.x + t * (p1.x - p0.x), p0.y + t * (p1.y - p0.y), p0.z + t * (p1.z - p0.z)};
            toRest(b.f, h);
            CellKey k = cellOf(h);
            for (int dx = -2; dx <= 2; ++dx) for (int dy = -2; dy <= 2; ++dy) for (int dz = -2; dz <= 2; ++dz)
                b.cells[{k.a, k.b, k.x + dx, k.y + dy, k.z + dz}] = 1;
        }
    }
    return b;
}

struct Verdict {
    size_t wheelCells = 0;   // new crossings between two parts of one wheel (not a failure, see judge)
    size_t layerCells = 0;   // crossings where the factory car already has two surfaces on top of each other
    size_t slivers = 0;   // turned triangles of any depth (most are slivers thinner than 0.2 mm)
    float maxFold = 0;
    size_t flipped = 0, stretched = 0, newPairs = 0, morePairs = 0, crossNew = 0;
    float maxStretch = 1, minStretch = 1, maxGap = 0, minY = 0, scale = 1;
    std::string worstPair;
    bool fail() const { return flipped || stretched || newPairs || morePairs || maxGap > 0.0005f || minY < 0.02f; }
};

static Verdict judge(const Base& b, const Flat& f) {
    Verdict v;
    v.minY = f.minBodyY;
    (void)b;
    size_t nt = f.triObj.size();
    for (size_t t = 0; t < nt; ++t) {
        const uint32_t* T = &f.tri[3 * t];
        float n0[3], n1[3];
        auto nrm = [&](const std::vector<float>& P, float* n) {
            const float *a = &P[3 * T[0]], *bb = &P[3 * T[1]], *c = &P[3 * T[2]];
            float e1[3] = {bb[0] - a[0], bb[1] - a[1], bb[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
            n[0] = e1[1] * e2[2] - e1[2] * e2[1]; n[1] = e1[2] * e2[0] - e1[0] * e2[2]; n[2] = e1[0] * e2[1] - e1[1] * e2[0];
            return std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        };
        float l0 = nrm(f.rest, n0), l1 = nrm(f.pos, n1); (void)l1;
        float dp = n0[0] * n1[0] + n0[1] * n1[1] + n0[2] * n1[2];
        float lmax0 = 0;
        for (int e = 0; e < 3; ++e) {
            const float *a0 = &f.rest[3 * T[e]], *b0 = &f.rest[3 * T[(e + 1) % 3]];
            lmax0 = std::max(lmax0, std::sqrt((a0[0] - b0[0]) * (a0[0] - b0[0]) + (a0[1] - b0[1]) * (a0[1] - b0[1]) + (a0[2] - b0[2]) * (a0[2] - b0[2])));
        }
        bool sliver = lmax0 <= 0 || l0 / lmax0 < 0.0005f;   // thinner than 0.5 mm across in the factory car
        if (l0 > 1e-10f && dp <= 0) {
            // how far the fold goes: signed height of the turned triangle over its longest edge
            float lmax = 0;
            for (int e = 0; e < 3; ++e) {
                const float *a1 = &f.pos[3 * T[e]], *b1 = &f.pos[3 * T[(e + 1) % 3]];
                lmax = std::max(lmax, std::sqrt((a1[0] - b1[0]) * (a1[0] - b1[0]) + (a1[1] - b1[1]) * (a1[1] - b1[1]) + (a1[2] - b1[2]) * (a1[2] - b1[2])));
            }
            float depth = lmax > 0 ? -dp / l0 / lmax : 0;   // metres the fold reaches past the opposite edge
            v.slivers++;
            v.maxFold = std::max(v.maxFold, depth);
            if (depth > 0.0002f && !sliver) {
                v.flipped++;
                if (std::getenv("SWEEP_DEBUG")) {   // where the fold is: factory position and part
                    const float* a = &f.rest[3 * T[0]];
                    std::printf("    fold %.2f mm at (%.3f %.3f %.3f) %s\n", depth * 1000, a[0], a[1], a[2], f.objName[f.triObj[t]].c_str());
                }
            }
        }
        for (int e = 0; e < 3; ++e) {
            const float *a0 = &f.rest[3 * T[e]], *b0 = &f.rest[3 * T[(e + 1) % 3]];
            const float *a1 = &f.pos[3 * T[e]], *b1 = &f.pos[3 * T[(e + 1) % 3]];
            float d0 = std::sqrt((a0[0] - b0[0]) * (a0[0] - b0[0]) + (a0[1] - b0[1]) * (a0[1] - b0[1]) + (a0[2] - b0[2]) * (a0[2] - b0[2]));
            if (d0 < 2e-4f) continue;
            float d1 = std::sqrt((a1[0] - b1[0]) * (a1[0] - b1[0]) + (a1[1] - b1[1]) * (a1[1] - b1[1]) + (a1[2] - b1[2]) * (a1[2] - b1[2]));
            float r = d1 / d0;
            v.maxStretch = std::max(v.maxStretch, r); v.minStretch = std::min(v.minStretch, r);
            if (r > 3.f || r < 0.3f) v.stretched++;
        }
    }
    // seams: vertices that coincided before shaping (0.05 mm) must still coincide
    {
        struct K { long long x, y, z; bool operator==(const K& o) const { return x == o.x && y == o.y && z == o.z; } };
        struct H { size_t operator()(const K& k) const { return size_t(k.x * 73856093LL ^ k.y * 19349663LL ^ k.z * 83492791LL); } };
        std::unordered_map<K, uint32_t, H> first;
        size_t nv = f.pos.size() / 3;
        for (uint32_t i = 0; i < nv; ++i) {
            const float* r = &f.rest[3 * i];
            K k{std::llround(r[0] * 2e4), std::llround(r[1] * 2e4), std::llround(r[2] * 2e4)};
            auto it = first.find(k);
            if (it == first.end()) { first[k] = i; continue; }
            const float *p0 = &f.pos[3 * it->second], *p = &f.pos[3 * i];
            float d = std::sqrt((p[0] - p0[0]) * (p[0] - p0[0]) + (p[1] - p0[1]) * (p[1] - p0[1]) + (p[2] - p0[2]) * (p[2] - p0[2]));
            v.maxGap = std::max(v.maxGap, d);
        }
    }
    // crossings: 1 cm cells where two objects pass through each other that were not crossing
    // (within 2 cm) in the factory car. A pair counts as a new crossing from 3 cells on.
    auto r = isect::count(soupOf(f), 0.03f, 0.0005f, false);
    std::map<std::pair<int, int>, std::set<std::tuple<int, int, int>>> fresh;
    for (auto h : r.hits) {
        toRest(f, h);
        CellKey k = cellOf(h);
        if (b.cells.count(k)) continue;
        if (b.layers.count(k)) { v.layerCells++; continue; }   // the model's own overlapping surfaces
        fresh[{k.a, k.b}].insert({k.x, k.y, k.z});
    }
    size_t worst = 0;
    if (std::getenv("SWEEP_DUMP"))
        for (auto& kv : fresh) if (!kv.second.empty()) {
            int n = 0;
            for (auto& c : kv.second) if (n++ % 25 == 0) std::printf("      %s x %s @ %.2f %.2f %.2f\n", f.objName[kv.first.first].c_str(), f.objName[kv.first.second].c_str(), std::get<0>(c) / 100.f, std::get<1>(c) / 100.f, std::get<2>(c) / 100.f);
        }
    for (auto& kv : fresh) {
        const std::string &na = f.objName[kv.first.first], &nb = f.objName[kv.first.second];
        if (na.size() > 4 && nb.size() > 4 && na[3] == ':' && na.compare(0, 4, nb, 0, 4) == 0) {
            // inside one wheel: the rim is scaled for the rim size slider and its spokes are
            // pulled clear of the caliper; rim against caliper is checked by isect_kit
            v.wheelCells += kv.second.size();
            continue;
        }
        if (assembly(na) && assembly(na) == assembly(nb)) continue;
        v.crossNew += kv.second.size();
        if (kv.second.size() < 3) continue;
        bool touched = b.pairs.count(kv.first) || b.pairs.count({kv.first.second, kv.first.first});
        (touched ? v.morePairs : v.newPairs)++;
        if (kv.second.size() > worst) {
            worst = kv.second.size();
            v.worstPair = f.objName[kv.first.first] + " x " + f.objName[kv.first.second] + " (" + std::to_string(worst) + " cm2)";
        }
    }
    return v;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "sweep <kit.vkit> [random per body] [lod] [seed] [--csv out.csv]\n"); return 2; }
    std::string err;
    auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::fprintf(stderr, "%s\n", err.c_str()); return 2; }
    int nRand = argc > 2 ? std::atoi(argv[2]) : 12;
    GenOptions o; o.lod = argc > 3 ? std::atoi(argv[3]) : 1; o.keepRest = true;
    if (std::getenv("SWEEP_TOL")) o.refineTol = float(std::atof(std::getenv("SWEEP_TOL")));
    unsigned seed = argc > 4 ? unsigned(std::atoi(argv[4])) : 1234u;
    FILE* csv = nullptr;
    for (int i = 1; i + 1 < argc; ++i) if (!std::strcmp(argv[i], "--csv")) csv = std::fopen(argv[i + 1], "w");
    if (csv) std::fprintf(csv, "body,case,scale,flipped,slivers,max_fold_mm,stretched,max_stretch,min_stretch,max_gap_mm,new_pairs,more_pairs,new_crossings,min_y,worst\n");
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> U(-1.f, 1.f), U01(0.f, 1.f);
    // sliders that change shape (colours and choices stay at the factory value)
    std::vector<int> shapeIds = {P_FRONT_OH, P_REAR_OH, P_WHEELBASE, P_WIDTH, P_ROOF, P_RIDE, P_WHEEL_SIZE, P_TRACK};
    for (int p = P_REGION_FIRST; p < P_REGION_END; ++p) shapeIds.push_back(p);
    int total = 0, failed = 0;
    auto t0 = std::chrono::steady_clock::now();
    int onlyBody = std::getenv("SWEEP_BODY") ? std::atoi(std::getenv("SWEEP_BODY")) : -1;
    for (int b = 0; b < kitBodyCount(*kit); ++b) {
        if (onlyBody >= 0 && b != onlyBody) continue;
        Spec fac = factorySpec(*kit, b);
        Base base = makeBase(*kit, fac, o);
        std::vector<std::pair<std::string, Spec>> cases;
        auto setAll = [&](Spec s, std::function<float(int, int)> val) {   // val(param, index) in [-1, 1] or [0, 1] for one-sided
            for (size_t i = 0; i < shapeIds.size(); ++i) {
                int p = shapeIds[i]; const ParamInfo& pi = paramInfo(p);
                float t = val(p, int(i));                     // -1..1
                s.set(p, pi.minV + (pi.maxV - pi.minV) * 0.5f * (t + 1));
            }
            return s;
        };
        auto regionOnly = [&](float t) { Spec s = fac; for (int p = P_REGION_FIRST; p < P_REGION_END; ++p) s.set(p, t); return s; };
        cases.push_back({"bolge+1", regionOnly(1)});
        cases.push_back({"bolge-1", regionOnly(-1)});
        cases.push_back({"hepsi+1", setAll(fac, [](int, int) { return 1.f; })});
        cases.push_back({"hepsi-1", setAll(fac, [](int, int) { return -1.f; })});
        cases.push_back({"dama", setAll(fac, [](int, int i) { return (i & 1) ? 1.f : -1.f; })});
        for (int p = P_REGION_FIRST; p < P_REGION_END; ++p)
            for (float t : {-1.f, 1.f}) { Spec s = fac; s.set(p, t); cases.push_back({std::string(paramInfo(p).id) + (t > 0 ? "+1" : "-1"), s}); }
        for (int k = 0; k < nRand; ++k) {
            bool corner = k % 2 == 1;   // every other random case sits on a corner of the slider cube
            cases.push_back({"rastgele" + std::to_string(k), setAll(fac, [&](int, int) { float u = U(rng); return corner ? (u < 0 ? -1.f : 1.f) : u; })});
        }
        int bodyFail = 0;
        float worstStretch = 1, worstGap = 0; size_t crossSum = 0, layerSum = 0;
        const char* onlyCase = std::getenv("SWEEP_CASE");
        for (auto& c : cases) {
            if (onlyCase && c.first != onlyCase) continue;
            Flat f = flattenCar(assemble(*kit, c.second, o));
            Verdict v = judge(base, f);
            v.scale = shapeScale(*kit, c.second);
            ++total;
            worstStretch = std::max(worstStretch, std::max(v.maxStretch, 1 / std::max(1e-6f, v.minStretch)));
            worstGap = std::max(worstGap, v.maxGap); crossSum += v.crossNew; layerSum += v.layerCells;
            if (v.fail()) {
                ++failed; ++bodyFail;
                std::printf("  HATA %-8s %-14s katlanma %zu (ince %zu, en derin %.2f mm)  esneme %zu (%.2fx/%.2fx)  acilma %.2f mm  yeni kesisen cift %zu, artan %zu  yerden %.3f m  %s\n",
                            kitBodyName(*kit, b), c.first.c_str(), v.flipped, v.slivers, v.maxFold * 1000, v.stretched, v.maxStretch, v.minStretch, v.maxGap * 1000, v.newPairs, v.morePairs, v.minY, v.worstPair.c_str());
            }
            if (csv) std::fprintf(csv, "%s,%s,%.3f,%zu,%zu,%.3f,%zu,%.3f,%.3f,%.3f,%zu,%zu,%zu,%.3f,\"%s\"\n", kitBodyName(*kit, b), c.first.c_str(), v.scale, v.flipped, v.slivers, v.maxFold * 1000, v.stretched,
                                  v.maxStretch, v.minStretch, v.maxGap * 1000, v.newPairs, v.morePairs, v.crossNew, v.minY, v.worstPair.c_str());
        }
        std::printf("%-8s %3zu ayar, %d hata | en kotu esneme %.2fx, en buyuk acilma %.3f mm, yeni kesisme %zu cm2 (modelin ust uste binen yuzeylerinde %zu cm2)\n",
                    kitBodyName(*kit, b), cases.size(), bodyFail, worstStretch, worstGap * 1000, crossSum, layerSum);
        std::fflush(stdout);
    }
    if (csv) std::fclose(csv);
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("toplam %d ayar, %d hata (%.0f s)\n", total, failed, sec);
    return failed ? 1 : 0;
}
