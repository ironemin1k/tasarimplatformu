// vk_bodyaux.cpp - cabin, underbody, bays, sockets and hubs of a runtime body (see vk_bodyaux.h).
#include "vk_bodyaux.h"
#include "vk_cdt.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <unordered_map>
#include <utility>

namespace vg::gen {
namespace {

constexpr double kPi = 3.14159265358979323846;

// ------------------------------------------------------------------------------------------ small vector math
using V = V3a;
inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V operator*(V a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline V operator-(V a) { return {-a.x, -a.y, -a.z}; }
inline double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double len(V a) { return std::sqrt(dot(a, a)); }
inline double normalize(V& a) {
    double l = len(a);
    if (l > 0) a = a * (1.0 / l);
    return l;
}
inline double lerp(double a, double b, double t) { return a + (b - a) * t; }

// ------------------------------------------------------------------------------------------ polygon mesh
// A tiny bmesh stand-in: positions + polygons (vertex loops) with a material each.
struct PolyMesh {
    std::vector<V> v;
    struct Face {
        std::vector<int> idx;
        int mat;
    };
    std::vector<Face> f;
    int addV(V p) {
        v.push_back(p);
        return int(v.size()) - 1;
    }
    void addF(std::vector<int> idx, int mat) { f.push_back({std::move(idx), mat}); }
    void addPoly(std::initializer_list<V> pts, int mat) {   // bm.faces.new([bm.verts.new(...) ...])
        std::vector<int> idx;
        for (const V& p : pts) idx.push_back(addV(p));
        addF(std::move(idx), mat);
    }
};

V newell(const PolyMesh& m, const PolyMesh::Face& f) {
    V n{0, 0, 0};
    size_t k = f.idx.size();
    for (size_t i = 0; i < k; ++i) {
        const V& a = m.v[size_t(f.idx[i])];
        const V& b = m.v[size_t(f.idx[(i + 1) % k])];
        n.x += (a.y - b.y) * (a.z + b.z);
        n.y += (a.z - b.z) * (a.x + b.x);
        n.z += (a.x - b.x) * (a.y + b.y);
    }
    return n;
}

inline uint64_t ekey(int a, int b) {
    uint32_t lo = uint32_t(std::min(a, b)), hi = uint32_t(std::max(a, b));
    return (uint64_t(hi) << 32) | lo;
}

// Blender's BM_face_normal_flip keeps the first loop: a b c d -> a d c b
void flipFace(PolyMesh::Face& f) { std::reverse(f.idx.begin() + 1, f.idx.end()); }

// bmesh.ops.remove_doubles: merge vertices closer than dist (into the lowest index), collapse the faces.
void removeDoubles(PolyMesh& m, double dist) {
    size_t n = m.v.size();
    std::vector<int> order(n), target(n);
    for (size_t i = 0; i < n; ++i) order[i] = int(i), target[i] = int(i);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return m.v[size_t(a)].x < m.v[size_t(b)].x; });
    for (size_t i = 0; i < n; ++i) {
        int a = order[i];
        if (target[size_t(a)] != a) continue;
        for (size_t j = i + 1; j < n; ++j) {
            int b = order[j];
            if (m.v[size_t(b)].x - m.v[size_t(a)].x > dist) break;
            if (target[size_t(b)] != b) continue;
            V d = m.v[size_t(b)] - m.v[size_t(a)];
            if (dot(d, d) <= dist * dist) target[size_t(b)] = a;
        }
    }
    // representative = smallest index of the cluster
    std::vector<int> rep(n);
    for (size_t i = 0; i < n; ++i) rep[i] = int(i);
    for (size_t i = 0; i < n; ++i) {
        int t = target[i];
        if (t != int(i)) rep[size_t(t)] = std::min(rep[size_t(t)], int(i));
    }
    for (size_t i = 0; i < n; ++i) {
        int t = target[i];
        rep[i] = rep[size_t(t)];
    }
    std::vector<PolyMesh::Face> out;
    for (auto& f : m.f) {
        std::vector<int> idx;
        for (int i : f.idx) {
            int r = rep[size_t(i)];
            if (idx.empty() || idx.back() != r) idx.push_back(r);
        }
        while (idx.size() > 1 && idx.front() == idx.back()) idx.pop_back();
        if (idx.size() >= 3) out.push_back({idx, f.mat});
    }
    m.f.swap(out);
}

// bmesh.ops.recalc_face_normals: islands over manifold edges; in each the loop farthest from the island's
// (area weighted) centre decides the orientation, which is then propagated across the manifold edges.
void recalcNormals(PolyMesh& m) {
    const size_t F = m.f.size();
    std::unordered_map<uint64_t, std::vector<int>> ef;
    ef.reserve(F * 3);
    for (size_t i = 0; i < F; ++i) {
        const auto& idx = m.f[i].idx;
        for (size_t k = 0; k < idx.size(); ++k) ef[ekey(idx[k], idx[(k + 1) % idx.size()])].push_back(int(i));
    }
    auto other = [&](int f, int a, int b) -> int {
        auto it = ef.find(ekey(a, b));
        if (it == ef.end() || it->second.size() != 2) return -1;
        int g = it->second[0] == f ? it->second[1] : it->second[0];
        return g == f ? -1 : g;
    };
    std::vector<int> group(F, -1);
    std::vector<char> vis(F, 0);
    const double eps = 1.1920929e-7;
    for (size_t seed = 0; seed < F; ++seed) {
        if (group[seed] >= 0) continue;
        std::vector<int> isl{int(seed)}, stack{int(seed)};
        group[seed] = int(seed);
        while (!stack.empty()) {
            int f = stack.back();
            stack.pop_back();
            const auto& idx = m.f[size_t(f)].idx;
            for (size_t k = 0; k < idx.size(); ++k) {
                int g = other(f, idx[k], idx[(k + 1) % idx.size()]);
                if (g >= 0 && group[size_t(g)] < 0) {
                    group[size_t(g)] = int(seed);
                    isl.push_back(g);
                    stack.push_back(g);
                }
            }
        }
        // centre
        V cent{0, 0, 0};
        double area = 0;
        std::vector<V> fno(isl.size());
        for (size_t q = 0; q < isl.size(); ++q) {
            const auto& f = m.f[size_t(isl[q])];
            V n = newell(m, f);
            double a = 0.5 * normalize(n);
            fno[q] = n;
            V c{0, 0, 0};
            double tw = 0;
            size_t k = f.idx.size();
            double wprev = len(m.v[size_t(f.idx[k - 1])] - m.v[size_t(f.idx[0])]);
            for (size_t i = 0; i < k; ++i) {
                double wc = len(m.v[size_t(f.idx[(i + 1) % k])] - m.v[size_t(f.idx[i])]);
                double w = wc + wprev;
                c = c + m.v[size_t(f.idx[i])] * w;
                tw += w;
                wprev = wc;
            }
            if (tw != 0) c = c * (1.0 / tw);
            cent = cent + c * a;
            area += a;
        }
        if (area != 0) cent = cent * (1.0 / area);
        // farthest loop
        double bd = 0, be = 0, bl = 0;
        size_t start = 0;
        bool flip = false;
        for (size_t q = 0; q < isl.size(); ++q) {
            const auto& f = m.f[size_t(isl[q])];
            size_t k = f.idx.size();
            for (size_t i = 0; i < k; ++i) {
                V p = m.v[size_t(f.idx[i])];
                V dir = p - cent;
                double dsq = dot(dir, dir);
                bool isD = dsq > bd;
                if (!(isD || dsq == bd)) continue;
                dir = dir * (1.0 / std::sqrt(dsq));
                V e0 = m.v[size_t(f.idx[(i + 1) % k])] - p, e1 = m.v[size_t(f.idx[(i + k - 1) % k])] - p;
                if (!(normalize(e0) > eps && normalize(e1) > eps)) continue;
                double ed = std::max(dot(dir, e0), dot(dir, e1));
                bool isE = ed < be;
                if (!(isD || isE || ed == be)) continue;
                V ld = cross(e0, e1);
                if (!(normalize(ld) > eps)) continue;
                if (dot(ld, fno[q]) < 0) ld = -ld;
                double ldd = dot(dir, ld), tl = std::fabs(ldd);
                if (isD || isE || tl > bl) {
                    bd = dsq, be = ed, bl = tl;
                    start = q;
                    flip = ldd < 0;
                }
            }
        }
        int sf = isl[start];
        if (flip) flipFace(m.f[size_t(sf)]);
        vis[size_t(sf)] = 1;
        stack.assign(1, sf);
        while (!stack.empty()) {
            int f = stack.back();
            stack.pop_back();
            const std::vector<int> idx = m.f[size_t(f)].idx;
            for (size_t k = 0; k < idx.size(); ++k) {
                int a = idx[k], b = idx[(k + 1) % idx.size()];
                int g = other(f, a, b);
                if (g < 0 || vis[size_t(g)]) continue;
                vis[size_t(g)] = 1;
                stack.push_back(g);
                const auto& gi = m.f[size_t(g)].idx;
                bool same = false;
                for (size_t j = 0; j < gi.size(); ++j)
                    if (gi[j] == a && gi[(j + 1) % gi.size()] == b) same = true;
                if (same) flipFace(m.f[size_t(g)]);
            }
        }
    }
}

void flipAll(PolyMesh& m) {
    for (auto& f : m.f) flipFace(f);
}

// Angle weighted vertex normals (Blender's mesh vertex normals).
std::vector<V> vertexNormals(const PolyMesh& m) {
    std::vector<V> n(m.v.size(), V{0, 0, 0});
    for (const auto& f : m.f) {
        V fn = newell(m, f);
        if (normalize(fn) <= 0) continue;
        size_t k = f.idx.size();
        for (size_t i = 0; i < k; ++i) {
            V p = m.v[size_t(f.idx[i])];
            V a = m.v[size_t(f.idx[(i + 1) % k])] - p, b = m.v[size_t(f.idx[(i + k - 1) % k])] - p;
            if (normalize(a) <= 0 || normalize(b) <= 0) continue;
            double ang = std::acos(std::max(-1.0, std::min(1.0, dot(a, b))));
            n[size_t(f.idx[i])] = n[size_t(f.idx[i])] + fn * ang;
        }
    }
    for (auto& x : n) normalize(x);
    return n;
}

// SOLIDIFY modifier, simple mode, offset -1 (the original surface stays, the copy goes -thickness along the
// vertex normals, is flipped and takes copyMat(mat)); rim quads on the boundary edges take the face material.
PolyMesh solidify(const PolyMesh& m, double t, const std::function<int(int)>& copyMat) {
    PolyMesh o;
    std::vector<V> n = vertexNormals(m);
    int N = int(m.v.size());
    o.v = m.v;
    for (int i = 0; i < N; ++i) o.v.push_back(m.v[size_t(i)] - n[size_t(i)] * t);
    std::unordered_map<uint64_t, int> cnt;
    for (const auto& f : m.f)
        for (size_t k = 0; k < f.idx.size(); ++k) cnt[ekey(f.idx[k], f.idx[(k + 1) % f.idx.size()])]++;
    for (const auto& f : m.f) o.f.push_back(f);
    for (const auto& f : m.f) {
        std::vector<int> idx;
        for (int i : f.idx) idx.push_back(i + N);
        PolyMesh::Face g{idx, copyMat(f.mat)};
        flipFace(g);
        o.f.push_back(g);
    }
    for (const auto& f : m.f) {
        size_t k = f.idx.size();
        for (size_t i = 0; i < k; ++i) {
            int a = f.idx[i], b = f.idx[(i + 1) % k];
            if (cnt[ekey(a, b)] != 1) continue;
            o.addF({b, a, a + N, b + N}, f.mat);
        }
    }
    return o;
}

// ------------------------------------------------------------------------------------------ part builder
struct PartBuilder {
    std::vector<V> P;
    std::vector<std::array<uint32_t, 3>> T;
    std::vector<int> M;

