// vk_levriero_wheel.cpp - the Levriero's wheels: tyre with a cut tread, forged rim drawn with the same pen as the body, brakes
//
// Seven stems leave the hub deep and narrow and part into two tines that bow round an almond, the outline of the lamps.
// Every stroke starts edge-on at the hub and turns its flat side out towards the rim, as a reed pen does in a curve.
#include "vk_levriero_int.h"
#include "vk_wheel.h"
#include <cmath>
#include <functional>

namespace vg::lev {
namespace {
struct Size { double R, w, rim; bool rear; };
V pt(double r, double a, double x) { return {x, r * std::cos(a), r * std::sin(a)}; }
const Chart AXLE = [](double a, double b, double z) { return V{-z, a, b}; };      // turned parts: third axis points out of the car

// A forged stroke from station 0 to 1. Its section has a ridge along the front, off the middle, so its two flats never catch the same light.
struct Stroke { std::function<double(double)> r, ang, half, front, deep, ridge, turn; double bevel = .0016; int steps = 26; };
void stroke(Msh& m, const Stroke& s, int n, int face, int side) {
    const int b = int(m.P.size()), C = 9; const size_t f0 = m.F.size();
    for (int i = 0; i <= n; ++i) {
        const double t = mix(double(i) / n, 1 - (1 - double(i) / n) * (1 - double(i) / n), .45), r = s.r(t), a = s.ang(t), h = s.half(t), xf = s.front(t), d = s.deep(t), k = s.turn(t), e = std::min(s.bevel, .3 * h), rg = s.ridge(t);
        const double q[C][2] = {{-h * .82, d}, {-h, d * .55}, {-h, e * 1.3}, {-h + e, 0}, {h * .16, -rg}, {h - e, 0}, {h, e * 1.3}, {h, d * .55}, {h * .82, d}};
        for (auto& p : q) { const double u = p[0] * std::cos(k) + p[1] * std::sin(k), x = p[1] * std::cos(k) - p[0] * std::sin(k); m.v(pt(r, a + u / r, xf + x)); }
    }
    for (int i = 0; i < n; ++i) for (int j = 0; j < C; ++j) { const int j2 = (j + 1) % C; m.quad(b + i * C + j, b + i * C + j2, b + (i + 1) * C + j2, b + (i + 1) * C + j, j == 3 || j == 4 ? face : side); }
    m.outward(f0);
}

Msh rim(Car& c, const Size& z) {
    Msh m; const int main = c.mat("Rim_Main"), face = c.mat("Rim_Machined"), barrel = c.mat("Rim_Barrel_Dark"), bronze = c.mat("Bronze_Satin"), black = c.mat("Plastic_Black_Gloss");
    const double R = z.rim, xo = -(.5 * z.w - .014), xi = .5 * z.w - .020, hub = z.rear ? -.052 : -.078; const int seg = c.seg(144, 28);
    // barrel: rolled lip, bead seat, well behind the spokes, inner flange
    turned(m, AXLE, {{R - .012, -xi + .004}, {R + .004, -xi + .002}, {R + .010, -xi + .006}, {R + .006, -xi + .012}, {R - .004, -xi + .016}, {R - .012, -xi + .05}, {R - .030, -xi + .075}, {R - .030, -xo - .075}, {R - .012, -xo - .05}, {R - .004, -xo - .016}, {R + .006, -xo - .012}, {R + .010, -xo - .006}, {R + .0095, -xo - .002}, {R + .0065, -xo}, {R + .001, -xo - .0004}, {R - .0035, -xo - .003}, {R - .0065, -xo - .008}, {R - .010, -xo - .026}, {R - .021, -xo - .050}, {R - .0235, -xo - .085}, {R - .0235, -xi + .060}, {R - .014, -xi + .020}, {R - .012, -xi + .004}},
        seg, {barrel, barrel, barrel, barrel, barrel, barrel, barrel, barrel, barrel, main, main, main, face, face, face, main, main, barrel, barrel, barrel, barrel, barrel}, true);
    // strokes
    const int N = 7, n = c.seg(38, 7); const double r0 = .046, r1 = R - .0042, sw = .15;
    auto xf = [=](double r) { const double t = clamp01((r - r0) / (r1 - r0)); return mix(hub, xo + .0072, std::pow(t, 1.55)); };      // hollow face
    auto sweep = [=](double r) { return sw * std::pow(clamp01((r - r0) / (r1 - r0)), 1.25); };
    for (int k = 0; k < N; ++k) {
        const double a0 = 2 * PI * k / N;
        for (int s = -1; s <= 1; s += 2) {      // the two tines run side by side in the stem, then part
            Stroke t; t.r = [=](double q) { return mix(r0, r1, q); };
            // sideways from the middle of the stem: next to each other at the hub, drifting apart, straight into the rim
            auto side = [=](double r) { const double q = std::pow(clamp01((r - r0) / (r1 - r0)), 1.30), g = q * q * q * (q * (6 * q - 15) + 10); return mix(.0066, r1 * PI / N * .52, g); };
            t.half = [=](double q) { return mix(.0092, .0062, ramp(0, .55, q)) + .0026 * ramp(.55, 1, q) + .0240 * std::pow(ramp(.78, 1, q), 3.0); };
            t.ang = [=](double q) { const double r = mix(r0, r1, q); return a0 + sweep(r) + s * side(r) / r; };
            t.front = [=](double q) { return xf(mix(r0, r1, q)); };
            t.deep = [=](double q) { return mix(.040, .021, ramp(0, .9, q)); };
            t.ridge = [h = t.half](double q) { return .30 * std::min(h(q), .0092) * (1 - .75 * ramp(.86, 1, q)); };      // the ridge runs out where the foot spreads
            t.turn = [=](double q) { return -s * mix(.34, .05, ramp(.05, .95, q)); };
            stroke(m, t, n, face, main);
        }
    }
    // hub with the central nut
    turned(m, AXLE, {{.028, -hub - .062}, {.060, -hub - .060}, {.064, -hub - .030}, {.058, -hub - .010}, {.053, -hub - .0025}, {.050, -hub}, {.041, -hub + .0005}, {.040, -hub - .003}, {.028, -hub - .004}}, c.seg(72, 14), {main, main, main, main, face, face, black, black}, true);
    { std::vector<P2> o; const int g = c.lod < 2 ? 5 : 2; for (int k = 0; k < 6; ++k) for (int j = 0; j < 2 * g; ++j) { const double a = 2 * PI * (k + j / (2.0 * g)) / 6, notch = j < g ? 0 : .0042 * std::sin(PI * (j - g) / g); o.push_back({(.0365 - notch) * std::cos(a), (.0365 - notch) * std::sin(a)}); }      // six ears
      plate(m, AXLE, o, -hub - .006, -hub + .017, .0022, c.lod ? 1 : 3, bronze, bronze); }
    turned(m, AXLE, {{.0275, -hub + .0168}, {.0268, -hub + .0205}, {.0250, -hub + .0218}, {.0236, -hub + .0205}, {.0230, -hub + .0190}, {0, -hub + .0190}}, c.seg(48, 12), {face, face, face, black, black}, false);
    if (c.lod < 2) for (int s = -1; s <= 1; s += 2) line(m, AXLE, {{s * .0015, -.0135}, {s * .0128, .0110}, {s * .0092, .0110}}, .0020, -hub + .0195, bronze);      // the V, one stroke each side
    return m;
}

Msh tyre(Car& c, const Size& z) {
    Msh m; const int rub = c.mat("Tyre_Rubber"); const double R = z.R, w = .5 * z.w, b = z.rim, h = R - b;
    auto crown = [=](double x) { return R - .0045 * std::pow(std::fabs(x) / (.80 * w), 2.2); };
    // walls and shoulders, from the bead to the edge of the tread, both sides
    std::vector<P2> k = {{b - .004, .80 * w}, {b + .006, .86 * w}, {b + .012, .925 * w}, {b + .20 * h, .968 * w}, {b + .42 * h, .995 * w}, {b + .60 * h, .990 * w}, {b + .76 * h, .960 * w}, {b + .885 * h, .905 * w}, {b + .955 * h, .855 * w}, {crown(.79 * w) - .0008, .80 * w}};
    std::vector<V> kv; for (auto& q : k) kv.push_back({q.x, q.y, 0}); const auto fine = spline(kv, c.lod == 0 ? 4 : c.lod == 1 ? 3 : 1);
    for (int s = -1; s <= 1; s += 2) { std::vector<P2> pr; for (auto& q : fine) pr.push_back({q.x, -s * q.y}); const size_t f0 = m.F.size(); turned(m, AXLE, pr, c.seg(144, 26), {rub}, false); double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])], e = m.P[size_t(m.F[i][1])], g = m.P[size_t(m.F[i][2])]; o += dot(cross(e - a, g - a), V{a.x, a.y * .3, a.z * .3}); } if (o < 0) m.flip(f0); }
    // tread: ribs, grooves with sloping walls and slots cut across the shoulders
    struct Col { double x, d; bool slot; }; std::vector<Col> col; const double e = .80 * w, dep = .0068, g = z.rear ? .0100 : .0088;
    const std::vector<double> gr = z.rear ? std::vector<double>{-.47, -.16, .16, .47} : std::vector<double>{-.46, -.14, .18, .50}; double from = -e; const int in = c.lod == 0 ? 3 : 1;
    auto ribTo = [&](double to, bool slot) { for (int i = 0; i <= in; ++i) col.push_back({mix(from, to, double(i) / in), 0, slot}); };
    for (size_t i = 0; i < gr.size(); ++i) { const double x = gr[i] * w; ribTo(x - .5 * g, i == 0); if (c.lod < 3) { col.push_back({x - .32 * g, dep, false}); col.push_back({x + .32 * g, dep, false}); } from = x + .5 * g; }
    ribTo(e, true);
    const int pitch = z.rear ? 74 : 70, per = c.lod == 0 ? 4 : c.lod == 1 ? 4 : 1, A = c.lod < 2 ? pitch * per : c.seg(144, 26); const int b0 = int(m.P.size()), K = int(col.size()); const size_t f0 = m.F.size();
    static const double cut[4] = {0, .035, .150, .185};
    for (int i = 0; i < A; ++i) for (int j = 0; j < K; ++j) {
        double a = 2 * PI * i / A, d = col[size_t(j)].d; const double x = col[size_t(j)].x;
        if (c.lod < 2) { a = 2 * PI * (i / per + cut[i % per]) / pitch + .050 * std::pow(std::fabs(x) / e, 2) + .03 * std::sin(2.4 * x / e); if (col[size_t(j)].slot && (i % per == 1 || i % per == 2)) d = dep * .8; }
        m.v(pt(crown(x) - d, a, x));
    }
    for (int i = 0; i < A; ++i) for (int j = 0; j + 1 < K; ++j) { const int i2 = (i + 1) % A; m.quad(b0 + i * K + j, b0 + i * K + j + 1, b0 + i2 * K + j + 1, b0 + i2 * K + j, rub); }
    { double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])], q = m.P[size_t(m.F[i][1])], r = m.P[size_t(m.F[i][2])]; o += dot(cross(q - a, r - a), V{0, a.y, a.z}); } if (o < 0) m.flip(f0); }
    return m;
}

