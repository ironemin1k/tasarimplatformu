// vk_net.cpp - hand drawn surfaces (see vk_net.h)
#include "vk_net.h"
#include <array>
#include <cctype>
#include "vk_cdt.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <unordered_map>

namespace vg::net {
namespace {
V flipX(V p) { return {-p.x, p.y, p.z}; }
void basis(double t, double b[4], double d[4]) {      // uniform cubic B-spline
    const double s = 1 - t, t2 = t * t, t3 = t2 * t;
    b[0] = s * s * s / 6; b[1] = (3 * t3 - 6 * t2 + 4) / 6; b[2] = (-3 * t3 + 3 * t2 + 3 * t + 1) / 6; b[3] = t3 / 6;
    d[0] = -0.5 * s * s; d[1] = 0.5 * (3 * t2 - 4 * t); d[2] = 0.5 * (-3 * t2 + 2 * t + 1); d[3] = 0.5 * t2;
}
P2 view2(int w, V p) { return w == 0 ? P2{p.z, p.y} : w == 1 ? P2{p.x, p.y} : P2{p.x, p.z}; }
// natural cubic through y(t); returns second derivatives
std::vector<double> second(const std::vector<double>& t, const std::vector<double>& y) {
    const int n = int(t.size()); std::vector<double> a(size_t(n), 0), b(size_t(n), 1), c(size_t(n), 0), r(size_t(n), 0), m(size_t(n), 0);
    for (int i = 1; i + 1 < n; ++i) {
        const double h0 = t[size_t(i)] - t[size_t(i - 1)], h1 = t[size_t(i + 1)] - t[size_t(i)];
        a[size_t(i)] = h0; b[size_t(i)] = 2 * (h0 + h1); c[size_t(i)] = h1;
        r[size_t(i)] = 6 * ((y[size_t(i + 1)] - y[size_t(i)]) / h1 - (y[size_t(i)] - y[size_t(i - 1)]) / h0);
    }
    for (int i = 1; i < n; ++i) { const double w = a[size_t(i)] / b[size_t(i - 1)]; b[size_t(i)] -= w * c[size_t(i - 1)]; r[size_t(i)] -= w * r[size_t(i - 1)]; }
    for (int i = n - 1; i >= 0; --i) m[size_t(i)] = (r[size_t(i)] - (i + 1 < n ? c[size_t(i)] * m[size_t(i + 1)] : 0)) / b[size_t(i)];
    return m;
}
// least squares fairing of one row: near the drawn points, third differences as small as possible; w: weight of the smoothness.
// Mirrored ends go on as their mirror image (x odd, y and z even), free ends are held.
void fairRow(std::vector<V>& q, double w, End e0, End e1) {
    const int n = int(q.size()); if (w <= 0 || n < 8) return;
    static const double D3[4] = {-1, 3, -3, 1};
    for (int c = 0; c < 2; ++c) {      // c = 0: x, 1: y and z
        const double sg = c ? 1 : -1; std::vector<double> A(size_t(n * n), 0); std::vector<std::array<double, 2>> r(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) { const bool hold = (i == 0 && e0 == FREE) || (i == n - 1 && e1 == FREE) || (!c && ((i == 0 && e0 == MIRROR) || (i == n - 1 && e1 == MIRROR))); const double k = hold ? 1e9 : 1; const V p = q[size_t(i)]; A[size_t(i * n + i)] += k; r[size_t(i)] = c ? std::array<double, 2>{p.y * k, p.z * k} : std::array<double, 2>{p.x * k, 0}; }
        for (int i = -3; i < n; ++i) {
            int at[4]; double k[4]; bool ok = true;
            for (int j = 0; j < 4; ++j) { int x = i + j; double g = 1; if (x < 0) { if (e0 != MIRROR) { ok = false; break; } x = -x; g = sg; } if (x >= n) { if (e1 != MIRROR) { ok = false; break; } x = 2 * (n - 1) - x; g = sg; } at[j] = x; k[j] = D3[j] * g; }
            if (!ok) continue;
            for (int a = 0; a < 4; ++a) for (int b = 0; b < 4; ++b) A[size_t(at[a] * n + at[b])] += w * k[a] * k[b];
        }
        for (int i = 0; i < n; ++i) {      // banded, positive definite: elimination without pivoting
            const int hi = std::min(n - 1, i + 6); const double d = 1 / A[size_t(i * n + i)];
            for (int j = i + 1; j <= hi; ++j) { const double f = A[size_t(j * n + i)] * d; if (f == 0) continue; for (int k = i; k <= hi; ++k) A[size_t(j * n + k)] -= f * A[size_t(i * n + k)]; for (int k = 0; k < 2; ++k) r[size_t(j)][size_t(k)] -= f * r[size_t(i)][size_t(k)]; }
        }
        for (int i = n - 1; i >= 0; --i) { for (int k = 0; k < 2; ++k) { double t = r[size_t(i)][size_t(k)]; for (int j = i + 1; j <= std::min(n - 1, i + 6); ++j) t -= A[size_t(i * n + j)] * r[size_t(j)][size_t(k)]; r[size_t(i)][size_t(k)] = t / A[size_t(i * n + i)]; } if (c) { q[size_t(i)].y = r[size_t(i)][0]; q[size_t(i)].z = r[size_t(i)][1]; } else q[size_t(i)].x = r[size_t(i)][0]; }
    }
}
}  // namespace

// ------------------------------------------------------------------ surface
V Net::c(int i, int j) const {
    if (i < 0) return u0 == MIRROR ? flipX(c(-i, j)) : c(0, j) * 2 - c(-i, j);
    if (i >= nu) return u1 == MIRROR ? flipX(c(2 * (nu - 1) - i, j)) : c(nu - 1, j) * 2 - c(2 * (nu - 1) - i, j);
    if (j < 0) return v0 == MIRROR ? flipX(c(i, -j)) : c(i, 0) * 2 - c(i, -j);
    if (j >= nv) return v1 == MIRROR ? flipX(c(i, 2 * (nv - 1) - j)) : c(i, nv - 1) * 2 - c(i, 2 * (nv - 1) - j);
    return P[size_t(i * nv + j)];
}
V Net::at(double u, double v, V* du, V* dv) const {
    u = std::min(double(nu - 1), std::max(0.0, u)); v = std::min(double(nv - 1), std::max(0.0, v));
    const int i = std::min(nu - 2, int(u)), j = std::min(nv - 2, int(v)); double bu[4], eu[4], bv[4], ev[4];
    basis(u - i, bu, eu); basis(v - j, bv, ev);
    V s{0, 0, 0}, a{0, 0, 0}, b{0, 0, 0}; const bool in = i > 0 && j > 0 && i + 2 < nu && j + 2 < nv;
    bool low = false; for (auto& r : relief) low = low || r->holds(u, v);
    V own[2]; if (low) { if (!du) du = &own[0]; if (!dv) dv = &own[1]; }
    for (int k = 0; k < 4; ++k) for (int l = 0; l < 4; ++l) {
        const V p = in ? P[size_t((i - 1 + k) * nv + j - 1 + l)] : c(i - 1 + k, j - 1 + l);
        const double w = bu[k] * bv[l]; s.x += p.x * w; s.y += p.y * w; s.z += p.z * w;
        if (du) { const double q = eu[k] * bv[l]; a.x += p.x * q; a.y += p.y * q; a.z += p.z * q; }
        if (dv) { const double q = bu[k] * ev[l]; b.x += p.x * q; b.y += p.y * q; b.z += p.z * q; }
    }
    if (low) {      // pressed: up or down along the skin's own normal
        const V N = cross(a, b); const double l = len(N);
        if (l > 1e-12) { double h = 0, x = 0, y = 0; for (auto& r : relief) if (r->holds(u, v)) { double p, q; h += r->at(u, v, &p, &q); x += p; y += q; } const V m = N * ((flip ? -1 : 1) / l); s = s + m * h; a = a + m * x; b = b + m * y; }
    }
    if (du) *du = a;
    if (dv) *dv = b;
    return s;
}
V Net::normal(double u, double v) const {
    V a, b; at(u, v, &a, &b); V n = cross(a, b); double l = len(n);
    if (l < 1e-12) {      // rows that meet in a point: look from a little inside
        const double e = 0.02; u += u < 0.5 * nu ? e : -e; v += v < 0.5 * nv ? e : -e; at(u, v, &a, &b); n = cross(a, b); l = std::max(1e-15, len(n));
    }
    return n * ((flip ? -1 : 1) / l);
}
double Net::lenU(double v) const { double s = 0; V a = at(0, v); for (int i = 1; i <= 4 * (nu - 1); ++i) { V b = at(0.25 * i, v); s += len(b - a); a = b; } return s; }
double Net::lenV(double u) const { double s = 0; V a = at(u, 0); for (int i = 1; i <= 4 * (nv - 1); ++i) { V b = at(u, 0.25 * i); s += len(b - a); a = b; } return s; }
bool Net::find(int w, P2 want, double& u, double& v) const {
    for (int it = 0; it < 40; ++it) {
        V a, b; const V s = at(u, v, &a, &b); const P2 e = want - view2(w, s), A = view2(w, a), B = view2(w, b);
        if (std::hypot(e.x, e.y) < 1e-8) return true;
        double d = A.x * B.y - A.y * B.x; const double g = A.x * A.x + A.y * A.y, h = B.x * B.x + B.y * B.y;
        double x, y;
        if (std::fabs(d) > 0.02 * std::sqrt(g * h)) { x = (e.x * B.y - e.y * B.x) / d; y = (A.x * e.y - A.y * e.x) / d; }
        else { x = (A.x * e.x + A.y * e.y) / (g + 1e-9); y = (B.x * e.x + B.y * e.y) / (h + 1e-9); x *= 0.5; y *= 0.5; }      // seen edge on: slide along
        const double m = std::max(std::fabs(x), std::fabs(y)), lim = 0.8; if (m > lim) { x *= lim / m; y *= lim / m; }
        u = std::min(double(nu - 1), std::max(0.0, u + x)); v = std::min(double(nv - 1), std::max(0.0, v + y));
        if (m < 1e-10) break;
    }
    const P2 e = want - view2(w, at(u, v)); return std::hypot(e.x, e.y) < 5e-4;
}
double Net::nearest(V p, double& u, double& v) const {
    double best = 1e9;
    for (int it = 0; it < 30; ++it) {      // Gauss-Newton on the distance
        V a, b; const V s = at(u, v, &a, &b), e = p - s; best = len(e); const double E = dot(a, a) + 1e-12, F = dot(a, b), G = dot(b, b) + 1e-12, q = dot(a, e), r = dot(b, e), D = std::max(1e-16, E * G - F * F);
        double x = (q * G - r * F) / D, y = (r * E - q * F) / D; const double m = std::max(std::fabs(x), std::fabs(y)); if (m > 0.8) { x *= 0.8 / m; y *= 0.8 / m; }
        const double nu1 = std::min(double(nu - 1), std::max(0.0, u + x)), nv1 = std::min(double(nv - 1), std::max(0.0, v + y)); const double d = std::fabs(nu1 - u) + std::fabs(nv1 - v); u = nu1; v = nv1; if (d < 1e-9) break;
    }
    return best;
}
P2v Net::drape(const std::vector<V>& line) const {
    P2v o; P2 g{0, 0};
    for (size_t k = 0; k < line.size(); ++k) {
        if (!k) { double best = 1e9; for (int i = 0; i < nu; ++i) for (int j = 0; j < nv; ++j) { const double d = len(at(i, j) - line[0]); if (d < best) { best = d; g = {double(i), double(j)}; } } }
        nearest(line[k], g.x, g.y);
        // round a sharp lip the walk can stay on the wrong side: a place well off the line is looked for again from the nearest node
        const double off = len(at(g.x, g.y) - line[k]); if (care && off > .006) { double best = 1e9; P2 h = g; for (int i = 0; i < nu; ++i) for (int j = 0; j < nv; ++j) { const double d = len(at(i, j) - line[k]); if (d < best) { best = d; h = {double(i), double(j)}; } } nearest(line[k], h.x, h.y); if (len(at(h.x, h.y) - line[k]) < .5 * off) g = h; }
        o.push_back(g);
    }
    return o;
}
P2v Net::trace(const P2v& l, V d) const {
    const int w = std::fabs(d.x) > 0.5 ? 0 : std::fabs(d.z) > 0.5 ? 1 : 2; P2v o; P2 g{0, 0};
    for (size_t k = 0; k < l.size(); ++k) {
        P2 q = g; bool ok = k > 0 && find(w, l[k], q.x, q.y);
        if (!ok) {      // start (again) from the closest node that faces the viewer
            double best = 1e9; for (int i = 0; i < nu; ++i) for (int j = 0; j < nv; ++j) { const P2 e = view2(w, at(i, j)) - l[k]; const double x = std::hypot(e.x, e.y); if (x < best && dot(normal(i, j), d) > 0.05) { best = x; q = {double(i), double(j)}; } }
            find(w, l[k], q.x, q.y);
        }
        g = q; o.push_back(g);
    }
    return o;
}
P2v Net::project(int w, const P2v& line, P2 g) const {
    P2v o; for (auto& p : line) { find(w, p, g.x, g.y); o.push_back(g); } return o;
}

// ------------------------------------------------------------------ features -> net
void Line::build(const std::vector<V>& keys, bool m0, bool m1) {
    k = keys; const int n = int(k.size());
    if (t.size() != k.size()) { t.assign(1, 0); for (int i = 1; i < n; ++i) t.push_back(t.back() + std::max(1e-6, len(k[size_t(i)] - k[size_t(i - 1)]))); }
    // mirrored ends: a few keys more on the far side of the middle
    std::vector<V> q; std::vector<double> s; const int x = std::min(3, n - 1);
    if (m0) for (int i = x; i >= 1; --i) { q.push_back(flipX(k[size_t(i)])); s.push_back(2 * t[0] - t[size_t(i)]); }
    for (int i = 0; i < n; ++i) { q.push_back(k[size_t(i)]); s.push_back(t[size_t(i)]); }
    if (m1) for (int i = 1; i <= x; ++i) { q.push_back(flipX(k[size_t(n - 1 - i)])); s.push_back(2 * t.back() - t[size_t(n - 1 - i)]); }
    for (int c = 0; c < 3; ++c) { std::vector<double> y; for (auto& p : q) y.push_back(c == 0 ? p.x : c == 1 ? p.y : p.z); auto r = second(s, y); m[c].assign(r.begin() + (m0 ? x : 0), r.begin() + (m0 ? x : 0) + n);
        if (taut <= 0) continue;
        // slopes that never carry the row past a drawn point (Fritsch, Butland), mixed with the free ones
        const int N = int(s.size()); g[c].assign(size_t(n), 0);
        for (int i = 0; i < n; ++i) {
            const int j = i + (m0 ? x : 0); const auto slope = [&](int a) { return (y[size_t(a + 1)] - y[size_t(a)]) / (s[size_t(a + 1)] - s[size_t(a)]); };
            const double own = j + 1 < N ? slope(j) - (s[size_t(j + 1)] - s[size_t(j)]) * (2 * r[size_t(j)] + r[size_t(j + 1)]) / 6 : slope(j - 1) + (s[size_t(j)] - s[size_t(j - 1)]) * (r[size_t(j - 1)] + 2 * r[size_t(j)]) / 6;
            double held = own; if (j > 0 && j + 1 < N) { const double p = slope(j - 1), q2 = slope(j), h0 = s[size_t(j)] - s[size_t(j - 1)], h1 = s[size_t(j + 1)] - s[size_t(j)]; held = p * q2 <= 0 ? 0 : 3 * (h0 + h1) / ((2 * h1 + h0) / p + (h1 + 2 * h0) / q2); } else held = j == 0 ? slope(0) : slope(N - 2);
            g[c][size_t(i)] = mix(own, held, taut);
        }
    }
}
V Line::at(double s) const {
    const int n = int(t.size()); s = std::min(t.back(), std::max(t[0], s)); int i = 1; while (i + 1 < n && t[size_t(i)] < s) ++i;
    const double h = t[size_t(i)] - t[size_t(i - 1)], a = (t[size_t(i)] - s) / h, b = 1 - a, p = (a * a * a - a) * h * h / 6, q = (b * b * b - b) * h * h / 6;
    const V A = k[size_t(i - 1)], B = k[size_t(i)];
    if (taut > 0) { const double c0 = a * a * b * h, c1 = -a * b * b * h, u = a * a * (1 + 2 * b), w = b * b * (1 + 2 * a); const size_t x = size_t(i - 1), y = size_t(i); return {u * A.x + w * B.x + c0 * g[0][x] + c1 * g[0][y], u * A.y + w * B.y + c0 * g[1][x] + c1 * g[1][y], u * A.z + w * B.z + c0 * g[2][x] + c1 * g[2][y]}; }
    return {a * A.x + b * B.x + p * m[0][size_t(i - 1)] + q * m[0][size_t(i)], a * A.y + b * B.y + p * m[1][size_t(i - 1)] + q * m[1][size_t(i)], a * A.z + b * B.z + p * m[2][size_t(i - 1)] + q * m[2][size_t(i)]};
}
Net weave(const Sheet& s, std::vector<int>* rowOf) {
    const int S = int(s.at.size()), K = int(s.f.size()), M = std::max(4, s.dense);
    std::vector<double> t(1, 0);
    for (int i = 1; i < S; ++i) { double d = 0; for (int k = 0; k < K; ++k) d += len(s.at[size_t(i)][size_t(k)] - s.at[size_t(i - 1)][size_t(k)]); t.push_back(t.back() + std::max(1e-6, d / K)); }
    // where the net's own stations stand: evenly, closer where the drawing asks for it, eased over the neighbours
    std::vector<double> where; {
        const int Q = 2000; std::vector<double> c(1, 0); std::vector<double> d(static_cast<size_t>(Q) + 1);
        for (int q = 0; q <= Q; ++q) { const double x = t.back() * q / Q; double w = 1; for (int i = 0; i < S; ++i) if (s.close[size_t(i)] > 1) { const double e = (x - t[size_t(i)]) / 0.13; w = std::max(w, 1 + (s.close[size_t(i)] - 1) * std::exp(-e * e)); } d[size_t(q)] = w; }
        for (int q = 0; q < Q; ++q) c.push_back(c.back() + 0.5 * (d[size_t(q)] + d[size_t(q + 1)]));
        for (int j = 0, q = 0; j < M; ++j) { const double w = c.back() * j / (M - 1); while (q < Q - 1 && c[size_t(q + 1)] < w) ++q; where.push_back(t.back() * std::min(1.0, (q + (w - c[size_t(q)]) / (c[size_t(q + 1)] - c[size_t(q)])) / Q)); }
    }
    std::vector<std::vector<V>> f(static_cast<size_t>(K)); std::vector<std::vector<double>> R(static_cast<size_t>(K)), C(static_cast<size_t>(K));
    for (int k = 0; k < K; ++k) {
        Line L; L.t = t; L.taut = s.taut; std::vector<V> q, e; for (int i = 0; i < S; ++i) q.push_back(s.at[size_t(i)][size_t(k)]);
        L.build(q, s.u0 == MIRROR, s.u1 == MIRROR); for (int j = 0; j < M; ++j) f[size_t(k)].push_back(L.at(where[size_t(j)]));
        fairRow(f[size_t(k)], s.fair, s.u0, s.u1);
        for (int j = 0; j < M; ++j) {      // softness and crown: straight between the stations, eased
            const double x = where[size_t(j)]; int i = 1; while (i + 1 < S && t[size_t(i)] < x) ++i;
            const double w = ramp(0, 1, (x - t[size_t(i - 1)]) / (t[size_t(i)] - t[size_t(i - 1)]));
            R[size_t(k)].push_back(mix(s.r[size_t(i - 1)][size_t(k)], s.r[size_t(i)][size_t(k)], w)); C[size_t(k)].push_back(mix(s.crown[size_t(i - 1)][size_t(k)], s.crown[size_t(i)][size_t(k)], w));
        }
    }
    Net n; n.nu = M; n.u0 = s.u0; n.u1 = s.u1; n.v0 = s.v0; n.v1 = s.v1; std::vector<int> row; std::vector<char> hard;
    for (int k = 0; k < K; ++k) hard.push_back(s.f[size_t(k)].r > 0 && k > 0 && k + 1 < K);
    int nv = 0; for (int k = 0; k < K; ++k) { row.push_back(nv + (hard[size_t(k)] ? 1 : 0)); nv += hard[size_t(k)] ? 3 : 1; if (k + 1 < K) ++nv; }
    n.nv = nv;
    for (int j = 0; j < M; ++j) for (int k = 0; k < K; ++k) {
        const V p = f[size_t(k)][size_t(j)];
        auto to = [&](int q, double r) { const V d = f[size_t(q)][size_t(j)] - p; const double l = len(d); return p + d * (std::min(r, 0.42 * l) / std::max(1e-9, l)); };
        if (hard[size_t(k)]) { const double r = R[size_t(k)][size_t(j)]; n.P.push_back(to(k - 1, r)); n.P.push_back(p); n.P.push_back(to(k + 1, r)); } else n.P.push_back(p);
        if (k + 1 < K) {
            const V q = f[size_t(k + 1)][size_t(j)], a = f[size_t(k)][size_t(std::max(0, j - 1))], b = f[size_t(k)][size_t(std::min(M - 1, j + 1))]; V o = unit(cross(q - p, b - a));
            n.P.push_back((p + q) * 0.5 + o * C[size_t(k)][size_t(j)]);
        }
    }
    if (rowOf) *rowOf = row;
    return n;
}

void split(Net& n) {
    Net r = n; r.nu = 2 * n.nu - 1; r.nv = 2 * n.nv - 1; r.P.clear();
    auto row = [](auto get, int i) { return i % 2 ? (get(i / 2) + get(i / 2 + 1)) * 0.5 : (get(i / 2 - 1) + get(i / 2) * 6 + get(i / 2 + 1)) * 0.125; };
    for (int i = 0; i < r.nu; ++i) for (int j = 0; j < r.nv; ++j) r.P.push_back(row([&](int a) { return row([&](int b) { return n.c(a, b); }, j); }, i));
    n = r;
}
void weld(Net& n, const Net& to, const std::vector<V>& line, double reach, double flat) {
    // distance of a point to the line, in space
    auto dist = [&](V p) { double b = 1e9; for (size_t i = 0; i + 1 < line.size(); ++i) { const V a = line[i], d = line[i + 1] - a; const double t = clamp01(dot(p - a, d) / std::max(1e-12, dot(d, d))); b = std::min(b, len(p - a - d * t)); } return b; };
    std::vector<V> want; std::vector<char> on;
    for (int i = 0; i < n.nu; ++i) for (int j = 0; j < n.nv; ++j) {
        const V s = n.at(i, j); const double w = 1 - ramp(flat, reach, dist(s)); V q = s;
        if (w > 0) { double u = 0, v = 0, best = 1e9; for (int a = 0; a < to.nu; a += 2) for (int b = 0; b < to.nv; ++b) { const double d = len(to.at(a, b) - s); if (d < best) { best = d; u = a; v = b; } } to.nearest(s, u, v);
            // along the own normal onto the other surface; beyond its border onto its tangent plane there
            const V N = n.normal(i, j), M = to.normal(u, v); const double g = dot(N, M); if (std::fabs(g) > 0.3) q = s + N * (w * dot(to.at(u, v) - s, M) / g); }
        want.push_back(q); on.push_back(w > 0);
    }
    for (int it = 0; it < 12; ++it) { std::vector<V> d; for (int i = 0; i < n.nu; ++i) for (int j = 0; j < n.nv; ++j) d.push_back(want[size_t(i * n.nv + j)] - n.at(i, j)); for (size_t k = 0; k < d.size(); ++k) n.P[k] = n.P[k] + d[k]; }
}

void settle(Net& n, const Net& to, const std::vector<V>& line, double reach) {
    if (line.size() < 2) return;
    double u = 0, v = 0, a = .5 * (n.nu - 1), b = .5 * (n.nv - 1), best = 1e9; for (int i = 0; i < to.nu; ++i) for (int j = 0; j < to.nv; ++j) { const double d = len(to.at(i, j) - line[0]); if (d < best) { best = d; u = i; v = j; } }
    best = 1e9; for (int i = 0; i < n.nu; ++i) for (int j = 0; j < n.nv; ++j) { const double d = len(n.at(i, j) - line[0]); if (d < best) { best = d; a = i; b = j; } }
    std::vector<double> h; for (const V& p : line) { to.nearest(p, u, v); n.nearest(p, a, b); const V N = n.normal(a, b), M = to.normal(u, v); const double g = dot(N, M); h.push_back(dot(to.at(u, v) - p, M) / (std::fabs(g) > .3 ? g : 1)); }
    for (int k = 0; k < 6; ++k) { auto o = h; for (size_t i = 0; i < h.size(); ++i) h[i] = (o[i ? i - 1 : 1] + 2 * o[i] + o[i + 1 < h.size() ? i + 1 : i]) / 4; }
    std::vector<V> want; double step = 0; for (size_t k = 0; k + 1 < line.size(); ++k) step += len(line[k + 1] - line[k]) / double(line.size() - 1);
    for (int i = 0; i < n.nu; ++i) for (int j = 0; j < n.nv; ++j) {
        const V s = n.at(i, j); double w = 0, sum = 0; for (size_t k = 0; k < line.size(); ++k) { const double d = len(s - line[k]), q = 1 / std::pow(d * d + 1e-5, 2); w += q; sum += q * h[k]; } const double near = std::pow(w * step * 2 / PI, -1.0 / 3);      // a soft distance: the plain one has creases where two sides of the line are equally near
        const double t = clamp01(near / reach); want.push_back(s + n.normal(i, j) * (sum / w * (1 - t * t * t * (t * (6 * t - 15) + 10))));
    }
    for (int it = 0; it < 12; ++it) { std::vector<V> d; for (int i = 0; i < n.nu; ++i) for (int j = 0; j < n.nv; ++j) d.push_back(want[size_t(i * n.nv + j)] - n.at(i, j)); for (size_t k = 0; k < d.size(); ++k) n.P[k] = n.P[k] + d[k]; }
}

// ------------------------------------------------------------------ text
const char* (*sharedPage)(const std::string&) = nullptr;
bool readDraft(const std::string& text, Draft& d, std::string* err) {
    std::istringstream in(text); std::string l, cur; int no = 0;
    auto bad = [&](const std::string& w) { if (err) *err = "satır " + std::to_string(no) + ": " + w; return false; };
    while (std::getline(in, l)) {
        ++no; const size_t h = l.find('#'); if (h != std::string::npos) l.resize(h);
        for (char& c : l) if (c == '\r' || c == '\t' || c == ',') c = ' ';
        std::istringstream s(l); std::string w; if (!(s >> w)) continue;
        if (w == "ag") {
            s >> cur; Sheet q; std::string o;
            while (s >> o) { const size_t e = o.find('='); const std::string k = o.substr(0, e), v = e == std::string::npos ? "" : o.substr(e + 1); const End m = v == "ayna" ? MIRROR : FREE;
                if (k == "u0") q.u0 = m; else if (k == "u1") q.u1 = m; else if (k == "v0") q.v0 = m; else if (k == "v1") q.v1 = m; else if (k == "yogun") q.dense = std::stoi(v); else if (k == "duz") q.fair = std::stod(v); else if (k == "gergin") q.taut = std::stod(v); else return bad(o); }
            d.sheet[cur] = q;
        } else if (w == "hat") {
            std::string rest; std::getline(s, rest); std::istringstream r(rest); std::string part;
            while (std::getline(r, part, '|')) { std::istringstream q(part); Feature f; q >> f.name >> f.r; d.sheet[cur].f.push_back(f); }
        } else if (w == "ist" || w == "cizgi") {
            const size_t c = l.find(':'); if (c == std::string::npos) return bad("':' yok");
            std::string name, axis; double at = 0; s >> name; const bool st = w == "ist"; std::pair<bool, bool> ends{false, false};
            double close = 1;
            if (st) { s >> axis; if (axis != "p") s >> at; std::string o; while (s >> o && o != ":") if (o[0] == '*') close = std::stod(o.substr(1)); } else { std::string o; while (s >> o && o != ":") { if (o == "ayna0") ends.first = true; if (o == "ayna1") ends.second = true; } }
            std::istringstream r(l.substr(c + 1)); std::string part; std::vector<V> pts; std::vector<double> crown, rr; Sheet* S = st ? &d.sheet[cur] : nullptr;
            while (std::getline(r, part, '|')) {
                std::istringstream q(part); std::string t; std::vector<double> n; double cr = 0, ra = st && pts.size() < S->f.size() ? S->f[pts.size()].r : 0;
                while (q >> t) { if (t[0] == '~') cr = std::stod(t.substr(1)); else if (t[0] == '^') ra = std::stod(t.substr(1)); else n.push_back(std::stod(t)); }
                if (n.size() < 2 || (axis == "p" && n.size() < 3)) return bad("eksik sayı: " + part);
                pts.push_back(axis == "x" ? V{at, n[0], n[1]} : axis == "z" ? V{n[0], n[1], at} : V{n[0], n[1], n.size() > 2 ? n[2] : 0}); crown.push_back(cr); rr.push_back(ra);
            }
            if (st) { if (pts.size() != S->f.size()) return bad(cur + " " + name + ": " + std::to_string(pts.size()) + " nokta, " + std::to_string(S->f.size()) + " hat"); S->st.push_back(name); S->at.push_back(pts); S->crown.push_back(crown); S->r.push_back(rr); S->close.push_back(close); }
            else { d.line[name] = pts; d.ends[name] = ends; }
        } else if (w == "sayi") { std::string name; s >> name; double v; auto& q = d.num[name]; q.clear(); while (s >> v) q.push_back(v); }
        else {      // an item: kind, name, keys, points
            Item it; it.kind = w; it.line = no; size_t c = l.find(" :"); if (c != std::string::npos) ++c; else c = l.find(':'); std::istringstream h2(l.substr(0, c)); std::string t; h2 >> t; bool first = true;
            while (h2 >> t) { const size_t e = t.find('='); if (e == std::string::npos) { if (first) it.name = t; else it.key[t] = "1"; } else it.key[t.substr(0, e)] = t.substr(e + 1); first = false; }
            if (c != std::string::npos) { std::istringstream r(l.substr(c + 1)); std::string part; while (std::getline(r, part, '|')) { std::istringstream q(part); std::vector<double> v; std::string x; while (q >> x) { char* end = nullptr; const double d = std::strtod(x.c_str(), &end); if (end == x.c_str()) return bad("sayı değil: " + x); v.push_back(d); } if (!v.empty()) it.pt.push_back(v); } }
            if (it.kind == "ekle") {
                const char* page = sharedPage ? sharedPage(it.name) : nullptr; if (!page) return bad("ortak sayfa yok: " + it.name); std::string t2 = page, ad = it.str("ad", it.name); std::vector<std::pair<std::string, std::string>> swap; for (auto& kv : it.key) if (kv.first != "ad" && kv.first != "olcek" && kv.first != "kay") swap.push_back({"@" + kv.first, kv.second}); std::sort(swap.begin(), swap.end(), [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); }); std::string o2;
                for (size_t i = 0; i < t2.size();) { if (t2[i] != '@') { o2 += t2[i++]; continue; } bool hit = false; for (auto& w2 : swap) if (t2.compare(i, w2.first.size(), w2.first) == 0) { o2 += w2.second; i += w2.first.size(); hit = true; break; } if (hit) continue; if (i + 1 < t2.size() && std::isalpha((unsigned char)t2[i + 1])) return bad("ortak sayfada değeri verilmeyen söz: " + t2.substr(i, 14)); o2 += ad; ++i; }
                Draft e; std::string why; if (!readDraft(o2, e, &why)) return bad(it.name + " içinde " + why); const V k{it.num("olcek", 1), it.num("olcek", it.num("olcek", 1), 1), it.num("olcek", it.num("olcek", 1), 2)}, m{it.num("kay", 0), it.num("kay", 0, 1), it.num("kay", 0, 2)}; for (auto& q : e.sheet) { for (auto& st : q.second.at) for (V& p : st) p = {p.x * k.x + m.x, p.y * k.y + m.y, p.z * k.z + m.z}; d.sheet[q.first] = q.second; } for (auto& q : e.line) d.line[q.first] = q.second; for (auto& q : e.ends) d.ends[q.first] = q.second; for (auto& q : e.num) d.num[q.first] = q.second; for (auto& q : e.item) { q.line = no; d.item.push_back(q); } continue; }
            d.item.push_back(std::move(it));
        }
    }
    return true;
}
std::vector<double> Item::list(const std::string& k) const {
    std::vector<double> o; auto f = key.find(k); if (f == key.end()) return o; std::istringstream r(f->second); std::string x; while (std::getline(r, x, '/')) { char* end = nullptr; const double d = std::strtod(x.c_str(), &end); if (end != x.c_str()) o.push_back(d); } return o;
}
std::vector<V> Draft::curve(const std::string& name, int steps) const {
    auto f = line.find(name); if (f == line.end() || f->second.size() < 2) return {};
    Line l; const auto e = ends.at(name); l.build(f->second, e.first, e.second); std::vector<V> o; for (int i = 0; i <= steps; ++i) o.push_back(l.at(l.end() * i / steps)); return o;
}
P2v Draft::curve2(const std::string& name, int steps) const { P2v o; for (auto& p : curve(name, steps)) o.push_back({p.x, p.y}); return o; }

