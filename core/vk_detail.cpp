// vk_detail.cpp - scanned and computed surface patterns and their texture coordinates.
#include "vk_detail.h"
#include "vk_format.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "../third_party/stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace vg {
namespace {
const float kPi = 3.14159265358979f;
const int kSize = 512;
bool has(const std::string& s, const char* p) { return s.find(p) != std::string::npos; }

uint32_t hash(int x, int y, int s) { uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(s) * 2147483647u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
float rnd(int x, int y, int s) { return float(hash(x, y, s) & 0xffffff) / 16777215.f; }
int wrap(int a, int n) { a %= n; return a < 0 ? a + n : a; }
float smooth(float a, float b, float x) { float t = std::min(1.f, std::max(0.f, (x - a) / (b - a))); return t * t * (3 - 2 * t); }
// value noise and cell noise on an n x m lattice that repeats
float noise(float u, float v, int n, int m, int s) {
    float x = u * n, y = v * m; int i = int(std::floor(x)), j = int(std::floor(y)); float a = x - i, b = y - j; a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b);
    auto r = [&](int p, int q) { return rnd(wrap(p, n), wrap(q, m), s); };
    return (r(i, j) * (1 - a) + r(i + 1, j) * a) * (1 - b) + (r(i, j + 1) * (1 - a) + r(i + 1, j + 1) * a) * b;
}
void cells(float u, float v, int n, int s, float* f1, float* f2) {
    float x = u * n, y = v * n; int i = int(std::floor(x)), j = int(std::floor(y)); float a = 9, b = 9;
    for (int q = -1; q <= 1; ++q) for (int p = -1; p <= 1; ++p) {
        int ci = wrap(i + p, n), cj = wrap(j + q, n);
        float dx = i + p + 0.15f + 0.7f * rnd(ci, cj, s) - x, dy = j + q + 0.15f + 0.7f * rnd(ci, cj, s + 1) - y, d = std::sqrt(dx * dx + dy * dy);
        if (d < a) { b = a; a = d; } else if (d < b) b = d;
    }
    *f1 = a; *f2 = b;
}

const int kTows = 16, kSpots = 4;      // tows of carbon and spots of engine turning to a repeat (vk_shade.h counts the same)
// height in millimetres, roughness factor and occlusion of one texel
struct H { float h, r, o, t[3] = {1, 1, 1}; H(float h_, float r_, float o_, float t_ = 1) : h(h_), r(r_), o(o_), t{t_, t_, t_} {} H(float h_, float r_, float o_, float a, float b, float c) : h(h_), r(r_), o(o_), t{a, b, c} {} H() : h(0), r(1), o(1) {} };      // t: tone, a factor of the colour
float fbm(float u, float v, int n, int s) { return .5f * noise(u, v, n, n, s) + .27f * noise(u, v, 2 * n, 2 * n, s + 1) + .15f * noise(u, v, 4 * n, 4 * n, s + 2) + .08f * noise(u, v, 8 * n, 8 * n, s + 3); }
H sample(int kind, float u, float v) {
    switch (kind) {
    case DK_LEATHER: {   // pebbles with soft valleys, a second finer set, a few pores
        float w = 0.012f * (noise(u, v, 9, 9, 5) - 0.5f), a, b, c, d;
        cells(u + w, v - w, 34, 11, &a, &b); cells(u, v, 71, 17, &c, &d);
        float peb = smooth(0.f, 0.34f, b - a), fine = smooth(0.f, 0.4f, d - c), pore = smooth(0.10f, 0.f, c) * (rnd(int(u * 71), int(v * 71), 3) > 0.7f ? 1.f : 0.f);
        return {0.075f * peb + 0.018f * fine - 0.03f * pore + 0.03f * noise(u, v, 6, 6, 2), 1.f - 0.16f * peb, 0.74f + 0.26f * peb};
    }
    case DK_CLOTH: {     // suede: short fibres combed in patches
        float n = noise(u, v, 128, 128, 21), m = noise(u, v, 256, 200, 22), p = noise(u, v, 7, 7, 23);
        return {0.05f * n + 0.05f * m + 0.02f * p, 0.90f + 0.10f * p, 0.82f + 0.18f * n};
    }
    case DK_CARPET: {    // loops standing close together
        float a, b; cells(u, v, 58, 31, &a, &b);
        float loop = std::sqrt(std::max(0.f, 1.f - std::min(1.f, a * 1.5f) * std::min(1.f, a * 1.5f))), f = noise(u, v, 230, 230, 33);
        return {0.42f * loop + 0.10f * f, 1.f, 0.45f + 0.55f * loop};
    }
    case DK_SOFT: {      // moulded dash skin: fine even grain
        float a, b; cells(u, v, 60, 41, &a, &b); float g = smooth(0.f, 0.3f, b - a);
        return {0.045f * g + 0.012f * noise(u, v, 12, 12, 43), 1.f - 0.10f * g, 0.86f + 0.14f * g};
    }
    case DK_TYRE: case DK_TREAD: {      // v 0..0.5 sidewall from the bead outwards, 0.5..1 tread from edge to edge
        const float film = fbm(u, 2 * v, 3, 54), rub = fbm(u, 2 * v, 11, 58);
        if (v < 0.5f) {
            const float s = v * 2; float h = 0, o = 1, r = .74f;
            for (float c : {0.045f, 0.068f, 0.091f}) h += 0.30f * smooth(0.0085f, 0.003f, std::fabs(s - c));     // rings round the bead, for the fitter's eye
            h += 0.7f * smooth(0.10f, 0.12f, s) * smooth(0.17f, 0.15f, s);                                  // rim protector
            for (float c : {0.24f, 0.27f, 0.765f, 0.80f}) h += 0.42f * smooth(0.0065f, 0.0025f, std::fabs(s - c));    // moulding rings
            const float band = smooth(0.315f, 0.33f, s) * smooth(0.74f, 0.725f, s), rib = 0.5f + 0.5f * std::sin(2 * kPi * u * 72);
            h += band * 0.15f * rib; r += 0.16f * band * (1 - rib);                                          // fine radial serration: dull in its valleys
            const float mould = smooth(0.0022f, 0.0008f, std::fabs(u - .5f)) * smooth(0.20f, 0.26f, s); h += 0.13f * mould;      // where two parts of the mould met
            for (int q = 0; q < 2; ++q) for (float c : {0.285f, 0.755f, 0.845f}) { const float du = (u - (.25f + .5f * q)) * 210.f, dv = (s - c) * 120.f, d = std::sqrt(du * du + dv * dv); h += 0.55f * smooth(.55f, .25f, d); }      // stubs of the vents, cut short
            if (kind == DK_TYRE) { const float blk = smooth(0.86f, 0.90f, s) * (0.5f + 0.5f * std::sin(2 * kPi * u * 6) > 0.18f ? 1.f : 0.f); h += 1.2f * blk; o -= 0.25f * smooth(0.86f, 0.90f, s) * (1 - blk); }      // shoulder blocks
            const float kerb = smooth(.80f, .93f, s) * smooth(.45f, .62f, rub), bloom = smooth(.40f, .70f, film);      // the shoulder is rubbed grey; wax that keeps rubber young blooms out brownish elsewhere
            r += .14f * (film - .5f) + .22f * kerb; const float t = .86f + .22f * film + .9f * kerb;
            return {h + 0.02f * noise(u, v, 90, 90, 51), r, o, t * (1 + .16f * bloom), t * (1 + .06f * bloom), t * (1 - .06f * bloom)};
        }
        const float t = (v - 0.5f) * 2; float g = 0;
        const float side = std::fabs(t - 0.5f) * 2, skew = 0.35f * (t - 0.5f), sh = smooth(0.66f, 0.70f, side);
        if (kind == DK_TYRE) {
            for (float c : {0.22f, 0.41f, 0.59f, 0.78f}) g = std::max(g, smooth(0.030f, 0.018f, std::fabs(t - c)));   // four long grooves
            const float ph = u * 6 + skew * (t < 0.5f ? 1.f : -1.f) * 2, sip = std::fabs(ph - std::floor(ph) - 0.5f);
            g = std::max(g, smooth(0.060f, 0.035f, sip) * sh);                                                         // shoulder slots
        }
        float p2 = u * 12 - skew * 3 + (kind == DK_TREAD ? .05f * std::sin(2 * kPi * t * 9) : 0.f), s2 = std::fabs(p2 - std::floor(p2) - 0.5f);
        g = std::max(g, 0.45f * smooth(0.045f, 0.02f, s2) * (1 - sh));                                             // sipes
        // what runs on the road is worn grey: grit has drawn fine lines across it and sits in its pores
        const float run = smooth(.03f, .12f, t) * smooth(.97f, .88f, t) * (1 - g), drag = noise(u, v, 40, 420, 55) * .6f + noise(u, v, 90, 260, 56) * .4f, grit = smooth(.80f, .92f, noise(u, v, 190, 190, 57));
        const float tone = .80f + run * (.62f + .40f * film + .30f * (drag - .5f) + .9f * grit);
        return {-3.2f * g + (0.03f + .03f * run) * noise(u, v, 120, 120, 53) + .018f * run * drag, .96f + .10f * run * drag, 1.f - 0.72f * g, tone * 1.02f, tone, tone * .96f};
    }
    case DK_DISC: {      // v over the radius: turning marks, the path the pads have polished, rust on the lips they never touch, and three staggered rows of drilled holes
        float ring = noise(0.5f, v, 1, 256, 61) * 0.6f + noise(0.5f, v, 1, 97, 62) * 0.4f, hole = 0, bevel = 0;
        const float rows[3] = {0.58f, 0.72f, 0.86f};
        for (int k = 0; k < 3; ++k) {
            float du = u - (0.2f + 0.3f * k); du -= std::floor(du + 0.5f);
            float dx = du * 0.105f, dy = (v - rows[k]) * 0.115f, d = std::sqrt(dx * dx + dy * dy);   // about metres on a common disc
            hole = std::max(hole, smooth(0.0034f, 0.0029f, d)); bevel = std::max(bevel, smooth(0.0044f, 0.0036f, d));
        }
        const float wob = .010f * (fbm(u, v, 5, 63) - .5f), lip = 1 - smooth(.030f, .055f, v + wob) * smooth(.975f, .955f, v + wob), rust = lip * smooth(.25f, .60f, fbm(u, v, 9, 64) + .15f), groove = smooth(.62f, .80f, noise(.5f, v, 1, 41, 65));
        const float blue = smooth(.45f, .75f, fbm(u, v, 2, 66)) * (1 - lip), bright = .93f + .20f * ring + .10f * groove;
        return {0.014f * ring + .020f * groove + .05f * rust * noise(u, v, 130, 130, 67) - .35f * bevel - 1.2f * hole, (0.76f + 0.26f * ring) * (1 - .25f * bevel) + 1.3f * rust, 1.f - 0.93f * hole,
                bright * (1 - .03f * blue) * (1 - rust) + rust * .62f, bright * (1 - rust) + rust * .34f, bright * (1 + .07f * blue) * (1 - rust) + rust * .19f};
    }
    case DK_CARBON: {    // 2x2 twill: each tow over two and under two, shifted one a row; no two tows lie quite alike
        const int nt = kTows; const float w = .10f * (noise(u, v, 5, 5, 72) - .5f), w2 = .10f * (noise(u, v, 5, 5, 73) - .5f), x = u * nt + w, y = v * nt + w2; const int i = int(std::floor(x)), j = int(std::floor(y));
        const float a = x - i, b = y - j;
        const bool warp = wrap(i - j, 4) < 2;            // the tow on top here runs along v (warp) or along u (weft)
        const int run = warp ? wrap(j - i, 4) : wrap(i - j, 4); const float across = warp ? a : b, along = ((warp ? b : a) + float(run & 1)) * .5f;
        const float own = rnd(warp ? wrap(i, nt) : 500 + wrap(j, nt), 1, 74), here = rnd(wrap(i, nt), wrap(j, nt), 75);      // a tow's own twist, and where it dives
        const float bulge = std::sin(kPi * across), dive = 0.60f + 0.40f * std::sin(kPi * along);
        const float fil = noise(u, v, warp ? nt * 20 : nt * 3, warp ? nt * 3 : nt * 20, 76);      // filaments, fine ridges along the tow; a few stray
        const float gapEdge = smooth(0.0f, 0.10f, across) * smooth(1.0f, 0.90f, across), pin = smooth(.86f, .95f, noise(u, v, nt * 4, nt * 4, 77)) * (1 - gapEdge);
        // light runs along the filaments: the two directions glint at different angles, which is what reads as the weave
        return {0.022f * bulge * dive + 0.0040f * fil - .02f * pin, (warp ? 0.55f : 1.60f) * (.80f + .30f * own + .14f * here + .12f * fil), (warp ? 1.0f : 0.80f) * (0.62f + 0.38f * gapEdge) * (.90f + .10f * dive)};
    }
    case DK_PERL: {      // spots set closer than they are wide: each is ground over the one beside it and over the row below
        const int n = kSpots; const float x = u * n, y = v * n; const int bi = int(std::floor(x)), bj = int(std::floor(y)); float best = -1, dd = 9; int ci = 0, cj = 0;
        for (int q = -1; q <= 2; ++q) for (int p = -1; p <= 2; ++p) { const float dx = x - (bi + p), dy = y - (bj + q), d = std::sqrt(dx * dx + dy * dy), order = float(q) * 8 + p; if (d < .80f && order > best - 99 * (dd > 8)) { best = order; dd = d; ci = wrap(bi + p, n); cj = wrap(bj + q, n); } }
        const float own = rnd(ci, cj, 241), mark = noise(.5f, dd * .5f, 1, 46, 242 + int(own * 5)) * .6f + .4f * (.5f + .5f * std::sin(dd * 70 + 6 * own)), rim = smooth(.70f, .795f, dd), mid = smooth(.16f, .05f, dd);
        return {.0050f * mark + .010f * rim - .006f * mid, .80f + .28f * mark + .10f * (own - .5f), 1.f - .10f * rim, .90f + .16f * (own - .5f) + .10f * mark + .10f * rim};
    }
    case DK_MILL: {      // drawn or rolled aluminium: long fine lines from the die, stains, a few scratches across
        const float die = noise(u, v, 2, 420, 81) * .55f + noise(u, v, 3, 170, 82) * .45f, spot = fbm(u, v, 5, 83), hand = fbm(u, v, 14, 87); float s = 0; for (int i = 0; i < 6; ++i) { float k = v + float(i % 3 - 1) * u - rnd(i, 3, 84) + .012f * noise(u, v, 3, 3, 86 + i); k = std::fabs(k - std::floor(k + .5f)); s = std::max(s, smooth(.0022f, .0006f, k) * smooth(.38f, .55f, noise(u, v, 6, 6, 90 + i))); }
        return {.0040f * die - .010f * s, .86f + .30f * spot + .10f * die - .15f * s, 1.f, .80f + .26f * spot + .10f * (die - .5f) - .16f * smooth(.58f, .72f, hand) + .25f * s};
    }
    case DK_COAT: {      // paint that nobody polished: orange peel, nibs of dust, runs; dirt where hands and wind left it
        const float peel = noise(u, v, 34, 34, 101) * .6f + noise(u, v, 61, 61, 102) * .4f; float a, b; cells(u, v, 26, 103, &a, &b); const float nib = smooth(.11f, .03f, a) * (rnd(int(u * 26), int(v * 26), 105) > .72f ? 1.f : 0.f), film = fbm(u, v, 4, 106), fleck = fbm(u, v, 40, 110);
        return {.016f * peel + .05f * nib, .84f + .34f * film + .10f * fleck, 1.f, .90f + .16f * film - .07f * smooth(.58f, .80f, fleck) * film};
    }
    case DK_RAW: {       // plastic as it came out of the mould: spark eroded grain, streaks where the glass fibres flowed
        const float w = .05f * (noise(u, v, 4, 4, 121) - .5f), flow = noise(u + w, v + 2 * w, 7, 60, 122) * .6f + noise(u - w, v, 11, 130, 123) * .4f, grain = noise(u, v, 210, 210, 124) * .6f + noise(u, v, 120, 120, 125) * .4f, dust = fbm(u, v, 6, 126);
        return {.020f * grain + .010f * flow, .88f + .16f * flow + .06f * grain, .90f + .10f * grain, .78f + .30f * flow + .22f * (dust - .5f)};
    }
    case DK_TORN: {      // the face of a break: torn fibres across the sheet, white where the plastic was stretched
        const float f = noise(u, v, 150, 34, 131) * .5f + noise(u, v, 60, 90, 132) * .5f, g = noise(u, v, 230, 230, 133), white = smooth(.50f, .78f, fbm(u, v, 18, 134));
        return {.22f * f + .07f * g, 1.f, .60f + .40f * f, .55f + .7f * f + 1.0f * white * g};
    }
    case DK_CAST: {      // sand cast aluminium: pimples and pits
        float a, b, c, d; cells(u, v, 46, 141, &a, &b); cells(u, v, 83, 143, &c, &d); const float p = smooth(.55f, .05f, a), q = smooth(.5f, .05f, c), film = fbm(u, v, 5, 146);
        return {.060f * p + .030f * q, .90f + .16f * film, .80f + .20f * p, .78f + .20f * p + .16f * (film - .5f)};
    }
    case DK_FOAM: {      // beads of expanded plastic, welded by steam: many sided cells with a groove between them
        float a, b, c, d; const float w = .010f * (noise(u, v, 13, 13, 151) - .5f); cells(u + w, v - w, 22, 152, &a, &b); cells(u, v, 97, 155, &c, &d); const float x = (u + w) * 22, y = (v - w) * 22; int bi = int(std::floor(x)), bj = int(std::floor(y)); float best = 9; int ci = bi, cj = bj;
        for (int q = -1; q <= 1; ++q) for (int p = -1; p <= 1; ++p) { const int i = wrap(bi + p, 22), j = wrap(bj + q, 22); const float dx = bi + p + .15f + .7f * rnd(i, j, 152) - x, dy = bj + q + .15f + .7f * rnd(i, j, 153) - y, e = dx * dx + dy * dy; if (e < best) { best = e; ci = i; cj = j; } }
        const float edge = smooth(.0f, .16f, b - a), own = rnd(ci, cj, 157), skin = smooth(0.f, .5f, d - c);
        const float melt = smooth(.42f, .62f, fbm(u, v, 5, 158)), deep = 1.f - .62f * melt;      // where the hot mould touched, the beads ran into a skin
        return {(.17f * edge + .05f * edge * (own - .5f)) * deep + .010f * skin, 1.f - .12f * edge - .08f * melt, 1.f - .38f * (1 - edge) * deep, (.90f + .17f * own) * (1.f - .27f * (1 - edge) * deep) + .04f * (melt - .5f)};
    }
    case DK_FIN: {       // a cooler seen from the front, between two of its flat tubes: fins 1.25 mm apart, each folded over to the next; some bent flat by stones
        const float bend = fbm(u, v, 5, 161), stone = smooth(.765f, .84f, noise(u, v, 21, 26, 165) * .7f + noise(u, v, 47, 50, 166) * .3f), x = (u + .0040f * (bend - .5f) + .006f * stone * (noise(u, v, 60, 30, 167) - .5f)) * 64, k = x - std::floor(x), zig = .5f + .22f * std::sin(2 * kPi * (v * 10 + .5f * std::floor(x))), e = std::fabs(k - zig), fin = smooth(.21f, .11f, e), louver = .5f + .5f * std::sin(2 * kPi * v * 96);
        const float shut = stone * .8f, f = std::max(fin, shut), dirt = fbm(u, v, 7, 168);
        return {.42f * f * (1 - .55f * shut) + (1 - f) * .05f * louver, .85f + .35f * (1 - f) + .2f * dirt, .16f + .84f * f, (.20f + 1.02f * f) * (.80f + .34f * dirt) + .05f * louver * (1 - f)};
    }
    case DK_FELT: {      // needled fibres, some lighter ones among them
        float h = 0, t = 0; for (int i = 0; i < 6; ++i) { static const int D[6][2] = {{1, 0}, {2, 1}, {1, 2}, {0, 1}, {-1, 2}, {-2, 1}}; const float c = float(D[i][0]), s = float(D[i][1]), len = std::sqrt(c * c + s * s); const int n = int(26 / len), m = int(170 / len); const float p = u * c + v * s, q = -u * s + v * c; const float l = noise(p - std::floor(p), q - std::floor(q), n, m, 171 + 3 * i), k = smooth(.62f, .86f, l); h = std::max(h, k * (.6f + .4f * rnd(i, 1, 172))); t = std::max(t, k * (i == 2 ? 1.f : .35f)); }
        const float lump = fbm(u, v, 9, 190); return {.30f * h + .22f * lump, 1.f, .50f + .50f * std::max(h, lump), .62f + .30f * lump + .75f * t * h};
    }
    case DK_RUST: {      // aluminised sheet of an exhaust after a few winters: grey skin, brown blooms and pits
        const float big = fbm(u, v, 4, 201), fine = fbm(u, v, 17, 205), r = smooth(.47f, .62f, .62f * big + .38f * fine), pit = smooth(.60f, .75f, fbm(u, v, 40, 209)); const float g = .86f + .28f * fine;
        return {.05f * r * fine * 2 + .04f * pit * r, .80f + .55f * r, 1.f - .25f * pit * r, g * (1 - r) + r * (.95f + .5f * fine), g * (1 - r) + r * (.50f + .28f * fine), g * (1 - r) + r * (.28f + .14f * fine)};
    }
    case DK_FOIL: {      // heat shield: thin aluminium, embossed with round knobs, creased by hand
        const float x = u * 14, y = v * 14 + .5f * float(int(std::floor(u * 14)) & 1), a = x - std::floor(x) - .5f, b = y - std::floor(y) - .5f, d = std::sqrt(a * a + b * b), crease = fbm(u, v, 5, 221), film = fbm(u, v, 9, 225);
        return {.85f * smooth(.42f, .12f, d) + .7f * crease, .80f + .5f * film, .84f + .16f * smooth(.5f, .2f, d), .84f + .30f * (film - .5f)};
    }
    case DK_HOUND: {     // 64 threads a repeat, eight to a check; every thread is a soft round yarn that dives under the other set
        const int nt = 64; const float x = u * nt, y = v * nt; const int i = int(std::floor(x)), j = int(std::floor(y)); const float a = x - i, b = y - j; const bool warp = wrap(i - j, 4) < 2; const float across = warp ? a : b; const int run = warp ? wrap(j - i, 4) : wrap(i - j, 4); const float along = ((warp ? b : a) + float(run & 1)) * .5f;
        const bool dark = warp ? wrap(i, 8) < 4 : wrap(j, 8) < 4; const float bulge = std::sqrt(std::max(0.f, 1 - (2 * across - 1) * (2 * across - 1))) * (.62f + .38f * std::sin(kPi * along)), fuzz = noise(u, v, 210, 210, 171), yarn = rnd(warp ? i : 900 + j, warp ? 1 : 2, 172), ply = .5f + .5f * std::sin(2 * kPi * ((warp ? b : a) * 1.0f + across * .9f));
        const float light = dark ? .085f + .05f * fuzz : 1.55f + .30f * (yarn - .5f) + .18f * (fuzz - .5f); const float edge = .55f + .45f * smooth(0.f, .55f, bulge);
        return {.26f * bulge + .035f * ply + .05f * fuzz, 1.f, edge, light * (.80f + .20f * edge)};
    }
    case DK_CERAMIC: {      // chips of fibre bundle, each lying its own way, polished flat; bright silicon in the seams between them
        float best = 9, next = 9; int own = 0, wn = 0; const int n = 15; const float x = u * n, y = v * n; const int bi = int(std::floor(x)), bj = int(std::floor(y));
        for (int q = -2; q <= 2; ++q) for (int p = -2; p <= 2; ++p) { const int i = wrap(bi + p, n), j = wrap(bj + q, n); const float dx = x - (bi + p + rnd(i, j, 231)), dy = y - (bj + q + rnd(i, j, 232)), g = kPi * rnd(i, j, 233), c = std::cos(g), s = std::sin(g), a = (dx * c + dy * s) / 1.60f, b = (dy * c - dx * s) / .50f, d = std::sqrt(a * a + b * b) + .35f * rnd(i, j, 234); if (d < best) { next = best; best = d; own = i; wn = j; } else next = std::min(next, d); }
        const float seam = smooth(.0f, .13f, next - best), g = kPi * rnd(own, wn, 233), t = rnd(own, wn, 235), fil = noise(u + .013f * std::cos(g), v + .013f * std::sin(g), 160, 160, 236), dust = fbm(u, v, 6, 237);
        return {.010f * seam + .003f * fil, .62f + .55f * t * seam + .10f * (1 - seam), 1.f, (.66f + .50f * t + .20f * (fil - .5f)) * seam + 1.45f * (1 - seam) + .16f * (dust - .5f)};
    }
    default: return {0, 1, 1};
    }
}
bool toned(int k) { return (k >= DK_MILL && k <= DK_FOIL) || k == DK_CERAMIC || k == DK_HOUND || tyreKind(k) || k == DK_DISC || k == DK_PERL; }

// ---------------------------------------------------------------- scans
struct Scan { std::string name; bool wood = false; int size = 0; float metres = 1; std::vector<uint8_t> a, b; };
// Which scan a kind wears: metres per repeat (a piece of furniture leather has a coarser grain than a car seat's, so some are laid on smaller
// than life), strength of the relief and of the tone.
struct Wear { int kind; const char* scan; float tile, relief, tone; int without; };      // without: the kind that stands in while there are no scans
const Wear kWear[] = {
    {DK_LEATHER, "leather_red_02",        0.300f, 0.80f, 0.30f, DK_LEATHER},
    {DK_NAPPA,   "leather_white",         0.200f, 1.60f, 1.00f, DK_LEATHER},
    {DK_AGED,    "fabric_leather_02",     0.380f, 0.90f, 0.70f, DK_LEATHER},
    {DK_SOFT,    "leather_red_02",        0.200f, 0.80f, 0.12f, DK_SOFT},
    {DK_PLASTIC, "rubber_tiles",          0.120f, 2.60f, 0.60f, DK_NONE},      // eroded grain of a mould: fine and even, no hide
    {DK_CLOTH,   "scuba_suede",           0.220f, 1.10f, 1.30f, DK_CLOTH},
    {DK_KNIT,    "cotton_jersey",         0.264f, 1.40f, 1.50f, DK_CLOTH},
    {DK_WEAVE,   "poly_wool_herringbone", 0.230f, 1.10f, 1.20f, DK_CLOTH},
    {DK_BELT,    "poly_wool_herringbone", 0.120f, 1.00f, 0.60f, DK_NONE},
    {DK_CARPET,  "caban",                 0.160f, 1.50f, 1.20f, DK_CARPET},
    {DK_LOOP,    "dirty_carpet",          0.170f, 1.30f, 0.70f, DK_CARPET},
    {DK_WALNUT,  "smoked_walnut_veneer",  0.700f, 2.00f, 1.60f, DK_NONE},
    {DK_BURL,    "natural_walnut_veneer", 0.560f, 0.30f, 1.60f, DK_NONE},
};
const Wear* wear(int kind) { for (auto& w : kWear) if (w.kind == kind) return &w; return nullptr; }
std::mutex gScanLock;
std::vector<std::shared_ptr<const Scan>> gScans;
std::shared_ptr<const Scan> scanOf(const char* name) {
    std::lock_guard<std::mutex> l(gScanLock);
    for (auto& s : gScans) if (s->name == name) return s;
    return nullptr;
}
// A scan laid over a computed pattern: what the formula cannot know. Repeats along u and v to one of the pattern; strength of its relief, gloss and tone.
struct Skin { int kind; const char* scan; int u, v; float relief, gloss, tone; };
const Skin kSkin[] = {{DK_TYRE, "rubber_tiles", 1, 1, 1.6f, 1.1f, 1.6f}, {DK_TREAD, "rubber_tiles", 1, 1, 1.6f, 1.1f, 1.6f}, {DK_DISC, "blue_metal_plate", 1, 1, 1.5f, 1.2f, 1.6f}, {DK_PERL, "blue_metal_plate", 1, 1, 1.0f, 1.0f, 1.0f}};
struct Relief { int n = 0; std::vector<float> q; const float* at(float u, float v) const { return &q[4 * (size_t(wrap(int(std::floor(v * n)), n)) * size_t(n) + size_t(wrap(int(std::floor(u * n)), n)))]; } };      // slopes, gloss and tone about 1
Relief reliefOf(const char* name) {
    Relief r; const std::shared_ptr<const Scan> s = scanOf(name); if (!s || s->wood) return r; int aw = 0, ah = 0, bw = 0, bh = 0, c = 0; using Img = std::unique_ptr<uint8_t, void (*)(void*)>;
    Img a(stbi_load_from_memory(s->a.data(), int(s->a.size()), &aw, &ah, &c, 3), stbi_image_free), b(stbi_load_from_memory(s->b.data(), int(s->b.size()), &bw, &bh, &c, 3), stbi_image_free); if (!a || !b || aw != ah || bw != bh || aw % bw) return r;
    r.n = aw; r.q.resize(size_t(aw) * size_t(aw) * 4); double g = 0; for (size_t i = 0; i < size_t(aw) * size_t(aw); ++i) g += a.get()[3 * i + 2]; g /= double(aw) * aw; const int up = aw / bw;
    for (int j = 0; j < aw; ++j) for (int i = 0; i < aw; ++i) { const uint8_t *p = a.get() + 3 * (size_t(j) * size_t(aw) + size_t(i)), *t = b.get() + 3 * (size_t(j / up) * size_t(bw) + size_t(i / up)); float* o = &r.q[4 * (size_t(j) * size_t(aw) + size_t(i))]; const float x = p[0] / 127.5f - 1, y = p[1] / 127.5f - 1, z = std::sqrt(std::max(.04f, 1 - x * x - y * y)), k = t[0] / 255.f; o[0] = x / z; o[1] = -y / z; o[2] = float(p[2] / g); o[3] = 2 * k * k; }
    return r;
}

DetailTexture make(int kind) {
    DetailTexture t; const bool fine = kind == DK_FIN || tyreKind(kind) || kind == DK_DISC || kind == DK_CARBON || kind == DK_PERL; const int n = fine ? 2 * kSize : kSize; t.size = n; const Skin* over = nullptr; for (auto& q : kSkin) if (q.kind == kind) over = &q; const Relief lay = over ? reliefOf(over->scan) : Relief{};
    std::vector<H> h(size_t(n) * n);
    for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) h[size_t(j) * n + i] = sample(kind, (i + 0.5f) / n, (j + 0.5f) / n);
    // millimetres per texel along u and v
    float mu = 1000.f * detailTile(kind) / n, mv = mu;
    if (tyreKind(kind)) { mu = 1000.f * 2.1f / detailTurns(kind) / n; mv = 0.28f; }
    if (kind == DK_DISC) { mu = 1000.f * 0.9f / detailTurns(kind) / n; mv = 0.115f; }
    const bool round = detailTurns(kind) > 0;
    t.px.resize(size_t(n) * n * 4);
    for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
        auto at = [&](int a, int b) { return h[size_t(round ? std::min(n - 1, std::max(0, b)) : wrap(b, n)) * n + wrap(a, n)].h; };
        float dx = (at(i + 1, j) - at(i - 1, j)) / (2 * mu), dy = (at(i, j + 1) - at(i, j - 1)) / (2 * mv);
        H& c = h[size_t(j) * n + i];
        if (lay.n) { const float* q = lay.at((i + .5f) / n * over->u, (j + .5f) / n * over->v); dx -= q[0] * over->relief; dy -= q[1] * over->relief; c.r *= 1 + (q[2] - 1) * over->gloss; for (float& x : c.t) x *= std::max(0.f, 1 + (q[3] - 1) * over->tone); }
        float l = 1.f / std::sqrt(dx * dx + dy * dy + 1);
        uint8_t* q = &t.px[(size_t(j) * n + i) * 4];
        auto u8 = [](float x) { return uint8_t(std::lround(255.f * std::min(1.f, std::max(0.f, x)))); };
        q[0] = u8(0.5f - 0.5f * dx * l); q[1] = u8(0.5f - 0.5f * dy * l); q[2] = u8(c.r); q[3] = u8(c.o);
    }
    if (toned(kind)) { t.toneSize = n; t.tone.resize(size_t(n) * n * 4); for (size_t i = 0; i < h.size(); ++i) { for (int k = 0; k < 3; ++k) t.tone[4 * i + size_t(k)] = uint8_t(std::lround(255.f * std::sqrt(std::min(1.f, std::max(0.f, h[i].t[k] * .5f))))); t.tone[4 * i + 3] = 255; } }
    return t;
}