// maker's name in raised letters, in place of the flat ones of the plain wall; the word reads the same on both sides of the car
Msh letters(Car& c, const Part& tyre, const Size& z) {
    Msh m; const int mat = c.mat("Tyre_Letter"); const int B = 96; std::vector<double> wall(B + 1, 1e9); const double r0 = z.rim + .006, h = z.R - r0; for (auto& v : tyre.verts) { const double r = std::hypot(v.pos[1], v.pos[2]); const int k = int((r - r0) / h * B + .5); if (k >= 0 && k <= B) wall[size_t(k)] = std::min(wall[size_t(k)], double(v.pos[0])); }
    int last = -1; for (int k = 0; k <= B; ++k) if (wall[size_t(k)] < 1e8) { if (last >= 0) for (int q = last + 1; q < k; ++q) wall[size_t(q)] = mix(wall[size_t(last)], wall[size_t(k)], double(q - last) / (k - last)); last = k; }
    auto x = [&](double r) { const double t = clamp01((r - r0) / h) * B; const int k = std::min(B - 1, int(t)); return mix(wall[size_t(k)], wall[size_t(k + 1)], t - k); }; const double rc = r0 + .50 * h, size = std::min(.0235, .30 * h);
    for (int s = 0; s < 2; ++s) { const double a0 = .5 * PI + s * PI; const Chart on = [&, a0](double a, double b, double up) { const double g = a0 - a / rc, r = rc + b; return V{x(r) - .0014 - up, r * std::sin(g), r * std::cos(g)}; }; script::write(m, on, "AMUTUMA", 0, 0, size, .0024, mat, .17, .40, true);
        for (int e = -1; e <= 1; e += 2) for (int k = 0; k < 9; ++k) { const double a = e * (.128 + .0085 * k); line(m, on, {{a, -.45 * size}, {a, .45 * size}}, .0030 - .00022 * k, .0012, mat); } }
    return m;
}