    void tri(uint32_t a, uint32_t b, uint32_t c, int mat) {
        T.push_back({a, b, c});
        M.push_back(mat);
    }
    void add(const PolyMesh& m) {
        uint32_t base = uint32_t(P.size());
        P.insert(P.end(), m.v.begin(), m.v.end());
        for (const auto& f : m.f) {
            const auto& q = f.idx;
            size_t k = q.size();
            if (k < 3) continue;
            auto id = [&](size_t i) { return base + uint32_t(q[i]); };
            if (k == 3) {
                tri(id(0), id(1), id(2), f.mat);
            } else if (k == 4) {
                V a = m.v[size_t(q[0])], b = m.v[size_t(q[1])], c = m.v[size_t(q[2])], d = m.v[size_t(q[3])];
                if (dot(cross(b - a, c - a), cross(c - a, d - a)) < 0) {   // concave along 0-2: split along 1-3
                    tri(id(0), id(1), id(3), f.mat);
                    tri(id(1), id(2), id(3), f.mat);
                } else {
                    tri(id(0), id(1), id(2), f.mat);
                    tri(id(0), id(2), id(3), f.mat);
                }
            } else {
                // n-gon: ear clipping in the dominant plane (like Blender's polyfill; copes with the
                // nearly folded corner an arch foot above the hub height gives the liner wall)
                V n = newell(m, f);
                int ax = std::fabs(n.x) > std::fabs(n.y) ? (std::fabs(n.x) > std::fabs(n.z) ? 0 : 2)
                                                         : (std::fabs(n.y) > std::fabs(n.z) ? 1 : 2);
                std::vector<V2> pts(k);
                double area2 = 0;
                for (size_t i = 0; i < k; ++i) {
                    const V& p = m.v[size_t(q[i])];
                    pts[i] = ax == 0 ? V2{p.y, p.z} : ax == 1 ? V2{p.z, p.x} : V2{p.x, p.y};
                }
                for (size_t i = 0; i < k; ++i)
                    area2 += pts[i].x * pts[(i + 1) % k].y - pts[(i + 1) % k].x * pts[i].y;
                std::vector<size_t> ring(k);
                for (size_t i = 0; i < k; ++i) ring[i] = area2 >= 0 ? i : k - 1 - i;
                auto cr = [&](size_t a, size_t b, size_t c) {
                    return (pts[b].x - pts[a].x) * (pts[c].y - pts[a].y) - (pts[b].y - pts[a].y) * (pts[c].x - pts[a].x);
                };
                auto emit = [&](size_t a, size_t b, size_t c) {
                    V pa = m.v[size_t(q[a])], pb = m.v[size_t(q[b])], pc = m.v[size_t(q[c])];
                    if (dot(cross(pb - pa, pc - pa), n) >= 0) tri(id(a), id(b), id(c), f.mat);
                    else tri(id(a), id(c), id(b), f.mat);
                };
                while (ring.size() > 3) {
                    size_t rn = ring.size(), pick = rn;
                    for (size_t i = 0; i < rn && pick == rn; ++i) {
                        size_t a = ring[(i + rn - 1) % rn], b = ring[i], c = ring[(i + 1) % rn];
                        if (!(cr(a, b, c) > 0)) continue;
                        bool empty = true;
                        for (size_t j = 0; j < rn && empty; ++j) {
                            size_t p = ring[j];
                            if (p == a || p == b || p == c) continue;
                            if (cr(a, b, p) > 0 && cr(b, c, p) > 0 && cr(c, a, p) > 0) empty = false;
                        }
                        if (empty) pick = i;
                    }
                    if (pick == rn) {   // no clean ear (self touching outline): drop the flattest corner
                        double best = 1e300;
                        for (size_t i = 0; i < rn; ++i) {
                            double c = std::fabs(cr(ring[(i + rn - 1) % rn], ring[i], ring[(i + 1) % rn]));
                            if (c < best) best = c, pick = i;
                        }
                    }
                    size_t a = ring[(pick + rn - 1) % rn], b = ring[pick], c = ring[(pick + 1) % rn];
                    if (cr(a, b, c) > 0) emit(a, b, c);
                    ring.erase(ring.begin() + std::ptrdiff_t(pick));
                }
                if (cr(ring[0], ring[1], ring[2]) > 0) emit(ring[0], ring[1], ring[2]);
            }
        }
    }

