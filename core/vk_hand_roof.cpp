// vk_hand_roof.cpp - what hangs over the heads: a moulded roof lining of one piece and the things let into it.
//
//   tavan_kalip NAME [on=on_ust] [arka=arka_ust] [hat=ray] [pay=.024] [ara=.020] [kenar=.030] [bas=.020] [dolu=.20]
//          the lining as a sheet of the page: features kenar 0, dudak 1, yan 2, orta 3 from the rail to the middle, stations 0 .. 1 from the screen to the back glass. Its rim turns up and
//          vanishes behind the lining of the frames (tavan). pay: how far it hangs under the roof; ara: how far it stays behind the lines of the glass; kenar: behind the rail; dolu: how much further the middle hangs down
//          towards the edges (a full, slightly hollow panel).  After that bant, pres (bak=alt: a well for a visor or a console), cita, dikis, tut and every place ag=NAME work on it as on any sheet
//   golgelik NAME x=.36 z=-.05 olcu=.36/.15 [yuk=.006] [kalin=.017] [mal=..] [arka=MAT] [kol=MAT]      sun visor in its well: soft body, sewn edge, lid of its looking glass, arm and clip
//   okuma [olcu=.150/.200] [mal=..] [mercek=MAT] [cerceve=MAT] (place, ag=NAME)            reading lamps with their switches, microphone, call button
//   kanca [mal=..] (place)                                                                  coat hook
#include "vk_hand.h"
#include <algorithm>
#include <cmath>