bool dress(const Wear& w, const Scan& s, DetailTexture& t) {
    int aw = 0, ah = 0, bw = 0, bh = 0, c = 0;
    using Img = std::unique_ptr<uint8_t, void (*)(void*)>;
    Img a(stbi_load_from_memory(s.a.data(), int(s.a.size()), &aw, &ah, &c, 3), stbi_image_free), b(stbi_load_from_memory(s.b.data(), int(s.b.size()), &bw, &bh, &c, 3), stbi_image_free);
    if (!a || !b || aw != ah || bw != bh || aw < 4 || bw < 4 || aw % bw) return false;
    auto u8 = [](float x) { return uint8_t(std::lround(255.f * std::min(1.f, std::max(0.f, x)))); };
    // slope -> slope * relief, by table over the coded normal
    t.size = aw; t.px.resize(size_t(aw) * size_t(aw) * 4);
    const int up = aw / bw;
    for (int j = 0; j < aw; ++j) for (int i = 0; i < aw; ++i) {
        const uint8_t* q = a.get() + 3 * (size_t(j) * size_t(aw) + size_t(i)); uint8_t* o = &t.px[4 * (size_t(j) * size_t(aw) + size_t(i))];
        const float x = q[0] / 127.5f - 1, y = q[1] / 127.5f - 1, z = std::sqrt(std::max(0.04f, 1 - x * x - y * y)), sx = x / z * w.relief, sy = -y / z * w.relief, l = 1 / std::sqrt(1 + sx * sx + sy * sy);
        o[0] = u8(0.5f + 0.5f * sx * l); o[1] = u8(0.5f + 0.5f * sy * l); o[2] = q[2];      // the picture's rows run down, v runs up them
        o[3] = 255;
        if (!s.wood) {
            const float fx = (i + 0.5f) / up - 0.5f, fy = (j + 0.5f) / up - 0.5f; const int ix = int(std::floor(fx)), iy = int(std::floor(fy)); const float ax = fx - ix, ay = fy - iy;
            auto g = [&](int p, int r) { return float(b.get()[3 * (size_t(wrap(iy + r, bw)) * size_t(bw) + size_t(wrap(ix + p, bw))) + 1]); };
            o[3] = uint8_t((g(0, 0) * (1 - ax) + g(1, 0) * ax) * (1 - ay) + (g(0, 1) * (1 - ax) + g(1, 1) * ax) * ay + 0.5f);
        }
    }
    uint8_t lut[256];
    for (int i = 0; i < 256; ++i) { const float f = 2 * (i / 255.f) * (i / 255.f); lut[i] = u8(std::sqrt(0.5f * std::max(0.02f, 1 + (f - 1) * w.tone))); }
    t.toneSize = bw; t.tone.resize(size_t(bw) * size_t(bw) * 4);
    for (size_t i = 0; i < size_t(bw) * size_t(bw); ++i) { const uint8_t* q = b.get() + 3 * i; uint8_t* o = &t.tone[4 * i]; for (int k = 0; k < 3; ++k) o[k] = lut[q[s.wood ? k : 0]]; o[3] = 255; }
    return true;
}
}  // namespace

