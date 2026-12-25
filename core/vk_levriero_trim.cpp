// vk_levriero_trim.cpp - what is let into the Levriero's skin or hangs below it: mouth and grille, gills, splitter, sills,
// floor, diffuser, exhausts, wheel arch liners
#include "vk_levriero_int.h"
#include <cmath>
#include <functional>

namespace vg::lev {
namespace {
// a strip that follows a line: section points (outwards, up) from it; the third number is the material
struct Sec { double out, up; int mat; };
void strip(Msh& m, const std::vector<V>& at, const std::vector<V>& out, const std::function<std::vector<Sec>(double)>& sec, bool caps) {
    const size_t f0 = m.F.size(); const int b = int(m.P.size()), n = int(at.size()); int K = 0; std::vector<Sec> s;
    for (int i = 0; i < n; ++i) { s = sec(double(i) / (n - 1)); K = int(s.size()); for (auto& q : s) m.v(at[size_t(i)] + out[size_t(i)] * q.out + V{0, q.up, 0}); }
    for (int i = 0; i + 1 < n; ++i) for (int j = 0; j + 1 < K; ++j) m.quad(b + i * K + j, b + (i + 1) * K + j, b + (i + 1) * K + j + 1, b + i * K + j + 1, s[size_t(j)].mat);
    if (caps) for (int e = at[0].x > .01 ? 0 : 1; e < 2; ++e) { const int a = b + (e ? (n - 1) * K : 0); for (int j = 1; j + 1 < K; ++j) { if (e) m.tri(a, a + j, a + j + 1, s[0].mat); else m.tri(a, a + j + 1, a + j, s[0].mat); } }
    // the strip runs from top to bottom round the outside
    double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])], q = m.P[size_t(m.F[i][1])], r = m.P[size_t(m.F[i][2])]; const int st = std::min(n - 1, (m.F[i][0] - b) / K); o += dot(cross(q - a, r - a), out[size_t(st)] + V{0, -.2, 0}); } if (o < 0) m.flip(f0);
}
Skin sink(const Skin& s, const std::function<double(V)>& depth) { Skin r = s; for (size_t i = 0; i < r.P.size(); ++i) r.P[i] = r.P[i] - r.N[i] * depth(r.P[i]); 
    std::vector<V> n(r.P.size(), V{0, 0, 0}); for (auto& f : r.F) { const V a = r.P[size_t(f[0])], g = cross(r.P[size_t(f[1])] - a, r.P[size_t(f[2])] - a); for (int k : f) n[size_t(k)] = n[size_t(k)] + g; } for (size_t i = 0; i < n.size(); ++i) if (len(n[i]) > 1e-15) r.N[i] = unit(n[i]); return r; }
}  // namespace

