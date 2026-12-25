// vk_levriero_lamp.cpp - the Levriero's lamps. Front and rear are the same stroke of the pen: a hairline that opens into an almond.
//
// Front: under one pane that lies flush in the valley between bonnet and wing stand three nacelles like jet engines, each with a
// projector in its mouth, and along the bonnet runs a light guide whose width follows the stroke. Rear: one guide runs through
// the slot under the deck's lip, thin over the middle of the car, broad in the corners, out along the haunch; behind it a fan of
// red blades lights up under braking.
#include "vk_levriero_int.h"
#include <cmath>
#include <functional>

namespace vg::lev {
namespace {
// a line in space by its length, 0 .. 1
struct Run { std::vector<V> p; std::vector<double> s; explicit Run(std::vector<V> q) : p(std::move(q)) { s.push_back(0); for (size_t i = 1; i < p.size(); ++i) s.push_back(s.back() + len(p[i] - p[i - 1])); }
    double L() const { return s.back(); }
    V at(double t) const { t = clamp01(t) * s.back(); size_t i = size_t(std::upper_bound(s.begin(), s.end(), t) - s.begin()); i = std::min(std::max<size_t>(1, i), s.size() - 1); const double w = (t - s[i - 1]) / std::max(1e-12, s[i] - s[i - 1]); return p[i - 1] * (1 - w) + p[i] * w; } };
// bar with a rounded top: its foot stands in the tray, `up` is the way to the glass
void bar(Msh& m, const std::vector<V>& at, const std::vector<V>& up, const std::function<double(double)>& w, double h0, int top, int side, int arc, double flat = 1) {
    const int n = int(at.size()), b = int(m.P.size()), K = arc + 3; const size_t f0 = m.F.size();
    for (int i = 0; i < n; ++i) { const V t = unit(at[size_t(std::min(n - 1, i + 1))] - at[size_t(std::max(0, i - 1))]), u = unit(up[size_t(i)] - t * dot(up[size_t(i)], t)), o = cross(t, u); const double h = h0 * mix(1, flat, ramp(.70, .88, double(i) / (n - 1))), r = std::max(.0004, .5 * w(double(i) / (n - 1)));
        m.v(at[size_t(i)] - u * h - o * r); for (int k = 0; k <= arc; ++k) { const double a = PI * k / arc; m.v(at[size_t(i)] - o * (r * std::cos(a)) + u * (r * .8 * std::sin(a) - r * .8)); } m.v(at[size_t(i)] - u * h + o * r); }
    for (int i = 0; i + 1 < n; ++i) for (int j = 0; j + 1 < K; ++j) m.quad(b + i * K + j, b + i * K + j + 1, b + (i + 1) * K + j + 1, b + (i + 1) * K + j, j == 0 || j == K - 2 ? side : top);
    for (int e = 0; e < 2; ++e) { const int a = b + (e ? (n - 1) * K : 0); for (int j = 1; j + 1 < K; ++j) { if (e) m.tri(a, a + j, a + j + 1, side); else m.tri(a, a + j + 1, a + j, side); } }
    double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])]; const int st = std::min(n - 1, (m.F[i][0] - b) / K); if (m.M[i] == top) o += dot(cross(m.P[size_t(m.F[i][1])] - a, m.P[size_t(m.F[i][2])] - a), up[size_t(st)]); } if (o < 0) m.flip(f0);
}
}  // namespace

