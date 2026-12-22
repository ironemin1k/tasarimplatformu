// vk_trim.cpp - small exterior trim (see vk_trim.h)
#include "vk_trim.h"
#include "vk_bodyaux.h"
#include "vk_cabin_mesh.h"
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
    std::map<std::string, Msh> out;
    int black, chrome, gap, rubber, plastic, satin;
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
        Msh& m = out["Body"];
        const double w = std::min(0.80 * xm, 0.62);
        for (int q = 0; q < 2; ++q) {
            const double x0 = q ? -1.0 * w : -0.10 * w, x1 = q ? -0.06 * w : 0.92 * w, xp = x0 + 0.06, dz = 0.040;
            std::vector<V> c; const int N = n(22, 6);
            for (int i = 0; i <= N; ++i) { const double x = mix(x0, x1, double(i) / N); c.push_back(top(x, foot(x) - dz - 0.020 * i / N, 0.0085)); }
            sweep(m, c, unit(top(0.5 * (x0 + x1), foot(0) - dz, 1.0) - top(0.5 * (x0 + x1), foot(0) - dz)), rrect(0.0055, 0.0130, 0.0020, n(2, 1)), [](int) { return 1.0; }, rubber);
            for (auto& p : c) p = p + V{0, 0.0075, 0.002};
            sweep(m, c, {0, 1, 0}, rrect(0.0130, 0.0050, 0.0022, n(2, 1)), [&](int i) { return 1.0 - 0.45 * std::fabs(2.0 * i / N - 1); }, black);
            // arm: from its spindle on the scuttle up and along to the middle of the blade
            const double xj = mix(x0, x1, 0.52); const V J = top(xj, foot(xj) - dz - 0.0104, 0.022), S = top(xp - 0.02, foot(xp) + 0.022, 0.012);
            sweep(m, spline({S, S + (J - S) * 0.10 + V{0, 0.010, 0}, S + (J - S) * 0.5 + V{0, 0.006, 0}, J}, n(6, 2)), {0, 1, 0}, rrect(0.0150, 0.0065, 0.0028, n(2, 1)), [&](int i) { return 1.0 - 0.45 * i / (3.0 * n(6, 2)); }, black);
            const V u = unit(top(xp, foot(xp) + 0.022, 1.0) - top(xp, foot(xp) + 0.022));
            lathe(m, plane(S - u * 0.013, {1, 0, 0}, cross(u, {1, 0, 0})), {{0.0150, 0}, {0.0150, 0.014}, {0.0120, 0.021}, {0, 0.022}}, n(18, 7), {black});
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
    void emblem(Msh& m, const Chart& c, double r) {
        lathe(m, c, {{r, -0.003}, {r, 0.0030}, {r * 0.95, 0.0042}, {r * 0.87, 0.0042}, {r * 0.85, 0.0030}, {0, 0.0036}}, n(40, 10), {chrome, chrome, chrome, chrome, black});
        if (!fine) return;
        auto bar = [&](double x0, double y0, double x1, double y1, double w0, double w1) {
            P2 dq{x1 - x0, y1 - y0}; const double l = len(dq); P2 q{-dq.y / l, dq.x / l};
            std::vector<P2> p{{x0 * r - q.x * w0 * r, y0 * r - q.y * w0 * r}, {x1 * r - q.x * w1 * r, y1 * r - q.y * w1 * r}, {x1 * r + q.x * w1 * r, y1 * r + q.y * w1 * r}, {x0 * r + q.x * w0 * r, y0 * r + q.y * w0 * r}};
            plate(m, c, p, 0.0025, 0.0046, 0.0006, 1, chrome, chrome);
        };
        bar(0, -0.56, -0.44, 0.46, 0.07, 0.13); bar(0, -0.56, 0.44, 0.46, 0.07, 0.13);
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
        if (!bed) emblem(on(0.80), tail(0.80), 0.029);
        if (fine) text(on(bed ? 0.62 : 0.487), tail(bed ? 0.62 : 0.487), "V A L T O R R E", 0, 0, bed ? 0.052 : 0.017, bed ? 0.0030 : 0.0022, bed ? black : chrome, 0.17);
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
        if (d.k_rail < 0.0560 || s == "supercar" || s == "offroad" || s == "pickup") return;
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

std::vector<std::pair<std::string, Part>> buildTrim(const Body& b, const HalfMesh& hm, int windowTrim, const std::function<int(const char*)>& mat, double lodScale) {
    std::vector<std::pair<std::string, Part>> o;
    if (!b.d.soft) return o;
    auto one = [&](int job) {
        Trim t{b, hm, b.d, np_interp(lodScale, {1.0, 1.5, 2.2, 3.4}, {1.0, 1.7, 3.0, 5.0}), lodScale < 1.9, {}, mat("Plastic_Black_Gloss"), mat("Chrome"), mat("Panel_Gap"), mat("Dash_Rubber"), mat("Plastic_Black_Satin"), mat("Plastic_Black_Satin")};
        if (job == 0) t.windows(windowTrim); else if (job == 1) t.wipers(); else if (job == 2) t.badges(); else { t.fuelDoor(); t.roof(); }
        return std::move(t.out);
    };
    std::map<std::string, Msh> r[4];
    parallelTasks(4, [&](int i) { r[i] = one(i); });
    for (auto& q : r) for (auto& kv : q) if (!kv.second.F.empty()) o.push_back({kv.first, toPart(kv.second)});
    return o;
}

}  // namespace vg::gen
