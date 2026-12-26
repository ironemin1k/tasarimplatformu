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



}  // namespace
void wheels(Car& c) {
    Draft& D = c.D;
    for (int k = 0; k < 2; ++k) {
        const Size z{D.n("teker", k ? .377 : .363, k ? 4 : 1), D.n("teker", k ? .325 : .275, k ? 5 : 2), D.n("teker", k ? .279 : .267, k ? 6 : 3), k == 1}; const Brake br = k ? Brake{.198, .074, .016, 1.30, .43, 2} : Brake{.205, .074, -.002, -1.38, .56, 3}; auto& w = k ? c.out.wheelRear : c.out.wheel;
        auto add = [&](const char* name, int kind, const Msh& m, double crease) { Part p; p.name = name; p.kind = kind; put(p, m, crease, false, RG_WHEELS); w.push_back(std::move(p)); };
        add(k ? "TyreRear" : "TyreFront", PK_WHEEL_ROT, tyre(c, z), 44); { Part wall = tyreWall(w.back(), float(z.R), float(z.rim + .006), c.lod, false); if (!wall.indices.empty()) { for (auto& v : wall.verts) v.uv[1] = RG_WHEELS; w.push_back(std::move(wall)); } if (c.lod == 0) add("Tyre_Wall", PK_WHEEL_ROT, letters(c, w[size_t(0)], z), 30); }
        add("Rim", PK_WHEEL_ROT, rim(c, z), 22); add("Brake_Disc", PK_WHEEL_ROT, disc(c, br), 36); add(k ? "CaliperRear" : "CaliperFront", PK_WHEEL_FIXED, caliper(c, br), 34); { Msh u; const int satin = c.mat("Plastic_Black_Satin"); turned(u, AXLE, {{0, -.115}, {.045, -.115}, {.048, -.050}, {.078, -.040}, {.078, -.030}, {0, -.030}}, c.seg(28, 8), {satin}, true); if (c.lod < 3) for (int s = -1; s <= 1; s += 2) tube(u, {{.05, -.03 * s, .02 * s}, {.075, -.10, .05 * s}, {.10, -.135, .06 * s}}, .013, 8, satin); add("Upright", PK_WHEEL_FIXED, u, 40); }
    }
}
}  // namespace vg::lev
