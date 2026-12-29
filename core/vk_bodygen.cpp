// vk_bodygen.cpp - runtime body generator: recipe -> KBody.
//
// Port of tools/blender_gen/body_builder.py (panels with 10 mm sheet thickness and closed edges, the flange behind
// every shut line, hinges, glass, door handles) on top of vk_bodymesh (half mesh with labels). The exterior skin is
// generated here; at this stage the cabin, underbody, tyres, brakes, bays, anchors and materials still come from the
// kit body of the same archetype (they match it exactly while the recipe is the archetype's own).
#include "vk_sculpt.h"
#include "vk_form.h"
#include "vk_kit_internal.h"
#include "vk_bodymesh.h"
#include "vk_bodyaux.h"
#include "vk_cabin.h"
#include "vk_engine.h"
#include "vk_trim.h"
#include <cstdio>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <list>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace vg {

namespace {
using namespace gen;
using std::vector;

const double SHEET = 0.010;
const double kPi = 3.14159265358979323846;
const float kLodScale[4] = {1.0f, 1.5f, 2.2f, 3.4f};

Vec3 vsub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 vadd(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 vmul(Vec3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
Vec3 vcross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double vdot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 vunit(Vec3 a) { double l = std::sqrt(vdot(a, a)); return l > 1e-20 ? vmul(a, 1.0 / l) : Vec3{0, 0, 0}; }

// ------------------------------------------------------------------ meshes
struct Mesh {                      // indexed triangles with per-vertex normals
    vector<Vec3> P, N;
    vector<std::array<int, 3>> F;
};

// body_builder.half_to_mesh: 'S' half + mirror welded on x = 0, 'L' left half, 'R' mirrored copy only
Mesh halfToMesh(const vector<Vec3>& P, const vector<Vec3>& N, const vector<std::array<int, 3>>& T, const vector<char>& mask, char mode) {
    Mesh m;
    vector<int> remap(P.size(), -1);
    for (size_t k = 0; k < T.size(); ++k) {
        if (!mask[k]) continue;
        std::array<int, 3> f;
        for (int c = 0; c < 3; ++c) {
            int i = T[k][size_t(c)];
            if (remap[size_t(i)] < 0) { remap[size_t(i)] = int(m.P.size()); m.P.push_back(P[size_t(i)]); m.N.push_back(N[size_t(i)]); }
            f[size_t(c)] = remap[size_t(i)];
        }
        m.F.push_back(f);
    }
    if (mode == 'R') {
        for (auto& p : m.P) p.x = -p.x;
        for (auto& n : m.N) n.x = -n.x;
        for (auto& f : m.F) std::swap(f[1], f[2]);
    } else if (mode == 'S') {
        size_t n = m.P.size(), nf = m.F.size();
        vector<int> idx(2 * n);
        for (size_t i = 0; i < 2 * n; ++i) idx[i] = int(i);
        for (size_t i = 0; i < n; ++i) if (std::fabs(m.P[i].x) < 1e-7) idx[n + i] = int(i);
        for (size_t i = 0; i < n; ++i) { m.P.push_back({-m.P[i].x, m.P[i].y, m.P[i].z}); m.N.push_back({-m.N[i].x, m.N[i].y, m.N[i].z}); }
        for (size_t k = 0; k < nf; ++k) {
            auto f = m.F[k];
            m.F.push_back({idx[size_t(f[0]) + n], idx[size_t(f[2]) + n], idx[size_t(f[1]) + n]});
        }
        // drop the unused mirrored centre vertices
        vector<int> used(m.P.size(), -1);
        Mesh o;
        for (auto& f : m.F) {
            std::array<int, 3> g;
            for (int c = 0; c < 3; ++c) {
                int i = f[size_t(c)];
                if (used[size_t(i)] < 0) { used[size_t(i)] = int(o.P.size()); o.P.push_back(m.P[size_t(i)]); o.N.push_back(m.N[size_t(i)]); }
                g[size_t(c)] = used[size_t(i)];
            }
            o.F.push_back(g);
        }
        return o;
    }
    return m;
}

// Splits every edge longer than `len` for which near(a, b) holds. The choice depends on the two end points alone, so
// triangles that share an edge split it alike and no gap opens.
template <class Near> void splitEdges(Part& p, float len, Near near) {
    for (int round = 0; round < 8; ++round) {
        bool any = false;
        vector<uint32_t> idx;
        idx.reserve(p.indices.size());
        std::unordered_map<uint64_t, uint32_t> mids;
        auto mid = [&](uint32_t a, uint32_t b) -> int64_t {
            const float *A = p.verts[a].pos, *B = p.verts[b].pos;
            float d2 = 0;
            for (int c = 0; c < 3; ++c) d2 += (A[c] - B[c]) * (A[c] - B[c]);
            if (d2 <= len * len || !near(A, B)) return -1;       // nearly every edge: no need to remember those
            uint64_t key = (uint64_t(std::min(a, b)) << 32) | std::max(a, b);
            auto it = mids.find(key);
            if (it != mids.end()) return int64_t(it->second);
            Vertex v = p.verts[a];
            const Vertex& w = p.verts[b];
            float l = 0;
            for (int c = 0; c < 3; ++c) { v.pos[c] = 0.5f * (v.pos[c] + w.pos[c]); v.nrm[c] += w.nrm[c]; l += v.nrm[c] * v.nrm[c]; }
            if (l > 1e-12f) for (float& c : v.nrm) c /= std::sqrt(l); else std::memcpy(v.nrm, w.nrm, sizeof(v.nrm));
            uint32_t id = uint32_t(p.verts.size());
            p.verts.push_back(v);
            mids[key] = id; any = true;
            return id;
        };
        for (auto& sm : p.submeshes) {
            uint32_t first = uint32_t(idx.size());
            for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) {
                uint32_t v[3] = {p.indices[i], p.indices[i + 1], p.indices[i + 2]};
                int64_t m[3];
                int n = 0;
                for (int k = 0; k < 3; ++k) { m[k] = mid(v[k], v[(k + 1) % 3]); n += m[k] >= 0; }
                auto T = [&](int64_t a, int64_t b, int64_t c) { idx.push_back(uint32_t(a)); idx.push_back(uint32_t(b)); idx.push_back(uint32_t(c)); };
                if (n == 0) T(v[0], v[1], v[2]);
                else if (n == 3) { T(v[0], m[0], m[2]); T(m[0], v[1], m[1]); T(m[2], m[1], v[2]); T(m[0], m[1], m[2]); }
                else {
                    int k = 0;
                    if (n == 1) while (m[k] < 0) ++k; else while (m[k] >= 0) ++k;
                    int64_t a = v[k], b = v[(k + 1) % 3], c = v[(k + 2) % 3];
                    if (n == 1) { T(a, m[k], c); T(m[k], b, c); }
                    else { int64_t mb = m[(k + 1) % 3], mc = m[(k + 2) % 3]; T(a, b, mb); T(a, mb, mc); T(mc, mb, c); }
                }
            }
            sm.firstIndex = first; sm.indexCount = uint32_t(idx.size()) - first;
        }
        p.indices.swap(idx);
        if (!any) break;
    }
}

void dropSlivers(Mesh& m, vector<int>* faceMat = nullptr) {
    vector<std::array<int, 3>> keep;
    vector<int> keepM;
    for (size_t k = 0; k < m.F.size(); ++k) {
        auto& f = m.F[k];
        Vec3 n = vcross(vsub(m.P[size_t(f[1])], m.P[size_t(f[0])]), vsub(m.P[size_t(f[2])], m.P[size_t(f[0])]));
        if (0.5 * std::sqrt(vdot(n, n)) >= 1e-9) { keep.push_back(f); if (faceMat) keepM.push_back((*faceMat)[k]); }
    }
    m.F.swap(keep);
    if (faceMat) faceMat->swap(keepM);
}

// set of directed edges, open addressing: the shell asks for some hundred thousand of them
struct EdgeSet {
    vector<uint64_t> t; size_t mask;
    explicit EdgeSet(size_t n) { size_t c = 64; while (c < 2 * n) c *= 2; t.assign(c, ~0ull); mask = c - 1; }
    static size_t h(uint64_t k) { k *= 0x9E3779B97F4A7C15ull; return size_t(k ^ (k >> 32)); }
    void insert(uint64_t k) { size_t i = h(k) & mask; while (t[i] != ~0ull && t[i] != k) i = (i + 1) & mask; t[i] = k; }
    bool count(uint64_t k) const { size_t i = h(k) & mask; while (t[i] != ~0ull) { if (t[i] == k) return true; i = (i + 1) & mask; } return false; }
};

// Part under construction: vertices + one index list per material
struct PartBuilder {
    Part part;
    std::unordered_map<int, vector<uint32_t>> byMat;
    uint32_t addVert(Vec3 p, Vec3 n) {
        Vertex v{};
        v.pos[0] = float(p.x); v.pos[1] = float(p.y); v.pos[2] = float(p.z);
        Vec3 u = vunit(n);
        v.nrm[0] = float(u.x); v.nrm[1] = float(u.y); v.nrm[2] = float(u.z);
        part.verts.push_back(v);
        return uint32_t(part.verts.size() - 1);
    }
    void tri(int mat, uint32_t a, uint32_t b, uint32_t c) { auto& L = byMat[mat]; L.push_back(a); L.push_back(b); L.push_back(c); }
    // single-sided mesh, one material per face
    void addMesh(const Mesh& m, const vector<int>& faceMat) {
        uint32_t base = uint32_t(part.verts.size());
        for (size_t i = 0; i < m.P.size(); ++i) addVert(m.P[i], m.N[i]);
        for (size_t k = 0; k < m.F.size(); ++k) tri(faceMat[k], base + uint32_t(m.F[k][0]), base + uint32_t(m.F[k][1]), base + uint32_t(m.F[k][2]));
    }
    bool relax = false;      // recipes only: sort out where the inner skin runs over itself
    // The inner skin folds where the outer one is hollow with a radius below the sheet's thickness (under a sharp shelf):
    // there its points are drawn to the middle of their neighbours until every triangle looks the right way again.
    vector<Vec3> innerSkin(const Mesh& m, double t) const {
        vector<Vec3> q(m.P.size());
        for (size_t i = 0; i < q.size(); ++i) q[i] = vsub(m.P[i], vmul(m.N[i], t));
        if (!relax) return q;
        auto folded = [&](const std::array<int, 3>& f) {
            const Vec3 a = vcross(vsub(m.P[size_t(f[1])], m.P[size_t(f[0])]), vsub(m.P[size_t(f[2])], m.P[size_t(f[0])])), c = vcross(vsub(q[size_t(f[1])], q[size_t(f[0])]), vsub(q[size_t(f[2])], q[size_t(f[0])]));
            const double d = a.x * c.x + a.y * c.y + a.z * c.z, l = std::sqrt((a.x * a.x + a.y * a.y + a.z * a.z) * (c.x * c.x + c.y * c.y + c.z * c.z));
            if (l > 1e-18 && d < 0.35 * l) return true;
            // nose and tail are cut from the front: seen from there no triangle may turn over either
            return a.z * a.z > 0.01 * (a.x * a.x + a.y * a.y + a.z * a.z) && a.z * c.z < 0.12 * a.z * a.z;
        };
        vector<int> bad;
        for (size_t k = 0; k < m.F.size(); ++k) if (folded({m.F[k][0], m.F[k][1], m.F[k][2]})) bad.push_back(int(k));
        if (bad.empty()) return q;
        vector<vector<int>> nb(q.size()); vector<int> uses(q.size(), 0);
        EdgeSet E(3 * m.F.size()); auto key = [](int a, int b) { return (uint64_t(uint32_t(a)) << 32) | uint32_t(b); };
        for (auto& f : m.F) for (int k = 0; k < 3; ++k) { nb[size_t(f[size_t(k)])].push_back(f[size_t((k + 1) % 3)]); E.insert(key(f[size_t(k)], f[size_t((k + 1) % 3)])); }
        vector<char> rim(q.size(), 0);
        for (auto& f : m.F) for (int k = 0; k < 3; ++k) { int a = f[size_t(k)], b = f[size_t((k + 1) % 3)]; if (!E.count(key(b, a))) rim[size_t(a)] = rim[size_t(b)] = 1; }
        const auto check = [&] { bad.clear(); for (size_t k = 0; k < m.F.size(); ++k) if (folded({m.F[k][0], m.F[k][1], m.F[k][2]})) bad.push_back(int(k)); };
        {   // first keep the height: a skin that is only moved inwards cannot run over itself up and down
            vector<double> w(q.size(), 0.0), v; for (int k : bad) for (int i : m.F[size_t(k)]) w[size_t(i)] = 1.0;
            for (int r = 0; r < 12; ++r) { v = w; for (size_t i = 0; i < w.size(); ++i) for (int j : nb[i]) v[i] = std::max(v[i], w[size_t(j)] - 1.0 / 12); w.swap(v); }
            for (size_t i = 0; i < q.size(); ++i) if (w[i] > 0 && !rim[i]) q[i].y = m.P[i].y - m.N[i].y * t * (1.0 - w[i]);
            check();
        }
        for (int round = 0; round < 24 && !bad.empty(); ++round) {
            vector<int> pts;
            for (int k : bad) for (int v : m.F[size_t(k)]) { pts.push_back(v); if (round > 3) for (int w : nb[size_t(v)]) pts.push_back(w); }
            std::sort(pts.begin(), pts.end()); pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
            vector<Vec3> to(pts.size());
            for (size_t i = 0; i < pts.size(); ++i) { Vec3 s{0, 0, 0}; auto& L = nb[size_t(pts[i])]; for (int w : L) s = vadd(s, q[size_t(w)]); to[i] = L.empty() ? q[size_t(pts[i])] : vmul(s, 1.0 / double(L.size())); }
            for (size_t i = 0; i < pts.size(); ++i) if (!rim[size_t(pts[i])]) q[size_t(pts[i])] = vadd(vmul(q[size_t(pts[i])], 0.3), vmul(to[i], 0.7));
            check();
        }
        static const bool prof = std::getenv("VG_PROF") != nullptr;
        if (prof && !bad.empty()) std::fprintf(stderr, "  [shell] %zu folded triangles left\n", bad.size());
        return q;
    }
    // body_builder.shell: outer skin (mat 0), inner skin along the exact normals (mat 1), rim (mat 2)
    void addShell(const Mesh& m, int matOuter, int matInner, int matRim, double t = SHEET, const vector<int>* outer = nullptr) {
        uint32_t bo = uint32_t(part.verts.size());
        for (size_t i = 0; i < m.P.size(); ++i) addVert(m.P[i], m.N[i]);
        uint32_t bi = uint32_t(part.verts.size());
        const vector<Vec3> in = innerSkin(m, t);
        for (size_t i = 0; i < m.P.size(); ++i) addVert(in[i], vmul(m.N[i], -1.0));
        EdgeSet E(3 * m.F.size());
        auto key = [](int a, int b) { return (uint64_t(uint32_t(a)) << 32) | uint32_t(b); };
        for (auto& f : m.F) for (int k = 0; k < 3; ++k) E.insert(key(f[size_t(k)], f[size_t((k + 1) % 3)]));
        for (size_t k = 0; k < m.F.size(); ++k) {
            auto& f = m.F[k];
            tri(outer ? (*outer)[k] : matOuter, bo + uint32_t(f[0]), bo + uint32_t(f[1]), bo + uint32_t(f[2]));
            tri(matInner, bi + uint32_t(f[0]), bi + uint32_t(f[2]), bi + uint32_t(f[1]));
        }
        // rim: its own vertices (a hard edge against both skins), normals averaged along the rim
        std::unordered_map<int, uint32_t> ro, ri;
        vector<std::array<int, 2>> rimE;
        for (auto& f : m.F) for (int k = 0; k < 3; ++k) {
            int a = f[size_t(k)], b = f[size_t((k + 1) % 3)];
            if (!E.count(key(b, a))) rimE.push_back({a, b});
        }
        std::unordered_map<int, Vec3> rn;
        for (auto& e : rimE) {
            Vec3 d = vsub(m.P[size_t(e[1])], m.P[size_t(e[0])]);
            Vec3 n = vunit(vcross(d, m.N[size_t(e[0])]));   // outward from the panel edge
            rn[e[0]] = vadd(rn[e[0]], n); rn[e[1]] = vadd(rn[e[1]], n);
        }
        auto rv = [&](std::unordered_map<int, uint32_t>& map, int a, bool inner) {
            auto it = map.find(a);
            if (it != map.end()) return it->second;
            Vec3 p = inner ? vsub(m.P[size_t(a)], vmul(m.N[size_t(a)], t)) : m.P[size_t(a)];
            uint32_t v = addVert(p, rn[a]);
            map.emplace(a, v);
            return v;
        };
        for (auto& e : rimE) {
            int a = e[0], b = e[1];
            // (b, a, a+n), (b, a+n, b+n)
            uint32_t B0 = rv(ro, b, false), A0 = rv(ro, a, false), A1 = rv(ri, a, true), B1 = rv(ri, b, true);
            tri(matRim, B0, A0, A1);
            tri(matRim, B0, A1, B1);
        }
    }
    Part finish(const std::string& name, int kind) {
        vector<int> mats;
        for (auto& kv : byMat) mats.push_back(kv.first);
        std::sort(mats.begin(), mats.end());
        part.indices.clear(); part.submeshes.clear();
        for (int mt : mats) {
            auto& L = byMat[mt];
            if (L.empty()) continue;
            part.submeshes.push_back({mt, uint32_t(part.indices.size()), uint32_t(L.size())});
            part.indices.insert(part.indices.end(), L.begin(), L.end());
        }
        part.name = name; part.kind = kind;
        return std::move(part);
    }
};

// Pressed pull and a wider satin surround. Each ring follows the sheet,
// including its curvature through the belt crease.
Mesh doorHandle(const Body& b, double z0, double y0, int side, int SE, vector<int>& materials, int grip, int bezel) {
    struct Ring { double length, height, rise; };
    constexpr Ring profile[] = {
        {0,0,0.023}, {0.064,0.010,0.022}, {0.086,0.014,0.019},
        {0.090,0.016,0.013}, {0.092,0.016,0.0055},
        {0.104,0.026,0.004}, {0.108,0.029,0.0012}
    };
    constexpr int RI = int(std::size(profile)) - 1;
    Mesh m;
    for (int i = 0; i <= RI; ++i) {
        const auto& r = profile[i];
        for (int k = 0; k < (i ? SE : 1); ++k) {
            double a = 2.0 * kPi * k / SE, ca = std::cos(a), sa = std::sin(a);
            double qz = r.length * std::copysign(std::pow(std::fabs(ca), 0.46), ca);
            double qy = r.height * std::copysign(std::pow(std::fabs(sa), 0.76), sa);
            double h = r.rise;
            double z = z0 + qz, y = y0 + qy, e = 0.002;
            double xz = (b.X(z + e, y) - b.X(z - e, y)) / (2 * e), xy = (b.X(z, y + e) - b.X(z, y - e)) / (2 * e);
            Vec3 n = vunit({1.0, -xy, -xz});
            m.P.push_back(vadd({b.X(z, y), y, z}, vmul(n, h)));
        }
    }
    for (int i = 0; i < RI; ++i) {
        const int material = i < 4 ? grip : bezel;
        for (int k = 0; k < SE; ++k) {
            const int p = 1 + i * SE + k, o = 1 + i * SE + (k + 1) % SE;
            if (i) {
                m.F.push_back({p - SE, o - SE, o});
                materials.push_back(material);
            }
            m.F.push_back({i ? p - SE : 0, o, p});
            materials.push_back(material);
        }
    }
    if (side < 0) for (auto& p : m.P) p.x = -p.x;
    double out = 0;
    for (auto& f : m.F) out += vcross(vsub(m.P[size_t(f[1])], m.P[size_t(f[0])]), vsub(m.P[size_t(f[2])], m.P[size_t(f[0])])).x * side;
    if (out < 0) for (auto& f : m.F) std::swap(f[1], f[2]);
    // smooth vertex normals
    m.N.assign(m.P.size(), Vec3{0, 0, 0});
    for (auto& f : m.F) {
        Vec3 n = vcross(vsub(m.P[size_t(f[1])], m.P[size_t(f[0])]), vsub(m.P[size_t(f[2])], m.P[size_t(f[0])]));
        for (int c = 0; c < 3; ++c) m.N[size_t(f[size_t(c)])] = vadd(m.N[size_t(f[size_t(c)])], n);
    }
    return m;
}

// ------------------------------------------------------------------ generation
struct GenPart { std::string name; int kind; float pivot[3], axis[3], openAngle; Part mesh; };

float openAngleFor(const Part& p, int kind, const float pivot[3], const float axis[3], float extra = 0) {
    float target = kind == PK_DOOR ? 65.f : (kind == PK_HOOD ? 52.f : 58.f);
    double c[3] = {0, 0, 0};
    for (auto& v : p.verts) for (int k = 0; k < 3; ++k) c[k] += v.pos[k];
    double n = double(std::max<size_t>(1, p.verts.size()));
    for (double& x : c) x /= n;
    if (kind == PK_TRUNK) target += extra;      // a lid that hangs down the tail has further to go
    auto rotated = [&](float ang) {
        Vec3 a{axis[0], axis[1], axis[2]}, v{c[0] - pivot[0], c[1] - pivot[1], c[2] - pivot[2]};
        double cs = std::cos(ang), sn = std::sin(ang);
        Vec3 cr = vcross(a, v);
        double dt = vdot(a, v);
        return vadd(vadd(vadd(Vec3{pivot[0], pivot[1], pivot[2]}, vmul(v, cs)), vmul(cr, sn)), vmul(a, dt * (1 - cs)));
    };
    float ang = target * 3.14159265f / 180.f;
    Vec3 r1 = rotated(ang), r2 = rotated(-ang);
    const double out = kind == PK_HOOD ? 1 : -1;      // a lid hanging down the tail rises either way: it must also swing out
    double s1 = kind == PK_DOOR ? (std::fabs(r1.x) - std::fabs(c[0])) : (r1.y - c[1]) + out * (r1.z - c[2]);
    double s2 = kind == PK_DOOR ? (std::fabs(r2.x) - std::fabs(c[0])) : (r2.y - c[1]) + out * (r2.z - c[2]);
    return s1 >= s2 ? ang : -ang;
}

vector<GenPart> buildExterior(const Body& b, const HalfMesh& hm, const std::vector<Material>& mats, double lodScale, bool cards) {
    const Design& d = b.d;
    auto mat = [&](const char* name) {
        for (size_t i = 0; i < mats.size(); ++i) if (mats[i].name == name) return int(i);
        return 0;
    };
    int mPaint = mat("Paint_Body"), mJamb = mat("Door_Jamb_Paint"), mGap = mat("Panel_Gap"), mCard = mat("Leather_Secondary");
    int mBlack = mat("Plastic_Black_Gloss"), mWs = mat("Glass_Windscreen"), mSide = mat("Glass_Side"), mChrome = mat("Chrome");
    int mRear = mSide, mBack = mWs;      // behind the front doors: privacy glass on tall cars
    {   bool have = false; for (auto& m : mats) have |= m.name == "Glass_Privacy";
        const bool tall = d.style == "suv" || d.style == "offroad" || d.style == "van";
        if (have && tall) mRear = mBack = mat("Glass_Privacy");
        if (d.blind) mRear = mPaint; }
    const auto& P = hm.P; const auto& N = hm.N; const auto& T = hm.T; const auto& L = hm.L;
    bool isHatch = d.is_hatch, four = bool(hm.st.z_B);
    auto maskOf = [&](std::initializer_list<int> labs) {
        vector<char> m(T.size(), 0);
        for (size_t k = 0; k < T.size(); ++k) for (int l : labs) if (L[k] == l) m[k] = 1;
        return m;
    };
    auto any = [](const vector<char>& m) { for (char c : m) if (c) return true; return false; };

    std::unordered_map<std::string, PartBuilder> builders;
    // what goes into each part, in order; the parts themselves are then put together side by side
    std::unordered_map<PartBuilder*, vector<std::function<void()>>> todo;
    std::unordered_map<std::string, GenPart> info;
    auto builder = [&](const std::string& name, int kind, Vec3 pivot) -> PartBuilder& {
        if (!info.count(name)) {
            GenPart g{}; g.name = name; g.kind = kind;
            g.pivot[0] = float(pivot.x); g.pivot[1] = float(pivot.y); g.pivot[2] = float(pivot.z);
            float ax[3] = {0, 1, 0};
            if (kind != PK_DOOR && kind != PK_STATIC) { ax[0] = -1; ax[1] = 0; ax[2] = 0; }
            std::memcpy(g.axis, ax, sizeof(ax));
            info.emplace(name, g);
        }
        return builders[name];
    };
    const int mPaint2 = mat("Paint_Body_2");
    const auto cabin = cards ? planCabin(b, hm, mat, lodScale) : nullptr;
    auto skinNow = [&](PartBuilder& pb, const vector<char>& m, char mode, int inner) {
        Mesh mm = halfToMesh(P, N, T, m, mode);
        pb.relax = b.d.soft;
        if (hm.upper.empty() && d.scoop <= 0.0) { dropSlivers(mm); pb.addShell(mm, mPaint, inner, mGap); return; }
        vector<int> fm;   // two-tone: one paint per face, in the order halfToMesh keeps them
        for (size_t k = 0; k < T.size(); ++k) if (m[k]) fm.push_back(L[k] == LB_VENT ? mat("Plastic_Black_Satin") : !hm.upper.empty() && hm.upper[k] ? mPaint2 : mPaint);
        if (mode == 'S') { size_t n = fm.size(); for (size_t k = 0; k < n; ++k) fm.push_back(fm[k]); }
        dropSlivers(mm, &fm);
        pb.addShell(mm, mPaint, inner, mGap, SHEET, &fm);
    };
    auto skin = [&](PartBuilder& pb, vector<char> m, char mode, int inner) {
        if (any(m)) todo[&pb].push_back([&, m = std::move(m), mode, inner] { skinNow(pb, m, mode, inner); });
    };
    auto panel = [&](PartBuilder& pb, std::initializer_list<int> labs, char mode, int inner) { skin(pb, maskOf(labs), mode, inner); };
    auto glassNow = [&](PartBuilder& pb, int glab, int flab, int gmat, char mode) {
        vector<char> m = maskOf({glab, flab});
        if (!any(m)) return;
        Mesh mm = halfToMesh(P, N, T, m, mode);
        // face materials: glass or frit
        vector<int> fm;
        {
            // recover the labels of the kept faces in the same order halfToMesh visits them
            vector<int> labs;
            for (size_t k = 0; k < T.size(); ++k) if (m[k]) labs.push_back(L[k] == glab || gmat == mPaint ? gmat : mBlack);
            if (mode == 'S') { vector<int> two = labs; two.insert(two.end(), labs.begin(), labs.end()); labs.swap(two); }
            fm = labs;
        }
        vector<std::array<int, 3>> keepF; vector<int> keepM;
        for (size_t k = 0; k < mm.F.size(); ++k) {
            auto& f = mm.F[k];
            Vec3 n = vcross(vsub(mm.P[size_t(f[1])], mm.P[size_t(f[0])]), vsub(mm.P[size_t(f[2])], mm.P[size_t(f[0])]));
            if (0.5 * std::sqrt(vdot(n, n)) >= 1e-9) { keepF.push_back(f); keepM.push_back(fm[k]); }
        }
        mm.F.swap(keepF);
        pb.addMesh(mm, keepM);
    };
    auto glass = [&](PartBuilder& pb, int glab, int flab, int gmat, char mode) {
        todo[&pb].push_back([&, glab, flab, gmat, mode] { glassNow(pb, glab, flab, gmat, mode); });
    };
    auto addMesh = [&](PartBuilder& pb, Mesh mm, vector<int> fm) {
        todo[&pb].push_back([&pb, mm = std::move(mm), fm = std::move(fm)] { pb.addMesh(mm, fm); });
    };
    auto hingeTop = [&](int lab, bool front) {
        Vec3 best{0, 0, 0}; bool found = false, narrow = false;
        for (int pass = 0; pass < 2 && !found; ++pass) {
            narrow = pass == 0;
            for (size_t k = 0; k < T.size(); ++k) {
                if (L[k] != lab) continue;
                for (int c = 0; c < 3; ++c) {
                    const Vec3& q = P[size_t(T[k][size_t(c)])];
                    if (narrow && q.x >= 0.06) continue;
                    if (!found || (front ? q.z > best.z : q.z < best.z)) { best = q; found = true; }
                }
            }
        }
        return Vec3{0.0, best.y - 0.012, best.z - (front ? 0.012 : -0.012)};
    };

    Vec3 zero{0, 0, 0};
    PartBuilder& body = builder("Body", PK_STATIC, zero);
    if (!d.open_bed) panel(body, {LB_BODY, LB_VENT}, 'S', mJamb);
    else {   // cab and load bed are separate bodies on the frame
        for (int rear = 0; rear < 2; ++rear) {
            vector<char> m(T.size(), 0);
            for (size_t k = 0; k < T.size(); ++k) {
                double zc = (P[size_t(T[k][0])].z + P[size_t(T[k][1])].z + P[size_t(T[k][2])].z) / 3;
                m[k] = L[k] == LB_BODY && (zc < d.z_split) == bool(rear);
            }
            skin(rear ? builder("Bed", PK_STATIC, zero) : body, m, 'S', mJamb);
        }
        // the tub: the opening's own outline carried down to the floor
        // Keep the deck above the top of the rear wheel tubs at full bump.
        const double yf = std::max(d.rr + std::max(d.Rar, d.rr + d.bumpTravel(1)) + 0.02, d.y_sill + 0.30);
        std::unordered_map<uint64_t, int> cnt;
        auto ek = [](int a, int c) { return (uint64_t(uint32_t(std::min(a, c))) << 32) | uint32_t(std::max(a, c)); };
        vector<char> gateV(P.size(), 0);
        for (size_t k = 0; k < T.size(); ++k) {
            if (L[k] == LB_BED) for (int c = 0; c < 3; ++c) cnt[ek(T[k][size_t(c)], T[k][size_t((c + 1) % 3)])]++;
            else if (L[k] == LB_TRUNK) for (int c = 0; c < 3; ++c) gateV[size_t(T[k][size_t(c)])] = 1;
        }
        Mesh tub;
        auto put = [&](Vec3 p, Vec3 n) { tub.P.push_back(p); tub.N.push_back(n); return int(tub.P.size()) - 1; };
        for (size_t k = 0; k < T.size(); ++k) {
            if (L[k] != LB_BED) continue;
            const auto& t = T[k];
            for (int side : {1, -1}) {
                int id[3];
                for (int c = 0; c < 3; ++c) { const Vec3& q = P[size_t(t[size_t(c)])]; id[c] = put({side * q.x, yf, q.z}, {0, 1, 0}); }
                if (side > 0) tub.F.push_back({id[0], id[1], id[2]}); else tub.F.push_back({id[0], id[2], id[1]});
            }
            for (int c = 0; c < 3; ++c) {
                int a = t[size_t(c)], e = t[size_t((c + 1) % 3)];
                if (cnt[ek(a, e)] != 1 || (P[size_t(a)].x < 1e-6 && P[size_t(e)].x < 1e-6) || (gateV[size_t(a)] && gateV[size_t(e)])) continue;
                Vec3 pa = P[size_t(a)], pe = P[size_t(e)];
                Vec3 dir = vunit({pe.x - pa.x, 0, pe.z - pa.z}), n{dir.z, 0, -dir.x};   // into the bed: the opening lies left of a -> e
                pa.y -= 0.004; pe.y -= 0.004;
                for (int side : {1, -1}) {
                    Vec3 ns{side * n.x, 0, n.z};
                    int i0 = put({side * pa.x, pa.y, pa.z}, ns), i1 = put({side * pe.x, pe.y, pe.z}, ns);
                    int i2 = put({side * pe.x, yf, pe.z}, ns), i3 = put({side * pa.x, yf, pa.z}, ns);
                    Vec3 g = vcross(vsub(tub.P[size_t(i1)], tub.P[size_t(i0)]), vsub(tub.P[size_t(i2)], tub.P[size_t(i0)]));
                    if (vdot(g, ns) > 0) { tub.F.push_back({i0, i1, i2}); tub.F.push_back({i0, i2, i3}); }
                    else { tub.F.push_back({i0, i2, i1}); tub.F.push_back({i0, i3, i2}); }
                }
            }
        }
        addMesh(builder("Bed", PK_STATIC, zero), tub, vector<int>(tub.F.size(), mat("Plastic_Black_Satin")));
    }

    // flange behind every shut line
    {
        vector<int> gv;
        {
            vector<char> isG(P.size(), 0);
            for (size_t k = 0; k < T.size(); ++k) if (L[k] == LB_GAP) for (int c = 0; c < 3; ++c) isG[size_t(T[k][size_t(c)])] = 1;
            for (size_t i = 0; i < P.size(); ++i) if (isG[i]) gv.push_back(int(i));
        }
        if (!gv.empty()) {
            const double cell = 0.02;
            auto ck = [&](long x, long y, long z) { return (uint64_t(uint32_t(x + 100000)) << 42) ^ (uint64_t(uint32_t(y + 100000)) << 21) ^ uint64_t(uint32_t(z + 100000)); };
            std::unordered_map<uint64_t, vector<int>> grid;
            for (int i : gv) grid[ck(long(std::floor(P[size_t(i)].x / cell)), long(std::floor(P[size_t(i)].y / cell)), long(std::floor(P[size_t(i)].z / cell)))].push_back(i);
            vector<double> dist(P.size());
            const int blocks = 32;
            parallelTasks(blocks, [&](int blk) { for (size_t i = P.size() * size_t(blk) / blocks; i < P.size() * size_t(blk + 1) / blocks; ++i) {
                long cx = long(std::floor(P[i].x / cell)), cy = long(std::floor(P[i].y / cell)), cz = long(std::floor(P[i].z / cell));
                double best = 1e9;
                for (long dx = -1; dx <= 1; ++dx) for (long dy = -1; dy <= 1; ++dy) for (long dz = -1; dz <= 1; ++dz) {
                    auto it = grid.find(ck(cx + dx, cy + dy, cz + dz));
                    if (it == grid.end()) continue;
                    for (int j : it->second) { Vec3 q = vsub(P[i], P[size_t(j)]); best = std::min(best, vdot(q, q)); }
                }
                double dd = std::sqrt(best) - 0.016;
                if (std::fabs(dd) < 1e-4) dd = 1e-4;
                dist[i] = dd;
            } });
            vector<Vec3> Q(P.size()), QN = N;
            for (size_t i = 0; i < P.size(); ++i) Q[i] = vsub(P[i], vmul(N[i], SHEET + 0.0035));
            std::unordered_map<uint64_t, int> cut;
            auto mid = [&](int a, int c) {
                int lo = std::min(a, c), hi = std::max(a, c);
                uint64_t k = (uint64_t(uint32_t(lo)) << 32) | uint32_t(hi);
                auto it = cut.find(k);
                if (it != cut.end()) return it->second;
                // the search above only sees 2 cm: a vertex farther off gets the distance the edge itself allows, so the
                // flange keeps its width where the mesh is coarser (it used to shrink to nothing there)
                double l = std::sqrt(vdot(vsub(P[size_t(lo)], P[size_t(hi)]), vsub(P[size_t(lo)], P[size_t(hi)])));
                double dl = std::min(dist[size_t(lo)], dist[size_t(hi)] + l), dh = std::min(dist[size_t(hi)], dist[size_t(lo)] + l);
                if (dl * dh >= 0) dl = dist[size_t(lo)], dh = dist[size_t(hi)];
                double t = dl / (dl - dh);
                Q.push_back(vadd(Q[size_t(lo)], vmul(vsub(Q[size_t(hi)], Q[size_t(lo)]), t)));
                QN.push_back(vadd(QN[size_t(lo)], vmul(vsub(QN[size_t(hi)], QN[size_t(lo)]), t)));
                int id = int(Q.size() - 1);
                cut.emplace(k, id);
                return id;
            };
            vector<std::array<int, 3>> Tf;
            for (size_t k = 0; k < T.size(); ++k) {
                if (labelIsGlassOrFrit(L[k]) || L[k] == LB_BED) continue;
                const auto& t = T[k];
                if (!(dist[size_t(t[0])] < 0 || dist[size_t(t[1])] < 0 || dist[size_t(t[2])] < 0)) continue;
                vector<int> poly;
                for (int c = 0; c < 3; ++c) {
                    int a = t[size_t(c)], e = t[size_t((c + 1) % 3)];
                    if (dist[size_t(a)] < 0) poly.push_back(a);
                    if ((dist[size_t(a)] < 0) != (dist[size_t(e)] < 0)) poly.push_back(mid(a, e));
                }
                for (size_t c = 1; c + 1 < poly.size(); ++c) Tf.push_back({poly[0], poly[c], poly[c + 1]});
            }
            Mesh fl = halfToMesh(Q, QN, Tf, vector<char>(Tf.size(), 1), 'S');
            dropSlivers(fl);
            addMesh(body, fl, vector<int>(fl.F.size(), mat("Panel_Frame")));
        }
    }

    // hood
    Vec3 hp = hingeTop(LB_HOOD, false);
    panel(builder("Hood", PK_HOOD, hp), {LB_HOOD}, 'S', mJamb);
    // trunk lid / tailgate / engine cover
    std::string trName = isHatch || d.open_bed ? "Tailgate" : (d.style == "supercar" ? "Engine_Cover" : "Trunk_Lid");
    Vec3 tp = hingeTop(LB_TRUNK, true);
    if (d.open_bed) {   // folds down about its lower edge
        double y = 1e9, z = 0;
        for (size_t k = 0; k < T.size(); ++k) if (L[k] == LB_TRUNK) for (int c = 0; c < 3; ++c) {
            const Vec3& q = P[size_t(T[k][size_t(c)])];
            if (q.x < 0.06 && q.y < y) { y = q.y; z = q.z; }
        }
        tp = {0.0, y + 0.012, z + 0.012};
    }
    PartBuilder& trunk = builder(trName, PK_TRUNK, tp);
    panel(trunk, {LB_TRUNK}, 'S', mJamb);
    // glass
    glass(body, LB_GLASS_WS, LB_FRIT_WS, mWs, 'S');
    glass(isHatch ? trunk : body, LB_GLASS_BK, LB_FRIT_BK, mBack, 'S');
    // doors with their glass and handles
    struct DoorDef { const char* base; int lab, gl, fr; };
    vector<DoorDef> defs{{"Door_F", LB_DOOR_F, LB_GLASS_SF, LB_FRIT_SF}};
    if (four) defs.push_back({"Door_R", LB_DOOR_R, LB_GLASS_SR, LB_FRIT_SR});
    for (auto& dd : defs) {
        double zmax = -1e9, ymin = 1e9, ymax = -1e9;
        for (size_t k = 0; k < T.size(); ++k) if (L[k] == dd.lab) for (int c = 0; c < 3; ++c) {
            const Vec3& q = P[size_t(T[k][size_t(c)])];
            zmax = std::max(zmax, q.z); ymin = std::min(ymin, q.y); ymax = std::max(ymax, q.y);
        }
        if (zmax < -1e8) continue;
        double xfront = -1e9;
        for (size_t k = 0; k < T.size(); ++k) if (L[k] == dd.lab) for (int c = 0; c < 3; ++c) {
            const Vec3& q = P[size_t(T[k][size_t(c)])];
            if (q.z > zmax - 0.03) xfront = std::max(xfront, q.x);
        }
        double xh = xfront - 0.012, yh = 0.5 * (ymin + ymax);
        for (int side : {1, -1}) {
            std::string name = std::string(dd.base) + (side > 0 ? "_L" : "_R");
            char mode = side > 0 ? 'L' : 'R';
            PartBuilder& door = builder(name, PK_DOOR, {side * xh, yh, zmax - 0.01});
            panel(door, {dd.lab}, mode, mCard);
            glass(door, dd.gl, dd.fr, dd.lab == LB_DOOR_R ? mRear : mSide, mode);
            const double zr = ((four && dd.lab == LB_DOOR_F) ? *hm.st.z_B : hm.st.z_dr) + 0.17;
            const double drop = d.open_bed || d.style == "van" || d.style == "offroad" ? 0.135 : 0.112;
            const int grip = (d.style == "sedan" || d.style == "fastback" || d.style == "van") ? mChrome : mPaint;
            const int segments = lodScale < 1.3 ? 32 : lodScale < 2 ? 20 : lodScale < 3 ? 12 : 8;
            vector<int> materials;
            Mesh hnd = doorHandle(b, zr, b.y_e(zr) - drop, side, segments, materials, grip, mat("Plastic_Black_Satin"));
            addMesh(door, hnd, materials);
            if (cabin) todo[&door].push_back([&door, cabin, side, k = dd.lab == LB_DOOR_R] { CabinMesh c = buildDoorCard(*cabin, k, side); door.addMesh({std::move(c.P), std::move(c.N), std::move(c.F)}, c.mat); });
        }
    }
    for (int side : {1, -1}) glass(body, LB_GLASS_SQ, LB_FRIT_SQ, mRear, side > 0 ? 'L' : 'R');

    vector<std::pair<const std::string, PartBuilder>*> list;
    for (auto& kv : builders) list.push_back(&kv);
    std::sort(list.begin(), list.end(), [](auto* p, auto* q) { return p->first < q->first; });   // the shell, the longest, comes first
    vector<GenPart> made(list.size());
    parallelTasks(int(list.size()), [&](int i) {
        auto& kv = *list[size_t(i)];
        auto jobs = todo.find(&kv.second);
        if (jobs != todo.end()) for (auto& f : jobs->second) f();
        GenPart g = info.find(kv.first)->second;
        g.mesh = kv.second.finish(g.name, g.kind);
        if (!g.mesh.indices.empty()) {
            g.openAngle = g.kind == PK_STATIC ? 0.f : openAngleFor(g.mesh, g.kind, g.pivot, g.axis, d.ledge_end > -1e8 && d.style == "rear_engine" ? 30.f : 0.f);
            if (g.kind == PK_TRUNK && d.open_bed) g.openAngle = 1.5f;   // about -X: the top edge swings back and down
        }
        made[size_t(i)] = std::move(g);
    });
    vector<GenPart> out;
    for (auto& g : made) if (!g.mesh.indices.empty()) out.push_back(std::move(g));
    std::sort(out.begin(), out.end(), [](const GenPart& a, const GenPart& c) { return a.name < c.name; });
    return out;
}

bool isGeneratedExterior(const KPart& p) {
    if (p.category != KC_EXTERIOR) return false;
    static const char* names[] = {"Body", "Bed", "Hood", "Trunk_Lid", "Tailgate", "Engine_Cover"};
    for (const char* n : names) if (p.name == n) return true;
    return p.name.rfind("Door_", 0) == 0;
}

// ------------------------------------------------------------------ seams
// Landmarks for the seams of bumpers and fenders (vk_panels), read from the labelled skin.
PanelSeams measureSeams(const Body& b, const HalfMesh& hm, const BayPatch& tail, bool band) {
    const Design& d = b.d;
    PanelSeams s;
    auto best = [&](int lab, auto&& score, float o[3]) {
        double m = -1e9;
        for (size_t k = 0; k < hm.T.size(); ++k) if (hm.L[k] == lab) for (int c : hm.T[k]) {
            const Vec3& q = hm.P[size_t(c)]; double v = score(q);
            if (v > m) { m = v; o[0] = float(q.x); o[1] = float(q.y); o[2] = float(q.z); }
        }
        return m > -1e8;
    };
    if (!best(LB_HOOD, [](const Vec3& p) { return p.x + p.z; }, s.hoodFront) || !best(LB_HOOD, [](const Vec3& p) { return p.x - p.z; }, s.hoodRear)) return s;
    s.zF = float(d.zF); s.archF = float(d.Raf); s.rF = float(d.rf);
    s.zR = float(d.zR); s.archR = float(d.Rar); s.rR = float(d.rr);
    s.zDoor = float(hm.st.z_df); s.xShoulder = float(b.E(hm.st.z_df).first);
    float q[3];
    if (b.gate && best(LB_TRUNK, [](const Vec3& p) { return -p.y; }, q)) s.yTrunk = q[1];
    if (b.gate) s.xGate = float(b.gate->x);
    s.yTail = 1e9f;
    for (auto& row : tail.pos) for (auto& p : row) s.yTail = std::min(s.yTail, p[1]);
    s.zTailCorner = float(b.rear->points(0.10, 0.4).z);
    s.yChin = float(b.front->points(1.0, 0.0).y); s.yNose = float(b.front->points(1.0, 1.0).y);
    s.noseEdge = float(d.nose_edge);
    s.band = band || d.style == "pickup" || d.style == "offroad" || d.style == "van";
    s.ok = true;
    return s;
}

EndGuide endGuide(const EndChart& ec) {
    // Written with plain indices on purpose: Visual C++ 19.52 read the wrong grid point here (position of the next row's first
    // point, normals right) when the clamped look-up was one lambda, and every bumper of a car was cut from a folded face.
    EndGuide g; g.np = 41; g.nt = 33;
    const int np = g.np, nt = g.nt;
    vector<Vec3> P(size_t(np) * size_t(nt));
    parallelTasks(nt, [&](int j) { for (int i = 0; i < np; ++i) P[size_t(j) * size_t(np) + size_t(i)] = ec.points(double(i) / (np - 1), double(j) / (nt - 1)); });
    g.P.resize(P.size()); g.N.resize(P.size());
    for (int j = 0; j < nt; ++j) {
        const size_t row = size_t(j) * size_t(np), above = j + 1 < nt ? row + size_t(np) : row, below = j > 0 ? row - size_t(np) : row;
        for (int i = 0; i < np; ++i) {
            const size_t k = row + size_t(i), left = i > 0 ? k - 1 : k, right = i + 1 < np ? k + 1 : k;
            const Vec3 p = P[k];
            Vec3 n = vunit(vcross(vsub(P[above + size_t(i)], P[below + size_t(i)]), vsub(P[right], P[left])));
            if (n.z * ec.sgn < 0 && i > np / 3) n = vmul(n, -1);
            if (n.x < 0 && i <= np / 3) n = vmul(n, -1);
            g.P[k] = {float(p.x), float(p.y), float(p.z * ec.sgn)};
            g.N[k] = {float(n.x), float(n.y), float(n.z * ec.sgn)};
        }
    }
    return g;
}

// ------------------------------------------------------------------ anchors
// The landmarks assemble reads from a body (vk_format.h KitAnchor), measured on the generated parts exactly as
// tools/kitbuild.cpp measures them on the Blender ones. The tested ride travel is kept from the kit body.
void measureAnchors(KBody& B, int lod) {
    struct PV { const Part* p; int category, kind; };
    vector<Part> decodedStore;
    decodedStore.reserve(B.parts.size());
    vector<PV> parts;
    for (const KPart& kp : B.parts) {
        if (kp.category >= 3) continue;
        if (kp.decoded) parts.push_back({kp.decoded.get(), kp.category, kp.kind});
        else {
            decodedStore.emplace_back();
            if (!decodeMesh(kp.mesh, lod, decodedStore.back())) { decodedStore.pop_back(); continue; }
            parts.push_back({&decodedStore.back(), kp.category, kp.kind});
        }
    }
    vector<vector<int>> mats(parts.size());
    parallelTasks(int(parts.size()), [&](int k) {
        const Part& p = *parts[size_t(k)].p;
        mats[size_t(k)].assign(p.verts.size(), -1);
        for (auto& sm : p.submeshes) for (uint32_t i = 0; i < sm.indexCount; ++i) mats[size_t(k)][p.indices[sm.firstIndex + i]] = sm.material;
    });
    auto forVerts = [&](auto&& fn) {   // fn(part, vertex, material)
        for (size_t k = 0; k < parts.size(); ++k) {
            const PV& pv = parts[k]; const Part& p = *pv.p; const vector<int>& matOfVert = mats[k];
            for (size_t i = 0; i < p.verts.size(); ++i) fn(pv, p.verts[i], matOfVert[i]);
        }
    };
    auto role = [&](int m) { return m >= 0 && m < int(B.mats.size()) ? B.mats[size_t(m)].role : int(R_NONE); };
    auto flags = [&](int m) { return m >= 0 && m < int(B.mats.size()) ? B.mats[size_t(m)].flags : 0u; };
    float* A = B.anchors;
    float bmin[3] = {1e9f, 1e9f, 1e9f}, bmax[3] = {-1e9f, -1e9f, -1e9f};
    vector<float> glassY;
    forVerts([&](const PV& pv, const Vertex& v, int m) {
        if (pv.category == KC_EXTERIOR) for (int i = 0; i < 3; ++i) { bmin[i] = std::min(bmin[i], v.pos[i]); bmax[i] = std::max(bmax[i], v.pos[i]); }
        if (role(m) == R_GLASS && std::fabs(v.nrm[0]) > 0.55f && std::fabs(v.pos[0]) > 0.35f) glassY.push_back(v.pos[1]);
    });
    std::sort(glassY.begin(), glassY.end());
    float belt = std::max(glassY.size() > 20 ? glassY[glassY.size() / 50] : 0.f, bmin[1] + 0.58f * (bmax[1] - bmin[1]));
    A[A_BELT_Y] = belt; A[A_ROOF_Y] = bmax[1]; A[A_NOSE_Z] = bmax[2]; A[A_TAIL_Z] = bmin[2];
    A[A_HALF_W] = std::max(std::fabs(bmin[0]), std::fabs(bmax[0]));
    parallelTasks(2, [&](int a) {
        const float* hub = B.hubs[a == 0 ? 1 : 3];
        float r = B.tyreR[a], w = B.tyreW[a];
        float archHalf = r, gapTop = 1, gapOut = -1, gapIn = 1;
        forVerts([&](const PV& pv, const Vertex& v, int) {
            if (pv.kind != PK_STATIC) return;
            float qx = v.pos[0] - hub[0], qy = v.pos[1] - hub[1], qz = v.pos[2] - hub[2];
            float rad = std::sqrt(qy * qy + qz * qz);
            if (pv.category == KC_EXTERIOR && rad < r + 0.25f && qy > -r && std::fabs(qx) < w)
                archHalf = std::max(archHalf, std::fabs(qz) * (rad < r + 0.14f ? 1.f : 0.f));
            if (std::fabs(qx) < w * 0.5f && rad >= r - 0.002f && qy > 0) gapTop = std::min(gapTop, rad - r);
            if (pv.category == KC_EXTERIOR && qy > 0 && rad > r && rad < r + 0.14f && std::fabs(qz) < r * 0.55f) gapOut = std::max(gapOut, (-qx) - w * 0.5f);
            if (rad < r && qx > w * 0.5f) gapIn = std::min(gapIn, qx - w * 0.5f);
        });
        A[a == 0 ? A_ARCH_F : A_ARCH_R] = std::min(archHalf + 0.03f, r * 1.6f);
        A[a == 0 ? A_GAP_TOP_F : A_GAP_TOP_R] = gapTop;
        A[a == 0 ? A_GAP_OUT_F : A_GAP_OUT_R] = gapOut;
        A[a == 0 ? A_GAP_IN_F : A_GAP_IN_R] = gapIn;
    });
    float ground = 1e9f;
    forVerts([&](const PV&, const Vertex& v, int) {
        for (int k = 0; k < 4; ++k) {
            float qy = v.pos[1] - B.hubs[k][1], qz = v.pos[2] - B.hubs[k][2];
            if (std::sqrt(qy * qy + qz * qz) < B.tyreR[k / 2] + 0.02f && std::fabs(v.pos[0] - B.hubs[k][0]) < 0.35f) return;
        }
        ground = std::min(ground, v.pos[1]);
    });
    A[A_GROUND] = ground;

    float zMid = 0.5f * (B.hubs[0][2] + B.hubs[2][2]);
    struct P3 { float x, y, z; };
    vector<P3> ws, rw;
    double lf[3] = {0, 0, 0}, lr[3] = {0, 0, 0}, nF = 0, nR = 0;
    forVerts([&](const PV& pv, const Vertex& v, int m) {
        if (pv.category != KC_EXTERIOR) return;
        bool glass = role(m) == R_GLASS;
        uint32_t f = flags(m);
        bool head = (f & (MF_LIGHT_HEAD | MF_LIGHT_DRL)) != 0, tail = (f & (MF_LIGHT_TAIL | MF_LIGHT_BRAKE)) != 0;
        const float* p = v.pos; const float* n = v.nrm;
        if (glass && p[1] > belt - 0.06f && std::fabs(p[0]) < 0.45f) {
            if (n[2] > 0.25f && p[2] > zMid) ws.push_back({p[0], p[1], p[2]});
            if (n[2] < -0.08f && n[1] > -0.2f && p[2] < zMid - 0.15f) rw.push_back({p[0], p[1], p[2]});
        }
        if (p[0] > 0.05f) {
            if (head && p[2] > zMid) { for (int k = 0; k < 3; ++k) lf[k] += p[k]; nF += 1; }
            if (tail && p[2] < zMid) { for (int k = 0; k < 3; ++k) lr[k] += p[k]; nR += 1; }
        }
    });
    auto quant = [](vector<float> v, float q) { if (v.empty()) return 0.f; std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, size_t(q * float(v.size())))]; };
    auto ys = [](const vector<P3>& v) { vector<float> o; for (auto& p : v) o.push_back(p.y); return o; };
    float wsBY = ws.empty() ? belt : quant(ys(ws), 0.02f), wsTY = ws.empty() ? bmax[1] - 0.05f : quant(ys(ws), 0.98f);
    float rwBY = rw.empty() ? belt : quant(ys(rw), 0.02f), rwTY = rw.empty() ? bmax[1] - 0.05f : quant(ys(rw), 0.98f);
    float wsBZ = B.hubs[0][2] - 0.2f, wsTZ = zMid + 0.3f, rwBZ = B.hubs[2][2] + 0.2f, rwTZ = zMid - 0.3f;
    { vector<float> a, b; for (auto& p : ws) { if (p.y < wsBY + 0.04f) a.push_back(p.z); if (p.y > wsTY - 0.04f) b.push_back(p.z); }
      if (!a.empty()) wsBZ = quant(a, 0.9f); if (!b.empty()) wsTZ = quant(b, 0.1f); }
    { vector<float> a, b; for (auto& p : rw) { if (p.y < rwBY + 0.04f) a.push_back(p.z); if (p.y > rwTY - 0.04f) b.push_back(p.z); }
      if (!a.empty()) rwBZ = quant(a, 0.1f); if (!b.empty()) rwTZ = quant(b, 0.9f); }
    const int NB = 200; float z0p = bmin[2], dzp = (bmax[2] - bmin[2]) / NB;
    vector<float> top(NB, -1e9f);
    forVerts([&](const PV& pv, const Vertex& v, int m) {
        if (pv.category != KC_EXTERIOR || role(m) == R_GLASS || std::fabs(v.pos[0]) > 0.3f) return;
        int k = std::max(0, std::min(NB - 1, int((v.pos[2] - z0p) / dzp)));
        top[size_t(k)] = std::max(top[size_t(k)], v.pos[1]);
    });
    for (int i = 1; i < NB; ++i) if (top[size_t(i)] < -1e8f) top[size_t(i)] = top[size_t(i - 1)];
    for (int i = NB - 2; i >= 0; --i) if (top[size_t(i)] < -1e8f) top[size_t(i)] = top[size_t(i + 1)];
    auto topAt = [&](float z) { int k = std::max(0, std::min(NB - 1, int((z - z0p) / dzp))); return top[size_t(k)]; };
    if (rw.size() < 40) {
        float roofY = bmax[1];
        int k = std::max(0, std::min(NB - 1, int((0.5f * (wsTZ + zMid) - z0p) / dzp)));
        while (k > 0 && top[size_t(k)] < roofY - 0.04f - 0.25f * (roofY - belt)) --k;
        while (k > 0 && top[size_t(k)] > roofY - 0.04f - 0.25f * (roofY - belt)) --k;
        rwTZ = z0p + dzp * float(k + 1);
        while (k > 0 && top[size_t(k)] > belt + 0.06f) --k;
        rwBZ = z0p + dzp * float(k); rwBY = std::max(belt, top[size_t(k)]);
    }
    A[A_WS_BOT_Z] = wsBZ; A[A_WS_BOT_Y] = wsBY; A[A_WS_TOP_Z] = wsTZ; A[A_WS_TOP_Y] = wsTY;
    A[A_RW_TOP_Z] = rwTZ; A[A_RW_BOT_Z] = rwBZ; A[A_RW_BOT_Y] = rwBY;
    float hood = -1e9f, deck = -1e9f;
    for (float z = wsBZ + 0.10f; z < std::min(bmax[2] - 0.08f, wsBZ + 0.65f); z += dzp) hood = std::max(hood, topAt(z));
    for (float z = std::max(bmin[2] + 0.04f, rwBZ - 0.45f); z < rwBZ - 0.04f; z += dzp) deck = std::max(deck, topAt(z));
    A[A_HOOD_Y] = hood > -1e8f ? std::min(hood, wsBY + 0.03f) : wsBY - 0.03f;
    A[A_DECK_Y] = deck > -1e8f ? std::min(deck, rwBY + 0.04f) : rwBY - 0.03f;
    if (B.bays[BAY_HEADLAMP].valid) { const float* c = B.bays[BAY_HEADLAMP].pos[2][2]; A[A_LAMP_F_X] = c[0]; A[A_LAMP_F_Y] = c[1]; A[A_LAMP_F_Z] = c[2]; }
    else if (nF > 0) for (int k = 0; k < 3; ++k) A[A_LAMP_F_X + k] = float(lf[k] / nF);
    if (B.bays[BAY_TAILLAMP].valid) { const float* c = B.bays[BAY_TAILLAMP].pos[2][2]; A[A_LAMP_R_X] = c[0]; A[A_LAMP_R_Y] = c[1]; A[A_LAMP_R_Z] = c[2]; }
    else if (nR > 0) for (int k = 0; k < 3; ++k) A[A_LAMP_R_X + k] = float(lr[k] / nR);
}

