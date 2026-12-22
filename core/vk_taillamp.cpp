// vk_taillamp.cpp - see vk_taillamp.h
#include "vk_taillamp.h"
#include "vk_cabin_mesh.h"

namespace vg {
using namespace gen::cab;
namespace {

enum TM { T_RED, T_CLEAR, T_SMOKE, T_FRAME, T_TRAY, T_CHROME, T_LIGHT, T_BRAKE, T_REFLECT, T_AMBER, T_WHITE, T_COUNT };
enum ElKind { E_BAR, E_BLOCK, E_ROUND, E_RING };
// Coordinates of outlines and elements: x 0 inner .. 1 outer end, y 0 .. 1 of the lamp's height; radii and widths in metres.
struct El { int kind; std::vector<P2> p; double w, w2; int mat; };
struct Unit { std::vector<P3> o; int lens, tray; std::vector<El> el; bool round = false; };      // round: a circle, centre o[0], radius o[0].r in heights
struct Lamp {
    const char* name; double in, wrap, h, at;      // inner end as a share of the half width, reach round the corner 0..1, height (m), position 0..1
    std::vector<Unit> u; bool across = false;      // across: a strip joins both lamps
};
std::vector<P3> box(double x0, double x1, double y0, double y1, double r) { return {{x0, y0, r}, {x1, y0, r}, {x1, y1, r}, {x0, y1, r}}; }
El bar(std::vector<P2> p, double w, int m = T_LIGHT) { return {E_BAR, std::move(p), w, 0, m}; }
El block(double x0, double x1, double y0, double y1, int m) { return {E_BLOCK, {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, 0.006, 0, m}; }
El dot(double x, double y, double r, int m) { return {E_ROUND, {{x, y}}, r, 0, m}; }
El ring(double x, double y, double r, double w, int m) { return {E_RING, {{x, y}}, r, w, m}; }

const std::vector<Lamp>& lamps() {
    static const std::vector<Lamp> L = {
        {"Geniş LED", 0.46, 0.55, 0.128, 0.62, {{{{0.00, 0.16, 0.012}, {0.60, 0.00, 0.040}, {1.00, 0.36, 0.014}, {0.97, 0.98, 0.020}, {0.03, 0.86, 0.012}}, T_RED, T_TRAY,
            {bar({{0.05, 0.72}, {0.90, 0.84}, {0.93, 0.44}, {0.60, 0.15}, {0.06, 0.29}}, 0.0085), bar({{0.12, 0.52}, {0.80, 0.56}}, 0.012, T_BRAKE), block(0.10, 0.34, 0.36, 0.45, T_WHITE), block(0.40, 0.66, 0.31, 0.43, T_AMBER)}}}},
        {"Boydan ışık bandı", 0.50, 0.75, 0.088, 0.70, {{{{0.00, 0.30, 0.010}, {0.62, 0.05, 0.05}, {1.00, 0.38, 0.016}, {0.98, 0.96, 0.016}, {0.00, 0.80, 0.010}}, T_RED, T_TRAY,
            {bar({{0.02, 0.62}, {0.93, 0.76}}, 0.0075), bar({{0.55, 0.30}, {0.92, 0.46}}, 0.012, T_BRAKE), block(0.14, 0.46, 0.33, 0.47, T_AMBER)}}}, true},
        {"Üç dikey blok", 0.42, 0.10, 0.150, 0.66, {
            {{{0.00, 0.06, 0.012}, {0.29, 0.03, 0.012}, {0.29, 0.97, 0.012}, {0.03, 0.97, 0.012}}, T_RED, T_TRAY, {bar({{0.075, 0.14}, {0.085, 0.86}}, 0.011), block(0.13, 0.245, 0.14, 0.86, T_REFLECT)}},
            {{{0.35, 0.03, 0.012}, {0.64, 0.01, 0.012}, {0.65, 0.98, 0.012}, {0.36, 0.97, 0.012}}, T_RED, T_TRAY, {bar({{0.43, 0.13}, {0.435, 0.87}}, 0.011), block(0.48, 0.60, 0.13, 0.87, T_REFLECT)}},
            {{{0.70, 0.01, 0.012}, {0.98, 0.00, 0.016}, {1.00, 1.00, 0.016}, {0.71, 0.98, 0.012}}, T_RED, T_TRAY, {bar({{0.78, 0.12}, {0.785, 0.88}}, 0.011), block(0.83, 0.95, 0.12, 0.88, T_REFLECT)}}}},
        {"İkiz yuvarlak", 0.44, 0.0, 0.150, 0.62, {
            {{{0.21, 0.50, 0.42}}, T_RED, T_TRAY, {ring(0.21, 0.50, 0.36, 0.09, T_LIGHT), dot(0.21, 0.50, 0.15, T_REFLECT)}, true},
            {{{0.76, 0.50, 0.50}}, T_RED, T_TRAY, {ring(0.76, 0.50, 0.44, 0.10, T_LIGHT), dot(0.76, 0.50, 0.19, T_BRAKE)}, true}}},
        {"İnce bıçak", 0.48, 0.60, 0.058, 0.70, {{{{0.00, 0.18, 0.008}, {1.00, 0.34, 0.010}, {0.97, 1.00, 0.012}, {0.02, 0.76, 0.010}}, T_SMOKE, T_TRAY,
            {bar({{0.03, 0.47}, {0.94, 0.68}}, 0.0095), bar({{0.20, 0.26}, {0.88, 0.40}}, 0.005, T_BRAKE)}}}},
        {"Dikey", 0.80, 0.10, 0.300, 0.75, {{box(0.0, 1.0, 0.0, 1.0, 0.016), T_RED, T_CHROME,
            {block(0.12, 0.88, 0.66, 0.94, T_REFLECT), block(0.12, 0.88, 0.40, 0.62, T_AMBER), block(0.12, 0.88, 0.24, 0.37, T_WHITE), block(0.12, 0.88, 0.05, 0.21, T_BRAKE)}}}},
        {"Klasik dikdörtgen", 0.42, 0.45, 0.138, 0.60, {
            {{{0.00, 0.03, 0.010}, {0.46, 0.00, 0.006}, {0.46, 1.00, 0.006}, {0.00, 0.97, 0.010}}, T_RED, T_CHROME, {block(0.03, 0.43, 0.52, 0.92, T_REFLECT), block(0.03, 0.43, 0.07, 0.46, T_BRAKE)}},
            {{{0.475, 0.00, 0.006}, {1.00, 0.04, 0.012}, {1.00, 0.44, 0.012}, {0.475, 0.44, 0.006}}, T_RED, T_CHROME, {block(0.51, 0.96, 0.08, 0.38, T_REFLECT)}},
            {{{0.475, 0.48, 0.006}, {1.00, 0.48, 0.012}, {0.98, 0.97, 0.014}, {0.475, 1.00, 0.006}}, T_CLEAR, T_CHROME, {block(0.51, 0.94, 0.54, 0.92, T_AMBER)}}}},
        {"Tek camda dörtlü", 0.40, 0.55, 0.150, 0.60, {{{{0.00, 0.20, 0.040}, {0.45, 0.02, 0.10}, {0.98, 0.10, 0.055}, {1.00, 0.86, 0.050}, {0.50, 1.00, 0.10}, {0.02, 0.80, 0.045}}, T_CLEAR, T_TRAY,
            {ring(0.14, 0.50, 0.24, 0.07, T_CHROME), dot(0.14, 0.50, 0.17, T_WHITE), ring(0.38, 0.51, 0.33, 0.07, T_CHROME), dot(0.38, 0.51, 0.26, T_BRAKE), ring(0.66, 0.51, 0.36, 0.07, T_CHROME), dot(0.66, 0.51, 0.29, T_REFLECT), ring(0.90, 0.50, 0.25, 0.06, T_CHROME), dot(0.90, 0.50, 0.19, T_AMBER)}}}},
        {"C formu", 0.46, 0.70, 0.150, 0.66, {{{{0.00, 0.46, 0.012}, {0.40, 0.34, 0.03}, {0.62, 0.00, 0.020}, {1.00, 0.06, 0.018}, {0.97, 1.00, 0.022}, {0.04, 0.88, 0.012}}, T_RED, T_TRAY,
            {bar({{0.06, 0.70}, {0.60, 0.82}, {0.90, 0.88}, {0.91, 0.18}, {0.67, 0.14}}, 0.013), block(0.62, 0.84, 0.36, 0.68, T_BRAKE), block(0.14, 0.52, 0.50, 0.60, T_AMBER)}}}},
        {"Tek yuvarlak", 0.66, 0.0, 0.165, 0.66, {{{{0.50, 0.50, 0.50}}, T_RED, T_TRAY, {ring(0.50, 0.50, 0.45, 0.07, T_LIGHT), ring(0.50, 0.50, 0.31, 0.035, T_CHROME), dot(0.50, 0.50, 0.24, T_BRAKE)}, true}}},
        {"Klasik elips", 0.56, 0.75, 0.128, 0.58, {{{{0.00, 0.24, 0.030}, {0.50, 0.00, 0.12}, {1.00, 0.16, 0.050}, {1.00, 0.90, 0.045}, {0.45, 1.00, 0.12}, {0.02, 0.84, 0.035}}, T_RED, T_CHROME,
            {block(0.08, 0.36, 0.26, 0.76, T_WHITE), block(0.40, 0.68, 0.16, 0.84, T_REFLECT), block(0.72, 0.93, 0.24, 0.80, T_AMBER)}}}},
        {"Köşe saran", 0.52, 0.85, 0.190, 0.72, {{{{0.00, 0.40, 0.014}, {0.55, 0.02, 0.05}, {0.98, 0.00, 0.026}, {1.00, 0.72, 0.030}, {0.80, 1.00, 0.030}, {0.04, 0.88, 0.016}}, T_RED, T_TRAY,
            {bar({{0.07, 0.74}, {0.78, 0.87}, {0.91, 0.70}}, 0.012), bar({{0.12, 0.56}, {0.68, 0.64}, {0.90, 0.50}}, 0.012), bar({{0.30, 0.39}, {0.66, 0.41}, {0.90, 0.29}}, 0.012, T_BRAKE), block(0.56, 0.90, 0.09, 0.22, T_AMBER)}}}},
    };
    return L;
}

struct Skin {        // the tail in metres: a along the skin from the centre line outwards, b up from the lower edge of the row
    const EndGuide& g; std::vector<double> a, x; std::vector<double> y;     // per column along the middle row
    double top, tauMid;
    Skin(const EndGuide& e, double tm) : g(e), tauMid(tm) {
        const int n = 160; double s = 0; V q{};
        for (int i = 0; i <= n; ++i) {
            V p = at(1.0 - double(i) / n, tm, 0);
            if (i) s += len(p - q);
            a.push_back(s); x.push_back(p.x); q = p;
        }
        top = at(0.6, 1.0, 0).y;
    }
    V at(double phi, double tau, double h) const {
        float p[3], n[3]; g.at(float(std::min(1.0, std::max(0.0, phi))), float(std::min(1.0, std::max(0.0, tau))), p, n);
        return {p[0] + h * n[0], p[1] + h * n[1], -(p[2] + h * n[2])};
    }
    static double look(double v, const std::vector<double>& from, const std::vector<double>& to) {
        size_t k = size_t(std::upper_bound(from.begin(), from.end(), v) - from.begin());
        if (k == 0) return to[0]; if (k >= from.size()) return to.back();
        double w = (v - from[k - 1]) / std::max(1e-12, from[k] - from[k - 1]); return to[k - 1] + w * (to[k] - to[k - 1]);
    }
    double phiOf(double s) const { std::vector<double> t(a.size()); (void)t; double k = 0; {
        size_t i = size_t(std::upper_bound(a.begin(), a.end(), s) - a.begin()); if (i == 0) k = 0; else if (i >= a.size()) k = double(a.size() - 1); else k = double(i - 1) + (s - a[i - 1]) / std::max(1e-12, a[i] - a[i - 1]); }
        return 1.0 - k / double(a.size() - 1); }
    double arcOfX(double v) const { return look(v, x, a); }
    double xOfArc(double s) const { return look(s, a, x); }
    V point(double s, double yy, double h) const {       // yy: height above the ground
        const double ph = phiOf(s); double lo = 0, hi = 1;
        for (int i = 0; i < 18; ++i) { const double m = 0.5 * (lo + hi); (at(ph, m, 0).y < yy ? lo : hi) = m; }
        return at(ph, 0.5 * (lo + hi), h);
    }
};

std::vector<P2> cutX(const std::vector<P2>& o, double lim, bool keepBelow) {      // the part of a closed outline on one side of x = lim
    std::vector<P2> r; const size_t n = o.size();
    for (size_t i = 0; i < n; ++i) {
        const P2 a = o[i], b = o[(i + 1) % n]; const bool ia = keepBelow ? a.x <= lim : a.x >= lim, ib = keepBelow ? b.x <= lim : b.x >= lim;
        if (ia) r.push_back(a);
        if (ia != ib) { const double t = (lim - a.x) / (b.x - a.x); r.push_back({lim, a.y + t * (b.y - a.y)}); }
    }
    return r;
}
std::vector<P2> finer(const std::vector<P2>& o, double step, bool closed) {
    std::vector<P2> r; const size_t n = o.size(); if (!n) return r;
    for (size_t i = 0; i + (closed ? 0 : 1) < n; ++i) {
        const P2 a = o[i], b = o[(i + 1) % n]; const double l = len(b - a); if (l < 1e-6) continue;
        const int k = std::max(1, int(std::ceil(l / step)));
        for (int q = 0; q < k; ++q) r.push_back(mix(a, b, double(q) / k));
    }
    if (!closed) r.push_back(o.back());
    return r;
}
double area(const std::vector<P2>& o) { double s = 0; for (size_t i = 0, n = o.size(); i < n; ++i) s += o[i].x * o[(i + 1) % n].y - o[(i + 1) % n].x * o[i].y; return 0.5 * s; }

struct Builder {
    const Skin& S; double f; Msh m;
    Chart c() const { return [this](double a, double b, double h) { return S.point(a, b, h); }; }
    // nested outlines at given heights, closed in the middle
    void stack(const std::vector<std::vector<P2>>& r, const std::vector<double>& h, const std::vector<int>& mat, bool cap, double capH) {
        const size_t f0 = m.F.size(); const int n = int(r[0].size()); int b = int(m.P.size());
        for (size_t k = 0; k < r.size(); ++k) for (auto& p : r[k]) m.v(S.point(p.x, p.y, h[k]));
        for (size_t k = 0; k + 1 < r.size(); ++k) for (int i = 0; i < n; ++i) { int j = (i + 1) % n; m.quad(b + int(k) * n + i, b + int(k) * n + j, b + int(k + 1) * n + j, b + int(k + 1) * n + i, mat[k]); }
        if (cap) {
            P2 g{0, 0}; for (auto& p : r.back()) g = g + p * (1.0 / n);
            int t = m.v(S.point(g.x, g.y, capH)), q = b + int(r.size() - 1) * n; for (int i = 0; i < n; ++i) m.tri(q + i, q + (i + 1) % n, t, mat.back());
        }
        orient(f0);
    }
    void orient(size_t f0) {      // make the sheet look away from the car
        V d{0, 0, 0}; for (size_t i = f0; i < m.F.size(); ++i) for (int k : m.F[i]) d = d + m.P[size_t(k)];
        if (f0 >= m.F.size()) return;
        d = d * (1.0 / (3.0 * double(m.F.size() - f0)));
        m.towards(f0, {d.x > 0.35 ? 0.4 : 0.0, 0.0, -1.0});
    }
    static std::vector<P2> toward(const std::vector<P2>& o, P2 g, double t) { auto q = o; for (auto& p : q) p = mix(p, g, t); return q; }
    void housing(const std::vector<P2>& o0, int lens, int tray, bool simple) {
        const auto o = finer(o0, 0.012 * f, true); if (o.size() < 6) return;
        P2 g{0, 0}, lo{1e9, 1e9}, hi{-1e9, -1e9}; for (auto& p : o) { g = g + p * (1.0 / double(o.size())); lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; }
        const int rings = std::max(2, int(0.5 * (hi.x - lo.x) / (0.030 * f)));
        const auto out = inset(o, -0.0048), mid = inset(o, -0.0036);
        stack({out, out, mid, inset(o, -0.0004), o}, {-0.0030, 0.0022, 0.0034, 0.0034, 0.0004}, {T_FRAME, T_FRAME, T_FRAME, T_FRAME, T_FRAME}, false, 0);
        { std::vector<std::vector<P2>> r{o}; std::vector<double> h{0.0008}; for (int k = 1; k <= rings; ++k) { r.push_back(toward(o, g, double(k) / (rings + 1))); h.push_back(0.0008); } stack(r, h, std::vector<int>(r.size(), tray), true, 0.0008); }
        if (simple) return;
        const auto rim = inset(o, 0.0030);
        std::vector<std::vector<P2>> r{o, inset(o, 0.0004), inset(o, 0.0014), rim}; std::vector<double> h{0.0020, 0.0052, 0.0068, 0.0074};
        for (int k = 1; k <= rings; ++k) { const double t = double(k) / (rings + 1); r.push_back(toward(rim, g, t)); h.push_back(0.0074 + 0.0012 * (1 - (1 - t) * (1 - t))); }
        stack(r, h, std::vector<int>(r.size(), lens), true, 0.0086);
    }
    void strip(const std::vector<P2>& path, double w, int mat) {     // a light bar: half round, on the tray
        auto q = finer(path, 0.012 * f, false); const int n = int(q.size()), nk = f < 2 ? 5 : 3; if (n < 2) return;
        std::vector<P2> nr(q.size());
        for (int i = 0; i < n; ++i) { P2 d = q[size_t(std::min(n - 1, i + 1))] - q[size_t(std::max(0, i - 1))]; double l = std::max(1e-9, len(d)); nr[size_t(i)] = {-d.y / l, d.x / l}; }
        const size_t f0 = m.F.size();
        sheet(m, n, nk, [&](int i, int k) { const double t = 2.0 * k / (nk - 1) - 1; P2 p = q[size_t(i)] + nr[size_t(i)] * (0.5 * w * t); return S.point(p.x, p.y, 0.0010 + 0.0026 * std::sqrt(std::max(0.0, 1 - t * t))); }, [&](int, int) { return mat; });
        orient(f0);
    }
    void tile(const std::vector<P2>& o0, double pitch, int mat) {      // a reflector: small ridges across it
        double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9; for (auto& p : o0) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
        if (x1 - x0 < 0.004 || y1 - y0 < 0.004) return;
        const int nx = std::max(1, int((x1 - x0) / (0.014 * f))), ny = f > 1.8 ? 2 : 2 * std::max(1, int((y1 - y0) / pitch)); const size_t f0 = m.F.size();
        sheet(m, nx + 1, ny + 1, [&](int i, int k) { return S.point(mix(x0, x1, double(i) / nx), mix(y0, y1, double(k) / ny), k % 2 ? 0.0034 : 0.0016); }, [&](int, int) { return mat; });
        orient(f0);
    }
};

struct Frame { double a0, a1, y0, h; P2 operator()(P2 p) const { return {a0 + (a1 - a0) * p.x, y0 + h * p.y}; } };

void putUnit(Builder& B, const Unit& u, const Frame& F, double lim, bool below, bool cut) {
    std::vector<P2> o; const int nf = std::max(2, int(6 / B.f));
    if (u.round) { P2 k = F({u.o[0].x, u.o[0].y}); o = circle(u.o[0].r * F.h, std::max(16, int(44 / B.f)), k); }
    else { std::vector<P3> q; for (auto& p : u.o) { P2 k = F({p.x, p.y}); q.push_back({k.x, k.y, p.r}); } o = rpoly(q, nf); }
    if (area(o) < 0) std::reverse(o.begin(), o.end());
    if (cut) { o = cutX(o, lim, below); if (o.size() < 3 || area(o) < 0.0002) return; }
    B.housing(o, u.lens, u.tray, false);
    const double edge = 0.0045, gapMid = lim + (below ? 0.0068 : -0.0068);
    auto inside = [&](double x) { return !cut || (below ? x <= lim - edge : x >= lim + edge); };
    for (auto& e : u.el) {
        std::vector<P2> p; for (auto& k : e.p) p.push_back(F(k));
        if (e.kind == E_BAR) {
            std::vector<P2> run; for (auto& k : finer(p, 0.006, false)) { if (inside(k.x)) run.push_back(k); else { B.strip(run, e.w, e.mat); run.clear(); } }
            if (run.size() > 1) B.strip(run, e.w, e.mat);
        } else if (e.kind == E_BLOCK) {
            if (cut) for (auto& k : p) k.x = below ? std::min(k.x, lim - edge) : std::max(k.x, lim + edge);
            B.tile(p, 0.009, e.mat);
        } else {
            const double r = e.w * F.h, r0 = e.kind == E_RING ? r - e.w2 * F.h : 0; const int n = std::max(12, int(40 / B.f));
            if (cut) {      // a round element never lies across the gap: it moves to the side its centre is on
                if ((p[0].x <= gapMid) != below) continue;
                p[0].x = below ? std::min(p[0].x, lim - edge - r) : std::max(p[0].x, lim + edge + r);
            }
            const Chart c = B.c(); const size_t f0 = B.m.F.size(); const int nk = B.f < 2 ? 5 : 3;
            sheet(B.m, n, nk, [&](int i, int k) { const double t = double(k) / (nk - 1), q = e.kind == E_RING ? mix(r0, r, t) : std::max(1e-4, r * t), a = 2 * PI * i / n, d = 2 * t - 1;
                return c(p[0].x + q * std::cos(a), p[0].y + q * std::sin(a), e.kind == E_RING ? 0.0012 + 0.0030 * std::sqrt(std::max(0.0, 1 - d * d)) : 0.0012 + 0.0032 * (1 - t * t)); }, [&](int, int) { return e.mat; }, true, false);
            B.orient(f0);
        }
    }
}

Part toPart(Msh& m, const char* name, int kind, bool right, int matBase) {
    if (right) { for (auto& p : m.P) p.x = -p.x; for (auto& t : m.F) std::swap(t[1], t[2]); }
    m.shade(42);
    Part p; p.name = name; p.kind = kind; p.verts.resize(m.P.size());
    for (size_t i = 0; i < m.P.size(); ++i) { Vertex& v = p.verts[i]; v = Vertex{}; v.pos[0] = float(m.P[i].x); v.pos[1] = float(m.P[i].y); v.pos[2] = float(m.P[i].z); v.nrm[0] = float(m.N[i].x); v.nrm[1] = float(m.N[i].y); v.nrm[2] = float(m.N[i].z); }
    for (int k = 0; k < T_COUNT; ++k) {
        const uint32_t first = uint32_t(p.indices.size());
        for (size_t i = 0; i < m.F.size(); ++i) if (m.M[i] == k) for (int c : m.F[i]) p.indices.push_back(uint32_t(c));
        if (p.indices.size() > first) p.submeshes.push_back({matBase + k, first, uint32_t(p.indices.size()) - first});
    }
    return p;
}

}  // namespace

int tailLampCount() { return int(lamps().size()); }
const char* tailLampName(int i) { return i >= 0 && i < tailLampCount() ? lamps()[size_t(i)].name : ""; }

std::vector<Material> tailLampMaterials() {
    std::vector<Material> M(T_COUNT);
    auto mk = [&](int i, const char* n, float r, float g, float b, float metal, float rough, float cc, float op, uint32_t fl) {
        Material& m = M[size_t(i)]; m = Material{}; m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = b; m.metallic = metal; m.roughness = rough; m.clearcoat = cc; m.clearcoatRoughness = 0.03f; m.opacity = op; m.flags = fl; m.role = R_NONE;
    };
    auto glow = [&](int i, float r, float g, float b) { Material& m = M[size_t(i)]; m.flags |= MF_EMISSIVE; m.emissive[0] = r; m.emissive[1] = g; m.emissive[2] = b; m.emissiveStrength = 1; };
    mk(T_RED, "Tail_Lens_Red", 0.42f, 0.006f, 0.005f, 0, 0.03f, 1, 0.40f, MF_TRANSPARENT);
    mk(T_CLEAR, "Tail_Lens_Clear", 0.10f, 0.10f, 0.10f, 0, 0.03f, 1, 0.20f, MF_TRANSPARENT);
    mk(T_SMOKE, "Tail_Lens_Smoke", 0.05f, 0.004f, 0.004f, 0, 0.03f, 1, 0.55f, MF_TRANSPARENT);
    mk(T_FRAME, "Tail_Frame", 0.012f, 0.012f, 0.013f, 0, 0.22f, 0.8f, 1, 0);
    mk(T_TRAY, "Tail_Tray", 0.050f, 0.012f, 0.012f, 0.3f, 0.30f, 0, 1, 0);
    mk(T_CHROME, "Tail_Chrome", 0.72f, 0.72f, 0.74f, 1, 0.12f, 0, 1, 0);
    mk(T_LIGHT, "Tail_Light", 0.85f, 0.035f, 0.022f, 0, 0.25f, 0.5f, 1, MF_LIGHT_TAIL); glow(T_LIGHT, 1.0f, 0.020f, 0.010f);
    mk(T_BRAKE, "Tail_Brake", 0.72f, 0.020f, 0.014f, 0, 0.25f, 0.5f, 1, MF_LIGHT_BRAKE); glow(T_BRAKE, 1.0f, 0.015f, 0.008f);
    mk(T_REFLECT, "Tail_Reflector", 0.78f, 0.016f, 0.014f, 0.35f, 0.18f, 1, 1, 0);
    mk(T_AMBER, "Tail_Turn", 0.80f, 0.26f, 0.010f, 0.2f, 0.20f, 0.8f, 1, MF_LIGHT_INDICATOR); glow(T_AMBER, 1.0f, 0.42f, 0.04f);
    mk(T_WHITE, "Tail_Reverse", 0.74f, 0.74f, 0.76f, 0.5f, 0.16f, 0.8f, 1, MF_LIGHT_REVERSE); glow(T_WHITE, 1.0f, 0.97f, 0.92f);
    return M;
}

std::vector<Part> buildTailLamps(int kind, const TailLampFit& fit) {
    std::vector<Part> out;
    if (!fit.tail || fit.tail->np < 3) return out;
    const Lamp& L = lamps()[size_t(std::max(0, std::min(tailLampCount() - 1, kind)))];
    static const double fine[4] = {1.0, 1.6, 2.4, 3.6}; const double f = fine[std::max(0, std::min(3, fit.lod))];
    Skin S(*fit.tail, 0.66);
    const double half = S.x.back(), yTop = S.at(0.25, 0.955, 0).y, room = yTop - (fit.yLow + 0.020);
    Frame F; F.h = std::min(L.h * (1 + 0.30 * fit.size), 0.98 * room);
    const double yc = fit.yLow + 0.020 + 0.5 * F.h + std::min(1.0, std::max(0.0, L.at + 0.45 * fit.y)) * (room - F.h);
    F.y0 = yc - 0.5 * F.h;
    const double front = S.arcOfX(0.925 * half), last = S.a.back() - 0.030;
    F.a1 = mix(front, last, L.wrap);
    F.a0 = S.arcOfX(L.in * half);
    { const double mid = F.a1 - 0.5 * (F.a1 - F.a0), w = (F.a1 - F.a0) * (1 + 0.22 * fit.size); F.a1 = std::min(last, mid + 0.5 * w); F.a0 = std::max(0.05, F.a1 - w); }
    if (fit.x < 0) { F.a0 += 0.09 * fit.x; F.a1 += 0.09 * fit.x; F.a0 = std::max(0.05, F.a0); }
    else { const double d = std::min(0.09 * fit.x, last - F.a1); F.a0 += d; F.a1 += d; }
    bool round = true; for (auto& u : L.u) round &= u.round;
    double lim = fit.gateX > 0 ? S.arcOfX(fit.gateX) : 0;
    const bool tall = kind == 5 && lim > 0 && !fit.bed;      // the upright lamp stands beside the tailgate
    if (tall && last - lim > 0.075) { F.a0 = lim + 0.012; F.a1 = std::max(F.a0 + 0.060, std::min(last, F.a0 + 0.120)); }
    if (fit.bed && lim > 0) { F.a0 = lim + 0.012; F.a1 = std::max(F.a0 + 0.055, std::min(last, F.a0 + 0.105)); F.h = std::min(0.98 * room, std::max(F.h, 0.24)); F.y0 = yTop - F.h; }
    const double wide = F.a1 - F.a0;
    if (round) {      // circles keep their shape: the pair takes the width it needs
        const double need = L.u.size() > 1 ? 2.02 * F.h : 1.0 * F.h, m1 = std::max(F.a1 - need, 0.05); F.a0 = m1; F.a1 = m1 + need;
        if (lim > 0 && !fit.bed && F.a1 > lim - 0.012 && F.a0 < lim) { const double d = F.a1 - (lim - 0.012); F.a0 -= d; F.a1 -= d; }      // never cut a round lamp in half
    }
    (void)wide;
    const bool split = lim > 0 && !fit.bed && F.a0 < lim - 0.02 && F.a1 > lim + 0.02, inner = lim > 0 && !fit.bed && F.a1 <= lim + 0.02;
    const double gap = 0.0068;      // as in putUnit
    for (int side = 0; side < 2; ++side) {
        if (split) {
            Builder A{S, f, {}}, G{S, f, {}};
            for (auto& u : L.u) { putUnit(A, u, F, lim + gap, false, true); putUnit(G, u, F, lim - gap, true, true); }
            if (!A.m.F.empty()) out.push_back(toPart(A.m, side ? "Taillamp_R" : "Taillamp_L", PK_STATIC, side == 1, fit.matBase));
            if (!G.m.F.empty()) out.push_back(toPart(G.m, side ? "Taillamp_Gate_R" : "Taillamp_Gate_L", PK_TRUNK, side == 1, fit.matBase));
        } else {
            Builder A{S, f, {}}; for (auto& u : L.u) putUnit(A, u, F, 0, false, false);
            out.push_back(toPart(A.m, inner ? (side ? "Taillamp_Gate_R" : "Taillamp_Gate_L") : (side ? "Taillamp_R" : "Taillamp_L"), inner ? PK_TRUNK : PK_STATIC, side == 1, fit.matBase));
        }
    }
    if (L.across && !fit.bed) {      // the strip between them, one half each: the skin is described on the left only
        const double y0 = F.y0 + 0.36 * F.h, y1 = F.y0 + 0.78 * F.h, a1 = F.a0 - 0.0072;
        for (int side = 0; side < 2; ++side) {
            Builder A{S, f, {}};
            const std::vector<P2> o = {{0.0, y0}, {a1, y0}, {a1, y1}, {0.0, y1}};
            A.housing(o, T_RED, T_TRAY, false); A.strip({{0.004, F.y0 + 0.62 * F.h}, {a1 - 0.004, F.y0 + 0.62 * F.h}}, 0.0075, T_LIGHT);
            out.push_back(toPart(A.m, side ? "Taillamp_Bar_R" : "Taillamp_Bar_L", lim > 0 ? PK_TRUNK : PK_STATIC, side == 1, fit.matBase));
        }
    }
    return out;
}

}  // namespace vg
