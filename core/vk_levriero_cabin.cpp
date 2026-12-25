// vk_levriero_cabin.cpp - the Levriero's cabin: two people sit low behind one sweep of leather that runs from door to door
//
// The surfaces (dash, spine, door cards, seats) are drawn like the body, in tools/yuzeyler/levriero.txt. Above the belt everything
// is ink so the screen stays free of reflections; below it saddle leather. The stroke of the body goes on inside as a band of
// walnut over a bronze thread: it starts in one door, passes under the dials and ends in the other door.
#include "vk_levriero_int.h"
#include <cmath>
#include <cstdio>
#include <functional>

namespace vg::lev {
namespace {
struct Ink { int soft, tan, ink, carpet, suede, plastic, gloss, metal, wood, thread, rubber, web, bronze, white, accent, red, carbon, mirror, gap; };
Skin moved(Skin s, V d) { for (auto& p : s.P) p = p + d; return s; }
void turnTo(Msh& m, size_t f0, V d) { m.towards(f0, d); }

// a dial with a turned bezel; b, a: angles of zero and full scale (from the right, counter-clockwise)
void dial(Car& c, Msh& m, const Ink& k, const Chart& ch, double r, double from, double to, int big, int small, const std::function<std::string(int)>& word, double needle, const char* name, int redFrom) {
    const int seg = c.seg(64, 16);
    lathe(m, ch, {{r + .0065, -.020}, {r + .0065, .0050}, {r + .0055, .0068}, {r + .0036, .0074}, {r + .0018, .0062}, {r, .0030}, {r - .0010, -.0040}}, seg, {k.bronze}, false); lathe(m, ch, {{r - .0008, -.0040}, {r * .93, -.0052}, {r * .62, -.0060}, {0, -.0060}}, seg, {k.gloss}, false);
    if (c.lod > 1) return;
    lathe(m, ch, {{r * .60, -.0058}, {r * .592, -.0048}, {r * .580, -.0058}}, seg, {k.bronze}, false);
    const int N = big * small; for (int i = 0; i <= N; ++i) { const double a = mix(from, to, double(i) / N), q = i % small == 0 ? .80 : .87; const bool hot = redFrom >= 0 && i >= redFrom * small; line(m, ch, {{r * q * std::cos(a), r * q * std::sin(a)}, {r * .925 * std::cos(a), r * .925 * std::sin(a)}}, i % small == 0 ? .0011 : .0005, -.0042, hot ? k.red : k.white); }
    if (c.lod == 0) for (int i = 0; i <= big; ++i) { const double a = mix(from, to, double(i) / big); const std::string w = word(i); if (!w.empty()) script::write(m, ch, w, r * .675 * std::cos(a), r * .675 * std::sin(a), r * (w.size() > 1 ? .105 : .135), -.0046, redFrom >= 0 && i >= redFrom ? k.red : k.white, .115, .20); }
    if (c.lod == 0 && *name) script::write(m, ch, name, 0, -r * .36, r * .075, -.0052, k.bronze, .11, .34);
    { const double a = mix(from, to, needle), u = std::cos(a), v = std::sin(a); const size_t f0 = m.F.size(); const int b = int(m.P.size()); for (auto& q : {std::array<double, 3>{-.16, .0016, 0}, {.86, .00045, 0}}) for (int s = -1; s <= 1; s += 2) { m.v(ch(r * q[0] * u - s * q[1] * v, r * q[0] * v + s * q[1] * u, -.0012)); } m.quad(b, b + 2, b + 3, b + 1, k.accent); m.towards(f0, ch(0, 0, 1) - ch(0, 0, 0)); }
    lathe(m, ch, {{r * .105, -.0056}, {r * .105, .0002}, {r * .085, .0014}, {0, .0018}}, c.seg(28, 8), {k.gloss, k.bronze, k.bronze}, false);
}
// knurled knob
void knob(Car& c, Msh& m, const Chart& ch, double r, double h, int side, int top) {
    const int n = c.lod == 0 ? 96 : c.lod == 1 ? 40 : 12, b = int(m.P.size()); const size_t f0 = m.F.size(); const double z[6] = {-.002, .0015, h - .0040, h - .0016, h, h}, q[6] = {1.05, 1.0, 1.0, .965, .90, .80};
    for (int j = 0; j < 6; ++j) for (int i = 0; i < n; ++i) { const double a = 2 * PI * i / n, k = (j == 1 || j == 2) && i % 2 ? .965 : 1; m.v(ch(r * q[j] * k * std::cos(a), r * q[j] * k * std::sin(a), z[j])); }
    for (int j = 0; j < 5; ++j) for (int i = 0; i < n; ++i) { const int i2 = (i + 1) % n; m.quad(b + j * n + i, b + j * n + i2, b + (j + 1) * n + i2, b + (j + 1) * n + i, j < 3 ? side : top); }
    const int t = m.v(ch(0, 0, h - .0010)); for (int i = 0; i < n; ++i) m.tri(b + 5 * n + i, b + 5 * n + (i + 1) % n, t, top); m.outward(f0);
}
}  // namespace

void cabin(Car& c) {
    Draft& D = c.D; for (const char* n : {"gogus", "omurga", "kapi_ic", "koltuk"}) if (!D.sheet.count(n)) return;
    const Ink k{c.mat("Dash_Soft"), c.mat("Leather_Main"), c.mat("Leather_Secondary"), c.mat("Carpet"), c.mat("Headliner_Suede"), c.mat("Dash_Plastic"), c.mat("Dash_Gloss"), c.mat("Dash_Metal"), c.mat("Dash_Trim_Walnut"), c.mat("Dash_Thread"), c.mat("Dash_Rubber"), c.mat("Dash_Webbing"), c.mat("Dash_Bronze"), c.mat("Dash_UI_White"), c.mat("Dash_UI_Accent"), c.mat("Dash_UI_Red"), c.mat("Carbon_Fibre"), c.mat("Dash_Mirror"), c.mat("Panel_Gap")};
    const double h = c.lod == 0 ? .012 : c.lod == 1 ? .022 : c.lod == 2 ? .045 : .09; const float RG = RG_INTERIOR; const V eye{D.n("goz", .36), D.n("goz", 1.07, 1), D.n("goz", -.6, 2)};
    auto face = [](Net& n, V from) { const double u = .5 * (n.nu - 1), v = .5 * (n.nv - 1); if (dot(n.normal(u, v), from - n.at(u, v)) < 0) n.flip = !n.flip; };
    auto thread = [&](Msh& m, const Net& n, double u0, double u1, double v0, double v1, double side, int mat) { if (c.lod) return; std::vector<V> p; V N{0, 0, 0}; for (int i = 0; i <= 120; ++i) { const double u = mix(u0, u1, i / 120.0), v = mix(v0, v1, i / 120.0); V a, b; const V q = n.at(u, v, &a, &b); const V w = n.normal(u, v); N = N + w; const V t = unit(a * (u1 - u0) + b * (v1 - v0)); p.push_back(q + w * .0004 + cross(w, t) * side); } stitches(m, p, unit(N), .0052, .00055, mat); };
    auto bead = [&](Msh& m, const Net& n, double u0, double u1, double v, double r, double up, int mat) { std::vector<V> p; const int N = c.seg(60, 10); for (int i = 0; i <= N; ++i) { const double u = mix(u0, u1, double(i) / N); p.push_back(n.at(u, v) + n.normal(u, v) * up); } tube(m, p, r, c.lod == 0 ? 8 : 5, mat, false, 0); };

    // ---------------------------------------------------------------- dash
    std::vector<int> r; Net G = weave(D.sheet["gogus"], &r); face(G, eye); const double Gu = G.nu - 1;
    {
        const double g = .10; auto band = [&](double a, double b, int m) { merged(c, "Interior", patch(G, 0, Gu, a, b, h * 1.4, h), m, PK_STATIC, RG); };
        band(0, r[2], k.soft); band(r[2], r[3], k.gap); band(r[3], r[4], k.wood); band(r[4], G.nv - 1, k.tan);
        Msh m; bead(m, G, 0, Gu, r[4], .0021, .0004, k.bronze); bead(m, G, 0, Gu, r[3], .0012, .0004, k.bronze); thread(m, G, 0, Gu, r[2] - .9 * g, r[2] - .9 * g, -.010, k.thread); thread(m, G, 0, Gu, r[4], r[4], .010, k.thread);
        // fine fins in the shadow over the band: the air comes from there
        if (c.lod < 2) for (int i = 0; i < 74; ++i) { const double u = Gu * (i + .5) / 74; const V a = G.at(u, r[2] + .12 * (r[3] - r[2])), b = G.at(u, r[2] + .90 * (r[3] - r[2])); const V N = G.normal(u, .5 * (r[2] + r[3])); const int q = m.v(a - N * .004); m.v(b - N * .004); m.v(b + N * .0045); m.v(a + N * .0045); m.quad(q, q + 1, q + 2, q + 3, k.gloss); m.quad(q, q + 3, q + 2, q + 1, k.gloss); }
        merged(c, "Interior", m, 50, PK_STATIC, RG);
    }
    // corners: from the end of the dash to the foot of the pillar and down towards the screen
    {
        auto foot = [&](double z) { V p = c.baseLine.front(); for (size_t i = 0; i + 1 < c.baseLine.size(); ++i) if ((c.baseLine[i].z - z) * (c.baseLine[i + 1].z - z) <= 0) { const double t = (z - c.baseLine[i].z) / (c.baseLine[i + 1].z - c.baseLine[i].z - 1e-12); p = c.baseLine[i] * (1 - t) + c.baseLine[i + 1] * t; break; } return p; };
        Msh m; const int n = c.seg(24, 6); sheet(m, n + 1, 4, [&](int i, int j) { const double v = r[2] * double(i) / n; const V a = G.at(Gu, v), f = foot(a.z); const V b{f.x + .004, f.y - .010, a.z}; const double t = j / 3.0; V p = a * (1 - t) + b * t; p.y -= .006 * std::sin(PI * t); return p; }, [&](int, int) { return k.soft; }); m.towards(0, {-.2, 1, -.1});
        const size_t f1 = m.F.size(); sheet(m, 13, 3, [&](int i, int j) { V a = i < 10 ? G.at(Gu * i / 9.0, 0) : V{0, 0, 0}; if (i >= 10) { const V e = G.at(Gu, 0), f = foot(e.z); const double t = (i - 9) / 3.0; a = e * (1 - t) + V{f.x + .004, f.y - .010, e.z} * t; } const double in = i < 10 ? 1 : 1 - (i - 9) / 3.0; return a + V{0, -.030 * j * j - .012 * (1 - in), .030 * j * in}; }, [&](int, int) { return k.soft; }); m.towards(f1, {0, 1, .3});
        merged(c, "Interior", m, 50, PK_STATIC, RG);
    }
    // ---------------------------------------------------------------- the dials under their hood
    Msh one;      // things that exist once
    {
        const V o{eye.x, .899, -.077}, f = unit(eye - o), up = unit(V{0, 1, 0} - f * f.y); const Chart ch = plane(o, cross(up, f), up); const int arc = c.lod == 0 ? 10 : c.lod == 1 ? 6 : 3;
        const auto out = rrect(.286, .138, .069, arc), in = rrect(.272, .124, .062, arc); const int N = int(out.size()); auto lip = [](double y) { return .012 + .052 * ramp(-.06, .069, y); };
        const size_t f0 = one.F.size(); const int b = int(one.P.size()); for (int row = 0; row < 7; ++row) for (int i = 0; i < N; ++i) { const P2 a = out[size_t(i)], e = in[size_t(i)]; const double L = lip(a.y); static const double w[7] = {0, 0, .18, .5, .85, 1, 1}; const P2 q = mix(a, e, w[row]); const double z = row == 0 ? -.12 : row == 1 ? L - .005 : row == 2 ? L - .0012 : row == 3 ? L : row == 4 ? L - .0012 : row == 5 ? L - .005 : -.004; one.v(ch(q.x, q.y, z)); }
        for (int row = 0; row < 6; ++row) for (int i = 0; i < N; ++i) { const int j = (i + 1) % N; one.quad(b + row * N + i, b + row * N + j, b + (row + 1) * N + j, b + (row + 1) * N + i, row < 4 ? k.ink : k.plastic); }
        { double q = 0; for (size_t i = f0; i < one.F.size(); ++i) { const V a = one.P[size_t(one.F[i][0])]; if (one.M[i] == k.ink) q += dot(cross(one.P[size_t(one.F[i][1])] - a, one.P[size_t(one.F[i][2])] - a), a - o); } if (q < 0) one.flip(f0); }
        { const int t = one.v(ch(0, 0, -.004)); const int b2 = int(one.P.size()); for (auto& q : in) one.v(ch(q.x, q.y, -.004)); const size_t g = one.F.size(); for (int i = 0; i < N; ++i) one.tri(b2 + i, b2 + (i + 1) % N, t, k.ink); one.towards(g, f); }
        auto num = [](int v) { char t[8]; std::snprintf(t, sizeof t, "%d", v); return std::string(t); };
        dial(c, one, k, shifted(ch, -.0655, 0, .004), .050, 1.25 * PI, -.25 * PI, 9, 5, [=](int i) { return num(i); }, .105, "V12", 8); dial(c, one, k, shifted(ch, .0655, 0, .004), .050, 1.25 * PI, -.25 * PI, 9, 4, [=](int i) { return i % 1 ? std::string() : num(i * 40); }, 0, "KM/H", -1);
    }
    // a clock in the middle of the band, three knobs below
    {
        const double vm = .5 * (r[3] + r[4]); const V p = G.at(.001, vm), n = G.normal(.001, vm); const Chart ch = plane(p + n * .008, {-1, 0, 0}, {0, 1, 0}); lathe(one, plane(p, {-1, 0, 0}, {0, 1, 0}), {{.0300, -.02}, {.0300, .004}, {.0270, .010}}, c.seg(64, 14), {k.bronze}, false);
        dial(c, one, k, ch, .0225, .5 * PI, -1.5 * PI, 12, 1, [](int i) { return i == 12 || i == 3 || i == 6 || i == 9 ? std::to_string(i) : std::string(); }, .84, "", -1);
        for (int i = -1; i <= 1; ++i) { const double va = mix(r[4], r[5], .60); const V q = G.at(std::fabs(i * .062) / .70 * Gu * .98, va); V N = G.normal(std::fabs(i * .062) / .70 * Gu, va); if (i < 0) N.x = -N.x; knob(c, one, plane(V{i * .062, q.y, q.z}, {-1, 0, 0}, unit(V{0, 1, 0} - N * N.y)), .0185, .021, k.metal, k.bronze); }
    }
    // ---------------------------------------------------------------- spine between the seats
    std::vector<int> ro; Net O = weave(D.sheet["omurga"], &ro); face(O, {0, 1.2, -.5}); const double Ou = O.nu - 1;
    {
        const double a = .30 * Ou, b = .655 * Ou; merged(c, "Interior", patch(O, 0, Ou, ro[2], O.nv - 1, h * 1.5, h * 1.5), k.tan, PK_STATIC, RG); merged(c, "Interior", patch(O, 0, a, 0, ro[2], h, h), k.ink, PK_STATIC, RG); merged(c, "Interior", patch(O, a, b, 0, ro[2], h, h), k.wood, PK_STATIC, RG); merged(c, "Interior", patch(O, b, Ou, 0, ro[2], h, h), k.tan, PK_STATIC, RG);
        Msh m; bead(m, O, 0, Ou, ro[2], .0019, .0003, k.bronze); thread(m, O, b + .3, Ou, ro[2] - .35, ro[2] - .35, 0, k.thread); thread(m, O, 0, Ou, ro[2] + .35, ro[2] + .35, 0, k.thread); merged(c, "Interior", m, 50, PK_STATIC, RG);
        for (double u : {a, b}) { std::vector<V> p; for (int i = -12; i <= 12; ++i) { const double v = ro[2] * std::fabs(i) / 12.0; V q = O.at(u, v) + O.normal(u, v) * .0004; if (i < 0) q.x = -q.x; p.push_back(q); } tube(one, p, .0016, 6, k.bronze, false, 0); }
        // lever and start button
        auto on = [&](double t) { const double u = t * Ou; return plane(O.at(u, 0), {-1, 0, 0}, [&] { V d; O.at(u, 0, &d); return unit(d * -1); }()); };
        { const Chart q = on(.42); lathe(one, q, {{.021, -.004}, {.021, .003}, {.018, .0055}, {.010, .0062}, {.0078, .0085}, {.0070, .030}, {.0074, .046}, {.0105, .052}, {.0150, .060}, {.0172, .070}, {.0165, .080}, {.0120, .0865}, {0, .0885}}, c.seg(40, 10), {k.bronze, k.bronze, k.bronze, k.metal, k.metal, k.metal, k.bronze, k.ink, k.ink, k.ink, k.ink, k.bronze}, true); }
        { const Chart q = on(.335); lathe(one, q, {{.0155, -.003}, {.0155, .0030}, {.0142, .0042}, {.0125, .0040}, {.0118, .0022}, {.0112, .0030}, {0, .0036}}, c.seg(40, 10), {k.bronze, k.bronze, k.bronze, k.gap, k.red, k.red}, true); if (!c.lod) script::write(one, q, "START", 0, 0, .0036, .0040, k.white, .13, .30); }
        for (int i = -1; i <= 1; i += 2) { const Chart q = shifted(on(.515), i * .021, 0); lathe(one, q, {{.0135, -.002}, {.0135, .0060}, {.0125, .0072}, {0, .0074}}, c.seg(36, 10), {k.metal, k.metal, k.gloss}, true); }
    }
    // ---------------------------------------------------------------- doors and side walls
    std::vector<int> rd; { for (auto& q : D.sheet["kapi_ic"].at) for (size_t i = 0; i + 1 < c.baseLine.size(); ++i) if ((c.baseLine[i].z - q[0].z) * (c.baseLine[i + 1].z - q[0].z) <= 0) { q[0].x = c.baseLine[i].x - .003; q[0].y = c.baseLine[i].y - .004; } }      // the upper edge follows the foot of the glass
    Net W = weave(D.sheet["kapi_ic"], &rd); face(W, {0, .7, -.4});
    {
        auto uz = [&](double z) { double a = 0, b = W.nu - 1; for (int i = 0; i < 40; ++i) { const double m = .5 * (a + b); if (W.at(m, .5 * W.nv).z > z) a = m; else b = m; } return .5 * (a + b); };
        const double z0 = .33, z1 = -.795; struct Zone { double a, b; const char* part; int kind; }; const Zone zone[3] = {{0, uz(z0 + .004), "Interior", PK_STATIC}, {uz(z0), uz(z1), "Door_F", PK_DOOR}, {uz(z1 - .004), double(W.nu - 1), "Interior", PK_STATIC}};
        for (auto& z : zone) {
            auto go = [&](const Skin& s, int m) { if (z.kind == PK_DOOR) both(c, z.part, s, m, z.kind, RG); else merged(c, z.part, s, m, z.kind, RG); }; auto goM = [&](const Msh& m) { if (z.kind == PK_DOOR) both(c, z.part, m, 50, z.kind, RG); else merged(c, z.part, m, 50, z.kind, RG); };
            go(patch(W, z.a, z.b, 0, rd[1], h * 1.5, h), k.soft); go(patch(W, z.a, z.b, rd[1], rd[2], h * 1.5, h), k.ink); go(patch(W, z.a, z.b, rd[2], rd[4], h, h), k.tan); go(patch(W, z.a, z.b, rd[4], rd[5], h * 1.5, h * 1.5), k.tan); go(patch(W, z.a, z.b, rd[5], W.nv - 1, h * 2, h * 2), k.carpet);
            Msh m; bead(m, W, z.a, z.b, rd[2], .0021, .0006, k.bronze); thread(m, W, z.a, z.b, rd[3], rd[3], .012, k.thread); thread(m, W, z.a, z.b, rd[1], rd[1], -.010, k.thread); goM(m);
        }
        for (double z : {z0, z1}) { Msh g; const double u = uz(z); const int N = 30; sheet(g, N + 1, 2, [&](int i, int j) { const double v = (W.nv - 1) * double(i) / N; const V p = W.at(u, v), q = W.normal(u, v); return p - q * .006 + V{0, 0, j ? .022 : -.022}; }, [&](int, int) { return k.gap; }); g.towards(0, {-1, 0, 0}); merged(c, "Interior", g, 60, PK_STATIC, RG); }
        // pull: one stroke of bronze in the hollow; catch; loudspeaker of woven almonds
        Msh m; { std::vector<V> p; const int N = c.seg(28, 8); for (int i = 0; i <= N; ++i) { const double t = double(i) / N, u = uz(mix(-.02, -.30, t)), v = mix(rd[2], rd[3], mix(.42, .30, t)); p.push_back(W.at(u, v) + W.normal(u, v) * (.004 + .030 * std::pow(std::sin(PI * t), .7))); } sweep(m, p, {0, 1, 0}, [] { std::vector<P2> o; for (int i = 0; i < 12; ++i) { const double a = 2 * PI * i / 12; o.push_back({.0050 * std::cos(a), .0115 * std::sin(a)}); } return o; }(), [&](int i) { return mix(.55, 1.1, std::sin(PI * double(i) / N)); }, k.bronze); }
        { const double u = uz(.13), v = mix(rd[2], rd[3], .45); const V p = W.at(u, v), n = W.normal(u, v); const Chart q = plane(p + n * .002, {0, 0, 1}, {0, 1, 0}); lathe(m, q, {{.040, -.006}, {.040, .0010}, {.0385, .0026}, {.0365, .0010}, {.036, -.002}}, c.seg(56, 14), {k.bronze}, false); lathe(m, q, {{.0365, -.0015}, {0, -.0015}}, c.seg(56, 14), {k.gap}, false); if (c.lod == 0) for (int i = -7; i <= 7; ++i) { const double x = i * .0048, L = std::sqrt(std::max(0.0, .0362 * .0362 - x * x)); std::vector<P2> w; for (int j = 0; j <= 24; ++j) { const double y = mix(-L, L, j / 24.0); w.push_back({x + (i % 2 ? -1 : 1) * .0021 * std::sin(PI * y / .0085), y}); } line(m, q, w, .0011, .0004, k.metal); } }
        both(c, "Door_F", m, 44, PK_DOOR, RG);
    }
    // ---------------------------------------------------------------- floor, foot wells, bulkhead, luggage deck
    {
        Msh m; const double zf = .47, zb = -1.15; auto rect = [&](V a, V b, V d, V e, int mat, V to) { const size_t f0 = m.F.size(); const int N = 6, b0 = int(m.P.size()); for (int i = 0; i <= N; ++i) for (int j = 0; j <= N; ++j) { const double s = double(i) / N, t = double(j) / N; m.v((a * (1 - s) + b * s) * (1 - t) + (e * (1 - s) + d * s) * t); } for (int i = 0; i < N; ++i) for (int j = 0; j < N; ++j) { const int q = b0 + i * (N + 1) + j; m.quad(q, q + N + 1, q + N + 2, q + 1, mat); } m.towards(f0, to); };
        rect({0, .205, .30}, {.75, .205, .30}, {.60, .205, zb}, {0, .205, zb}, k.carpet, {0, 1, 0}); rect({0, .205, .30}, {.75, .205, .30}, {.75, .40, zf}, {0, .40, zf}, k.carpet, {0, .6, -1}); rect({0, .40, zf}, {.75, .40, zf}, {.75, .80, zf - .02}, {0, .86, zf - .02}, k.carpet, {0, 0, -1});
        rect({0, .20, zb}, {.60, .20, zb}, {.60, .825, zb - .03}, {0, .825, zb - .03}, k.tan, {0, 0, 1});
        // deck under the rear window, with a raised rim and two straps
        auto X = [&](double z) { double x = .6; for (size_t i = 0; i + 1 < c.baseLine.size(); ++i) if ((c.baseLine[i].z - z) * (c.baseLine[i + 1].z - z) <= 0) x = mix(c.baseLine[i].x, c.baseLine[i + 1].x, (z - c.baseLine[i].z) / (c.baseLine[i + 1].z - c.baseLine[i].z - 1e-12)); return x - .012; };
        const int N = c.seg(20, 6); const double zt = -2.02, yd = .825; const size_t f0 = m.F.size();
        sheet(m, N + 1, 6, [&](int i, int j) { const double z = mix(zb - .03, zt, double(i) / N), x = X(z); static const double u[6] = {0, .5, .90, .955, .985, 1}, y[6] = {0, 0, 0, .012, .05, .125}; double yy = yd + y[j]; if (j > 2) { double a = .8 * (c.C.nu - 1), b = 3; if (c.C.find(2, {x * u[j] - .01, z}, a, b)) yy = std::min(yy, c.C.at(a, b).y - .034); } return V{x * u[j], yy, z}; }, [&](int, int j) { return j < 3 ? k.carpet : k.ink; }); m.towards(f0, {0, 1, 0});
        rect({0, yd, zt}, {X(zt), yd, zt}, {X(zt), yd + .055, zt - .02}, {0, yd + .10, zt - .02}, k.ink, {0, .2, 1});
        for (int s = 0; s < 1; ++s) { std::vector<V> p; for (int i = 0; i <= 12; ++i) p.push_back({.24, yd + .004, mix(zb - .02, zt + .03, i / 12.0)}); sweep(m, p, {0, 1, 0}, rrect(.034, .005, .0022, 2), [](int) { return 1.0; }, k.tan); const Chart q = plane({.24, yd + .009, -1.52}, {1, 0, 0}, {0, 0, -1}); bezel(m, q, rrect(.052, .040, .006, 4), rrect(.036, .026, .003, 4), -.002, .0035, -.001, .001, k.bronze, k.tan, false); std::vector<V> t{{.24, yd + .008, -1.535}, {.24, yd + .0135, -1.515}, {.24, yd + .0125, -1.500}}; tube(m, t, .0022, 6, k.bronze); }
        merged(c, "Interior", m, 40, PK_STATIC, RG);
        merged(c, "Interior", offset(c.bow, -.0085, true), k.suede, PK_STATIC, RG);      // lining of the bow
        // pedals
        for (auto& q : {std::array<double, 3>{.27, .060, .36}, {.40, .052, .38}}) { const Chart p = plane({q[0], .325, .30}, {-1, 0, 0}, unit(V{0, 1, .45})); plate(one, p, rrect(q[1], q[2] > .37 ? .105 : .060, .008, 3), -.004, .004, .0015, 2, k.metal, k.metal, 0, 0, true); if (c.lod < 2) for (int i = -1; i <= 1; ++i) plate(one, shifted(p, i * .016, 0, .0035), rrect(.007, q[2] > .37 ? .080 : .042, .003, 2), 0, .002, .001, 1, k.rubber, k.rubber); std::vector<V> a{{q[0], .33, .31}, {q[0], .42, .36}, {q[0], .52, .40}}; tube(one, a, .008, 8, k.metal); }
    }
    // ---------------------------------------------------------------- steering wheel
    {
        const V o{D.n("direksiyon", .36), D.n("direksiyon", .81, 1), D.n("direksiyon", -.23, 2)}; const double R = D.n("direksiyon", .176, 3), tilt = D.n("direksiyon", 24, 4) * PI / 180; const V f{0, std::sin(tilt), -std::cos(tilt)}, up{0, std::cos(tilt), std::sin(tilt)}; const Chart ch = plane(o, cross(up, f), up);
        const int n = c.seg(120, 24), K = c.lod == 0 ? 14 : c.lod == 1 ? 8 : 5, b = int(one.P.size()); const size_t f0 = one.F.size();
        for (int i = 0; i < n; ++i) { const double a = 2 * PI * i / n, grip = std::max(std::exp(-std::pow((std::fabs(std::remainder(a, 2 * PI)) - .42) / .26, 2)), std::exp(-std::pow((std::fabs(std::remainder(a - PI, 2 * PI)) - .42) / .26, 2))), r0 = .0136 + .0020 * grip, flat = 1 - .035 * std::pow(ramp(.55, 1, -std::sin(a)), 1.5); for (int j = 0; j < K; ++j) { const double q = 2 * PI * j / K; const double rr = R * flat + r0 * std::cos(q); one.v(ch(rr * std::cos(a), rr * std::sin(a), 1.12 * r0 * std::sin(q))); } }
        for (int i = 0; i < n; ++i) for (int j = 0; j < K; ++j) { const double a = 2 * PI * i / n, d = std::min(std::fabs(std::remainder(a, 2 * PI)), std::fabs(std::remainder(a - PI, 2 * PI))); one.quad(b + i * K + j, b + ((i + 1) % n) * K + j, b + ((i + 1) % n) * K + (j + 1) % K, b + i * K + (j + 1) % K, d < .80 ? k.tan : k.ink); } one.outward(f0);
        if (!c.lod) { std::vector<V> p; for (int i = 0; i < 240; ++i) { const double a = 2 * PI * i / 240, flat = 1 - .035 * std::pow(ramp(.55, 1, -std::sin(a)), 1.5); p.push_back(ch((R * flat - .0132) * std::cos(a), (R * flat - .0132) * std::sin(a), .0060)); } stitches(one, p, f, .0055, .0006, k.thread, true); }
        // three spokes, each a stroke that thins towards the rim, pierced along its middle
        for (double a : {0.0, PI, -.5 * PI}) for (int s = -1; s <= 1; s += 2) { if (a < -.1 && s > 0 && false) continue; std::vector<V> p; const int N = c.seg(22, 6); for (int i = 0; i <= N; ++i) { const double t = double(i) / N, r1 = mix(.040, R * (a < -.1 ? .965 : 1) - .008, t), off = s * (a < -.1 ? mix(.013, .017, t) : mix(.020, .008, std::pow(t, .8))); const double z = -.006 - .012 * (1 - t) * (1 - t) ; p.push_back(ch(r1 * std::cos(a) - off * std::sin(a), r1 * std::sin(a) + off * std::cos(a), z)); } sweep(one, p, f, rrect(.0100, .0062, .002, 2), [&](int i) { return mix(1.15, .85, double(i) / N); }, k.bronze, false, 0); }
        lathe(one, ch, {{0, -.045}, {.040, -.045}, {.050, -.018}, {.052, -.004}, {.0495, .0030}, {.0470, .0042}, {.0455, .0030}, {.0445, .0034}, {.030, .0062}, {0, .0072}}, c.seg(64, 14), {k.plastic, k.plastic, k.bronze, k.bronze, k.bronze, k.gap, k.ink, k.ink, k.ink}, true);
        if (c.lod < 2) for (int s = -1; s <= 1; s += 2) line(one, ch, {{s * .0010, -.0120}, {s * .0125, .0110}, {s * .0092, .0110}}, .0018, .0076, k.bronze);
        // paddles, stalks, column
        for (int s = -1; s <= 1; s += 2) { plate(one, shifted(ch, s * .108, .030, -.034), s > 0 ? rpoly({{-.030, -.018, .008}, {.030, .004, .010}, {.020, .062, .012}, {-.020, .040, .010}}, 4) : rpoly({{.030, -.018, .008}, {.020, .040, .010}, {-.020, .062, .012}, {-.030, .004, .010}}, 4), -.0025, .0025, .0010, 2, k.carbon, k.carbon, 0, 0, true); const V a = ch(s * .035, -.012, -.070), e = ch(s * .150, -.030, -.064); tube(one, {a, a * .5 + e * .5 + V{0, .004, 0}, e}, .0055, 8, k.gloss); lathe(one, plane(e, {0, 1, 0}, {0, 0, s * 1.0}), {{.0056, -.018}, {.0072, -.016}, {.0072, .006}, {0, .008}}, c.seg(20, 7), {k.metal}, true); }
        lathe(one, ch, {{0, -.20}, {.052, -.20}, {.054, -.10}, {.050, -.052}, {.044, -.046}, {0, -.046}}, c.seg(36, 10), {k.plastic}, true);
    }
    // ---------------------------------------------------------------- rear view mirror
    { const V o{0, 1.128, -.075}, n = unit(unit(eye - o) + V{0, .06, -1}), up = unit(V{0, 1, 0} - n * n.y); const Chart q = plane(o, cross(up, n), up); plate(one, q, rrect(.215, .056, .026, c.lod ? 3 : 7), -.012, .0040, .003, 2, k.gloss, k.mirror, 0, 0, true); tube(one, {q(0, .010, -.010), q(0, .045, -.022) + V{0, .012, .04}}, .0065, 8, k.gloss); }

    // ---------------------------------------------------------------- seats
    {
        std::vector<int> rs; Net S = weave(D.sheet["koltuk"], &rs); face(S, {0, .9, -.1}); const double Su = S.nu - 1, last = S.nv - 1; Msh seat;
        const double hu = c.lod == 0 ? .013 : h, hv = c.lod == 0 ? .0042 : c.lod == 1 ? .008 : h; std::vector<Skin> pads{patch(S, 0, Su, 0, rs[1], hu, hv)}; Skin rest = patch(S, 0, Su, rs[1], last, c.lod ? h : .016, c.lod ? h : .010);
        // flutes: rolls of leather side by side, fading out under the knees and at the neck
        { Skin& s = pads[0]; for (size_t i = 0; i < s.P.size(); ++i) { const double x = s.P[i].x, y = s.P[i].y, z = s.P[i].z, on = c.lod < 2 ? std::min(z > -.70 ? 1 - ramp(-.285, -.250, z) : 1.0, 1 - ramp(.835, .885, y)) * (1 - ramp(.136, .150, x)) : 0; s.P[i] = s.P[i] + s.N[i] * (on * .0085 * (std::pow(std::fabs(std::cos(PI * x / .034)), .42) - .78)); } }
        auto solid = [&](const Skin& s, int mat, bool mir) { const int b = int(seat.P.size()); for (auto& p : s.P) seat.v({mir ? -p.x : p.x, p.y, p.z}); for (auto& f : s.F) seat.tri(b + f[0], b + f[mir ? 2 : 1], b + f[mir ? 1 : 2], mat); };
        for (int mir = 0; mir < 2; ++mir) { solid(pads[0], k.tan, mir); solid(rest, k.tan, mir); }
        // shell of woven carbon behind and below
        const int N = c.seg(60, 14), J = c.seg(16, 6); const size_t f0 = seat.F.size(); sheet(seat, N + 1, J + 1, [&](int i, int j) { const double u = Su * i / N, t = -1 + 2.0 * j / J; V e = S.at(u, last); const double back = ramp(.36, .46, double(i) / N); const V away = V{0, -.10 * (1 - back), -.060 * back}; V p{e.x * t, e.y, e.z}; p = p + away * (1 - std::pow(std::fabs(t), 2.6)); const double g = ramp(.74, 1, double(i) / N); V top = S.at(Su, last * std::fabs(t)); if (t < 0) top.x = -top.x; return p + (top - p) * g + V{0, 0, -.022 * std::sin(PI * g) * (1 - t * t)}; }, [&](int, int) { return k.carbon; }); seat.towards(f0, {0, -.7, -1});
        Msh seam; if (!c.lod) for (int mir = 0; mir < 2; ++mir) { Msh q; thread(q, S, 1.5, Su - 1, rs[2], rs[2], .004, k.thread); std::vector<V> pp; for (int i = 0; i <= 150; ++i) { const double u = mix(.6, Su - .8, i / 150.0); pp.push_back(S.at(u, rs[4]) + S.normal(u, rs[4]) * .0008); } tube(q, pp, .0021, 5, k.ink, false, 0); if (mir) q.mirror(); seam.add(q); }
        // rails and belt catch
        Msh low; for (double x : {-.19, .19}) { std::vector<V> p{{x, .222, -.28}, {x, .222, -.95}}; sweep(low, p, {0, 1, 0}, rrect(.030, .024, .004, 2), [](int) { return 1.0; }, k.metal, false, 1); }
        for (int s = -1; s <= 1; s += 2) { const V d{s * eye.x, 0, 0}; Part& P = c.part("Interior"); for (Msh m : {seat, seam, low}) { for (auto& p : m.P) p = p + d; put(P, m, 62, false, RG); } }
        // belts: from the side wall over the shoulder of the backrest down to the sill
        Msh w; std::vector<V> p{{.690, .93, -1.02}, {.672, .80, -1.02}, {.662, .60, -1.00}, {.660, .30, -.96}}; sweep(w, spline(p, 6), {1, 0, 0}, rrect(.046, .0016, .0006, 1), [](int) { return 1.0; }, k.web, false, 0); plate(w, plane({.655, .56, -.985}, {0, 0, 1}, {0, 1, 0}), rrect(.054, .060, .006, 3), -.004, .004, .001, 1, k.metal, k.metal, 0, 0, true); merged(c, "Interior", w, 40, PK_STATIC, RG);
    }
    put(c.part("Interior"), one, 38, false, RG);
    c.out.sockets.push_back({"SKT_Camera_Driver", {float(eye.x), float(eye.y), float(eye.z)}}); c.out.sockets.push_back({"SKT_Camera_Hood", {0, 1.02f, .72f}});
    (void)moved; (void)turnTo;
}
}  // namespace vg::lev