// ------------------------------------------------------------------ cache
std::mutex g_mtx;
std::list<std::pair<uint64_t, std::shared_ptr<const KBody>>> g_cache;

uint64_t fnv(const void* p, size_t n, uint64_t h = 1469598103934665603ull) {
    const uint8_t* b = static_cast<const uint8_t*>(p);
    for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    return h;
}

// ------------------------------------------------------------------ recipe
// The archetype's numbers, moved by the editor's shape sliders. The proportion solver (resolve) then keeps every value
// inside its style window and re-derives the dependent ones, so any slider combination stays a buildable car.
Archetype recipeArchetype(const Archetype& base, const Spec& s) {
    Archetype c = base;
    auto g = [&](int p) { return double(s.get(p)); };
    double roh = base.L - base.WB - base.FOH;
    const double kd = 1.0 + g(P_TYRE_D), kw = 1.0 + g(P_TYRE_W);
    for (double* v : {&c.tyre_r_f, &c.tyre_r_r, &c.rim_r_f, &c.rim_r_r}) *v *= kd;
    c.tyre_w_f *= kw; c.tyre_w_r *= kw;
    c.WB = base.WB * (1.0 + g(P_WHEELBASE));
    c.FOH = base.FOH * (1.0 + g(P_FRONT_OH));
    c.L = c.WB + c.FOH + roh * (1.0 + g(P_REAR_OH));
    // towards their ends these two sliders reach further: small old cars are narrow, roadsters low, off-roaders tall
    auto far = [](double v, double k) { const double o = std::fabs(v) - k; return o > 0 ? std::copysign(k + 1.75 * o, v) : v; };
    c.W = base.W * (1.0 + far(g(P_WIDTH), 0.025));
    c.H = base.belt_f_y + (base.H - base.belt_f_y) * (1.0 + far(g(P_ROOF), 0.06));
    c.hood_front_y += 0.10 * g(P_NOSE_H) + 0.06 * g(P_HOOD_H) - 0.04 * g(P_RAKE);
    c.hood_front_y -= 0.17 * std::max(0.0, g(P_NOSE_DROP));
    c.nose_tip_y += 0.10 * g(P_NOSE_H);
    c.plan_taper_f = std::min(1.0, std::max(0.6, base.plan_taper_f + 0.08 * g(P_NOSE_W) - 0.06 * g(P_PLAN_TAPER)));
    c.plan_taper_r = std::min(1.0, std::max(0.6, base.plan_taper_r + 0.08 * g(P_TAIL_W) - 0.06 * g(P_PLAN_TAPER)));
    c.belt_f_y += 0.05 * g(P_HOOD_H);
    c.cowl_y += 0.05 * g(P_HOOD_H);
    c.belt_r_y += 0.03 * g(P_HOOD_H) + 0.03 * g(P_DECK_H) + 0.05 * g(P_RAKE);
    c.ws_len *= 1.0 + 0.35 * g(P_WS_RAKE);
    c.rw_len *= (1.0 + 0.45 * g(P_RW_RAKE)) * (1.0 + 0.40 * g(P_ROOFLINE));
    c.roof_len *= 1.0 - 0.35 * g(P_ROOFLINE);
    c.roof_crown += 0.012 * g(P_ROOF_CROWN);
    c.tumblehome -= 0.10 * g(P_TUMBLE);
    c.catwalk += 0.010 * g(P_SHOULDER);
    c.waist_tuck = std::max(0.0, base.waist_tuck + 0.012 * g(P_SHOULDER));
    c.sill_y += 0.04 * g(P_SILL);
    c.flare_f = std::max(0.0, base.flare_f + 0.025 * g(P_FLARE_F));
    c.flare_r = std::max(0.0, base.flare_r + 0.030 * g(P_FLARE_R));
    {   // a flare that ends close to the wheel only needs a little width; the broad haunch of a sports car takes the whole of it
        const double sp = g(P_ARCH_SPREAD), k = sp > 0 ? 0.24 + 0.50 * sp : 0.24 + 0.14 * sp;
        c.flare_f *= k; c.flare_r *= k;
    }
    c.deck_tip_y += 0.07 * g(P_DECK_H);
    c.deck_front_y += 0.07 * g(P_DECK_H);
    c.tail_bot_y += 0.08 * g(P_TAIL_LIFT);
    c.dash_to_axle += 0.15 * g(P_DASH_AXLE);
    const double belt = 0.10 * g(P_BELT);
    for (double* v : {&c.belt_f_y, &c.belt_r_y, &c.cowl_y, &c.hood_front_y, &c.deck_front_y, &c.deck_tip_y}) *v += belt;
    // smaller wheels let the body sit lower, larger ones lift it (partly: the arches take the rest)
    const double lift = 0.85 * 0.5 * (c.tyre_r_f + c.tyre_r_r - base.tyre_r_f - base.tyre_r_r);
    for (double* v : {&c.H, &c.belt_f_y, &c.belt_r_y, &c.cowl_y, &c.hood_front_y, &c.nose_tip_y, &c.deck_front_y, &c.deck_tip_y}) *v += lift;
    c.sill_y += 0.5 * lift; c.tail_bot_y += 0.5 * lift;
    if (int n = s.geti(P_DOORS)) c.doors = n == 1 ? 2 : 4;
    return c;
}
// values the solver derives from the style; the sliders move them after it
void recipeDesign(Design& d, const Spec& s) {
    auto g = [&](int p) { return double(s.get(p)); };
    d.front_rake = std::max(0.0, d.front_rake + 0.08 * g(P_NOSE_RAKE));
    d.rear_rake = std::max(0.0, d.rear_rake + 0.05 * g(P_TAIL_RAKE));
    d.hood_dome = std::max(0.0, d.hood_dome + 0.012 * g(P_HOOD_DOME));
    d.crease = std::max(0.0, d.crease * (1.0 + 0.8 * g(P_SCULPT)));
    apply_box(d, g(P_BOX));
    d.soft = true;
    d.line = std::max(0.0, 0.5 + (g(P_CREASE) > 0 ? 1.0 : 0.5) * g(P_CREASE));
    d.swage = std::max(0.0, 0.4 + (g(P_SWAGE) > 0 ? 1.1 : 0.4) * g(P_SWAGE));
    d.face = std::max(0.0, 0.5 + 0.5 * g(P_FACE));
    d.hood_line = std::max(0.0, 0.4 + (g(P_HOOD_LINE) > 0 ? 0.9 : 0.4) * g(P_HOOD_LINE));
    d.waist = std::max(0.0, d.waist + 0.018 * g(P_SCULPT));
    d.r_top_f *= 1.0 - 0.25 * std::min(1.0, d.line); d.r_top_r *= 1.0 - 0.40 * std::min(1.0, d.line);   // crisper edges of bonnet and tail with it
    // ridges over the wheels; the ledge under the side glass keeps clear of them
    d.fender_f = std::max(0.0, std::min(0.075, d.fender_f + 0.060 * g(P_FENDER_F)));
    d.fender_r = std::max(0.0, std::min(0.060, d.fender_r + 0.050 * g(P_FENDER_R)));
    d.two_tone = s.geti(P_TWOTONE) == 1;
    const double sp = g(P_ARCH_SPREAD), wide = sp > 0 ? 0.130 + 0.190 * sp : 0.130 + 0.075 * sp;
    d.arch_wf = wide; d.arch_wr = 1.15 * wide;
    d.arch_lip = 0.0045 + 0.0045 * g(P_ARCH_LIP);
    d.chin_f = std::max(0.0, 0.050 + 0.050 * g(P_CHIN)); d.chin_r = std::max(0.0, 0.045 + 0.035 * g(P_CHIN));
    BodyStyle st = BodyStyle::sedan; body_style_from_name(d.style, st);
    static const double pillar[BODY_STYLE_COUNT] = {0.16, 0.26, 0.26, 0.30, 0.20, 0.06, 0.04, 0.26, 0.04, 0.10, 0.05};
    {
        // sedan fastback gt mid hatch suv offroad rear-engine wagon van pickup
        static const double arc[BODY_STYLE_COUNT] = {0.030, 0.046, 0.046, 0.050, 0.046, 0.028, 0.010, 0.055, 0.024, 0.014, 0.014};
        static const double rear[BODY_STYLE_COUNT] = {0.17, 0.30, 0.30, 0.30, 0.09, 0.10, 0.07, 0.34, 0.10, 0.10, 0.10};
        const double b = g(P_BOX);
        d.roof_arc = arc[int(st)] * (1.0 + 0.7 * g(P_ROOF_CROWN)) * (1.0 - 0.35 * std::max(0.0, b));
        d.roof_peak = d.gate_rear ? 0.0 : 0.16 * d.roof_len;
        d.k_rhdr = std::max(0.06, std::min(rear[int(st)] * (1.0 - 0.55 * std::max(0.0, b)), 0.55 * d.roof_len));
        if (st == BodyStyle::van) d.rail = 0.085;
        if (st == BodyStyle::pickup || st == BodyStyle::suv || st == BodyStyle::offroad) d.rail = 0.042;
    }
    {   // an upright cab stands on the full width of the body: its pillars run straight from the roof down to the cowl
        static const double up[BODY_STYLE_COUNT] = {0, 0, 0, 0, 0, 0.55, 1.0, 0, 0.55, 1.0, 0.8};
        const double k = up[int(st)];
        d.cowl_inset += (0.045 - d.cowl_inset) * k; d.gh_taper_f *= 1.0 - 0.9 * k; d.wall_curv *= 1.0 - 0.8 * k; d.ws_wrap *= 1.0 - 0.25 * k;
    }
    const double cp = g(P_CPILLAR);
    d.c_pillar = pillar[int(st)] * (1.0 + (cp < 0 ? cp : 0.6 * cp)) + 0.10 * std::max(0.0, cp);
    const double lean = std::tan(d.bl_rake * 3.14159265358979 / 180.0), kick = g(P_DLO_KICK);
    d.dlo_lean = kick < 0 ? -kick * 0.85 * lean + (1.0 + kick) * 0.20 * lean : 0.20 * lean + kick * (-0.90 - 0.20 * lean);
    d.scoop = d.doors >= 4 || d.gate_rear ? 0.0 : g(P_SIDE_INTAKE);
    d.lid_rear = st == BodyStyle::sedan || st == BodyStyle::fastback || st == BodyStyle::fastback_gt || st == BodyStyle::rear_engine;
    if (d.lid_rear) d.gate_x = 0.79;
    d.engine = s.geti(P_ENGINE) > 0 || s.geti(P_PAGE) <= 0 ? s.geti(P_ENGINE) : engineOfDesign(s.geti(P_PAGE) - 1);
    d.cabin = s.geti(P_CABIN);
    d.nose_edge = 0.75 + (g(P_NOSE_EDGE) > 0 ? 0.25 : 0.75) * g(P_NOSE_EDGE);
    if (st == BodyStyle::rear_engine || st == BodyStyle::fastback || st == BodyStyle::fastback_gt) d.ledge_end = d.zR - 0.05;
    d.bow_f = std::max(0.02, d.bow_f + 0.07 * g(P_NOSE_CURVE));
    switch (s.geti(P_NOSE_FORM)) {
        case 1: d.prow = 0.058; d.prow_w = 0.56; d.front_face = std::max(0.56, d.front_face); d.bow_f = 0.085 + 0.4 * (d.bow_f - 0.10); break;                                       // Gaga
        case 2: d.bump_f = 0.80; d.chin_f += 0.075; d.front_rake = 0.012; d.r_top_f *= 0.55; d.nose_edge = std::max(d.nose_edge, 0.95); d.front_face = std::max(0.66, d.front_face); d.bow_f *= 0.70; break;   // Köpekbalığı
        case 3: d.front_face = 0.46; d.bow_f = 0.195; d.prow = 0.030; d.prow_w = 0.95; d.r_top_f *= 0.70; d.taper_f = std::min(0.13, d.taper_f + 0.035); d.front_rake *= 0.8; break;  // Ok
        case 4: d.front_face = 0.80; d.bow_f = 0.050; d.front_rake *= 0.35; d.r_top_f *= 0.60; d.taper_f *= 0.40; d.prow = 0.010; break;                                             // Küt
        case 5: d.front_face = 0.45; d.bow_f = 0.165; d.r_top_f = std::max(0.150, d.r_top_f); d.front_rake = std::max(0.150, d.front_rake); d.nose_edge *= 0.3; d.r_chin = 0.095; d.prow = 0.006; break;   // Yuvarlak
        case 6: d.front_face = 0.70; d.bow_f = 0.105; d.front_rake = std::max(0.170, d.front_rake); d.bump_f = 0.20; d.fender_f = std::min(0.075, d.fender_f + 0.026); d.r_top_f *= 0.8; d.prow = 0.012; d.taper_f *= 0.6; break;     // Alçak Geniş
    }
    d.bow_r = std::max(0.012, d.bow_r + (d.gate_rear ? 0.03 : 0.06) * g(P_TAIL_CURVE));
    if (st == BodyStyle::fastback || st == BodyStyle::fastback_gt) {
        // A steep step between the axle and screen foot turns the highlight
        // back on itself. Keep a falling shoulder and let the glass run into it.
        const double shoulder = d.y_belt_r - d.d_ledge;
        const double run = d.z_blb - d.z_tail;
        const double fall = std::clamp(shoulder - d.y_tt, 0.016, 0.075);
        d.y_tt = shoulder - fall;
        d.deck_crown = 0.016;
        d.y_blb = d.y_tt + d.deck_crown + std::clamp(0.095*run, 0.014, 0.055);
        d.gh_taper_r = 0.038;
        d.deck_inset = 0.078;
        d.bk_wrap = 0.055;
        d.bow_r = std::min(d.bow_r, 0.085);
        d.r_top_r = std::clamp(d.r_top_r, 0.034, 0.068);
        d.rear_rake = std::clamp(d.rear_rake, 0.015, 0.065);
        d.fender_r = std::min(d.fender_r, 0.044);
    }
    if (st == BodyStyle::van) {
        // Leave a straight fixed post for the vertical tail lights. A high
        // belt and a shallower step keep the sliding door and bumper continuous.
        d.gate_x = 0.795;
        d.taper_r = std::min(d.taper_r,0.017);
        d.rear_face = 0.88;
        d.bow_r = std::clamp(d.bow_r,0.018,0.037);
        d.bk_wrap = 0.034;
        d.front_face = std::max(0.74,d.front_face);
        d.r_top_f = std::min(0.056,d.r_top_f);
        d.bumper_step *= 0.56;
        d.chin_r *= 0.60;
        d.rail = 0.064;
        d.swage *= 0.36;
        d.line *= 0.50;
    }
}

