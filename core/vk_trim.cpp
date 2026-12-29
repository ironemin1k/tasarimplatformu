// vk_trim.cpp - small exterior trim (see vk_trim.h)
#include "vk_trim.h"
#include "vk_bodyaux.h"
#include "vk_cabin_mesh.h"
#include <array>
#include <cmath>
#include <map>
#include <unordered_map>

namespace vg::gen {
using namespace cab;

void appendPart(Part& dst, const Part& src) {
    std::map<int, std::vector<uint32_t>> by;
    for (auto& s : dst.submeshes) { auto& o = by[s.material]; o.insert(o.end(), dst.indices.begin() + s.firstIndex, dst.indices.begin() + s.firstIndex + s.indexCount); }
    const uint32_t base = uint32_t(dst.verts.size());
    for (auto& s : src.submeshes) { auto& o = by[s.material]; for (uint32_t i = 0; i < s.indexCount; ++i) o.push_back(src.indices[s.firstIndex + i] + base); }
    dst.verts.insert(dst.verts.end(), src.verts.begin(), src.verts.end());
    dst.indices.clear(); dst.submeshes.clear();
    for (auto& kv : by) { dst.submeshes.push_back({kv.first, uint32_t(dst.indices.size()), uint32_t(kv.second.size())}); dst.indices.insert(dst.indices.end(), kv.second.begin(), kv.second.end()); }
}

namespace {
V vec(const Vec3& p) { return {p.x, p.y, p.z}; }

Part toPart(Msh& m) {
    m.shade(40);
    Part p; std::map<int, std::vector<uint32_t>> by;
    for (size_t i = 0; i < m.P.size(); ++i) { Vertex v{}; const V &a = m.P[i], &n = m.N[i]; v.pos[0] = float(a.x); v.pos[1] = float(a.y); v.pos[2] = float(a.z); v.nrm[0] = float(n.x); v.nrm[1] = float(n.y); v.nrm[2] = float(n.z); p.verts.push_back(v); }
    for (size_t i = 0; i < m.F.size(); ++i) for (int c : m.F[i]) by[m.M[i]].push_back(uint32_t(c));
    for (auto& kv : by) { p.submeshes.push_back({kv.first, uint32_t(p.indices.size()), uint32_t(kv.second.size())}); p.indices.insert(p.indices.end(), kv.second.begin(), kv.second.end()); }
    return p;
}

// evenly spaced points on a polyline
std::vector<V> even(const std::vector<V>& c, double step) {
    double L = 0; for (size_t i = 1; i < c.size(); ++i) L += len(c[i] - c[i - 1]);
    const int n = std::max(2, int(std::lround(L / step))); std::vector<V> o{c[0]}; double s = 0; size_t k = 1; double at = 0;
    for (int i = 1; i < n; ++i) {
        const double t = L * i / n;
        while (k < c.size() && at + len(c[k] - c[k - 1]) < t) at += len(c[k] - c[k - 1]), ++k;
        if (k >= c.size()) break;
        const double l = len(c[k] - c[k - 1]); o.push_back(c[k - 1] + (c[k] - c[k - 1]) * (l > 1e-12 ? (t - at) / l : 0)); s = t;
    }
    (void)s; o.push_back(c.back()); return o;
}

struct Trim {
    const Body& b; const HalfMesh& hm; const Design& d; double f; bool fine;
    std::map<std::string, Msh> out; std::map<std::string, std::array<double, 6>> hinge;
    int black, chrome, gap, rubber, plastic, satin, paint, steel;
    TrimChoice own;
    int n(double k, int lo) const { return std::max(lo, int(std::lround(k / f))); }

    V top(double x, double z, double h = 0) const {
        const double e = 0.004, y = b.top_y(std::fabs(x), z);
        if (h == 0) return {x, y, z};
        const double dx = (b.top_y(std::fabs(x + e), z) - b.top_y(std::fabs(x - e), z)) / (2 * e), dz = (b.top_y(std::fabs(x), z + e) - b.top_y(std::fabs(x), z - e)) / (2 * e);
        return V{x, y, z} + unit(V{-dx, 1, -dz}) * h;
    }