// carbon-ceramic disc on a bronze bell; blades between its two faces
Msh disc(Car& c, const Size& z) {
    Msh m; const int d = c.mat("Brake_Disc"), bell = c.mat("Brake_Bell"), steel = c.mat("Alu_Satin"); const double R = z.rear ? .198 : .205, ri = R - .074, x = z.rear ? .016 : -.002; const int seg = c.seg(120, 24);      // x: outer face
    for (int s = 0; s < 2; ++s) { const double a = -x - s * .034, t = s ? 1 : -1; const size_t f0 = m.F.size(); turned(m, AXLE, {{ri, a + .0120 * t}, {ri, a + .0010 * t}, {ri + .001, a}, {mix(ri, R, .5), a}, {R - .0012, a}, {R, a + .0012 * t}, {R, a + .0120 * t}, {ri, a + .0120 * t}}, seg, {d}, false); m.outward(f0); }
    if (c.lod < 2) { const int n = 48; for (int k = 0; k < n; ++k) { const double a = 2 * PI * k / n, w = .0045; const size_t f0 = m.F.size(); const int b = int(m.P.size()); for (int i = 0; i < 2; ++i) for (int j = 0; j < 4; ++j) m.v(pt(i ? R - .001 : ri + .001, a + (i ? .16 : 0) + (j == 0 || j == 3 ? -w : w) / R, x + (j < 2 ? .011 : .023))); for (int j = 0; j < 4; ++j) m.quad(b + j, b + (j + 1) % 4, b + 4 + (j + 1) % 4, b + 4 + j, d); m.quad(b + 4, b + 5, b + 6, b + 7, d); m.outward(f0); } }
    turned(m, AXLE, {{ri + .006, -x + .0004}, {ri - .004, -x + .0015}, {ri - .014, -x + .004}, {ri - .024, -x + .022}, {ri - .032, -x + .026}, {.04, -x + .026}, {.04, -x + .010}, {ri - .036, -x + .010}, {ri - .010, -x - .004}, {ri + .006, -x + .0004}}, c.seg(80, 18), {bell}, true);
    if (c.lod < 2) for (int k = 0; k < 10; ++k) { const double a = 2 * PI * k / 10; const V o = pt(ri - .003, a, x - .001); turned(m, [=](double p, double q, double h) { return o + V{-h, p, q}; }, {{.0052, 0}, {.0052, .0040}, {.0042, .0048}, {0, .0048}}, 6, {steel}, false); }
    return m;
}