// ------------------------------------------------------------------ the flanks
// Drawn in the side view: u runs from the rear axle (0) to the front axle (1), v from the sill (0) to the shoulder (1), so
// every line follows the car's own shoulder. `up`: metres over which the pressing dies out below its upper edge (> 0) or
// above its lower one (< 0). ends: u where it starts and stops, and the length of the run-out there.
struct SideShape { std::vector<std::array<double, 2>> c; double r, depth, wall, edge, up, ends[2], run; };
const std::vector<SideShape>& sideShapes(int form) {
    const double F = 9;      // no run-out at that end
    static const std::vector<std::vector<SideShape>> D = {
        {},
        // Keskin Hat: a taut line from the front wing to the tail lamp, a light catcher rising over the sill
        {{{{-0.60, 0.50}, {1.34, 0.30}, {1.34, 0.745}, {-0.60, 0.875}}, 0.002, 0.0190, 0.042, 0.0022, 0.230, {-0.44, 1.26}, 0.22},
         {{{0.06, 0.30}, {0.92, 0.10}, {0.92, 0.62}, {0.06, 0.66}}, 0.010, 0.0200, 0.045, 0.0024, -0.200, {0.12, 0.88}, 0.22}},
        // Kama: a wedge behind the front wheel, deepest at the front, that runs out towards the rear wheel
        {{{{0.02, 0.42}, {0.70, 0.04}, {0.90, -0.02}, {0.80, 0.71}, {0.40, 0.60}}, 0.070, 0.0320, 0.056, 0.0040, 0, {0.10, F}, 1.30},
         {{{-0.60, 0.52}, {0.66, 0.40}, {0.66, 0.79}, {-0.60, 0.89}}, 0.002, 0.0180, 0.040, 0.0022, 0.180, {-0.44, 0.66}, 0.55}},
        // İçbükey: the doors draw in deeply between two haunches
        {{{{-0.02, 0.04}, {1.02, 0.04}, {0.96, 0.80}, {0.04, 0.84}}, 0.140, 0.0360, 0.200, 0.030, 0, {-F, F}, 0.1},
         {{{-0.60, 0.55}, {0.70, 0.45}, {0.70, 0.80}, {-0.60, 0.90}}, 0.002, 0.0130, 0.036, 0.0030, 0.140, {-0.44, 0.70}, 0.60}},
        // Çift Hat: two creases, the lower one falling towards the front
        {{{{-0.60, 0.60}, {1.34, 0.50}, {1.34, 0.790}, {-0.60, 0.860}}, 0.002, 0.0150, 0.034, 0.0022, 0.130, {-0.44, 1.26}, 0.22},
         {{{0.02, 0.20}, {0.98, 0.10}, {0.98, 0.440}, {0.02, 0.590}}, 0.002, 0.0180, 0.036, 0.0022, 0.190, {0.10, 0.92}, 0.28}},
        // Basamaklı Panel: the eighties: a flat field let in between shoulder and sill
        {{{{-1.20, 0.30}, {1.90, 0.30}, {1.90, 0.745}, {-1.20, 0.745}}, 0.004, 0.0120, 0.018, 0.0024, 0, {-F, F}, 0.1}},
        // Ayrı Çamurluk: the front wing's line falls in an arc across the door, the rear haunch rises out of it
        {{{{0.16, -0.30}, {0.22, 0.10}, {0.36, 0.33}, {0.56, 0.54}, {0.80, 0.70}, {1.02, 0.79}, {1.26, 0.82}, {1.26, 0.20}, {0.80, -0.30}}, 0.200, 0.0260, 0.060, 0.0060, 0.300, {0.16, 1.24}, 0.34},
         {{{-0.44, 0.30}, {-0.34, 0.66}, {-0.10, 0.84}, {0.16, 0.80}, {0.36, 0.58}, {0.40, 0.20}}, 0.120, -0.0180, 0.150, 0.030, 0, {-F, F}, 0.1}},
        // Arazi Kaburgası: ribs that stiffen flat sheet
        {{{{-1.20, 0.595}, {1.90, 0.595}, {1.90, 0.700}, {-1.20, 0.700}}, 0.002, -0.0110, 0.016, 0.0030, 0, {-F, F}, 0.1},
         {{{0.26, 0.14}, {0.74, 0.14}, {0.74, 0.50}, {0.26, 0.50}}, 0.040, 0.0090, 0.018, 0.0030, 0, {-F, F}, 0.1}},
        // Hava Kanalı: a channel that widens and deepens towards the rear wheel
        {{{{0.20, 0.16}, {0.90, 0.26}, {0.90, 0.36}, {0.24, 0.84}}, 0.095, 0.0420, 0.066, 0.0036, 0, {-F, 0.88}, 1.50},
         {{{0.06, 0.10}, {0.92, 0.05}, {0.92, 0.42}, {0.06, 0.46}}, 0.008, 0.0150, 0.034, 0.0024, -0.120, {0.12, 0.88}, 0.22}},        // Yükselen Hat: one long line that climbs from the front wheel to the tail lamp, a low light catcher against it
        {{{{-0.60, 0.40}, {1.34, 0.12}, {1.34, 0.610}, {-0.60, 0.900}}, 0.002, 0.0175, 0.038, 0.0022, 0.210, {-0.44, 1.14}, 0.30},
         {{{0.04, 0.26}, {0.94, 0.06}, {0.94, 0.42}, {0.04, 0.50}}, 0.010, 0.0170, 0.040, 0.0024, -0.150, {0.10, 0.86}, 0.26}},
        // Kırık Hat: the front line dies out in the door, the haunch's own line starts lower and climbs over the rear wheel
        {{{{0.18, 0.44}, {1.34, 0.36}, {1.34, 0.770}, {0.18, 0.815}}, 0.002, 0.0165, 0.036, 0.0022, 0.180, {0.26, 1.26}, 0.42},
         {{{-0.62, 0.42}, {0.60, 0.14}, {0.60, 0.520}, {-0.62, 0.830}}, 0.002, 0.0185, 0.040, 0.0022, 0.200, {-0.46, 0.50}, 0.40}},
        // Etek Kaması: nothing but a deep light catcher that rises from the front wheel to the haunch
        {{{{-0.02, 0.34}, {0.97, -0.02}, {0.97, 0.46}, {-0.02, 0.70}}, 0.012, 0.0270, 0.056, 0.0026, -0.260, {0.05, 0.90}, 0.24}},
        // Düz Omuz: a ruler-straight edge under the glass, a shallow field below it
        {{{{-1.20, 0.52}, {1.90, 0.52}, {1.90, 0.835}, {-1.20, 0.835}}, 0.002, 0.0125, 0.026, 0.0020, 0.120, {-F, F}, 0.1},
         {{{0.08, 0.10}, {0.92, 0.10}, {0.92, 0.36}, {0.08, 0.36}}, 0.014, 0.0130, 0.030, 0.0024, -0.090, {0.13, 0.87}, 0.10}},
        // Kaslı Arka: a haunch swells over the rear wheel, the front wing's line runs into it
        {{{{0.24, 0.40}, {1.34, 0.40}, {1.34, 0.790}, {0.24, 0.760}}, 0.002, 0.0160, 0.036, 0.0024, 0.200, {0.34, 1.26}, 0.44},
         {{{-0.46, 0.34}, {-0.38, 0.72}, {-0.12, 0.88}, {0.16, 0.86}, {0.40, 0.66}, {0.46, 0.34}}, 0.120, -0.0170, 0.130, 0.030, 0, {-F, F}, 0.1}},
    };
    return D[size_t(std::max(0, std::min(int(D.size()) - 1, form)))];
}
std::vector<Pressing> sidePressings(const Body& B, const Spec& s) {
    const Design& d = B.d; std::vector<Pressing> P;
    const double k = 1.0 + (s.get(P_SIDE_DEPTH) > 0 ? 0.6 : 0.8) * s.get(P_SIDE_DEPTH), wb = d.zF - d.zR;
    if (k < 0.05) return P;
    double h = 0; for (int i = 0; i <= 8; ++i) { const double z = d.zR + wb * (0.25 + 0.5 * i / 8); h += (B.y_e(z) - B.y_low(z)) / 9; }
    for (const SideShape& q : sideShapes(s.geti(P_SIDE_FORM))) {
        std::vector<std::array<float, 2>> c; for (auto& a : q.c) c.push_back({float(a[0] * wb), float(a[1] * h)});
        c = roundCorners(c, float(q.r));
        // Do not turn the return wall inside out on a short or low body.
        const double depth = std::min(q.depth*k, std::min(0.72*q.wall,0.055*h));
        Pressing p; p.depth = float(depth); p.wall = float(q.wall); p.edge = float(q.edge); p.base = float(0.42 * q.wall);
        p.fade.push_back({1.f,0.f,float(B.z_rc+0.035),0.24f});
        p.fade.push_back({-1.f,0.f,float(-B.z_fc+0.035),0.24f});
        // onto the car: long edges in short steps, heights between its own sill and shoulder
        for (size_t i = 0; i < c.size(); ++i) {
            const auto &a = c[i], &b = c[(i + 1) % c.size()]; const int n = std::max(1, int(std::hypot(a[0] - b[0], a[1] - b[1]) / 0.030f));
            for (int j = 0; j < n; ++j) {
                const double u = a[0] + (b[0] - a[0]) * double(j) / n, v = (a[1] + (b[1] - a[1]) * double(j) / n) / h;
                const double z = std::max(d.z_tail + 0.05, std::min(d.z_nose - 0.05, d.zR + u)), y0 = B.y_low(z), y1 = B.y_e(z);
                p.line.push_back({float(d.zR + u), float(y0 + (y1 - y0) * v)});
            }
        }
        if (q.up != 0) {      // its slope follows the edge it hangs from
            const double u0 = q.up > 0 ? q.c[3][0] : q.c[0][0], v0 = q.up > 0 ? q.c[3][1] : q.c[0][1], u1 = q.up > 0 ? q.c[2][0] : q.c[1][0], v1 = q.up > 0 ? q.c[2][1] : q.c[1][1];
            auto at = [&](double u, double v) { const double z = std::max(d.z_tail + 0.05, std::min(d.z_nose - 0.05, d.zR + u * wb)); return std::array<double, 2>{d.zR + u * wb, B.y_low(z) + (B.y_e(z) - B.y_low(z)) * v}; };
            const bool arc = q.c.size() > 4;
            const auto A = arc ? at(0.22, 0.10) : at(u0, v0), C = arc ? at(1.02, 0.79) : at(u1, v1);
            double tx = C[0] - A[0], ty = C[1] - A[1]; const double l = std::hypot(tx, ty); tx /= l; ty /= l;
            const double sgn = q.up > 0 ? 1 : -1, nx = -ty * sgn, ny = tx * sgn, e = nx * A[0] + ny * A[1], len = std::fabs(q.up);
            p.fade.push_back({float(nx), float(ny), float(e - len), float(len)});
        }
        // round the wheel openings the sheet stays nearly where it was: the wing's edge keeps its line and the tyre its room
        if (depth > 0) for (int w = 0; w < 2; ++w) p.calm.push_back({float(w ? d.zR : d.zF), float(w ? d.rr : d.rf), float((w ? d.Rar : d.Raf) + 0.035), 0.150f, 0.25f});
        if (q.ends[0] > -5) p.fade.push_back({1.f, 0.f, float(d.zR + q.ends[0] * wb), float(q.run)});
        if (q.ends[1] < 5) p.fade.push_back({-1.f, 0.f, float(-(d.zR + q.ends[1] * wb)), float(q.run)});
        P.push_back(std::move(p));
    }
    return P;
}