    // Smooth normals split at edges sharper than creaseDeg; drops degenerate triangles; submeshes by material.
    Part finish(const char* name, double creaseDeg) const {
        Part part;
        part.name = name;
        part.kind = PK_STATIC;
        const double cosC = std::cos(creaseDeg * kPi / 180.0);
        std::vector<V> tn;
        std::vector<size_t> keep;
        for (size_t t = 0; t < T.size(); ++t) {
            V a = P[T[t][0]], b = P[T[t][1]], c = P[T[t][2]];
            V n = cross(b - a, c - a);
            double l = len(n);
            if (!(l > 2e-10) || T[t][0] == T[t][1] || T[t][1] == T[t][2] || T[t][0] == T[t][2]) continue;
            // needles: shortest altitude under 2 microns
            double lmax = std::max({len(b - a), len(c - b), len(a - c)});
            if (l / lmax < 2e-6) continue;
            keep.push_back(t);
            tn.push_back(n * (1.0 / l));
        }
        // incidence
        std::vector<uint32_t> start(P.size() + 1, 0);
        for (size_t q = 0; q < keep.size(); ++q)
            for (int c = 0; c < 3; ++c) start[T[keep[q]][size_t(c)] + 1]++;
        for (size_t i = 0; i < P.size(); ++i) start[i + 1] += start[i];
        std::vector<uint32_t> inc(start.back()), fill(start.begin(), start.end() - 1);
        for (size_t q = 0; q < keep.size(); ++q)
            for (int c = 0; c < 3; ++c) inc[fill[T[keep[q]][size_t(c)]]++] = uint32_t(q);
        auto cornerAngle = [&](size_t q, uint32_t v) {
            const auto& t = T[keep[q]];
            int c = t[0] == v ? 0 : t[1] == v ? 1 : 2;
            V p = P[v], a = P[t[size_t((c + 1) % 3)]] - p, b = P[t[size_t((c + 2) % 3)]] - p;
            normalize(a);
            normalize(b);
            return std::acos(std::max(-1.0, std::min(1.0, dot(a, b))));
        };
        // per vertex: list of emitted (normal, index)
        std::vector<std::vector<std::pair<std::array<float, 3>, uint32_t>>> emitted(P.size());
        std::vector<std::array<uint32_t, 3>> outT(keep.size());
        for (size_t q = 0; q < keep.size(); ++q) {
            for (int c = 0; c < 3; ++c) {
                uint32_t v = T[keep[q]][size_t(c)];
                V acc{0, 0, 0};
                for (uint32_t s = start[v]; s < start[v + 1]; ++s) {
                    uint32_t o = inc[s];
                    if (dot(tn[q], tn[o]) >= cosC) acc = acc + tn[o] * cornerAngle(o, v);
                }
                if (normalize(acc) <= 0) acc = tn[q];
                std::array<float, 3> nf = {float(acc.x), float(acc.y), float(acc.z)};
                uint32_t id = UINT32_MAX;
                for (auto& e : emitted[v])
                    if (std::fabs(e.first[0] - nf[0]) < 1e-5f && std::fabs(e.first[1] - nf[1]) < 1e-5f &&
                        std::fabs(e.first[2] - nf[2]) < 1e-5f) {
                        id = e.second;
                        break;
                    }
                if (id == UINT32_MAX) {
                    id = uint32_t(part.verts.size());
                    Vertex vx{};
                    vx.pos[0] = float(P[v].x), vx.pos[1] = float(P[v].y), vx.pos[2] = float(P[v].z);
                    vx.nrm[0] = nf[0], vx.nrm[1] = nf[1], vx.nrm[2] = nf[2];
                    part.verts.push_back(vx);
                    emitted[v].push_back({nf, id});
                }
                outT[q][size_t(c)] = id;
            }
        }
        std::vector<size_t> ord(keep.size());
        for (size_t q = 0; q < ord.size(); ++q) ord[q] = q;
        std::stable_sort(ord.begin(), ord.end(), [&](size_t a, size_t b) { return M[keep[a]] < M[keep[b]]; });
        for (size_t i = 0; i < ord.size(); ++i) {
            int mat = M[keep[ord[i]]];
            if (part.submeshes.empty() || part.submeshes.back().material != mat)
                part.submeshes.push_back({mat, uint32_t(part.indices.size()), 0});
            for (int c = 0; c < 3; ++c) part.indices.push_back(outT[ord[i]][size_t(c)]);
            part.submeshes.back().indexCount += 3;
        }
        return part;
    }
};

// ------------------------------------------------------------------------------------------ primitives
inline V pitchXf(V p, V ctr, double pitch) {   // Matrix.Translation(ctr) @ Matrix.Rotation(-pitch, 'Y') (Blender)
    double c = std::cos(pitch), s = std::sin(pitch);
    return {p.x + ctr.x, p.y * c + p.z * s + ctr.y, p.z * c - p.y * s + ctr.z};
}

void addOriented(PolyMesh& m, std::vector<int> idx, int mat, V outward) {
    PolyMesh::Face f{std::move(idx), mat};
    if (dot(newell(m, f), outward) < 0) flipFace(f);
    m.f.push_back(std::move(f));
}

// interior_builder.rbox: box of size (sx, sy, sz) whose edges are rounded with radius r (circular profile, segs
// segments per quarter, spherical corners), pitched about x (top rearwards) and moved to ctr.
void rbox(PolyMesh& m, V ctr, V size, double r, int mat, double pitch, int segs) {
    double sx = size.x, sy = size.y, sz = size.z;
    r = std::min(r, 0.49 * std::min({sx, sy, sz}));
    double hx = 0.5 * std::fabs(sx), hy = 0.5 * std::fabs(sy), hz = 0.5 * std::fabs(sz);
    int base = int(m.v.size());
    if (!(r > 0.0005)) {
        for (int i = 0; i < 8; ++i)
            m.addV(pitchXf({(i & 1) ? hx : -hx, (i & 2) ? hy : -hy, (i & 4) ? hz : -hz}, ctr, pitch));
        const int F[6][4] = {{0, 2, 6, 4}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 1, 3, 2}, {4, 5, 7, 6}};
        const V out[6] = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}};
        for (int k = 0; k < 6; ++k) {
            V o = pitchXf(out[k], {0, 0, 0}, pitch);
            addOriented(m, {base + F[k][0], base + F[k][1], base + F[k][2], base + F[k][3]}, mat, o);
        }
        return;
    }
    const int s = std::max(1, segs);
    const double ex = hx - r, ey = hy - r, ez = hz - r;
    const int perOct = (s + 1) * (s + 2) / 2;
    auto vid = [&](int oct, int i, int j) {   // k = s - i - j
        int off = 0;
        for (int a = 0; a < i; ++a) off += s + 1 - a;
        return base + oct * perOct + off + j;
    };
    auto sgn = [](int oct, int axis) { return (oct >> axis) & 1 ? 1.0 : -1.0; };
    std::vector<V> nrm;   // local normals per vertex (for orientation)
    for (int oct = 0; oct < 8; ++oct) {
        double gx = sgn(oct, 0), gy = sgn(oct, 1), gz = sgn(oct, 2);
        for (int i = 0; i <= s; ++i)
            for (int j = 0; j <= s - i; ++j) {
                int k = s - i - j;
                V n{gx * std::sin(i * kPi / (2 * s)), gy * std::sin(j * kPi / (2 * s)), gz * std::sin(k * kPi / (2 * s))};
                normalize(n);
                V p{gx * ex + r * n.x, gy * ey + r * n.y, gz * ez + r * n.z};
                m.addV(pitchXf(p, ctr, pitch));
                nrm.push_back(n);
            }
    }
    auto outw = [&](std::initializer_list<int> ids) {
        V o{0, 0, 0};
        for (int id : ids) o = o + nrm[size_t(id - base)];
        return pitchXf(o, {0, 0, 0}, pitch);
    };
    // corner patches
    for (int oct = 0; oct < 8; ++oct)
        for (int i = 0; i < s; ++i)
            for (int j = 0; j < s - i; ++j) {
                int a = vid(oct, i, j), b = vid(oct, i + 1, j), c = vid(oct, i, j + 1);
                addOriented(m, {a, b, c}, mat, outw({a, b, c}));
                if (i + j <= s - 2) {
                    int d = vid(oct, i + 1, j + 1);
                    addOriented(m, {b, d, c}, mat, outw({b, d, c}));
                }
            }
    // edge strips: octants that differ in the sign of one axis, along their boundary where that index is 0
    for (int axis = 0; axis < 3; ++axis)
        for (int oct = 0; oct < 8; ++oct) {
            if ((oct >> axis) & 1) continue;
            int o2 = oct | (1 << axis);
            auto bv = [&](int o, int t) {   // t-th vertex of the boundary index_axis == 0
                if (axis == 0) return vid(o, 0, t);           // i = 0: j = t, k = s - t
                if (axis == 1) return vid(o, t, 0);           // j = 0: i = t
                return vid(o, t, s - t);                      // k = 0: i = t, j = s - t
            };
            for (int t = 0; t < s; ++t) {
                int a = bv(oct, t), b = bv(oct, t + 1), c = bv(o2, t + 1), d = bv(o2, t);
                addOriented(m, {a, b, c, d}, mat, outw({a, b}));
            }
        }
    // flat faces
    for (int axis = 0; axis < 3; ++axis)
        for (int side = 0; side < 2; ++side) {
            std::vector<int> ids;
            int o1 = axis == 0 ? 1 : 0, o2 = axis == 2 ? 1 : 2;   // the two other axes
            const int cyc[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
            for (auto& c : cyc) {
                int oct = (side << axis) | (c[0] << o1) | (c[1] << o2);
                ids.push_back(axis == 0 ? vid(oct, s, 0) : axis == 1 ? vid(oct, 0, s) : vid(oct, 0, 0));
            }
            V o{0, 0, 0};
            (axis == 0 ? o.x : axis == 1 ? o.y : o.z) = side ? 1.0 : -1.0;
            addOriented(m, ids, mat, pitchXf(o, {0, 0, 0}, pitch));
        }
}

// interior_builder.torus: ring in the x-y plane (wheel facing +z), tilted by pitch about x.
void torus(PolyMesh& m, V ctr, double R, double r, int mat, double pitch, int nu, int nv) {
    int base = int(m.v.size());
    for (int i = 0; i < nu; ++i) {
        double a = 2 * kPi * i / nu;
        for (int j = 0; j < nv; ++j) {
            double b = 2 * kPi * j / nv;
            double rr = R + r * std::cos(b);
            m.addV(pitchXf({rr * std::cos(a), rr * std::sin(a), r * std::sin(b)}, ctr, pitch));
        }
    }
    auto id = [&](int i, int j) { return base + (i % nu) * nv + (j % nv); };
    for (int i = 0; i < nu; ++i)
        for (int j = 0; j < nv; ++j) m.addF({id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)}, mat);
}

// ------------------------------------------------------------------------------------------ level of detail
struct Lod {
    int segs, nu, nv, hz, hx, arch, chin, side, floorN;
    explicit Lod(double f) {
        f = std::max(1.0, f);
        auto sc = [&](int n, int lo) { return f == 1.0 ? n : std::max(lo, int(std::lround(n / f))); };
        segs = sc(3, 1);
        nu = sc(40, 10);
        nv = sc(12, 4);
        hz = sc(40, 10);
        hx = sc(14, 4);
        arch = sc(40, 12);
        chin = sc(30, 10);
        side = sc(160, 40);
        floorN = sc(40, 12) + 1;
    }
};

struct Ctx {
    const Body& b;
    const Design& d;
    const HalfMesh& hm;
    std::function<int(const char*)> mat;
    Lod lod;
    double x_hub_f = 0, x_hub_r = 0;
};

double Xb(const Body& b, double z, double y) { return b.X(z, y); }
double topY(const Body& b, double x, double z) { return b.top_y(x, z); }

// ------------------------------------------------------------------------------------------ underbody
std::vector<std::pair<double, double>> archOutline(const Body& b, int axle, double grow, int n) {
    const Design& d = b.d;
    double zh = axle == 0 ? b.zF : b.zR;
    double yh = axle == 0 ? d.rf : d.rr;
    double R = (axle == 0 ? d.Raf : d.Rar) + grow;
    double p = 2.0 + 1.4 * d.arch_trap;
    std::vector<std::pair<double, double>> pts;
    pts.push_back({zh - R, b.y_low(zh - R) - 0.01});
    for (int k = 0; k <= n; ++k) {
        double t = kPi * (1.0 - double(k) / n);
        double c = std::cos(t), s = std::sin(t);
        double rr = 1.0 / std::pow(std::pow(std::fabs(c), p) + std::pow(std::fabs(s), p), 1.0 / p);
        pts.push_back({zh + R * c * rr, yh + R * s * rr});
    }
    pts.push_back({zh + R, b.y_low(zh + R) - 0.01});
    return pts;
}