void headlamp(Car& c) {
    const Net& T = c.T; const P2v la = drapeStep(T, c.lampIn, .01), lb = drapeStep(T, c.lampOut, .01); const auto pts = [&](const P2v& l) { std::vector<V> r; for (auto& q : l) r.push_back(T.at(q.x, q.y)); return r; };
    const Run A(pts(la)), B(pts(lb)); const int glass = c.mat("Glass_Lamp_Outer"), frit = c.mat("Lamp_Frit"), bezel = c.mat("Lamp_Bezel"), black = c.mat("Lamp_Black"), chrome = c.mat("Lamp_Chrome"), well = c.mat("Lamp_Optic"), proj = c.mat("Glass_Projector"), drl = c.mat("Lamp_DRL"), lowb = c.mat("Lamp_Low"), high = c.mat("Lamp_High"), turn = c.mat("Lamp_Turn_Front"), bronze = c.mat("Bronze_Satin");
    // the pane, black along its rim
    { const PanelStyle st(c.lod); const std::vector<Piece> o{{c.lampOut, E_TIGHT}, {[&] { P2v l = c.lampIn; std::reverse(l.begin(), l.end()); return l; }(), E_TIGHT}}; const Panel g = panel(T, o, {}, c.den, st); const P2v in = net::rim(T, o, c.den, st, .0065);
      both(c, "Headlamp_Lens", skin(T, {{in, false}}, c.den), glass, PK_STATIC, RG_HEADLAMPS); both(c, "Headlamp_Lens", skin(T, {{g.loops[0], false}, {in, true}}, c.den), frit, PK_STATIC, RG_HEADLAMPS); both(c, "Headlamp_Lens", g.edge, frit, PK_STATIC, RG_HEADLAMPS); }
    // place in the lamp: s along it, w (m) from the bonnet's side, d below the glass
    const auto uv = [](const Run& R, const P2v& l, double s) { const double t = clamp01(s) * R.s.back(); size_t i = size_t(std::upper_bound(R.s.begin(), R.s.end(), t) - R.s.begin()); i = std::min(std::max<size_t>(1, i), l.size() - 1); const double w = (t - R.s[i - 1]) / std::max(1e-12, R.s[i] - R.s[i - 1]); return P2{mix(l[i - 1].x, l[i].x, w), mix(l[i - 1].y, l[i].y, w)}; };
    auto wide = [&](double s) { return len(B.at(s) - A.at(s)); };
    auto on = [&](double s, double w, double d, V* nrm = nullptr) { const V a = A.at(s), b = B.at(s); const double W = std::max(1e-4, len(b - a)); const P2 qa = uv(A, la, s), qb = uv(B, lb, s); const double x = mix(qa.x, qb.x, w / W), y = mix(qa.y, qb.y, w / W); const V N = T.normal(x, y); if (nrm) *nrm = N; return T.at(x, y) - N * d; };
    const int n = c.seg(110, 16);
    // tray: walls down from the rim, then a floor cut in steps that face forwards
    { Msh m; const int st = c.lod == 0 ? 2 : 1, N = (c.lod < 2 ? 64 : 10); std::vector<double> ss; std::vector<double> dd; for (int k = 0; k < N; ++k) for (int q = 0; q < st; ++q) { ss.push_back(mix(.012, .988, (k + (q ? .94 : 0.0)) / N)); dd.push_back(q ? .0026 : 0); } ss.push_back(.988); dd.push_back(0);
      sheet(m, int(ss.size()), 8, [&](int i, int j) { const double s = ss[size_t(i)], W = wide(s), D = .010 + mix(mix(.052, .026, ramp(.42, .66, s)), .006, ramp(.70, .84, s)) * std::pow(std::sin(PI * clamp01(std::pow(s, .8))), .7) - dd[size_t(i)]; const double e = std::min(.006, .1 * W); static const double q[8] = {0, .5, .9, 1.6, -1.6, -.9, -.5, 0}, f[8] = {.10, .16, .62, .96, 1, .66, .16, .10}; const double w = q[j] > 0 || (j == 0) ? q[j] * e * 1.6 : W + q[j] * e * 1.6; return on(s, w, D * f[j]); }, [&](int, int j) { return j == 3 || j == 2 || j == 4 ? bezel : black; });
      { double o = 0; V N; on(.5, .5 * wide(.5), 0, &N); for (auto& f : m.F) o += dot(N, cross(m.P[size_t(f[1])] - m.P[size_t(f[0])], m.P[size_t(f[2])] - m.P[size_t(f[0])])); if (o < 0) m.flip(0); }
      both(c, "Headlamp_Housing", m, 24, PK_STATIC, RG_HEADLAMPS); }
    // day light: the stroke along the bonnet; indicator: a second, finer one along the wing
    auto run = [&](double s0, double s1, const std::function<double(double)>& at, double d, double h, const std::function<double(double)>& w, int lit, const char* name) { Msh m; std::vector<V> p, N; for (int i = 0; i <= n; ++i) { const double s = mix(s0, s1, double(i) / n); V q; p.push_back(on(s, at(s), mix(d, std::min(d, .0045), ramp(.70, .82, s)), &q)); N.push_back(q); } bar(m, p, N, w, h, lit, chrome, c.lod == 0 ? 6 : c.lod == 1 ? 4 : 2, .18); both(c, name, m, 50, PK_STATIC, RG_HEADLAMPS); };
    auto stroke = [](double t) { return .0024 + .0066 * std::pow(std::sin(PI * std::pow(clamp01(t), .75)), 1.2); };
    run(.030, .925, [&](double s) { return std::min(.40 * wide(s), .0125 + .004 * std::sin(PI * s)); }, .0085, .020, stroke, drl, "Lamp_DRL");
    run(.10, .90, [&](double s) { return wide(s) - std::min(.36 * wide(s), .0125); }, .0095, .014, [](double t) { return .0016 + .0022 * std::sin(PI * t); }, turn, "Lamp_Turn_Front");
    // nacelles
    static const double at[3][3] = {{.270, .0290, 0}, {.440, .0265, 1}, {.600, .0215, 2}}; Msh body, lens, bulb0, bulb1; const V ax = unit(V{.05, .015, 1});
    for (auto& q : at) {
        const double s = q[0], r = std::min(q[1], .5 * (wide(s) - .036)); if (r < .008) continue; V N; const V top = on(s, .53 * wide(s), .0055, &N); const V up = unit(V{0, 1, 0} - ax * ax.y), sd = cross(up, ax);
        double lift = 0; for (int k = 0; k < 24; ++k) { const double a = 2 * PI * k / 24; const V e = sd * (r * 1.10 * std::cos(a)) + up * (r * 1.10 * std::sin(a)); lift = std::max(lift, dot(e, N)); } const V o = top - N * lift; const Chart ch = [=](double a, double b, double z) { return o + sd * a + up * b + ax * z; };
        const int seg = c.seg(56, 12);
        lathe(body, ch, {{0, -.128}, {.30 * r, -.122}, {.62 * r, -.098}, {.86 * r, -.064}, {1.00 * r, -.030}, {1.04 * r, -.010}, {1.04 * r, -.0030}, {1.025 * r, -.0008}, {.985 * r, 0}, {.945 * r, -.0010}, {.93 * r, -.0030}, {.90 * r, -.0080}, {.86 * r, -.0100}, {.84 * r, -.0104}, {.70 * r, -.0230}, {.45 * r, -.0400}, {0, -.0420}}, seg, {bezel, bezel, bezel, bezel, bezel, bezel, bronze, bronze, bronze, bronze, black, black, chrome, well, well, well}, true);
        std::vector<P2> dome; for (int k = 0; k <= 7; ++k) { const double a = .5 * PI * k / 7; dome.push_back({.845 * r * std::cos(a), -.0102 + .0095 * std::sin(a) * r / .03}); } dome.back().x = 0; lathe(lens, ch, dome, seg, {proj}, false);
        lathe(q[2] < 1.5 ? bulb0 : bulb1, ch, {{.40 * r, -.0385}, {.36 * r, -.0350}, {0, -.0345}}, c.seg(24, 8), {q[2] < 1.5 ? lowb : high}, false);
        if (c.lod < 2) for (int k = 0; k < 3; ++k) { const double a = PI * (.5 + 2.0 * k / 3), rr = .77 * r; (void)a; (void)rr; }
    }
    for (Msh* m : {&lens, &bulb0, &bulb1}) if (!m->F.empty()) m->towards(0, ax);
    both(c, "Headlamp_Housing", body, 28, PK_STATIC, RG_HEADLAMPS);
    both(c, "Headlamp_Optics", lens, 60, PK_STATIC, RG_HEADLAMPS); both(c, "Lamp_Low", bulb0, 40, PK_STATIC, RG_HEADLAMPS); both(c, "Lamp_High", bulb1, 40, PK_STATIC, RG_HEADLAMPS);
    { V q{0, 0, 0}; for (auto& p : bulb0.P) q = q + p * (1.0 / double(bulb0.P.size())); for (int sd = 0; sd < 2; ++sd) c.out.sockets.push_back({sd ? "SKT_Light_Headlamp_R" : "SKT_Light_Headlamp_L", {float(sd ? -q.x : q.x), float(q.y), float(q.z)}}); }
}