// A drawn form stands on the track of its real cars. Where the wing at a hub would not cover the tyre there, it swells
// out, but never past the car's own widest point: the width stays and the rest of the body is untouched.
void fitTrack(Design& d) {
    if (!d.form || (d.track_f <= 0 && d.track_r <= 0)) return;
    double keep = -1;
    for (int it = 0; it < 3; ++it) {
        Body b(d);
        auto widest = [&](double z0, double z1) { double w = 0; for (double z : np_linspace(z0, z1, 24)) { auto p = b.side_profile(z); for (double x : p->x) w = std::max(w, x); } return w; };
        if (keep < 0) keep = widest(b.z_rc + 0.02, b.z_fc - 0.02);
        bool any = false;
        for (int a = 0; a < 2; ++a) {
            const double track = a ? d.track_r : d.track_f; if (track <= 0) continue;
            const double zh = a ? d.zR : d.zF, R = a ? d.Rar : d.Raf, have = b.X(zh, a ? d.rr : d.rf);
            const double need = 0.5 * track + 0.5 * (a ? d.twr : d.twf) + 0.004, room = keep - 0.002 - widest(zh - R - 0.25, zh + R + 0.25);
            const double add = std::min({0.05, room, 1.7 * (need - have)});      // a hub gains about 0.6 of what the wing gains at its widest
            if (add > 0.002) { (a ? d.flare_r : d.flare_f) += add; any = true; }
        }
        if (!any) break;
    }
}

