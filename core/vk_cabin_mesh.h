// vk_cabin_mesh.h - small modelling kit used by vk_cabin.cpp only: indexed triangles with a material each, and the
// shapes trim parts are made of (sheets, sweeps, turned parts, rounded plates, cushions, stitches, stroke lettering).
// Shapes are drawn in local coordinates (a right, b up, c towards the viewer) and placed through a Chart, which may
// follow a curved surface.
#pragma once
#include "vk_bsurf.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

namespace vg::gen::cab {

constexpr double PI = 3.14159265358979323846;
using V = Vec3;
struct P2 { double x, y; };
struct P3 { double x, y, r; };                             // polyline corner with a fillet radius
using Chart = std::function<V(double, double, double)>;    // (a, b, c) -> car space

inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V operator*(V a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline P2 operator+(P2 a, P2 b) { return {a.x + b.x, a.y + b.y}; }
inline P2 operator-(P2 a, P2 b) { return {a.x - b.x, a.y - b.y}; }
inline P2 operator*(P2 a, double s) { return {a.x * s, a.y * s}; }
inline double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double len(V a) { return std::sqrt(dot(a, a)); }
inline double len(P2 a) { return std::hypot(a.x, a.y); }
inline V unit(V a) { double l = len(a); return l > 1e-15 ? a * (1 / l) : V{0, 0, 0}; }
inline double mix(double a, double b, double t) { return a + (b - a) * t; }
inline P2 mix(P2 a, P2 b, double t) { return {mix(a.x, b.x, t), mix(a.y, b.y, t)}; }
inline double clamp01(double t) { return std::min(1.0, std::max(0.0, t)); }
inline double ramp(double a, double b, double x) { double t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); }

struct Msh {
    std::vector<V> P, N;                       // N is filled by shade()
    std::vector<std::array<int, 3>> F;
    std::vector<int> M;
    int v(V p) { P.push_back(p); return int(P.size()) - 1; }
    void tri(int a, int b, int c, int m) { if (m >= 0 && a != b && b != c && a != c) { F.push_back({a, b, c}); M.push_back(m); } }
    void quad(int a, int b, int c, int d, int m) {   // split along the shorter diagonal
        V e = P[size_t(a)] - P[size_t(c)], g = P[size_t(b)] - P[size_t(d)];
        if (dot(e, e) <= dot(g, g) * (1 + 1e-7)) {   // equal ones always the same way: no streaks on turned parts
            tri(a, b, c, m); tri(a, c, d, m); } else { tri(a, b, d, m); tri(b, c, d, m); }
    }
    void add(const Msh& o) {
        int b = int(P.size());
        P.insert(P.end(), o.P.begin(), o.P.end()); N.insert(N.end(), o.N.begin(), o.N.end());
        for (auto& f : o.F) F.push_back({f[0] + b, f[1] + b, f[2] + b});
        M.insert(M.end(), o.M.begin(), o.M.end());
    }
    void mirror() {
        for (auto& p : P) p.x = -p.x;
        for (auto& n : N) n.x = -n.x;
        for (auto& f : F) std::swap(f[1], f[2]);
    }
    void flip(size_t f0) { for (size_t i = f0; i < F.size(); ++i) std::swap(F[i][1], F[i][2]); }
    // the faces from f0 on form a closed body: make them look outwards
    void outward(size_t f0) {
        if (f0 >= F.size()) return;
        V c{0, 0, 0}; double n = 0, vol = 0;
        for (size_t i = f0; i < F.size(); ++i) for (int k : F[i]) { c = c + P[size_t(k)]; n += 1; }
        c = c * (1 / n);
        for (size_t i = f0; i < F.size(); ++i) vol += dot(P[size_t(F[i][0])] - c, cross(P[size_t(F[i][1])] - c, P[size_t(F[i][2])] - c));
        if (vol < 0) flip(f0);
    }
    // the faces from f0 on form an open sheet: make them look along d
    void towards(size_t f0, V d) {
        double s = 0;
        for (size_t i = f0; i < F.size(); ++i) s += dot(d, cross(P[size_t(F[i][1])] - P[size_t(F[i][0])], P[size_t(F[i][2])] - P[size_t(F[i][0])]));
        if (s < 0) flip(f0);
    }
    // Smooth normals weighted by area (large faces stay flat beside small rounds); split where faces meet sharper than
    // `deg`. Slivers without an area are dropped.
    void shade(double deg = 40) {
        const double cs = std::cos(deg * PI / 180);
        std::vector<V> fn; fn.reserve(F.size());
        size_t w = 0;
        for (size_t i = 0; i < F.size(); ++i) {
            V n = cross(P[size_t(F[i][1])] - P[size_t(F[i][0])], P[size_t(F[i][2])] - P[size_t(F[i][0])]);
            if (dot(n, n) < 1e-19) continue;
            fn.push_back(n); F[w] = F[i]; M[w] = M[i]; ++w;
        }
        F.resize(w); M.resize(w);
        std::vector<V> un(w);
        for (size_t i = 0; i < w; ++i) un[i] = unit(fn[i]);
        std::vector<int> st(P.size() + 1, 0), inc(3 * w);
        for (auto& f : F) for (int k : f) st[size_t(k) + 1]++;
        for (size_t i = 0; i < P.size(); ++i) st[i + 1] += st[i];
        std::vector<int> at(st.begin(), st.end() - 1);
        for (size_t i = 0; i < w; ++i) for (int k = 0; k < 3; ++k) inc[size_t(at[size_t(F[i][size_t(k)])]++)] = int(3 * i) + k;
        const size_t np = P.size();
        N.assign(np, V{0, 1, 0});
        std::vector<int> grp;
        for (size_t p = 0; p < np; ++p) {
            int a = st[p], e = st[p + 1];
            if (a == e) continue;
            V sum{0, 0, 0}; bool one = true;
            for (int i = a; i < e; ++i) { sum = sum + fn[size_t(inc[size_t(i)] / 3)]; one = one && dot(un[size_t(inc[size_t(i)] / 3)], un[size_t(inc[size_t(a)] / 3)]) > cs; }
            if (one) { N[p] = unit(sum); continue; }
            // groups of faces that hang together within the crease angle
            grp.assign(size_t(e - a), -1); int ng = 0;
            for (int i = a; i < e; ++i) {
                if (grp[size_t(i - a)] >= 0) continue;
                grp[size_t(i - a)] = ng;
                for (bool more = true; more;) {
                    more = false;
                    for (int j = a; j < e; ++j) if (grp[size_t(j - a)] < 0) for (int q = a; q < e; ++q)
                        if (grp[size_t(q - a)] == ng && dot(un[size_t(inc[size_t(j)] / 3)], un[size_t(inc[size_t(q)] / 3)]) > cs) { grp[size_t(j - a)] = ng; more = true; break; }
                }
                ++ng;
            }
            for (int g = 0; g < ng; ++g) {
                V s{0, 0, 0};
                for (int i = a; i < e; ++i) if (grp[size_t(i - a)] == g) s = s + fn[size_t(inc[size_t(i)] / 3)];
                int id = int(p);
                if (g) { V q = P[p]; id = v(q); N.push_back({0, 1, 0}); }
                N[size_t(id)] = unit(s);
                if (g) for (int i = a; i < e; ++i) if (grp[size_t(i - a)] == g) F[size_t(inc[size_t(i)] / 3)][size_t(inc[size_t(i)] % 3)] = id;
            }
        }
    }
};

// ------------------------------------------------------------------ outlines and curves
// Corners rounded with true arcs of n + 1 points each; the number of points depends on n alone, so sections with moving
// corners can be lofted. `src` receives the corner each point belongs to.
template <class It> void fillet(It c, int k, int n, bool closed, std::vector<P2>& o, std::vector<int>* src = nullptr) {
    o.clear(); if (src) src->clear();
    auto put = [&](P2 p, int i) { o.push_back(p); if (src) src->push_back(i); };
    for (int i = 0; i < k; ++i) {
        P2 p{c[i].x, c[i].y};
        if (!closed && (i == 0 || i == k - 1)) { put(p, i); continue; }
        P2 a{c[(i + k - 1) % k].x, c[(i + k - 1) % k].y}, b{c[(i + 1) % k].x, c[(i + 1) % k].y};
        double la = std::max(1e-9, len(a - p)), lb = std::max(1e-9, len(b - p));
        P2 da = (a - p) * (1 / la), db = (b - p) * (1 / lb);
        double turn = PI - std::acos(std::min(1.0, std::max(-1.0, da.x * db.x + da.y * db.y)));   // 0 = straight on
        double d = std::min({c[i].r * std::max(0.25, std::tan(0.5 * std::min(turn, 2.8))), 0.47 * la, 0.47 * lb}), w = std::cos(0.5 * turn);
        P2 A = p + da * d, B = p + db * d;
        for (int q = 0; q <= n; ++q) {
            double t = double(q) / n, x = (1 - t) * (1 - t), y = 2 * w * t * (1 - t), z = t * t;
            put((A * x + p * y + B * z) * (1 / (x + y + z)), i);
        }
    }
}
inline std::vector<P2> rrect(double w, double h, double r, int n, P2 c = {0, 0}) {   // counter-clockwise
    r = std::min(r, 0.499 * std::min(w, h));
    P3 k[4] = {{c.x + w / 2, c.y - h / 2, r}, {c.x + w / 2, c.y + h / 2, r}, {c.x - w / 2, c.y + h / 2, r}, {c.x - w / 2, c.y - h / 2, r}};
    std::vector<P2> o; fillet(k, 4, std::max(1, n), true, o); return o;
}
inline std::vector<P2> rpoly(std::vector<P3> k, int n) { std::vector<P2> o; fillet(k.data(), int(k.size()), std::max(1, n), true, o); return o; }
inline std::vector<P2> circle(double r, int n, P2 c = {0, 0}) {
    std::vector<P2> o;
    for (int i = 0; i < n; ++i) o.push_back({c.x + r * std::cos(2 * PI * i / n), c.y + r * std::sin(2 * PI * i / n)});
    return o;
}
// outline moved inwards by d (counter-clockwise outlines)
inline std::vector<P2> inset(const std::vector<P2>& o, double d) {
    size_t n = o.size(); std::vector<P2> r(n);
    for (size_t i = 0; i < n; ++i) {
        P2 a = o[i] - o[(i + n - 1) % n], b = o[(i + 1) % n] - o[i];
        double la = std::max(1e-12, len(a)), lb = std::max(1e-12, len(b));
        P2 na{-a.y / la, a.x / la}, nb{-b.y / lb, b.x / lb}, s = na + nb;
        double q = std::max(0.35, 0.5 * (s.x * s.x + s.y * s.y));
        r[i] = o[i] + s * (d / q);
    }
    return r;
}
// arc length curve in a plane
struct Curve {
    std::vector<P2> p; std::vector<double> s;
    Curve(const std::vector<P3>& k, int n) {
        fillet(k.data(), int(k.size()), n, false, p);
        s.push_back(0);
        for (size_t i = 1; i < p.size(); ++i) s.push_back(s.back() + len(p[i] - p[i - 1]));
    }
    double L() const { return s.back(); }
    P2 at(double q) const {
        q = std::min(L(), std::max(0.0, q));
        size_t i = size_t(std::upper_bound(s.begin(), s.end(), q) - s.begin());
        i = std::min(std::max<size_t>(1, i), s.size() - 1);
        return mix(p[i - 1], p[i], (q - s[i - 1]) / std::max(1e-12, s[i] - s[i - 1]));
    }
    P2 nrm(double q) const { P2 t = at(q + 0.006) - at(q - 0.006); double l = std::max(1e-12, len(t)); return {t.y / l, -t.x / l}; }
    // stations no farther apart than ds, and dth radians of turn
    std::vector<double> stations(double ds, double dth) const {
        std::vector<double> c{0}; const int N = 240; double acc = 0; P2 n0 = nrm(0);
        std::vector<double> cum{0};
        for (int i = 1; i <= N; ++i) {
            P2 n1 = nrm(L() * i / N);
            acc += L() / N / ds + std::acos(std::min(1.0, n0.x * n1.x + n0.y * n1.y)) / dth; n0 = n1; cum.push_back(acc);
        }
        int m = std::max(2, int(std::ceil(acc)));
        for (int k = 1, i = 1; k < m; ++k) {
            double w = acc * k / m;
            while (cum[size_t(i)] < w) ++i;
            c.push_back(L() * (i - 1 + (w - cum[size_t(i - 1)]) / std::max(1e-12, cum[size_t(i)] - cum[size_t(i - 1)])) / N);
        }
        c.push_back(L());
        return c;
    }
};
inline Chart shifted(const Chart& c, double a, double b, double w = 0) { return [=](double x, double y, double z) { return c(a + x, b + y, w + z); }; }
// flat chart: origin, right and up; the third axis is their cross product
inline Chart plane(V o, V a, V b) { a = unit(a); V c = unit(cross(a, b)); b = cross(c, a); return [=](double x, double y, double z) { return o + a * x + b * y + c * z; }; }

// ------------------------------------------------------------------ shapes
// grid of ni x nj points; the normal is d/di x d/dj; mat(i, j) < 0 leaves the cell open
template <class Pf, class Mf> void sheet(Msh& m, int ni, int nj, Pf p, Mf mat, bool ci = false, bool cj = false) {
    int b = int(m.P.size());
    for (int i = 0; i < ni; ++i) for (int j = 0; j < nj; ++j) m.v(p(i, j));
    auto id = [&](int i, int j) { return b + (i % ni) * nj + j % nj; };
    for (int i = 0; i < (ci ? ni : ni - 1); ++i) for (int j = 0; j < (cj ? nj : nj - 1); ++j) m.quad(id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1), mat(i, j));
}
// Closed profile swept along a path. up = {0,0,0}: frames carried along (round tubes); otherwise the profile's y axis
// keeps to `up`. cap: 0 open, 1 flat, 2 rounded.
template <class Sf> void sweep(Msh& m, const std::vector<V>& c, V up, const std::vector<P2>& pr, Sf scale, int mat, bool closed = false, int cap = 2) {
    size_t f0 = m.F.size(); int n = int(c.size()), k = int(pr.size());
    std::vector<V> T(static_cast<size_t>(n)), U(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) T[size_t(i)] = unit(closed ? c[size_t((i + 1) % n)] - c[size_t((i + n - 1) % n)] : c[size_t(std::min(n - 1, i + 1))] - c[size_t(std::max(0, i - 1))]);
    bool carry = dot(up, up) < 1e-12;
    if (carry) up = std::fabs(T[0].y) < 0.9 ? V{0, 1, 0} : V{1, 0, 0};
    for (int i = 0; i < n; ++i) { V u = carry && i ? U[size_t(i - 1)] : up; U[size_t(i)] = unit(u - T[size_t(i)] * dot(u, T[size_t(i)])); }
    double r = 0; for (auto& q : pr) r = std::max(r, std::min(std::fabs(q.x), 1.0)), r = std::max(r, 0.0);
    double ry = 0; for (auto& q : pr) ry = std::max(ry, std::fabs(q.y)); r = std::min(r, ry);
    std::vector<int> rows;
    auto ring = [&](V o, V t, V u, double s) {
        V w = cross(t, u); rows.push_back(int(m.P.size()));
        for (auto& q : pr) m.v(o + w * (q.x * s) + u * (q.y * s));
    };
    int tip0 = -1, tip1 = -1;
    if (!closed && cap == 2) { double s = scale(0); tip0 = m.v(c[0] - T[0] * (r * s)); ring(c[0] - T[0] * (0.7 * r * s), T[0], U[0], 0.7 * s); }
    if (!closed && cap == 1) tip0 = m.v(c[0]);
    for (int i = 0; i < n; ++i) ring(c[size_t(i)], T[size_t(i)], U[size_t(i)], scale(i));
    if (!closed && cap == 2) { double s = scale(n - 1); V t = T[size_t(n - 1)]; ring(c[size_t(n - 1)] + t * (0.7 * r * s), t, U[size_t(n - 1)], 0.7 * s); tip1 = m.v(c[size_t(n - 1)] + t * (r * s)); }
    if (!closed && cap == 1) tip1 = m.v(c[size_t(n - 1)]);
    int R = int(rows.size());
    for (int i = 0; i < (closed ? R : R - 1); ++i) for (int j = 0; j < k; ++j) { int a = rows[size_t(i)], b = rows[size_t((i + 1) % R)], j2 = (j + 1) % k; m.quad(a + j, a + j2, b + j2, b + j, mat); }
    if (tip0 >= 0) for (int j = 0; j < k; ++j) { m.tri(tip0, rows[0] + (j + 1) % k, rows[0] + j, mat); m.tri(tip1, rows[size_t(R - 1)] + j, rows[size_t(R - 1)] + (j + 1) % k, mat); }
    m.outward(f0);
}
inline void tube(Msh& m, const std::vector<V>& c, double r, int n, int mat, bool closed = false, int cap = 2) {
    sweep(m, c, {0, 0, 0}, circle(r, std::max(3, n)), [](int) { return 1.0; }, mat, closed, cap);
}
// smooth path through control points (Catmull-Rom), n steps per span
inline std::vector<V> spline(const std::vector<V>& c, int n) {
    std::vector<V> o; int k = int(c.size()); n = std::max(1, n);
    auto g = [&](int i) { return c[size_t(std::min(k - 1, std::max(0, i)))]; };
    for (int i = 0; i + 1 < k; ++i) for (int q = 0; q < n; ++q) {
        double t = double(q) / n, t2 = t * t, t3 = t2 * t;
        o.push_back((g(i) * 2 + (g(i + 1) - g(i - 1)) * t + (g(i - 1) * 2 - g(i) * 5 + g(i + 1) * 4 - g(i + 2)) * t2 + (g(i) * 3 - g(i - 1) - g(i + 1) * 3 + g(i + 2)) * t3) * 0.5);
    }
    o.push_back(c.back());
    return o;
}
// turned part about the chart's third axis: profile of (radius, height); mats per profile step
inline void lathe(Msh& m, const Chart& c, const std::vector<P2>& pr, int n, const std::vector<int>& mats, bool closedBody = true) {
    size_t f0 = m.F.size(); int k = int(pr.size()); std::vector<int> row;
    for (auto& q : pr) {
        row.push_back(int(m.P.size()));
        if (q.x < 1e-7) m.v(c(0, 0, q.y));
        else for (int i = 0; i < n; ++i) m.v(c(q.x * std::cos(2 * PI * i / n), q.x * std::sin(2 * PI * i / n), q.y));
    }
    for (int j = 0; j + 1 < k; ++j) {
        bool pa = pr[size_t(j)].x < 1e-7, pb = pr[size_t(j + 1)].x < 1e-7; int mt = mats[size_t(std::min(j, int(mats.size()) - 1))];
        for (int i = 0; i < n; ++i) {
            int i2 = (i + 1) % n, a = row[size_t(j)], b = row[size_t(j + 1)];
            if (pa && pb) continue;
            if (pa) m.tri(a, b + i, b + i2, mt); else if (pb) m.tri(a + i, b, a + i2, mt); else m.quad(a + i, b + i, b + i2, a + i2, mt);
        }
    }
    if (closedBody) m.outward(f0);
}
// Plate with a rounded rim: outline (counter-clockwise) from height h0 to h1. crown > 0 domes the top.
inline void plate(Msh& m, const Chart& c, const std::vector<P2>& o, double h0, double h1, double bev, int segs, int matSide, int matTop, double crown = 0, int rings = 0, bool back = false) {
    size_t f0 = m.F.size(); int n = int(o.size()); segs = std::max(1, segs);
    std::vector<int> row; std::vector<int> mt;
    auto ring = [&](const std::vector<P2>& q, double h) { row.push_back(int(m.P.size())); for (auto& p : q) m.v(c(p.x, p.y, h)); };
    ring(o, h0); mt.push_back(matSide);
    for (int s = 0; s <= segs; ++s) { double a = 0.5 * PI * s / segs; ring(inset(o, bev * (1 - std::cos(a))), h1 - bev * (1 - std::sin(a))); mt.push_back(matSide); }
    mt.back() = matTop;
    P2 g{0, 0}; for (auto& p : o) g = g + p * (1.0 / n);
    auto in = inset(o, bev);
    for (int r = 1; r <= rings; ++r) { double t = double(r) / (rings + 1); auto q = in; for (auto& p : q) p = mix(p, g, t); ring(q, h1 + crown * (1 - (1 - t) * (1 - t))); mt.push_back(matTop); }
    for (size_t r = 0; r + 1 < row.size(); ++r) for (int i = 0; i < n; ++i) { int j = (i + 1) % n; m.quad(row[r] + i, row[r] + j, row[r + 1] + j, row[r + 1] + i, mt[r]); }
    int t = m.v(c(g.x, g.y, h1 + crown));
    for (int i = 0; i < n; ++i) m.tri(row.back() + i, row.back() + (i + 1) % n, t, matTop);
    if (back) { int q = m.v(c(g.x, g.y, h0)); for (int i = 0; i < n; ++i) m.tri(row[0] + (i + 1) % n, row[0] + i, q, matSide); }
    if (dot(cross(c(1e-3, 0, 0) - c(0, 0, 0), c(0, 1e-3, 0) - c(0, 0, 0)), c(0, 0, 1e-3) - c(0, 0, 0)) < 0) m.flip(f0);
}
// Frame between two outlines with the same number of points; the opening reaches down to `deep` with a floor of matIn.
inline void bezel(Msh& m, const Chart& c, const std::vector<P2>& o, const std::vector<P2>& i, double h0, double h1, double deep, double bev, int mat, int matIn, bool floor = true) {
    size_t f0 = m.F.size(); int n = int(o.size());
    const std::vector<P2> r[7] = {o, o, inset(o, bev), inset(i, -bev), i, i, i};
    const double h[7] = {h0, h1 - bev, h1, h1, h1 - bev, h1 - bev - 0.001, deep};
    int b = int(m.P.size());
    for (int k = 0; k < 7; ++k) for (auto& p : r[k]) m.v(c(p.x, p.y, h[k]));
    for (int k = 0; k < 6; ++k) for (int q = 0; q < n; ++q) { int j = (q + 1) % n; m.quad(b + k * n + q, b + k * n + j, b + (k + 1) * n + j, b + (k + 1) * n + q, k == 5 ? matIn : mat); }
    if (floor) {
        P2 g{0, 0}; for (auto& p : i) g = g + p * (1.0 / n);
        int row = int(m.P.size()); for (auto& p : i) m.v(c(p.x, p.y, deep));   // own vertices: a hard edge
        int t = m.v(c(g.x, g.y, deep));
        for (int q = 0; q < n; ++q) m.tri(row + q, row + (q + 1) % n, t, matIn);
    }
    if (dot(cross(c(1e-3, 0, 0) - c(0, 0, 0), c(0, 1e-3, 0) - c(0, 0, 0)), c(0, 0, 1e-3) - c(0, 0, 0)) < 0) m.flip(f0);
}
// superellipsoid cushion: half sizes a, b, c; bend curves the ends towards the viewer
inline void pillow(Msh& m, const Chart& c, double a, double b, double t, double e1, double e2, int nu, int nv, int mat, double bend = 0) {
    size_t f0 = m.F.size();
    auto pw = [](double x, double e) { return std::copysign(std::pow(std::fabs(x), e), x); };
    int s = m.v(c(0, 0, -t)), base = int(m.P.size());
    for (int j = 1; j < nv; ++j) for (int i = 0; i < nu; ++i) {
        double v = PI * (double(j) / nv - 0.5), u = 2 * PI * (i + 0.5) / nu, r = pw(std::cos(v), e2), x = a * r * pw(std::cos(u), e1), y = b * r * pw(std::sin(u), e1);
        m.v(c(x, y, t * pw(std::sin(v), e2) + bend * (x / a) * (x / a)));
    }
    int e = m.v(c(0, 0, t));
    for (int i = 0; i < nu; ++i) {
        int i2 = (i + 1) % nu;
        m.tri(s, base + i, base + i2, mat); m.tri(e, base + (nv - 2) * nu + i2, base + (nv - 2) * nu + i, mat);
        for (int j = 0; j + 2 < nv; ++j) m.quad(base + j * nu + i, base + (j + 1) * nu + i, base + (j + 1) * nu + i2, base + j * nu + i2, mat);
    }
    m.outward(f0);
}
// a row of stitches along a path (each a slim spindle lying on the surface; n: surface normal near the path)
inline void stitches(Msh& m, const std::vector<V>& c, V up, double pitch, double r, int mat, bool closed = false) {
    std::vector<double> s{0}; size_t n = c.size();
    for (size_t i = 1; i < n + (closed ? 1 : 0); ++i) s.push_back(s.back() + len(c[i % n] - c[i - 1]));
    int k = std::max(1, int(s.back() / pitch)); double st = s.back() / k; size_t q = 1;
    auto at = [&](double t) { while (q + 1 < s.size() && s[q] < t) ++q; double w = clamp01((t - s[q - 1]) / std::max(1e-12, s[q] - s[q - 1])); return c[(q - 1) % n] * (1 - w) + c[q % n] * w; };
    for (int i = 0; i < k; ++i) {
        V a = at(st * (i + 0.16)), b = at(st * (i + 0.84)), d = unit(b - a), u = unit(up - d * dot(up, d)), w = cross(d, u), g = (a + b) * 0.5;
        int A = m.v(a), B = m.v(b), k0 = m.v(g + u * r), k1 = m.v(g + w * r), k3 = m.v(g - w * r);   // the underside is never seen
        m.tri(A, k0, k1, mat); m.tri(A, k3, k0, mat); m.tri(B, k1, k0, mat); m.tri(B, k0, k3, mat);
    }
}
// flat line of width w lying at height h on a chart
inline void line(Msh& m, const Chart& c, const std::vector<P2>& p, double w, double h, int mat, bool closed = false) {
    int n = int(p.size()), b = int(m.P.size());
    size_t f0 = m.F.size();
    for (int i = 0; i < n; ++i) {
        P2 a = p[size_t(closed ? (i + n - 1) % n : std::max(0, i - 1))], e = p[size_t(closed ? (i + 1) % n : std::min(n - 1, i + 1))], q = p[size_t(i)];
        P2 u = q - a, v = e - q; double lu = len(u), lv = len(v);
        if (lu < 1e-12) { u = v; lu = lv; } if (lv < 1e-12) { v = u; lv = lu; }
        u = u * (1 / std::max(1e-12, lu)); v = v * (1 / std::max(1e-12, lv));
        P2 k{-(u.y + v.y), u.x + v.x}; double q2 = std::max(0.3, 0.5 * (k.x * k.x + k.y * k.y)); k = k * (0.5 * w / q2);
        m.v(c(q.x + k.x, q.y + k.y, h)); m.v(c(q.x - k.x, q.y - k.y, h));
    }
    for (int i = 0; i < (closed ? n : n - 1); ++i) { int j = (i + 1) % n; m.quad(b + 2 * i, b + 2 * i + 1, b + 2 * j + 1, b + 2 * j, mat); }
    if (dot(cross(c(1e-3, 0, 0) - c(0, 0, 0), c(0, 1e-3, 0) - c(0, 0, 0)), c(0, 0, 1e-3) - c(0, 0, 0)) < 0) m.flip(f0);
}
// stroke lettering on a 4 x 6 grid, centred at (x, y); size = letter height
inline void text(Msh& m, const Chart& c, const char* s, double x, double y, double size, double h, int mat, double weight = 0.13) {
    auto glyph = [](char g) -> const char* {
        switch (g) {
        case '0': case 'O': return "0040460600"; case '1': return "042620"; case '2': return "064643030040"; case '3': return "06464000 0343";
        case '4': return "060343 4640"; case '5': case 'S': return "460603434000"; case '6': return "460600404303"; case '7': return "064620";
        case '8': return "0040460600 0343"; case '9': return "430306464000"; case 'A': return "002640 1232"; case 'C': return "46060040";
        case 'D': return "00063645413000"; case 'E': return "46060040 0333"; case 'F': return "460600 0333"; case 'H': return "0006 4046 0343";
        case 'I': return "2026"; case 'K': return "0006 4603 1340"; case 'L': return "060040"; case 'M': return "0006234640"; case 'N': return "00064046"; case 'P': return "0006464303";
        case 'R': return "0006464303 2340"; case 'T': return "0646 2620"; case 'U': return "06004046"; case 'V': return "062046"; case ':': return "2122 2425";
        case 'B': return "000636453403 34413000"; case 'G': return "460600404323"; case 'J': return "46411001"; case 'Z': return "06460040"; case 'Y': return "0623 462320"; case 'W': return "0610233046"; case 'X': return "0046 0640"; case 'Q': return "0040460600 2240";
        case '/': return "0046"; case '-': return "0343"; case '.': return "2021"; default: return "";
        }
    };
    int n = 0; while (s[n]) ++n;
    double k = size / 6, adv = 5.6 * k, x0 = x - 0.5 * (n * adv - 1.6 * k);
    for (int i = 0; i < n; ++i) {
        std::vector<P2> p; char hold = 0;
        auto flush = [&] { if (p.size() > 1) line(m, c, p, weight * size, h, mat); p.clear(); hold = 0; };
        for (const char* g = glyph(s[i]); ; ++g) {
            if (!*g || *g == ' ') { if (!hold) flush(); if (!*g) { flush(); break; } continue; }
            if (!hold) hold = *g; else { p.push_back({x0 + i * adv + (hold - '0') * k, y - 0.5 * size + (*g - '0') * k}); hold = 0; }
        }
    }
}

}  // namespace vg::gen::cab
