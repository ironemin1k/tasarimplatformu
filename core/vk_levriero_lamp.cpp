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
    const int n = c.seg(110, 16), tray = c.mat("Lamp_Tray"), alu = c.mat("Lamp_Alu"), dark = c.mat("Lamp_Blade"), cell = c.mat("Lamp_Cell"); const double L = .5 * (A.L() + B.L());
    auto deep = [&](double s) { return .011 + mix(mix(.052, .026, ramp(.42, .66, s)), .006, ramp(.70, .84, s)) * std::pow(std::sin(PI * clamp01(std::pow(s, .8))), .7); };
    auto lineW = [&](double s) { return std::min(.40 * wide(s), .0125 + .004 * std::sin(PI * s)); };
    auto stroke = [](double s) { const double t = clamp01((s - .030) / .895); return .0024 + .0066 * std::pow(std::sin(PI * std::pow(t, .75)), 1.2); };
    auto lift = [](double s, double d) { return mix(d, std::min(d, .0045), ramp(.70, .82, s)); };      // over the wheel there is no room below the glass
    auto outward = [&](Msh& m, size_t f0) { double o = 0; V N; on(.5, .5 * wide(.5), 0, &N); for (size_t f = f0; f < m.F.size(); ++f) { const auto& q = m.F[f]; o += dot(N, cross(m.P[size_t(q[1])] - m.P[size_t(q[0])], m.P[size_t(q[2])] - m.P[size_t(q[0])])); } if (o < 0) m.flip(f0); };
    // where the three optics sit: all look straight ahead, each as high as the glass allows
    struct Seat { V o, sd, up; double r; int kind; }; std::vector<Seat> seats; const V ax = unit(V{.05, .015, 1}); static const double at[3][2] = {{.270, .0300}, {.440, .0270}, {.600, .0215}};
    for (int i = 0; i < 3; ++i) { const double s = at[i][0], r = std::min(at[i][1], .5 * (wide(s) - .036)); if (r < .008) continue; V N; const V top = on(s, .545 * wide(s), .0058, &N); const V up = unit(V{0, 1, 0} - ax * ax.y), sd = cross(up, ax); double h = 0; for (int k = 0; k < 24; ++k) { const double a = 2 * PI * k / 24; h = std::max(h, dot(sd * (r * 1.06 * std::cos(a)) + up * (r * 1.06 * std::sin(a)), N)); } seats.push_back({top - N * h, sd, up, r, i}); }
    auto inBarrel = [&](V p, double air) { for (auto& q : seats) { const V d = p - q.o; const double z = dot(d, ax); if (z < .012 && z > -.10 && len(d - ax * z) < q.r * 1.05 + air) return true; } return false; };
    // the tray: matt black, walls down from the rim
    { Msh m; const int N = c.lod == 0 ? 90 : c.lod == 1 ? 40 : 10;
      sheet(m, N + 1, 9, [&](int i, int j) { const double s = mix(.012, .988, double(i) / N), W = wide(s), D = deep(s), e = std::min(.0095, .16 * W); static const double q[9] = {0, .45, .85, 1.6, 0, 1.6, .85, .45, 0}, f[9] = {.10, .16, .66, 1, 1, 1, .66, .16, .10}; return on(s, j < 4 ? q[j] * e : j == 4 ? .5 * W : W - q[j] * e, D * f[j]); }, [&](int, int) { return tray; });
      outward(m, 0); both(c, "Headlamp_Housing", m, 24, PK_STATIC, RG_HEADLAMPS); }
    // the blade: a scoop of satin metal that hangs from the light line and sweeps to the tray, with a bronze lip
    auto blade = [&](double s, double q, double up) { const double w0 = lineW(s) + .5 * stroke(s) + .0006, w1 = std::max(w0 + .001, mix(.50, .44, ramp(.2, .6, s)) * wide(s)), d0 = lift(s, .0098), d1 = std::max(d0 + .0015, .90 * deep(s)); V N; const V p = on(s, mix(w0, w1, q), mix(d0, d1, 1 - std::pow(1 - q, 2.4)), &N); return p + N * up; };
    { Msh m; const int N = c.lod == 0 ? 120 : c.lod == 1 ? 50 : 10, K = c.lod < 2 ? 9 : 3; sheet(m, N + 1, K + 1, [&](int i, int j) { return blade(mix(.035, .955, double(i) / N), double(j) / K, 0); }, [&](int, int) { return dark; }); outward(m, 0);
      if (c.lod < 2) { std::vector<V> p; for (int i = 0; i <= N; ++i) p.push_back(blade(mix(.06, .90, double(i) / N), 1, .0004)); tube(m, p, .0010, 6, bronze, false, 2); }
      if (c.lod < 2) { std::vector<V> p; for (int i = 0; i <= N; ++i) p.push_back(blade(mix(.10, .80, double(i) / N), .46, .0001)); tube(m, p, .00045, 5, black, false, 0); }
      both(c, "Headlamp_Housing", m, 40, PK_STATIC, RG_HEADLAMPS); }
    { Msh m; const int N = c.lod < 2 ? 90 : 10; sheet(m, N + 1, 2, [&](int i, int j) { const double s = mix(.02, .97, double(i) / N); return on(s, j ? lineW(s) - .5 * stroke(s) - .0004 : std::min(.0045, .2 * wide(s)), lift(s, j ? .0098 : .0086)); }, [&](int, int) { return black; }); outward(m, 0); both(c, "Headlamp_Housing", m, 40, PK_STATIC, RG_HEADLAMPS); }
    // fins across the outer half, a comb for the eye between the optics
    if (c.lod < 2) { Msh m; const int N = c.lod ? 34 : 68; for (int k = 0; k < N; ++k) { const double s = mix(.10, .86, (k + .5) / N), W = wide(s), D = deep(s), w0 = .52 * W, w1 = W - std::min(.012, .2 * W), t = .0006 / L; if (w1 - w0 < .006) continue; const int b = int(m.P.size()), K = 5; const size_t f0 = m.F.size(); const auto crest = [&](double q) { return mix(D * .98, D * mix(.62, .40, q), std::pow(q, .55)); }; bool hit = false; for (int j = 0; j <= K; ++j) hit |= inBarrel(on(s, mix(w0, w1, double(j) / K), crest(double(j) / K)), .001); if (hit) continue;
        for (int j = 0; j <= K; ++j) { const double q = double(j) / K, w = mix(w0, w1, q), top = crest(q); m.v(on(s - t, w, D)); m.v(on(s - t, w, top)); m.v(on(s + t, w, top)); m.v(on(s + t, w, D)); }
        for (int j = 0; j < K; ++j) for (int e = 0; e < 3; ++e) m.quad(b + 4 * j + e, b + 4 * j + e + 1, b + 4 * j + 5 + e, b + 4 * j + 4 + e, bezel); outward(m, f0); }
      both(c, "Headlamp_Housing", m, 20, PK_STATIC, RG_HEADLAMPS); }
    // light lines: a row of cut prisms with a bright core. The stroke along the bonnet, a finer one along the wing for the indicator
    auto prisms = [&](double s0, double s1, double pitch, const std::function<double(double)>& at, double d, const std::function<double(double)>& w, int body, int core, const char* name) {
        Msh m; if (c.lod < 2) { const int N = std::max(4, int((s1 - s0) * L / (pitch * (c.lod ? 2 : 1))));
            for (int k = 0; k < N; ++k) { const double a = mix(s0, s1, (k + .05) / N), e = mix(s0, s1, (k + .95) / N); const int b = int(m.P.size()); const size_t f0 = m.F.size();
                for (int q = 0; q < 2; ++q) { const double s = q ? e : a, h = .5 * w(s), D = lift(s, d), foot = D + mix(.0085, .0030, ramp(.70, .82, s)); m.v(on(s, at(s) - h, foot)); m.v(on(s, at(s) - h, D + .0013)); m.v(on(s, at(s) - .30 * h, D)); m.v(on(s, at(s) + .30 * h, D)); m.v(on(s, at(s) + h, D + .0013)); m.v(on(s, at(s) + h, foot)); }
                for (int j = 0; j < 5; ++j) m.quad(b + j, b + j + 1, b + j + 7, b + j + 6, body); outward(m, f0); const size_t f1 = m.F.size(); for (int q = 0; q < 2; ++q) { const int r = b + 6 * q; for (int j = 1; j < 5; ++j) { if (q) m.tri(r, r + j, r + j + 1, body); else m.tri(r, r + j + 1, r + j, body); } } (void)f1; } }
        std::vector<V> p, N; for (int i = 0; i <= n; ++i) { const double s = mix(s0, s1, double(i) / n); V q; p.push_back(on(s, at(s), lift(s, d) - (c.lod < 2 ? .0005 : .0), &q)); N.push_back(q); }
        bar(m, p, N, [&](double t) { return (c.lod < 2 ? .30 : 1.0) * w(mix(s0, s1, t)); }, c.lod < 2 ? .0011 : .012, core, core, c.lod == 0 ? 3 : 2, .8); both(c, name, m, 24, PK_STATIC, RG_HEADLAMPS); };
    prisms(.030, .925, .0072, lineW, .0088, stroke, cell, drl, "Lamp_DRL");
    prisms(.12, .90, .0100, [&](double s) { return wide(s) - std::min(.30 * wide(s), .0098); }, .0098, [](double s) { return .0022 + .0016 * std::sin(PI * clamp01((s - .12) / .78)); }, turn, turn, "Lamp_Turn_Front");
    // optics: finned metal barrels, a bronze rim, a solid lens
    Msh body, bulb0, bulb1;
    for (auto& q : seats) { const double r = q.r; const V o = q.o, sd = q.sd, up = q.up; const Chart ch = [=](double a, double b, double z) { return o + sd * a + up * b + ax * z; };
        const int seg = c.seg(64, 12); std::vector<P2> pr; std::vector<int> mt; auto to = [&](double R, double z, int m) { pr.push_back({R, z}); mt.push_back(m); };
        to(0, -.118, alu); to(.34 * r, -.112, alu); to(.60 * r, -.092, alu); if (c.lod < 2) { to(.78 * r, -.066, alu); for (int k = 0; k < 6; ++k) { const double z = -.060 + k * .0074; to(.84 * r, z, black); to(1.00 * r, z + .0004, alu); to(1.00 * r, z + .0034, alu); to(.84 * r, z + .0038, black); } } else to(1.0 * r, -.060, alu);
        to(.90 * r, -.0140, alu); to(1.02 * r, -.0120, alu); to(1.04 * r, -.0095, bronze); to(1.04 * r, -.0022, bronze); to(1.015 * r, 0, bronze); to(.965 * r, 0, bronze); to(.945 * r, -.0018, black); to(.90 * r, -.0075, black); to(.865 * r, -.0082, chrome); to(.835 * r, -.0066, chrome); to(.815 * r, -.0084, black); to(.80 * r, -.0130, black); to(0, -.0130, black); mt.pop_back();
        turned(body, ch, pr, seg, mt, true);
        std::vector<P2> dome; const int K = c.lod == 0 ? 12 : 6; for (int k = 0; k <= K; ++k) { const double a = .5 * PI * k / K; dome.push_back({.80 * r * std::cos(a), -.0100 + .40 * r * std::sin(a)}); } dome.back().x = 0; turned(q.kind < 2 ? bulb0 : bulb1, ch, dome, seg, {q.kind < 2 ? lowb : high}, false);
    }
    for (Msh* m : {&bulb0, &bulb1}) if (!m->F.empty()) m->towards(0, ax);
    // the maker's name along the blade
    if (c.lod == 0) for (int side = 0; side < 2; ++side) { Msh m; const double s0 = .36, way = side ? -1 : 1; script::write(m, [&](double x, double y, double z) { const double s = s0 + way * x / L, w = .5 * wide(s) - lineW(s); V p = blade(s, .22 - y / std::max(.01, w), .0002 + z); if (side) p.x = -p.x; return p; }, "VALTORRE", 0, 0, .0044, .0002, alu, .10, .60); put(c.part(side ? "Headlamp_Housing_R" : "Headlamp_Housing_L"), m, 60, false, RG_HEADLAMPS); }      // each side reads the right way for someone in front of the car
    both(c, "Headlamp_Housing", body, 28, PK_STATIC, RG_HEADLAMPS); both(c, "Lamp_Low", bulb0, 60, PK_STATIC, RG_HEADLAMPS); both(c, "Lamp_High", bulb1, 60, PK_STATIC, RG_HEADLAMPS); (void)well; (void)proj;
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
    // the housing: a dark trough whose floor is cut into even flutes; the frame closes it at both rims
    { Msh m; const int N = c.lod == 0 ? 260 : c.lod == 1 ? 130 : 20; const double pi2 = 2 * PI; const double tw = lo.L() / .0095;
      sheet(m, N + 1, 7, [&](int i, int j) { static const double w[7] = {0, .05, .13, .5, .87, .95, 1}, d[7] = {.004, .010, 1, 1.12, 1, .010, .004}; const double s = .985 * i / N, D = mix(.030, .040, ramp(.4, .7, s)) * (1 - .6 * ramp(.86, 1, s)); (void)pi2; (void)tw; return on(s, w[j], d[j] < .5 ? d[j] : D * d[j]); }, [&](int, int j) { return j == 0 || j == 5 ? frame : tray; });
      double o = 0; for (auto& f : m.F) o += dot(cross(m.P[size_t(f[1])] - m.P[size_t(f[0])], m.P[size_t(f[2])] - m.P[size_t(f[0])]), back); if (o < 0) m.flip(0); merged(c, "Taillamp_Housing", m, 40, PK_STATIC, RG_TAILLAMPS); }
    auto high = [&](double s) { return len(up.at(s) - lo.at(s)); };
    auto run = [&](double s0, double s1, double w, double d, double h, const std::function<double(double)>& wd, int lit, const char* name) { Msh m; std::vector<V> p, N; for (int i = 0; i <= n; ++i) { const double s = mix(s0, s1, double(i) / n); V q; p.push_back(on(s, w, d, &q)); N.push_back(q); } bar(m, p, N, wd, h, lit, tray, c.lod == 0 ? 6 : c.lod == 1 ? 4 : 2); merged(c, name, m, 50, PK_STATIC, RG_TAILLAMPS); };
    run(0, .97, .60, .0065, .010, [&](double t) { const double s = .97 * t; return std::min(.34 * high(s), mix(.0032, .0125, ramp(.35, .62, s)) * (1 - .82 * ramp(.70, 1, s))); }, light, "Tail_Light");
    // blades all the way round, one pitch, one shape: they stand upright in the middle and lean into the corner. Above the light line they are dark, below it they carry the brake light
    auto blades = [&](double w0, double w1, double d, double half, int body, int edge, const char* name, double from) { Msh m; const double pitch = c.lod == 0 ? .0125 : c.lod == 1 ? .025 : .075; const int N = int(lo.L() * .955 / pitch), K = c.lod == 0 ? 6 : 3;
        for (int k = 0; k < N; ++k) { const double s = .955 * (k + .5) / N; if (s < from) continue; const size_t f0 = m.F.size(); const int b0 = int(m.P.size()); const double lean = mix(.0, .016, ramp(.25, .75, s));
            for (int e = 0; e <= K; ++e) { const double q = double(e) / K, w = mix(w0, w1, q), sag = d + .006 * std::pow(std::fabs(2 * q - 1), 3); V N0; const V p = on(std::min(.984, s + lean * (w - .5)), w, sag, &N0), t = unit(on(std::min(.984, s + .004), w, sag) - p); const double dp = .014 * (1 - .6 * ramp(.86, 1, s)); m.v(p - N0 * dp - t * half); m.v(p - N0 * .0011 - t * half); m.v(p - t * (half * .35)); m.v(p + t * (half * .35)); m.v(p - N0 * .0011 + t * half); m.v(p - N0 * dp + t * half); }
            for (int e = 0; e < K; ++e) for (int j = 0; j < 5; ++j) m.quad(b0 + 6 * e + j, b0 + 6 * e + j + 1, b0 + 6 * e + 7 + j, b0 + 6 * e + 6 + j, j == 2 || j == 1 || j == 3 ? edge : body);
            m.outward(f0); }
        if (!m.F.empty()) merged(c, name, m, 40, PK_STATIC, RG_TAILLAMPS); };
    blades(.09, .35, .0165, .0014, c.lod < 2 ? tray : brake, brake, "Tail_Brake", .19); if (c.lod < 2) blades(.68, .92, .0150, .0010, tray, frame, "Taillamp_Housing", 0);
    // indicator and reversing light sit in their own metal cups, each with a ribbed glass
    auto cup = [&](double s0, double s1, double w, double half, int lit, const char* name) { if (c.lod > 1) { run(s0, s1, w, .0100, .010, [&](double) { return 2 * half; }, lit, name); return; }
        // the cup is a closed ring round an oval: rim, bright wall, floor; the glass a cushion with round flutes
        Msh m, g; const double run2 = .5 * (s1 - s0) * lo.L(), mid = .5 * (s0 + s1); const auto at = [&](double x, double y, double z) { const double s = mid + x / lo.L(); return on(s, w + y / high(s), z); };
        const int arc = c.lod == 0 ? 7 : 4, flat = c.lod == 0 ? std::max(6, int(run2 / .006)) : 12, N = 4 * arc + 2 * flat;
        const auto oval = [&](int i, double grow) { const double r = half + grow, c0 = run2 - half; const auto turn = [&](double a) { return P2{r * std::cos(a), r * std::sin(a)}; }; if (i < 2 * arc) { const P2 p = turn(-.5 * PI + PI * i / (2 * arc)); return P2{c0 + p.x, p.y}; } i -= 2 * arc; if (i < flat) return P2{mix(c0, -c0, double(i) / flat), r}; i -= flat; if (i < 2 * arc) { const P2 p = turn(.5 * PI + PI * i / (2 * arc)); return P2{-c0 + p.x, p.y}; } i -= 2 * arc; return P2{mix(-c0, c0, double(i) / flat), -r}; };
        { static const double gr[6] = {.0016, .0014, .0006, 0, -.0004, -.0012}, z[6] = {.0175, .0074, .0066, .0072, .0140, .0140}; sheet(m, N + 1, 6, [&](int i, int j) { const P2 p = oval(i % N, gr[j] * (half / .005)); return at(p.x, p.y, z[j]); }, [&](int, int j) { return j == 3 ? chrome : j == 4 ? tray : frame; }); }
        { const int R = std::max(6, int(2 * run2 / .0034)), F = c.lod == 0 ? 4 : 2, X = c.lod == 0 ? 8 : 4; sheet(g, R * F + 1, X + 1, [&](int i, int j) { const double q = double(i) / (R * F), x = mix(-run2, run2, q) * .985, y = mix(-1.0, 1.0, double(j) / X), e = clamp01((run2 - std::fabs(x)) / half), h = half * std::sqrt(std::max(.02, 1 - (1 - e) * (1 - e))) * .97, f = std::fabs(std::sin(PI * R * q)); return at(x, y * h, .0094 + .0026 * y * y + .0010 * (1 - f) + .0020 * std::pow(1 - e, 3)); }, [&](int, int) { return lit; }); }
        for (Msh* k : {&m, &g}) { V N1; on(.5 * (s0 + s1), .5, 0, &N1); double o = 0; for (auto& f : k->F) o += dot(cross(k->P[size_t(f[1])] - k->P[size_t(f[0])], k->P[size_t(f[2])] - k->P[size_t(f[0])]), N1); if (o < 0) k->flip(0); }
        merged(c, "Taillamp_Housing", m, 35, PK_STATIC, RG_TAILLAMPS); merged(c, name, g, 50, PK_STATIC, RG_TAILLAMPS); };
    cup(.022, .165, .29, .0056, white, "Tail_Reverse"); cup(.300, .640, .425, .0021, amber, "Tail_Turn");
    { const V q = on(.62, .5, .02); for (int sd = 0; sd < 2; ++sd) c.out.sockets.push_back({sd ? "SKT_Light_Taillamp_R" : "SKT_Light_Taillamp_L", {float(sd ? -q.x : q.x), float(q.y), float(q.z)}}); }
}
void lamps(Car& c) { headlamp(c); taillamp(c); }
}  // namespace vg::lev