void buildLiners(Ctx& c, PartBuilder& out) {
    const Body& b = c.b;
    const Design& d = c.d;
    int ml = c.mat("Wheelhouse_Liner");
    for (int axle = 0; axle < 2; ++axle) {
        double xh = axle == 0 ? c.x_hub_f : c.x_hub_r, tw = axle == 0 ? d.twf : d.twr;
        auto pts = archOutline(b, axle, 0.0, c.lod.arch);
        double x_in = xh - 0.5 * tw - 0.07;
        for (int side = 1; side >= -1; side -= 2) {
            PolyMesh m;
            std::vector<int> outer, inner;
            for (auto& zy : pts) {
                double z = zy.first, y = zy.second;
                double xo = Xb(b, std::min(std::max(z, b.z_rc), b.z_fc), std::max(y, b.y_low(z))) - 0.012;
                outer.push_back(m.addV({side * xo, y, z}));
                inner.push_back(m.addV({side * x_in, y, z}));
            }
            for (size_t k = 0; k + 1 < pts.size(); ++k) {
                if (side > 0)
                    m.addF({outer[k], outer[k + 1], inner[k + 1], inner[k]}, ml);
                else
                    m.addF({outer[k], inner[k], inner[k + 1], outer[k + 1]}, ml);
            }
            std::vector<int> wall = inner;
            if (side < 0) std::reverse(wall.begin(), wall.end());
            m.addF(wall, ml);
            recalcNormals(m);
            out.add(solidify(m, 0.004, [](int mm) { return mm; }));
        }
    }
}

std::vector<V2> undertrayOutline(Ctx& c) {
    const Body& b = c.b;
    const Design& d = c.d;
    std::vector<V2> pts;
    for (double ph : np_linspace(1.0, 0.0, size_t(c.lod.chin))) {
        Vec3 p = b.front->points(ph, 0.0);
        pts.push_back({std::max(0.0, p.x - 0.012), p.z - 0.012});
    }
    for (double z : np_linspace(b.z_fc, b.z_rc, size_t(c.lod.side))) {
        double x = Xb(b, z, b.y_low(z) + 0.005) - 0.02;
        for (int axle = 0; axle < 2; ++axle) {
            double xh = axle == 0 ? c.x_hub_f : c.x_hub_r, tw = axle == 0 ? d.twf : d.twr;
            double zh = axle == 0 ? b.zF : b.zR;
            double R = (axle == 0 ? d.Raf : d.Rar) + 0.02;
            if (std::fabs(z - zh) < R) x = std::min(x, xh - 0.5 * tw - 0.07 - 0.008);
        }
        pts.push_back({x, z});
    }
    for (double ph : np_linspace(0.0, 1.0, size_t(c.lod.chin))) {
        Vec3 p = b.rear->points(ph, 0.0);
        pts.push_back({std::max(0.0, p.x - 0.012), p.z + 0.012});
    }
    std::vector<V2> full = pts;
    for (size_t i = pts.size() - 2; i >= 1; --i) full.push_back({-pts[i].x, pts[i].y});
    return full;
}

void buildUndertray(Ctx& c, PartBuilder& out) {
    const Body& b = c.b;
    std::vector<V2> full = undertrayOutline(c);
    size_t n = full.size();
    std::vector<std::array<int, 2>> edges(n);
    for (size_t i = 0; i < n; ++i) edges[i] = {int(i), int((i + 1) % n)};
    CdtResult r = cdt(full, edges, 1e-6);
    PipIndex inside(full);
    PolyMesh m;
    int mu = c.mat("Undertray"), mc = c.mat("Carpet");
    for (const V2& p : r.verts) m.addV({p.x, auxTrayY(b, p.y), p.y});
    for (const auto& t : r.tris) {
        const V2 &a = r.verts[size_t(t[0])], &bb = r.verts[size_t(t[1])], &cc = r.verts[size_t(t[2])];
        V2 ce{(a.x + bb.x + cc.x) / 3.0, (a.y + bb.y + cc.y) / 3.0};
        if (!inside.inside(ce)) continue;
        m.addF({t[0], t[1], t[2]}, mu);
    }
    for (auto& f : m.f)
        if (newell(m, f).y > 0) flipFace(f);   // every face looks down
    // drop unused vertices (outside triangles) so the solidify copy stays compact
    out.add(solidify(m, 0.006, [&](int) { return mc; }));
}

void tubBox(Ctx& c, PartBuilder& out, double za, double zb, int mat, double depthFloor, const double* lamp) {
    const Body& b = c.b;
    double xsMin = 1e300, ytop = 1e300;
    for (double z : np_linspace(za, zb, 8)) {
        xsMin = std::min(xsMin, b.x_e(z) - 0.10);
        ytop = std::min(ytop, topY(b, 0.0, z));
    }
    double xw = std::max(0.2, xsMin);
    ytop -= 0.03;
    double ybot = depthFloor;
    // between the wheelhouses: where the tub runs past a wheel arch it stays inside that liner's inner wall
    // (short overhangs and wide bodies put the hood over the wheels; the Python only knew the shoulder line)
    for (int axle = 0; axle < 2; ++axle) {
        const Design& d = c.d;
        double zh = axle == 0 ? b.zF : b.zR, r = axle == 0 ? d.rf : d.rr, tw = axle == 0 ? d.twf : d.twr;
        double xIn = (axle == 0 ? c.x_hub_f : c.x_hub_r) - 0.5 * tw - 0.07 - 0.012;
        double reach = r + 0.12;
        if (zb > zh - reach && za < zh + reach && ybot < r + reach) xw = std::min(xw, std::max(0.2, xIn));
    }
    for (double z : np_linspace(za, zb, 8)) ytop = std::min(ytop, topY(b, xw, z) - 0.006);
    if (ytop - ybot < 0.08) return;
    std::vector<std::pair<double, double>> half = {{xw, za}, {xw, zb}};
    if (lamp && lamp[0] < xw && za + 0.05 < lamp[1] && lamp[1] < zb)
        half = {{xw, za}, {xw, lamp[1]}, {lamp[0], lamp[1]}, {lamp[0], zb}};
    std::vector<std::pair<double, double>> plan = half;
    for (auto it = half.rbegin(); it != half.rend(); ++it) plan.push_back({-it->first, it->second});
    PolyMesh m;
    std::vector<int> lo, hi;
    for (auto& p : plan) lo.push_back(m.addV({p.first, ybot, p.second}));
    for (auto& p : plan) hi.push_back(m.addV({p.first, ytop, p.second}));
    for (size_t i = 0; i + 1 < half.size(); ++i) {
        if (std::fabs(half[i].second - half[i + 1].second) > 1e-6) {
            double x = std::min(half[i].first, half[i + 1].first);
            m.addPoly({V{-x, ybot, half[i].second}, V{x, ybot, half[i].second}, V{x, ybot, half[i + 1].second},
                       V{-x, ybot, half[i + 1].second}},
                      mat);
        }
    }
    for (size_t i = 0; i < plan.size(); ++i) {
        size_t j = (i + 1) % plan.size();
        m.addF({lo[i], lo[j], hi[j], hi[i]}, mat);
    }
    removeDoubles(m, 1e-5);
    recalcNormals(m);
    flipAll(m);
    out.add(m);
}

void buildEngineBay(Ctx& c, PartBuilder& out) {
    const Body& b = c.b;
    const Design& d = c.d;
    const HalfMesh& hm = c.hm;
    auto extent = [&](uint8_t lab, double& zmin, double& zmax) {
        zmin = 1e300, zmax = -1e300;
        bool any = false;
        for (size_t t = 0; t < hm.T.size(); ++t) {
            if (hm.L[t] != lab) continue;
            any = true;
            for (int k = 0; k < 3; ++k) {
                double z = hm.P[size_t(hm.T[t][size_t(k)])].z;
                zmin = std::min(zmin, z), zmax = std::max(zmax, z);
            }
        }
        return any;
    };
    double qmin, qmax;
    if (extent(LB_HOOD, qmin, qmax)) {
        double za = qmin + 0.02, zb = qmax - 0.04;
        double lx = 1e300, lz = 1e300;
        for (double s : {0.46, 0.71, 0.96})
            for (double t : {0.55, 0.72, 0.90}) {
                V p = auxFrontPoint(b, s, t);
                lx = std::min(lx, p.x), lz = std::min(lz, p.z);
            }
        double lamp[2] = {lx - 0.03, lz - 0.30};
        tubBox(c, out, za, zb, c.mat("Plastic_Black_Satin"), d.y_sill + 0.10, lamp);
    }
    if (extent(LB_TRUNK, qmin, qmax)) {
        double za = qmin + 0.03, zb = qmax - 0.03;
        if (!d.is_hatch && !d.open_bed)
            tubBox(c, out, za, zb, d.style != "supercar" ? c.mat("Carpet") : c.mat("Plastic_Black_Satin"),
                   d.y_sill + 0.12, nullptr);
    }
}