    // ---- moulding around the side windows, one run per door and one for the body
    void windows(int kind) {
        if (kind == 2) return;
        auto glass = [](int l) { return l >= LB_GLASS_SF && l <= LB_FRIT_SQ; };
        auto key = [](int a, int c) { return (uint64_t(uint32_t(std::min(a, c))) << 32) | uint32_t(std::max(a, c)); };
        std::unordered_map<uint64_t, std::array<int, 2>> E;      // edge -> (label of the glass side, of the other side)
        for (size_t t = 0; t < hm.T.size(); ++t) for (int k = 0; k < 3; ++k) {
            auto& e = E.emplace(key(hm.T[t][size_t(k)], hm.T[t][size_t((k + 1) % 3)]), std::array<int, 2>{-1, -1}).first->second;
            e[glass(hm.L[t]) ? 0 : 1] = hm.L[t];
        }
        std::map<int, std::unordered_map<int, std::vector<int>>> G;      // per panel: vertex -> neighbours along the edge of the glass
        for (auto& kv : E) {
            if (kv.second[0] < 0 || kv.second[1] < 0) continue;
            const int l = kv.second[1]; if (l != LB_BODY && l != LB_DOOR_F && l != LB_DOOR_R) continue;
            const int a = int(kv.first >> 32), c = int(kv.first & 0xffffffffu); G[l][a].push_back(c); G[l][c].push_back(a);
        }
        for (auto& pg : G) {
            auto& nb = pg.second; std::vector<std::vector<int>> runs;
            auto walk = [&](int s) {
                std::vector<int> r{s};
                for (int at = s;;) { auto& v = nb[at]; if (v.empty()) break; int q = v.back(); v.pop_back(); auto& w = nb[q]; for (size_t i = 0; i < w.size(); ++i) if (w[i] == at) { w.erase(w.begin() + long(i)); break; } r.push_back(q); at = q; }
                if (r.size() > 6) runs.push_back(r);
            };
            std::vector<int> ends, all; for (auto& kv : nb) { all.push_back(kv.first); if (kv.second.size() == 1) ends.push_back(kv.first); }
            std::sort(ends.begin(), ends.end()); std::sort(all.begin(), all.end());
            for (int v : ends) if (nb[v].size() == 1) walk(v);
            for (int v : all) if (!nb[v].empty()) walk(v);
            for (auto& r : runs) {
                std::vector<V> c; V up{0, 0, 0}; double L = 0;
                for (int v : r) { c.push_back(vec(hm.P[size_t(v)])); up = up + vec(hm.N[size_t(v)]); }
                for (size_t i = 1; i < c.size(); ++i) L += len(c[i] - c[i - 1]);
                if (L < 0.10) continue;
                up = unit(up);
                const bool closed = r.front() == r.back();
                c = even(c, fine ? 0.010 : 0.022 * f);
                for (int it = 0; it < 6; ++it) { auto q = c; for (size_t i = 1; i + 1 < c.size(); ++i) q[i] = c[i - 1] * 0.25 + c[i] * 0.5 + c[i + 1] * 0.25; if (closed) q.front() = q.back() = c[c.size() - 2] * 0.25 + c[0] * 0.5 + c[1] * 0.25; c.swap(q); }
                if (closed) c.pop_back();
                for (auto& p : c) p = p + up * 0.0008;
                for (int side : {1, -1}) {
                    Msh m; sweep(m, c, up, rrect(0.0095, 0.0050, 0.0020, n(2, 1)), [](int) { return 1.0; }, kind == 1 ? chrome : black, closed, 1);
                    if (side < 0) m.mirror();
                    const char* s = side > 0 ? "_L" : "_R";
                    out[pg.first == LB_BODY ? "Body" : (pg.first == LB_DOOR_F ? "Door_F" : "Door_R") + std::string(s)].add(m);
                }
            }
        }
    }

    void wipers() {
        // front edge of the windscreen over |x|: a parabola through it
        double s0 = 0, s2 = 0, s4 = 0, y0 = 0, y2 = 0, xm = 0; std::map<int, double> e;
        for (size_t t = 0; t < hm.T.size(); ++t) if (hm.L[t] == LB_FRIT_WS) for (int v : hm.T[t]) { const Vec3& p = hm.P[size_t(v)]; auto it = e.emplace(int(p.x / 0.03), -1e9).first; it->second = std::max(it->second, p.z); xm = std::max(xm, p.x); }
        for (auto& kv : e) { const double x = 0.03 * (kv.first + 0.5), q = x * x; if (x > 0.80 * xm) continue; s0 += 1; s2 += q; s4 += q * q; y0 += kv.second; y2 += q * kv.second; }
        if (s0 < 6 || xm < 0.4) return;
        const double k = (s0 * y2 - s2 * y0) / (s0 * s4 - s2 * s2), a = (y0 - k * s2) / s0; auto foot = [&](double x) { return a + k * x * x; };
        const double w = std::min(0.80 * xm, 0.62), dz = 0.040;
        // how far up the glass goes: a blade that stands upright has to stay below its top edge
        double tall = 0; const V f0 = top(0.05, foot(0.05)); for (size_t t = 0; t < hm.T.size(); ++t) if (hm.L[t] == LB_GLASS_WS) for (int v : hm.T[t]) { const Vec3& p = hm.P[size_t(v)]; if (p.x < 0.10) tall = std::max(tall, std::hypot(p.y - f0.y, p.z - f0.z)); }
        if (tall < 0.25) tall = 0.6;
        const double blade = std::min(0.94 * w, tall - 0.135);
        for (int q = 0; q < 2; ++q) {
            // both spindles stand on the driver's side of their blade, the driver's own one by the pillar
            const std::string name = q ? "Wiper_2" : "Wiper_1"; Msh& m = out[name];
            const double x0 = q ? 0.02 * w : 0.92 * w, x1 = x0 - blade, xp = x0 + 0.050;
            std::vector<V> c; const int N = n(22, 6);
            for (int i = 0; i <= N; ++i) { const double x = mix(x0, x1, double(i) / N); c.push_back(top(x, foot(x) - dz - 0.020 * i / N, 0.0085)); }
            sweep(m, c, unit(top(0.5 * (x0 + x1), foot(0) - dz, 1.0) - top(0.5 * (x0 + x1), foot(0) - dz)), rrect(0.0055, 0.0130, 0.0020, n(2, 1)), [](int) { return 1.0; }, rubber);
            for (auto& p : c) p = p + V{0, 0.0075, 0.002};
            sweep(m, c, {0, 1, 0}, rrect(0.0130, 0.0050, 0.0022, n(2, 1)), [&](int i) { return 1.0 - 0.45 * std::fabs(2.0 * i / N - 1); }, black);
            // arm: from its spindle on the scuttle up and along to the middle of the blade
            const double xj = mix(x0, x1, 0.52); const V J = top(xj, foot(xj) - dz - 0.0104, 0.022), S = top(xp + 0.02, foot(xp) + 0.022, 0.012);
            sweep(m, spline({S, S + (J - S) * 0.10 + V{0, 0.010, 0}, S + (J - S) * 0.5 + V{0, 0.006, 0}, J}, n(6, 2)), {0, 1, 0}, rrect(0.0150, 0.0065, 0.0028, n(2, 1)), [&](int i) { return 1.0 - 0.45 * i / (3.0 * n(6, 2)); }, black);
            const double gx = xp - 0.35 * blade, gz = foot(xp) - dz - 0.45 * std::max(0.2, tall - dz); const V g = unit(top(gx, gz, 1.0) - top(gx, gz));      // it turns square to the glass it wipes
            hinge[name] = {S.x, S.y, S.z, g.x, g.y, g.z};
            lathe(m, plane(S - g * 0.015, unit(V{1, 0, 0} - g * g.x), cross(g, unit(V{1, 0, 0} - g * g.x))), {{0.0150, 0}, {0.0150, 0.016}, {0.0120, 0.021}, {0, 0.022}}, n(18, 7), {black});
            if (fine) plate(m, plane(J - V{0, 0.004, 0}, {1, 0, 0}, {0, 0, -1}), rrect(0.034, 0.016, 0.004, 2), 0, 0.0065, 0.002, 1, black, black);
        }
    }