void taillamp(Car& c) {
    // both rims evenly spaced and eased, so glass and light guide turn the corner in one sweep
    auto ease = [](const std::vector<V>& l) { const Run r(l); const int N = 260; std::vector<V> p; for (int i = 0; i <= N; ++i) p.push_back(r.at(double(i) / N)); for (int k = 0; k < 14; ++k) { auto q = p; for (int i = 1; i < N; ++i) p[size_t(i)] = (q[size_t(i - 1)] + q[size_t(i)] * 2 + q[size_t(i + 1)]) * .25; } return p; };
    const Run lo(ease(c.tailLo)), up(ease(c.tailUp)); const int lens = c.mat("Tail_Lens_Red_Smoked"), frame = c.mat("Tail_Frame"), tray = c.mat("Tail_Tray"), light = c.mat("Tail_Light"), brake = c.mat("Tail_Brake"), amber = c.mat("Tail_Turn"), white = c.mat("Tail_Reverse"), chrome = c.mat("Tail_Chrome");
    const int n = c.seg(150, 20);
    // s from the middle of the car out along the haunch; w 0 at the hull's lip, 1 under the deck; d behind the pane
    auto on = [&](double s, double w, double d, V* nrm = nullptr) { const V a = lo.at(s), b = up.at(s), t = unit(lo.at(std::min(1.0, s + .01)) - lo.at(std::max(0.0, s - .01))); V N = cross(unit(b - a), t); if (N.z > 0 && s < .5) N = N * -1; if (s >= .5 && dot(N, V{.5, .4, -.7}) < 0) N = N * -1; N = unit(N); const double h = len(b - a); if (nrm) *nrm = N; return a + (b - a) * w + N * (.16 * h * std::sin(PI * w) - d); };
    auto grid = [&](Msh& m, double s0, double s1, int N, int K, const std::function<V(double, double)>& f, int mat, V want) { const size_t f0 = m.F.size(); sheet(m, N + 1, K + 1, [&](int i, int j) { return f(mix(s0, s1, double(i) / N), double(j) / K); }, [&](int, int) { return mat; }); double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const int b = m.F[i][0]; const V a = m.P[size_t(b)]; V N2 = want; o += dot(cross(m.P[size_t(m.F[i][1])] - a, m.P[size_t(m.F[i][2])] - a), N2); } if (o < 0) m.flip(f0); };
    const V back{.12, .35, -1};
    { Msh m; grid(m, 0, .985, c.lod == 0 ? 320 : n, c.lod == 0 ? 12 : c.lod < 2 ? 6 : 3, [&](double s, double w) { return on(s, w, .003); }, lens, back); merged(c, "Taillamp_Lens", m, 60, PK_STATIC, RG_TAILLAMPS); }
    { Msh m; const int N = c.lod < 2 ? 120 : 20; std::vector<double> ss, dd; for (int k = 0; k < N; ++k) for (int q = 0; q < (c.lod < 2 ? 2 : 1); ++q) { ss.push_back(.985 * (k + (q ? .55 : 0.0)) / N); dd.push_back(q ? .0050 : 0); } ss.push_back(.985); dd.push_back(0);
      sheet(m, int(ss.size()), 6, [&](int i, int j) { static const double w[6] = {0, .06, .18, .82, .94, 1}, d[6] = {.004, .012, 1, 1, .012, .004}; const double s = ss[size_t(i)], D = mix(.030, .040, ramp(.4, .7, s)) * (1 - .6 * ramp(.86, 1, s)) - dd[size_t(i)]; return on(s, w[j], d[j] < 1 ? d[j] : D); }, [&](int, int j) { return j == 0 || j == 4 ? frame : tray; }); double o = 0; for (auto& f : m.F) o += dot(cross(m.P[size_t(f[1])] - m.P[size_t(f[0])], m.P[size_t(f[2])] - m.P[size_t(f[0])]), back); if (o < 0) m.flip(0); merged(c, "Taillamp_Housing", m, 26, PK_STATIC, RG_TAILLAMPS); }
    auto high = [&](double s) { return len(up.at(s) - lo.at(s)); };
    auto run = [&](double s0, double s1, double w, double d, double h, const std::function<double(double)>& wd, int lit, const char* name) { Msh m; std::vector<V> p, N; for (int i = 0; i <= n; ++i) { const double s = mix(s0, s1, double(i) / n); V q; p.push_back(on(s, w, d, &q)); N.push_back(q); } bar(m, p, N, wd, h, lit, chrome, c.lod == 0 ? 6 : c.lod == 1 ? 4 : 2); merged(c, name, m, 50, PK_STATIC, RG_TAILLAMPS); };
    run(0, .97, .60, .0065, .010, [&](double t) { const double s = .97 * t; return std::min(.34 * high(s), mix(.0032, .0125, ramp(.35, .62, s)) * (1 - .82 * ramp(.70, 1, s))); }, light, "Tail_Light");
    // the fan: slim blades that lean over more and more towards the corner
    { Msh m; const int N = c.lod < 2 ? 34 : 12; for (int k = 0; k < N; ++k) { const double s = mix(.30, .90, (k + .5) / N), lean = mix(.004, .020, ramp(.3, .8, s)); V N0; const V a = on(s, .14, .016, &N0), b = on(std::min(.96, s + lean), .90, .016), t = unit(b - a), o = cross(N0, t); const double w = .0021; const size_t f0 = m.F.size(); const int b0 = int(m.P.size()); for (int e = 0; e < 2; ++e) { const V p = e ? b : a; m.v(p - N0 * .012 - o * w); m.v(p - o * w); m.v(p + N0 * .0012); m.v(p + o * w); m.v(p - N0 * .012 + o * w); } for (int j = 0; j < 4; ++j) m.quad(b0 + j, b0 + j + 1, b0 + 6 + j, b0 + 5 + j, brake); double q = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V g = m.P[size_t(m.F[i][0])]; q += dot(cross(m.P[size_t(m.F[i][1])] - g, m.P[size_t(m.F[i][2])] - g), N0); } if (q < 0) m.flip(f0); } merged(c, "Tail_Brake", m, 40, PK_STATIC, RG_TAILLAMPS); }
    run(.60, .93, .20, .0070, .010, [&](double t) { return .0030 * (1 - .5 * t); }, amber, "Tail_Turn"); run(.02, .17, .22, .0070, .010, [](double) { return .0050; }, white, "Tail_Reverse");
    { const V q = on(.62, .5, .02); for (int sd = 0; sd < 2; ++sd) c.out.sockets.push_back({sd ? "SKT_Light_Taillamp_R" : "SKT_Light_Taillamp_L", {float(sd ? -q.x : q.x), float(q.y), float(q.z)}}); }
}
void lamps(Car& c) { headlamp(c); taillamp(c); }
}  // namespace vg::lev