// ------------------------------------------------------------------------------------------ interior
void buildInterior(Ctx& c, PartBuilder& out, AuxResult::Cabin& ii) {
    const Body& b = c.b;
    const Design& D = c.d;
    const std::string& style = D.style;
    const int segs = c.lod.segs;
    auto RB = [&](PolyMesh& m, V ctr, V size, double r, int mat, double pitch = 0.0) {
        rbox(m, ctr, size, r, mat, pitch, segs);
    };
    auto finishObj = [&](PolyMesh& m) {
        recalcNormals(m);
        out.add(m);
    };
    const int mCarpet = c.mat("Carpet"), mDash = c.mat("Dash_Soft"), mScreen = c.mat("Screen_UI"),
              mLeather = c.mat("Leather_Main"), mLeather2 = c.mat("Leather_Secondary"),
              mHead = c.mat("Headliner_Alcantara");

    double hp = 0.22;
    if (style == "supercar") hp = 0.11;
    else if (style == "fastback_gt") hp = 0.16;
    else if (style == "fastback") hp = 0.17;
    else if (style == "sedan") hp = 0.22;
    else if (style == "hatch") hp = 0.24;
    else if (style == "suv") hp = 0.30;
    else if (style == "offroad" || style == "pickup") hp = 0.32;
    else if (style == "rear_engine") hp = 0.15;
    else if (style == "van") hp = 0.34;
    // a van's cabin sits on top of the front wheels
    const double y_floor = D.y_sill + (style == "van" ? 0.20 : 0.075);
    const double z_cowl = D.z_cowl;
    const double y_belt = D.y_belt_f;
    auto x_in = [&](double z, double y) { return Xb(b, z, y) - 0.075; };

    // ---- stations
    const double z_toe = z_cowl - 0.20;
    const double z_dash_front = z_cowl - 0.02;
    const double z_dash_rear = z_cowl - 0.47;
    double z_hp_f = z_cowl - (style == "supercar" ? 1.0 : 1.10);
    if (c.hm.st.z_B) z_hp_f = std::max(z_hp_f, *c.hm.st.z_B + 0.10);
    if (style == "pickup")   // a very short cab: the front seats move up until their backrests clear the cab's rear glass
        while (z_hp_f < z_cowl - 0.86 && topY(b, 0.45, z_hp_f - 0.40) - 0.065 < y_floor + hp + 0.62) z_hp_f += 0.02;
    bool seats_rear = style != "supercar";
    double z_hp_r = z_hp_f - 0.84;
    double z_rear_limit = D.z_blb + (!D.is_hatch ? 0.30 : 0.0);
    if (style == "hatch" || style == "suv" || style == "offroad" || style == "fastback" || style == "fastback_gt" || style == "wagon" || style == "van")
        z_rear_limit = std::max(D.z_tail + 0.55, D.z_rhdr - 0.25);
    if (seats_rear && z_hp_r - 0.32 < z_rear_limit) {
        z_hp_r = z_rear_limit + 0.32;
        if (z_hp_f - z_hp_r < 0.66) seats_rear = false;
    }
    if (seats_rear && style == "pickup") {   // an upright cab wall right behind the bench: its backrest stays in front of the glass
        double yb = y_floor + hp + 0.04;
        while (z_hp_f - z_hp_r >= 0.66 && topY(b, 0.45, z_hp_r - 0.36) - 0.065 < yb + 0.50) z_hp_r += 0.02;
        if (z_hp_f - z_hp_r < 0.66) seats_rear = false;
    }
    const double x_drv = std::min(0.37, 0.5 * x_in(z_hp_f, y_belt - 0.05));
    auto roof_in = [&](double x, double z) { return topY(b, x, z) - 0.045; };

    // ---- floor, toe board, rear end
    double z_floor_rear = seats_rear ? (z_hp_r - 0.42) : (z_hp_f - 0.45);
    if (D.is_hatch && style != "fastback" && style != "fastback_gt") z_floor_rear = D.z_tail + 0.30;
    double xf = 1e300;
    for (double z : np_linspace(z_floor_rear, z_toe, 12)) xf = std::min(xf, x_in(z, y_floor + 0.1));
    struct Tub { double zh, R, xl; };
    auto tub = [&](int axle) {
        double zh = axle == 0 ? D.zF : D.zR, yh = axle == 0 ? D.rf : D.rr, R = axle == 0 ? D.Raf : D.Rar;
        double tuck = axle == 0 ? D.tuck_f : D.tuck_r, tw = axle == 0 ? D.twf : D.twr;
        return Tub{zh, R + 0.075, Xb(b, zh, yh) - tuck - tw - 0.07 - 0.065};
    };
    {
        PolyMesh m;
        std::vector<double> zs = {z_floor_rear, z_toe};
        for (int ax = 0; ax < 2; ++ax) {
            Tub t = tub(ax);
            for (double z : {t.zh - t.R, t.zh + t.R})
                if (z_floor_rear < z && z < z_toe) zs.push_back(z);
        }
        for (double z : np_linspace(z_floor_rear, z_toe, size_t(c.lod.floorN))) zs.push_back(z);
        std::sort(zs.begin(), zs.end());
        zs.erase(std::unique(zs.begin(), zs.end()), zs.end());   // the Python set
        std::vector<double> zk;
        for (size_t i = 0; i < zs.size(); ++i)
            if (i == 0 || zs[i] - zs[i - 1] > 1e-4) zk.push_back(zs[i]);
        auto y_fl = [&](double z) { return std::max(y_floor, auxTrayY(b, z) + 0.055); };
        std::vector<std::pair<double, double>> edge;
        for (size_t i = 0; i + 1 < zk.size(); ++i) {
            double w_ = xf;
            for (int ax = 0; ax < 2; ++ax) {
                Tub t = tub(ax);
                if (std::fabs(0.5 * (zk[i] + zk[i + 1]) - t.zh) < t.R) w_ = std::min(w_, t.xl);
            }
            edge.push_back({w_, zk[i]});
            edge.push_back({w_, zk[i + 1]});
        }
        auto quad = [&](V a, V bq, V cq, V dq) { m.addPoly({a, bq, cq, dq}, mCarpet); };
        size_t n_ = edge.size() / 2;
        for (size_t i = 0; i < n_; ++i) {
            double w = edge[2 * i].first, a = edge[2 * i].second, cz = edge[2 * i + 1].second;
            double ya = y_fl(a), yc = y_fl(cz);
            quad({w, ya, a}, {-w, ya, a}, {-w, yc, cz}, {w, yc, cz});
            quad({w, yc - 0.03, cz}, {-w, yc - 0.03, cz}, {-w, ya - 0.03, a}, {w, ya - 0.03, a});
            for (int s : {1, -1}) {
                V q[4] = {{s * w, ya - 0.03, a}, {s * w, ya, a}, {s * w, yc, cz}, {s * w, yc - 0.03, cz}};
                if (s > 0) quad(q[0], q[1], q[2], q[3]);
                else quad(q[3], q[2], q[1], q[0]);
            }
            double nxt = i + 1 < n_ ? edge[2 * i + 2].first : 0.0;
            double prv = i ? edge[2 * i - 1].first : 0.0;
            struct EW { double o, y, z; int d; } ews[2] = {{nxt, yc, cz, 1}, {prv, ya, a, -1}};
            for (const EW& e : ews) {
                if (w > e.o + 1e-6) {
                    for (int s : {1, -1}) {
                        V q[4] = {{s * e.o, e.y - 0.03, e.z}, {s * w, e.y - 0.03, e.z}, {s * w, e.y, e.z}, {s * e.o, e.y, e.z}};
                        if (s * e.d > 0) quad(q[0], q[1], q[2], q[3]);
                        else quad(q[3], q[2], q[1], q[0]);
                    }
                }
            }
        }
        removeDoubles(m, 1e-5);
        // transmission tunnel
        double zc = seats_rear ? 0.5 * (z_hp_r + z_toe) : 0.5 * (z_hp_f + z_toe);
        RB(m, {0.0, y_floor + 0.07, zc}, {0.26, 0.16, z_toe - (seats_rear ? z_hp_r : z_hp_f) - 0.10}, 0.05, mCarpet);
        finishObj(m);
    }
    const double y_dash_bot = y_floor + 0.30;
    {
        PolyMesh m;
        double L = std::hypot(z_dash_front - z_toe, y_dash_bot - y_floor);
        double ang = std::atan2(z_dash_front - z_toe, y_dash_bot - y_floor);
        double x_tyre_in = Xb(b, D.zF, D.rf) - D.tuck_f - D.twf - 0.07;
        double xt = z_dash_front < D.zF - D.Raf - 0.05 ? xf : std::min(xf, x_tyre_in);
        RB(m, {0.0, 0.5 * (y_floor + y_dash_bot), 0.5 * (z_toe + z_dash_front) + 0.02}, {2 * xt, L, 0.03}, 0.01,
           mCarpet, -ang);
        finishObj(m);
    }

    // ---- dash
    const double y_dash_top = D.y_cowl - 0.015;
    const double xd = x_in(z_cowl - 0.25, y_dash_top - 0.05) - 0.005;
    {
        PolyMesh m;
        double z_arch = D.zF - D.Raf - 0.05;
        double x_tyre_in = Xb(b, D.zF, D.rf) - D.tuck_f - D.twf - 0.07;
        double z_full = std::min(z_dash_front, z_arch);
        RB(m, {0.0, 0.5 * (y_dash_bot + y_dash_top), 0.5 * (z_full + z_dash_rear)},
           {2 * xd, y_dash_top - y_dash_bot, z_full - z_dash_rear}, 0.05, mDash);
        if (z_dash_front > z_full + 0.02) {
            double xn = std::min(xd, x_tyre_in);
            RB(m, {0.0, 0.5 * (y_dash_bot + y_dash_top), 0.5 * (z_dash_front + z_full - 0.04)},
               {2 * xn, y_dash_top - y_dash_bot, z_dash_front - z_full + 0.04}, 0.05, mDash);
        }
        finishObj(m);
    }
    {
        PolyMesh m;
        RB(m, {x_drv, y_dash_top + 0.035, z_dash_rear + 0.10}, {0.36, 0.08, 0.20}, 0.03, mDash);
        finishObj(m);
    }
    {
        PolyMesh m;
        RB(m, {x_drv, y_dash_top + 0.02, z_dash_rear - 0.005}, {0.30, 0.10, 0.012}, 0.004, mScreen, 0.25);
        finishObj(m);
    }
    {
        PolyMesh m;
        RB(m, {0.0, y_dash_top - 0.06, z_dash_rear - 0.01}, {0.26, 0.16, 0.014}, 0.005, mScreen, 0.12);
        finishObj(m);
    }

    // ---- console
    {
        PolyMesh m;
        double z0 = z_hp_f - 0.12, z1 = z_dash_rear + 0.05;
        RB(m, {0.0, y_floor + 0.12, 0.5 * (z0 + z1)}, {0.22, 0.24, z1 - z0}, 0.04, mDash);
        RB(m, {0.0, y_floor + 0.25, z_hp_f + 0.05}, {0.18, 0.05, 0.30}, 0.02, mLeather2);
        finishObj(m);
    }

    // ---- steering
    double y_sw = y_floor + hp + 0.42;
    const double z_sw = z_dash_rear - 0.14;
    y_sw = std::min(y_sw, y_dash_top - 0.02);
    {
        PolyMesh m;
        torus(m, {x_drv, y_sw, z_sw}, 0.185, 0.016, mLeather, 0.42, c.lod.nu, c.lod.nv);
        RB(m, {x_drv, y_sw, z_sw + 0.02}, {0.11, 0.11, 0.05}, 0.02, mDash, 0.42);
        for (double a : {0.0, kPi, 1.5 * kPi}) {
            double cx = std::cos(a) * 0.09, cy = std::sin(a) * 0.09;
            bool horiz = std::fabs(cx) > 0.01;
            RB(m, {x_drv + cx, y_sw + cy * std::cos(0.42), z_sw + 0.012 - cy * std::sin(0.42)},
               {horiz ? 0.16 : 0.03, horiz ? 0.03 : 0.16, 0.02}, 0.008, mDash, 0.42);
        }
        finishObj(m);
    }
    {
        PolyMesh m;
        const double Lc = 0.30;
        RB(m, {x_drv, y_sw + 0.06 * std::sin(0.42) + 0.02, z_sw + 0.16}, {0.08, 0.08, Lc}, 0.03, mDash,
           0.42 - kPi / 2 + kPi / 2);
        finishObj(m);
    }

    // ---- seats
    auto seat = [&](double x, double z_hp, double y_cush, double bench_w, bool rear) {
        PolyMesh m;
        double w = bench_w > 0 ? bench_w : 0.50;
        double cz = z_hp + 0.20;
        {   // the outer top corner of the backrest stays inside the side glass (narrow, strongly leaning greenhouses)
            double yt = y_cush + 0.66, zt = z_hp - 0.30, xo = std::fabs(x) + 0.5 * w;
            yt = std::min(yt, roof_in(std::fabs(x), z_hp - 0.15) - 0.12 + 0.06);
            double lim = xo;
            while (lim > 0.40 && topY(b, lim, zt) < yt + 0.02) lim -= 0.005;
            if (lim < xo) {
                double d_ = xo - lim, in = std::min(d_, std::max(0.0, std::fabs(x) - 0.5 * w - 0.03));
                x = std::copysign(std::fabs(x) - in, x);
                w -= std::min(0.12, 2.0 * (d_ - in));
            }
        }
        RB(m, {x, y_cush - 0.06, cz}, {w, 0.14, 0.50}, 0.04, mLeather);
        if (!rear)
            for (int sx : {-1, 1}) RB(m, {x + sx * (w * 0.5 - 0.035), y_cush - 0.02, cz}, {0.07, 0.17, 0.46}, 0.03, mLeather2);
        double roof = roof_in(std::fabs(x), z_hp - 0.15);
        double hb = std::max(0.42, std::min(0.68, roof - 0.12 - y_cush));
        double rec = (rear ? 25.0 : 22.0) * kPi / 180.0;
        auto clear = [&](double h_, bool rest) {
            double top = h_ + (rest ? 0.18 : 0.0);
            double zc = z_hp - 0.06 - top * std::sin(rec), yc = y_cush + top * std::cos(rec);
            double hw = 0.5 * (rest ? std::min(0.26, w * 0.55) : w);
            for (double dx_ : {-hw, 0.0, hw})
                for (double dz_ : {-0.10, 0.0})
                    if (yc + 0.02 > roof_in(std::fabs(x + dx_), zc + dz_) + 0.02) return false;
            return true;
        };
        // in a very short cabin the front seats too stand right in front of the rear window
        while (hb > 0.36 && !(clear(hb, true) && clear(hb, false))) hb -= 0.01;
        double by = y_cush + 0.5 * hb * std::cos(rec);
        double bz = z_hp - 0.06 - 0.5 * hb * std::sin(rec);
        RB(m, {x, by, bz}, {w, hb, 0.13}, 0.045, mLeather, rec);
        if (!rear)
            for (int sx : {-1, 1})
                RB(m, {x + sx * (w * 0.5 - 0.035), by, bz + 0.03}, {0.07, hb * 0.86, 0.17}, 0.03, mLeather2, rec);
        double hy = y_cush + hb * std::cos(rec) + 0.08;
        double hz = z_hp - 0.06 - hb * std::sin(rec) - 0.03;
        if (hy + 0.09 < roof - 0.02 && clear(hb, true))
            RB(m, {x, hy, hz}, {std::min(0.26, w * 0.55), 0.17, 0.10}, 0.04, mLeather2, rec);
        finishObj(m);
    };
    const double y_cf = y_floor + hp;
    seat(x_drv, z_hp_f, y_cf, 0.0, false);
    seat(-x_drv, z_hp_f, y_cf, 0.0, false);
    if (seats_rear) {
        double xr = std::min(x_drv, 0.5 * x_in(z_hp_r, y_belt - 0.05) + 0.02);
        double y_cr = y_cf + 0.04;
        y_cr = std::min(y_cr, roof_in(xr, z_hp_r - 0.1) - 0.90);
        y_cr = std::max(y_cr, y_floor + 0.14);
        seat(xr, z_hp_r, y_cr, 0.52, true);
        seat(-xr, z_hp_r, y_cr, 0.52, true);
        // a van has a third row over the rear axle
        if (style == "van" && z_hp_r - 0.90 - 0.45 > D.z_tail + 0.35) {
            seat(xr, z_hp_r - 0.90, y_cr + 0.06, 0.52, true);
            seat(-xr, z_hp_r - 0.90, y_cr + 0.06, 0.52, true);
        }
    }

    // ---- headliner: the roof skin offset inwards, between the headers and the rails
    {
        PolyMesh m;
        double z0 = D.z_rhdr - 0.02, z1 = D.z_hdr + 0.02;
        int nz = c.lod.hz, nx = c.lod.hx;
        std::vector<std::vector<int>> grid;
        // a header that bows forwards at its ends: there the rows would run down into the rear window, so the cloth
        // ends where the roof does (measured on the first row, one start per column)
        std::vector<double> zst(size_t(2 * nx + 1), z0);
        {
            auto s = b.section(z0);
            double xr_ = np_interp(s->uR, s->u, s->x) - 0.03;
            for (int j = -nx; j <= nx; ++j) {
                double x = std::fabs(xr_ * j / nx), &z = zst[size_t(j + nx)];
                while (z < z0 + 0.45 && topY(b, x, z) < topY(b, x, z + 0.12) - 0.055) z += 0.01;
            }
        }
        for (int i = 0; i <= nz; ++i) {
            double z = z0 + (z1 - z0) * i / nz;
            auto s = b.section(z);
            double xr_ = np_interp(s->uR, s->u, s->x) - 0.03;
            std::vector<int> row;
            for (int j = -nx; j <= nx; ++j) {
                double x = xr_ * j / nx, zj = std::max(z, zst[size_t(j + nx)] + 1e-4 * i);
                double y = topY(b, std::fabs(x), zj) - 0.035;
                row.push_back(m.addV({x, y, zj}));
            }
            grid.push_back(row);
        }
        for (int i = 0; i < nz; ++i)
            for (int j = 0; j < 2 * nx; ++j)
                m.addF({grid[size_t(i)][size_t(j)], grid[size_t(i)][size_t(j + 1)], grid[size_t(i + 1)][size_t(j + 1)],
                        grid[size_t(i + 1)][size_t(j)]},
                       mHead);
        finishObj(m);
    }

    // ---- parcel shelf / boot wall (three box sedans and coupes with a deck)
    if (!D.is_hatch && seats_rear) {
        PolyMesh m;
        double za = D.z_blb + 0.03, zb = z_hp_r - 0.30;
        if (zb - za > 0.05) {
            double yps = std::min({D.y_belt_r - 0.03, topY(b, 0.0, za) - 0.05, topY(b, 0.0, za - 0.02) - 0.05});   // a sloping tail lies below the belt
            double xs = x_in(0.5 * (za + zb), yps) - 0.02;
            for (double z : {za, za - 0.02, zb}) xs = std::min(xs, Xb(b, z, yps + 0.01) - 0.025);   // a tail that narrows quickly
            for (double h : {0.6, 0.8, 1.0})   // and in front of the tail, which curves forwards towards its corners
                for (double ph : np_linspace(0.0, 1.0, 41)) {
                    Vec3 q = b.rear->points(ph, h);
                    if (q.x > 0.3 && q.z > za - 0.045) xs = std::min(xs, q.x - 0.02);
                }
            auto under = [&](double x) {   // and below the skin where the deck rolls over to the side
                for (double z : {za - 0.02, za, 0.5 * (za + zb), zb}) if (topY(b, x, z) < yps + 0.018) return false;
                return true;
            };
            while (xs > 0.45 && !under(xs)) xs -= 0.01;
            while (yps > y_floor + 0.25 && !under(xs)) yps -= 0.01;
            RB(m, {0.0, yps, 0.5 * (za + zb)}, {2 * xs, 0.02, zb - za}, 0.008, mCarpet);
            double xw = xs;
            for (int ax = 0; ax < 2; ++ax) {
                Tub t = tub(ax);
                if (std::fabs(za - t.zh) < t.R + 0.02) xw = std::min(xw, t.xl);
            }
            double yw = std::max(y_floor, auxTrayY(b, za) + 0.055);
            RB(m, {0.0, 0.5 * (yw + yps), za + 0.01}, {2 * xw, yps - yw, 0.02}, 0.008, mCarpet);
        }
        finishObj(m);
    }
    ii = {x_drv, y_cf, z_hp_f};
}