    // round or square lid over the rear wheel, on the kerb side: its shut line and the finger notch
    void fuelDoor() {
        if (!fine) return;
        const bool front = d.style == "rear_engine"; const double zh = front ? b.zF : b.zR, R = front ? d.Raf : d.Rar, yh = front ? d.rf : d.rr;
        double z = front ? zh - 0.60 * R : zh - 0.10; const double off = z - zh, yA = yh + std::sqrt(std::max(0.0, R * R - off * off)), yS = b.y_e(z) - 0.045, h = yS - yA - 0.045;
        if (h < 0.075) return;
        const double s = std::min(0.135, h), y = yS - 0.5 * h; const bool round = d.k_rail > 0.060 || d.style == "rear_engine";
        auto o = round ? circle(0.5 * s, 56) : rrect(1.15 * s, s, 0.022, 6);
        auto at = [&](P2 q) { const double yy = y + q.y, zz = z + q.x; return V{-b.X(zz, yy), yy, zz}; };
        std::vector<V> c; for (auto& q : o) c.push_back(at(q));
        c = even(c, 0.006); c.pop_back();
        const V up = unit(cross(at({0.02, 0}) - at({-0.02, 0}), at({0, 0.02}) - at({0, -0.02}))), u = up.x > 0 ? up * -1.0 : up;
        Msh& m = out[d.open_bed && z < d.z_split ? "Bed" : "Body"];
        sweep(m, c, u, rrect(0.0032, 0.0010, 0.0004, 1), [](int) { return 1.0; }, gap, true);
    }

    // raised round badge on a surface given by its chart
    void emblem(Msh& m, const Chart& flat, double r, double lift = 0) {
        const Chart c = [&flat, lift](double u, double v, double h) { return flat(u, v, h < 0 ? h : h + lift); };
        lathe(m, c, {{r, -0.003}, {r, 0.0030}, {r * 0.95, 0.0042}, {r * 0.87, 0.0042}, {r * 0.85, 0.0030}, {0, 0.0036}}, n(40, 10), {chrome, chrome, chrome, chrome, black});
        if (!fine) return;
        auto bar = [&](double x0, double y0, double x1, double y1, double w0, double w1) {
            P2 dq{x1 - x0, y1 - y0}; const double l = len(dq); P2 q{-dq.y / l, dq.x / l};
            std::vector<P2> p{{x0 * r - q.x * w0 * r, y0 * r - q.y * w0 * r}, {x1 * r - q.x * w1 * r, y1 * r - q.y * w1 * r}, {x1 * r + q.x * w1 * r, y1 * r + q.y * w1 * r}, {x0 * r + q.x * w0 * r, y0 * r + q.y * w0 * r}};
            plate(m, c, p, 0.0025, 0.0046, 0.0006, 1, chrome, chrome);
        };
        // the makers of the island, each a sign of its name: a few straight strokes that still read at the size of a coin
        static const std::map<std::string, std::vector<std::array<double, 6>>> marks = {
            {"galeb", {{-0.66, 0.02, -0.34, 0.30, 0.04, 0.10}, {-0.34, 0.30, 0.0, -0.10, 0.10, 0.09}, {0.0, -0.10, 0.34, 0.30, 0.09, 0.10}, {0.34, 0.30, 0.66, 0.02, 0.10, 0.04}}},                                  // a gull
            {"vihor", {{0.05, 0.10, 0.62, 0.28, 0.13, 0.03}, {-0.11, -0.01, -0.55, 0.40, 0.13, 0.03}, {0.06, -0.09, -0.07, -0.68, 0.13, 0.03}}},                                                                  // three blades of a whirlwind
            {"kvarner", {{-0.60, 0.26, -0.20, 0.10, 0.05, 0.07}, {-0.20, 0.10, 0.20, 0.26, 0.07, 0.07}, {0.20, 0.26, 0.60, 0.10, 0.07, 0.05}, {-0.50, -0.20, -0.17, -0.34, 0.05, 0.07}, {-0.17, -0.34, 0.17, -0.20, 0.07, 0.07}, {0.17, -0.20, 0.50, -0.34, 0.07, 0.05}}},      // waves of the gulf
            {"marjan", {{-0.60, -0.36, 0.0, 0.46, 0.05, 0.08}, {0.0, 0.46, 0.60, -0.36, 0.08, 0.05}, {-0.32, -0.36, 0.32, -0.36, 0.05, 0.05}, {0.0, -0.36, 0.0, 0.12, 0.06, 0.04}}},                               // the hill over the town
            {"grom", {{0.22, 0.66, -0.20, 0.02, 0.10, 0.10}, {-0.24, 0.06, 0.24, -0.02, 0.06, 0.06}, {0.20, 0.02, -0.18, -0.68, 0.10, 0.03}}},                                                                    // thunder
            {"mosor", {{-0.60, -0.40, -0.60, 0.36, 0.09, 0.09}, {-0.60, 0.40, 0.0, -0.10, 0.09, 0.09}, {0.0, -0.10, 0.60, 0.40, 0.09, 0.09}, {0.60, 0.36, 0.60, -0.40, 0.09, 0.09}}},                             // an M of beams
            {"zrmanja", {{-0.46, 0.44, 0.46, 0.44, 0.08, 0.08}, {0.44, 0.40, -0.44, -0.40, 0.08, 0.08}, {-0.46, -0.44, 0.46, -0.44, 0.08, 0.08}}},                                                                // the bends of the river
            {"lavanda", {{0.0, -0.66, 0.0, 0.62, 0.05, 0.05}, {0.0, 0.10, -0.30, 0.36, 0.04, 0.09}, {0.0, 0.10, 0.30, 0.36, 0.04, 0.09}, {0.0, -0.18, -0.36, 0.06, 0.04, 0.09}, {0.0, -0.18, 0.36, 0.06, 0.04, 0.09}}},      // a sprig
            {"dinara", {{-0.68, -0.40, -0.18, 0.44, 0.07, 0.09}, {-0.18, 0.44, 0.08, 0.02, 0.09, 0.08}, {0.04, 0.02, 0.30, 0.24, 0.08, 0.08}, {0.30, 0.24, 0.68, -0.40, 0.08, 0.07}}},                            // two peaks
            {"star", {{0.0, 0.16, 0.0, 0.74, 0.13, 0.01}, {0.0, -0.16, 0.0, -0.74, 0.13, 0.01}, {0.16, 0.0, 0.74, 0.0, 0.13, 0.01}, {-0.16, 0.0, -0.74, 0.0, 0.13, 0.01}, {0.12, 0.12, 0.36, 0.36, 0.07, 0.01}, {-0.12, 0.12, -0.36, 0.36, 0.07, 0.01}, {0.12, -0.12, 0.36, -0.36, 0.07, 0.01}, {-0.12, -0.12, -0.36, -0.36, 0.07, 0.01}}},      // the wind rose, for one-off cars
        };
        if (auto it = marks.find(own.badge); it != marks.end()) { for (auto& s : it->second) bar(s[0], s[1], s[2], s[3], s[4], s[5]); return; }
        // the maker's own mark: a V under the level top of a tower (val + torre), not a letter alone in a ring
        bar(0, -0.60, -0.40, 0.30, 0.07, 0.12); bar(0, -0.60, 0.40, 0.30, 0.07, 0.12);
        bar(-0.48, 0.54, 0.48, 0.54, 0.06, 0.06);
    }