void loadDetailScans(const uint8_t* d, size_t n) {
    if (n < 12 || std::memcmp(d + n - 12, "DOKU", 4) != 0) return;
    ByteReader tail(d, n); tail.i = n - 8;
    const uint32_t count = tail.u32(), at = tail.u32();
    if (at >= n - 12 || count > 64) return;
    ByteReader r(d, n - 12); r.i = at;
    std::vector<std::shared_ptr<const Scan>> L;
    for (uint32_t i = 0; i < count; ++i) {
        auto s = std::make_shared<Scan>(); s->name = r.str(); s->wood = r.u8() != 0; s->size = r.u16(); s->metres = r.f32();
        for (auto* v : {&s->a, &s->b}) { uint32_t len = 0; const uint8_t* p = r.bytes(len); if (!p) return; v->assign(p, p + len); }
        L.push_back(std::move(s));
    }
    std::lock_guard<std::mutex> l(gScanLock);
    if (gScans.empty()) gScans = std::move(L);      // every kit carries the same ones: textures already handed out stay valid
}
bool roadScan(RoadScan& r) {
    std::shared_ptr<const Scan> s; { std::lock_guard<std::mutex> l(gScanLock); for (auto& q : gScans) if (q->name.rfind("road:", 0) == 0) s = q; }
    float f[12]; if (!s || s->b.size() != sizeof f) return false;
    int c = 0; uint8_t* p = stbi_load_from_memory(s->a.data(), int(s->a.size()), &r.w, &r.h, &c, 3); if (!p) return false;
    r.px.assign(p, p + size_t(r.w) * size_t(r.h) * 3); stbi_image_free(p); r.eye = s->metres;
    std::memcpy(f, s->b.data(), sizeof f); for (int k = 0; k < 3; ++k) { r.sun[k] = f[k]; r.sunLight[k] = f[3 + k]; r.skyLight[k] = f[6 + k]; } r.turn = f[9]; r.flip = f[10];
    return true;
}
bool detailScanned(int kind) { const Wear* w = wear(kind); return w && scanOf(w->scan) != nullptr; }