// ------------------------------------------------------------------------------------------ bays
using PatchFn = std::function<V(double, double)>;
struct BayDef {
    int host = PK_STATIC;
    PatchFn fn;
    V hint{0, 0, 1};
    double margin = 0.0008;
};

std::array<BayDef, BAY_COUNT> bayDefs(const Body& b, const Stations& st) {
    const Design& d = b.d;
    std::array<BayDef, BAY_COUNT> B;
    auto F = [&b](double s, double t) { return auxFrontPoint(b, s, t); };
    auto R = [&b](double s, double t) { return auxRearPoint(b, s, t); };
    B[BAY_HEADLAMP] = {PK_STATIC, [F](double u, double v) {
                           return F(lerp(0.46, 0.96, 0.5 * (u + 1)), lerp(0.55, 0.90, 0.5 * (v + 1)));
                       }, {0.20, 0.12, 1.0}};
    double glo = 0.36, ghi = d.style != "supercar" ? 0.86 : 0.72;
    B[BAY_GRILLE] = {PK_STATIC, [F, glo, ghi](double u, double v) {
                         return F(0.44 * u, lerp(glo, ghi, 0.5 * (v + 1)));
                     }, {0.0, 0.05, 1.0}};
    B[BAY_BUMPER_F] = {PK_STATIC, [F](double u, double v) { return F(0.88 * u, lerp(0.05, 0.32, 0.5 * (v + 1))); },
                       {0.0, -0.05, 1.0}};
    const bool gate = b.gate.has_value();
    B[BAY_BUMPER_R] = {PK_STATIC, [R, gate](double u, double v) {
                           return R(0.86 * u, lerp(0.06, gate ? 0.30 : 0.36, 0.5 * (v + 1)));
                       }, {0.0, -0.10, -1.0}};
    int pk_rear = gate ? PK_TRUNK : PK_STATIC;
    if (d.open_bed)   // on the posts beside the tailgate
        B[BAY_TAILLAMP] = {PK_STATIC, [R](double u, double v) {
                               return R(lerp(0.885, 1.045, 0.5 * (u + 1)), lerp(0.50, 0.90, 0.5 * (v + 1)));
                           }, {0.45, 0.04, -1.0}};
    else
    B[BAY_TAILLAMP] = {pk_rear, [R](double u, double v) {
                           return R(lerp(0.46, 0.90, 0.5 * (u + 1)), lerp(0.52, 0.74, 0.5 * (v + 1)));
                       }, {0.18, 0.08, -1.0}};
    B[BAY_TAILBAR] = {pk_rear, [R, tb = d.open_bed ? 0.76 : 0.88](double u, double v) { return R(tb * u, lerp(0.54, 0.72, 0.5 * (v + 1))); },
                      {0.0, 0.06, -1.0}};
    auto top = [&b](double x, double z) { return V{x, b.top_y(std::fabs(x), z), z}; };
    const double z_hr = d.z_cowl + 0.10, z_hf = b.z_nose_top - 0.10;
    B[BAY_HOOD] = {PK_HOOD, [&b, top, z_hr, z_hf](double u, double v) {
                       double z = lerp(z_hr, z_hf, lerp(0.18, 0.78, 0.5 * (v + 1)));
                       return top(0.40 * u * (b.x_e(z) - 0.06), z);
                   }, {0.0, 1.0, 0.15}};
    const bool is_hatch = d.is_hatch;
    const double z_blb = d.z_blb;
    B[BAY_SPOILER_DECK] = {PK_TRUNK, [&b, top, is_hatch, z_blb](double u, double v) {
                               double z0 = b.z_tail_top + 0.06;
                               double z1 = !is_hatch ? std::min(z0 + 0.22, z_blb - 0.08) : z0 + 0.18;
                               if (z1 < z0 + 0.10) z1 = z0 + 0.12;
                               double z = lerp(z0, z1, 0.5 * (v + 1));
                               return top(0.84 * u * (b.x_e(z) - 0.08), z);
                           }, {0.0, 1.0, -0.15}, 0.004};
    const double z_rhdr = d.z_rhdr;
    B[BAY_SPOILER_ROOF] = {is_hatch ? PK_TRUNK : PK_STATIC, [&b, top, z_rhdr](double u, double v) {
                               double z = lerp(z_rhdr + 0.06, z_rhdr + 0.24, 0.5 * (v + 1));
                               auto s = b.section(z);
                               double xr = np_interp(s->uR, s->u, s->x) - 0.06;
                               return top(0.9 * u * xr, z);
                           }, {0.0, 1.0, -0.10}, 0.004};
    const double zm0 = std::min(st.z_df - 0.13, d.z_cowl - d.ws_wrap - 0.13);
    B[BAY_MIRROR] = {PK_DOOR, [&b, zm0](double u, double v) {
                         double z = zm0 + 0.085 * u;
                         double yc = b.y_e(z) - 0.045;
                         double y = yc + 0.065 + 0.11 * v;
                         double x = b.X(z, yc) + 0.002;
                         return V{x, y, z};
                     }, {1.0, 0.15, 0.0}};
    return B;
}