    void badges() {
        if (f > 3) return;
        double zf = -1e9, zr = 1e9;      // the bonnet's tip and rear edge on the centre line
        for (size_t t = 0; t < hm.T.size(); ++t) if (hm.L[t] == LB_HOOD) for (int v : hm.T[t]) { const Vec3& p = hm.P[size_t(v)]; if (p.x < 0.03) zf = std::max(zf, p.z), zr = std::min(zr, p.z); }
        if (zf - zr > 0.2) {
            const double z = zf - 0.046; Msh& m = out["Hood"];
            emblem(m, [this, z](double u, double v, double h) { return top(u, z - v, h == 0 ? 1e-9 : h); }, 0.027);
        }
        // the tail: an emblem over the lamps' line, the name under it
        const bool bed = d.open_bed;
        double low = 1e9;      // the lid's lower edge: what sits below it belongs to the tail itself
        for (size_t t = 0; t < hm.T.size(); ++t) if (hm.L[t] == LB_TRUNK) for (int v : hm.T[t]) { const Vec3& p = hm.P[size_t(v)]; if (p.x < 0.12) low = std::min(low, p.y); }
        auto on = [&](double t0) -> Msh& { return out[auxRearPoint(b, 0, t0).y > low ? "Trunk" : bed ? "Bed" : "Body"]; };
        auto R = [&](double s, double t) { auto p = auxRearPoint(b, std::fabs(s), t); return V{s < 0 ? -std::fabs(p.x) : std::fabs(p.x), p.y, p.z}; };
        auto tail = [&, R](double t0) {
            const double e = 0.02, sx = (R(e, t0).x - R(-e, t0).x) / (2 * e), sy = len(R(0, t0 + e) - R(0, t0 - e)) / (2 * e);
            return Chart([=](double u, double v, double h) {
                const double s = -u / sx, t = t0 + v / sy; const V p = R(s, t), g = unit(cross(R(s, t + 0.01) - R(s, t - 0.01), R(s + 0.01, t) - R(s - 0.01, t)));
                return p + (g.z > 0 ? g * -1.0 : g) * h; });
        };
        double tName = bed ? 0.62 : 0.487, tBadge = 0.80;
        if (!bed && d.form && d.tail_shelf > 0) {      // a worked tail: name and emblem sit on the flat of the lamp band, between its step and the lip (vk_bsurf sculpt)
            const double h = std::max(0.2, b.rear->pk_h), ws = std::max(0.013, 0.62 * d.tail_shelf) / h, wl = std::max(0.011, 0.62 * (d.tail_shelf + d.tail_cove)) / h;
            tName = std::min(0.72, 0.52 - 0.020 / h + 2 * ws + 0.024 / h);
            tBadge = std::max(tName + 0.060 / h, std::min(0.80, 0.985 - 2 * wl - 0.035 / h));
        }
        if (!bed) emblem(on(tBadge), tail(tBadge), 0.029, own.lift);
        if (fine) text(on(tName), tail(tName), own.badge.empty() ? "V A L T O R R E" : own.letters.c_str(), 0, 0, bed ? 0.052 : 0.017, bed ? 0.0030 : 0.0022, bed ? black : chrome, 0.17);
    }

