// vk_relief.cpp - pressings: what a press leaves in a sheet after its big shape has been drawn. A recess for the number plate, the scoop along
// the foot of a door, a fold that starts out of nothing and fades away, the pocket in a door card, the well of a sun visor in the roof lining.
//
// A net is made of a few long lines that run through the whole car; a pressing belongs to one place only. It is kept as the height over the skin on a
// fine grid of its own, a cubic B-spline like the net itself, so the surface stays smooth and its normals stay exact. Everything that asks the net for
// a place gets the pressed one: panels, their edges, lamps, badges, linings.
#include "vk_net.h"
#include <algorithm>
#include <cmath>

namespace vg::net {
namespace {
double quintic(double t) { t = clamp01(t); return t * t * t * (t * (6 * t - 15) + 10); }
// the way down a wall, 0..1: crisp starts with a fold and runs out softly, else soft at both ends. `r`: half width of the fold as part of the wall
double wall(double t, bool crisp, double r) { if (!crisp) return quintic(t); if (t <= 0) return 0; t = clamp01(t); const double k = std::min(.45, r), s = t < 2 * k ? t * t / (4 * k) : t - k, e = 1 - k, x = clamp01(s / e); return 1 - (1 - x) * (1 - x); }
struct Place { double d2 = 1e18, at = 0; size_t seg = 0; };
struct Track {      // a line in space: nearest place on it
    std::vector<V> p; std::vector<double> s;
    Track(const Net& n, const P2v& uv) { for (auto& q : uv) p.push_back(n.at(q.x, q.y)); s.assign(1, 0); for (size_t i = 1; i < p.size(); ++i) s.push_back(s.back() + len(p[i] - p[i - 1])); }
    Place near(V x) const { Place o; for (size_t i = 0; i + 1 < p.size(); ++i) { const V a = p[i], e = p[i + 1] - a; const double L = dot(e, e), t = L > 1e-16 ? clamp01(dot(x - a, e) / L) : 0; const V g = a + e * t - x; const double q = dot(g, g); if (q < o.d2) { o.d2 = q; o.seg = i; o.at = s[i] + t * std::sqrt(L); } } return o; }
};
// the grid over the part of the net where `want` may be anything but nothing; `reach`: true for places that belong to it
template <class In, class Height> std::shared_ptr<const Relief> bake(const Net& n, P2 lo, P2 hi, double res, In in, Height height) {
    auto r = std::make_shared<Relief>(); const double U = n.nu - 1, W = n.nv - 1;
    // grow the box until its rim is level
    for (int g = 0; g < 60; ++g) { bool up = false; const P2 a = lo, b = hi; for (int k = 0; k <= 48; ++k) { const double x = mix(a.x, b.x, k / 48.0), y = mix(a.y, b.y, k / 48.0); if (a.x > 0 && in({a.x, y})) { lo.x = a.x - .5; up = true; } if (b.x < U && in({b.x, y})) { hi.x = b.x + .5; up = true; } if (a.y > 0 && in({x, a.y})) { lo.y = a.y - .25; up = true; } if (b.y < W && in({x, b.y})) { hi.y = b.y + .25; up = true; } } lo = {std::max(0.0, lo.x), std::max(0.0, lo.y)}; hi = {std::min(U, hi.x), std::min(W, hi.y)}; if (!up) break; }
    double a = 0, b = 0; for (int i = 0; i <= 24; ++i) for (int j = 0; j <= 24; ++j) { V p, q; n.at(mix(lo.x, hi.x, i / 24.0), mix(lo.y, hi.y, j / 24.0), &p, &q); a = std::max(a, len(p)); b = std::max(b, len(q)); }
    r->nu = std::min(900, std::max(8, int(std::ceil((hi.x - lo.x) * a / res)) + 1)); r->nv = std::min(900, std::max(8, int(std::ceil((hi.y - lo.y) * b / res)) + 1));
    r->u0 = lo.x; r->u1 = hi.x; r->v0 = lo.y; r->v1 = hi.y; r->edge[0] = lo.x <= 0; r->edge[1] = hi.x >= U; r->edge[2] = lo.y <= 0; r->edge[3] = hi.y >= W;
    r->h.resize(size_t(r->nu) * size_t(r->nv)); for (int i = 0; i < r->nu; ++i) for (int j = 0; j < r->nv; ++j) r->h[size_t(i) * size_t(r->nv) + size_t(j)] = float(height({mix(lo.x, hi.x, double(i) / (r->nu - 1)), mix(lo.y, hi.y, double(j) / (r->nv - 1))}));
    return r;
}
Net bare(const Net& n) { Net b = n; b.relief.clear(); return b; }
}  // namespace

double Relief::at(double u, double v, double* du, double* dv) const {
    const double a = (nu - 1) / (u1 - u0), b = (nv - 1) / (v1 - v0), x = (u - u0) * a, y = (v - v0) * b; const int i = std::min(nu - 2, int(x)), j = std::min(nv - 2, int(y));
    auto weigh = [](double t, double w[4], double e[4]) { const double s = 1 - t, t2 = t * t, t3 = t2 * t; w[0] = s * s * s / 6; w[1] = (3 * t3 - 6 * t2 + 4) / 6; w[2] = (-3 * t3 + 3 * t2 + 3 * t + 1) / 6; w[3] = t3 / 6; e[0] = -.5 * s * s; e[1] = .5 * (3 * t2 - 4 * t); e[2] = .5 * (-3 * t2 + 2 * t + 1); e[3] = .5 * t2; };
    double wu[4], eu[4], wv[4], ev[4]; weigh(x - i, wu, eu); weigh(y - j, wv, ev); double s = 0, p = 0, q = 0;
    for (int k = 0; k < 4; ++k) { int g = i - 1 + k; if (g < 0) { if (!edge[0]) continue; g = -g; } if (g >= nu) { if (!edge[1]) continue; g = 2 * (nu - 1) - g; } const float* row = &h[size_t(g) * size_t(nv)]; double c = 0, e = 0; for (int l = 0; l < 4; ++l) { int m = j - 1 + l; if (m < 0) { if (!edge[2]) continue; m = -m; } if (m >= nv) { if (!edge[3]) continue; m = 2 * (nv - 1) - m; } c += wv[l] * row[m]; e += ev[l] * row[m]; } s += wu[k] * c; p += eu[k] * c; q += wu[k] * e; }
    *du = p * a; *dv = q * b; return s;
}

std::shared_ptr<const Relief> pressField(const Net& net, const std::vector<Brink>& side, double deep, double sharp, bool crisp, double res) {
    const Net n = bare(net); std::vector<Track> t; P2v ring; P2 lo{1e9, 1e9}, hi{-1e9, -1e9}; for (auto& b : side) { t.emplace_back(n, b.uv); for (auto& q : b.uv) { ring.push_back(q); lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}; hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)}; } }
    const auto inside = [&](P2 p) { bool o = false; for (size_t i = 0, k = ring.size(), j = k - 1; i < k; j = i++) if ((ring[i].y > p.y) != (ring[j].y > p.y) && p.x < (ring[j].x - ring[i].x) * (p.y - ring[i].y) / (ring[j].y - ring[i].y) + ring[i].x) o = !o; return o; };
    // a side that runs along the middle of the car is no wall: the field goes on as its own mirror image
    std::vector<char> open; for (auto& k : t) { bool m = true; for (auto& p : k.p) m = m && std::fabs(p.x) < 1e-3; open.push_back(m); }
    return bake(n, lo, hi, res, [&](P2 q) { return inside(q); }, [&](P2 q) {
        const double e = 1e-7; const double U = n.nu - 1, W = n.nv - 1; P2 in{std::min(U - e, std::max(e, q.x)), std::min(W - e, std::max(e, q.y))}; if (!inside(in)) return 0.0; const V p = n.at(q.x, q.y); double s = 0, r = 0;
        for (size_t i = 0; i < t.size(); ++i) { if (open[i]) continue; const Place a = t[i].near(p); const auto& wd = side[i].w; const double w = std::max(1e-4, wd.size() == t[i].p.size() ? mix(wd[a.seg], wd[a.seg + 1], clamp01((a.at - t[i].s[a.seg]) / std::max(1e-9, t[i].s[a.seg + 1] - t[i].s[a.seg]))) : mix(side[i].w0, side[i].w1, clamp01(a.at / std::max(1e-9, t[i].s.back())))), x = std::max(1e-6, std::sqrt(a.d2) / w); const double k = 1 / (x * x * x), g = k * k; s += g; r += g * sharp / w; }      // two walls meet in a soft corner
        return s > 0 ? -deep * wall(std::pow(s, -1.0 / 6), crisp, r / s) : -deep; });
}