// The proportions a spec starts from: its body's archetype, or the template of a freely chosen style.
Archetype baseArchetype(int body, const Spec& s, int* donor) {
    *donor = body;
    if (hasForm(s)) return formArchetype(s, donor);
    int st = s.geti(P_STYLE);
    if (st <= 0 || st > BODY_STYLE_COUNT) return ARCHETYPES[body];
    BodyStyle want = BodyStyle(st - 1), own;
    if (body_style_from_name(ARCHETYPES[body].body_style, own) && own == want) return ARCHETYPES[body];
    return style_template(want, donor);
}
Design specDesign(int body, const Spec& s, int* donor) {
    Tune t;
    t.roofline = s.get(P_ROOFLINE);
    t.deck_len = s.get(P_DECK_LEN);
    t.nose_drop = s.get(P_NOSE_DROP); t.free_nose = true;
    const bool form = hasForm(s);
    t.exact = form;
    const Archetype cfg = recipeArchetype(baseArchetype(body, s, donor), s);
    Design d = resolve(cfg, t);
    recipeDesign(d, s);
    if (form) applyForm(d, cfg, s), fitTrack(d);
    static const bool show = std::getenv("VG_DESIGN") != nullptr;
    if (show) {
        auto pc = [&](double z) { return 100.0 * (d.z_nose - z) / d.L; };
        std::fprintf(stderr, "NOSE face %.3f prow %.3f bow %.3f rtop %.3f rchin %.3f rake %.3f chin %.3f taper %.3f edge %.2f foh %.3f step %.3f\n", d.front_face, d.prow, d.bow_f, d.r_top_f, d.r_chin, d.front_rake, d.chin_f, d.taper_f, d.nose_edge, d.z_nose - d.zF, d.bumper_step);
        std::fprintf(stderr, "DESIGN %-12s L %.3f W %.3f H %.3f | %% cowl %.1f hdr %.1f rhdr %.1f deck %.1f axF %.1f axR %.1f | nose %.3f fenF %.3f belt %.3f/%.3f tip %.3f chin %.3f sill %.3f | ws %.1f bl %.1f pow %.2f tumble %.1f\n", d.style.c_str(), d.L, d.W, d.H,
                     pc(d.z_cowl), pc(d.z_hdr), pc(d.z_rhdr), pc(d.z_blb), pc(d.zF), pc(d.zR), d.y_hf, d.y_fender_f, d.y_belt_f, d.y_belt_r, d.y_tt, d.y_chin, d.y_sill, d.ws_rake, d.bl_rake, d.hood_pow, d.tumble);
        for (auto& n : d.notes) std::fprintf(stderr, "    %s\n", n.c_str());
    }
    return d;
}

}  // namespace