    // ------------------------------------------------------------ add-on trim of the flank
    V side(double z, double y, double h = 0) const {      // a point on the flank, h out from it
        const double yy = std::max(y, b.y_low(z) + 1e-4); V p{b.X(z, yy), y, z};
        if (h == 0) return p;
        const double e = 0.006, dz = (b.X(z + e, yy) - b.X(z - e, yy)) / (2 * e), dy = (b.X(z, yy + e) - b.X(z, std::max(b.y_low(z) + 1e-4, yy - e))) / (yy + e - std::max(b.y_low(z) + 1e-4, yy - e));
        return p + unit(V{1, -0.6 * std::max(-0.7, std::min(0.7, dy)), -dz}) * h;      // where the sill rolls under, out still means out and not down
    }
    void both(const char* part, Msh& m) { Msh r = m; r.mirror(); const std::string p = part; out[p == "Body" ? p : p + "_L"].add(m); out[p == "Body" ? p : p + "_R"].add(r); }
    // Closed section (out from the skin, up) carried along the car; k(s) scales what stands out, s = 0..1.
    template <class Y, class K> void along(Msh& m, double za, double zb, const std::vector<P2>& sec, Y y, K k, int mat) {
        const int N = std::max(4, int(std::fabs(za - zb) / (0.020 * std::min(f, 2.5)))), C = int(sec.size()); const size_t f0 = m.F.size();
        const int b0 = int(m.P.size());
        for (int i = 0; i <= N; ++i) { const double s = double(i) / N, z = mix(za, zb, s), q = k(s), y0 = y(z); for (auto& c : sec) m.v(side(z, y0 + c.y, c.x > 0 ? c.x * q : c.x)); }
        for (int i = 0; i < N; ++i) for (int j = 0; j < C; ++j) m.quad(b0 + i * C + j, b0 + i * C + (j + 1) % C, b0 + (i + 1) * C + (j + 1) % C, b0 + (i + 1) * C + j, mat);
        for (int e = 0; e < 2; ++e) { const int r = b0 + (e ? N * C : 0); V g{0, 0, 0}; for (int j = 0; j < C; ++j) g = g + m.P[size_t(r + j)] * (1.0 / C); const int t = m.v(g); for (int j = 0; j < C; ++j) if (e) m.tri(t, r + j, r + (j + 1) % C, mat); else m.tri(t, r + (j + 1) % C, r + j, mat); }
        m.outward(f0);
    }
    static double ends(double s, double L, double r) { const double t = clamp01(std::min(s, 1 - s) * L / r); return std::sqrt(std::max(0.0, 1 - (1 - t) * (1 - t))); }

    void skirts(int kind) {
        const bool off = d.style == "offroad" || d.style == "pickup" || d.style == "suv", van = d.style == "van";
        if (kind == 0) kind = off ? 4 : van || d.k_rail < 0.052 ? 2 : 3;
        if (kind == 1) return;
        const double za = b.zF - d.Raf - 0.030, zb = b.zR + d.Rar + 0.030, L = za - zb; if (L < 0.4) return;
        const double top = d.y_sill + 0.054;      // under the doors' lower edge
        auto low = [&](double z) { return b.y_low(z); };
        Msh m;
        if (kind == 2) along(m, za, zb, {{-0.012, -0.012}, {0.004, -0.013}, {0.010, -0.008}, {0.010, 0.010}, {0.006, 0.016}, {-0.012, 0.016}}, low, [&](double s) { return ends(s, L, 0.05); }, plastic);
        if (kind == 3) {
            const double h = top - low(0.5 * (za + zb));
            if (h > 0.03) along(m, za, zb, {{-0.010, 0.004}, {0.016, 0.004}, {0.019, 0.55 * h}, {0.014, 0.80 * h}, {0.004, h}, {-0.010, h}}, low, [&](double s) { return ends(s, L, 0.10); }, paint);
            // the blade: stands out under it and widens towards the rear wheel
            along(m, za + 0.005, zb - 0.005, {{-0.030, -0.016}, {0.034, -0.017}, {0.038, -0.013}, {0.038, -0.008}, {0.030, -0.004}, {0.012, 0.006}, {-0.030, 0.006}}, low, [&](double s) { return ends(s, L, 0.07) * (0.72 + 0.50 * s * s); }, black);
        }
        if (kind == 4) { const double h = top - low(0.5 * (za + zb)); along(m, za, zb, {{-0.012, -0.012}, {0.010, -0.014}, {0.016, -0.004}, {0.017, 0.6 * h}, {0.012, h - 0.004}, {0.006, h}, {-0.012, h}}, low, [&](double s) { return ends(s, L, 0.04); }, plastic); }
        if (kind == 5) {
            std::vector<V> c; const double y = d.y_sill - 0.035;
            for (int i = 0; i <= n(40, 10); ++i) { const double s = double(i) / n(40, 10), z = mix(za - 0.04, zb + 0.04, s), in = 0.10 * (1 - ends(s, L, 0.16)); c.push_back({b.X(z, b.y_low(z) + 0.02) + 0.050 - in, y + 0.3 * in, z}); }
            tube(m, c, 0.031, n(18, 7), black);
            for (int k = 0; k < 2; ++k) { const double z0 = mix(za, zb, k ? 0.80 : 0.20); for (double dz : {-0.17, 0.17}) if (k ? dz < 0 || true : true) { const double z = z0 + dz; const V p{b.X(z, b.y_low(z) + 0.02) + 0.046, y + 0.012, z}; tube(m, {p + V{-0.16, 0.022, 0}, p}, 0.014, n(10, 5), black); }
                plate(m, [&, z0](double u, double v, double h) { const double z = z0 + u; return V{b.X(z, b.y_low(z) + 0.02) + 0.046 + v, y + 0.028 + h, z}; }, rrect(0.36, 0.052, 0.012, n(4, 1)), 0, 0.006, 0.002, 1, rubber, rubber); }
        }
        both("Body", m);
    }

