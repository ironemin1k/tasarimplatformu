// vk_hand_page.cpp - screens with something to look at, drawn as surfaces on the glass so they stay sharp at any distance.
//
//   ekran sayfa=yolculuk [kara=MAT] [su=MAT] [park=MAT] [sokak=MAT] [kart=MAT] [soluk=MAT] ..      a wide screen: dock of signs, map with coast, parks, streets, roads and the way ahead, cards for the next turn and the music
//   ekran sayfa=durum ..                                                                            upright, between two dials: clock, gear, range, tank and water as slim bars, distance
//   ekran sayfa=isi [derece=21.5] ..                                                                small: temperature with the fan's steps
// The materials are the page's own (malzeme NAME gibi=Dash_UI_Back isik=r/g/b/1); without them the ordinary colours of a screen are taken.
#include "vk_hand.h"
#include <algorithm>
#include <cmath>

namespace vg::hand {
namespace {
struct Glass { Msh& m; const Chart& ch; double z = .0006;
    void flat(const std::vector<P2>& o, int mat, double up) const { if (o.size() < 3) return; P2 g{0, 0}; for (auto& p : o) g = g + p * (1.0 / double(o.size())); const size_t f0 = m.F.size(); const int k = int(m.P.size()), n = int(o.size()); for (auto& p : o) m.v(ch(p.x, p.y, up)); const int t = m.v(ch(g.x, g.y, up)); for (int i = 0; i < n; ++i) m.tri(k + i, k + (i + 1) % n, t, mat); m.towards(f0, ch(0, 0, 1) - ch(0, 0, 0)); }
    void card(double x, double y, double w, double h, double r, int mat, double up = .0002) const { flat(rrect(w, h, r, 5, {x, y}), mat, up); }
    void pen(const std::vector<P2>& p, double w, int mat, double up = .0006, bool shut = false) const { if (p.size() > 1) line(m, ch, p, w, up, mat, shut); }
    void arc(double x, double y, double r, double a, double b, double w, int mat, double up = .0006, int n = 32) const { std::vector<P2> q; for (int i = 0; i <= n; ++i) { const double t = mix(a, b, double(i) / n) * PI / 180; q.push_back({x + r * std::cos(t), y + r * std::sin(t)}); } pen(q, w, mat, up); }
    void word(const std::string& s, double x, double y, double size, int mat, double wt = .10, double wide = .22) const { script::write(m, ch, s, x, y, size, z + .0002, mat, wt, wide); }
};
std::vector<P2> smooth(const std::vector<P2>& k, int n, bool shut = false) { std::vector<V> a; if (shut) a.push_back({k.back().x, k.back().y, 0}); for (auto& q : k) a.push_back({q.x, q.y, 0}); if (shut) { a.push_back({k[0].x, k[0].y, 0}); a.push_back({k[1].x, k[1].y, 0}); } auto s = spline(a, n); std::vector<P2> o; if (shut) { for (size_t i = size_t(n); i < s.size() - size_t(n); ++i) o.push_back({s[i].x, s[i].y}); if (len(o.front() - o.back()) < 1e-9) o.pop_back(); } else for (auto& v : s) o.push_back({v.x, v.y}); return o; }
struct Box { double x0, y0, x1, y1; bool in(P2 p) const { return p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1; } };
// the part of a shape inside a box, one side after the other
std::vector<P2> cropped(std::vector<P2> p, const Box& b) {
    for (int s = 0; s < 4; ++s) { const auto d = [&](P2 q) { return s == 0 ? q.x - b.x0 : s == 1 ? b.x1 - q.x : s == 2 ? q.y - b.y0 : b.y1 - q.y; }; std::vector<P2> o; for (size_t i = 0; i < p.size(); ++i) { const P2 a = p[i], e = p[(i + 1) % p.size()]; const double u = d(a), v = d(e); if (u >= 0) o.push_back(a); if (u * v < 0) o.push_back(mix(a, e, u / (u - v))); } p = o; if (p.size() < 3) return {}; } return p; }
void inside(const Glass& g, const std::vector<P2>& p, const Box& b, double w, int mat, double up) {
    std::vector<P2> run; const auto edge = [&](P2 a, P2 e) { double lo = 0, hi = 1; for (int i = 0; i < 24; ++i) { const double t = .5 * (lo + hi); (b.in(mix(a, e, t)) ? lo : hi) = t; } return mix(a, e, lo); };
    for (size_t i = 0; i < p.size(); ++i) { const bool now = b.in(p[i]); if (now) { if (run.empty() && i && !b.in(p[i - 1])) run.push_back(edge(p[i], p[i - 1])); run.push_back(p[i]); } else if (!run.empty()) { run.push_back(edge(run.back(), p[i])); g.pen(run, w, mat, up); run.clear(); } } if (run.size() > 1) g.pen(run, w, mat, up); }

void journey(Car& c, const Glass& g, double w, double h, const Item& it, const std::string& clock) {
    const int white = c.mat("Dash_UI_White"), grey = c.m(it, "soluk", "Dash_UI_Grey"), main = c.m(it, "renk", "Dash_UI_Accent"), land = c.m(it, "kara", "Dash_UI_Back"), sea = c.m(it, "su", "Dash_UI_Back"), park = c.m(it, "park", "Dash_UI_Back"), street = c.m(it, "sokak", "Dash_UI_Grey"), card = c.m(it, "kart", "Dash_UI_Back"), back = c.mat("Dash_UI_Back");
    const double X0 = -.5 * w, gap = .035 * h, dock = .24 * h, cw = std::min(.34 * w, 1.15 * h), mx0 = X0 + dock + gap, mx1 = .5 * w - cw - gap, mw = mx1 - mx0; const Box b{mx0, -.5 * h, mx1, .5 * h};
    const auto at = [&](double x, double y) { return P2{mx0 + mw * x, h * (y - .5)}; }; const auto path = [&](std::vector<P2> p, int n = 10) { for (auto& q : p) q = at(q.x, q.y); return smooth(p, n); };
    // ---- map
    g.flat(cropped(rrect(mw, h, .05 * h, 5, {.5 * (mx0 + mx1), 0}), b), land, .0001);
    { auto s = path({{-.2, .62}, {.02, .55}, {.10, .40}, {.24, .33}, {.30, .18}, {.44, .08}, {.50, -.2}}, 8); s.push_back(at(-.2, -.2)); g.flat(cropped(s, b), sea, .0002); inside(g, path({{-.2, .62}, {.02, .55}, {.10, .40}, {.24, .33}, {.30, .18}, {.44, .08}, {.50, -.2}}, 8), b, .0006, street, .0003); }
    for (auto& p : {std::vector<P2>{{.60, .60}, {.72, .66}, {.78, .84}, {.68, .93}, {.57, .80}}, std::vector<P2>{{.80, .12}, {.94, .10}, {1.05, .30}, {.90, .36}, {.80, .27}}, std::vector<P2>{{.16, .74}, {.27, .70}, {.30, .90}, {.18, .96}}}) { std::vector<P2> q; for (auto& e : p) q.push_back(at(e.x, e.y)); g.flat(cropped(smooth(q, 6, true), b), park, .0002); }
    if (!c.lod) { for (int i = 0; i < 9; ++i) { const double k = .34 + .085 * i; inside(g, path({{k, .02 + .02 * i}, {k + .05, .45}, {k - .02, 1.02}}, 6), b, .00045, street, .0003); } for (int i = 0; i < 6; ++i) { const double k = .22 + .15 * i; inside(g, path({{.20, k + .10}, {.55, k - .04}, {1.04, k + .03}}, 6), b, .00045, street, .0003); } }
    const std::vector<std::vector<P2>> road{{{-.1, .80}, {.20, .64}, {.42, .52}, {.70, .50}, {1.1, .62}}, {{.36, -.1}, {.47, .24}, {.50, .52}, {.44, .78}, {.52, 1.1}}, {{.62, -.1}, {.74, .30}, {.88, .58}, {.86, 1.1}}}; for (size_t i = 0; i < road.size(); ++i) { const auto r = path(road[i], 14); inside(g, r, b, i ? .0021 : .0029, back, .00036); inside(g, r, b, i ? .0015 : .0022, grey, .00042); }
    const auto way = path({{.405, .145}, {.455, .22}, {.487, .36}, {.50, .515}, {.60, .503}, {.70, .50}, {.80, .53}, {.865, .575}, {.882, .68}, {.868, .86}}, 12); inside(g, way, b, .0046, back, .00048); inside(g, way, b, .0032, main, .00054);
    { const P2 o = at(.405, .145), d = at(.455, .22) - o, u = d * (1 / len(d)), v{-u.y, u.x}; const double k = .062 * h; g.flat(circle(1.45 * k, 28, o), card, .00058); g.flat({o + u * k, o + v * (.72 * k) - u * (.72 * k), o - u * (.34 * k)}, white, .00064); g.flat({o + u * k, o - u * (.34 * k), o - v * (.72 * k) - u * (.72 * k)}, white, .00064); const P2 e = at(.868, .86); g.flat(circle(.040 * h, 22, e), white, .0006); g.flat(circle(.022 * h, 18, e), main, .00066); }
    if (!c.lod) { g.word("BAIA DEL FALCO", at(.125, .10).x, at(0, .10).y, .034 * h, grey, .10, .30); g.word("VIALE ELMI", at(.70, .415).x, at(0, .415).y, .034 * h, white, .10, .26); g.word("MONTE ALTO", at(.685, .775).x, at(0, .775).y, .032 * h, grey, .10, .26); g.card(at(.075, .0).x, .41 * h, .17 * h, .10 * h, .020 * h, card, .00058); g.word("N", at(.075, 0).x, .41 * h, .052 * h, white); }
    // ---- dock on the driver's side
    g.card(X0 + .5 * dock, 0, dock, h, .05 * h, card); const double dx = X0 + .5 * dock, k = .058 * h; for (int i = 0; i < 5; ++i) { const double y = (.38 - .19 * i) * h; const int ink = i == 1 ? main : white; const double t = .0009; if (i == 1) g.card(X0 + .012 * h, y, .020 * h, .13 * h, .009 * h, main, .0004);
        if (i == 0) { g.pen({{dx - k, y}, {dx, y + k}, {dx + k, y}}, t, ink); g.pen({{dx - .7 * k, y + .2 * k}, {dx - .7 * k, y - k}, {dx + .7 * k, y - k}, {dx + .7 * k, y + .2 * k}}, t, ink); }
        else if (i == 1) { g.pen({{dx - k, y - .8 * k}, {dx, y + k}, {dx + k, y - .8 * k}, {dx, y - .35 * k}}, t, ink, .0006, true); }
        else if (i == 2) { g.arc(dx - .55 * k, y - .65 * k, .34 * k, 0, 360, t, ink, .0006, 16); g.arc(dx + .60 * k, y - .45 * k, .34 * k, 0, 360, t, ink, .0006, 16); g.pen({{dx - .21 * k, y - .65 * k}, {dx - .21 * k, y + .75 * k}, {dx + .94 * k, y + .95 * k}, {dx + .94 * k, y - .45 * k}}, t, ink); }
        else if (i == 3) { g.pen(smooth({{dx - .85 * k, y + .85 * k}, {dx - .75 * k, y + .1 * k}, {dx - .1 * k, y - .75 * k}, {dx + .85 * k, y - .85 * k}}, 6), 1.5 * t, ink); g.pen({{dx - .95 * k, y + .9 * k}, {dx - .40 * k, y + .55 * k}}, 1.5 * t, ink); g.pen({{dx + .9 * k, y - .95 * k}, {dx + .55 * k, y - .40 * k}}, 1.5 * t, ink); }
        else { g.pen(smooth({{dx - k, y - .25 * k}, {dx - .75 * k, y + .15 * k}, {dx - .35 * k, y + .62 * k}, {dx + .35 * k, y + .62 * k}, {dx + .75 * k, y + .15 * k}, {dx + k, y - .25 * k}}, 5), t, ink); g.pen({{dx - k, y - .25 * k}, {dx - k, y - .6 * k}, {dx + k, y - .6 * k}, {dx + k, y - .25 * k}}, t, ink); for (int e = -1; e <= 1; e += 2) g.arc(dx + e * .55 * k, y - .6 * k, .24 * k, 0, 360, t, ink, .0006, 12); } }
    // ---- cards: next turn, music
    const double cx = .5 * w - .5 * cw, hh = .5 * (h - gap), L = cx - .5 * cw; g.card(cx, .5 * (h - hh), cw, hh, .05 * h, card); g.card(cx, -.5 * (h - hh), cw, hh, .05 * h, card);
    { const double y = .5 * (h - hh), a = L + .17 * h; g.pen({{a - .045 * h, y - .12 * h}, {a - .045 * h, y + .020 * h}, {a + .060 * h, y + .020 * h}}, .030 * h, main, .0006); g.flat({{a + .050 * h, y + .075 * h}, {a + .120 * h, y + .020 * h}, {a + .050 * h, y - .035 * h}}, main, .0006); g.word("300 M", L + .62 * cw, y + .060 * h, .105 * h, white, .10, .18); g.word("VIALE ELMI", L + .62 * cw, y - .060 * h, .046 * h, white, .10, .22); g.word("18 KM   " + clock, L + .62 * cw, y - .150 * h, .040 * h, grey, .10, .22); }
    { const double y = -.5 * (h - hh), s = .30 * h, a = L + .07 * h + .5 * s; g.card(a, y + .030 * h, s, s, .030 * h, main, .0004); for (int i = 0; i < 4; ++i) { std::vector<P2> q; for (int e = 0; e <= 16; ++e) { const double t = PI * e / 16; q.push_back({a + (.13 - .030 * i) * h * std::cos(t), y - .075 * h + (.19 - .044 * i) * h * std::sin(t)}); } g.flat(q, i % 2 ? main : back, .00044 + .00004 * i); }
      const double tx = a + .5 * s + .5 * (L + cw - a - .5 * s); g.word("NOTTE CHIARA", tx, y + .115 * h, .044 * h, white, .10, .20); g.word("I FARI", tx, y + .040 * h, .038 * h, grey, .10, .24); for (int e = -1; e <= 1; e += 2) g.pen({{tx + e * .095 * h, y - .020 * h}, {tx + e * .125 * h, y - .048 * h}, {tx + e * .095 * h, y - .076 * h}}, .0008, white); for (int e = -1; e <= 1; e += 2) g.pen({{tx + e * .018 * h, y - .018 * h}, {tx + e * .018 * h, y - .078 * h}}, .0016, white);
      const double x0 = L + .07 * h, x1 = L + cw - .07 * h, yy = y - .175 * h; g.pen({{x0, yy}, {x1, yy}}, .0013, grey, .0005); g.pen({{x0, yy}, {mix(x0, x1, .38), yy}}, .0017, main, .00056); g.flat(circle(.016 * h, 16, {mix(x0, x1, .38), yy}), white, .0006); }
}
void state(Car& c, const Glass& g, double w, double h, const Item& it, const std::string& clock) {
    const int white = c.mat("Dash_UI_White"), grey = c.m(it, "soluk", "Dash_UI_Grey"), main = c.m(it, "renk", "Dash_UI_Accent"), blue = c.mat("Dash_UI_Blue"), card = c.m(it, "kart", "Dash_UI_Back"); const double X = .5 * w;
    g.word(clock, -.42 * X, .42 * h, .060 * h, white, .10); g.word("19 C", .52 * X, .42 * h, .060 * h, grey, .10); g.pen({{-.84 * X, .355 * h}, {.84 * X, .355 * h}}, .0005, grey);
    g.card(0, .165 * h, 1.5 * X, .29 * h, .03 * h, card); g.word("P", -.62 * X + .12 * X, .165 * h, .085 * h, grey); g.word("N", 0, .165 * h, .22 * h, white, .10); g.word("D", .62 * X - .12 * X, .165 * h, .085 * h, grey);
    g.word("412", -.20 * X, -.085 * h, .100 * h, white, .10); g.word("KM", .48 * X, -.095 * h, .052 * h, grey);
    const double v[2] = {.71, .46}; for (int i = 0; i < 2; ++i) { const double y = (-.215 - .105 * i) * h, x0 = -.52 * X, x1 = .84 * X; const int N = 14; for (int k = 0; k < N; ++k) g.card(mix(x0, x1, (k + .5) / N), y, .70 * (x1 - x0) / N, .034 * h, .0006, k + .5 < v[i] * N ? (i ? blue : main) : grey, .0006);
        const double q = -.72 * X, e = .030 * h; if (i) { g.arc(q, y - .4 * e, .45 * e, 0, 360, .0007, white, .0006, 14); g.pen({{q, y}, {q, y + 1.1 * e}}, .0012, white); } else { g.pen({{q - .6 * e, y - e}, {q - .6 * e, y + e}, {q + .4 * e, y + e}, {q + .4 * e, y - e}}, .0007, white, .0006, true); g.pen({{q + .4 * e, y + .5 * e}, {q + 1.0 * e, y + .1 * e}, {q + 1.0 * e, y - .8 * e}}, .0007, white); } }
    g.word("012846 KM", 0, -.44 * h, .046 * h, grey, .10, .24);
}
void warmth(Car& c, const Glass& g, double w, double h, const Item& it) {
    const int white = c.mat("Dash_UI_White"), grey = c.m(it, "soluk", "Dash_UI_Grey"), main = c.m(it, "renk", "Dash_UI_Accent"); g.word(it.str("derece", "21.5"), 0, .10 * h, .44 * h, white, .10, .12); const double s = .085 * w; for (int i = 0; i < 6; ++i) g.card((i - 2.5) * 1.35 * s, -.34 * h, s, (.045 + .020 * i) * h, .0005, i < 3 ? main : grey, .0006);
}
}  // namespace
bool richPage(Car& c, Msh& m, const Chart& ch, double w, double h, const Item& it) {
    const std::string p = it.str("sayfa"), clock = it.str("saat", "10:24"); const Glass g{m, ch}; if (p == "yolculuk") journey(c, g, w, h, it, clock); else if (p == "durum") state(c, g, w, h, it, clock); else if (p == "isi") warmth(c, g, w, h, it); else return false; return true;
}
}  // namespace vg::hand
