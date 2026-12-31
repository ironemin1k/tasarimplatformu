// vk_hand_deck.cpp - what a dash of the early nineties holds: a cassette radio, turning heater controls, a real handbrake.
//
//   teyp [olcu=.182/.053] [mal=Dash_Plastic] [isik=Dash_UI_Accent] [yayin=98.4] (place)         radio of one slot: cassette door, window with the station, two turning knobs, six keys
//   klima [r=.019] [ara=.058] [mal=Dash_Plastic] [isaret=Dial_Cream] (place)                      three heater knobs with printed scales: how warm, how strong, where to
//   elfreni [boy=.27] [aci=14] [mal=Leather_Main] [ust=Dash_Chrome] [koruk=Leather_Secondary] : x y z      handbrake lever on the tunnel, its button at the end; aci: how far it is up
//   esik z=.60/-.31 [y=.256] [ic=.716] [ust=.286] [zemin=.20] [mal=Dash_Plastic] [fitil=Dash_Rubber] [levha=Alu_Satin] [yazi=WORD]      door sill inside the shut line: rubber seal on its flange, moulded tread down to the carpet, metal plate with a word
#include "vk_hand.h"
#include <algorithm>
#include <cmath>

namespace vg::hand {
void deck(Car& c, const Item& it) {
    if (c.lod > 2) return; const double w = it.num("olcu", .182), h = it.num("olcu", .053, 1); const int body = c.m(it, "mal", "Dash_Plastic"), glow = c.m(it, "isik", "Dash_UI_Accent"), dark = c.mat("Dash_Gloss"), key = c.mat("Dash_Rubber"), ink = c.m(it, "yazi", "Dial_Cream"), gap = c.mat("Panel_Gap"), screen = c.mat("Dash_Screen"); const int f = c.lod ? 2 : 4;
    for (auto& p : it.pt) { Spot s; if (!spot(c, it, p, s)) continue; Msh m; const Chart& q = s.ch; const auto box = [&](double x, double y, double a, double b, double z, double r, int mat, double from = 0) { plate(m, shifted(q, x, y), rrect(a, b, r, f), from, z, std::min(.0006, .3 * (z - from)), 2, mat, mat); };
        plate(m, q, rrect(w + .008, h + .008, .004, f), -.012, .0020, .0012, 2, body, body); plate(m, q, rrect(w, h, .003, f), .0010, .0085, .0016, 3, body, body);
        const double z = .0085, W = w / .182; // cassette door: a dark slot with a flap that hinges at its upper edge, arrows beside it
        box(.004 * W, .0148, .104 * W, .0142, z + .0002, .0012, gap, z - .001); plate(m, shifted(q, .004 * W, .0148), rrect(.1015 * W, .0118, .0010, f), z - .001, z + .0007, .0005, 2, dark, dark);
        if (c.lod < 2) { line(m, q, {{-.040 * W, .0148}, {-.034 * W, .0148}}, .0006, z + .0010, ink); script::write(m, q, "AUTOREVERSE", .016 * W, .0148, .0034, z + .0010, ink, .13, .30); for (int e = -1; e <= 1; e += 2) { const double x = .004 * W + e * .0585 * W; box(x, .0148, .0095, .0110, z + .0022, .0012, key, z - .001); const double g = e * .0020; line(m, q, {{x - g, .0148 + .0024}, {x + g, .0148}, {x - g, .0148 - .0024}}, .0007, z + .0028, ink); } }
        box(.006 * W, -.0035, .084 * W, .0170, z + .0004, .0015, gap, z - .001); plate(m, shifted(q, .006 * W, -.0035), rrect(.0815 * W, .0148, .0010, f), z - .001, z + .0008, .0004, 2, screen, screen);      // the window
        if (c.lod < 2) { script::write(m, q, it.str("yayin", "98.4"), .018 * W, -.0036, .0098, z + .0011, glow, .13, .22); script::write(m, q, "FM", -.022 * W, -.0010, .0040, z + .0011, glow, .13, .22); script::write(m, q, "ST", -.022 * W, -.0070, .0034, z + .0011, glow, .13, .22); script::write(m, q, "3", .0415 * W, -.0070, .0040, z + .0011, glow, .13, .22); }
        for (int i = 0; i < 6; ++i) { const double x = .006 * W + (i - 2.5) * .0140 * W; box(x, -.0193, .0120 * W, .0068, z + .0020, .0010, key, z - .001); if (!c.lod) script::write(m, q, std::string(1, char('1' + i)), x, -.0193, .0036, z + .0026, ink, .13, .2); }
        for (int e = -1; e <= 1; e += 2) { const Chart k = shifted(q, e * .0745 * W, -.0050, z); knob(c, m, k, .0118, .0125, c.mat("Dash_Plastic"), c.mat("Dash_Plastic")); turned(m, k, {{.0148, -.001}, {.0148, .0030}, {.0138, .0038}, {.0122, .0038}}, c.seg(44, 12), {dark}, false); if (c.lod < 2) line(m, k, {{0, .0062}, {0, .0104}}, .0010, .0131, ink); }
        for (int e = -1; e <= 1; e += 2) { box(e * .0745 * W, .0155, .0160, .0070, z + .0018, .0010, key, z - .001); if (!c.lod) script::write(m, q, e < 0 ? "PWR" : "EJECT", e * .0745 * W, .0155, .0030, z + .0024, ink, .13, .25); }
        emit(c, it, "Interior", m, 38, float(RG_INTERIOR)); }
}
void heater(Car& c, const Item& it) {
    if (c.lod > 2) return; const double r = it.num("r", .019), gap = it.num("ara", .058); const int body = c.m(it, "mal", "Dash_Plastic"), ink = c.m(it, "isaret", "Dial_Cream"), blue = c.mat("Eng_Blue"), red = c.mat("Eng_Red"), dark = c.mat("Dash_Gloss");
    for (auto& p : it.pt) { Spot s; if (!spot(c, it, p, s)) continue; Msh m; const Chart& q = s.ch; const double w = 2 * gap + 3.4 * r, h = 3.3 * r; plate(m, q, rrect(w, h, .006, c.lod ? 2 : 5), -.010, .0024, .0012, 2, body, body);
        for (int k = -1; k <= 1; ++k) { const Chart o = shifted(q, k * gap, -.001, .0024); turned(m, o, {{r * 1.10, -.001}, {r * 1.10, .0010}, {r * 1.02, .0014}}, c.seg(56, 14), {dark}, false); knob(c, m, o, r, .0150, body, body); const double at = (k < 0 ? 205 : k ? 60 : 150) * PI / 180; plate(m, [o, at](double x, double y, double z) { const double cs = std::cos(at), sn = std::sin(at); return o(x * cs - y * sn, x * sn + y * cs, z); }, rrect(1.84 * r, .36 * r, .10 * r, c.lod ? 2 : 4), .0140, .0215, .0014, 2, body, body); if (c.lod < 2) line(m, o, {{std::cos(at) * r * .42, std::sin(at) * r * .42}, {std::cos(at) * r * .86, std::sin(at) * r * .86}}, .0013, .0222, ink);
            if (c.lod > 1) continue; const auto dir = [&](double d) { return P2{std::cos(d * PI / 180), std::sin(d * PI / 180)}; }; const double R = r * 1.34;
            if (k < 0) for (int half = 0; half < 2; ++half) { const int n = 14; for (int i = 0; i < n; ++i) { const double a = half ? 90 - 128.0 * i / n : 90 + 128.0 * i / n, b = half ? 90 - 128.0 * (i + 1) / n : 90 + 128.0 * (i + 1) / n; const P2 u = dir(a), v = dir(b); line(m, o, {{u.x * R, u.y * R}, {v.x * R, v.y * R}}, .0006 + .0014 * i / n, .0004, half ? red : blue); } }      // cold to the left, warm to the right, broader the further
            else if (!k) for (int i = 0; i < 5; ++i) { const P2 u = dir(210 - 60 * i); if (i) script::write(m, shifted(o, u.x * R, u.y * R), std::string(1, char('0' + i)), 0, 0, .0052, .0004, ink, .13, .2); else turned(m, shifted(o, u.x * R, u.y * R), {{.0013, -.001}, {.0013, .0004}, {0, .0004}}, 12, {ink}, false); }
            else for (int i = 0; i < 5; ++i) { const P2 u = dir(210 - 60 * i), t{-u.y, u.x}; const P2 a{u.x * R - .0024 * (i == 2 ? 1 : .6), u.y * R}, b{u.x * R + .0024 * (i == 2 ? 1 : .6), u.y * R}; (void)t; line(m, o, {a, b}, .0007, .0004, ink); if (i < 3) line(m, o, {{a.x, a.y + .0021}, {b.x, b.y + .0021}}, .0005, .0004, ink); if (i > 1) line(m, o, {{u.x * R, u.y * R - .0006}, {u.x * R, u.y * R - .0034}}, .0006, .0004, ink); } }
        emit(c, it, "Interior", m, 38, float(RG_INTERIOR)); }
}
void handbrake(Car& c, const Item& it) {
    if (c.lod > 2) return; const double L = it.num("boy", .27), a = it.num("aci", 14) * PI / 180; const int grip = c.m(it, "mal", "Leather_Main"), chrome = c.m(it, "ust", "Dash_Chrome"), boot = c.m(it, "koruk", "Leather_Secondary"), black = c.mat("Dash_Plastic"), thread = c.mat("Dash_Thread");
    for (auto& p : it.pt) { if (p.size() < 3) { c.fail(it, "x y z gerekir"); continue; } Msh m; const V o{p[0], p[1], p[2]}, d{0, std::sin(a), std::cos(a)}, u{0, std::cos(a), -std::sin(a)}; const auto at = [&](double t, double up) { return o + d * (L * t) + u * up; };
        std::vector<V> arm{at(-.02, -.030), at(.10, -.010), at(.22, .002), at(.36, .008), at(.46, .010)}; sweep(m, spline(arm, 5), u, rrect(.013, .030, .004, 3), [](int) { return 1.0; }, black);
        const int K = c.lod ? 8 : 22; std::vector<V> g; for (int i = 0; i <= K; ++i) { const double t = double(i) / K; g.push_back(at(mix(.40, .955, t), .010 + .010 * std::sin(PI * std::pow(t, .8)))); } sweep(m, g, u, rrect(.027, .034, .0125, c.lod ? 3 : 7), [K](int i) { const double t = double(i) / K; return (.86 + .14 * std::sin(PI * std::min(1.0, t * 1.15))) * std::sqrt(clamp01(std::min(1.0, .18 + 14 * t) * std::min(1.0, .30 + 14 * (1 - t)))); }, grip);
        if (!c.lod) { std::vector<V> t; for (int i = 2; i <= K - 2; ++i) t.push_back(g[size_t(i)] - u * .0178); sewn(m, t, u * -1, .0050, .00035, thread); }
        const Chart e = facing(at(.950, .010), d); turned(m, e, {{.0105, -.004}, {.0105, .004}, {.0085, .006}, {.0066, .006}, {.0066, .0145}, {.0050, .0165}, {0, .0170}}, c.seg(28, 9), {chrome}, false);
        // the gaiter: a leather sleeve gathered round the foot
        const int N = c.seg(40, 12), J = c.lod ? 5 : 12; const size_t f0 = m.F.size(); sheet(m, N + 1, J + 1, [&](int i, int j) { const double g2 = 2 * PI * i / N, t = double(j) / J, fold = 1 + .05 * std::sin(t * PI * 7); const V q0{o.x + .034 * std::cos(g2), o.y - .010, o.z + .062 * L / .27 * std::sin(g2) + .040}; const V m1 = at(.36, .006), sx{1, 0, 0}; const V q1 = m1 + sx * (.011 * std::cos(g2)) + u * (.018 * std::sin(g2)); V r = q0 * (1 - t) + q1 * t; const V mid = V{o.x, o.y + .012, o.z + .040} * (1 - t) + m1 * t; r = mid + (r - mid) * (fold * (1 - .10 * std::sin(PI * t))); return r; }, [&](int, int) { return boot; }); m.outward(f0);
        emit(c, it, "Interior", m, 44, float(RG_INTERIOR)); }
}
void sillPlate(Car& c, const Item& it) {
    if (c.lod > 2) return; const double z1 = it.num("z", .6), z0 = it.num("z", -.3, 1), y = it.num("y", .256), X = it.num("ic", .716), top = it.num("ust", y + .030), base = it.num("zemin", .20); const int mould = c.m(it, "mal", "Dash_Plastic"), rub = c.m(it, "fitil", "Dash_Rubber"), plateMat = c.m(it, "levha", "Alu_Satin"), ink = c.m(it, "yaziMal", "Dash_Rubber"); Msh m;
    // from the flange with its seal over a rounded crown and down to the carpet
    const std::vector<P2> sec{{X + .030, y - .002}, {X + .006, y - .001}, {X + .002, y + .003}, {X + .0005, y + .010}, {X, top - .012}, {X - .004, top - .003}, {X - .012, top}, {X - .046, top - .002}, {X - .056, top - .008}, {X - .060, top - .020}, {X - .064, base}}; const int N = c.seg(16, 4);
    sheet(m, N + 1, int(sec.size()), [&](int i, int j) { return V{sec[size_t(j)].x, sec[size_t(j)].y, mix(z1, z0, double(i) / N)}; }, [&](int, int j) { return j < 4 ? c.mat("Door_Jamb_Paint") : mould; }); m.towards(0, {.3, 1, 0});
    if (c.lod < 2) { sweep(m, {{X + .006, top - .008, z1 + .004}, {X + .006, top - .008, mix(z1, z0, .5)}, {X + .006, top - .008, z0 - .004}}, {0, 1, 0}, rrect(.013, .017, .0060, 5), [](int) { return 1.0; }, rub);
        if (it.has("levha")) { const double mid = .5 * (z1 + z0), L = .72 * (z1 - z0); const Chart q = plane({X - .029, top - .0005, mid}, {0, 0, -1}, {-1, 0, 0}); plate(m, q, rrect(L, .026, .004, 4), -.002, .0014, .0006, 2, plateMat, plateMat); const std::string word = it.str("yazi"); if (!word.empty()) script::write(m, q, word, 0, 0, .0125, .0016, ink, .15, .55); for (int e = -1; e <= 1; e += 2) bolt(m, shifted(q, e * (.5 * L - .012), 0, .0014), .0032, plateMat); } }
    merged(c, "Interior", m, 40, PK_STATIC, float(RG_INTERIOR));
}
}  // namespace vg::hand