    // points around a wheel opening, `o` out from its edge; parameter 0 (front foot) .. 1 (rear foot)
    struct ArchPt { double z, y; };
    ArchPt archAt(int axle, double t, double o) const {
        const double zh = axle ? b.zR : b.zF, yh = axle ? d.rr : d.rf, R = (axle ? d.Rar : d.Raf) + o, p = 2.0 + 1.4 * d.arch_trap, leg = std::max(0.02, yh - d.y_sill - 0.012), arc = 2.6 * R, all = arc + 2 * leg; const double q = t * all;
        if (q < leg) return {zh + R, yh - leg + q};
        if (q > leg + arc) return {zh - R, yh - (q - leg - arc)};
        const double a = PI * (q - leg) / arc, c = std::cos(a), s = std::sin(a), rr = 1.0 / std::pow(std::pow(std::fabs(c), p) + std::pow(std::fabs(s), p), 1.0 / p);
        return {zh + R * c * rr, yh + R * s * rr};
    }
    void arches(int kind) {
        if (kind == 0) kind = d.style == "suv" || d.style == "offroad" || d.style == "pickup" ? (d.cladding || d.style == "suv" ? 2 : 1) : 1;
        if (kind == 1) return;
        for (int axle = 0; axle < 2; ++axle) {
            std::vector<P2> sec;      // (away from the opening, out from the skin)
            if (kind == 2) sec = {{-0.004, -0.030}, {-0.005, 0.006}, {-0.002, 0.012}, {0.004, 0.014}, {0.036, 0.013}, {0.046, 0.009}, {0.050, 0.002}, {0.050, -0.006}};
            if (kind == 3) sec = {{-0.006, -0.030}, {-0.010, 0.050}, {-0.010, 0.072}, {-0.004, 0.080}, {0.006, 0.080}, {0.018, 0.074}, {0.030, 0.052}, {0.046, 0.014}, {0.060, 0.004}, {0.066, -0.004}};
            if (kind == 4) sec = {{-0.004, -0.030}, {-0.007, 0.026}, {-0.003, 0.034}, {0.006, 0.036}, {0.026, 0.026}, {0.040, 0.012}, {0.062, 0.0075}, {0.068, 0.004}, {0.070, -0.004}};
            const int N = n(96, 26), C = int(sec.size()); Msh m; const size_t f0 = m.F.size(); const int b0 = 0;
            const double zLo = b.z_rc + 0.004, zHi = b.z_fc - 0.004;
            auto at = [&](double t, P2 s) {
                const double e = kind == 3 ? 0.35 + 0.65 * ramp(0, 0.16, std::min(t, 1 - t)) : 0.75 + 0.25 * ramp(0, 0.10, std::min(t, 1 - t));
                ArchPt q = archAt(axle, t, s.x); const double yTop = b.y_e(std::max(zLo, std::min(zHi, q.z))) - 0.020;
                return side(std::max(zLo, std::min(zHi, q.z)), std::min(q.y, yTop), 0) + V{s.y > 0 ? s.y * e : s.y, 0, 0} + V{0, 0, q.z - std::max(zLo, std::min(zHi, q.z))};
            };
            for (int i = 0; i <= N; ++i) for (auto& s : sec) m.v(at(double(i) / N, s));
            for (int i = 0; i < N; ++i) for (int j = 0; j < C; ++j) m.quad(b0 + i * C + j, b0 + i * C + (j + 1) % C, b0 + (i + 1) * C + (j + 1) % C, b0 + (i + 1) * C + j, plastic);
            for (int e = 0; e < 2; ++e) { const int r = e ? N * C : 0; V g{0, 0, 0}; for (int j = 0; j < C; ++j) g = g + m.P[size_t(r + j)] * (1.0 / C); const int t = m.v(g); for (int j = 0; j < C; ++j) if (e) m.tri(t, r + j, r + (j + 1) % C, plastic); else m.tri(t, r + (j + 1) % C, r + j, plastic); }
            m.outward(f0);
            if (kind == 4 && fine) for (int k = 0; k < 9; ++k) { const double t = 0.10 + 0.80 * k / 8; const V p = at(t, {0.052, 0.0098}); lathe(m, plane(p, {0, 0, 1}, {0, 1, 0}), {{0.0085, -0.004}, {0.0085, 0.0015}, {0.0060, 0.0040}, {0, 0.0045}}, 12, {steel}); }
            both("Body", m);
        }
    }