bool recipeSlider(int p) {
    if (p == P_FRONT_OH || p == P_REAR_OH || p == P_WHEELBASE || p == P_WIDTH || p == P_ROOF) return true;
    return (p >= P_NOSE_H && p <= P_PLAN_TAPER) || recipeOnly(p);
}
bool recipeOnly(int p) {
    return p == P_STYLE || p == P_DOORS || p == P_TWOTONE || (p >= P_TYRE_D && p <= P_TAIL_CURVE) || (p >= P_CREASE && p < P_HAND);
}
bool recipeSlidersEnabled() {
    static const bool on = [] { const char* e = std::getenv("VG_RECIPE"); return !e || std::strcmp(e, "0") != 0; }();
    return on;
}

std::shared_ptr<const KBody> generatedBody(const Kit& kit, const Spec& s, int lod, std::string* err) {
    if (kit.bodies.empty()) return nullptr;
    int a = std::min<int>(s.geti(P_BODY), int(kit.bodies.size()) - 1);
    if (a < 0 || a >= ARCHETYPE_COUNT) return nullptr;
    lod = std::max(0, std::min(3, lod));
    const bool recipe = recipeSlidersEnabled();
    uint64_t key = fnv(&a, sizeof(a));
    if (recipe) for (int p = 0; p < P_COUNT; ++p) if (recipeSlider(p)) key = fnv(&s.q[p], 1, key);
    { const uint64_t own = drawnMark(s); key = fnv(&own, sizeof(own), key); }
    key = fnv(&lod, sizeof(lod), key);
    key = fnv(&kit.cacheId, sizeof(kit.cacheId), key);
    if (!key) key = 1;
    {
        std::lock_guard<std::mutex> g(g_mtx);
        for (auto it = g_cache.begin(); it != g_cache.end(); ++it)
            if (it->first == key) { g_cache.splice(g_cache.begin(), g_cache, it); return g_cache.front().second; }
    }
    const KBody& base = kit.bodies[size_t(a)];
    auto B = std::make_shared<KBody>();
    B->name = base.name; B->desc = base.desc;
    std::memcpy(B->anchors, base.anchors, sizeof(B->anchors));
    std::memcpy(B->hubs, base.hubs, sizeof(B->hubs));
    for (int k = 0; k < 2; ++k) {
        B->tyreR[k] = base.tyreR[k]; B->tyreW[k] = base.tyreW[k]; B->rimR[k] = base.rimR[k]; B->rimX0[k] = base.rimX0[k]; B->rimX1[k] = base.rimX1[k];
    }
    std::memcpy(B->factory, base.factory, sizeof(B->factory));
    B->hasShape = base.hasShape; B->hasBays = base.hasBays;
    for (int i = 0; i < BAY_COUNT; ++i) B->bays[i] = base.bays[i];
    B->shapeL = base.shapeL;
    B->mats = base.mats; B->sockets = base.sockets; B->screens = base.screens;
    if (recipe) {
        // Car glass is tinted (a little green-grey) and lets through about 70 % of the light at the front, so a cabin
        // reads as a room in shade and not as a lit glass box; behind the front doors of SUVs, vans and off-roaders
        // it is privacy glass (about 20 %). Clear, thin panes over a bright cabin are what make a car look like a toy.
        for (auto& m : B->mats) {
            if (m.name == "Glass_Side") { m.opacity = std::max(m.opacity, 0.64f); m.base[0] = 0.020f; m.base[1] = 0.029f; m.base[2] = 0.027f; }
            if (m.name == "Glass_Windscreen") { m.opacity = std::max(m.opacity, 0.40f); m.base[0] = 0.018f; m.base[1] = 0.027f; m.base[2] = 0.026f; }
        }
        for (auto& m : B->mats) if (m.name == "Glass_Side") { Material q = m; q.name = "Glass_Privacy"; q.opacity = 0.86f; q.base[0] = 0.014f; q.base[1] = 0.017f; q.base[2] = 0.018f; B->mats.push_back(q); break; }
    }
    B->genKey = key;
    if (recipe && s.geti(P_TWOTONE) == 1)
        for (size_t i = 0; i < B->mats.size(); ++i) if (B->mats[i].name == "Paint_Body") {
            Material m = B->mats[i];
            m.name = "Paint_Body_2"; m.role = R_PAINT2;
            B->mats.push_back(m);
            break;
        }

    for (size_t i = 0; i < B->mats.size(); ++i) if (B->mats[i].name == "Panel_Gap") {   // what lies behind the gaps stays on the shell
        Material m = B->mats[i];
        m.name = "Panel_Frame"; m.base[0] = m.base[1] = m.base[2] = 0.004f; m.metallic = 0; m.roughness = 0.95f; m.clearcoat = 0;
        B->mats.push_back(m);
        break;
    }

    int donor = a;
    Design d = recipe ? specDesign(a, s, &donor) : resolve(ARCHETYPES[a]);
    if (recipe) addCabinMaterials(B->mats, d), addEngineMaterials(B->mats);
    if (recipe && std::none_of(B->mats.begin(), B->mats.end(), [](const Material& m) { return m.name == "Chrome"; })) {      // badges and lettering need it on every body
        Material m; m.name = "Chrome"; m.base[0] = m.base[1] = 0.80f; m.base[2] = 0.81f; m.metallic = 1; m.roughness = 0.09f; m.role = R_BRIGHT;
        B->mats.push_back(m);
    }
    // a name that is not there would quietly become the paint: say so
    auto matAt = [&](const char* n) {
        for (size_t i = 0; i < B->mats.size(); ++i) if (B->mats[i].name == n) return int(i);
        if (std::getenv("VG_PROF")) std::fprintf(stderr, "  [mat] missing: %s\n", n);
        return 0;
    };
    B->recipeShaped = recipe;
    // Game tuning default: 180 kg per square metre of footprint at 1.45 m
    // height, with more structure in tall bodies. Use resolved dimensions
    // before tessellation, so a decimated cabin cannot change inertia inputs.
    if (recipe) B->curbMassKg = float(d.L * d.W * (180.0 + 65.0 * (d.H - 1.45)));
    if (recipe) for (int p = 0; p < P_COUNT; ++p) if (recipeSlider(p)) B->baked[p] = s.get(p);
    static const bool prof = std::getenv("VG_PROF") != nullptr;
    auto tp = std::chrono::high_resolution_clock::now();
    auto mark = [&](const char* w) {
        if (!prof) return;
        auto t = std::chrono::high_resolution_clock::now();
        std::fprintf(stderr, "    gen %-10s %7.1f ms\n", w, std::chrono::duration<double, std::milli>(t - tp).count());
        tp = t;
    };
    Body body(d);
    mark("surface");
    HalfMesh hm = buildHalf(body, MeshDensity().scaled(kLodScale[lod]));
    mark("half");
    if (hm.T.empty()) { if (err) *err = "gövde üretilemedi"; return nullptr; }
    // cabin, underbody, wheel hubs, module bays and sockets follow the new shape; built while the panels are
    AuxResult aux;
    std::exception_ptr auxErr;
    std::thread auxTh;
    if (recipe) auxTh = std::thread([&] {
        try {
            aux = buildAux(body, hm, matAt, kLodScale[lod]);
        } catch (...) { auxErr = std::current_exception(); }
    });
    struct Join { std::thread& t; ~Join() { if (t.joinable()) t.join(); } } joinAux{auxTh};
    std::vector<GenPart> skin; std::vector<std::pair<std::string, Part>> trim;
    parallelTasks(recipe ? 2 : 1, [&](int job) {
        if (job == 0) skin = buildExterior(body, hm, B->mats, kLodScale[lod], recipe);
        else {
            TrimChoice pick{s.geti(P_WINDOW_TRIM), s.geti(P_SKIRT), s.geti(P_ARCH_TRIM), s.geti(P_SIDE_STRIP), s.geti(P_FENDER_VENT), s.geti(P_ROOF_RACK)};
            if (const Drawing* own = drawn(s)) pick.badge = own->badge, pick.letters = own->letters, pick.aerial = own->aerial, pick.lift = own->hasTail && own->tail.across ? 0.011 : 0;
            trim = buildTrim(body, hm, pick, matAt, kLodScale[lod]);
        }
    });
    for (auto& t : trim) for (auto& g : skin)
        if (g.name == t.first || (t.first == "Trunk" && (g.name == "Trunk_Lid" || g.name == "Tailgate" || g.name == "Engine_Cover"))) { appendPart(g.mesh, t.second); break; }
    std::vector<Pressing> sideP; float sideIn = 0;      // the lining goes in with the skin
    if (recipe) {
        const auto P = sidePressings(body, s);
        if (!P.empty()) {
            const float in = 0.35f * float(d.W);
            parallelTasks(int(skin.size()), [&](int i) { press(skin[size_t(i)].mesh, P, lod, in); });
            sideP = P; sideIn = in;
        }
    }
    if (!d.open_bed) for (auto& g : skin) if (g.name == "Tailgate") {      // a tailgate is trimmed inside: from the seats its frame stood round the glass in body colour
        const int paint = matAt("Door_Jamb_Paint"), cover = matAt("Dash_Plastic");
        if (paint >= 0 && cover >= 0) for (auto& sm : g.mesh.submeshes) if (int(sm.material) == paint) sm.material = decltype(sm.material)(cover);
    }
    for (auto& g : skin) {
        KPart kp;
        kp.name = g.name; kp.kind = g.kind; kp.category = KC_EXTERIOR;
        std::memcpy(kp.pivot, g.pivot, sizeof(kp.pivot)); std::memcpy(kp.axis, g.axis, sizeof(kp.axis));
        kp.openAngle = g.openAngle;
        kp.decoded = std::make_shared<Part>(std::move(g.mesh));
        B->parts.push_back(std::move(kp));
    }
    for (auto& t : trim) if (t.second.kind != PK_STATIC) {      // the wipers turn: parts of their own
        KPart kp; kp.name = t.first; kp.kind = t.second.kind; kp.category = KC_EXTERIOR; std::memcpy(kp.pivot, t.second.pivot, sizeof kp.pivot); std::memcpy(kp.axis, t.second.axis, sizeof kp.axis); kp.openAngle = t.second.openAngle;
        kp.decoded = std::make_shared<Part>(std::move(t.second)); B->parts.push_back(std::move(kp));
    }
    mark("panels");
    if (recipe) {
        auxTh.join();
        if (auxErr) std::rethrow_exception(auxErr);
        mark("aux");
        for (int k = 0; k < 4; ++k) for (int c = 0; c < 3; ++c) B->hubs[k][c] = aux.hubs[k][c];
        for (int i = 0; i < BAY_COUNT; ++i) B->bays[i] = aux.bays[i];
        B->wideGrille = aux.wideGrille;
        B->sockets = aux.sockets; B->screens = aux.screens;
        B->seams = measureSeams(body, hm, B->bays[BAY_TAILLAMP], s.get(P_BOX) > 0.30f);
        B->endF = endGuide(*body.front); B->endR = endGuide(*body.rear);
        B->shapeL.clear();
        auto add = [&](Part&& p, int category) {
            if (p.indices.empty()) return;
            KPart kp;
            kp.name = p.name; kp.kind = PK_STATIC; kp.category = category;
            kp.pivot[0] = kp.pivot[1] = kp.pivot[2] = 0; kp.axis[0] = 0; kp.axis[1] = 1; kp.axis[2] = 0;
            kp.decoded = std::make_shared<Part>(std::move(p));
            B->parts.push_back(std::move(kp));
        };
        mark("seams");
        // the cabin keeps clear of the wheel envelope (tyre, its travel and steering): what reaches into it is pushed
        // in towards the centre line, fading out over 5 cm so nothing tears (kitbuild carves the kit cabins the same way)
        // The envelope is the wheel arch liner itself: its outline lifted by the spring travel, square below the hub, and its
        // inner wall. The lining lies over it as one smooth hump; when it stopped short, the liner showed through in teeth.
        const float archR[2] = {float(d.Raf) + 0.020f, float(d.Rar) + 0.020f}, reach[2] = {float(steerReach(d)) + 0.016f, float(0.5 * d.twr + 0.07) + 0.016f};
        const float travel[2] = {float(std::max(0.0, d.rf + d.bumpTravel(0) + 0.013 - d.Raf)), float(std::max(0.0, d.rr + d.bumpTravel(1) + 0.013 - d.Rar))};
        const float archP = float(2.0 + 1.4 * d.arch_trap);
        // large flat pieces (shelf, floor, dash) can span a wheel with no vertex near it: cut them fine there first
        splitEdges(aux.interior, lod < 2 ? 0.024f : 0.045f, [&](const float* A, const float* C) {
            for (int k = 0; k < 4; ++k) {
                const float* h = B->hubs[k];
                float side = h[0] > 0 ? 1.f : -1.f, R = 1.12f * archR[k / 2] + travel[k / 2] + 0.065f, xIn = std::fabs(h[0]) - reach[k / 2];
                if (std::max(side * A[0], side * C[0]) < xIn) continue;
                float ey = C[1] - A[1], ez = C[2] - A[2], l2 = ey * ey + ez * ez;
                float t = l2 > 1e-12f ? std::min(1.f, std::max(0.f, ((h[1] - A[1]) * ey + (h[2] - A[2]) * ez) / l2)) : 0.f;
                float dy = A[1] + t * ey - h[1], dz = A[2] + t * ez - h[2];
                if (dy * dy + dz * dz < R * R) return true;
            }
            return false;
        });
        for (auto& v : aux.interior.verts) {
            float ax = std::fabs(v.pos[0]);
            for (int k = 0; k < 4; ++k) {
                const float* h = B->hubs[k];
                if ((h[0] > 0) != (v.pos[0] > 0)) continue;
                const float R = archR[k / 2], xIn = std::fabs(h[0]) - reach[k / 2];
                if (ax <= xIn) continue;
                const float dy = std::max(0.f, v.pos[1] - h[1] - travel[k / 2]), dz = std::fabs(v.pos[2] - h[2]);
                if (dy > R + 0.05f || dz > R + 0.05f) continue;
                const float rad = archP < 2.01f ? std::sqrt(dy * dy + dz * dz) : std::pow(std::pow(dy, archP) + std::pow(dz, archP), 1.f / archP);
                if (rad > R + 0.05f || ax <= xIn) continue;
                if (rad > R - 0.018f && float(body.X(v.pos[2], v.pos[1])) - ax < 0.006f) continue;      // the foot of the lining's rim stays on the sheet: a door edge ends beside the wheel
                float t = std::min(1.f, std::max(0.f, (R + 0.05f - rad) / 0.05f));
                float w = t * t * (3.f - 2.f * t);
                ax -= w * (ax - xIn);
            }
            v.pos[0] = std::copysign(ax, v.pos[0]);
        }
        // The sheet is open where the wheel arch is, and so is the lining: a cover on the liner's inner wall, flush with the hump round it
        if (!d.open_bed && d.style != "supercar") {
            const int seatSide = matAt("Leather_Secondary"), carpet = matAt("Carpet"); auto& I = aux.interior; const int n = lod == 0 ? 28 : lod == 1 ? 18 : 10;
            const float yFloor = float(d.y_sill) + 0.02f, R = archR[1] + 0.012f, ySplit = float(aux.cabin.y_floor) + 0.16f;
            for (int k = 2; k < 4; ++k) {
                const float* h = B->hubs[k]; const float side = h[0] > 0 ? 1.f : -1.f, x = side * (std::fabs(h[0]) - reach[1] - 0.0015f);
                for (int row = 0; row < 2; ++row) {
                    const uint32_t v0 = uint32_t(I.verts.size()), i0 = uint32_t(I.indices.size());
                    for (int i = 0; i <= n; ++i) {
                        const float c = -std::cos(3.14159265f * float(i) / float(n)), top = h[1] + travel[1] + R * std::pow(std::max(0.f, 1.f - std::pow(std::fabs(c), archP)), 1.f / archP);
                        const float ya = row ? ySplit : yFloor, yb = row ? std::max(top, ySplit) : ySplit;
                        for (float y : {ya, yb}) { Vertex v{}; v.pos[0] = x; v.pos[1] = y; v.pos[2] = h[2] + R * c; v.nrm[0] = -side; I.verts.push_back(v); }
                    }
                    for (int i = 0; i < n; ++i) {
                        const uint32_t a = v0 + uint32_t(2 * i), q[6] = {a, a + 2, a + 3, a, a + 3, a + 1};
                        for (int t = 0; t < 6; t += 3) { I.indices.push_back(q[t]); I.indices.push_back(q[side > 0 ? t + 1 : t + 2]); I.indices.push_back(q[side > 0 ? t + 2 : t + 1]); }
                    }
                    I.submeshes.push_back({row ? seatSide : carpet, i0, uint32_t(I.indices.size()) - i0});
                }
            }
        }
        mark("envelope");
        press(aux.interior, sideP, std::max(lod, 2), sideIn); press(aux.underbody, sideP, std::max(lod, 2), sideIn);      // cabin lining and wheel arch liners
        add(std::move(aux.interior), KC_INTERIOR);
        for (auto& q : aux.moves) { const Part h = q; add(std::move(q), KC_INTERIOR); KPart& kp = B->parts.back(); kp.kind = h.kind; std::memcpy(kp.pivot, h.pivot, sizeof kp.pivot); std::memcpy(kp.axis, h.axis, sizeof kp.axis); kp.openAngle = h.openAngle; }
        add(std::move(aux.underbody), KC_UNDERBODY);
        {
            auto& m = matAt;
            const double rearTyreInside = std::abs(B->hubs[2][0]) - 0.5 * d.twr;
            if (B->seams.ok) add(crashStructure(B->endF, B->endR, B->seams, m("Alu_Satin"), m("Plastic_Black_Satin"), lod, rearTyreInside), KC_UNDERBODY);
            mark("crash");
            add(buildEngine(body, hm, B->endR, B->seams, m, kLodScale[lod]), KC_UNDERBODY);
            mark("engine");
        }
        // tyres and brakes: the kit body's, scaled to the recipe's wheel size
        const float oldR[2] = {B->tyreR[0], B->tyreR[1]}, oldW[2] = {B->tyreW[0], B->tyreW[1]};
        const float newR[2] = {float(d.rf), float(d.rr)}, newW[2] = {float(d.twf), float(d.twr)};
        for (const KPart& p : base.parts) {
            if (isGeneratedExterior(p) || p.category == KC_INTERIOR || p.category == KC_UNDERBODY) continue;
            int ax = p.category - 3;
            float kr = 1, kx = 1;
            if (ax == 0 || ax == 1) { kr = newR[ax] / oldR[ax]; kx = newW[ax] / oldW[ax]; }
            if (std::fabs(kr - 1) < 1e-4f && std::fabs(kx - 1) < 1e-4f) { B->parts.push_back(p); continue; }
            auto q = std::make_shared<Part>();
            if (!decodeMesh(p.mesh, lod, *q)) continue;
            for (auto& v : q->verts) {
                v.pos[0] *= kx; v.pos[1] *= kr; v.pos[2] *= kr;
                float n[3] = {v.nrm[0] / kx, v.nrm[1] / kr, v.nrm[2] / kr}, l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                if (l > 1e-12f) for (int c = 0; c < 3; ++c) v.nrm[c] = n[c] / l;
            }
            KPart kp = p; kp.decoded = q;
            B->parts.push_back(std::move(kp));
        }
        for (int ax = 0; ax < 2; ++ax) {
            float kr = newR[ax] / oldR[ax], kx = newW[ax] / oldW[ax];
            if (std::fabs(kr - 1) < 1e-4f && std::fabs(kx - 1) < 1e-4f) continue;
            B->tyreR[ax] = newR[ax]; B->tyreW[ax] = newW[ax];
            B->rimR[ax] *= kr; B->rimX0[ax] *= kx; B->rimX1[ax] *= kx;
        }
        measureAnchors(*B, lod);
        mark("anchors");
        const KBody& rd = kit.bodies[size_t(std::min<int>(donor, int(kit.bodies.size()) - 1))];
        {   // never lower than what hangs under this very car leaves room for
            float lowest = 1e9f;
            for (auto& kp : B->parts) if (kp.category == KC_EXTERIOR && kp.decoded) for (auto& v : kp.decoded->verts) lowest = std::min(lowest, v.pos[1]);
            B->anchors[A_RIDE_DOWN] = std::max(0.f, std::min(rd.anchors[A_RIDE_DOWN], lowest - 0.052f));
        }
        B->anchors[A_RIDE_UP] = rd.anchors[A_RIDE_UP];
    } else {
        for (const KPart& p : base.parts) if (!isGeneratedExterior(p)) B->parts.push_back(p);
        if (std::getenv("VG_ANCHORS")) {   // the measurement on the generated parts against the kit's own numbers
            KBody m = *B;
            measureAnchors(m, lod);
            static const char* nm[A_COUNT] = {"arch_f", "arch_r", "belt_y", "roof_y", "nose_z", "tail_z", "half_w", "gap_top_f", "gap_top_r",
                "gap_out_f", "gap_out_r", "gap_in_f", "gap_in_r", "ground", "ride_down", "ride_up", "ws_bot_z", "ws_bot_y", "ws_top_z", "ws_top_y",
                "rw_top_z", "rw_bot_z", "rw_bot_y", "hood_y", "deck_y", "lamp_f_x", "lamp_f_y", "lamp_f_z", "lamp_r_x", "lamp_r_y", "lamp_r_z"};
            for (int i = 0; i < A_COUNT; ++i)
                std::fprintf(stderr, "  anchor %-10s kit %8.4f  measured %8.4f  diff %+8.4f\n", nm[i], base.anchors[i], m.anchors[i], m.anchors[i] - base.anchors[i]);
        }
    }
    std::shared_ptr<const KBody> res = B;
    std::lock_guard<std::mutex> g(g_mtx);
    g_cache.push_front({key, res});
    while (g_cache.size() > 8) g_cache.pop_back();
    return res;
}

