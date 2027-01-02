// vk_hand_door.cpp - what makes a door card and a dash deep instead of printed on: pockets one can reach into, a channel with its blades, a pull cup.
//
//   cep NET [parca=Door_F] [boy=.14/.16/.12] [derin=.052] [kalin=.0055] [dolgun=.55] [uc=.035] [sise=z[/out[/half width]]] [mal=..] [ic=MAT] [cita=MAT] : z y | z y ...
//          an open pocket on a sheet seen from the side: the points are its upper edge from front to rear, `boy` its height below that edge at even steps, `derin` how far the edge stands off the sheet.
//          dolgun: 0 a straight wall, 1 a full belly;  uc: over this length its ends run back into the sheet;  sise: a place for a bottle, where the wall swells further out;  cita: a thin bead on the edge
//   lamel NET x=a/b|z=a/b t=lo/hi [adim=.011] [boy=.012] [kalin=.0014] [egim=12] [mal=..] [cubuk=MAT [cubukt=.5] [cubukr=.0022]] [topuz=MAT]
//          blades of an air vent standing in a channel of a sheet, one behind the other along it; cubuk: the bar that runs across them, topuz: a small grip on it at its middle
//   kulpcuk NET (place) [olcu=.110/.040] [derin=.030] [mal=..] [cerceve=MAT] [kol=MAT]       door opener: a sunk cup with a bevelled frame and a hinged lever in it
#include "vk_hand.h"
#include <algorithm>
#include <cmath>