    void strips(int kind) {
        if (kind == 0) return;
        const double hw = kind == 3 ? 0.075 : kind == 1 ? 0.024 : 0.011, t = kind == 3 ? 0.012 : kind == 1 ? 0.014 : 0.008;
        const double yb = d.y_sill, yS = d.y_belt_r, ym = kind == 3 ? yb + 0.185 : mix(yb, yS, kind == 1 ? 0.47 : 0.60);
        const std::vector<P2> sec = {{-0.006, -hw}, {0.45 * t, -hw}, {0.85 * t, -hw + 0.35 * t}, {t, -hw + 0.9 * t}, {t, hw - 0.9 * t}, {0.85 * t, hw - 0.35 * t}, {0.45 * t, hw}, {-0.006, hw}};
        std::vector<double> cut{hm.st.z_df}; if (hm.st.z_B) cut.push_back(*hm.st.z_B); cut.push_back(hm.st.z_dr);
        // Clip the entire strip to the arch, including a van's front door
        // that reaches over its wheel. Use the arch's own exponent.
        auto clear = [&](int axle) {
            const double yh = axle ? d.rr : d.rf, R = (axle ? d.Rar : d.Raf) + 0.045;
            const double q = std::max(0.0, ym - hw - yh), p = 2.0 + 1.4*d.arch_trap;
            return q < R ? R*std::pow(1.0-std::pow(q/R,p),1.0/p) : 0.0;
        };
        const double front = b.zF - clear(0), rear = b.zR + clear(1);
        std::vector<std::pair<double, double>> span; std::vector<const char*> who;
        span.push_back({front, cut[0] + 0.007}); who.push_back("Body");
        for (size_t i = 0; i + 1 < cut.size(); ++i) {
            span.push_back({std::min(front, cut[i] - 0.007), std::max(rear, cut[i+1] + 0.007)});
            who.push_back(i ? "Door_R" : "Door_F");
        }
        span.push_back({cut.back() - 0.007, rear}); who.push_back("Body");
        if (d.scoop > 0) span.pop_back(), who.pop_back();
        for (size_t i = 0; i < span.size(); ++i) {
            const double L = span[i].first - span[i].second; if (L < 0.05) continue;
            Msh m; along(m, span[i].first, span[i].second, sec, [&](double) { return ym; }, [&](double s) { return ends(s, L, 0.010); }, kind == 2 ? chrome : kind == 1 ? rubber : plastic);
            if (kind == 1 && fine) along(m, span[i].first - 0.004, span[i].second + 0.004, {{0.010, -0.0045}, {0.0158, -0.004}, {0.0165, 0}, {0.0158, 0.004}, {0.010, 0.0045}}, [&](double) { return ym; }, [&](double s) { return 0.6 + 0.4 * ends(s, L, 0.010); }, chrome);
            both(who[i], m);
        }
    }

    void vents(int kind) {
        if (kind == 0 || f > 3) return;
        const double zd = hm.st.z_df + 0.030, zw = b.zF - d.Raf - 0.040, room = zw - zd;      // between the opening and the door; higher up there is more
        const double yT = b.line_y(0, zd) - 0.050, h = kind == 3 ? 0.20 : 0.115, w = std::min(kind == 3 ? 0.050 : 0.190, room + (kind == 3 ? 0.03 : 0.10)); if (w < 0.030) return;
        const double yc = std::min(yT - 0.5 * h, d.rf + 0.62 * d.Raf), zc = zd + 0.5 * w; const double lean = kind == 3 ? -0.10 : 0.55;
        // keep off the lip of the opening
        { const double q = std::hypot(zc + 0.5 * w - b.zF, std::max(0.0, yc - 0.5 * h - d.rf)); if (q < d.Raf + 0.034) return; }
        Chart c = [=](double u, double v, double hh) { return side(zc - u + lean * v * 0.35, yc + v, hh == 0 ? 1e-6 : hh); };
        Msh m; const auto o = rrect(w, h, kind == 3 ? 0.018 : 0.016, n(5, 2)), i = rrect(w - 0.016, h - 0.016, kind == 3 ? 0.012 : 0.010, n(5, 2));
        bezel(m, c, o, i, -0.004, 0.0065, 0.0012, 0.003, kind == 2 ? chrome : black, gap);
        const int N = kind == 3 ? 1 : 4;
        for (int k = 0; k < N; ++k) {
            const double v = kind == 3 ? 0 : (k + 0.5 - 0.5 * N) * (h - 0.018) / N;
            std::vector<V> p; for (int q = 0; q <= 8; ++q) p.push_back(c((q / 8.0 - 0.5) * (kind == 3 ? 0.004 : w - 0.018), v + (kind == 3 ? (q / 8.0 - 0.5) * (h - 0.020) : 0), 0.0042));
            sweep(m, p, unit(c(0, v, 1.0) - c(0, v, 0.0)), rrect(kind == 3 ? 0.012 : 0.0095, 0.0046, 0.0018, n(2, 1)), [](int) { return 1.0; }, kind == 2 ? chrome : black);
        }
        both("Body", m);
    }

    void rack(int kind) {
        if (kind == 0) return;
        const double za = d.z_hdr - 0.16, zb = d.z_rhdr + 0.10; if (za - zb < 0.6) return;
        const int N = n(40, 12); std::vector<V> r;
        for (int i = 0; i <= N; ++i) { const double z = mix(za, zb, double(i) / N); auto q = b.section(z); if (!q->has_gh) return; const double x = np_interp(q->uR - 0.075, q->u, q->x); r.push_back({x, 0, z}); }
        double xm = 0; for (auto& p : r) xm += p.x / double(r.size());
        for (auto& p : r) p.x = 0.5 * p.x + 0.5 * xm;
        const double hgt = kind == 1 ? 0.046 : 0.095; std::vector<V> c;
        for (int i = 0; i <= N; ++i) { const double k = kind == 1 ? ends(double(i) / N, za - zb, 0.10) : 1.0; c.push_back(top(r[size_t(i)].x, r[size_t(i)].z) + V{0, 0.004 + hgt * k, 0}); }
        Msh m;
        if (kind == 1) { sweep(m, c, {0, 1, 0}, rrect(0.026, 0.020, 0.008, n(4, 1)), [](int) { return 1.0; }, steel); }
        else { tube(m, c, 0.0125, n(12, 5), black); auto lo = c; for (auto& p : lo) p.y -= 0.050; tube(m, lo, 0.0105, n(12, 5), black); }
        for (double s : {0.10, 0.50, 0.90}) { const V p = c[size_t(std::lround(s * N))], q = top(p.x, p.z); sweep(m, {q - V{0, 0.004, 0}, V{q.x, p.y, q.z}}, {0, 0, 1}, rrect(0.024, kind == 1 ? 0.060 : 0.032, 0.008, n(3, 1)), [](int) { return 1.0; }, black, false, 1); }
        both("Body", m);
        if (kind == 2) {
            Msh x; const int K = std::max(5, int((za - zb) / 0.19));
            for (int k = 0; k <= K; ++k) { const size_t i = size_t(std::lround(double(k) / K * N)); const V p = c[i] - V{0, k == 0 || k == K ? 0.0 : 0.050, 0}; std::vector<V> t; for (int q = 0; q <= 12; ++q) { const double u = 1 - q / 6.0; t.push_back({p.x * u, p.y + 0.010 * (1 - u * u), p.z}); } tube(x, t, k == 0 || k == K ? 0.0125 : 0.0095, n(12, 5), black); }
            out["Body"].add(x);
        }
    }