double pyRound5(double x) {   // Python round(x, 5): correctly rounded decimal
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.5f", x);
    return std::strtod(buf, nullptr);
}

struct DPatch {
    double pos[5][5][3], nrm[5][5][3];
};

DPatch makePatch(const PatchFn& fn, V hint) {
    const int G = 5;
    const double eps = 0.02;
    V oh = hint;
    normalize(oh);
    DPatch P{};
    for (int iv = 0; iv < G; ++iv) {
        double v = -1.0 + 2.0 * iv / (G - 1);
        for (int iu = 0; iu < G; ++iu) {
            double u = -1.0 + 2.0 * iu / (G - 1);
            V p = fn(u, v);
            V tu = fn(u + eps, v) - fn(u - eps, v);
            V tv = fn(u, v + eps) - fn(u, v - eps);
            V n = cross(tu, tv);
            if (len(n) < 1e-9) {
                n = oh;
            } else {
                normalize(n);
                if (dot(n, oh) < 0.0) n = -n;
            }
            double pp[3] = {p.x, p.y, p.z}, nn[3] = {n.x, n.y, n.z};
            for (int k = 0; k < 3; ++k) {
                P.pos[iv][iu][k] = pyRound5(pp[k]);
                P.nrm[iv][iu][k] = pyRound5(nn[k]);
            }
        }
    }
    return P;
}

std::array<double, 5> crRow(double f) {
    const int G = 5;
    double x = std::min(std::max(f, 0.0), G - 1 - 1e-6);
    int i1 = std::min(G - 2, int(x));
    double t = x - i1;
    double w[4] = {0.5 * (-t + 2 * t * t - t * t * t), 0.5 * (2 - 5 * t * t + 3 * t * t * t),
                   0.5 * (t + 4 * t * t - 3 * t * t * t), 0.5 * (-t * t + t * t * t)};
    std::array<double, 5> row{};
    for (int j = 0; j < 4; ++j) row[size_t(std::min(std::max(i1 - 1 + j, 0), G - 1))] += w[j];
    return row;
}

void conformPatch(DPatch& P, const PatchFn& fn, double margin, int n = 15) {
    const int G = 5, K = G * G;
    std::vector<double> ts = np_linspace(-1.0, 1.0, size_t(n));
    std::vector<V> Eg(size_t(n * n));
    for (int iv = 0; iv < n; ++iv)
        for (int iu = 0; iu < n; ++iu) Eg[size_t(iv * n + iu)] = fn(ts[size_t(iu)], ts[size_t(iv)]);
    auto at = [&](int iv, int iu) { return Eg[size_t(iv * n + iu)]; };
    V oh{P.nrm[2][2][0], P.nrm[2][2][1], P.nrm[2][2][2]};
    std::vector<V> Nn(size_t(n * n));
    for (int iv = 0; iv < n; ++iv)
        for (int iu = 0; iu < n; ++iu) {   // np.gradient, unit spacing, first order at the ends
            V tu = iu == 0 ? at(iv, 1) - at(iv, 0)
                 : iu == n - 1 ? at(iv, n - 1) - at(iv, n - 2)
                               : (at(iv, iu + 1) - at(iv, iu - 1)) * 0.5;
            V tv = iv == 0 ? at(1, iu) - at(0, iu)
                 : iv == n - 1 ? at(n - 1, iu) - at(n - 2, iu)
                               : (at(iv + 1, iu) - at(iv - 1, iu)) * 0.5;
            V c = cross(tu, tv);
            double l = std::max(len(c), 1e-12);
            c = c * (1.0 / l);
            if (dot(c, oh) < 0) c = -c;
            Nn[size_t(iv * n + iu)] = c;
        }
    std::vector<std::array<double, 5>> rows;
    for (double t : ts) rows.push_back(crRow((t + 1.0) * 0.5 * (G - 1)));
    const int NR = n * n;
    std::vector<double> W(size_t(NR * K));
    for (int a = 0; a < n; ++a)
        for (int bb = 0; bb < n; ++bb)
            for (int iv = 0; iv < G; ++iv)
                for (int iu = 0; iu < G; ++iu)
                    W[size_t((a * n + bb) * K + iv * G + iu)] = rows[size_t(a)][size_t(iv)] * rows[size_t(bb)][size_t(iu)];
    // least squares: (W^T W) X = W^T E, Cholesky in double
    std::vector<double> A(size_t(K * K), 0.0), Bm(size_t(K * 3), 0.0);
    for (int r = 0; r < NR; ++r) {
        const double* w = &W[size_t(r * K)];
        const V& e = Eg[size_t(r)];
        for (int i = 0; i < K; ++i) {
            if (w[i] == 0.0) continue;
            for (int j = 0; j < K; ++j) A[size_t(i * K + j)] += w[i] * w[j];
            Bm[size_t(i * 3 + 0)] += w[i] * e.x;
            Bm[size_t(i * 3 + 1)] += w[i] * e.y;
            Bm[size_t(i * 3 + 2)] += w[i] * e.z;
        }
    }
    std::vector<double> Lm(size_t(K * K), 0.0);
    for (int i = 0; i < K; ++i)
        for (int j = 0; j <= i; ++j) {
            double s = A[size_t(i * K + j)];
            for (int k = 0; k < j; ++k) s -= Lm[size_t(i * K + k)] * Lm[size_t(j * K + k)];
            if (i == j) Lm[size_t(i * K + i)] = std::sqrt(std::max(s, 1e-300));
            else Lm[size_t(i * K + j)] = s / Lm[size_t(j * K + j)];
        }
    std::vector<double> X(size_t(K * 3));
    for (int c = 0; c < 3; ++c) {
        std::vector<double> y(static_cast<size_t>(K));
        for (int i = 0; i < K; ++i) {
            double s = Bm[size_t(i * 3 + c)];
            for (int k = 0; k < i; ++k) s -= Lm[size_t(i * K + k)] * y[size_t(k)];
            y[size_t(i)] = s / Lm[size_t(i * K + i)];
        }
        for (int i = K - 1; i >= 0; --i) {
            double s = y[size_t(i)];
            for (int k = i + 1; k < K; ++k) s -= Lm[size_t(k * K + i)] * X[size_t(k * 3 + c)];
            X[size_t(i * 3 + c)] = s / Lm[size_t(i * K + i)];
        }
    }
    std::vector<double> colAbs(size_t(K), 0.0);
    for (int r = 0; r < NR; ++r)
        for (int i = 0; i < K; ++i) colAbs[size_t(i)] += std::fabs(W[size_t(r * K + i)]);
    std::vector<double> deficit(static_cast<size_t>(NR));
    for (int it = 0; it < 60; ++it) {
        double dmax = 0;
        for (int r = 0; r < NR; ++r) {
            const double* w = &W[size_t(r * K)];
            double q[3] = {0, 0, 0};
            for (int i = 0; i < K; ++i)
                if (w[i] != 0.0)
                    for (int c = 0; c < 3; ++c) q[c] += w[i] * X[size_t(i * 3 + c)];
            const V& e = Eg[size_t(r)];
            const V& nn = Nn[size_t(r)];
            double sd = (q[0] - e.x) * nn.x + (q[1] - e.y) * nn.y + (q[2] - e.z) * nn.z;
            deficit[size_t(r)] = std::max(0.0, margin - sd);
            dmax = std::max(dmax, deficit[size_t(r)]);
        }
        if (dmax < 2e-5) break;
        for (int i = 0; i < K; ++i) {
            double g = 0;
            for (int r = 0; r < NR; ++r) g += std::fabs(W[size_t(r * K + i)]) * deficit[size_t(r)];
            double step = 1.3 * g / std::max(colAbs[size_t(i)], 1e-9);
            int iv = i / G, iu = i % G;
            for (int c = 0; c < 3; ++c) X[size_t(i * 3 + c)] += P.nrm[iv][iu][c] * step;
        }
    }
    for (int i = 0; i < K; ++i)
        for (int c = 0; c < 3; ++c) P.pos[i / G][i % G][c] = pyRound5(X[size_t(i * 3 + c)]);
}

}  // namespace