namespace vg::hand {
namespace {
constexpr float RGI = RG_INTERIOR;
double along(const std::vector<double>& k, double t, double def) { if (k.empty()) return def; if (k.size() == 1) return k[0]; const double x = clamp01(t) * double(k.size() - 1); const size_t i = std::min(k.size() - 2, size_t(x)); return mix(k[i], k[i + 1], ramp(0, 1, x - double(i))); }
}  // namespace

void doorPocket(Car& c, const Item& it) {
    const Net& n = sheetOf(c, it.name); if (!n.nu) { c.fail(it, "yüzey yok: " + it.name); return; } if (it.pt.size() < 2) { c.fail(it, "iki nokta gerekir"); return; }
    Net smooth = n; smooth.relief.clear(); std::vector<V> k; for (auto& p : it.pt) k.push_back({p[0], p.size() > 1 ? p[1] : 0, 0}); Line l; l.build(k, false, false);
    const double L = l.end(), deep = it.num("derin", .052), th = it.num("kalin", .0055), belly = it.num("dolgun", .55), run = it.num("uc", .035); const auto tall = it.list("boy"); const bool flask = it.has("sise"); const double fz = it.num("sise", 0), fo = it.num("sise", .022, 1), fw = it.num("sise", .060, 2);
    const int mat = c.m(it, "mal", "Dash_Plastic"), in = c.m(it, "ic", "Carpet"), I = c.seg(72, 14), J = c.seg(18, 6), R = c.lod ? 3 : 7;
    const auto rise = [&](double s, double t, double z) {      // t 0 at the foot, 1 at the edge
        const double e = clamp01(std::min(s, 1 - s) * L / run), end = std::sqrt(std::max(0.0, 1 - (1 - e) * (1 - e))), up = mix(t, std::sqrt(std::max(0.0, 1 - (1 - t) * (1 - t))), belly), g = (z - fz) / fw; return (deep + (flask ? fo * std::exp(-g * g) * ramp(0, .5, t) : 0)) * up * end; };
    std::vector<V> foot, norm; P2 g{.5 * (n.nu - 1), .6 * (n.nv - 1)}; bool miss = false;
    for (int i = 0; i <= I; ++i) { const double s = double(i) / I; const V p = l.at(L * s); const double h = along(tall, s, .14); for (int j = 0; j <= J; ++j) { const double t = double(j) / J; P2 q = g; if (!n.find(0, {p.x, p.y - h * (1 - t)}, q.x, q.y)) { miss = true; q = g; } g = q; foot.push_back(n.at(q.x, q.y)); norm.push_back(smooth.normal(q.x, q.y)); } g.x = std::min(double(n.nu - 1), std::max(0.0, g.x)); }
    if (miss) { c.fail(it, "cep yüzeyin dışına taşıyor"); return; }
    const auto F = [&](int i, int j) { return foot[size_t(i * (J + 1) + j)]; }; const auto N = [&](int i, int j) { return norm[size_t(i * (J + 1) + j)]; }; Msh m;
    // outer wall, rolled edge, inner wall down to where it meets the sheet
    const int W = J + 1 + R + J; const size_t f0 = m.F.size();
    sheet(m, I + 1, W, [&](int i, int w) {
        const double s = double(i) / I, z = F(i, J).z; if (w <= J) { const double t = double(w) / J; return F(i, w) + N(i, w) * (rise(s, t, z) - (w ? 0 : .0025)); }
        const V o = F(i, J), u = N(i, J), up = unit(F(i, J) - F(i, J - 1)); const double h = rise(s, 1, z), r = .5 * std::min(th, h); if (w <= J + R) { const double a = PI * (w - J) / R; return o + u * (h - r + r * std::cos(a)) + up * (r * std::sin(a)); }
        const int j = J - (w - J - R); return F(i, j) + N(i, j) * std::max(-.0015, rise(s, double(j) / J, z) - 2 * r); }, [&](int, int w) { return w < J + R ? mat : in; });
    { double o = 0; for (size_t q = f0; q < m.F.size(); ++q) { const int w = m.F[q][0] % W; if (w >= J) continue; const V a = m.P[size_t(m.F[q][0])]; o += dot(cross(m.P[size_t(m.F[q][1])] - a, m.P[size_t(m.F[q][2])] - a), N(std::min(I, m.F[q][0] / W), std::min(J, w))); } if (o < 0) m.flip(f0); }
    if (it.has("cita") && c.lod < 3) { std::vector<V> p; for (int i = 1; i < I; ++i) { const double s = double(i) / I; p.push_back(F(i, J) + N(i, J) * std::max(.0, rise(s, 1, F(i, J).z) - .25 * th) + unit(F(i, J) - F(i, J - 1)) * (.42 * th)); } tube(m, p, it.num("citar", .0013), c.lod ? 4 : 8, c.m(it, "cita", "Dash_Metal")); }
    if (!c.lod && it.has("dikis")) { std::vector<V> p; for (int i = 2; i < I - 1; ++i) { const double s = double(i) / I, t = 1 - .012 / std::max(.03, along(tall, s, .14)); const int j = std::min(J - 1, int(t * J)); const double w = t * J - j; const V o = F(i, j) * (1 - w) + F(i, j + 1) * w, u = N(i, j); p.push_back(o + u * (rise(s, t, o.z) + .0004)); } sewn(m, p, N(I / 2, J - 1), .0046, .00034, c.mat("Dash_Thread")); }
    Item own = it; if (!it.has("tek") && !it.has("sol") && !it.has("sag")) own.key["iki"] = "1"; emit(c, own, "Interior", m, 50, RGI);
}

void slats(Car& c, const Item& it) {
    const Net& n = sheetOf(c, it.name); if (!n.nu) { c.fail(it, "yüzey yok: " + it.name); return; } if (c.lod > 2) return; const char ax = it.has("z") ? 'z' : 'x'; const std::string key(1, ax); const double a = it.num(key, 0), b = it.num(key, .1, 1), t0 = it.num("t", 0), t1 = it.num("t", 1, 1), step = it.num("adim", .011) * (c.lod ? 2 : 1), tall = it.num("boy", .012), th = .5 * it.num("kalin", .0014), lean = std::tan(it.num("egim", 12) * PI / 180); const int mat = c.m(it, "mal", "Dash_Gloss"); Msh m;
    const int K = std::max(1, int(std::fabs(b - a) / step)), J = 7; const double v0 = rowAt(c, it.name, t0), v1 = rowAt(c, it.name, t1), tm = .5 * (t0 + t1);
    const auto place = [&](double x, double t, double h, V* nn) { const double u = stationAt(c, it.name, ax, x, tm) * (n.nu - 1); const double v = mix(v0, v1, t); V N = n.normal(u, .5 * (v0 + v1)); if (nn) *nn = N; return n.at(u, v) + N * h; };
    for (int i = 0; i < K; ++i) { const double x = mix(a, b, (i + .5) / K), sg = b > a ? 1 : -1; V N; const V mid = place(x, .5, 0, &N), nx = place(x + .004 * sg, .5, 0, nullptr); const V w = unit(nx - mid); const size_t f0 = m.F.size(); const int r0 = int(m.P.size());
        for (int j = 0; j <= J; ++j) { const V p = place(x, double(j) / J, 0, nullptr), q = mid + N * (dot(p - mid, N)) ; (void)q; const V foot = p - N * .003, head = mid + (p - mid) - N * dot(p - mid, N) + N * tall + w * (tall * lean); m.v(foot - w * th); m.v(head - w * th); m.v(head + w * th); m.v(foot + w * th); }
        for (int j = 0; j < J; ++j) for (int e = 0; e < 3; ++e) m.quad(r0 + 4 * j + e, r0 + 4 * j + e + 1, r0 + 4 * j + 5 + e, r0 + 4 * j + 4 + e, mat); m.quad(r0, r0 + 1, r0 + 2, r0 + 3, mat); m.quad(r0 + 4 * J + 3, r0 + 4 * J + 2, r0 + 4 * J + 1, r0 + 4 * J, mat); m.outward(f0); }
    if (it.has("cubuk")) { const double q = it.num("cubukt", .5); std::vector<V> p; const int S = c.seg(36, 8); for (int i = 0; i <= S; ++i) { V N; p.push_back(place(mix(a, b, double(i) / S), q, tall + .0012, &N)); } tube(m, p, it.num("cubukr", .0022), c.lod ? 6 : 10, c.m(it, "cubuk", "Dash_Metal"));
        if (it.has("topuz")) { V N; const V o = place(.5 * (a + b), q, tall + .0016, &N), o2 = place(.5 * (a + b) + .003, q, tall + .0016, nullptr); const V w = unit(o2 - o); plate(m, plane(o, w, cross(N, w)), rrect(.020, .0095, .003, c.lod ? 2 : 5), -.003, .0042, .0014, 3, c.m(it, "topuz", "Dash_Metal"), c.m(it, "topuz", "Dash_Metal"), .0006, 1, true); } }
    Item own = it; if (!it.has("tek") && !it.has("sol") && !it.has("sag")) own.key["iki"] = "1"; emit(c, own, "Interior", m, 40, RGI);
}

void openerCup(Car& c, const Item& it, const Spot& s) {
    const double W = it.num("olcu", .110), H = it.num("olcu", .042, 1), deep = it.num("derin", .024); const int mat = c.m(it, "mal", "Dash_Plastic"), ring = c.m(it, "cerceve", "Dash_Metal"), arm = c.m(it, "kol", "Dash_Metal"), dark = c.mat("Panel_Gap"); const int k = c.lod ? 3 : 9; const Chart& q = s.ch; Msh m;
    // the frame stands on the card; its opening is as deep as the card allows: the dish is drawn a little proud so nothing cuts through the door
    const double up = it.num("yuk", .010); const auto o = rpoly({{-.5 * W, -.36 * H, .3 * H}, {.44 * W, -.5 * H, .36 * H}, {.5 * W, .34 * H, .36 * H}, {-.44 * W, .5 * H, .3 * H}}, k), in = inset(o, .0042); bezel(m, q, o, in, -.004, up, up - deep, .0016, ring, mat);
    // lever: hinged at the front, standing out towards the hand at the rear
    std::vector<V> p; std::vector<double> w; const int N = c.seg(22, 8); for (int i = 0; i <= N; ++i) { const double t = double(i) / N; p.push_back(q(mix(.40 * W, -.36 * W, t), .02 * H, up - .0095 + .0085 * std::sin(PI * (.12 + .60 * t)))); w.push_back(1.0 - .22 * t); } sweep(m, p, s.up, rrect(.0052, .56 * H, .0022, c.lod ? 2 : 4), [&](int i) { return w[size_t(i)]; }, arm, false, 2); (void)dark;
    Item own = it; emit(c, own, "Door_F", m, 42, RGI);
}
}  // namespace vg::hand