int detailKind(const Material& m) {
    const std::string& n = m.name;
    if (has(n, "Tyre")) return n == "Tyre_Letter" ? DK_NONE : (m.flags & MF_CUT) ? DK_TREAD : DK_TYRE;
    if (n == "Mud") return DK_CAST;
    if (has(n, "Brake_Disc_Ceramic")) return DK_CERAMIC;
    if (has(n, "Brake_Disc")) return DK_DISC;
    if (has(n, "Kazayagi")) return DK_HOUND;
    if (has(n, "Perlaj")) return DK_PERL;
    if (has(n, "Alcantara")) return DK_CLOTH;
    if (has(n, "Headliner")) return has(n, "Suede") ? DK_CLOTH : DK_KNIT;
    if (m.role == R_LEATHER || has(n, "Leather")) return (m.flags & MF_AGED) ? DK_AGED : (m.flags & MF_NAPPA) || has(n, "Secondary") ? DK_NAPPA : DK_LEATHER;
    if (has(n, "Carpet")) return DK_CARPET;
    if (has(n, "Floor_Mat")) return DK_LOOP;
    if (has(n, "Dash_Soft")) return DK_SOFT;
    if (has(n, "Carbon")) return DK_CARBON;
    if (n.compare(0, 6, "Crash_") == 0 || n.compare(0, 7, "Broken_") == 0 || n.compare(0, 8, "Chassis_") == 0) {      // what a wreck shows (vk_under)
        static const struct { const char* key; int kind; } W[] = {{"_Mill", DK_MILL}, {"_Coat", DK_COAT}, {"_Body", DK_COAT}, {"_Raw", DK_RAW}, {"_Tank", DK_COAT}, {"_Plastic", DK_RAW}, {"_Edge", DK_TORN}, {"_Cast", DK_CAST}, {"_Foam", DK_FOAM}, {"_Fin", DK_FIN}, {"_Felt", DK_FELT}, {"_Rust", DK_RUST}, {"_Foil", DK_FOIL}};
        for (auto& w : W) if (has(n, w.key)) return w.kind; return DK_NONE;
    }
    // liners, castings and tanks under the bonnet and in the arches
    static const struct { const char* name; int kind; } U[] = {{"Bay_Liner", DK_RAW}, {"Wheelhouse_Liner", DK_RAW}, {"Undertray", DK_RAW}, {"Eng_Plastic", DK_RAW}, {"Hood_Felt", DK_FELT}, {"Eng_Cast", DK_CAST}, {"Engine_Block", DK_CAST}, {"Eng_Tank", DK_COAT}, {"Tank_Plastic", DK_COAT}, {"Radiator", DK_FIN}, {"Engine_Crackle", DK_CAST}, {"Heat_Foil_Gold", DK_FOIL}, {"Plastic_Black_Satin", DK_PLASTIC}, {"Cladding", DK_PLASTIC}};
    int k = DK_NONE; for (auto& u : U) if (n == u.name) { if (u.kind != DK_PLASTIC) return u.kind; k = u.kind; }
    if (k || has(n, "Dash_Plastic") || has(n, "Trim_Plastic")) k = DK_PLASTIC;
    else if (has(n, "Dash_Webbing")) k = DK_BELT;
    else if (has(n, "Trim_Walnut")) k = DK_WALNUT;
    else if (has(n, "Trim_Burl")) k = DK_BURL;
    else if (has(n, "Trim_Weave")) k = DK_WEAVE;
    return k && !detailScanned(k) && wear(k)->without == DK_NONE ? int(DK_NONE) : k;
}
float detailTile(int k) {
    const Wear* w = wear(k);
    if (w && scanOf(w->scan)) return w->tile;
    if (w) k = w->without;
    return k == DK_LEATHER ? 0.085f : k == DK_CLOTH ? 0.09f : k == DK_CARPET ? 0.11f : k == DK_SOFT ? 0.07f : k == DK_CARBON ? 0.0440f : k == DK_MILL ? 0.16f : k == DK_COAT ? 0.21f : k == DK_RAW ? 0.12f : k == DK_TORN ? 0.030f : k == DK_CAST ? 0.075f : k == DK_FOAM ? 0.075f : k == DK_FIN ? 0.080f : k == DK_FELT ? 0.070f : k == DK_RUST ? 0.34f : k == DK_FOIL ? 0.11f : k == DK_CERAMIC ? 0.115f : k == DK_HOUND ? 0.108f : k == DK_PERL ? 0.060f : 1.f;
}
int detailTurns(int k) { return tyreKind(k) ? 10 : k == DK_DISC ? 9 : 0; }
const DetailTexture& detailTexture(int kind) {
    static DetailTexture t[DK_COUNT]; static std::once_flag f[DK_COUNT];
    kind = std::max(0, std::min(DK_COUNT - 1, kind));
    std::call_once(f[kind], [&] {
        const Wear* w = wear(kind); std::shared_ptr<const Scan> s = w ? scanOf(w->scan) : nullptr;
        if (!s || !dress(*w, *s, t[kind])) t[kind] = make(w ? w->without : kind);
        double sum = 0; const auto& px = t[kind].px;
        for (size_t i = 0; i < px.size(); i += 4) { const float x = px[i] / 127.5f - 1, y = px[i + 1] / 127.5f - 1, r = x * x + y * y; sum += r / std::max(0.05f, 1 - r); }
        t[kind].slope2 = float(sum / std::max<size_t>(1, px.size() / 4));
    });
    return t[kind];
}

