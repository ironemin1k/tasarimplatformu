// vg_build.cpp - mesh building blocks (see vg_build.h)
#include "vg_build.h"
#include <unordered_map>
#include <cstring>

namespace vg {

void PartBuilder::tri(int mat, const BV& a, const BV& b, const BV& c) {
    tris[mat].push_back(a); tris[mat].push_back(b); tris[mat].push_back(c);
}

int Builder::part(const std::string& name, int kind, Mirror m) {
    int f = find(name);
    if (f >= 0) return f;
    PartBuilder p; p.name = name; p.kind = kind; p.mirror = m;
    parts.push_back(std::move(p));
    return int(parts.size()) - 1;
}
int Builder::find(const std::string& name) const {
    for (size_t i = 0; i < parts.size(); ++i) if (parts[i].name == name) return int(i);
    return -1;
}

// ---------------------------------------------------------------- finalize
static inline V3 toOut(const V3& p) { return V3(-p.y, p.z, p.x); }
static inline V3 mirY(const V3& p) { return V3(p.x, -p.y, p.z); }

struct VKey {
    int32_t k[8];
    bool operator==(const VKey& o) const { return std::memcmp(k, o.k, sizeof(k)) == 0; }
};
struct VKeyHash {
    size_t operator()(const VKey& v) const {
        uint64_t h = 1469598103934665603ull;
        for (int i = 0; i < 8; ++i) { h ^= uint64_t(uint32_t(v.k[i])); h *= 1099511628211ull; }
        return size_t(h);
    }
};

static void buildPart(const std::string& name, int kind, const V3& pivot, const V3& axis, float openAngle,
                      const std::vector<BV> (&tris)[M_COUNT], bool mirrorAll, bool addMirror, Part& out, float eps) {
    out.name = name; out.kind = kind;
    V3 pv = toOut(mirrorAll ? mirY(pivot) : pivot);
    V3 ax = toOut(mirrorAll ? mirY(axis) : axis);
    out.pivot[0] = pv.x; out.pivot[1] = pv.y; out.pivot[2] = pv.z;
    out.axis[0] = ax.x; out.axis[1] = ax.y; out.axis[2] = ax.z;
    out.openAngle = mirrorAll ? openAngle : -openAngle;  // internal frame -> glTF is a reflection
    std::unordered_map<VKey, uint32_t, VKeyHash> map;
    float inv = 1.f / eps;
    auto addV = [&](const V3& p, const V3& n, float u, float v) -> uint32_t {
        VKey key;
        key.k[0] = int32_t(std::lround(p.x * inv)); key.k[1] = int32_t(std::lround(p.y * inv)); key.k[2] = int32_t(std::lround(p.z * inv));
        key.k[3] = int32_t(std::lround(n.x * 500)); key.k[4] = int32_t(std::lround(n.y * 500)); key.k[5] = int32_t(std::lround(n.z * 500));
        key.k[6] = int32_t(std::lround(u * 2000)); key.k[7] = int32_t(std::lround(v * 2000));
        auto it = map.find(key);
        if (it != map.end()) return it->second;
        Vertex vx; vx.pos[0] = p.x; vx.pos[1] = p.y; vx.pos[2] = p.z;
        vx.nrm[0] = n.x; vx.nrm[1] = n.y; vx.nrm[2] = n.z; vx.uv[0] = u; vx.uv[1] = v;
        uint32_t id = uint32_t(out.verts.size());
        out.verts.push_back(vx);
        map.emplace(key, id);
        return id;
    };
    for (int m = 0; m < M_COUNT; ++m) {
        const auto& T = tris[m];
        if (T.empty()) continue;
        Submesh sm; sm.material = m; sm.firstIndex = uint32_t(out.indices.size());
        for (int pass = 0; pass < (addMirror ? 2 : 1); ++pass) {
            bool mir = mirrorAll || pass == 1;
            for (size_t t = 0; t + 2 < T.size(); t += 3) {
                V3 P[3], N[3]; float U[3], W[3];
                for (int k = 0; k < 3; ++k) {
                    const BV& b = T[t + k];
                    P[k] = toOut(mir ? mirY(b.p) : b.p);
                    N[k] = normalize(toOut(mir ? mirY(b.n) : b.n));
                    U[k] = b.u; W[k] = b.v;
                }
                V3 fn = cross(P[1] - P[0], P[2] - P[0]);
                float a2 = dot(fn, fn);
                if (a2 < 1e-18f) continue;
                V3 na = N[0] + N[1] + N[2];
                uint32_t i0 = addV(P[0], N[0], U[0], W[0]);
                uint32_t i1 = addV(P[1], N[1], U[1], W[1]);
                uint32_t i2 = addV(P[2], N[2], U[2], W[2]);
                if (i0 == i1 || i1 == i2 || i0 == i2) continue;
                if (dot(fn, na) < 0) std::swap(i1, i2);
                out.indices.push_back(i0); out.indices.push_back(i1); out.indices.push_back(i2);
            }
        }
        sm.indexCount = uint32_t(out.indices.size()) - sm.firstIndex;
        if (sm.indexCount) out.submeshes.push_back(sm);
    }
}

void Builder::finalize(std::vector<Part>& out, float eps) const {
    for (const auto& pb : parts) {
        bool any = false;
        for (int m = 0; m < M_COUNT; ++m) any |= !pb.tris[m].empty();
        if (!any) continue;
        if (pb.mirror == MIR_SPLIT) {
            Part r, l;
            buildPart(pb.name + "_R", pb.kind, pb.pivot, pb.axis, pb.openAngle, pb.tris, false, false, r, eps);
            buildPart(pb.name + "_L", pb.kind, pb.pivot, pb.axis, pb.openAngle, pb.tris, true, false, l, eps);
            out.push_back(std::move(r)); out.push_back(std::move(l));
        } else {
            Part p;
            buildPart(pb.name, pb.kind, pb.pivot, pb.axis, pb.openAngle, pb.tris, false, pb.mirror == MIR_SAME, p, eps);
            out.push_back(std::move(p));
        }
    }
}

// ---------------------------------------------------------------- grid normals
void Grid::computeNormals(bool fixSeamV0, bool fixSeamV1) {
    auto P = [&](int i, int j) -> const V3& {
        if (wrapU) i = (i + nu) % nu; else i = std::max(0, std::min(nu - 1, i));
        if (wrapV) j = (j + nv) % nv; else j = std::max(0, std::min(nv - 1, j));
        return at(i, j).p;
    };
    for (int i = 0; i < nu; ++i)
        for (int j = 0; j < nv; ++j) {
            V3 du = P(i + 1, j) - P(i - 1, j);
            V3 dv = P(i, j + 1) - P(i, j - 1);
            V3 n = cross(du, dv);
            if (dot(n, n) < 1e-16f) {  // pole: try wider stencil
                du = P(i + 2, j) - P(i - 2, j);
                if (dot(du, du) < 1e-16f) {
                    int ii = i < nu / 2 ? i + 1 : i - 1;
                    du = (i < nu / 2) ? P(ii + 1, j) - P(i, j) : P(i, j) - P(ii - 1, j);
                    dv = P(ii, j + 1) - P(ii, j - 1);
                }
                n = cross(du, dv);
            }
            at(i, j).n = normalize(n);
        }
    // poles: rows (fixed i) whose points coincide get an averaged normal
    for (int i = 0; i < nu; ++i) {
        V3 p0 = at(i, 0).p; bool pole = true;
        for (int j = 1; j < nv && pole; ++j) pole = length(at(i, j).p - p0) < 1e-5f;
        if (!pole) continue;
        int ii = (i == 0) ? 1 : (i == nu - 1 ? nu - 2 : i);
        V3 s;
        for (int j = 0; j < nv; ++j) s += at(ii, j).n;
        // the pole normal points along the surface tangent toward the pole
        V3 dir = at(i, 0).p - at(ii, 0).p;
        V3 nn = normalize(s);
        if (length(dir) > 1e-6f) { V3 d = normalize(dir); nn = normalize(nn * 0.15f + d * 0.85f); }
        for (int j = 0; j < nv; ++j) at(i, j).n = nn;
    }
    if (fixSeamV0) for (int i = 0; i < nu; ++i) { V3& n = at(i, 0).n; n.y = 0; n = normalize(n); }
    if (fixSeamV1) for (int i = 0; i < nu; ++i) { V3& n = at(i, nv - 1).n; n.y = 0; n = normalize(n); }
}

int ShapeSet::add(const ShapeFn& f) {
    std::vector<float> vals(grid->v.size());
    for (size_t i = 0; i < vals.size(); ++i) vals[i] = f(grid->v[i]);
    val.push_back(std::move(vals));
    return int(val.size()) - 1;
}

// ---------------------------------------------------------------- region emission
namespace {
constexpr int MAXC = 32;
struct PV { SV s; float g[MAXC]; int tag; };

PV lerpPV(const PV& a, const PV& b, float t, int nc) {
    PV r;
    r.s.p = lerp(a.s.p, b.s.p, t);
    r.s.n = normalize(lerp(a.s.n, b.s.n, t));
    for (int k = 0; k < NA; ++k) r.s.a[k] = lerp(a.s.a[k], b.s.a[k], t);
    for (int k = 0; k < nc; ++k) r.g[k] = lerp(a.g[k], b.g[k], t);
    r.tag = -1;
    return r;
}
struct QKey { int32_t x, y, z; bool operator==(const QKey& o) const { return x == o.x && y == o.y && z == o.z; } };
struct QHash { size_t operator()(const QKey& k) const { return size_t((int64_t(k.x) * 73856093) ^ (int64_t(k.y) * 19349663) ^ (int64_t(k.z) * 83492791)); } };
inline QKey qk(const V3& p) { return {int32_t(std::lround(p.x * 20000)), int32_t(std::lround(p.y * 20000)), int32_t(std::lround(p.z * 20000))}; }
}

void emitRegion(Builder& B, const Grid& g, const ShapeSet& S, const Region& R) {
    const int nc = int(R.clips.size());
    if (nc > MAXC) return;
    const int cu = g.wrapU ? g.nu : g.nu - 1;
    const int cv = g.wrapV ? g.nv : g.nv - 1;
    std::vector<PV> poly, tmp;
    poly.reserve(16); tmp.reserve(16);
    std::vector<BV> walls[M_COUNT];
    PartBuilder& P = B.parts[R.part];

    for (int i = 0; i < cu; ++i) {
        int i1 = (i + 1) % g.nu;
        for (int j = 0; j < cv; ++j) {
            int j1 = (j + 1) % g.nv;
            int vid[4] = {i * g.nv + j, i1 * g.nv + j, i1 * g.nv + j1, i * g.nv + j1};
            // classify
            bool skip = false; unsigned mixed = 0;
            for (int k = 0; k < nc && !skip; ++k) {
                const Clip& c = R.clips[k];
                const auto& vals = S.val[c.shape];
                int pos = 0;
                for (int q = 0; q < 4; ++q) pos += (c.sign * (vals[vid[q]] - c.thr) >= 0);
                if (pos == 0) skip = true;
                else if (pos < 4) mixed |= 1u << k;
            }
            if (skip) continue;
            poly.clear();
            for (int q = 0; q < 4; ++q) {
                PV pv; pv.s = g.v[vid[q]]; pv.tag = -1;
                for (int k = 0; k < nc; ++k) { const Clip& c = R.clips[k]; pv.g[k] = c.sign * (S.val[c.shape][vid[q]] - c.thr); }
                poly.push_back(pv);
            }
            for (int k = 0; k < nc && !poly.empty(); ++k) {
                if (!(mixed & (1u << k))) continue;
                tmp.clear();
                size_t n = poly.size();
                for (size_t e = 0; e < n; ++e) {
                    const PV& a = poly[e]; const PV& b = poly[(e + 1) % n];
                    bool ia = a.g[k] >= 0, ib = b.g[k] >= 0;
                    if (ia) tmp.push_back(a);
                    if (ia != ib) {
                        float t = a.g[k] / (a.g[k] - b.g[k]);
                        PV m = lerpPV(a, b, t, nc); m.g[k] = 0; m.tag = k;
                        tmp.push_back(m);
                    }
                }
                poly.swap(tmp);
                if (poly.size() < 3) poly.clear();
            }
            if (poly.size() < 3) continue;
            // emit fan
            auto toBV = [&](const PV& v, float off) {
                BV b; b.p = v.s.p + v.s.n * off; b.n = R.flip ? -v.s.n : v.s.n;
                b.u = v.s.a[A_U] * R.uvScale; b.v = v.s.a[A_V] * R.uvScale;
                return b;
            };
            BV b0 = toBV(poly[0], R.offset);
            for (size_t t = 1; t + 1 < poly.size(); ++t) P.tri(R.mat, b0, toBV(poly[t], R.offset), toBV(poly[t + 1], R.offset));
            // walls
            V3 cen;
            for (auto& v : poly) cen += v.s.p;
            cen = cen / float(poly.size());
            size_t n = poly.size();
            for (size_t e = 0; e < n; ++e) {
                const PV& a = poly[e]; const PV& b = poly[(e + 1) % n];
                if (a.tag < 0 || a.tag != b.tag) continue;
                const Clip& c = R.clips[a.tag];
                if (c.wallDepth == 0) continue;
                float o0 = R.offset + c.wallOffset;
                V3 a0 = a.s.p + a.s.n * o0, b0w = b.s.p + b.s.n * o0;
                V3 a1 = a0 - a.s.n * c.wallDepth, b1 = b0w - b.s.n * c.wallDepth;
                V3 e3 = b0w - a0;
                V3 nn = normalize(a.s.n + b.s.n);
                V3 nw = normalize(cross(e3, nn));
                if (dot(nw, cen - a0) > 0) nw = -nw;
                int wm = c.wallMat >= 0 ? c.wallMat : R.mat;
                BV A0{a0, nw, a.s.a[A_U], 0}, B0{b0w, nw, b.s.a[A_U], 0};
                BV A1{a1, nw, a.s.a[A_U], c.wallDepth}, B1{b1, nw, b.s.a[A_U], c.wallDepth};
                walls[wm].push_back(A0); walls[wm].push_back(B0); walls[wm].push_back(B1);
                walls[wm].push_back(A0); walls[wm].push_back(B1); walls[wm].push_back(A1);
            }
        }
    }
    // smooth wall normals per material
    for (int m = 0; m < M_COUNT; ++m) {
        auto& W = walls[m];
        if (W.empty()) continue;
        if (R.smoothWalls) {
            std::unordered_map<QKey, V3, QHash> acc;
            for (auto& v : W) acc[qk(v.p)] += v.n;
            for (auto& v : W) {
                V3 s = normalize(acc[qk(v.p)]);
                if (dot(s, v.n) > 0.55f) v.n = s;
            }
        }
        auto& T = P.tris[m];
        T.insert(T.end(), W.begin(), W.end());
    }
}

// ---------------------------------------------------------------- smooth normals
void smoothNormals(std::vector<BV>& T, float creaseDeg) {
    size_t nt = T.size() / 3;
    std::vector<V3> fn(nt);
    std::unordered_map<QKey, std::vector<uint32_t>, QHash> map;
    for (size_t t = 0; t < nt; ++t) {
        fn[t] = cross(T[t * 3 + 1].p - T[t * 3].p, T[t * 3 + 2].p - T[t * 3].p);
        for (int k = 0; k < 3; ++k) map[qk(T[t * 3 + k].p)].push_back(uint32_t(t));
    }
    float cs = std::cos(deg(creaseDeg));
    for (size_t t = 0; t < nt; ++t) {
        V3 f = normalize(fn[t]);
        for (int k = 0; k < 3; ++k) {
            V3 s;
            for (uint32_t o : map[qk(T[t * 3 + k].p)]) {
                V3 fo = fn[o];
                if (dot(normalize(fo), f) >= cs) s += fo;
            }
            T[t * 3 + k].n = dot(s, s) > 0 ? normalize(s) : f;
        }
    }
}

// ---------------------------------------------------------------- primitives
static void basisFrom(const V3& axis, V3& e1, V3& e2) {
    V3 a = normalize(axis);
    V3 t = std::fabs(a.z) < 0.9f ? V3(0, 0, 1) : V3(1, 0, 0);
    e1 = normalize(cross(t, a));
    e2 = cross(a, e1);
}

void lathe(Builder& B, int part, int mat, const std::vector<V2>& prof, const V3& center, const V3& axis, const LatheOpts& o) {
    if (prof.size() < 2) return;
    V3 ax = normalize(axis), e1, e2;
    basisFrom(ax, e1, e2);
    size_t np = prof.size();
    // segment normals in (r, x)
    std::vector<V2> sn(np - 1);
    for (size_t k = 0; k + 1 < np; ++k) {
        float dr = prof[k + 1].x - prof[k].x, dx = prof[k + 1].y - prof[k].y;
        float l = std::sqrt(dr * dr + dx * dx) + 1e-12f;
        sn[k] = {dx / l, -dr / l};
    }
    float cs = std::cos(deg(o.creaseDeg));
    auto vnorm = [&](size_t seg, bool atEnd) -> V2 {
        size_t other = atEnd ? seg + 1 : seg - 1;
        bool has = atEnd ? (seg + 1 < np - 1) : (seg > 0);
        V2 n = sn[seg];
        if (o.smooth && has && (sn[seg].x * sn[other].x + sn[seg].y * sn[other].y) >= cs) {
            n = {sn[seg].x + sn[other].x, sn[seg].y + sn[other].y};
            float l = std::sqrt(n.x * n.x + n.y * n.y) + 1e-12f; n.x /= l; n.y /= l;
        }
        return n;
    };
    PartBuilder& P = B.parts[part];
    int segs = std::max(3, o.segs);
    for (size_t k = 0; k + 1 < np; ++k) {
        V2 n0 = vnorm(k, false), n1 = vnorm(k, true);
        for (int s = 0; s < segs; ++s) {
            float t0 = o.a0 + (o.a1 - o.a0) * s / segs, t1 = o.a0 + (o.a1 - o.a0) * (s + 1) / segs;
            V3 r0 = e1 * std::cos(t0) + e2 * std::sin(t0), r1 = e1 * std::cos(t1) + e2 * std::sin(t1);
            auto mk = [&](const V2& pp, const V2& nn, const V3& rd, float tt) {
                BV b; b.p = center + ax * pp.y + rd * pp.x; b.n = normalize(rd * nn.x + ax * nn.y);
                b.u = tt / (2 * PI); b.v = pp.y; return b;
            };
            BV a = mk(prof[k], n0, r0, t0), b = mk(prof[k], n0, r1, t1);
            BV c = mk(prof[k + 1], n1, r1, t1), d = mk(prof[k + 1], n1, r0, t0);
            P.tri(mat, a, b, c); P.tri(mat, a, c, d);
        }
    }
}

void roundBox(Builder& B, int part, int mat, const V3& c, const V3& h, float r, int seg, const V3& ax, const V3& ay, const V3& az) {
    seg = std::max(2, seg & ~1);
    r = std::min(r, std::min(h.x, std::min(h.y, h.z)) * 0.999f);
    V3 inner(h.x - r, h.y - r, h.z - r);
    std::vector<BV> T;
    auto pt = [&](V3 q) {
        // q on cube [-1,1]^3 -> sphere direction
        V3 d = normalize(q);
        V3 lp(inner.x * (d.x > 1e-6f ? 1.f : (d.x < -1e-6f ? -1.f : 0.f)) + r * d.x,
              inner.y * (d.y > 1e-6f ? 1.f : (d.y < -1e-6f ? -1.f : 0.f)) + r * d.y,
              inner.z * (d.z > 1e-6f ? 1.f : (d.z < -1e-6f ? -1.f : 0.f)) + r * d.z);
        BV b; b.p = c + ax * lp.x + ay * lp.y + az * lp.z; b.n = normalize(ax * d.x + ay * d.y + az * d.z);
        b.u = 0.5f + 0.5f * q.x; b.v = 0.5f + 0.5f * q.y; return b;
    };
    for (int f = 0; f < 6; ++f) {
        int axi = f / 2; float sgn = (f % 2) ? -1.f : 1.f;
        for (int i = 0; i < seg; ++i)
            for (int j = 0; j < seg; ++j) {
                float u0 = -1 + 2.f * i / seg, u1 = -1 + 2.f * (i + 1) / seg;
                float v0 = -1 + 2.f * j / seg, v1 = -1 + 2.f * (j + 1) / seg;
                auto Q = [&](float u, float v) {
                    V3 q;
                    if (axi == 0) q = V3(sgn, u, v); else if (axi == 1) q = V3(v, sgn, u); else q = V3(u, v, sgn);
                    return pt(q);
                };
                BV a = Q(u0, v0), b = Q(u1, v0), cc = Q(u1, v1), d = Q(u0, v1);
                T.push_back(a); T.push_back(b); T.push_back(cc);
                T.push_back(a); T.push_back(cc); T.push_back(d);
            }
    }
    auto& D = B.parts[part].tris[mat];
    D.insert(D.end(), T.begin(), T.end());
}

void tube(Builder& B, int part, int mat, const std::vector<V3>& path, float radius, int segs, bool caps) {
    if (path.size() < 2) return;
    size_t n = path.size();
    std::vector<V3> tg(n);
    for (size_t i = 0; i < n; ++i) tg[i] = normalize(path[std::min(i + 1, n - 1)] - path[i > 0 ? i - 1 : 0]);
    V3 e1, e2; basisFrom(tg[0], e1, e2);
    std::vector<V3> E1(n), E2(n);
    for (size_t i = 0; i < n; ++i) {
        if (i > 0) { e1 = normalize(e1 - tg[i] * dot(e1, tg[i])); e2 = cross(tg[i], e1); }
        E1[i] = e1; E2[i] = e2;
    }
    PartBuilder& P = B.parts[part];
    for (size_t i = 0; i + 1 < n; ++i)
        for (int s = 0; s < segs; ++s) {
            float a0 = 2 * PI * s / segs, a1 = 2 * PI * (s + 1) / segs;
            auto mk = [&](size_t k, float a) { V3 d = E1[k] * std::cos(a) + E2[k] * std::sin(a); return BV{path[k] + d * radius, d, a, float(k)}; };
            BV a = mk(i, a0), b = mk(i, a1), c = mk(i + 1, a1), d = mk(i + 1, a0);
            P.tri(mat, a, b, c); P.tri(mat, a, c, d);
        }
    if (caps) {
        for (int end = 0; end < 2; ++end) {
            size_t k = end ? n - 1 : 0; V3 nn = end ? tg[k] : -tg[k];
            BV cc{path[k], nn, 0, 0};
            for (int s = 0; s < segs; ++s) {
                float a0 = 2 * PI * s / segs, a1 = 2 * PI * (s + 1) / segs;
                BV a{path[k] + (E1[k] * std::cos(a0) + E2[k] * std::sin(a0)) * radius, nn, 0, 0};
                BV b{path[k] + (E1[k] * std::cos(a1) + E2[k] * std::sin(a1)) * radius, nn, 0, 0};
                P.tri(mat, cc, a, b);
            }
        }
    }
}

void emitGrid(Builder& B, int part, int mat, const Grid& g, float offset, bool flip) {
    PartBuilder& P = B.parts[part];
    int cu = g.wrapU ? g.nu : g.nu - 1, cv = g.wrapV ? g.nv : g.nv - 1;
    auto bv = [&](const SV& s) { BV b; b.p = s.p + s.n * offset; b.n = flip ? -s.n : s.n; b.u = s.a[A_U]; b.v = s.a[A_V]; return b; };
    for (int i = 0; i < cu; ++i)
        for (int j = 0; j < cv; ++j) {
            int i1 = (i + 1) % g.nu, j1 = (j + 1) % g.nv;
            BV a = bv(g.at(i, j)), b = bv(g.at(i1, j)), c = bv(g.at(i1, j1)), d = bv(g.at(i, j1));
            P.tri(mat, a, b, c); P.tri(mat, a, c, d);
        }
}

} // namespace vg