// ------------------------------------------------------------------------------------------ public helpers
V3a auxFrontPoint(const Body& b, double s, double vf) {
    const EndChart& ec = *b.front;
    double tau = std::min(std::max(vf, 0.0), 1.0);
    double xr = b.X(ec.z_end, ec.y_side(tau)) * 0.94;
    Vec3 p = ec.eval_xt(std::fabs(s) * xr, tau).first;
    return {std::copysign(p.x, s != 0 ? s : 1.0), p.y, p.z};
}

V3a auxRearPoint(const Body& b, double s, double vf) {
    const EndChart& ec = *b.rear;
    double tau = std::min(std::max(vf, 0.0), 1.0);
    double xr = b.X(ec.z_end, ec.y_side(tau)) * 0.94;
    Vec3 p = ec.eval_xt(std::fabs(s) * xr, tau).first;
    return {std::copysign(p.x, s != 0 ? s : 1.0), p.y, p.z};
}

double auxTrayY(const Body& b, double z) {
    const Design& d = b.d;
    if (z > b.z_fc)
        return lerp(b.y_low(b.z_fc), d.y_chin, std::min(1.0, (z - b.z_fc) / std::max(0.05, d.z_nose - b.z_fc))) + 0.015;
    if (z < b.z_rc)
        return lerp(b.y_low(b.z_rc), d.y_tail_bot, std::min(1.0, (b.z_rc - z) / std::max(0.05, b.z_rc - d.z_tail))) + 0.015;
    return b.y_low(z) + 0.015;
}

void auxRawBayGrid(const Body& b, const Stations& st, int bay, double pos[5][5][3]) {
    auto defs = bayDefs(b, st);
    const BayDef& def = defs[size_t(bay)];
    for (int iv = 0; iv < 5; ++iv)
        for (int iu = 0; iu < 5; ++iu) {
            V p = def.fn(-1.0 + 2.0 * iu / 4, -1.0 + 2.0 * iv / 4);
            pos[iv][iu][0] = p.x, pos[iv][iu][1] = p.y, pos[iv][iu][2] = p.z;
        }
}

std::vector<std::pair<double, double>> auxArchOutline(const Body& b, int axle, int n) {
    return archOutline(b, axle, 0.0, n);
}

std::vector<std::pair<double, double>> auxUndertrayOutline(const Body& b, double lodScale) {
    static const HalfMesh kNoMesh{};
    const Design& d = b.d;
    Ctx c{b, d, kNoMesh, [](const char*) { return 0; }, Lod(lodScale)};
    c.x_hub_f = b.X(b.zF, d.rf) - d.tuck_f - 0.5 * d.twf;
    c.x_hub_r = b.X(b.zR, d.rr) - d.tuck_r - 0.5 * d.twr;
    std::vector<std::pair<double, double>> r;
    for (const V2& p : undertrayOutline(c)) r.push_back({p.x, p.y});
    return r;
}

// ------------------------------------------------------------------------------------------ main entry
AuxResult buildAux(const Body& b, const HalfMesh& hm, const MatLookup& mat, double lodScale) {
    AuxResult R{};
    const Design& d = b.d;
    Ctx c{b, d, hm, [&mat](const char* n) { int i = mat ? mat(n) : 0; return i < 0 ? 0 : i; }, Lod(lodScale)};
    constexpr double kCrease = 46.0;   // 2-segment rounds (45 degree steps) stay smooth

    // ---- hubs
    c.x_hub_f = b.X(b.zF, d.rf) - d.tuck_f - 0.5 * d.twf;
    c.x_hub_r = b.X(b.zR, d.rr) - d.tuck_r - 0.5 * d.twr;
    const double hubs[4][3] = {{c.x_hub_f, d.rf, b.zF}, {-c.x_hub_f, d.rf, b.zF},
                               {c.x_hub_r, d.rr, b.zR}, {-c.x_hub_r, d.rr, b.zR}};
    for (int i = 0; i < 4; ++i)
        for (int k = 0; k < 3; ++k) R.hubs[i][k] = float(hubs[i][k]);

    // ---- underbody
    {
        PartBuilder pb;
        buildLiners(c, pb);
        buildUndertray(c, pb);
        buildEngineBay(c, pb);
        R.underbody = pb.finish("Underbody", kCrease);
    }
    // ---- interior
    {
        PartBuilder pb;
        buildInterior(c, pb, R.cabin);
        R.interior = pb.finish("Interior", kCrease);
    }

    // ---- bays
    auto defs = bayDefs(b, hm.st);
    DPatch dp[BAY_COUNT];
    for (int k = 0; k < BAY_COUNT; ++k) {
        dp[k] = makePatch(defs[size_t(k)].fn, defs[size_t(k)].hint);
        conformPatch(dp[k], defs[size_t(k)].fn, defs[size_t(k)].margin);
        BayPatch& bp = R.bays[k];
        bp.valid = d.open_bed && k == BAY_SPOILER_DECK ? 0 : 1;
        bp.hostKind = uint8_t(defs[size_t(k)].host);
        for (int iv = 0; iv < 5; ++iv)
            for (int iu = 0; iu < 5; ++iu)
                for (int q = 0; q < 3; ++q) {
                    bp.pos[iv][iu][q] = float(dp[k].pos[iv][iu][q]);
                    bp.nrm[iv][iu][q] = float(dp[k].nrm[iv][iu][q]);
                }
    }

    // ---- sockets
    const double* hl = dp[BAY_HEADLAMP].pos[2][2];
    const double* hn = dp[BAY_HEADLAMP].nrm[2][2];
    const double* tl = dp[BAY_TAILLAMP].pos[2][2];
    const double* tn = dp[BAY_TAILLAMP].nrm[2][2];
    V ex = auxRearPoint(b, 0.52, 0.10);
    auto sk = [&](const char* name, double x, double y, double z) {
        R.sockets.push_back(Socket{name, {float(x), float(y), float(z)}});
    };
    sk("SKT_COM", 0.0, d.rf + 0.14, 0.05 * d.WB);
    sk("SKT_Camera_Driver", R.cabin.x_drv, R.cabin.y_cf + 0.70, R.cabin.z_hp_f - 0.02);
    sk("SKT_Camera_Hood", 0.0, d.y_cowl + 0.08, d.z_cowl + 0.12);
    sk("SKT_Light_Headlamp_L", hl[0] - 0.05 * hn[0], hl[1] - 0.05 * hn[1], hl[2] - 0.05 * hn[2]);
    sk("SKT_Light_Headlamp_R", -(hl[0] - 0.05 * hn[0]), hl[1] - 0.05 * hn[1], hl[2] - 0.05 * hn[2]);
    sk("SKT_Light_Taillamp_L", tl[0] - 0.05 * tn[0], tl[1] - 0.05 * tn[1], tl[2] - 0.05 * tn[2]);
    sk("SKT_Light_Taillamp_R", -(tl[0] - 0.05 * tn[0]), tl[1] - 0.05 * tn[1], tl[2] - 0.05 * tn[2]);
    sk("SKT_Exhaust_0_L_Out", ex.x, ex.y, ex.z + 0.01);
    sk("SKT_Exhaust_0_R_Out", -ex.x, ex.y, ex.z + 0.01);
    return R;
}

}  // namespace vg::gen