// monobloc caliper: one shape swept round the disc, waisted between the pistons
Msh caliper(Car& c, const Size& z) {
    Msh m; const int body = c.mat("Caliper_Paint"), steel = c.mat("Alu_Satin"), dark = c.mat("Panel_Gap"), pad = c.mat("Plastic_Black_Satin"); const double R = z.rear ? .198 : .205, x = z.rear ? .016 : -.002, half = z.rear ? .43 : .56, am = z.rear ? 1.30 : -1.38, thick = .034; const int P = z.rear ? 2 : 3;
    auto bulge = [=](double t) { double b = 0; for (int k = 0; k < P; ++k) { const double d = (t - (P == 3 ? .64 * (k - 1) : .74 * (k - .5))) / (P == 3 ? .30 : .36); b = std::max(b, std::exp(-d * d * 1.6)); } return b; };
    const int n = c.seg(56, 10), arc = c.lod < 2 ? 3 : 1; const int b0 = int(m.P.size()); int K = 0;
    for (int i = 0; i <= n; ++i) {
        const double t = -1 + 2.0 * i / n, a = am + half * t, end = std::sqrt(std::max(0.0, 1 - std::pow(std::fabs(t), 7))), q = bulge(t), rI = R - mix(.050, .072, q * end), rO = R + mix(.008, .0205, end), xo = x - mix(.018, mix(.036, .0475, q), end), xi = x + thick + mix(.014, mix(.032, .042, q), end);
        const std::vector<P3> k = {{rI, x - .004, .002}, {rI, xo + .004, .006}, {rI + .010, xo, .006}, {R - .012, xo + .001, .012}, {rO, xo + .018, .010}, {rO, xi - .016, .010}, {R - .012, xi, .010}, {rI, xi, .006}, {rI, x + thick + .004, .002}, {R + .0045, x + thick + .004, .003}, {R + .0045, x - .004, .003}};
        std::vector<P2> o; fillet(k.data(), int(k.size()), arc, true, o); K = int(o.size()); for (auto& p : o) m.v(pt(p.x, a, p.y));
    }
    for (int i = 0; i < n; ++i) for (int j = 0; j < K; ++j) { const int j2 = (j + 1) % K; m.quad(b0 + i * K + j, b0 + i * K + j2, b0 + (i + 1) * K + j2, b0 + (i + 1) * K + j, body); }
    for (int e = 0; e < 2; ++e) { V g{0, 0, 0}; const int b = b0 + (e ? n * K : 0); for (int j = 0; j < K; ++j) g = g + m.P[size_t(b + j)] * (1.0 / K); (void)g; const int h = K; for (int j = 1; j + 2 < h - j + 0; ++j) { const int p = b + j - 1, q = b + j, r = b + h - 1 - j, s2 = b + h - j; if (e) { m.tri(p, q, r, body); m.tri(p, r, s2, body); } else { m.tri(p, r, q, body); m.tri(p, s2, r, body); } } }
    m.outward(0);
    if (c.lod < 2) {
        auto on = [=](double t, double r, double lift) { const double a = am + half * t, q = bulge(t); const V o = pt(r, a, x - mix(.036, .0475, q) - lift); const V up{0, std::cos(a), std::sin(a)}, al{0, -std::sin(a), std::cos(a)}; return Chart([=](double u, double v, double w) { return o + al * u + up * v + V{-w, 0, 0}; }); };
        for (int k = 0; k < P; ++k) { const double t = P == 3 ? .64 * (k - 1) : .74 * (k - .5); turned(m, on(t, R - .036, 0), {{.0175, -.010}, {.0175, .0008}, {.0166, .0018}, {.0150, .0018}, {.0142, .0006}, {.0060, .0006}, {.0054, .0014}, {0, .0014}}, c.seg(32, 10), {body, body, body, dark, body, body, body}, false); }
        for (int e = -1; e <= 1; e += 2) turned(m, on(.93 * e, R - .022, -.012), {{.0070, -.004}, {.0070, .0060}, {.0056, .0074}, {.0040, .0074}, {.0038, .0040}, {0, .0040}}, 6, {steel, steel, steel, dark, dark}, false);
        // pads and the plate that holds them, seen from the gap over the disc
        for (int e = 0; e < 2; ++e) { const double x0 = e ? x + thick + .0008 : x - .0128; const size_t f0 = m.F.size(); const int b = int(m.P.size()), N = 12; for (int i = 0; i <= N; ++i) { const double a = am + half * .80 * (-1 + 2.0 * i / N); for (int j = 0; j < 4; ++j) m.v(pt(j == 0 || j == 3 ? R - .066 : R + .002, a, x0 + (j < 2 ? 0 : .012))); } for (int i = 0; i < N; ++i) for (int j = 0; j < 4; ++j) m.quad(b + 4 * i + j, b + 4 * i + (j + 1) % 4, b + 4 * i + 4 + (j + 1) % 4, b + 4 * i + 4 + j, pad); m.outward(f0); }
        // the V on the cheek
        { const double t0 = P == 3 ? .32 : 0; for (double t : {t0, -t0}) { const Chart q = on(t, R - .036, P == 3 ? -.0002 : .0004); for (int s = -1; s <= 1; s += 2) line(m, q, {{s * .0010, -.0085}, {s * .0086, .0070}, {s * .0062, .0070}}, .0016, .0006, dark); if (t0 == 0) break; } }
    }
    return m;
}
}  // namespace
void wheels(Car& c) {
    Draft& D = c.D;
    for (int k = 0; k < 2; ++k) {
        const Size z{D.n("teker", k ? .377 : .363, k ? 4 : 1), D.n("teker", k ? .325 : .275, k ? 5 : 2), D.n("teker", k ? .279 : .267, k ? 6 : 3), k == 1}; auto& w = k ? c.out.wheelRear : c.out.wheel;
        auto add = [&](const char* name, int kind, const Msh& m, double crease) { Part p; p.name = name; p.kind = kind; put(p, m, crease, false, RG_WHEELS); w.push_back(std::move(p)); };
        add(k ? "TyreRear" : "TyreFront", PK_WHEEL_ROT, tyre(c, z), 44); { Part wall = tyreWall(w.back(), float(z.R), float(z.rim + .006), c.lod, false); if (!wall.indices.empty()) { for (auto& v : wall.verts) v.uv[1] = RG_WHEELS; w.push_back(std::move(wall)); } if (c.lod == 0) add("Tyre_Wall", PK_WHEEL_ROT, letters(c, w[size_t(0)], z), 30); }
        add("Rim", PK_WHEEL_ROT, rim(c, z), 22); add("Brake_Disc", PK_WHEEL_ROT, disc(c, z), 36); add(k ? "CaliperRear" : "CaliperFront", PK_WHEEL_FIXED, caliper(c, z), 34); { Msh u; const int satin = c.mat("Plastic_Black_Satin"); turned(u, AXLE, {{0, -.115}, {.045, -.115}, {.048, -.050}, {.078, -.040}, {.078, -.030}, {0, -.030}}, c.seg(28, 8), {satin}, true); if (c.lod < 3) for (int s = -1; s <= 1; s += 2) tube(u, {{.05, -.03 * s, .02 * s}, {.075, -.10, .05 * s}, {.10, -.135, .06 * s}}, .013, 8, satin); add("Upright", PK_WHEEL_FIXED, u, 40); }
    }
}
}  // namespace vg::lev