// ------------------------------------------------------------------ dimensions
Dimensions measureDimensions(const Kit& kit, const Spec& s) {
    Dimensions o;
    int a = std::min<int>(s.geti(P_BODY), int(kit.bodies.size()) - 1), donor = 0;
    if (a < 0 || a >= ARCHETYPE_COUNT) return o;
    Design d = specDesign(a, s, &donor);
    o.length = float(d.L); o.wheelbase = float(d.WB); o.frontOverhang = float(d.FOH);
    o.tyreFront = float(2 * d.rf); o.tyreRear = float(2 * d.rr);
    // the widest point of the flanks and the top of the roof on the surface itself
    Body b(d);
    double w = 0, h = 0;
    for (int i = 0; i <= 60; ++i) {
        double z = b.z_rc + (b.z_fc - b.z_rc) * i / 60.0;
        auto p = b.side_profile(z);
        for (double x : p->x) w = std::max(w, x);
        h = std::max(h, b.top_y(0.0, z));
    }
    o.width = float(2 * w); o.height = float(h);
    return o;
}

Dimensions fitDimensions(const Kit& kit, Spec& s, const Dimensions& want) {
    // The sizes depend on each other (overhang windows follow the length, every window the tyre), so the sliders are
    // moved in turn until the measured car stops changing.
    auto nudge = [&](int p, float have, float target, float unit) {
        if (target <= 0 || unit <= 1e-4f) return;
        s.set(p, s.get(p) + (target - have) / unit);
    };
    Dimensions m = measureDimensions(kit, s);
    for (int it = 0; it < 16; ++it) {
        int a = std::min<int>(s.geti(P_BODY), int(kit.bodies.size()) - 1), donor = 0;
        if (a < 0 || a >= ARCHETYPE_COUNT) break;
        const Archetype& base = baseArchetype(a, s, &donor);
        Spec before = s;
        if (want.tyreFront > 0) {
            float t = want.tyreRear > 0 ? 0.5f * (want.tyreFront + want.tyreRear) : want.tyreFront;
            float hv = want.tyreRear > 0 ? 0.5f * (m.tyreFront + m.tyreRear) : m.tyreFront;
            nudge(P_TYRE_D, hv, t, float(base.tyre_r_f + base.tyre_r_r));
            m = measureDimensions(kit, s);
        }
        nudge(P_WHEELBASE, m.wheelbase, want.wheelbase, float(base.WB));
        nudge(P_FRONT_OH, m.frontOverhang, want.frontOverhang, float(base.FOH));
        nudge(P_WIDTH, m.width, want.width, 1.35f * float(base.W));
        nudge(P_ROOF, m.height, want.height, 1.35f * float(base.H - base.belt_f_y));
        m = measureDimensions(kit, s);
        nudge(P_REAR_OH, m.length, want.length, float(base.L - base.WB - base.FOH));
        m = measureDimensions(kit, s);
        if (want.length > 0 && want.frontOverhang <= 0 && std::fabs(m.length - want.length) > 0.004f) {
            nudge(P_FRONT_OH, m.length, want.length, float(base.FOH));   // the tail is at its limit: the nose takes the rest
            m = measureDimensions(kit, s);
        }
        if (std::memcmp(before.q, s.q, sizeof(s.q)) == 0) break;
    }
    return m;
}

}  // namespace vg