void trim(Car& c) {
    const Net& T = c.T; Draft& D = c.D; const double Tu = T.nu - 1, Tv = T.nv - 1; const int carbon = c.mat("Carbon_Fibre"), satin = c.mat("Plastic_Black_Satin"), liner = c.mat("Wheelhouse_Liner"), under = c.mat("Undertray"), bronze = c.mat("Bronze_Satin"), rad = c.mat("Radiator"), mesh = c.mat("Grille_Mesh"), steel = c.mat("Exhaust_Steel"), soot = c.mat("Exhaust_Inner");
    const double low = D.n("alt", .150), th = D.n("alt", .012, 1), floorY = D.n("alt", .165, 2);

    // ---------------------------------------------------------------- mouth: duct, grille, radiator
    {
        std::vector<V> r; for (auto& q : drapeStep(T, c.mouth, c.lod ? .03 : .014)) { V p = T.at(q.x, q.y); r.push_back(p); }
        Msh m; const double back = 1.915; const int n = int(r.size()); const size_t f0 = m.F.size();
        V mid{0, 0, 0}; for (auto& q : r) mid = mid + q * (1.0 / n);
        auto in = [&](V p, double z) { const double g = .0006; return V{std::max(0.0, p.x - (p.x > .02 ? g : 0) * (p.x > .5 ? 1 : 0)), p.y + (p.y < .355 ? g : -g), z}; };
        sheet(m, n, 4, [&](int i, int j) { const V p = r[size_t(i)]; return in(p, j == 0 ? p.z - .0065 : mix(p.z - .030, back, (j - 1) / 2.0)); }, [&](int, int j) { return j == 0 ? satin : c.mat("Bay_Liner"); });
        { double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])]; o += dot(cross(m.P[size_t(m.F[i][1])] - a, m.P[size_t(m.F[i][2])] - a), V{0, a.y < .355 ? 1.0 : -1.0, 0}); } if (o < 0) m.flip(f0); }
        // heights of the opening at a given x
        auto span = [&](double x, double& y0, double& y1) { y0 = 1e9; y1 = -1e9; for (int i = 0; i + 1 < n; ++i) { const V a = r[size_t(i)], b = r[size_t(i + 1)]; if ((a.x - x) * (b.x - x) > 0 || a.x == b.x) continue; const double y = mix(a.y, b.y, (x - a.x) / (b.x - a.x)); y0 = std::min(y0, y); y1 = std::max(y1, y); } return y1 - y0 > .012; };
        double gu = c.mouth.front().x + .3, gv = c.mouth[c.mouth.size() / 2].y; auto face = [&](double x, double y) { T.find(1, {x, y}, gu, gv); return T.at(gu, gv).z; };
        double X = 0; for (auto& q : r) X = std::max(X, q.x);
        std::vector<std::array<double, 2>> zx; for (int i = 0; i <= 40; ++i) { const double x = X * i / 40; double a, b; double z = zx.empty() ? 2.29 : zx.back()[1]; if (span(std::min(x, X - .012), a, b)) z = face(std::max(.004, std::min(x, X - .02)), .5 * (a + b)); zx.push_back({x, z}); }
        auto zAt = [&](double x) { const double t = std::min(39.999, std::max(0.0, x / X * 40)); const int i = int(t); return mix(zx[size_t(i)][1], zx[size_t(i + 1)][1], t - i) - .052; };
        // woven wires: neighbours swing against each other, so the openings are the same almonds as lamps and wheels
        const double p = .0245, cell = .046; const int st = c.lod == 0 ? 10 : c.lod == 1 ? 6 : 3, side = c.lod == 0 ? 6 : 4;
        for (int k = 0; k < int(X / p); ++k) {
            const double x = (k + .5) * p, sg = k % 2 ? -1 : 1; double y0, y1; if (!span(x, y0, y1)) continue; std::vector<V> w; const int N = std::max(4, int((y1 - y0) / cell * st));
            for (int i = 0; i <= N; ++i) { const double y = mix(y0 - .004, y1 + .004, double(i) / N), s = std::sin(PI * (y - .355) / cell + .5 * PI), xx = x + sg * .5 * (p - .0032) * s; w.push_back({xx, y, zAt(xx) + sg * .0010 * std::cos(PI * (y - .355) / cell + .5 * PI)}); }
            sweep(m, w, {0, 0, 0}, [&] { auto o = circle(1, side); for (auto& q : o) q = {q.x * .0017, q.y * .0017}; return o; }(), [](int) { return 1.0; }, mesh, false, 0);
        }
        { const int b = m.v({0, .24, back}); m.v({X, .24, back}); m.v({X, .47, back}); m.v({0, .47, back}); m.quad(b, b + 1, b + 2, b + 3, rad); }
        if (c.lod < 2) for (int k = 0; k < 26; ++k) { const double y = .255 + k * .0078; const int b = m.v({0, y, back + .004}); m.v({X * .96, y, back + .004}); m.v({X * .96, y + .0032, back + .006}); m.v({0, y + .0032, back + .006}); m.quad(b, b + 1, b + 2, b + 3, satin); }
        merged(c, "Grille", m, 40, PK_STATIC, RG_NOSE);
    }

    // ---------------------------------------------------------------- gills: where the belly line is born
    {
        // a real duct: it runs in .08 m at the front, dark at the bottom, with raked vanes that stand in the stream
        const auto deep = [](double z) { return .009 + .072 * ramp(.42, .84, z); };
        const Skin s = skin(T, {{c.vent, false}}, c.den); both(c, "Fender", sink(s, [&](V p) { return deep(p.z); }), c.mat("Panel_Gap"), PK_STATIC, RG_FENDER_F);
        const Skin r = hem(T, c.vent, true, {.001, .084, 1, 0, false}); Skin wall = offset(r, .0004, true); for (V& p : wall.P) p.x -= .0050; both(c, "Fender", wall, c.mat("Bay_Liner"), PK_STATIC, RG_FENDER_F);      // matt: the paint only turns the corner
        if (c.lod < 3) { Msh q; const int gloss = c.mat("Plastic_Black_Gloss"); const int V0 = 8, K = c.lod ? 4 : 10; double u = c.vent[0].x, v = c.vent[0].y;
            auto span = [&](double z, double* lo2, double* hi) { *lo2 = 9; *hi = -9; for (size_t i = 0; i < c.vent.size(); ++i) { const V a = T.at(c.vent[i].x, c.vent[i].y); const P2 bq = c.vent[(i + 1) % c.vent.size()]; const V b = T.at(bq.x, bq.y); if ((a.z - z) * (b.z - z) <= 0) { const double y = mix(a.y, b.y, std::fabs(b.z - a.z) < 1e-9 ? 0 : (z - a.z) / (b.z - a.z)); *lo2 = std::min(*lo2, y); *hi = std::max(*hi, y); } } };
            for (int n = 0; n < V0; ++n) { const double zc = .905 - .0560 * n + .0012 * n * n; const double D = deep(zc) - .004; const size_t f0 = q.F.size(); const int b0 = int(q.P.size()); bool ok = true;
                for (int k = 0; k <= K; ++k) { static const double ch[8] = {0, .10, .5, .9, 1, .9, .5, .10}, th[8] = {0, -1, -1.2, -.6, 0, .6, 1.2, 1}; for (int e = 0; e < 8; ++e) { const double t = ch[e], z = zc + .040 * std::pow(t, .8) - .006, d = mix(std::min(.016, .4 * D), D, t); double lo2, hi; span(std::min(z, .955), &lo2, &hi); if (hi - lo2 < .004) { ok = false; break; } const double y = mix(lo2 - .001, hi + .001, double(k) / K) ; T.find(0, {z, y}, u, v); const V N = T.normal(u, v); q.v(T.at(u, v) - N * d + V{0, 0, -.0019 * th[e]}); } if (!ok) break; }
                if (!ok) { q.P.resize(size_t(b0)); continue; } for (int k = 0; k < K; ++k) for (int e = 0; e < 8; ++e) q.quad(b0 + 8 * k + e, b0 + 8 * k + (e + 1) % 8, b0 + 8 * (k + 1) + (e + 1) % 8, b0 + 8 * (k + 1) + e, gloss); q.outward(f0); }
            both(c, "Fender", q, 50, PK_STATIC, RG_FENDER_F); }
        // a bronze blade lies in it, one stroke
        Msh m; std::vector<V> w; std::vector<double> sc; const int n = c.seg(40, 8); double u = 0, v = 0; bool first = true;
        for (int i = 0; i <= n; ++i) { const double t = double(i) / n; const double z = mix(.930, .50, t), y = mix(.462, .4475, t) - .012 * std::sin(PI * t); if (first) { double b = 1e9; for (auto& q : c.vent) { const V p = T.at(q.x, q.y); const double d = std::hypot(p.z - z, p.y - y); if (d < b) { b = d; u = q.x; v = q.y; } } first = false; } T.find(0, {z, y}, u, v); w.push_back(T.at(u, v) - T.normal(u, v) * mix(.015, .006, t)); sc.push_back(mix(1, .16, std::pow(t, 1.4))); }
        sweep(m, w, {0, 1, 0}, [] { std::vector<P2> o; for (int i = 0; i < 12; ++i) { const double a = 2 * PI * i / 12; o.push_back({.013 * std::cos(a), .0042 * std::sin(a)}); } return o; }(), [&](int i) { return sc[size_t(i)]; }, bronze, false, 2);
        both(c, "Fender", m, 50, PK_STATIC, RG_FENDER_F);
    }

    // ---------------------------------------------------------------- number plate in its recess
    {
        P2v l = c.plate; l.insert(l.begin(), {Tu, c.plate.front().y}); Msh m; const V a = T.at(Tu, c.plate.front().y), b = T.at(Tu, c.plate.back().y); const V up = unit(a - b), mid = (a + b) * .5, n = unit(cross(V{-1, 0, 0}, up)); const V nn = n.z < 0 ? n : n * -1; const Chart q = plane(mid - nn * .036, cross(up, nn), up); const double h = len(a - b);
        const int gloss = c.mat("Plastic_Black_Gloss"); { const int k = m.v(q(-.30, -.5 * h - .02, 0)); m.v(q(.30, -.5 * h - .02, 0)); m.v(q(.30, .5 * h + .02, 0)); m.v(q(-.30, .5 * h + .02, 0)); m.quad(k, k + 1, k + 2, k + 3, satin); }
        plate(m, q, rrect(.460, .100, .008, 4), .002, .0065, .0012, 2, gloss, gloss); if (c.lod < 3) { const auto base = q; script::write(m, [base](double x, double y, double z) { return base(x, y, z + .0060); }, "LEVRIERO", 0, 0, .034, .0022, bronze, .085, .62, true); }
        for (double x : {-.12, .12}) plate(m, shifted(q, x, .5 * h - .003, .010), rrect(.045, .010, .004, 3), 0, .006, .002, 2, satin, c.mat("Lamp_DRL_Off"));
        put(c.part("Plate_R"), m, 40, false, RG_TAIL);
    }

    // ---------------------------------------------------------------- splitter, sill and rear corner: a carbon blade under a shadow gap
    {
        const double uF = c.archF.front().x, uB = c.archF.back().x, uR = c.archR.front().x;
        auto run = [&](double a, double b, double lead, double keel, const char* part, float rg, bool caps, bool two) {
            std::vector<V> at, out; std::vector<double> wide; const int n = std::max(6, c.seg(int(std::fabs(b - a) * 2.2), 6));
            for (int i = 0; i <= n; ++i) { const double u = mix(a, b, double(i) / n); V du; const V p = T.at(u, Tv, &du), q = T.at(u, c.rowT[6]); V o{-du.z, 0, du.x}; o = unit(o); if (o.x * p.x + o.z * p.z * .2 < 0) o = o * -1; if (u < 1e-6) o = {0, 0, 1}; at.push_back({p.x, 0, p.z}); out.push_back(o); wide.push_back(std::max(.0, dot(q - p, o))); }
            Msh m; int i0 = 0; (void)i0;
            strip(m, at, out, [&](double t) { const size_t i = size_t(std::lround(t * (int(at.size()) - 1))); const double fade = std::max(ramp(.90, 1, t), two ? 1 - ramp(0, .07, t) : 0.0), top = T.at(mix(a, b, t), Tv).y + .006, e = mix(wide[i] + lead, wide[i] - .022, fade), l = mix(low + keel, top - th - .008, fade);      // both ends rise into the body
                return std::vector<Sec>{{wide[i] - .040, top, c.mat("Bay_Liner")}, {wide[i] - .046, l + th + .006, c.mat("Bay_Liner")}, {wide[i] - .030, l + th + .001, carbon}, {e - .010, l + th, carbon}, {e - .003, l + th - .0016, carbon}, {e, l + .5 * th, carbon}, {e - .002, l + .0025, carbon}, {e - .008, l, carbon}, {-.10, l + .002, carbon}}; }, caps);
            if (two) both(c, part, m, 38, PK_STATIC, rg); else merged(c, part, m, 38, PK_STATIC, rg);
        };
        run(0, uF - .55, .020, 0, "Splitter", RG_NOSE, true, false); run(uB, uR, .010, .004, "Sill", RG_SIDES, true, true);
    }

    // ---------------------------------------------------------------- wheel arch liners
    for (int ax = 0; ax < 2; ++ax) {
        const P2v& a = ax ? c.archR : c.archF; const double z0 = (ax ? -1 : 1) * D.n("teker", 1.41), y0 = D.n("teker", .36, ax ? 4 : 1), inner = ax ? .635 : .515, Rt = D.n("teker", .36, ax ? 4 : 1) + .067; Msh m; const auto roof = [&](double x, double z) { double u = .5 * (c.K.nu - 1), v = .5 * (c.K.nv - 1), tu = a[a.size() / 2].x, tv = .12 * Tv; double y = 9; if (!ax && x < .69) { if (c.K.find(2, {std::min(x, .66), z}, u, v)) y = c.K.at(u, v).y - .070 ; } if (x > .69 && T.find(2, {x, z}, tu, tv)) y = T.at(tu, tv).y - .010; return y; }; const auto l = drapeStep(T, a, c.lod ? .06 : .028); const int n = int(l.size());
        sheet(m, n, 6, [&](int i, int j) { const V p = T.at(l[size_t(i)].x, l[size_t(i)].y); const double R0 = std::hypot(p.z - z0, p.y - y0) + .003, R = j ? std::max(R0, Rt) : R0, w = std::atan2(p.y - y0, p.z - z0), x = j == 0 ? p.x - .013 : j == 1 ? p.x - .022 : ax ? mix(p.x - .022, inner, (j - 1) / 4.0) : j == 2 ? .82 : j == 3 ? .698 : j == 4 ? .688 : inner; return V{x, std::min(y0 + R * std::sin(w), j ? roof(x, z0 + R * std::cos(w)) : 9.0), z0 + R * std::cos(w)}; }, [&](int i, int j) { return !ax && j >= 3 && T.at(l[size_t(i)].x, l[size_t(i)].y).y > .60 ? -1 : liner; });      // left open where the turned wheel comes up under the lamp
        m.towards(0, {0, -1, 0});
        { const size_t f0 = m.F.size(); const int b = int(m.P.size()); for (int i = 0; i < n; ++i) { const V p = T.at(l[size_t(i)].x, l[size_t(i)].y); const double R = std::max(std::hypot(p.z - z0, p.y - y0) + .003, Rt), w = std::atan2(p.y - y0, p.z - z0); m.v({inner, std::min(y0 + R * std::sin(w), roof(inner, z0 + R * std::cos(w))), z0 + R * std::cos(w)}); } const int g = m.v({inner - .02, y0, z0}); for (int i = 0; i + 1 < n; ++i) m.tri(b + i, b + i + 1, g, liner); if (ax) for (int e : {b, b + n - 1}) { const V q = m.P[size_t(e)]; const int f = m.v({inner, .14, q.z}), o = m.v({inner - .02, .14, z0}); m.quad(e, f, o, g, liner); } m.towards(f0, {1, 0, 0}); }
        both(c, "Wheelhouse", m, 45, PK_STATIC, ax ? RG_FENDER_R : RG_FENDER_F);
    }

    // ---------------------------------------------------------------- floor and diffuser
    {
        Msh m; const double wb = D.n("teker", 1.41), zr = -1.70; const int n = c.seg(64, 14);
        auto half = [&](double z) { double u = 0; double x = .5; double best = 1e9; for (int i = 0; i <= 4 * (T.nu - 1); ++i) { const V p = T.at(.25 * i, Tv); if (std::fabs(p.z - z) < best && p.x > .1) { best = std::fabs(p.z - z); x = p.x; u = .25 * i; } } (void)u; x -= .02; const double df = std::fabs(z - wb), dr = std::fabs(z + wb); if (df < .46) x = std::min(x, .510); if (dr < .45) x = std::min(x, .625); return x; };
        sheet(m, n + 1, 2, [&](int i, int j) { const double z = mix(2.17, zr, double(i) / n); double w = half(std::min(z, 2.16)); if (z > 2.0) w = std::min(w, .72 * std::sqrt(std::max(0.0, 1 - std::pow((z - 1.75) / .46, 2)))); return V{j ? w : 0, floorY, z}; }, [&](int, int) { return under; });
        m.towards(0, {0, -1, 0});
        // the sheet rises behind the axle; pods for the exhausts on both sides of the tunnel
        const int nx = c.seg(56, 12), ny = c.seg(14, 5); const size_t f0 = m.F.size(); auto edge = [&](double x) { double b = 1e9; V r{0, .42, -2.2}; for (int i = 0; i <= 8 * (T.nu - 1); ++i) { const double u = i / 8.0; if (u < T.nu * .7) continue; const V p = T.at(u, Tv); if (std::fabs(p.x - x) < b) { b = std::fabs(p.x - x); r = p; } } return r; };
        std::vector<V> eg; const double X = .74; for (int i = 0; i <= nx; ++i) { V e = edge(X * i / nx); e.x = X * i / nx; eg.push_back(e); }
        for (int pass = 0; pass < 3; ++pass) { auto q = eg; for (size_t i = 1; i + 1 < eg.size(); ++i) eg[i] = {eg[i].x, (q[i - 1].y + q[i].y + q[i + 1].y) / 3, (q[i - 1].z + q[i].z + q[i + 1].z) / 3}; }
        auto low2 = [&](int i, int j) { const V e = eg[size_t(i)]; const double x = e.x, pod = ramp(.33, .39, x) * (1 - .55 * ramp(.625, .74, x)), t = double(j) / ny; const P2 A{e.z + .016, e.y + .004}, B{e.z + mix(.03, .060, pod), mix(e.y - .012, .268, pod)}, C{zr, floorY}; P2 q; if (t < .3) q = mix(A, B, t / .3); else { const double s = (t - .3) / .7; q = {mix(B.x, C.x, s), mix(B.y, C.y, s) + mix(.030, .0, pod) * std::sin(PI * s)}; } double xx = x; const double lim = mix(.74, .612, ramp(-1.90, -1.80, q.x)); if (xx > .50) xx = mix(.50, lim, (xx - .50) / (X - .50)); return V{xx, q.y, q.x}; };
        sheet(m, nx + 1, ny + 1, low2, [&](int, int) { return carbon; }); m.towards(f0, {0, -.6, -1});
        { const size_t g0 = m.F.size(); sheet(m, ny + 1, 2, [&](int j, int k) { V p = low2(nx, j); if (k) p.y = std::max(p.y, .47); return p; }, [&](int, int) { return c.mat("Panel_Gap"); }); m.towards(g0, {1, 0, -.3}); }
        // fins
        for (double x : {.115, .300}) { const size_t g0 = m.F.size(); const int N = 10, b = int(m.P.size()); const int i = int(std::lround(x / X * nx)); for (int k = 0; k <= N; ++k) { const double t = mix(.12, .96, double(k) / N); V p = low2(i, int(std::lround(t * ny))); const double h = .118 * std::pow(1 - t, .6) + .006; for (int s = 0; s < 4; ++s) m.v({x + (s == 0 || s == 3 ? -.003 : .003), s < 2 ? p.y + .01 : std::max(floorY - .012, p.y - h), p.z - (s < 2 ? 0 : .012)}); } for (int k = 0; k < N; ++k) for (int s = 0; s < 4; ++s) m.quad(b + 4 * k + s, b + 4 * k + (s + 1) % 4, b + 4 * k + 4 + (s + 1) % 4, b + 4 * k + 4 + s, carbon); m.quad(b, b + 1, b + 2, b + 3, carbon); m.quad(b + 4 * N, b + 4 * N + 1, b + 4 * N + 2, b + 4 * N + 3, carbon); m.outward(g0); }
        merged(c, "Underbody", m, 40, PK_STATIC, RG_TAIL);
        // four pipes
        Msh p; for (double x : {.445, .560}) { const double y = .336, r = .0465; const V e = eg[size_t(std::lround(x / X * nx))]; const Chart q = plane({x, y, e.z + .02}, {-1, 0, 0}, {0, 1, -.0}); const double o = .020;
            turned(p, q, {{r - .004, -.10}, {r, -.10}, {r + .001, o - .030}, {r + .0035, o - .008}, {r + .0032, o - .002}, {r + .0010, o}, {r - .0020, o - .001}, {r - .0036, o - .006}, {r - .0046, o - .030}, {r - .0050, o - .075}, {r - .012, -.095}, {0, -.10}}, c.seg(56, 14), {steel, steel, steel, steel, steel, steel, steel, steel, soot, soot, soot}, true); }
        merged(c, "Exhaust", p, 40, PK_STATIC, RG_TAIL);
    }
    (void)Tu;
}
}  // namespace vg::lev