std::shared_ptr<const Relief> pressLine(const Net& net, const P2v& line, const std::vector<Fold>& f, double sharp, bool crisp, double res) {
    const Net n = bare(net); const Track t(n, line); P2 lo{1e9, 1e9}, hi{-1e9, -1e9}; for (auto& q : line) { lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}; hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)}; }
    const auto value = [&](P2 q, bool* any) { const V p = n.at(q.x, q.y); const Place a = t.near(p); const size_t i = a.seg; const double L = std::max(1e-12, t.s[i + 1] - t.s[i]), k = clamp01((a.at - t.s[i]) / L); const V d = t.p[i + 1] - t.p[i], N = n.normal(q.x, q.y); const bool left = dot(cross(N, d), p - t.p[i]) > 0;
        const double w = std::max(1e-4, left ? mix(f[i].left, f[i + 1].left, k) : mix(f[i].right, f[i + 1].right, k)), x = std::sqrt(a.d2) / w; if (any) *any = x < 1; return x >= 1 ? 0.0 : -mix(f[i].deep, f[i + 1].deep, k) * (1 - wall(x, crisp, sharp / w)); };
    return bake(n, lo, hi, res, [&](P2 q) { bool any = false; value(q, &any); return any; }, [&](P2 q) { return value(q, nullptr); });
}
}  // namespace vg::net