// ------------------------------------------------------------------ meshes
Density densityOf(int lod) {
    static const Density D[4] = {{0.018, 0.085, 0.009}, {0.030, 0.15, 0.015}, {0.055, 0.26, 0.026}, {0.095, 0.42, 0.050}};
    return D[std::min(3, std::max(0, lod))];
}
double area(const P2v& p) { double s = 0; for (size_t i = 0, n = p.size(); i < n; ++i) { const P2 a = p[i], b = p[(i + 1) % n]; s += a.x * b.y - a.y * b.x; } return 0.5 * s; }
static P2 step(const Net& n, P2 q, V d) {      // (u, v) that moves the point by d along the surface
    V a, b; n.at(q.x, q.y, &a, &b); const double E = dot(a, a), F = dot(a, b), G = dot(b, b), p = dot(a, d), r = dot(b, d), D = std::max(1e-18, E * G - F * F);
    return {(p * G - r * F) / D, (r * E - p * F) / D};
}
P2v inset(const Net& n, const P2v& o, double dist) {
    P2v r; const size_t k = o.size(); if (dist == 0) return o;
    std::vector<V> S; for (auto& q : o) S.push_back(n.at(q.x, q.y));
    const double turn = area(o) > 0 ? 1 : -1;
    for (size_t i = 0; i < k; ++i) {
        const V N = n.normal(o[i].x, o[i].y) * (n.flip ? -1 : 1); size_t a = (i + k - 1) % k, b = (i + 1) % k;
        const V t0 = unit(S[i] - S[a]), t1 = unit(S[b] - S[i]); V T = unit(t0 + t1), in = cross(N, T) * turn; in = in * (1 / std::max(0.4, std::sqrt(0.5 * (1 + dot(t0, t1)))));
        const P2 d = step(n, o[i], in * dist); r.push_back({std::min(double(n.nu - 1), std::max(0.0, o[i].x + d.x)), std::min(double(n.nv - 1), std::max(0.0, o[i].y + d.y))});
    }
    return r;
}
P2v refine(const Net& n, const P2v& l, bool closed, double h) {
    P2v o; const size_t k = l.size();
    for (size_t i = 0; i < (closed ? k : k - 1); ++i) {
        const P2 a = l[i], b = l[(i + 1) % k]; double s = 0; V p = n.at(a.x, a.y); for (int q = 1; q <= 4; ++q) { const P2 m = mix(a, b, 0.25 * q); const V r = n.at(m.x, m.y); s += len(r - p); p = r; }
        const int c = std::max(1, int(std::ceil(s / h - 1e-6))); for (int q = 0; q < c; ++q) o.push_back(mix(a, b, double(q) / c));
    }
    if (!closed) o.push_back(l.back());
    return o;
}
Skin skin(const Net& n, const std::vector<Cut>& cuts, const Density& d) {
    // grid lines: as many between two stations (rows) as the longest edge and the turn of the normal ask for
    auto lines = [&](bool U) {
        const int a = U ? n.nu : n.nv, b = U ? n.nv : n.nu; std::vector<double> g(1, 0); int carry = 0; double cl = 0, ct = 0;
        const int B = std::min(40, 2 * (b - 1));
        for (int i = 0; i + 1 < a; ++i) {
            double l = 0, w = 0;
            // over a pressing the lines stand where the skin turns, not evenly
            std::vector<double> over; for (auto& r : n.relief) if ((U ? r->u0 : r->v0) < i + 1 && (U ? r->u1 : r->v1) > i) for (int k = 0; k < 24; ++k) over.push_back(mix(U ? r->v0 : r->u0, U ? r->v1 : r->u1, (k + .5) / 24));
            if (!over.empty()) {
                for (int k = 0; k <= B; ++k) over.push_back(double(b - 1) * k / B);
                double far = 0; for (double q : over) far = std::max(far, len(U ? n.at(i + 1, q) - n.at(i, q) : n.at(q, i + 1) - n.at(q, i)));
                const int M = std::min(64, std::max(6, int(std::ceil(far / .0022)))); std::vector<double> c(size_t(M) + 1, 0);
                for (double q : over) { V p = U ? n.at(i, q) : n.at(q, i), m = U ? n.normal(i, q) : n.normal(q, i); for (int e = 1; e <= M; ++e) { const double x = i + double(e) / M; const V r = U ? n.at(x, q) : n.at(q, x), o = U ? n.normal(x, q) : n.normal(q, x); const double s = len(r - p), t = s < 1e-6 ? 0 : std::acos(std::min(1.0, std::max(-1.0, dot(m, o)))); c[size_t(e)] = std::max(c[size_t(e)], std::max(s / d.h, std::min(t, .5) / d.turn)); p = r; m = o; } }
                for (int e = 1; e <= M; ++e) c[size_t(e)] += c[size_t(e - 1)];
                const int k = std::max(1, int(std::ceil(c.back() - .02)));
                if (k > 1) { if (carry && g.back() < i) g.push_back(i); carry = 0; cl = ct = 0; int e = 0; for (int q = 1; q <= k; ++q) { const double y = c.back() * q / k; while (e + 1 < M && c[size_t(e + 1)] < y) ++e; g.push_back(q == k ? double(i + 1) : i + (e + std::min(1.0, std::max(0.0, (y - c[size_t(e)]) / std::max(1e-12, c[size_t(e + 1)] - c[size_t(e)])))) / M); } continue; }
            }
            for (int k = 0; k <= B; ++k) {
                const double q = double(b - 1) * k / B; double s = 0, t = 0; V p = U ? n.at(i, q) : n.at(q, i), m = U ? n.normal(i, q) : n.normal(q, i);
                for (int e = 1; e <= 3; ++e) { const double x = i + e / 3.0; const V r = U ? n.at(x, q) : n.at(q, x), o = U ? n.normal(x, q) : n.normal(q, x); s += len(r - p); t += std::acos(std::min(1.0, std::max(-1.0, dot(m, o)))); p = r; m = o; }
                if (s < 1e-5) t = 0;
                l = std::max(l, s); w = std::max(w, std::min(t, 1.6));
            }
            const int c = std::max(1, int(std::ceil(std::max(l / d.h, w / d.turn) - 0.02)));
            if (c == 1) {      // short spans of a coarse level are joined
                if (carry && (cl + l > d.h || ct + w > d.turn)) { g.push_back(i); cl = ct = 0; }
                cl += l; ct += w; carry = 1; if (i + 2 == a) g.push_back(i + 1);
                continue;
            }
            if (carry && g.back() < i) g.push_back(i);
            carry = 0; cl = ct = 0; for (int q = 1; q <= c; ++q) g.push_back(i + double(q) / c);
        }
        return g;
    };
    const std::vector<double> gu = lines(true), gv = lines(false); const int nu = int(gu.size()), nv = int(gv.size());
    // plane the triangles are made in: lengths along the surface, on average
    auto metric = [&](bool U) {
        const int a = U ? n.nu : n.nv, b = U ? n.nv : n.nu; std::vector<double> s(1, 0);
        for (int i = 0; i < 4 * (a - 1); ++i) { double l = 0; for (int k = 0; k <= 12; ++k) { const double q = double(b - 1) * k / 12; l += U ? len(n.at(0.25 * (i + 1), q) - n.at(0.25 * i, q)) : len(n.at(q, 0.25 * (i + 1)) - n.at(q, 0.25 * i)); } s.push_back(s.back() + std::max(1e-5, l / 13)); }
        return s;
    };
    const std::vector<double> mu = metric(true), mv = metric(false);
    auto fwd1 = [](const std::vector<double>& s, double x) { x *= 4; const int i = std::min(int(s.size()) - 2, std::max(0, int(x))); return mix(s[size_t(i)], s[size_t(i + 1)], x - i); };
    auto fwd = [&](P2 q) { return P2{fwd1(mu, q.x), fwd1(mv, q.y)}; };
    // along the middle of the car a pressing is as steep as beside it: the lines of the grid are kept there too
    auto halfway = [&](const P2v& l) {
        P2v o; const double U = n.nu - 1;
        for (size_t i = 0, k = l.size(); i < k; ++i) {
            const P2 a = l[i], e = l[(i + 1) % k]; o.push_back(a); const bool mid = (n.u0 == MIRROR && a.x == 0 && e.x == 0) || (n.u1 == MIRROR && a.x == U && e.x == U); if (!mid || a.y == e.y) continue;
            std::vector<double> in; for (double y : gv) if ((y - a.y) * (y - e.y) < 0) in.push_back(y); if (a.y > e.y) std::reverse(in.begin(), in.end());
            for (double y : in) { const V p = n.at(a.x, y); if (len(p - n.at(o.back().x, o.back().y)) > .0012 && len(p - n.at(e.x, e.y)) > .0012) o.push_back({a.x, y}); }
        }
        return o;
    };
    std::vector<P2v> C, W; for (auto& c : cuts) { P2v q = refine(n, c.uv, true, d.hc); if (!n.relief.empty()) q = halfway(q); if ((area(q) > 0) == c.hole) std::reverse(q.begin(), q.end()); C.push_back(q); P2v w; for (auto& p : q) w.push_back(fwd(p)); W.push_back(w); }
    std::vector<gen::PipIndex> pip; for (auto& w : W) { std::vector<gen::V2> q; for (auto& p : w) q.push_back({p.x, p.y}); pip.emplace_back(q); }
    auto inside = [&](P2 w) { for (size_t i = 0; i < pip.size(); ++i) if (pip[i].inside({w.x, w.y}) == cuts[i].hole) return false; return true; };
    // cells near a cut line are left to the triangulation, all others stay clean quads
    std::vector<char> in(size_t(nu * nv)), cut(size_t((nu - 1) * (nv - 1)), 0);
    std::vector<double> xu, yv; for (double u : gu) xu.push_back(fwd1(mu, u)); for (double v : gv) yv.push_back(fwd1(mv, v));
    for (int i = 0; i < nu; ++i) for (int j = 0; j < nv; ++j) in[size_t(i * nv + j)] = inside({xu[size_t(i)], yv[size_t(j)]});
    auto cellOf = [](const std::vector<double>& g, double x) { return std::min(int(g.size()) - 2, std::max(0, int(std::upper_bound(g.begin(), g.end(), x) - g.begin()) - 1)); };
    for (auto& w : W) for (size_t k = 0; k < w.size(); ++k) {
        const P2 a = w[k], b = w[(k + 1) % w.size()]; const int m = 1 + int(len(b - a) / (0.3 * d.hc));
        for (int q = 0; q <= m; ++q) {
            const P2 p = mix(a, b, double(q) / m); const int i = cellOf(xu, p.x), j = cellOf(yv, p.y);
            const double fx = (p.x - xu[size_t(i)]) / (xu[size_t(i + 1)] - xu[size_t(i)]), fy = (p.y - yv[size_t(j)]) / (yv[size_t(j + 1)] - yv[size_t(j)]);
            for (int x = -(fx < 0.35); x <= int(fx > 0.65); ++x) for (int y = -(fy < 0.35); y <= int(fy > 0.65); ++y) { const int I = i + x, J = j + y; if (I >= 0 && J >= 0 && I + 1 < nu && J + 1 < nv) cut[size_t(I * (nv - 1) + J)] = 1; }
        }
    }
    Skin s; std::vector<int> id(size_t(nu * nv), -1); std::vector<P2> UV;
    auto vert = [&](P2 q) { UV.push_back(q); s.P.push_back(n.at(q.x, q.y)); s.N.push_back(n.normal(q.x, q.y)); return int(s.P.size()) - 1; };
    auto node = [&](int i, int j) { int& k = id[size_t(i * nv + j)]; if (k < 0) k = vert({gu[size_t(i)], gv[size_t(j)]}); return k; };
    auto clean = [&](int i, int j) { return i >= 0 && j >= 0 && i + 1 < nu && j + 1 < nv && !cut[size_t(i * (nv - 1) + j)] && in[size_t(i * nv + j)] && in[size_t((i + 1) * nv + j)] && in[size_t(i * nv + j + 1)] && in[size_t((i + 1) * nv + j + 1)]; };
    auto tri = [&](int a, int b, int c) {
        if (a == b || b == c || a == c) return;
        const V g = cross(s.P[size_t(b)] - s.P[size_t(a)], s.P[size_t(c)] - s.P[size_t(a)]); if (dot(g, g) < 1e-20) return;
        if (n.flip) std::swap(b, c);
        s.F.push_back({a, b, c});
    };
    for (int i = 0; i + 1 < nu; ++i) for (int j = 0; j + 1 < nv; ++j) if (clean(i, j)) {
        const int a = node(i, j), b = node(i + 1, j), c = node(i + 1, j + 1), e = node(i, j + 1);
        if (len(s.P[size_t(a)] - s.P[size_t(c)]) <= len(s.P[size_t(b)] - s.P[size_t(e)]) * 1.0001) { tri(a, b, c); tri(a, c, e); } else { tri(a, b, e); tri(b, c, e); }
    }
    // the rest: nodes with room to the cut lines, the cut lines, and the border of the clean cells
    std::vector<gen::V2> pt; std::vector<int> ref; std::vector<std::array<int, 2>> ed; std::unordered_map<int, int> at;
    auto need = [&](int i, int j) { const int k = node(i, j); auto f = at.find(k); if (f != at.end()) return f->second; pt.push_back({xu[size_t(i)], yv[size_t(j)]}); ref.push_back(k); return at[k] = int(pt.size()) - 1; };
    for (int i = 0; i < nu; ++i) for (int j = 0; j + 1 < nv; ++j) if (clean(i, j) != clean(i - 1, j)) ed.push_back({need(i, j), need(i, j + 1)});
    for (int i = 0; i + 1 < nu; ++i) for (int j = 0; j < nv; ++j) if (clean(i, j) != clean(i, j - 1)) ed.push_back({need(i, j), need(i + 1, j)});
    for (size_t l = 0; l < C.size(); ++l) { const int b = int(pt.size()), k = int(C[l].size()); for (int q = 0; q < k; ++q) { pt.push_back({W[l][size_t(q)].x, W[l][size_t(q)].y}); ref.push_back(vert(C[l][size_t(q)])); ed.push_back({b + q, b + (q + 1) % k}); } }
    std::unordered_map<int64_t, std::vector<P2>> near; const double hb = 0.5 * d.h; auto key = [&](double x, double y) { return int64_t(std::floor(x / hb)) * 1000003 + int64_t(std::floor(y / hb)); };
    for (auto& w : W) for (auto& p : w) near[key(p.x, p.y)].push_back(p);
    for (int i = 0; i < nu; ++i) for (int j = 0; j < nv; ++j) {
        if (!in[size_t(i * nv + j)] || (clean(i, j) && clean(i - 1, j) && clean(i, j - 1) && clean(i - 1, j - 1))) continue;
        if (id[size_t(i * nv + j)] >= 0 && at.count(id[size_t(i * nv + j)])) continue;
        const P2 p{xu[size_t(i)], yv[size_t(j)]}; const double r = 0.40 * std::min({d.hc, d.h, std::max(0.0008, std::min(j > 0 ? yv[size_t(j)] - yv[size_t(j - 1)] : 1.0, j + 1 < nv ? yv[size_t(j + 1)] - yv[size_t(j)] : 1.0))});
        bool ok = true; for (int x = -1; x <= 1 && ok; ++x) for (int y = -1; y <= 1 && ok; ++y) { auto f = near.find(key(p.x + x * hb, p.y + y * hb)); if (f != near.end()) for (auto& q : f->second) if (len(q - p) < r) { ok = false; break; } }
        if (ok) need(i, j);
    }
    if (pt.size() > 2) {
        const auto r = gen::cdt(pt, ed, 1e-7); std::vector<int> o(r.verts.size(), -1);
        for (auto& t : r.tris) {
            const P2 m{(r.verts[size_t(t[0])].x + r.verts[size_t(t[1])].x + r.verts[size_t(t[2])].x) / 3, (r.verts[size_t(t[0])].y + r.verts[size_t(t[1])].y + r.verts[size_t(t[2])].y) / 3};
            if (!inside(m)) continue;
            if (clean(cellOf(xu, m.x), cellOf(yv, m.y))) continue;
            int k[3]; bool ok = true;
            for (int q = 0; q < 3; ++q) { const int v = t[size_t(q)]; if (o[size_t(v)] < 0 && r.origOf[size_t(v)] >= 0) o[size_t(v)] = ref[size_t(r.origOf[size_t(v)])]; k[q] = o[size_t(v)]; ok = ok && k[q] >= 0; }
            if (ok) tri(k[0], k[1], k[2]);
        }
    }
    // drop unused points
    std::vector<int> use(s.P.size(), -1); Skin q; for (auto& f : s.F) for (int& v : f) { int& k = use[size_t(v)]; if (k < 0) { k = int(q.P.size()); q.P.push_back(s.P[size_t(v)]); q.N.push_back(s.N[size_t(v)]); } v = k; }
    q.F = std::move(s.F); return q;
}
// How far under the skin a place lies, whichever part of the skin is nearest: samples of the whole net in cells, then the exact foot
struct Under {      // less than nothing: outside
    using Cells = std::unordered_map<int64_t, std::vector<P2>>;
    const Net& n; double cell = .02; Cells* at = nullptr;
    static int64_t key(V p, double g) {
        return (int64_t(std::floor(p.x / g)) + 1000) * 100000000 +
               (int64_t(std::floor(p.y / g)) + 1000) * 10000 + int64_t(std::floor(p.z / g)) + 5000;
    }
    explicit Under(const Net& net) : n(net) {
        if (!n.care) return; struct Kept { double sum = 0; size_t size = 0; Cells at; }; static thread_local std::array<Kept, 3> kept; static thread_local size_t turn = 0;
        double sum = 0; for (size_t i = 0; i < n.P.size(); ++i) sum += (n.P[i].x + 2.3 * n.P[i].y + 3.7 * n.P[i].z) * double(i % 97 + 1); for (auto& r : n.relief) sum += double(r->h.size()) * (r->u0 + 3.1 * r->v1) + double(r->h[r->h.size() / 2]); for (auto& k : kept) if (k.size == n.P.size() && k.sum == sum) { at = &k.at; return; }
        Kept& k = kept[turn++ % kept.size()]; k.sum = sum; k.size = n.P.size(); k.at.clear(); const double g = .010;
        for (int i = 0; i + 1 < n.nu; ++i) for (int j = 0; j + 1 < n.nv; ++j) { const V a = n.at(i, j), b = n.at(i + 1, j), c = n.at(i, j + 1), d = n.at(i + 1, j + 1); const int A = std::min(12, 1 + int(std::max(len(b - a), len(d - c)) / g)), B = std::min(12, 1 + int(std::max(len(c - a), len(d - b)) / g)); for (int x = 0; x < A; ++x) for (int y = 0; y < B; ++y) { const P2 q{i + double(x) / A, j + double(y) / B}; k.at[key(n.at(q.x, q.y), cell)].push_back(q); } }
        at = &k.at;
    }
    double operator()(V p) const {
        double best = 1e9; P2 w; for (int x = -1; x <= 1; ++x) for (int y = -1; y <= 1; ++y) for (int z = -1; z <= 1; ++z) { const auto f = at->find(key(p + V{x * cell, y * cell, z * cell}, cell)); if (f == at->end()) continue; for (auto& q : f->second) { const double d = len(n.at(q.x, q.y) - p); if (d < best) { best = d; w = q; } } }
        if (best > 1) return cell; P2 e = w; const double d = n.nearest(p, e.x, e.y); if (d < best) { best = d; w = e; } return dot(p - n.at(w.x, w.y), n.normal(w.x, w.y)) > 0 ? -best : best;
    }
};
// How deep an edge may reach in: over the thin rim of a lip no deeper than the middle of the metal, or it comes out on the other side
static double thin(const Under& u, V p, V N, double depth) {
    if (!u.at) return depth; for (double t = 1; t > .15; t -= .1) if (u(p - N * (t * depth)) >= .85 * t * depth) return t * depth; return .1 * depth;
}
Skin hem(const Net& n, const P2v& l, bool closed, const Hem& h) {
    const Under under(n); Skin s; const int k = int(l.size()), R = h.steps + 2; std::vector<V> S, N; for (auto& q : l) { S.push_back(n.at(q.x, q.y)); N.push_back(n.normal(q.x, q.y)); }
    for (int i = 0; i < k; ++i) {
        const V a = S[size_t(closed ? (i + k - 1) % k : std::max(0, i - 1))], b = S[size_t(closed ? (i + 1) % k : std::min(k - 1, i + 1))]; const V T = unit(b - a); V m = N[size_t(i)], out = unit(n.flip ? cross(m, T) : cross(T, m));
        if (!closed && (i == 0 || i == k - 1) && std::fabs(S[size_t(i)].x) < 1e-4) { m = unit(V{0, m.y, m.z}); out = V{0, out.y, out.z}; if (len(out) > .2) out = unit(out - m * dot(out, m)); else out = unit(n.flip ? cross(m, V{i ? -1.0 : 1.0, 0, 0}) : cross(V{i ? -1.0 : 1.0, 0, 0}, m)); S[size_t(i)].x = 0; }      // on the car's middle plane the hem stands in that plane, so the two halves meet
        for (int j = 0; j <= h.steps; ++j) { const double w = 0.5 * PI * j / h.steps; s.P.push_back(S[size_t(i)] + out * (h.r * std::sin(w)) - m * (h.r * (1 - std::cos(w)))); s.N.push_back(m * std::cos(w) + out * std::sin(w)); }
        s.P.push_back(S[size_t(i)] + out * (h.r - h.lean) - m * thin(under, S[size_t(i)], m, h.depth)); s.N.push_back(out);
    }
    for (int i = 0; i < (closed ? k : k - 1); ++i) for (int j = 0; j + 1 < R; ++j) {
        const int a = i * R + j, b = ((i + 1) % k) * R + j; const V g = cross(s.P[size_t(b)] - s.P[size_t(a)], s.P[size_t(a + 1)] - s.P[size_t(a)]);
        if (dot(g, s.N[size_t(a)] + s.N[size_t(a + 1)]) > 0) { s.F.push_back({a, b, b + 1}); s.F.push_back({a, b + 1, a + 1}); } else { s.F.push_back({a, b + 1, b}); s.F.push_back({a, a + 1, b + 1}); }
    }
    return s;
}
// ------------------------------------------------------------------ panels
P2v shift(const Net& n, const P2v& o, double dist) {
    P2v r; const size_t k = o.size(); if (dist == 0 || k < 2) return o;
    std::vector<V> S; for (auto& q : o) S.push_back(n.at(q.x, q.y));
    for (size_t i = 0; i < k; ++i) {
        const V N = n.normal(o[i].x, o[i].y) * (n.flip ? -1 : 1); const V t0 = unit(S[i] - S[i ? i - 1 : 0]), t1 = unit(S[std::min(k - 1, i + 1)] - S[i]); const V T = unit(t0 + t1);
        const double c = i && i + 1 < k ? std::max(0.4, std::sqrt(0.5 * (1 + dot(t0, t1)))) : 1; const V away = cross(N, T); const P2 d = step(n, o[i], away * (dist / c)); P2 q{o[i].x + d.x, o[i].y + d.y};
        // over a crease the grid is not even: one long step lands beside the mark, so walk there in short ones
        if (n.care && len(n.at(q.x, q.y) - S[i] - away * (dist / c)) > .05 * std::fabs(dist / c)) { P2 w = o[i]; const int K = 16; for (int j = 0; j < K; ++j) { V go = S[i] + away * (dist / c * (j + 1) / K) - n.at(w.x, w.y); const V m = n.normal(w.x, w.y); go = go - m * dot(go, m); const P2 e = step(n, w, go); w = {w.x + e.x, w.y + e.y}; } if (len(n.at(w.x, w.y) - S[i] - away * (dist / c)) < len(n.at(q.x, q.y) - S[i] - away * (dist / c))) q = w; }
        r.push_back(q);
    }
    return r;
}
P2v drapeStep(const Net& n, const P2v& l, double h) { return refine(n, l, false, h); }
bool meet(const P2v& a, const P2v& b, double* ta, double* tb, bool last) {
    bool hit = false;
    for (size_t i = 0; i + 1 < a.size(); ++i) for (size_t j = 0; j + 1 < b.size(); ++j) {
        const P2 p = a[i], r = a[i + 1] - p, q = b[j], s = b[j + 1] - q; const double D = r.x * s.y - r.y * s.x; if (std::fabs(D) < 1e-18) continue;
        const P2 e = q - p; const double t = (e.x * s.y - e.y * s.x) / D, u = (e.x * r.y - e.y * r.x) / D;
        if (t < -1e-9 || t > 1 + 1e-9 || u < -1e-9 || u > 1 + 1e-9) continue;
        if (hit && !last) return true;
        *ta = double(i) + t; *tb = double(j) + u; hit = true; if (!last) return true;
    }
    return hit;
}
P2v part(const P2v& l, double a, double b) {
    if (a > b) { P2v r = part(l, b, a); std::reverse(r.begin(), r.end()); return r; }
    auto at = [&](double t) { t = std::min(double(l.size() - 1), std::max(0.0, t)); const size_t i = std::min(l.size() - 2, size_t(t)); return mix(l[i], l[i + 1], t - double(i)); };
    P2v o{at(a)}; for (size_t i = size_t(std::floor(a)) + 1; double(i) < b; ++i) if (double(i) > a + 1e-6 && double(i) < b - 1e-6) o.push_back(l[i]); o.push_back(at(b)); return o;
}
PanelStyle::PanelStyle(int lod) {
    const int n = lod == 0 ? 4 : lod == 1 ? 2 : 1;
    k[E_NONE].hem.none = true;
    k[E_GAP] = {0.0036, {0.0016, 0.017, n, 0.0006}}; k[E_ARCH] = {0.0045, {0.0045, 0.030, n + 2, 0}}; k[E_LIP] = {0.0050, {0.0050, 0.040, n + 2, 0}};
    k[E_GLASS] = {0.0030, {0.0009, 0.0050, std::max(1, n - 1), 0}}; k[E_TIGHT] = {0.0024, {0.0012, 0.015, std::max(1, n - 1), 0}}; k[E_RIM] = {0.0050, {0.0050, 0.0055, n + 2, 0}};
}
namespace {
struct Tag { P2 p; Edge e; };      // e: kind of the edge that starts here
// pieces -> closed line: every piece moved back by its own distance, neighbours joined where they cross, sharp corners rounded
std::vector<Tag> assemble(const Net& n, std::vector<Piece> in, bool hole, const Density& d, const PanelStyle& st) {
    P2v all; for (auto& p : in) all.insert(all.end(), p.l.begin(), p.l.end());
    if ((area(all) > 0) == hole) { std::reverse(in.begin(), in.end()); for (auto& p : in) std::reverse(p.l.begin(), p.l.end()); }
    const size_t K = in.size(); std::vector<P2v> L; std::vector<double> back;
    for (auto& p : in) {
        const double b = st.k[p.e].back; P2v l = refine(n, p.l, false, d.hc); l = shift(n, l, b); back.push_back(b);
        L.push_back(l);
    }
    auto size = [&](P2 q) { V a, b; n.at(q.x, q.y, &a, &b); return P2{std::max(1e-6, len(a)), std::max(1e-6, len(b))}; };
    if (K > 1) for (size_t i = 0; i < K; ++i) {      // a little longer at both ends, then cut where the next one crosses
        const double w = 2.5 * std::max({back[i], back[(i + 1) % K], back[(i + K - 1) % K]}) + 0.0005; P2v& l = L[i]; const P2 s0 = size(l.front()), s1 = size(l.back());
        auto ext = [&](P2 a, P2 b, P2 s) { P2 e{(a.x - b.x) * s.x, (a.y - b.y) * s.y}; const double q = w / std::max(1e-9, len(e)); return P2{a.x + (a.x - b.x) * q, a.y + (a.y - b.y) * q}; };
        const P2 a = ext(l[0], l[1], s0), b = ext(l.back(), l[l.size() - 2], s1); l.insert(l.begin(), a); l.push_back(b);
    }
    std::vector<double> t0(K, 0), t1(K); for (size_t i = 0; i < K; ++i) t1[i] = double(L[i].size() - 1);
    if (K > 1) for (size_t i = 0; i < K; ++i) {
        const size_t j = (i + 1) % K; const size_t na = L[i].size(), nb = L[j].size(), wa = std::min<size_t>(na, 14), wb = std::min<size_t>(nb, 14); double a, b;
        const P2v A(L[i].end() - long(wa), L[i].end()), B(L[j].begin(), L[j].begin() + long(wb));
        if (meet(A, B, &a, &b)) { t1[i] = double(na - wa) + a; t0[j] = b; } else { t1[i] = double(na - 2); t0[j] = 1; }
    }
    std::vector<Tag> o; for (size_t i = 0; i < K; ++i) { P2v l = K > 1 ? part(L[i], t0[i], std::max(t0[i] + 1e-3, t1[i])) : L[i]; if (K > 1) l.pop_back(); for (auto& p : l) o.push_back({p, in[i].e}); }
    if (K == 1 && o.size() > 1 && len(o.front().p - o.back().p) < 1e-9) o.pop_back();
    // points too close to each other
    std::vector<Tag> c; for (auto& q : o) { if (!c.empty()) { const P2 s = size(q.p); const P2 e = q.p - c.back().p; if (std::hypot(e.x * s.x, e.y * s.y) < 0.0004) { if (q.e != c.back().e) c.back() = q; continue; } } c.push_back(q); }      // where the kind changes the corner itself stays
    // corners between two edges that both roll: an arc
    std::vector<Tag> r; const size_t N = c.size();
    for (size_t i = 0; i < N; ++i) {
        const Tag &a = c[(i + N - 1) % N], &b = c[i], &e = c[(i + 1) % N]; const P2 s = size(b.p); const P2 u{(a.p.x - b.p.x) * s.x, (a.p.y - b.p.y) * s.y}, v{(e.p.x - b.p.x) * s.x, (e.p.y - b.p.y) * s.y};
        const double lu = len(u), lv = len(v), turn = PI - std::acos(std::min(1.0, std::max(-1.0, (u.x * v.x + u.y * v.y) / (lu * lv))));
        if (turn < 0.35 || st.k[a.e].hem.none || st.k[b.e].hem.none) { r.push_back(b); continue; }
        const double cut = std::min({st.corner * std::tan(0.5 * std::min(turn, 2.4)), 0.45 * lu, 0.45 * lv}); const P2 A = b.p + (a.p - b.p) * (cut / lu), B = b.p + (e.p - b.p) * (cut / lv);
        for (int q = 0; q <= 4; ++q) { const double t = q / 4.0; r.push_back({(A * ((1 - t) * (1 - t))) + (b.p * (2 * t * (1 - t))) + (B * (t * t)), q < 2 ? a.e : b.e}); }
    }
    for (auto& q : r) { q.p.x = std::min(double(n.nu - 1), std::max(0.0, q.p.x)); q.p.y = std::min(double(n.nv - 1), std::max(0.0, q.p.y)); }
    return r;
}
void addSkin(Skin& a, const Skin& b) { const int o = int(a.P.size()); a.P.insert(a.P.end(), b.P.begin(), b.P.end()); a.N.insert(a.N.end(), b.N.begin(), b.N.end()); for (auto& f : b.F) a.F.push_back({f[0] + o, f[1] + o, f[2] + o}); }
}  // namespace
Panel panel(const Net& n, const std::vector<Piece>& outline, const std::vector<std::vector<Piece>>& holes, const Density& d, const PanelStyle& st) {
    Panel r; std::vector<Cut> cuts;
    for (size_t h = 0; h <= holes.size(); ++h) {
        const auto t = assemble(n, h ? holes[h - 1] : outline, h > 0, d, st); P2v l; for (auto& q : t) l.push_back(q.p); cuts.push_back({l, h > 0}); r.loops.push_back(l);
        // runs of edges of one kind (rolled ones); a run also takes the first point of the next, so nothing stays open
        const size_t N = t.size(); size_t s = N; for (size_t i = 0; i < N; ++i) if (t[i].e != t[(i + N - 1) % N].e) { s = i; break; }
        if (s == N) { if (!st.k[t[0].e].hem.none) { const Skin q = hem(n, l, true, st.k[t[0].e].hem); addSkin(r.edge, q); addSkin(r.kind[t[0].e], q); } continue; }
        for (size_t i = 0; i < N;) { const Edge e = t[(s + i) % N].e; P2v run; size_t j = i; while (j < N && t[(s + j) % N].e == e) run.push_back(t[(s + j++) % N].p); run.push_back(t[(s + j) % N].p); if (!st.k[e].hem.none) { const Skin q = hem(n, run, false, st.k[e].hem); addSkin(r.edge, q); addSkin(r.kind[e], q); } i = j; }
    }
    Density w = d; w.hc *= 1.6; r.face = skin(n, cuts, w); return r;      // the lines are already fine enough: skin and hem share their points
}
// a closed line moved far inwards runs over itself in its corners: every such loop is cut off where the line meets itself
P2v untangle(P2v l) {
    for (int round = 0; round < 64; ++round) {
        const size_t n = l.size(); bool cut = false; if (n < 8) break;
        for (size_t i = 0; i + 2 < n && !cut; ++i) for (size_t j = i + 2; j < n && !cut; ++j) {
            if (i == 0 && j == n - 1) continue; const P2 a = l[i], b = l[i + 1], c = l[j], e = l[(j + 1) % n], r = b - a, s = e - c; const double x = r.x * s.y - r.y * s.x; if (std::fabs(x) < 1e-18) continue;
            const P2 w = c - a; const double t = (w.x * s.y - w.y * s.x) / x, q = (w.x * r.y - w.y * r.x) / x; if (t <= 1e-9 || t >= 1 - 1e-9 || q <= 1e-9 || q >= 1 - 1e-9) continue;
            const P2 p = a + r * t; P2v k; if (j - i <= n / 2) { k.assign(l.begin(), l.begin() + long(i) + 1); k.push_back(p); k.insert(k.end(), l.begin() + long(j) + 1, l.end()); } else { k.push_back(p); k.insert(k.end(), l.begin() + long(i) + 1, l.begin() + long(j) + 1); }
            l.swap(k); cut = true;
        }
        if (!cut) break;
    }
    return l;
}
P2v rim(const Net& n, const std::vector<Piece>& o, const Density& d, const PanelStyle& st, double more) {
    PanelStyle s = st; for (int e = 0; e < E_KINDS; ++e) if (!s.k[e].hem.none) s.k[e].back += more;
    P2v l; for (auto& q : assemble(n, o, false, d, s)) l.push_back(q.p); return untangle(std::move(l));
}
Skin backing(const Net& n, const P2v& l, bool closed, double depth, double half) {
    const Under under(n); Skin s; const int k = int(l.size()); std::vector<V> S, U; for (auto& q : l) { S.push_back(n.at(q.x, q.y)); U.push_back(n.normal(q.x, q.y)); }
    for (int i = 0; i < k; ++i) {
        const V N = U[size_t(i)], T = unit(S[size_t(closed ? (i + 1) % k : std::min(k - 1, i + 1))] - S[size_t(closed ? (i + k - 1) % k : std::max(0, i - 1))]), o = unit(cross(T, N));
        const double low = thin(under, S[size_t(i)], N, depth); for (int j = -1; j <= 1; j += 2) { double w = half; while (low < depth && w > .005 && under(S[size_t(i)] - N * low + o * (w * j)) < .7 * low) w *= .8; s.P.push_back(S[size_t(i)] - N * low + o * (w * j)); s.N.push_back(N); }
    }
    for (int i = 0; i < (closed ? k : k - 1); ++i) { const int a = 2 * i, b = 2 * ((i + 1) % k); const V g = cross(s.P[size_t(b)] - s.P[size_t(a)], s.P[size_t(a + 1)] - s.P[size_t(a)]); if (dot(g, s.N[size_t(a)]) > 0) { s.F.push_back({a, b, b + 1}); s.F.push_back({a, b + 1, a + 1}); } else { s.F.push_back({a, b + 1, b}); s.F.push_back({a, a + 1, b + 1}); } }
    return s;
}
Skin patch(const Net& n, double u0, double u1, double v0, double v1, double hu, double hv) {
    auto ways = [&](bool alongU, double a, double b, double h) {      // even steps by length, the longest of three lines counts
        const int K = 64; std::vector<double> c{0}; for (int k = 0; k < K; ++k) { double d = 0; for (int e = 0; e < 3; ++e) { const double o = alongU ? mix(v0, v1, e / 2.0) : mix(u0, u1, e / 2.0), s = mix(a, b, double(k) / K), t = mix(a, b, double(k + 1) / K); d = std::max(d, len(alongU ? n.at(t, o) - n.at(s, o) : n.at(o, t) - n.at(o, s))); } c.push_back(c.back() + d); }
        const int m = std::max(1, int(std::ceil(c.back() / h))); std::vector<double> r; int k = 0; for (int i = 0; i <= m; ++i) { const double w = c.back() * i / m; while (k + 1 < K && c[size_t(k + 1)] < w) ++k; r.push_back(mix(a, b, (k + clamp01((w - c[size_t(k)]) / std::max(1e-12, c[size_t(k + 1)] - c[size_t(k)]))) / K)); } return r; };
    const auto U = ways(true, u0, u1, hu), W = ways(false, v0, v1, hv); Skin s; const int w = int(W.size());
    for (double u : U) for (double v : W) { s.P.push_back(n.at(u, v)); s.N.push_back(n.normal(u, v)); }
    const bool turn = n.flip != ((u1 - u0) * (v1 - v0) < 0);
    for (int i = 0; i + 1 < int(U.size()); ++i) for (int j = 0; j + 1 < w; ++j) { const int a = i * w + j, b = a + w; if (turn) { s.F.push_back({a, b + 1, b}); s.F.push_back({a, a + 1, b + 1}); } else { s.F.push_back({a, b, b + 1}); s.F.push_back({a, b + 1, a + 1}); } }
    return s;
}
Skin offset(const Skin& s, double d, bool turn) { Skin r = s; for (size_t i = 0; i < r.P.size(); ++i) { r.P[i] = r.P[i] + r.N[i] * d; if (turn) r.N[i] = r.N[i] * -1; } if (turn) for (auto& f : r.F) std::swap(f[1], f[2]); return r; }
void put(Part& p, const Skin& s, int mat, bool mir, float region) {
    const uint32_t b = uint32_t(p.verts.size()); const float k = mir ? -1.f : 1.f;
    for (size_t i = 0; i < s.P.size(); ++i) p.verts.push_back({{k * float(s.P[i].x), float(s.P[i].y), float(s.P[i].z)}, {k * float(s.N[i].x), float(s.N[i].y), float(s.N[i].z)}, {0, region}});
    if (p.submeshes.empty() || p.submeshes.back().material != mat) p.submeshes.push_back({mat, uint32_t(p.indices.size()), 0});
    for (auto& f : s.F) { p.indices.push_back(b + uint32_t(f[0])); p.indices.push_back(b + uint32_t(f[mir ? 2 : 1])); p.indices.push_back(b + uint32_t(f[mir ? 1 : 2])); }
    p.submeshes.back().indexCount += uint32_t(3 * s.F.size());
}
}  // namespace vg::net