    void roof() {
        const std::string& s = d.style; const double za = d.z_hdr - 0.12, zb = d.z_rhdr + 0.14;
        if (za - zb < 0.35) return;
        if (s != "supercar" && s != "rear_engine" && s != "fastback_gt" && s != "fastback") {      // strips over the welds between roof and side
            std::vector<V> c; const int N = n(40, 10);
            for (int i = 0; i <= N; ++i) { const double z = mix(za, zb, double(i) / N); auto q = b.section(z); if (!q->has_gh) return; const double x = np_interp(q->uR - 0.045, q->u, q->x); c.push_back(top(x, z, 0.0004)); }
            for (int it = 0; it < 12; ++it) { auto q = c; for (size_t i = 1; i + 1 < c.size(); ++i) q[i].x = 0.25 * c[i - 1].x + 0.5 * c[i].x + 0.25 * c[i + 1].x; c.swap(q); }
            for (auto& p : c) p = top(p.x, p.z, 0.0004);
            for (int side : {1, -1}) { Msh m; sweep(m, c, {0, 1, 0}, rrect(0.0110, 0.0030, 0.0012, 1), [](int) { return 1.0; }, satin); if (side < 0) m.mirror(); out["Body"].add(m); }
        }
        if (own.aerial == 2) return;
        if (own.aerial == 1) {      // a rod at the foot of the windscreen, leaning back
            const double z = d.z_cowl + 0.14, x = 0.88 * b.x_e(z); const V q = top(x, z, 1e-9); Msh& m = out["Body"];
            lathe(m, plane(q - V{0, 0.002, 0}, {1, 0, 0}, {0, 0, -1}), {{0.013, 0}, {0.013, 0.006}, {0.007, 0.016}, {0, 0.018}}, n(14, 6), {black});
            tube(m, {q + V{0, 0.012, 0}, q + V{-0.02, 0.30, -0.10}, q + V{-0.035, 0.62, -0.24}}, 0.0018, n(6, 3), chrome); return;
        }
        if (d.k_rail < 0.0560 || s == "supercar" || s == "offroad" || s == "pickup" || s == "van") return;
        // aerial: a fin that rises towards the rear
        const double L = 0.150, H = 0.052, z0 = d.z_rhdr + 0.30; const int A = n(18, 6), C = n(14, 6); Msh& m = out["Body"]; const size_t f0 = m.F.size();
        auto P = [&](int i, int j) {
            const double t = double(i) / A, a = PI * j / C, q = t < 0.72 ? 1 - t / 0.72 : (t - 0.72) / 0.28, w = 0.023 * std::sqrt(std::max(0.0, 1 - q * q));
            const double r = t < 0.80 ? 0.0 : (t - 0.80) / 0.20, h = H * std::pow(t, 1.35) * std::sqrt(std::max(0.0, 1 - r * r)) + 0.003 * (1 - q * q);
            const double sn = std::sin(a), x = w * std::cos(a) * (1 - 0.55 * sn), z = z0 - L * t; return top(x, z, -0.001) + V{0, h * sn, -0.020 * sn * t * (1 - r)}; };;
        sheet(m, A + 1, C + 1, P, [&](int, int) { return black; });
        m.towards(f0, {0, 1, 0});
    }
};
}  // namespace

std::vector<std::pair<std::string, Part>> buildTrim(const Body& b, const HalfMesh& hm, const TrimChoice& c, const std::function<int(const char*)>& mat, double lodScale) {
    std::vector<std::pair<std::string, Part>> o;
    if (!b.d.soft) return o;
    std::map<std::string, std::array<double, 6>> hinge;      // what turns, and about which axis
    auto one = [&](int job) {
        Trim t{b, hm, b.d, np_interp(lodScale, {1.0, 1.5, 2.2, 3.4}, {1.0, 1.7, 3.0, 5.0}), lodScale < 1.9, {}, {}, mat("Plastic_Black_Gloss"), mat("Chrome"), mat("Panel_Gap"), mat("Dash_Rubber"), mat("Plastic_Black_Satin"), mat("Plastic_Black_Satin"), mat("Paint_Body"), mat("Alu_Satin"), c};
        if (job == 0) t.windows(c.window); else if (job == 1) { t.wipers(); t.rack(c.rack); } else if (job == 2) t.badges(); else if (job == 3) { t.fuelDoor(); t.roof(); t.vents(c.vent); } else if (job == 4) { t.skirts(c.skirt); t.strips(c.strip); } else t.arches(c.arch);
        if (job == 1) hinge = t.hinge;
        return std::move(t.out);
    };
    std::map<std::string, Msh> r[6];
    parallelTasks(6, [&](int i) { r[i] = one(i); });
    for (auto& q : r) for (auto& kv : q) if (!kv.second.F.empty()) o.push_back({kv.first, toPart(kv.second)});
    for (auto& k : o) if (auto h = hinge.find(k.first); h != hinge.end()) { k.second.name = k.first; k.second.kind = PK_WIPER; for (int a = 0; a < 3; ++a) { k.second.pivot[a] = float(h->second[size_t(a)]); k.second.axis[a] = float(h->second[size_t(a + 3)]); } k.second.openAngle = -1.75f; }
    return o;
}

}  // namespace vg::gen