void detailSection(const Part& p, const Submesh& s, float out[4]) {
    out[0] = 1e9f; out[1] = 0; out[2] = 1e9f; out[3] = -1e9f;
    for (uint32_t i = 0; i < s.indexCount; ++i) {
        const float* q = p.verts[p.indices[s.firstIndex + i]].pos; float r = std::hypot(q[1], q[2]);
        out[0] = std::min(out[0], r); out[1] = std::max(out[1], r); out[2] = std::min(out[2], q[0]); out[3] = std::max(out[3], q[0]);
    }
}

void detailUVs(Part& p, const std::vector<Material>& M, int first) {
    std::map<std::pair<uint32_t, int>, uint32_t> split;
    std::vector<char> used(p.verts.size(), 0);
    if (first <= 0) for (auto& v : p.verts) v.uv[0] = v.uv[1] = 0;
    auto vertex = [&](uint32_t i, int key, float u, float v) {
        auto it = split.find({i, key});
        if (it != split.end()) return it->second;
        uint32_t id = i;
        if (used[i]) { id = uint32_t(p.verts.size()); Vertex c = p.verts[i]; p.verts.push_back(c); if (!p.restPos.empty()) for (size_t k = 0; k < 3; ++k) p.restPos.push_back(p.restPos[3 * size_t(i) + k]); }
        else used[i] = 1;
        p.verts[id].uv[0] = u; p.verts[id].uv[1] = v;
        return split[{i, key}] = id;
    };
    for (auto& s : p.submeshes) {
        if (s.material < first) continue;
        int k = detailKind(M[size_t(s.material)]), turns = detailTurns(k);
        float sec[4], tile = detailTile(k);
        if (turns) detailSection(p, s, sec);
        for (uint32_t t = s.firstIndex; t + 2 < s.firstIndex + s.indexCount; t += 3) {
            uint32_t* id = &p.indices[t];
            float P[3][3], n[3] = {0, 0, 0};
            for (int c = 0; c < 3; ++c) { std::memcpy(P[c], p.verts[id[c]].pos, 12); for (int q = 0; q < 3; ++q) n[q] += p.verts[id[c]].nrm[q]; }
            if (k == DK_NONE) { for (int c = 0; c < 3; ++c) id[c] = vertex(id[c], 0, 0, 0); continue; }
            float ax = std::fabs(n[0]), ay = std::fabs(n[1]), az = std::fabs(n[2]);
            if (!turns) {
                int a = ax >= ay && ax >= az ? 0 : ay >= az ? 1 : 2, iu = a == 0 ? 2 : 0, iv = a == 1 ? 2 : 1;
                for (int c = 0; c < 3; ++c) id[c] = vertex(id[c], 1 + a, P[c][iu] / tile, P[c][iv] / tile);
                continue;
            }
            float r = (std::hypot(P[0][1], P[0][2]) + std::hypot(P[1][1], P[1][2]) + std::hypot(P[2][1], P[2][2])) / 3;
            bool tread = tyreKind(k) && r > sec[0] + 0.85f * (sec[1] - sec[0]) && ax < 0.75f * std::sqrt(ax * ax + ay * ay + az * az);
            float a0 = std::atan2(P[0][2], P[0][1]);
            for (int c = 0; c < 3; ++c) {
                float a = std::atan2(P[c][2], P[c][1]), w = 0;
                if (a - a0 > kPi) w = -1; else if (a - a0 < -kPi) w = 1;
                float rr = std::hypot(P[c][1], P[c][2]), v = (rr - sec[0]) / std::max(1e-4f, sec[1] - sec[0]);
                if (tyreKind(k)) v = tread ? 0.5f + 0.5f * std::min(0.999f, std::max(0.001f, (P[c][0] - sec[2]) / (sec[3] - sec[2]))) : 0.5f * std::min(0.999f, v);
                id[c] = vertex(id[c], 10 + int(tread) + 2 * int(w + 1), (a / (2 * kPi) + w) * turns, v);
            }
        }
    }
}
void applyDetailUVs(VehicleMesh& m) {
    for (auto* l : {&m.parts, &m.wheel, &m.wheelRear}) for (auto& p : *l) detailUVs(p, m.materials, 0);
}

}  // namespace vg