namespace vg::hand {
namespace {
constexpr float RGI = RG_INTERIOR;
// z of a drawn line over x, both given left of the middle
std::function<double(double)> lineOver(Car& c, const Item& it, const std::string& name, bool& ok) {
    const Curve* k = c.line(name); if (!k) { c.fail(it, "çizgi yok: " + name); ok = false; return [](double) { return 0.0; }; }
    std::vector<P2> p; for (auto& q : c.space(*k)) p.push_back({std::fabs(q.x), q.z});
    std::sort(p.begin(), p.end(), [](P2 a, P2 b) { return a.x < b.x; });
    return [p](double x) { for (size_t i = 0; i + 1 < p.size(); ++i) if (x <= p[i + 1].x) return mix(p[i].y, p[i + 1].y, clamp01((x - p[i].x) / std::max(1e-9, p[i + 1].x - p[i].x))); return p.back().y; };
}
// a point of the sheet under (x, z), without what is pressed into it
struct Under { Net n; P2 g; explicit Under(const Net& s) : n(s), g{.5 * (s.nu - 1), .7 * (s.nv - 1)} { n.relief.clear(); }
    V at(double x, double z, V* nrm) { double u = g.x, v = g.y; if (!n.find(2, {std::max(.0005, x), z}, u, v)) { u = g.x; v = g.y; } g = {u, v}; if (nrm) *nrm = n.normal(u, v); return n.at(u, v); } };
}  // namespace

void roofSheet(Car& c) {
    for (auto* i : c.all("tavan_kalip")) {
        const Item& it = *i; const Net& C = c.net["kabin"]; bool ok = true; const auto zf = lineOver(c, it, it.str("on", "on_ust"), ok), zb = lineOver(c, it, it.str("arka", "arka_ust"), ok); if (!ok) continue;
        const int rail = c.row1("kabin", it.str("hat", "ray")); if (rail < 0) { c.fail(it, "hat yok: " + it.str("hat", "ray")); continue; }
        std::vector<P2> r; for (int k = 0; k <= 4 * (C.nu - 1); ++k) { const V p = C.at(k / 4.0, rail); r.push_back({p.z, p.x}); } const auto xr = [&](double z) { double best = 9, x = .55; for (auto& q : r) if (std::fabs(q.x - z) < best) { best = std::fabs(q.x - z); x = q.y; } return x; };
        const double pay = it.num("pay", .024), gap = it.num("ara", .020), rim = it.num("kenar", .030), lip = it.num("bas", .020), full = it.num("dolu", .20), top = it.num("ust", .012);
        Sheet s; s.f = {{"kenar", .004}, {"dudak", .006}, {"yan", 0}, {"orta", 0}}; s.v1 = MIRROR; s.dense = 52; s.taut = .5;
        P2 g{.45 * (C.nu - 1), .8 * (C.nv - 1)}; const std::vector<double> T{0, .035, .16, .34, .52, .70, .86, .970, 1}; double L = zf(0) - zb(0);
        for (size_t k = 0; k < T.size(); ++k) {
            const double t = T[k], edge = std::min(t, 1 - t) * L; const auto z = [&](double x) { return mix(zf(x) - gap, zb(x) + gap, t); };
            double x = .5; for (int q = 0; q < 8; ++q) x = xr(z(x)) - rim;
            std::vector<V> row; for (int f = 0; f < 4; ++f) {
                const double w = f == 0 ? x : f == 1 ? x - lip : f == 2 ? .60 * x : .0006, d = z(w); P2 q = g; if (!C.find(2, {w, d}, q.x, q.y)) { c.fail(it, "tavan tutmuyor: x " + std::to_string(w) + " z " + std::to_string(d)); q = g; } g = q;
                const V p = C.at(q.x, q.y), N = C.normal(q.x, q.y); const double low = f == 0 || k == 0 || k + 1 == T.size() ? top : pay + full * .03 * (1 - ramp(0, .22, std::min(edge, x - w)));      // round the rim it hangs a little lower than in the middle
                V o = p - N * low; if (f == 3) o.x = 0; row.push_back(o); }
            s.st.push_back("t" + std::to_string(k)); s.at.push_back(row); s.crown.push_back(std::vector<double>(4, 0)); s.r.push_back({.004, .006, 0, 0}); s.close.push_back(1);
        }
        c.D.sheet[it.name] = s;
    }
}

void sunVisor(Car& c, const Item& it) {
    const Net& S = sheetOf(c, it.name); if (!S.nu) { c.fail(it, "yüzey yok: " + it.name); return; }
    Under w(S); const double X = it.num("x", .36), Z = it.num("z", -.05), W = it.num("olcu", .36), H = it.num("olcu", .15, 1), up = it.num("yuk", .006), th = it.num("kalin", .017); const int mat = c.m(it, "mal", "Headliner_Suede"), back = c.m(it, "arka", "Headliner_Suede"), arm = c.m(it, "kol", "Dash_Plastic"), dark = c.mat("Panel_Gap");
    // seen from below: a to the outside of the car, b to the rear; h towards the cabin
    const Chart ch = [&](double a, double b, double h) { V N; const V p = w.at(X + a, Z - b, &N); return p + N * (up + h); };
    const int k = c.lod ? 4 : 10; const auto o = rpoly({{-.5 * W, 0, .016}, {.5 * W, 0, .016}, {.5 * W, H, .034}, {-.5 * W, H, .034}}, k); Msh m;
    const int R = c.lod == 0 ? 9 : 4; std::vector<std::vector<P2>> ring; std::vector<double> hh; for (int i = 0; i <= R; ++i) { const double q = PI * i / R; ring.push_back(inset(o, .5 * th * (1 - std::sin(q)))); hh.push_back(-.5 * th * std::cos(q)); }
    { const size_t f0 = m.F.size(); const int b = int(m.P.size()), n = int(o.size()); for (int i = 0; i <= R; ++i) for (auto& p : ring[size_t(i)]) m.v(ch(p.x, p.y, hh[size_t(i)])); for (int i = 0; i < R; ++i) for (int j = 0; j < n; ++j) m.quad(b + i * n + j, b + i * n + (j + 1) % n, b + (i + 1) * n + (j + 1) % n, b + (i + 1) * n + j, mat);
      // both faces, a little fuller in the middle
      for (int side = 0; side < 2; ++side) { const auto& e = ring[size_t(side ? R : 0)]; const int K = c.lod ? 2 : 5; P2 mid{0, .5 * H}; int last = b + (side ? R : 0) * n; for (int q = 1; q < K; ++q) { const double t = double(q) / K; const int r0 = int(m.P.size()); for (auto& p : e) { const P2 x = mix(p, mid, t); m.v(ch(x.x, x.y, hh[size_t(side ? R : 0)] + (side ? 1 : -1) * .0022 * (1 - (1 - t) * (1 - t)))); } for (int j = 0; j < n; ++j) m.quad(last + j, last + (j + 1) % n, r0 + (j + 1) % n, r0 + j, side ? mat : back); last = r0; } const int t = m.v(ch(mid.x, mid.y, hh[size_t(side ? R : 0)] + (side ? .0022 : -.0022))); for (int j = 0; j < n; ++j) m.tri(last + j, last + (j + 1) % n, t, side ? mat : back); }
      m.outward(f0); }
    const double face = .5 * th + .0022;
    if (c.lod < 2) {      // the sewn edge, the lid of the looking glass
        std::vector<V> e; for (auto& p : inset(o, .0085)) e.push_back(ch(p.x, p.y, .5 * th * .86 + .0012)); V N; w.at(X, Z - .5 * H, &N); if (!c.lod) sewn(m, e, N, .0044, .00030, c.m(it, "iplik", "Dash_Thread"), true);
        const Chart q = [&](double a, double b, double h) { return ch(-a, .52 * H - b, face - .0006 + h); }; plate(m, q, rrect(.170, .088, .010, k), -.002, .0030, .0014, 2, arm, arm, .0006, 2); { std::vector<P2> g; const auto r = rrect(.1725, .0905, .011, k); for (size_t i = 0; i < r.size(); ++i) { const P2 u = r[i], v = r[(i + 1) % r.size()]; const int K = std::max(1, int(std::ceil(len(v - u) / .012))); for (int j = 0; j < K; ++j) g.push_back(mix(u, v, double(j) / K)); } line(m, q, g, .0016, .0008, dark, true); }      // in short steps: it follows the bow of the visor plate(m, shifted(q, 0, -.0345, .0028), rrect(.030, .0045, .002, 3), 0, .0016, .0008, 1, dark, arm);
    }
    {      // arm at the outer front corner, clip at the inner one
        V N; const V p = w.at(X + .5 * W - .004, Z + .004, &N); const V a = ch(.5 * W - .055, .0125, 0), b = ch(.5 * W + .012, .0125, 0); std::vector<V> t{a, a * .4 + b * .6, b, p + N * (up + .002)}; tube(m, spline(t, 5), .0042, c.lod ? 6 : 12, arm); plate(m, facing(p + N * .0005, N), rrect(.036, .050, .012, k), -.004, .0065, .003, 2, arm, arm);
        const V p2 = w.at(X - .5 * W - .010, Z - .012, &N); plate(m, facing(p2 + N * .0005, N), rrect(.022, .034, .008, k), -.004, .0145, .004, 2, arm, arm); tube(m, {ch(-.5 * W + .020, .0125, 0), ch(-.5 * W - .012, .0125, 0)}, .0036, c.lod ? 6 : 10, arm);
    }
    merged(c, "Interior", m, 50, PK_STATIC, RGI);
}

void readingLamp(Car& c, const Item& it, const Spot& s) {
    const double W = it.num("olcu", .150), H = it.num("olcu", .205, 1), up = .0125; const int mat = c.m(it, "mal", "Dash_Plastic"), lens = c.m(it, "mercek", "Lamp_DRL_Off"), ring = c.m(it, "cerceve", "Dash_Metal"), key = c.m(it, "tus", "Dash_Gloss"), dark = c.mat("Panel_Gap"), white = c.mat("Dash_UI_White"), red = c.mat("Dash_UI_Red"); const int k = c.lod ? 4 : 10; Msh m; const Chart& q = s.ch;
    plate(m, q, rpoly({{-.42 * W, -.5 * H, .030}, {.42 * W, -.5 * H, .030}, {.5 * W, .5 * H, .024}, {-.5 * W, .5 * H, .024}}, k), -.006, up, .0075, c.lod ? 2 : 5, mat, mat, .0015, 2);
    const double z = up + .0009;
    for (int e = -1; e <= 1; e += 2) {      // a lamp: ring, sunk lens with a grain of fine ribs
        const Chart l = shifted(q, e * .25 * W, .23 * H, z - .0006); const auto o = rrect(.060, .062, .014, k), in = rrect(.053, .055, .0115, k); bezel(m, l, o, in, -.002, .0016, -.0045, .0008, ring, dark); plate(m, l, rrect(.0526, .0546, .0112, k), -.0042, -.0012, .0012, 1, lens, lens, .0012, 2);
        if (c.lod == 0) for (int i = -6; i <= 6; ++i) line(m, l, {{-.021, i * .0036}, {.021, i * .0036}}, .0005, .0004, lens);
    }
    plate(m, shifted(q, 0, .23 * H, z - .0010), rrect(.0200, .062, .006, k), -.001, .0022, .0010, 2, key, key); if (c.lod < 2) for (int i = -1; i <= 1; ++i) line(m, shifted(q, 0, .23 * H + i * .019, z - .0010), i ? std::vector<P2>{{-.0042, -.003 * i}, {0, .003 * i}, {.0042, -.003 * i}} : circle(.0036, 14), .0007, .0026, white, i == 0);
    // call button behind its little door, microphone holes, a seam across
    { const Chart b = shifted(q, 0, -.19 * H, z - .0004); plate(m, b, rrect(.046, .028, .007, k), -.001, .0018, .0009, 2, mat, mat); line(m, b, rrect(.0478, .0298, .0075, k), .0011, .0002, dark, true); if (c.lod < 2) script::write(m, b, "SOS", 0, 0, .0085, .0024, red, .15, .12); }
    if (c.lod < 2) { for (int e = -1; e <= 1; e += 2) for (int i = 0; i < 5; ++i) for (int j = 0; j < 4; ++j) { const Chart h = shifted(q, e * .29 * W + (i - 2) * .0046 + (j % 2 ? .0023 : 0), -.19 * H + (j - 1.5) * .0042, z); const int b = m.v(h(0, 0, .0003)); const size_t f0 = m.F.size(); const int r0 = int(m.P.size()); for (auto& p : circle(.0012, 8)) m.v(h(p.x, p.y, .0003)); for (int a = 0; a < 8; ++a) m.tri(b, r0 + a, r0 + (a + 1) % 8, dark); m.towards(f0, s.n); } line(m, q, {{-.455 * W, .045 * H}, {.455 * W, .045 * H}}, .0012, z + .0001, dark); }
    emit(c, it, "Interior", m, 42, RGI);
}

void coatHook(Car& c, const Item& it, const Spot& s) {
    const int mat = c.m(it, "mal", "Dash_Plastic"); Msh m; const Chart& q = s.ch; plate(m, q, rrect(.026, .034, .009, c.lod ? 3 : 7), -.003, .0045, .0022, 3, mat, mat, .0008, 1); std::vector<V> p; for (int i = 0; i <= 10; ++i) { const double a = PI * i / 10.0; p.push_back(q(0, .006 - .010 * i / 10.0 - .004 * std::sin(a), .0040 + .0130 * std::sin(.62 * a))); } sweep(m, p, q(1, 0, 0) - q(0, 0, 0), rrect(.0042, .010, .0018, c.lod ? 2 : 4), [](int) { return 1.0; }, mat, false, 2); emit(c, it, "Interior", m, 42, RGI);
}
}  // namespace vg::hand
