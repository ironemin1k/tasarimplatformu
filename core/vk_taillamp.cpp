// vk_taillamp.cpp - see vk_taillamp.h
#include "vk_taillamp.h"
#include "vk_cabin_mesh.h"
#include "vk_cdt.h"
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>

namespace vg {
using namespace gen::cab;
namespace {

enum TM { T_RED, T_CLEAR, T_SMOKE, T_FRAME, T_TRAY, T_CHROME, T_LIGHT, T_BRAKE, T_REFLECT, T_AMBER, T_WHITE,
          T_RED_DARK, T_SMOKE_DARK, T_GLOSS, T_GUNMETAL, T_CARBON, T_BODY, T_CHROME_DARK, T_RED_CHROME,
          T_LIGHT_MID, T_LIGHT_SOFT, T_BRAKE_MID, T_BRAKE_SOFT, T_COUNT };      // a lit block is brightest over its bulb and falls off to its edges
enum ElKind { E_BAR, E_BLOCK, E_ROUND, E_RING, E_PIPE, E_FIN };
// Coordinates of outlines and elements: x 0 inner .. 1 outer end, y 0 .. 1 of the lamp's height; radii and widths in metres.
// E_PIPE: a light guide, a round acrylic rod floating over the tray (w: diameter, closed: a loop).
// E_FIN: a 3D blade standing up from the tray between its two points (w: thickness, w2: height of its top edge).
using El = TailElement; using Unit = TailUnit; using Lamp = TailDesign;
std::vector<P3> box(double x0, double x1, double y0, double y1, double r) { return {{x0, y0, r}, {x1, y0, r}, {x1, y1, r}, {x0, y1, r}}; }
El bar(std::vector<P2> p, double w, int m = T_LIGHT) { return {E_BAR, std::move(p), w, 0, m}; }
El loop(El e) { e.closed = true; return e; }     // a bar that runs round and meets itself
El block(double x0, double x1, double y0, double y1, int m) { return {E_BLOCK, {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, 0.006, 0, m}; }
El dot(double x, double y, double r, int m) { return {E_ROUND, {{x, y}}, r, 0, m}; }
El ring(double x, double y, double r, double w, int m) { return {E_RING, {{x, y}}, r, w, m}; }

const std::vector<Lamp>& lamps() {
    static const std::vector<Lamp> L = {
        {"Geniş LED", 0.46, 0.55, 0.128, 0.62, {{{{0.00, 0.16, 0.012}, {0.60, 0.00, 0.040}, {1.00, 0.36, 0.014}, {0.97, 0.98, 0.020}, {0.03, 0.86, 0.012}}, T_RED, T_TRAY,
            {bar({{0.05, 0.72}, {0.90, 0.84}, {0.93, 0.44}, {0.60, 0.15}, {0.06, 0.29}}, 0.0085), bar({{0.12, 0.52}, {0.80, 0.56}}, 0.012, T_BRAKE), block(0.10, 0.34, 0.36, 0.45, T_WHITE), block(0.40, 0.66, 0.31, 0.43, T_AMBER)}}}},
        {"Boydan ışık bandı", 0.50, 0.75, 0.088, 0.70, {{{{0.00, 0.30, 0.010}, {0.62, 0.05, 0.05}, {1.00, 0.38, 0.016}, {0.98, 0.96, 0.016}, {0.00, 0.80, 0.010}}, T_RED, T_TRAY,
            {bar({{0.02, 0.62}, {0.93, 0.76}}, 0.0075), bar({{0.55, 0.30}, {0.92, 0.46}}, 0.012, T_BRAKE), block(0.14, 0.31, 0.33, 0.47, T_AMBER), block(0.32, 0.48, 0.33, 0.47, T_WHITE)}}}, true},
        {"Kademeli üç blok", 0.42, 0.10, 0.150, 0.66, {      // three chambers that step down outward, each lit across
            {{{0.00, 0.04, 0.012}, {0.29, 0.03, 0.012}, {0.29, 0.97, 0.012}, {0.03, 0.97, 0.012}}, T_RED, T_TRAY, {bar({{0.05, 0.85}, {0.24, 0.85}}, 0.010), block(0.05, 0.24, 0.12, 0.31, T_WHITE), block(0.05, 0.24, 0.38, 0.72, T_BRAKE)}},
            {{{0.35, 0.14, 0.012}, {0.64, 0.13, 0.012}, {0.65, 0.90, 0.012}, {0.36, 0.89, 0.012}}, T_RED, T_TRAY, {bar({{0.40, 0.78}, {0.60, 0.78}}, 0.010), block(0.40, 0.60, 0.23, 0.66, T_BRAKE)}},
            {{{0.70, 0.26, 0.012}, {0.98, 0.25, 0.016}, {1.00, 0.82, 0.016}, {0.71, 0.81, 0.012}}, T_RED, T_TRAY, {bar({{0.75, 0.72}, {0.95, 0.72}}, 0.010), block(0.75, 0.95, 0.33, 0.47, T_AMBER), block(0.75, 0.95, 0.51, 0.62, T_BRAKE)}}}},
        {"İkiz yuvarlak", 0.44, 0.0, 0.150, 0.62, {
            {{{0.21, 0.50, 0.42}}, T_RED, T_TRAY, {ring(0.21, 0.50, 0.36, 0.09, T_LIGHT), dot(0.21, 0.50, 0.18, T_WHITE)}, true},
            {{{0.76, 0.50, 0.50}}, T_RED, T_TRAY, {ring(0.76, 0.50, 0.44, 0.10, T_LIGHT), ring(0.76, 0.50, 0.29, 0.09, T_AMBER), dot(0.76, 0.50, 0.17, T_BRAKE)}, true}}},
        {"İnce bıçak", 0.46, 0.60, 0.080, 0.70, {{{{0.00, 0.07, 0.008}, {1.00, 0.25, 0.010}, {0.97, 1.00, 0.012}, {0.02, 0.76, 0.010}}, T_SMOKE, T_TRAY,
            {bar({{0.04, 0.55}, {0.94, 0.76}}, 0.011), bar({{0.07, 0.29}, {0.26, 0.33}}, 0.007, T_WHITE), bar({{0.28, 0.34}, {0.68, 0.42}}, 0.009, T_BRAKE), bar({{0.70, 0.43}, {0.92, 0.48}}, 0.007, T_AMBER)}}}},
        {"Dikey", 0.80, 0.10, 0.340, 0.75, {{box(0.0, 1.0, 0.0, 1.0, 0.016), T_RED, T_CHROME,
            {block(0.12, 0.88, 0.66, 0.94, T_LIGHT), block(0.12, 0.88, 0.40, 0.62, T_AMBER), block(0.12, 0.88, 0.24, 0.37, T_WHITE), block(0.12, 0.88, 0.05, 0.21, T_BRAKE)}}}, false, true},
        {"Klasik dikdörtgen", 0.42, 0.45, 0.138, 0.60, {
            {{{0.00, 0.03, 0.010}, {0.46, 0.00, 0.006}, {0.46, 1.00, 0.006}, {0.00, 0.97, 0.010}}, T_RED, T_CHROME, {block(0.03, 0.43, 0.52, 0.92, T_LIGHT), block(0.03, 0.43, 0.07, 0.46, T_BRAKE)}},
            {{{0.475, 0.00, 0.006}, {1.00, 0.04, 0.012}, {1.00, 0.44, 0.012}, {0.475, 0.44, 0.006}}, T_RED, T_CHROME, {block(0.51, 0.72, 0.08, 0.38, T_WHITE), block(0.74, 0.96, 0.08, 0.38, T_REFLECT)}},
            {{{0.475, 0.48, 0.006}, {1.00, 0.48, 0.012}, {0.98, 0.97, 0.014}, {0.475, 1.00, 0.006}}, T_CLEAR, T_CHROME, {block(0.51, 0.94, 0.54, 0.92, T_AMBER)}}}},
        {"Tek camda dörtlü", 0.40, 0.55, 0.150, 0.60, {{{{0.00, 0.20, 0.040}, {0.45, 0.02, 0.10}, {0.98, 0.10, 0.055}, {1.00, 0.86, 0.050}, {0.50, 1.00, 0.10}, {0.02, 0.80, 0.045}}, T_CLEAR, T_TRAY,
            {ring(0.14, 0.50, 0.24, 0.07, T_CHROME), dot(0.14, 0.50, 0.17, T_WHITE), ring(0.38, 0.51, 0.33, 0.07, T_CHROME), dot(0.38, 0.51, 0.26, T_BRAKE), ring(0.66, 0.51, 0.36, 0.07, T_CHROME), dot(0.66, 0.51, 0.27, T_LIGHT), ring(0.90, 0.50, 0.25, 0.06, T_CHROME), dot(0.90, 0.50, 0.19, T_AMBER)}}}},
        {"C formu", 0.46, 0.70, 0.150, 0.66, {{{{0.00, 0.46, 0.012}, {0.40, 0.34, 0.03}, {0.62, 0.00, 0.020}, {1.00, 0.06, 0.018}, {0.97, 1.00, 0.022}, {0.04, 0.88, 0.012}}, T_RED, T_TRAY,
            {bar({{0.06, 0.70}, {0.60, 0.82}, {0.90, 0.88}, {0.91, 0.18}, {0.67, 0.14}}, 0.013), block(0.62, 0.84, 0.36, 0.68, T_BRAKE), block(0.12, 0.29, 0.53, 0.61, T_WHITE), block(0.31, 0.52, 0.49, 0.60, T_AMBER)}}}},
        {"Tek yuvarlak", 0.66, 0.0, 0.165, 0.66, {{{{0.50, 0.50, 0.50}}, T_RED, T_TRAY, {ring(0.50, 0.50, 0.45, 0.07, T_LIGHT), ring(0.50, 0.50, 0.33, 0.08, T_BRAKE), ring(0.50, 0.50, 0.21, 0.07, T_AMBER), dot(0.50, 0.50, 0.105, T_WHITE)}, true}}},
        {"Klasik elips", 0.56, 0.75, 0.128, 0.58, {{{{0.00, 0.24, 0.030}, {0.50, 0.00, 0.12}, {1.00, 0.16, 0.050}, {1.00, 0.90, 0.045}, {0.45, 1.00, 0.12}, {0.02, 0.84, 0.035}}, T_RED, T_CHROME,
            {block(0.08, 0.36, 0.26, 0.76, T_WHITE), block(0.40, 0.68, 0.16, 0.84, T_BRAKE), block(0.72, 0.93, 0.24, 0.80, T_AMBER)}}}},
        {"Köşe saran", 0.52, 0.85, 0.190, 0.72, {{{{0.00, 0.40, 0.014}, {0.55, 0.02, 0.05}, {0.98, 0.00, 0.026}, {1.00, 0.72, 0.030}, {0.80, 1.00, 0.030}, {0.04, 0.88, 0.016}}, T_RED, T_TRAY,
            {bar({{0.07, 0.74}, {0.78, 0.87}, {0.91, 0.70}}, 0.012), bar({{0.12, 0.56}, {0.68, 0.64}, {0.90, 0.50}}, 0.012), bar({{0.30, 0.39}, {0.66, 0.41}, {0.90, 0.29}}, 0.012, T_BRAKE), block(0.56, 0.72, 0.11, 0.22, T_WHITE), block(0.74, 0.90, 0.09, 0.22, T_AMBER)}}}},
        {"Boydan siyah panel", 0.05, 0.0, 0.150, 0.86, {{box(0.0, 1.0, 0.0, 1.0, 0.012), T_CLEAR, T_FRAME,
            {block(0.10, 0.44, 0.22, 0.78, T_LIGHT), block(0.46, 0.535, 0.22, 0.78, T_WHITE), block(0.555, 0.83, 0.22, 0.78, T_BRAKE), block(0.85, 0.96, 0.22, 0.78, T_AMBER), bar({{0.09, 0.14}, {0.97, 0.14}}, 0.004, T_CHROME), bar({{0.09, 0.86}, {0.97, 0.86}}, 0.004, T_CHROME)}}}},
        {"Yatık Y", 0.40, 0.55, 0.112, 0.88, {{{{0.00, 0.22, 0.012}, {0.60, 0.00, 0.014}, {1.00, 0.10, 0.014}, {0.98, 0.98, 0.014}, {0.52, 1.00, 0.014}, {0.03, 0.84, 0.012}}, T_SMOKE, T_FRAME,
            {bar({{0.07, 0.56}, {0.46, 0.54}, {0.92, 0.84}}, 0.0095), bar({{0.46, 0.54}, {0.92, 0.22}}, 0.0095), bar({{0.60, 0.53}, {0.92, 0.53}}, 0.007, T_BRAKE), block(0.12, 0.28, 0.30, 0.42, T_WHITE), block(0.30, 0.44, 0.28, 0.40, T_AMBER)}}}},
        {"İnce kanca", 0.40, 0.80, 0.130, 0.96, {
            {{{0.00, 0.72, 0.008}, {0.985, 0.62, 0.006}, {1.00, 1.00, 0.012}, {0.02, 0.98, 0.010}}, T_RED, T_TRAY, {bar({{0.04, 0.85}, {0.95, 0.81}}, 0.012), bar({{0.10, 0.76}, {0.44, 0.735}}, 0.0045, T_BRAKE), bar({{0.50, 0.73}, {0.76, 0.71}}, 0.0045, T_WHITE)}},
            {{{0.86, 0.00, 0.012}, {0.985, 0.03, 0.010}, {0.985, 0.585, 0.006}, {0.80, 0.605, 0.008}}, T_RED, T_TRAY, {bar({{0.91, 0.10}, {0.905, 0.54}}, 0.011, T_BRAKE), block(0.93, 0.965, 0.12, 0.50, T_AMBER)}}}},
        {"Köşeli ikizler", 0.40, 0.35, 0.138, 0.84, {
            {{{0.02, 0.06, 0.016}, {0.42, 0.00, 0.016}, {0.47, 0.94, 0.016}, {0.00, 0.98, 0.016}}, T_SMOKE, T_FRAME, {loop(bar({{0.08, 0.22}, {0.37, 0.18}, {0.405, 0.78}, {0.065, 0.81}}, 0.0095)), block(0.15, 0.32, 0.36, 0.62, T_BRAKE)}},
            {{{0.52, 0.00, 0.016}, {0.94, 0.06, 0.020}, {1.00, 0.90, 0.018}, {0.55, 0.96, 0.016}}, T_SMOKE, T_FRAME, {loop(bar({{0.585, 0.18}, {0.885, 0.22}, {0.93, 0.76}, {0.61, 0.79}}, 0.0095)), block(0.66, 0.84, 0.50, 0.64, T_AMBER), block(0.66, 0.84, 0.34, 0.47, T_WHITE)}}}},
        {"Üçgen GT", 0.50, 0.80, 0.165, 0.84, {{{{0.00, 0.66, 0.014}, {0.86, 0.00, 0.030}, {1.00, 0.10, 0.026}, {1.00, 0.92, 0.024}, {0.70, 1.00, 0.040}, {0.04, 0.92, 0.014}}, T_RED, T_TRAY,
            {bar({{0.07, 0.80}, {0.66, 0.88}, {0.93, 0.80}}, 0.009), bar({{0.18, 0.67}, {0.70, 0.70}, {0.93, 0.61}}, 0.009), bar({{0.42, 0.50}, {0.74, 0.51}, {0.93, 0.42}}, 0.009, T_BRAKE), block(0.66, 0.78, 0.22, 0.36, T_WHITE), block(0.80, 0.93, 0.16, 0.33, T_AMBER)}}}},
    };
    return L;
}

// The guide with its normals eased over the neighbouring grid points: the layers of a lamp stand off the skin along them,
// and where the skin turns sharply (a crease, the edge of a tucked-in tail) normals that swing within one cell fold the
// higher layers into the lower ones.
EndGuide easedNormals(const EndGuide& e) {
    EndGuide g = e; if (g.np < 3 || g.nt < 3) return g;
    for (int pass = 0; pass < 3; ++pass) {
        auto N = g.N;
        for (int j = 0; j < g.nt; ++j) for (int i = 0; i < g.np; ++i) {
            double s[3] = {0, 0, 0};
            for (int dj = -1; dj <= 1; ++dj) for (int di = -1; di <= 1; ++di) {
                const int a = std::clamp(i + di, 0, g.np - 1), b = std::clamp(j + dj, 0, g.nt - 1); const double w = (di ? 1 : 2) * (dj ? 1 : 2);
                for (int k = 0; k < 3; ++k) s[k] += w * N[size_t(b * g.np + a)][size_t(k)];
            }
            const double l = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]) + 1e-12;
            for (int k = 0; k < 3; ++k) g.N[size_t(j * g.np + i)][size_t(k)] = float(s[k] / l);
        }
    }
    return g;
}
constexpr double kLift = 0.0012;
struct Skin {        // the tail in metres: a along the skin from the centre line outwards, b up from the lower edge of the row
    EndGuide eased; const EndGuide& g; std::vector<double> a, x; std::vector<double> y;     // per column along the middle row
    double top, tauMid;
    // where each point came from (skin coordinates and height), so that long edges can be split on the skin later
    mutable std::map<std::array<long long, 3>, std::array<double, 3>> rec;
    static std::array<long long, 3> key(const V& p) { return {std::llround(p.x * 1e7), std::llround(p.y * 1e7), std::llround(p.z * 1e7)}; }
    // Heights on the skin: v climbs each column by the distance along the skin itself, measured from where the column
    // meets the lamps' lowest line (v = y there). Where a tail leans back or tucks under, y alone runs backwards up a column and a lamp drawn
    // by y would fold; v never does, and a lamp keeps its real size measured along the panel.
    std::vector<double> vv;
    Skin(const EndGuide& e, double tm, double yLow = 0) : eased(easedNormals(e)), g(eased), tauMid(tm) {
        const int n = 160; double s = 0; V q{};
        for (int i = 0; i <= n; ++i) {
            V p = at(1.0 - double(i) / n, tm, 0);
            if (i) s += len(p - q);
            a.push_back(s); x.push_back(p.x); q = p;
        }
        top = at(0.6, 1.0, 0).y;
        vv.assign(size_t(g.np * g.nt), 0);
        for (int i = 0; i < g.np; ++i) {
            std::vector<double> c(size_t(g.nt), 0);
            auto P = [&](int j) { const auto& r = g.P[size_t(j * g.np + i)]; return V{r[0], r[1], r[2]}; };
            for (int j = 1; j < g.nt; ++j) c[size_t(j)] = c[size_t(j - 1)] + len(P(j) - P(j - 1));
            // anchored where the column first reaches the lamps' lowest line, 2 cm over the bumper, so that a ledge on
            // top of the bumper (flat, its y standing still) never counts as height
            const double yA = yLow + 0.020;
            double c0 = c[0], y0 = P(0).y;
            if (P(0).y < yA) for (int j = 1; j < g.nt; ++j) if (P(j).y >= yA) {
                const double t = (yA - P(j - 1).y) / std::max(1e-9, P(j).y - P(j - 1).y);
                c0 = mix(c[size_t(j - 1)], c[size_t(j)], t); y0 = yA; break;
            }
            for (int j = 0; j < g.nt; ++j) vv[size_t(j * g.np + i)] = y0 + c[size_t(j)] - c0;
        }
    }
    // the highest skin height a lamp may reach in a column: below tau 0.955, below where the skin turns to face up (onto
    // the boot lid or a deck) and below an overhanging lip, where it faces down; a lamp drawn there would fold its layers
    double vTop(double phi, double vFrom) const {
        double best = vAt(phi, 0.955);
        float pp[3] = {0, 0, 0}, pn[3] = {0, 0, 0};
        double t0 = 0.30; while (t0 < 0.955 && vAt(phi, t0) < vFrom) t0 += 0.005;      // only above the lamp's lowest line
        for (double t = t0; t <= 0.955; t += 0.005) {
            float p[3], n[3]; cat(float(phi), float(t), p, n);
            // also where the skin bends tighter than a 9 cm radius (a roof or gutter edge): the guide's grid cannot follow it
            bool tight = false;
            if (t > t0) { const double ds = std::sqrt((p[0] - pp[0]) * (p[0] - pp[0]) + (p[1] - pp[1]) * (p[1] - pp[1]) + (p[2] - pp[2]) * (p[2] - pp[2]));
                const double c = std::clamp(double(n[0] * pn[0] + n[1] * pn[1] + n[2] * pn[2]), -1.0, 1.0); tight = t > 0.5 && ds > 1e-6 && std::acos(c) / ds > 11.0; }
            for (int k = 0; k < 3; ++k) { pp[k] = p[k]; pn[k] = n[k]; }
            if (n[1] > 0.62f || (n[1] < -0.30f && t > 0.6) || tight) { best = std::min(best, vAt(phi, t) - (tight ? 0.004 : 0.0)); break; }
        }
        return best;
    }
    // The guide read as a smooth surface (Catmull-Rom over its grid) instead of flat cells: where the tail turns round the
    // corner a cell is 25 mm wide and bends a lot, and the flat cell fell a millimetre or more under the painted skin.
    void cat(float phi, float tau, float p[3], float n[3]) const {
        const float fp = std::max(0.f, std::min(1.f, phi)) * (g.np - 1), ft = std::max(0.f, std::min(1.f, tau)) * (g.nt - 1);
        const int i = std::min(g.np - 2, int(fp)), j = std::min(g.nt - 2, int(ft)); const float u = fp - i, v = ft - j;
        auto w = [](float t, float o[4]) { const float t2 = t * t, t3 = t2 * t; o[0] = 0.5f * (-t3 + 2 * t2 - t); o[1] = 0.5f * (3 * t3 - 5 * t2 + 2); o[2] = 0.5f * (-3 * t3 + 4 * t2 + t); o[3] = 0.5f * (t3 - t2); };
        float wu[4], wv[4]; w(u, wu); w(v, wv);
        for (int k = 0; k < 3; ++k) { p[k] = 0; n[k] = 0; }
        for (int b = 0; b < 4; ++b) for (int a = 0; a < 4; ++a) {
            const int ia = std::clamp(i - 1 + a, 0, g.np - 1), jb = std::clamp(j - 1 + b, 0, g.nt - 1); const size_t q = size_t(jb * g.np + ia);
            const float ww = wu[a] * wv[b];
            for (int k = 0; k < 3; ++k) { p[k] += ww * g.P[q][size_t(k)]; n[k] += ww * g.N[q][size_t(k)]; }
        }
        const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) + 1e-12f; for (int k = 0; k < 3; ++k) n[k] /= l;
    }
    double vAt(double phi, double tau) const {      // the skin height v at a point of the guide
        const double fp = std::clamp(phi, 0.0, 1.0) * (g.np - 1), ft = std::clamp(tau, 0.0, 1.0) * (g.nt - 1);
        const int i = std::min(g.np - 2, int(fp)), j = std::min(g.nt - 2, int(ft)); const double u = fp - i, w = ft - j;
        auto q = [&](int a, int b) { return vv[size_t(b * g.np + a)]; };
        return mix(mix(q(i, j), q(i + 1, j), u), mix(q(i, j + 1), q(i + 1, j + 1), u), w);
    }
    V at(double phi, double tau, double h) const {
        float p[3], n[3]; cat(float(std::min(1.0, std::max(0.0, phi))), float(std::min(1.0, std::max(0.0, tau))), p, n);
        return {p[0] + h * n[0], p[1] + h * n[1], -(p[2] + h * n[2])};
    }
    static double look(double v, const std::vector<double>& from, const std::vector<double>& to) {
        size_t k = size_t(std::upper_bound(from.begin(), from.end(), v) - from.begin());
        if (k == 0) return to[0]; if (k >= from.size()) return to.back();
        double w = (v - from[k - 1]) / std::max(1e-12, from[k] - from[k - 1]); return to[k - 1] + w * (to[k] - to[k - 1]);
    }
    double phiOf(double s) const { double k = 0; {
        // past either end the skin carries straight on, so that nothing drawn there folds onto the edge
        size_t i = size_t(std::upper_bound(a.begin(), a.end(), s) - a.begin()); const size_t n = a.size();
        if (i == 0) k = (s - a[0]) / std::max(1e-12, a[1] - a[0]);
        else if (i >= n) k = double(n - 1) + (s - a[n - 1]) / std::max(1e-12, a[n - 1] - a[n - 2]);
        else k = double(i - 1) + (s - a[i - 1]) / std::max(1e-12, a[i] - a[i - 1]); }
        return 1.0 - k / double(a.size() - 1); }
    double arcOfX(double v) const { return look(v, x, a); }
    double xOfArc(double s) const { return look(s, a, x); }
    // the guide's surface, carried on along its tangents outside the unit square
    void ext(double ph, double tau, float p[3], float n[3]) const {
        const double pc = std::clamp(ph, 0.0, 1.0), tc = std::clamp(tau, 0.0, 1.0);
        cat(float(pc), float(tc), p, n);
        if (pc == ph && tc == tau) return;
        const double d = 1e-3; float q[3], m[3];
        if (pc != ph) { const double s2 = pc > 0.5 ? -d : d; cat(float(pc + s2), float(tc), q, m); for (int k = 0; k < 3; ++k) p[k] += float((p[k] - q[k]) / -s2 * (ph - pc) * 1.0); }
        if (tc != tau) { const double s2 = tc > 0.5 ? -d : d; float r0[3]; cat(float(pc), float(tc), r0, m); cat(float(pc), float(tc + s2), q, m); for (int k = 0; k < 3; ++k) p[k] += float((r0[k] - q[k]) / -s2 * (tau - tc)); }
    }
    V point(double s, double yy, double h, V* normal=nullptr) const {
        // Each row of an EndGuide column is linear in tau. Search its
        // skin heights v, then evaluate the bilinear surface only once.
        const double ph=phiOf(s), col=ph*(g.np-1);
        const int i=std::clamp(int(col),0,g.np-2);
        auto yAt=[&](int j) {      // the skin height v, which only climbs up a column
            const size_t k=size_t(j)*g.np+i;
            return mix(vv[k],vv[k+1],col-i);
        };
        int lo=0,hi=g.nt-1;
        while(hi-lo>1) {
            int mid=(lo+hi)/2;
            if(yAt(mid)<yy) lo=mid; else hi=mid;
        }
        const double y0=yAt(lo), u=std::clamp((yy-y0)/std::max(1e-9,yAt(hi)-y0),-4.,5.);
        float p[3],n[3]; ext(ph,(lo+u)/(g.nt-1),p,n);
        if(normal) *normal=V{n[0],n[1],-n[2]};
        // every layer stands 1.2 mm further off than drawn: the guide is a coarse grid over the painted skin and follows it
        // to within about a millimetre, so a tray drawn 0.8 mm up came within a few tenths of the paint and flickered
        const double hh = h + kLift;
        const V out{p[0]+hh*n[0],p[1]+hh*n[1],-(p[2]+hh*n[2])};
        rec[key(out)] = {s, yy, h};
        return out;
    }
};

std::vector<P2> cutX(const std::vector<P2>& o, double lim, bool keepBelow) {      // the part of a closed outline on one side of x = lim
    std::vector<P2> r; const size_t n = o.size();
    for (size_t i = 0; i < n; ++i) {
        const P2 a = o[i], b = o[(i + 1) % n]; const bool ia = keepBelow ? a.x <= lim : a.x >= lim, ib = keepBelow ? b.x <= lim : b.x >= lim;
        if (ia) r.push_back(a);
        if (ia != ib) { const double t = (lim - a.x) / (b.x - a.x); r.push_back({lim, a.y + t * (b.y - a.y)}); }
    }
    return r;
}
std::vector<P2> finer(const std::vector<P2>& o, double step, bool closed) {
    std::vector<P2> r; const size_t n = o.size(); if (!n) return r;
    for (size_t i = 0; i + (closed ? 0 : 1) < n; ++i) {
        const P2 a = o[i], b = o[(i + 1) % n]; const double l = len(b - a); if (l < 1e-6) continue;
        const int k = std::max(1, int(std::ceil(l / step)));
        for (int q = 0; q < k; ++q) r.push_back(mix(a, b, double(q) / k));
    }
    if (!closed) r.push_back(o.back());
    return r;
}
double area(const std::vector<P2>& o) { double s = 0; for (size_t i = 0, n = o.size(); i < n; ++i) s += o[i].x * o[(i + 1) % n].y - o[(i + 1) % n].x * o[i].y; return 0.5 * s; }

// ------------------------------------------------------------------ generated tail lamps
// 224 lamps drawn from a seed in 8 families. Proportions follow the golden ratio: the lamp's width to height is near
// phi^2 or phi^3, the inner end is 1/phi of the outer end's height, kinks and the borders between the brake, turn and
// reverse zones fall on 1/phi^2 and 1/phi of the width, the brake zone is phi times the turn zone, nested round units
// shrink by 1/phi. Every element is laid out in metres on a nominal frame and kept clear of the lens rim and of its
// neighbours with 30 % to spare, so it still fits when the car gives the lamp a smaller frame.
constexpr double PHI = 1.6180339887498949;
constexpr int GEN0 = 32, GEN_STYLES = 8, GEN_PER = 28;
const char* const kGenStyle[GEN_STYLES] = {"Işık kılavuzu", "3B kanatlar", "Boydan bant", "Krom klasik", "Yuvarlak retro", "Füme spor", "Dikey", "Piksel matris"};

struct GR {
    uint32_t s;
    uint32_t next() { s = s * 747796405u + 2891336453u; uint32_t x = ((s >> ((s >> 28) + 4)) ^ s) * 277803737u; return (x >> 22) ^ x; }
    double u() { return double(next() >> 8) / 16777216.0; }
    double r(double a, double b) { return a + (b - a) * u(); }
    int i(int a, int b) { return a + int(next() % uint32_t(b - a + 1)); }
    bool c(double p) { return u() < p; }
    template <class T> T pick(std::initializer_list<T> l) { return l.begin()[next() % l.size()]; }
};

bool insidePoly(const std::vector<P2>& o, P2 p) {
    bool in = false;
    for (size_t i = 0, n = o.size(), j = n - 1; i < n; j = i++)
        if ((o[i].y > p.y) != (o[j].y > p.y) && p.x < (o[j].x - o[i].x) * (p.y - o[i].y) / (o[j].y - o[i].y) + o[i].x) in = !in;
    return in;
}
double edgeDist(const std::vector<P2>& o, P2 p) {
    double d = 1e9;
    for (size_t i = 0, n = o.size(); i < n; ++i) {
        P2 a = o[i], b = o[(i + 1) % n], e = b - a; double l2 = e.x * e.x + e.y * e.y;
        double t = l2 > 0 ? std::max(0.0, std::min(1.0, ((p.x - a.x) * e.x + (p.y - a.y) * e.y) / l2)) : 0;
        d = std::min(d, len(p - (a + e * t)));
    }
    return d;
}
// clearance of a point inside the outline (negative outside)
double clearance(const std::vector<P2>& o, P2 p) { double d = edgeDist(o, p); return insidePoly(o, p) ? d : -d; }

struct GenDesign {
    GR& g; double W, H;
    Lamp L{"", 0.46, 0.6, 0.1, 0.65, {}};
    std::vector<P2> poly;            // outline of the unit being filled, metres, counter-clockwise
    Unit* cur = nullptr;
    P2 n(P2 p) const { return {p.x / W, p.y / H}; }
    std::vector<P2> n(const std::vector<P2>& v) const { std::vector<P2> o; for (auto& p : v) o.push_back(n(p)); return o; }
    void unit(const std::vector<P3>& cornersM, int lens, int tray) {
        Unit u; for (auto& c : cornersM) u.o.push_back({c.x / W, c.y / H, c.r}); u.lens = lens; u.tray = tray;
        L.u.push_back(u); cur = &L.u.back();
        poly = rpoly(cornersM, 6); if (area(poly) < 0) std::reverse(poly.begin(), poly.end());
    }
    // the vertical span free at x0..x1 at least `m` inside the outline, or false
    bool span(double x0, double x1, double m, double& y0, double& y1) const {
        y0 = -1e9; y1 = 1e9;
        for (int k = 0; k <= 6; ++k) {
            const double x = mix(x0, x1, k / 6.0);
            std::vector<double> ys;
            for (size_t i = 0, nn = poly.size(); i < nn; ++i) {
                P2 a = poly[i], b = poly[(i + 1) % nn];
                if ((a.x > x) != (b.x > x)) ys.push_back(a.y + (x - a.x) / (b.x - a.x) * (b.y - a.y));
            }
            std::sort(ys.begin(), ys.end());
            double best = -1, lo = 0, hi = 0;
            for (size_t i = 0; i + 1 < ys.size(); i += 2) if (ys[i + 1] - ys[i] > best) { best = ys[i + 1] - ys[i]; lo = ys[i]; hi = ys[i + 1]; }
            if (best < 0) return false;
            y0 = std::max(y0, lo); y1 = std::min(y1, hi);
        }
        // the corners round the outline off: step in until the box clears it by m everywhere
        for (int it = 0; it < 40 && y1 - y0 > 2 * m; ++it) {
            bool ok = true;
            for (int k = 0; k <= 8 && ok; ++k) for (double yy : {y0 + m, y1 - m, 0.5 * (y0 + y1)}) if (clearance(poly, {mix(x0, x1, k / 8.0), yy}) < m - 1e-5) ok = false;
            for (int k = 0; k <= 4 && ok; ++k) for (double xx : {x0, x1}) if (clearance(poly, {xx, mix(y0 + m, y1 - m, k / 4.0)}) < m - 1e-5) ok = false;
            if (ok) break;
            y0 += 0.001; y1 -= 0.001;
        }
        y0 += m; y1 -= m;
        return y1 - y0 > 0.006;
    }
    void add(El e) { cur->el.push_back(std::move(e)); }
    void blockM(double x0, double x1, double y0, double y1, int mat) { add(block(x0 / W, x1 / W, y0 / H, y1 / H, mat)); }
    void pipeM(const std::vector<P2>& pM, double d, int mat, bool closed = false) { El e{E_PIPE, n(pM), d, 0, mat}; e.closed = closed; add(e); }
    void finM(P2 a, P2 b, int mat, double t = 0.0016, double top = 0.0086) { add({E_FIN, {n(a), n(b)}, t, top, mat}); }
    void dotM(P2 c, double r, int mat) { add(dot(c.x / W, c.y / H, r / H, mat)); }
    void ringM(P2 c, double r, double w, int mat) { add(ring(c.x / W, c.y / H, r / H, w / H, mat)); }
    // fills the box (metres) with one function, in one of several real constructions
    void fill(double x0, double x1, double y0, double y1, int mat, int how) {
        const double w = x1 - x0, h = y1 - y0;
        if (w < 0.006 || h < 0.006) return;
        switch (how) {
        case 1: {      // blades: a row of 3D fins
            const double pitch = std::max(0.0075, std::min(0.016, w / std::max(2, int(w / 0.011))));
            const int k = std::max(1, int(w / pitch));
            const double lean = std::min(0.25 * h, 0.4 * w) * g.pick({0.0, 0.0, 1.0, -1.0}), side = 0.0012 + 0.5 * std::fabs(lean);
            const double c0 = x0 + side, c1 = x1 - side;      // the blades stay parallel: both ends inside the box
            if (c1 <= c0) { finM({0.5 * (x0 + x1), y0 + 0.001}, {0.5 * (x0 + x1), y1 - 0.001}, mat); break; }
            const int kk = std::max(1, std::min(k, int((c1 - c0) / 0.0075) + 1));
            for (int i = 0; i < kk; ++i) {
                const double x = kk == 1 ? 0.5 * (c0 + c1) : mix(c0, c1, double(i) / (kk - 1));
                finM({x - 0.5 * lean, y0 + 0.001}, {x + 0.5 * lean, y1 - 0.001}, mat);
            }
            break;
        }
        case 2: {      // LED dots on a grid
            const double pitch = std::max(0.0085, std::min(w, h) / std::max(1, int(std::min(w, h) / 0.010)));
            const int nx = std::max(1, int(w / pitch)), ny = std::max(1, int(h / pitch));
            const double r = std::min(0.33 * pitch, 0.0042);
            const int mx = std::min(nx, 18), my = std::min(ny, 4);
            for (int i = 0; i < mx; ++i) for (int j = 0; j < my; ++j) dotM({x0 + (i + 0.5) * w / mx, y0 + (j + 0.5) * h / my}, r, mat);
            break;
        }
        case 3: {      // stacked light guides
            const double d = std::min(0.0062, h / 3.2);
            const int k = std::max(1, std::min(3, int((h + 0.004) / (d + 0.004))));
            for (int i = 0; i < k; ++i) { const double y = y0 + (i + 0.5) * h / k; pipeM({{x0 + 0.5 * d, y}, {x1 - 0.5 * d, y}}, d, mat); }
            break;
        }
        default: blockM(x0, x1, y0, y1, mat); break;     // a faceted reflector
        }
    }
};

Lamp generateTail(int kind) {
    const int gi = std::max(0, kind - GEN0), style = std::min(GEN_STYLES - 1, gi / GEN_PER), var = gi % GEN_PER;
    GR g{uint32_t(0x9E3779B9u * uint32_t(gi + 1) ^ 0x5bd1e995u)}; g.next(); g.next();
    double H = 0.11, k = PHI * PHI * PHI;
    switch (style) {
    case 0: H = g.r(0.090, 0.140); k = g.r(3.4, 4.6); break;
    case 1: H = g.r(0.085, 0.125); k = g.r(3.8, 5.0); break;
    case 2: H = g.r(0.058, 0.085); k = g.r(4.6, 6.2); break;
    case 3: H = g.r(0.120, 0.175); k = g.r(2.4, 3.3); break;
    case 4: H = g.r(0.120, 0.165); k = 2.6; break;
    case 5: H = g.r(0.065, 0.100); k = g.r(4.4, 6.0); break;
    case 6: H = g.r(0.260, 0.340); k = 0.5; break;
    case 7: H = g.r(0.085, 0.125); k = g.r(3.6, 4.8); break;
    }
    double W = std::min(0.62, H * k);
    GenDesign D{g, W, H};
    Lamp& L = D.L;
    L.h = H; L.wrap = style == 6 ? 0.10 : g.r(0.45, 0.85); L.at = g.r(0.55, 0.85);
    L.in = std::max(0.30, std::min(0.82, 0.925 - (W - L.wrap * 0.12) / 0.88));
    char nm[48]; std::snprintf(nm, sizeof nm, "%s %d", kGenStyle[style], var + 1); L.label = nm;
    const double ip = 1 / PHI, ip2 = ip * ip;
    // ---- outline of a modern single lens: tapered inner end, kinks on the golden divisions
    auto modern = [&](int lens, int tray) {
        const double taper = g.pick({1.0, ip, ip, ip2 + 0.2}), hi = H * taper, c = std::max(0.5 * hi, std::min(H - 0.5 * hi, H * g.r(0.42, 0.62)));
        const double rr = 0.018, xb = W * g.pick({ip2, ip}), xt = W * g.pick({ip, 1 - ip2 * 0.5});
        std::vector<P3> q{{0, c - 0.5 * hi, rr}};
        if (c - 0.5 * hi > 0.012) q.push_back({xb, 0, g.r(0.05, 0.12)});
        q.push_back({W, H * g.r(0.04, 0.30), g.r(0.020, 0.030)});
        q.push_back({W * g.r(0.96, 1.0), H, g.r(0.020, 0.030)});
        if (c + 0.5 * hi < H - 0.012) q.push_back({xt, H, g.r(0.06, 0.14)});
        q.push_back({0, c + 0.5 * hi, rr});
        D.unit(q, lens, tray);
    };
    // ---- the contour light guide: part of the outline, drawn at a fixed distance inside it
    auto contour = [&](double inset, double d, int mat, int shape) {
        auto loop = gen::cab::inset(D.poly, inset);
        if (area(loop) <= 0) return false;
        loop = finer(loop, 0.006, true);
        if (shape == 0) { D.pipeM(loop, d, mat, true); return true; }
        std::vector<char> on(loop.size());
        double ymid = 0; for (auto& p : loop) ymid += p.y / loop.size();
        for (size_t i = 0; i < loop.size(); ++i) {
            const P2 p = loop[i];
            on[i] = shape == 1 ? p.x > 0.035 * W                     // C: open at the inner end
                  : shape == 2 ? (p.y > ymid || p.x > 0.80 * W)      // L: along the top and down the outer end
                               : (p.y > ymid && p.x > 0.03 * W);     // single upper sweep
        }
        // the longest run of points that are on, around the loop
        size_t best = 0, bestAt = 0, n = loop.size();
        for (size_t s0 = 0; s0 < n; ++s0) if (on[s0] && !on[(s0 + n - 1) % n]) {
            size_t l = 0; while (l < n && on[(s0 + l) % n]) ++l;
            if (l > best) { best = l; bestAt = s0; }
        }
        if (best < 4) return false;
        std::vector<P2> run; for (size_t l = 0; l < best; ++l) run.push_back(loop[(bestAt + l) % n]);
        D.pipeM(run, d, mat);
        return true;
    };
    // ---- brake / turn / reverse side by side in the core, split on the golden ratio
    auto zones = [&](double inset, int howBrake, bool turnFirst) {
        double xs0 = 1e9, xs1 = -1e9;
        auto core = gen::cab::inset(D.poly, inset);
        for (auto& p : core) { xs0 = std::min(xs0, p.x); xs1 = std::max(xs1, p.x); }
        xs0 += 0.010; xs1 -= 0.010;
        const double w = xs1 - xs0, gap = 0.006;
        if (w < 0.08) return false;
        // reverse : turn : brake = 1/phi^2 : 1/phi : 1 of the core (brake is phi times the turn zone)
        const double tot = ip2 + ip + 1, wr = w * ip2 / tot, wt = w * ip / tot;
        double a = xs0;
        struct Z { double w; int mat, how; } z[3] = {{wr, T_WHITE, 0}, {wt, T_AMBER, g.pick({0, 0, 2})}, {w - wr - wt, T_BRAKE, howBrake}};
        if (turnFirst) std::swap(z[0], z[1]);
        bool any = false;
        for (auto& zz : z) {
            double y0, y1;
            if (D.span(a, a + zz.w - gap, inset, y0, y1)) {
                const double hh = y1 - y0, keep = std::min(hh, std::max(0.012, hh * (zz.mat == T_BRAKE ? 1.0 : ip)));
                const double ym = 0.5 * (y0 + y1);
                D.fill(a, a + zz.w - gap, ym - 0.5 * keep, ym + 0.5 * keep, zz.mat, zz.how);
                any = true;
            }
            a += zz.w;
        }
        return any;
    };
    const int lensRed = g.pick({T_RED, T_RED, T_SMOKE}), trayM = g.pick({T_TRAY, T_TRAY, T_FRAME});
    switch (style) {
    case 0: {     // contour light guide round a lens, the functions inside it
        modern(lensRed, trayM);
        const double d = g.r(0.0056, 0.0072), ins = 0.0072 + 0.5 * d;
        contour(ins, d, T_LIGHT, g.i(0, 3));
        zones(ins + 0.5 * d + 0.0060, g.pick({0, 1, 2, 3}), g.c(0.5));
        break;
    }
    case 1: {     // 3D blades: a sweep of lit fins, a light guide under them, the rest at the inner end
        modern(lensRed, g.pick({T_FRAME, T_TRAY}));
        const double d = g.r(0.0052, 0.0064), ins = 0.0070 + 0.5 * d;
        // the guide along the lower edge
        std::vector<P2> low;
        for (double x = W * ip2 + 0.010; x < W - 0.030; x += 0.008) { double y0, y1; if (D.span(x - 0.002, x + 0.002, ins, y0, y1)) low.push_back({x, y0}); }
        for (int it = 0; it < 3 && low.size() > 2; ++it) { auto q = low; for (size_t i = 1; i + 1 < q.size(); ++i) low[i].y = std::max(q[i].y, (q[i - 1].y + q[i].y + q[i + 1].y) / 3); }
        if (low.size() > 3) D.pipeM(low, d, T_BRAKE);
        const double x0 = W * ip2 + 0.004, x1 = W - 0.016, mrg = ins + 0.5 * d + 0.0045;
        const double pitch = g.r(0.010, 0.015), lean = g.pick({0.0, 0.35, 0.6, -0.35});
        int nf = 0; const double reach = 0.5 * std::fabs(lean) * H + 0.002;
        for (double x = x0 + reach; x + reach < x1 && nf < 30; x += pitch) {
            double y0, y1;
            if (!D.span(x - 0.003, x + 0.003, mrg, y0, y1)) continue;
            const double dx = lean * (y1 - y0);
            double ya = y0, yb = y1, xa = x - 0.5 * dx, xb = x + 0.5 * dx;
            if (clearance(D.poly, {xa, ya}) < mrg || clearance(D.poly, {xb, yb}) < mrg) continue;
            D.finM({xa, ya}, {xb, yb}, T_LIGHT); ++nf;
        }
        double y0, y1;
        const double xi0 = 0.020, xi1 = W * ip2 - 0.004, xm = mix(xi0, xi1, ip2);
        if (D.span(xi0, xm - 0.003, 0.012, y0, y1)) D.fill(xi0, xm - 0.003, y0, y1, T_WHITE, 0);
        if (D.span(xm + 0.003, xi1, 0.012, y0, y1)) D.fill(xm + 0.003, xi1, y0, y1, T_AMBER, 0);
        break;
    }
    case 2: {     // full-width band: a slim lens whose guide runs on across the tailgate
        L.in = g.r(0.44, 0.52); L.across = true;
        const double rr = 0.012;
        D.unit({{0, H * 0.10, rr}, {W * ip, 0, g.r(0.04, 0.09)}, {W, H * g.r(0.05, 0.25), 0.016}, {W * 0.98, H, 0.016}, {0, H * 0.90, rr}}, lensRed, trayM);
        const double d = std::min(0.0062, 0.18 * H);
        double y0, y1;
        if (D.span(0.012, W - 0.020, 0.0068 + 0.5 * d, y0, y1)) {
            // at the height of the bar that runs on across the tailgate
            const double ym = (0.62 * H > y0 + 0.5 * d + 0.010 && 0.62 * H < y1 - 0.5 * d) ? 0.62 * H : mix(y0, y1, ip);
            D.pipeM({{0.012, ym}, {W - 0.022, ym}}, d, T_LIGHT);
            const double yb = y0 + 0.004;
            if (ym - yb > d + 0.006) {
                const double xa = 0.016, xb = W * ip2, xc = W * ip;
                D.blockM(xa, xb - 0.004, yb, ym - 0.5 * d - 0.0035, T_WHITE);
                D.blockM(xb + 0.002, xc - 0.004, yb, ym - 0.5 * d - 0.0035, T_AMBER);
                D.fill(xc + 0.002, W - 0.026, yb, ym - 0.5 * d - 0.0035, T_BRAKE, g.pick({0, 3}));
            } else {
                D.pipeM({{W * ip, y0 + 0.5 * d}, {W - 0.024, y0 + 0.5 * d}}, std::min(d, (ym - y0) * 0.5), T_BRAKE);
            }
        }
        // a band this slim keeps its turn and reverse light low in the lens: small blocks if there was no room above
        bool hasT = false, hasW = false, hasB = false;
        for (auto& e : D.cur->el) { hasT |= e.mat == T_AMBER; hasW |= e.mat == T_WHITE; hasB |= e.mat == T_BRAKE; }
        if (!hasT || !hasW || !hasB) {
            D.cur->el.clear();
            if (D.span(0.012, W - 0.020, 0.0068, y0, y1)) {
                const double hh = y1 - y0, d2 = std::min(0.0056, 0.42 * hh);
                D.pipeM({{0.014, y1 - 0.5 * d2}, {W - 0.022, y1 - 0.5 * d2}}, d2, T_LIGHT);
                const double yb0 = y0, yb1 = y1 - d2 - 0.0035;
                if (yb1 - yb0 > 0.005) {
                    D.blockM(0.016, W * ip2 - 0.004, yb0, yb1, T_WHITE);
                    D.blockM(W * ip2 + 0.002, W * ip - 0.004, yb0, yb1, T_AMBER);
                    D.blockM(W * ip + 0.002, W - 0.026, yb0, yb1, T_BRAKE);
                } else { D.dotM({W * 0.2, 0.5 * (y0 + y1)}, 0.3 * hh, T_WHITE); D.dotM({W * 0.45, 0.5 * (y0 + y1)}, 0.3 * hh, T_AMBER); D.dotM({W * 0.75, 0.5 * (y0 + y1)}, 0.3 * hh, T_BRAKE); }
            }
        }
        break;
    }
    case 3: {     // chrome classic: two or three chambers on the golden split, each in its own chrome tray
        const int nu = g.pick({2, 3, 3});
        const double gap = 0.010, r = g.r(0.006, 0.014);
        std::vector<double> ws = nu == 2 ? std::vector<double>{1.0, PHI} : std::vector<double>{ip, 1.0, ip};
        if (nu == 3 && g.c(0.5)) ws = {1.0, ip, 1.0};
        double tot = 0; for (double w : ws) tot += w;
        const double avail = W - gap * (nu - 1); double x = 0;
        const int mats[3][3] = {{T_BRAKE, T_WHITE, T_AMBER}, {T_AMBER, T_BRAKE, T_WHITE}, {T_WHITE, T_BRAKE, T_AMBER}};
        const int order = g.i(0, 2);
        const bool tiered = nu == 2;
        for (int i = 0; i < nu; ++i) {
            const double w = avail * ws[size_t(i)] / tot, x0 = x, x1 = x + w; x = x1 + gap;
            const int fn = tiered ? (i == 0 ? T_BRAKE : T_AMBER) : mats[order][i];
            const int lens = fn == T_AMBER && g.c(0.5) ? T_CLEAR : T_RED;
            const double yb = i == nu - 1 ? H * g.r(0.0, 0.10) : 0;
            D.unit({{x0, 0, r}, {x1, yb, r + 0.004}, {x1, H, r + 0.004}, {x0, H, r}}, lens, T_CHROME);
            double y0, y1;
            if (!D.span(x0 + 0.010, x1 - 0.010, 0.010, y0, y1)) continue;
            if (tiered && i == 1) {      // upper amber, lower reverse and reflector
                const double ym = mix(y0, y1, ip);
                D.blockM(x0 + 0.010, x1 - 0.010, ym + 0.003, y1, T_AMBER);
                const double xm = mix(x0 + 0.010, x1 - 0.010, 0.5);
                D.blockM(x0 + 0.010, xm - 0.003, y0, ym - 0.003, T_WHITE);
                D.blockM(xm + 0.003, x1 - 0.010, y0, ym - 0.003, T_REFLECT);
            } else if (fn == T_BRAKE) {
                const double ym = mix(y0, y1, ip2);      // ribbed tail light over a faceted brake light
                D.fill(x0 + 0.010, x1 - 0.010, ym + 0.003, y1, T_LIGHT, 3);
                D.blockM(x0 + 0.010, x1 - 0.010, y0, ym - 0.003, T_BRAKE);
            } else D.fill(x0 + 0.010, x1 - 0.010, y0, y1, fn, 0);
        }
        break;
    }
    case 4: {     // round: one to three lenses, radii shrinking by 1/phi
        const int nu = g.pick({1, 2, 2, 3});
        std::vector<double> R;
        for (int i = 0; i < nu; ++i) R.push_back(0.5 * std::pow(ip, 0.5 * (nu - 1 - i) * g.pick({0.0, 1.0, 1.0})));
        const double gap = 0.10;
        double tot = gap * (nu - 1); for (double r : R) tot += 2 * r;
        L.roundW = tot; L.wrap = 0;
        D.W = W = tot * H;
        double x = 0;
        // functions: the outer (largest) lens carries tail + brake, the others turn and reverse
        const int fnOf[3][3] = {{T_BRAKE, 0, 0}, {T_AMBER, T_BRAKE, 0}, {T_WHITE, T_AMBER, T_BRAKE}};
        for (int i = 0; i < nu; ++i) {
            const double r = R[size_t(i)], cx = x + r; x += 2 * r + gap;
            Unit u; u.o = {{cx / tot, 0.5, r}}; u.round = true; u.lens = T_RED; u.tray = g.pick({T_TRAY, T_CHROME});
            L.u.push_back(u); D.cur = &L.u.back();
            const double rm = r * H; const P2 c{cx * H, 0.5 * H};
            const int fn = fnOf[nu - 1][i];
            const int how = g.i(0, 2);
            if (nu == 1) {      // one lens carries all four: tail ring, turn ring, brake ring, reverse in the centre
                D.ringM(c, 0.82 * rm, 0.15 * rm, T_LIGHT); D.ringM(c, 0.62 * rm, 0.11 * rm, T_AMBER);
                D.ringM(c, 0.45 * rm, 0.13 * rm, T_BRAKE); D.dotM(c, 0.24 * rm, T_WHITE);
            } else if (fn == T_BRAKE) {
                if (how == 0) { D.ringM(c, 0.80 * rm, 0.16 * rm, T_LIGHT); D.ringM(c, 0.56 * rm, 0.12 * rm, T_CHROME); D.dotM(c, 0.34 * rm, T_BRAKE); }
                else if (how == 1) {     // a light-guide halo round a faceted brake light
                    std::vector<P2> ring; const double rp = 0.74 * rm;
                    for (int k = 0; k < 48; ++k) ring.push_back({c.x + rp * std::cos(2 * PI * k / 48), c.y + rp * std::sin(2 * PI * k / 48)});
                    D.pipeM(ring, std::min(0.0064, 0.12 * rm), T_LIGHT, true);
                    D.dotM(c, 0.46 * rm, T_BRAKE);
                } else { D.ringM(c, 0.80 * rm, 0.14 * rm, T_LIGHT); D.ringM(c, 0.62 * rm, 0.14 * rm, T_BRAKE); D.ringM(c, 0.44 * rm, 0.10 * rm, T_CHROME); D.dotM(c, 0.26 * rm, T_BRAKE); }
            } else {
                D.ringM(c, 0.78 * rm, 0.12 * rm, T_CHROME);
                D.dotM(c, 0.58 * rm, fn);
            }
        }
        if (nu == 2) {      // the reverse light rides in the smaller lens's centre
            Unit& u0 = L.u.front(); const double r = R[0] * H; const P2 c{R[0] * H, 0.5 * H};
            u0.el.clear(); D.cur = &u0;
            D.ringM(c, 0.80 * r, 0.16 * r, T_AMBER); D.ringM(c, 0.58 * r, 0.10 * r, T_CHROME); D.dotM(c, 0.40 * r, T_WHITE);
        }
        break;
    }
    case 5: {     // smoked sport: dark lens, twin floating light guides, a matrix of brake LEDs
        modern(T_SMOKE, T_FRAME);
        const double d = g.r(0.0048, 0.0060), ins = 0.0068 + 0.5 * d;
        double y0, y1;
        if (D.span(0.016, W - 0.018, ins, y0, y1)) {
            const double hh = y1 - y0;
            if (hh > 2 * d + 0.020) {
                D.pipeM({{0.018, y1 - 0.5 * d}, {W - 0.020, y1 - 0.5 * d}}, d, T_LIGHT);
                D.pipeM({{W * ip2, y0 + 0.5 * d}, {W - 0.020, y0 + 0.5 * d}}, d, T_LIGHT);
                const double b0 = y0 + d + 0.004, b1 = y1 - d - 0.004;
                D.fill(W * ip + 0.004, W - 0.022, b0, b1, T_BRAKE, 2);
                D.blockM(0.018, W * ip2 - 0.004, y0, b1, T_WHITE);
                D.fill(W * ip2 + 0.002, W * ip - 0.004, b0, b1, T_AMBER, g.pick({0, 3}));
            } else {
                D.pipeM({{0.018, mix(y0, y1, ip)}, {W - 0.020, mix(y0, y1, ip)}}, std::min(d, 0.3 * hh), T_LIGHT);
                const double b1 = mix(y0, y1, ip) - 0.5 * d - 0.0035;
                if (b1 - y0 > 0.005) {
                    D.blockM(0.018, W * ip2 - 0.004, y0, b1, T_WHITE);
                    D.blockM(W * ip2 + 0.002, W * ip - 0.004, y0, b1, T_AMBER);
                    D.fill(W * ip + 0.002, W - 0.022, y0, b1, T_BRAKE, 2);
                }
            }
        }
        break;
    }
    case 6: {     // upright, beside the tailgate: a guide drawn round the lens, functions stacked on the golden split
        L.tall = true; L.in = 0.80; L.at = 0.75;
        D.W = W = 0.14; const double r = g.r(0.020, 0.028);      // round enough for the guide to follow its corners
        D.unit({{0, 0, r}, {W, 0, r}, {W, H, r + 0.006}, {0, H, r}}, lensRed, g.pick({T_CHROME, T_TRAY, T_FRAME}));
        const double d = 0.0058, ins = 0.0072 + 0.5 * d;
        const bool guide = g.c(0.6);
        if (guide) contour(ins, d, T_LIGHT, g.pick({0, 1}));
        const double rc = r + 0.006, m = guide ? ins + 0.5 * d + 0.006 : std::max(0.012, rc - (rc - 0.0095) * 0.70711), x0 = m, x1 = W - m;      // the corners of the blocks stay clear of the lens's round ones
        const double y0 = m, y1 = H - m, h = y1 - y0;
        // brake : turn : reverse = 1 : 1/phi : 1/phi^2, brake at the top where the eye looks
        const double tot = 1 + ip + ip2, hb = h * 1 / tot, ht = h * ip / tot;
        if (guide) D.fill(x0, x1, y1 - hb + 0.003, y1, T_BRAKE, g.pick({0, 1, 2}));
        else {     // no guide: the tail light takes the top of the brake zone
            const double ys = y1 - hb * ip2;
            D.fill(x0, x1, ys + 0.003, y1, T_LIGHT, 0);
            D.fill(x0, x1, y1 - hb + 0.003, ys - 0.003, T_BRAKE, g.pick({0, 1, 2}));
        }
        D.fill(x0, x1, y1 - hb - ht + 0.003, y1 - hb - 0.003, T_AMBER, g.pick({0, 2}));
        D.blockM(x0, x1, y0, y1 - hb - ht - 0.003, T_WHITE);
        break;
    }
    default: {    // pixel matrix: square LED pixels on a grid, the signature drawn by which of them light
        modern(g.pick({T_SMOKE, T_RED}), T_FRAME);
        const double pitch = g.r(0.0115, 0.0145), r = 0.32 * pitch, m = 0.0075 + r;
        std::vector<P2> pts;
        for (double y = 0.5 * pitch; y < H; y += pitch) for (double x = 0.5 * pitch; x < W; x += pitch) if (clearance(D.poly, {x, y}) > m) pts.push_back({x, y});
        if (pts.size() > 150) { std::vector<P2> keep; for (size_t i = 0; i < pts.size(); i += 2) keep.push_back(pts[i]); pts = keep; }
        const int pattern = g.i(0, 2);
        double maxY = 0, minY = 1e9; for (auto& p : pts) { maxY = std::max(maxY, p.y); minY = std::min(minY, p.y); }
        for (auto& p : pts) {
            const double ec = clearance(D.poly, p);
            int mat = T_BRAKE;
            if (p.x < W * ip2 * 0.62) mat = T_WHITE;
            else if (p.x < W * ip2) mat = T_AMBER;
            else if (pattern == 0 ? ec < m + pitch : pattern == 1 ? p.y > maxY - 0.5 * pitch : (std::fmod(p.x / pitch, 2.0) < 1.0)) mat = T_LIGHT;
            D.dotM(p, r, mat);
        }
        bool t = false; for (auto& e : D.cur->el) t |= e.mat == T_LIGHT;
        if (!t) for (auto& e : D.cur->el) if (e.mat == T_BRAKE) { e.mat = T_LIGHT; break; }
        break;
    }
    }
    // a lens too small for its family's layout still gets all four lights, in the simplest arrangement that fits
    bool has[T_COUNT] = {};
    for (auto& u : L.u) for (auto& e : u.el) has[e.mat] = true;
    if ((!has[T_BRAKE] || !has[T_AMBER] || !has[T_WHITE]) && !L.u.empty() && !L.u.back().round) {
        D.cur = &L.u.back(); D.poly = rpoly([&] { std::vector<P3> q; for (auto& c : D.cur->o) q.push_back({c.x * D.W, c.y * D.H, c.r}); return q; }(), 6);
        if (area(D.poly) < 0) std::reverse(D.poly.begin(), D.poly.end());
        D.cur->el.clear();
        double y0, y1; const double x0 = 0.014, x1 = D.W - 0.018;
        if (D.span(x0, x1, 0.0062, y0, y1)) {
            const double xa = mix(x0, x1, ip2), xb = mix(x0, x1, ip), ys = y1 - (y1 - y0) * ip2;
            D.blockM(x0, xa - 0.003, y0, y1, T_WHITE);
            D.blockM(xa + 0.003, xb - 0.003, y0, y1, T_AMBER);
            if (y1 - y0 > 0.014) { D.blockM(xb + 0.003, x1, ys + 0.0015, y1, T_LIGHT); D.blockM(xb + 0.003, x1, y0, ys - 0.0015, T_BRAKE); }
            else D.blockM(xb + 0.003, x1, y0, y1, T_BRAKE);
        }
    }
    return L;
}

std::mutex gGenMtx;
std::map<int, std::shared_ptr<const Lamp>> gGen;
std::shared_ptr<const Lamp> lampFor(int kind) {
    if (kind < GEN0) return nullptr;
    kind = std::min(kind, GEN0 + GEN_STYLES * GEN_PER - 1);
    std::lock_guard<std::mutex> lk(gGenMtx);
    auto it = gGen.find(kind);
    if (it != gGen.end()) return it->second;
    auto l = std::make_shared<Lamp>(generateTail(kind));
    l->name = nullptr;
    gGen[kind] = l;
    return l;
}

struct Builder {
    const Skin& S; double f; Msh m;
    std::vector<std::pair<int,V>> smooth;
    double reach = 0.0048;      // how far the frame reaches out round the lens
    Chart c() const { return [this](double a, double b, double h) { return S.point(a, b, h); }; }
    // nested outlines at given heights, closed in the middle
    void stack(const std::vector<std::vector<P2>>& r, const std::vector<double>& h, const std::vector<int>& mat, bool cap, double capH) {
        const size_t f0 = m.F.size(); const int n = int(r[0].size()); int b = int(m.P.size());
        const bool cover = mat.back() == T_RED || mat.back() == T_CLEAR || mat.back() == T_SMOKE;
        // Sample a single bivariate crown. Giving each polygon ring a constant
        // elevation put a visible spoke in the reflection at every corner.
        P2 lo{1e9,1e9}, hi{-1e9,-1e9};
        if (cover) for (auto p:r.front()) {
            lo.x=std::min(lo.x,p.x); lo.y=std::min(lo.y,p.y);
            hi.x=std::max(hi.x,p.x); hi.y=std::max(hi.y,p.y);
        }
        auto height=[&](P2 p, double base) {
            if (!cover || base < 0.010) return base;
            const double u=(2*p.x-lo.x-hi.x)/std::max(0.001,hi.x-lo.x);
            const double v=(2*p.y-lo.y-hi.y)/std::max(0.001,hi.y-lo.y);
            return 0.0136 - 0.0016*(u*u+v*v);
        };
        auto vertex=[&](P2 p,double base) {
            V normal;
            const int id=m.v(S.point(p.x,p.y,height(p,base),&normal));
            if (cap && (!cover || base>=0.010)) {
                // The skinny triangles of the centre fan give unstable normals.
                // Use the guide normal plus the two derivatives of the crown.
                if (cover) {
                    const double w=std::max(0.001,hi.x-lo.x), l=std::max(0.001,hi.y-lo.y);
                    const V t=unit(cross(normal,V{0,1,0}));
                    const V up=cross(t,normal);
                    normal=unit(normal+t*(0.0064*(2*p.x-lo.x-hi.x)/(w*w))
                                      +up*(0.0064*(2*p.y-lo.y-hi.y)/(l*l)));
                }
                smooth.emplace_back(id,normal);
            }
            return id;
        };
        for (size_t k = 0; k < r.size(); ++k) for (auto& p : r[k]) vertex(p,h[k]);
        for (size_t k = 0; k + 1 < r.size(); ++k) for (int i = 0; i < n; ++i) { int j = (i + 1) % n; m.quad(b + int(k) * n + i, b + int(k) * n + j, b + int(k + 1) * n + j, b + int(k + 1) * n + i, mat[k]); }
        if (cap) {
            // Fill the last ring with an even mesh (constrained Delaunay over a staggered lattice). A fan to the centre made
            // chords up to the lamp's width that sagged through the lights under a lens wrapped round the corner.
            const auto& last = r.back(); const int q = b + int(r.size() - 1) * n;
            P2 lo2{1e9, 1e9}, hi2{-1e9, -1e9}; for (auto& p : last) { lo2 = {std::min(lo2.x, p.x), std::min(lo2.y, p.y)}; hi2 = {std::max(hi2.x, p.x), std::max(hi2.y, p.y)}; }
            const double hs = std::max(0.004, 0.0085 * f);
            std::vector<gen::V2> pts; std::vector<std::array<int, 2>> E;
            for (int i = 0; i < n; ++i) { pts.push_back({last[size_t(i)].x, last[size_t(i)].y}); E.push_back({i, (i + 1) % n}); }
            std::vector<gen::V2> ring(pts.begin(), pts.end());
            gen::PipIndex inside(ring);
            int row = 0;
            for (double y = lo2.y + 0.5 * hs; y < hi2.y; y += 0.866 * hs, ++row)
                for (double x = lo2.x + (row % 2 ? 0.5 * hs : 0.0) + 0.25 * hs; x < hi2.x; x += hs) {
                    if (!inside.inside({x, y})) continue;
                    double dmin = 1e9;
                    for (int i = 0; i < n && dmin > 0.55 * hs; ++i) {
                        const P2 a = last[size_t(i)], e = last[size_t((i + 1) % n)] - a; const double l2 = e.x * e.x + e.y * e.y;
                        const double t = l2 > 0 ? std::max(0.0, std::min(1.0, ((x - a.x) * e.x + (y - a.y) * e.y) / l2)) : 0;
                        dmin = std::min(dmin, std::hypot(x - a.x - e.x * t, y - a.y - e.y * t));
                    }
                    if (dmin > 0.55 * hs) pts.push_back({x, y});
                }
            const gen::CdtResult R = gen::cdt(pts, E, 1e-9);
            std::vector<int> id(R.verts.size(), -1);
            auto vid = [&](int v) {
                if (id[size_t(v)] >= 0) return id[size_t(v)];
                const int o = R.origOf[size_t(v)];
                id[size_t(v)] = (o >= 0 && o < n) ? q + o : vertex({R.verts[size_t(v)].x, R.verts[size_t(v)].y}, capH);
                return id[size_t(v)];
            };
            std::set<std::pair<int, int>> fwd;      // the ring runs counter-clockwise: a triangle on it is inside when it runs the ring's way
            for (auto& e : E) fwd.insert({R.outOf[size_t(e[0])], R.outOf[size_t(e[1])]});
            for (auto& t : R.tris) {
                int side = 0;
                for (int k = 0; k < 3 && !side; ++k) { const int a = t[k], c2 = t[(k + 1) % 3]; if (fwd.count({a, c2})) side = 1; else if (fwd.count({c2, a})) side = -1; }
                const gen::V2 c{(R.verts[size_t(t[0])].x + R.verts[size_t(t[1])].x + R.verts[size_t(t[2])].x) / 3, (R.verts[size_t(t[0])].y + R.verts[size_t(t[1])].y + R.verts[size_t(t[2])].y) / 3};
                if (side < 0 || (side == 0 && !inside.inside(c))) continue;
                m.tri(vid(t[0]), vid(t[1]), vid(t[2]), mat.back());
            }
        }
        orient(f0);
    }
    void orient(size_t f0) {      // make the sheet look away from the car
        V d{0, 0, 0}; for (size_t i = f0; i < m.F.size(); ++i) for (int k : m.F[i]) d = d + m.P[size_t(k)];
        if (f0 >= m.F.size()) return;
        d = d * (1.0 / (3.0 * double(m.F.size() - f0)));
        m.towards(f0, {d.x > 0.35 ? 0.4 : 0.0, 0.0, -1.0});
    }
    static std::vector<P2> toward(const std::vector<P2>& o, P2 g, double t) { auto q = o; for (auto& p : q) p = mix(p, g, t); return q; }
    void housing(const std::vector<P2>& o0, int lens, int tray, bool simple) {
        const auto o = finer(o0, 0.012 * f, true); if (o.size() < 6) return;
        P2 g{0, 0}, lo{1e9, 1e9}, hi{-1e9, -1e9}; for (auto& p : o) { g = g + p * (1.0 / double(o.size())); lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; }
        (void)g;
        const auto out = inset(o, -reach), mid = inset(o, -0.75 * reach);
        const double lip = std::min({0.0030,0.10*(hi.x-lo.x),0.10*(hi.y-lo.y)});
        const bool ret = !simple && f < 2.0 && lip > 0.0018;
        // The frame's inner edge rises to meet the lens where no metallised return stands inside it.
        stack({out, out, mid, inset(o, -0.0004), o}, {-0.0030, 0.0022, 0.0034, 0.0034, ret || simple ? 0.0008 : 0.0056}, {T_FRAME, T_FRAME, T_FRAME, T_FRAME, T_FRAME}, false, 0);
        // a bright reflector behind a red cover is red: the glass alone tints too little to hide the chrome
        stack({o}, {0.0008}, {tray == T_CHROME && lens == T_RED ? int(T_RED_CHROME) : tray}, true, 0.0008);
        if (simple) return;
        // Stepped metallised return and a raised, curved polycarbonate cover.
        // Keep the wall outside the emitters even on narrow split lenses.
        const auto rim = inset(o, lip);
        if (ret)
            stack({inset(o,lip*0.95),inset(o,lip*0.72),inset(o,lip*0.35),o},
                  {0.0014,0.0050,0.0060,0.0056}, {T_TRAY,T_CHROME,T_FRAME,T_FRAME},false,0);
        // The cover starts above the top of the return (5.6 mm at the outline); it used to start at 2 mm and cut through it.
        std::vector<std::vector<P2>> r{o, inset(o, lip*0.14), inset(o, lip*0.47), rim}; std::vector<double> h{0.0060, 0.0074, 0.0094, 0.0104};
        stack(r, h, std::vector<int>(r.size(), lens), true, 0.0136);
    }
    void strip(const std::vector<P2>& path, double w, int mat, bool closed = false) {     // a light bar: half round, on the tray
        auto q = finer(path, 0.012 * f, closed); const int n = int(q.size()), nk = f < 2 ? 5 : 3; if (n < 2) return;
        std::vector<P2> nr(q.size());
        for (int i = 0; i < n; ++i) {
            P2 d = closed ? q[size_t((i + 1) % n)] - q[size_t((i + n - 1) % n)] : q[size_t(std::min(n - 1, i + 1))] - q[size_t(std::max(0, i - 1))];
            double l = std::max(1e-9, len(d)); nr[size_t(i)] = {-d.y / l, d.x / l};
        }
        const size_t f0 = m.F.size();
        sheet(m, n, nk, [&](int i, int k) { const double t = 2.0 * k / (nk - 1) - 1; P2 p = q[size_t(i)] + nr[size_t(i)] * (0.5 * w * t); return S.point(p.x, p.y, 0.0028 + 0.0044 * std::sqrt(std::max(0.0, 1 - t * t))); }, [&](int, int) { return mat; }, closed, false);
        orient(f0);
    }
    // a light guide: a round acrylic rod held over the tray, the way modern lamps draw their signature
    void pipe(const std::vector<P2>& path, double d, int mat, bool closed) {
        auto q = finer(path, 0.008 * f, closed); const int n = int(q.size()); if (n < 2) return;
        const int nk = f < 2 ? 10 : (f < 3 ? 6 : 4);
        std::vector<P2> nr(q.size());
        for (int i = 0; i < n; ++i) {
            P2 dd = closed ? q[size_t((i + 1) % n)] - q[size_t((i + n - 1) % n)] : q[size_t(std::min(n - 1, i + 1))] - q[size_t(std::max(0, i - 1))];
            double l = std::max(1e-9, len(dd)); nr[size_t(i)] = {-dd.y / l, dd.x / l};
        }
        const double R = 0.5 * d, hc = 0.0060;     // the top stays under the lens (10.4 mm and more past its rim)
        const size_t f0 = m.F.size(); const int b = int(m.P.size());
        sheet(m, n, nk, [&](int i, int k) { const double a = 2 * PI * k / nk; P2 p = q[size_t(i)] + nr[size_t(i)] * (R * std::cos(a)); return S.point(p.x, p.y, hc + R * std::sin(a)); },
              [&](int, int) { return mat; }, closed, true);
        m.outward(f0);
        if (!closed) for (int e = 0; e < 2; ++e) {      // round ends
            const int i = e ? n - 1 : 0; const P2 t = q[size_t(e ? n - 1 : 1)] - q[size_t(e ? n - 2 : 0)];
            const double tl = std::max(1e-9, len(t)); const P2 tu = t * ((e ? 1.0 : -1.0) / tl);
            const int c = m.v(S.point(q[size_t(i)].x + tu.x * 0.6 * R, q[size_t(i)].y + tu.y * 0.6 * R, hc));
            const size_t c0 = m.F.size();
            for (int k = 0; k < nk; ++k) m.tri(c, b + i * nk + (k + 1) % nk, b + i * nk + k, mat);
            const V out = S.point(q[size_t(i)].x + tu.x, q[size_t(i)].y + tu.y, hc) - S.point(q[size_t(i)].x, q[size_t(i)].y, hc);
            double sgn = 0; for (size_t k = c0; k < m.F.size(); ++k) sgn += gen::cab::dot(out, cross(m.P[size_t(m.F[k][1])] - m.P[size_t(m.F[k][0])], m.P[size_t(m.F[k][2])] - m.P[size_t(m.F[k][0])]));
            if (sgn < 0) for (size_t k = c0; k < m.F.size(); ++k) std::swap(m.F[k][1], m.F[k][2]);
        }
    }
    // a 3D blade standing on the tray from a to b: thickness t, its top edge at height top
    void fin(P2 a, P2 b, double t, double top, int mat) {
        const P2 d = b - a; const double l = len(d); if (l < 0.002) return;
        const P2 nn{-d.y / l, d.x / l};
        const int ns = std::max(1, int(std::ceil(l / (0.010 * f))));
        const double h0 = 0.0016;
        const P2 pr[4] = {{-0.5 * t, h0}, {0.5 * t, h0}, {0.5 * t, top}, {-0.5 * t, top}};
        const size_t f0 = m.F.size(); const int b0 = int(m.P.size());
        sheet(m, ns + 1, 4, [&](int i, int k) { P2 p = mix(a, b, double(i) / ns) + nn * pr[k].x; return S.point(p.x, p.y, pr[k].y); }, [&](int, int) { return mat; }, false, true);
        const int e0 = b0, e1 = b0 + ns * 4;
        m.quad(e0 + 0, e0 + 3, e0 + 2, e0 + 1, mat);
        m.quad(e1 + 0, e1 + 1, e1 + 2, e1 + 3, mat);
        m.outward(f0);
    }
    void tile(const std::vector<P2>& o0, double pitch, int mat) {      // a reflector: small ridges across it
        double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9; for (auto& p : o0) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
        if (x1 - x0 < 0.004 || y1 - y0 < 0.004) return;
        // Diamond facets on a recessed backing. At distance replace the cells by a single ridge.
        const int nx = 2 * std::max(1, int((x1 - x0) / (f < 2 ? 0.012*f : 0.048*f)));
        const int ny = f > 1.8 ? 2 : 2 * std::max(1, int((y1 - y0) / (pitch*f)));
        const size_t f0 = m.F.size();
        sheet(m, nx + 1, ny + 1, [&](int i, int k) {
            const double h = 0.0021 + 0.0018*(i%2) + 0.0023*(k%2);
            return S.point(mix(x0, x1, double(i) / nx), mix(y0, y1, double(k) / ny), h);
        }, [&](int i, int k) {
            if ((mat != T_LIGHT && mat != T_BRAKE) || f > 1.8 || ny < 4) return mat;
            // bulbs stand behind it, one for every 9 cm: full light over them, half and a fifth further out; neighbouring facets differ by one step
            const int bulbs = std::max(1, int((x1 - x0) / 0.09 + 0.5)); const double u = (i + 0.5) / nx * bulbs, a = 2 * (u - std::floor(u)) - 1, b = 2 * (k + 0.5) / ny - 1;
            const int step = std::min(2, int(1.35 * std::sqrt(a * a + 0.7 * b * b) + ((i + k) % 2 ? 0.62 : 0.0)));
            return step == 0 ? mat : (mat == T_LIGHT ? T_LIGHT_MID : T_BRAKE_MID) + step - 1;
        });
        orient(f0);
    }
};

struct Frame {
    double a0, a1, y0, h;
    double g0 = 0, g1 = 0, m0 = 0, m1 = 0;      // g1 > g0: the gap between two chambers, share g0..g1 of the drawing, lies at m0..m1 on the car
    double at(double x) const {
        if (g1 <= g0) return a0 + (a1 - a0) * x;
        return x <= g0 ? a0 + (m0 - a0) * x / g0 : x < g1 ? m0 + (m1 - m0) * (x - g0) / (g1 - g0) : m1 + (a1 - m1) * (x - g1) / (1 - g1);
    }
    P2 operator()(P2 p) const { return {at(p.x), y0 + h * p.y}; }
};

std::vector<P2> unitOutline(const Unit& u, const Frame& F, double fine) {
    std::vector<P2> o; const int nf = std::max(2, int(6 / fine));
    if (u.round) { P2 k = F({u.o[0].x, u.o[0].y}); o = circle(u.o[0].r * F.h, std::max(16, int(44 / fine)), k); }
    else { std::vector<P3> q; for (auto& p : u.o) { P2 k = F({p.x, p.y}); q.push_back({k.x, k.y, p.r}); } o = rpoly(q, nf); }
    if (area(o) < 0) std::reverse(o.begin(), o.end());
    return o;
}
// Chambers set close together share the strip of frame between them: each frame reaches at most half way.
double frameReach(const Lamp& L, size_t i, const Frame& F, double fine) {
    double gap = 1e9; const auto a = finer(unitOutline(L.u[i], F, fine), 0.004, true);
    for (size_t j = 0; j < L.u.size(); ++j) if (j != i) {
        const auto b = unitOutline(L.u[j], F, fine);
        for (auto& p : a) gap = std::min(gap, edgeDist(b, p) * (insidePoly(b, p) ? -1 : 1));
    }
    return std::max(0.0012, std::min(0.0048, 0.5 * gap - 0.0004));
}
// Rounds a bar's corners so that its inner edge never folds over itself: each corner becomes an arc of radius R, or as
// much of one as the two sides leave room for.
std::vector<P2> roundCorners(const std::vector<P2>& p, double R, bool closed) {
    const int n = int(p.size()); if (n < 3) return p;
    std::vector<P2> o;
    for (int i = 0; i < n; ++i) {
        const bool end = !closed && (i == 0 || i == n - 1);
        if (end) { o.push_back(p[size_t(i)]); continue; }
        const P2 c = p[size_t(i)], a = p[size_t((i + n - 1) % n)], b = p[size_t((i + 1) % n)];
        const double la = len(a - c), lb = len(b - c); if (la < 1e-9 || lb < 1e-9) { o.push_back(c); continue; }
        const P2 u = (a - c) * (1 / la), v = (b - c) * (1 / lb);
        const double th = std::acos(std::max(-1.0, std::min(1.0, u.x * v.x + u.y * v.y)));     // the inside angle
        if (th > PI - 0.12) { o.push_back(c); continue; }
        double d = R / std::tan(0.5 * th); d = std::min(d, std::min(0.45 * la, 0.45 * lb));
        const double r = d * std::tan(0.5 * th);
        P2 bis = u + v; const double lbis = std::max(1e-9, len(bis)); bis = bis * (1 / lbis);
        const P2 ctr = c + bis * (r / std::sin(0.5 * th)), s0 = c + u * d, s1 = c + v * d;
        const double a0 = std::atan2(s0.y - ctr.y, s0.x - ctr.x); double a1 = std::atan2(s1.y - ctr.y, s1.x - ctr.x);
        double da = a1 - a0; while (da > PI) da -= 2 * PI; while (da < -PI) da += 2 * PI;
        const int k = std::max(2, int(std::ceil(std::fabs(da) / 0.22)));
        for (int j = 0; j <= k; ++j) { const double t = a0 + da * j / k; o.push_back({ctr.x + r * std::cos(t), ctr.y + r * std::sin(t)}); }
    }
    return o;
}
// the shortest distance from a cross-section of a bar to a path
double segToPath(P2 a, P2 b, const std::vector<P2>& q) {
    auto sd = [](P2 p, P2 s0, P2 s1) { const P2 d = s1 - s0; const double l2 = d.x * d.x + d.y * d.y; double t = l2 > 0 ? ((p.x - s0.x) * d.x + (p.y - s0.y) * d.y) / l2 : 0; t = std::max(0.0, std::min(1.0, t)); return len(p - (s0 + d * t)); };
    double best = 1e9;
    for (size_t i = 0; i + 1 < q.size(); ++i) {
        best = std::min({best, sd(a, q[i], q[i + 1]), sd(b, q[i], q[i + 1]), sd(q[i], a, b), sd(q[i + 1], a, b)});
        // the two segments crossing
        const P2 r = b - a, t = q[i + 1] - q[i]; const double den = r.x * t.y - r.y * t.x;
        if (std::fabs(den) > 1e-15) { const P2 w = q[i] - a; const double u1 = (w.x * t.y - w.y * t.x) / den, u2 = (w.x * r.y - w.y * r.x) / den; if (u1 >= 0 && u1 <= 1 && u2 >= 0 && u2 <= 1) return 0; }
    }
    return best;
}
void putUnit(Builder& B, const Unit& u, const Frame& F, double lim, bool below, bool cut, double reach = 0.0048) {
    std::vector<P2> o = unitOutline(u, F, B.f);
    B.reach = reach;
    if (cut) { o = cutX(o, lim, below); if (o.size() < 3 || area(o) < 0.0002) return; }
    B.housing(o, u.lens, u.tray, false);
    const double edge = 0.0045, gapMid = lim + (below ? 0.0068 : -0.0068);
    auto inside = [&](double x) { return !cut || (below ? x <= lim - edge : x >= lim + edge); };
    std::vector<std::pair<std::vector<P2>, double>> bars;      // bars already drawn in this unit: path and width
    std::vector<int> barMat;
    // round lamps side by side never overlap: each concentric set shrinks until it clears its neighbours by 1.5 mm
    std::vector<std::pair<P2, double>> rounds;      // centre (unit coordinates) and outer radius (m)
    for (auto& e : u.el) if (e.kind == E_ROUND || e.kind == E_RING) {
        bool found = false;
        for (auto& g : rounds) if (std::fabs(g.first.x - e.p[0].x) < 1e-6 && std::fabs(g.first.y - e.p[0].y) < 1e-6) { g.second = std::max(g.second, e.w * F.h); found = true; }
        if (!found) rounds.push_back({e.p[0], e.w * F.h});
    }
    auto roundScale = [&](P2 c0) {
        double k = 1, R = 0; P2 cm = F(c0);
        for (auto& g : rounds) if (std::fabs(g.first.x - c0.x) < 1e-6 && std::fabs(g.first.y - c0.y) < 1e-6) R = g.second;
        for (auto& g : rounds) {
            if (std::fabs(g.first.x - c0.x) < 1e-6 && std::fabs(g.first.y - c0.y) < 1e-6) continue;
            const double d = len(F(g.first) - cm);
            if (R + g.second + 0.0015 > d) k = std::min(k, std::max(0.3, (d - 0.0015) / (R + g.second)));
        }
        return k;
    };
    for (auto& e : u.el) {
        std::vector<P2> p; for (auto& k : e.p) p.push_back(F(k));
        if (e.kind == E_BAR) {
            // corners rounded so the inner edge never folds; where a bar meets one drawn before it, it stops short of it
            // (two lit bars joining read as one under the lens, and their surfaces don't run through each other)
            const auto path = finer(roundCorners(p, 0.75 * e.w, e.closed), 0.004, e.closed);
            const int n = int(path.size());
            std::vector<char> ok(size_t(n), 1);
            for (int i = 0; i < n; ++i) {
                if (!inside(path[size_t(i)].x)) { ok[size_t(i)] = 0; continue; }
                const P2 d = e.closed ? path[size_t((i + 1) % n)] - path[size_t((i + n - 1) % n)] : path[size_t(std::min(n - 1, i + 1))] - path[size_t(std::max(0, i - 1))];
                const double l = std::max(1e-9, len(d)); const P2 nr{-d.y / l, d.x / l};
                const P2 a = path[size_t(i)] + nr * (0.5 * e.w + 0.0002), b = path[size_t(i)] - nr * (0.5 * e.w + 0.0002);
                for (auto& pb : bars) if (segToPath(a, b, pb.first) < 0.5 * pb.second + 0.0005) { ok[size_t(i)] = 0; break; }
            }
            {   // a light is never lost to this: a bar that would keep under a fifth of itself is drawn whole, unless a bar already drawn gives the same light
                int kept = 0, in = 0; for (int i = 0; i < n; ++i) { if (inside(path[size_t(i)].x)) ++in; if (ok[size_t(i)]) ++kept; }
                bool sameLight = false; for (int mm : barMat) sameLight = sameLight || mm == e.mat;
                if (in && kept * 5 < in && !sameLight) for (int i = 0; i < n; ++i) ok[size_t(i)] = inside(path[size_t(i)].x) ? 1 : 0;
            }
            bool all = true; for (char c : ok) all = all && c;
            if (e.closed && all) B.strip(path, e.w, e.mat, true);
            else {
                int s0 = 0; if (e.closed) { while (s0 < n && ok[size_t(s0)]) ++s0; if (s0 == n) s0 = 0; }     // a loop starts at a break
                std::vector<P2> run;
                for (int j = 0; j <= n; ++j) {
                    const int i = e.closed ? (s0 + j) % n : j;
                    if (j == n && !e.closed) break;
                    if (ok[size_t(i)] && j < n) run.push_back(path[size_t(i)]);
                    else { if (run.size() > 1) B.strip(run, e.w, e.mat); run.clear(); }
                }
                if (run.size() > 1) B.strip(run, e.w, e.mat);
            }
            bars.push_back({path, e.w}); barMat.push_back(e.mat);
        } else if (e.kind == E_PIPE) {
            if (e.closed && !cut) { B.pipe(p, e.w, e.mat, true); continue; }
            auto path = e.closed ? finer(p, 0.006, true) : finer(p, 0.006, false);
            if (e.closed && !path.empty()) path.push_back(path.front());
            std::vector<P2> run; const double m2 = 0.5 * e.w + 0.0015;
            auto in2 = [&](double x) { return !cut || (below ? x <= lim - edge - m2 : x >= lim + edge + m2); };
            for (auto& k : path) { if (in2(k.x)) run.push_back(k); else { if (run.size() > 1) B.pipe(run, e.w, e.mat, false); run.clear(); } }
            if (run.size() > 1) B.pipe(run, e.w, e.mat, false);
        } else if (e.kind == E_FIN) {
            if (p.size() < 2) continue;
            const double m2 = 0.5 * e.w + 0.0015;
            auto in2 = [&](double x) { return !cut || (below ? x <= lim - edge - m2 : x >= lim + edge + m2); };
            if (!in2(p[0].x) || !in2(p[1].x)) continue;
            B.fin(p[0], p[1], e.w, e.w2, e.mat);
        } else if (e.kind == E_BLOCK) {
            if (cut) for (auto& k : p) k.x = below ? std::min(k.x, lim - edge) : std::max(k.x, lim + edge);
            B.tile(p, 0.009, e.mat);
        } else {
            const double ks = roundScale(e.p[0]);
            double r = e.w * F.h * ks; const double r0 = e.kind == E_RING ? r - e.w2 * F.h * ks : 0;
            if (e.kind == E_ROUND)      // a lamp in the middle of a ring stops a millimetre inside the ring's inner edge
                for (auto& g : u.el) if (g.kind == E_RING && std::fabs(g.p[0].x - e.p[0].x) < 1e-6 && std::fabs(g.p[0].y - e.p[0].y) < 1e-6) {
                    const double gi = (g.w - g.w2) * F.h * ks; if (gi > r - 1e-9 && gi < r + 0.0012) r = std::max(0.002, gi - 0.0010); }
            const int n = std::max(12, std::min(int(40 / B.f), int(2 * PI * r / (0.0016 * B.f))));     // small LEDs need fewer sides
            if (cut) {      // a round element never lies across the gap: it moves to the side its centre is on
                if ((p[0].x <= gapMid) != below) continue;
                // a concentric set moves as one, by its outer radius, so a lamp stays in the middle of its ring
                double Rg = r; for (auto& g : rounds) if (std::fabs(g.first.x - e.p[0].x) < 1e-6 && std::fabs(g.first.y - e.p[0].y) < 1e-6) Rg = g.second * ks;
                if (Rg < 0.0065 && (below ? p[0].x > lim - edge - Rg : p[0].x < lim + edge + Rg)) continue;     // a small LED there is left out: moving it would land on its neighbour
                p[0].x = below ? std::min(p[0].x, lim - edge - Rg) : std::max(p[0].x, lim + edge + Rg);
            }
            const Chart c = B.c(); const size_t f0 = B.m.F.size(); const int nk = B.f < 2 ? 5 : 3;
            sheet(B.m, n, nk, [&](int i, int k) { const double t = double(k) / (nk - 1), q = e.kind == E_RING ? mix(r0, r, t) : std::max(1e-4, r * t), a = 2 * PI * i / n, d = 2 * t - 1;
                return c(p[0].x + q * std::cos(a), p[0].y + q * std::sin(a), e.kind == E_RING ? 0.0022 + 0.0043 * std::sqrt(std::max(0.0, 1 - d * d)) : 0.0020 + 0.0045 * (1 - t * t)); }, [&](int, int) { return e.mat; }, true, false);
            B.orient(f0);
        }
    }
}

// The skin's coordinates stretch a great deal where the tail wraps round onto the side: a few millimetres there can be
// ten centimetres on the car. Edges longer than lmax on the car are halved on the skin (each triangle splits along the
// edges that are long, its neighbours along the same midpoints, so no crack opens) until none is left.
void refineOnSkin(Builder& b, double lmax) {
    auto& m = b.m; const Skin& S = b.S;
    for (int pass = 0; pass < 7; ++pass) {
        std::vector<std::array<double, 3>> cc(m.P.size()); std::vector<char> known(m.P.size(), 0);
        for (size_t i = 0; i < m.P.size(); ++i) { auto it = S.rec.find(Skin::key(m.P[i])); if (it != S.rec.end()) { cc[i] = it->second; known[i] = 1; } }
        std::map<std::pair<int, int>, int> mid;
        auto split = [&](int a, int c) -> int {
            if (!known[size_t(a)] || !known[size_t(c)] || len(m.P[size_t(a)] - m.P[size_t(c)]) <= lmax) return -1;
            const std::pair<int, int> k{std::min(a, c), std::max(a, c)};
            auto it = mid.find(k); if (it != mid.end()) return it->second;
            const auto& A = cc[size_t(a)]; const auto& C = cc[size_t(c)];
            const int v = m.v(S.point(0.5 * (A[0] + C[0]), 0.5 * (A[1] + C[1]), 0.5 * (A[2] + C[2])));
            mid[k] = v; return v;
        };
        // decide the splits first, so that both triangles on an edge see the same midpoint
        for (auto& f : m.F) for (int e = 0; e < 3; ++e) split(f[size_t(e)], f[size_t((e + 1) % 3)]);
        if (mid.empty()) return;
        std::vector<std::array<int, 3>> F; std::vector<int> M; F.reserve(m.F.size() * 2); M.reserve(m.F.size() * 2);
        auto put = [&](int a, int c, int d, int mt) { F.push_back({a, c, d}); M.push_back(mt); };
        for (size_t t = 0; t < m.F.size(); ++t) {
            const auto f = m.F[t]; const int mt = m.M[t]; int s3[3];
            for (int e = 0; e < 3; ++e) { auto it = mid.find({std::min(f[size_t(e)], f[size_t((e + 1) % 3)]), std::max(f[size_t(e)], f[size_t((e + 1) % 3)])}); s3[e] = it == mid.end() ? -1 : it->second; }
            const int ns = (s3[0] >= 0) + (s3[1] >= 0) + (s3[2] >= 0);
            if (!ns) { put(f[0], f[1], f[2], mt); continue; }
            int r = 0; while (s3[r] < 0 || (ns == 2 && s3[(r + 2) % 3] >= 0)) r = (r + 1) % 3;     // s3[r] split; for two, s3[r+1] is the other
            const int v0 = f[size_t(r)], v1 = f[size_t((r + 1) % 3)], v2 = f[size_t((r + 2) % 3)], m0 = s3[r], m1 = s3[(r + 1) % 3], m2 = s3[(r + 2) % 3];
            if (ns == 1) { put(v0, m0, v2, mt); put(m0, v1, v2, mt); }
            else if (ns == 2) { put(m0, v1, m1, mt); put(v0, m0, m1, mt); put(v0, m1, v2, mt); }
            else { put(v0, m0, m2, mt); put(m0, v1, m1, mt); put(m2, m1, v2, mt); put(m0, m1, m2, mt); }
        }
        m.F.swap(F); m.M.swap(M);
    }
}

Part toPart(Builder& b, const char* name, int kind, int matBase, const int* remap = nullptr) {
    auto& m=b.m;
    refineOnSkin(b, 0.015 * b.f);
    m.shade(42);
    for (auto& [i,n]:b.smooth) m.N[size_t(i)]=n;
    Part p; p.name = name; p.kind = kind; p.verts.resize(m.P.size());
    for (size_t i = 0; i < m.P.size(); ++i) { Vertex& v = p.verts[i]; v = Vertex{}; v.pos[0] = float(m.P[i].x); v.pos[1] = float(m.P[i].y); v.pos[2] = float(m.P[i].z); v.nrm[0] = float(m.N[i].x); v.nrm[1] = float(m.N[i].y); v.nrm[2] = float(m.N[i].z); }
    if (remap) for (auto& mm : m.M) if (mm >= 0 && mm < T_COUNT) mm = remap[mm];
    for (int k = 0; k < T_COUNT; ++k) {
        const uint32_t first = uint32_t(p.indices.size());
        for (size_t i = 0; i < m.F.size(); ++i) if (m.M[i] == k) for (int c : m.F[i]) p.indices.push_back(uint32_t(c));
        if (p.indices.size() > first) p.submeshes.push_back({matBase + k, first, uint32_t(p.indices.size()) - first});
    }
    return p;
}

}  // namespace

int tailLampCount() { return int(lamps().size()); }
const char* tailLampTrimName(int i) { static const char* n[] = {"Tasarımın", "Parlak siyah", "Krom", "Tabanca metali", "Karbon", "Gövde rengi"}; return i >= 0 && i < 6 ? n[i] : "?"; }
const char* tailLampLensName(int i) { static const char* n[] = {"Tasarımın", "Kırmızı", "Füme kırmızı", "Füme", "Şeffaf"}; return i >= 0 && i < 5 ? n[i] : "?"; }
const char* tailLampName(int i) {
    if (auto g = lampFor(i)) return g->label.c_str();
    return i >= 0 && i < tailLampCount() ? lamps()[size_t(i)].name : "";
}
int tailLampGenFirst() { return GEN0; }
int tailLampGenStyles() { return GEN_STYLES; }
int tailLampGenPerStyle() { return GEN_PER; }
const char* tailLampGenStyleName(int s) { return s >= 0 && s < GEN_STYLES ? kGenStyle[s] : ""; }
int tailLampGenKind(int style, int variant) { return GEN0 + std::max(0, std::min(GEN_STYLES - 1, style)) * GEN_PER + std::max(0, std::min(GEN_PER - 1, variant)); }
bool tailLampIsGenerated(int kind) { return kind >= GEN0; }

std::vector<Material> tailLampMaterials() {
    std::vector<Material> M(T_COUNT);
    auto mk = [&](int i, const char* n, float r, float g, float b, float metal, float rough, float cc, float op, uint32_t fl) {
        Material& m = M[size_t(i)]; m = Material{}; m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = b; m.metallic = metal; m.roughness = rough; m.clearcoat = cc; m.clearcoatRoughness = 0.03f; m.opacity = op; m.flags = fl; m.role = R_NONE;
    };
    auto glow = [&](int i, float r, float g, float b) { Material& m = M[size_t(i)]; m.flags |= MF_EMISSIVE; m.emissive[0] = r; m.emissive[1] = g; m.emissive[2] = b; m.emissiveStrength = 1; };
    mk(T_RED, "Tail_Lens_Red", 0.42f, 0.006f, 0.005f, 0, 0.03f, 1, 0.40f, MF_TRANSPARENT);
    mk(T_CLEAR, "Tail_Lens_Clear", 0.10f, 0.10f, 0.10f, 0, 0.03f, 1, 0.20f, MF_TRANSPARENT);
    mk(T_SMOKE, "Tail_Lens_Smoke", 0.05f, 0.004f, 0.004f, 0, 0.03f, 1, 0.55f, MF_TRANSPARENT);
    mk(T_FRAME, "Tail_Frame", 0.012f, 0.012f, 0.013f, 0, 0.22f, 0.8f, 1, 0);
    mk(T_TRAY, "Tail_Tray", 0.050f, 0.012f, 0.012f, 0.3f, 0.30f, 0, 1, 0);
    mk(T_CHROME, "Tail_Chrome", 0.72f, 0.72f, 0.74f, 1, 0.12f, 0, 1, 0);
    mk(T_LIGHT, "Tail_Light", 0.62f, 0.016f, 0.011f, 0.25f, 0.20f, 0.6f, 1, MF_LIGHT_TAIL); glow(T_LIGHT, 1.0f, 0.020f, 0.010f);
    mk(T_BRAKE, "Tail_Brake", 0.46f, 0.010f, 0.008f, 0.30f, 0.20f, 0.6f, 1, MF_LIGHT_BRAKE | MF_LIGHT_TAIL); glow(T_BRAKE, 1.0f, 0.015f, 0.008f);
    mk(T_REFLECT, "Tail_Reflector", 0.50f, 0.010f, 0.009f, 0.45f, 0.18f, 1, 1, 0);
    mk(T_AMBER, "Tail_Turn", 0.80f, 0.26f, 0.010f, 0.2f, 0.20f, 0.8f, 1, MF_LIGHT_INDICATOR); glow(T_AMBER, 1.0f, 0.42f, 0.04f);
    mk(T_WHITE, "Tail_Reverse", 0.74f, 0.74f, 0.76f, 0.5f, 0.16f, 0.8f, 1, MF_LIGHT_REVERSE); glow(T_WHITE, 1.0f, 0.97f, 0.92f);
    // finishes a lamp can be given (the looks below): smoked lenses, gloss black, gun metal, carbon, body colour, dark chrome
    mk(T_RED_DARK, "Tail_Lens_Red_Smoked", 0.16f, 0.004f, 0.004f, 0, 0.03f, 1, 0.52f, MF_TRANSPARENT);
    mk(T_SMOKE_DARK, "Tail_Lens_Smoke_Dark", 0.012f, 0.010f, 0.010f, 0, 0.03f, 1, 0.66f, MF_TRANSPARENT);
    mk(T_GLOSS, "Tail_Gloss_Black", 0.010f, 0.010f, 0.011f, 0, 0.10f, 1, 1, 0);
    mk(T_GUNMETAL, "Tail_Gunmetal", 0.20f, 0.21f, 0.22f, 0.85f, 0.26f, 0.4f, 1, 0);
    mk(T_CARBON, "Tail_Carbon", 0.030f, 0.031f, 0.034f, 0.25f, 0.30f, 1, 1, 0);
    mk(T_BODY, "Tail_Body_Colour", 0.3f, 0.3f, 0.3f, 0.5f, 0.3f, 1, 1, MF_PAINT); M[T_BODY].role = R_PAINT;
    mk(T_CHROME_DARK, "Tail_Chrome_Dark", 0.34f, 0.35f, 0.37f, 1, 0.10f, 0, 1, 0);
    mk(T_RED_CHROME, "Tail_Red_Chrome", 0.30f, 0.008f, 0.007f, 0.80f, 0.24f, 0, 1, 0);
    for (int k : {0, 1}) {
        const float e = k ? 0.11f : 0.36f, b = k ? 0.62f : 0.80f;
        mk(T_LIGHT_MID + k, k ? "Tail_Light_Soft" : "Tail_Light_Mid", 0.62f * b, 0.016f * b, 0.011f * b, 0.25f, 0.20f, 0.6f, 1, MF_LIGHT_TAIL); glow(T_LIGHT_MID + k, e, 0.018f * e, 0.009f * e);
        mk(T_BRAKE_MID + k, k ? "Tail_Brake_Soft" : "Tail_Brake_Mid", 0.46f * b, 0.010f * b, 0.008f * b, 0.30f, 0.20f, 0.6f, 1, MF_LIGHT_BRAKE | MF_LIGHT_TAIL); glow(T_BRAKE_MID + k, e, 0.014f * e, 0.007f * e);
    }
    return M;
}

// The finish of a lamp: what its frame, tray and inner chrome are and what tint its lenses have. 0 keeps the design's own;
// a generated lamp picks one from its kind, so random cars differ in finish as well as in form.
int tailLookFor(int kind) {
    if (kind < GEN0) return 0;
    const uint32_t h = (uint32_t(kind) * 2654435761u) ^ 0x9e3779b9u;
    const int style = (kind - GEN0) / GEN_PER;
    // per family: which trims and lenses suit it (trim 1..5, lens 1..4), and how often it keeps its own
    static const int trims[GEN_STYLES][3] = {{1, 4, 3}, {4, 1, 3}, {1, 3, 5}, {2, 2, 3}, {2, 3, 1}, {1, 4, 3}, {1, 3, 2}, {1, 4, 3}};
    static const int lenses[GEN_STYLES][3] = {{2, 3, 1}, {2, 3, 2}, {1, 2, 4}, {1, 1, 4}, {1, 4, 2}, {2, 3, 3}, {1, 4, 2}, {2, 3, 1}};
    int trim = (h & 3) == 0 ? 0 : trims[style][(h >> 2) % 3];
    int lens = ((h >> 5) & 3) == 0 ? 0 : lenses[style][(h >> 7) % 3];
    return trim | (lens << 4);
}
// trim: 1 gloss black, 2 chrome, 3 gun metal, 4 carbon, 5 body colour; lens: 1 red, 2 smoked red, 3 smoke, 4 clear
void tailRemap(int trim, int lens, int remap[T_COUNT]) {
    for (int k = 0; k < T_COUNT; ++k) remap[k] = k;
    switch (trim) {
    case 1: remap[T_FRAME] = T_GLOSS; remap[T_TRAY] = T_GLOSS; remap[T_CHROME] = T_CHROME_DARK; break;
    case 2: remap[T_FRAME] = T_CHROME; remap[T_TRAY] = T_CHROME; break;
    case 3: remap[T_FRAME] = T_GUNMETAL; remap[T_TRAY] = T_GUNMETAL; remap[T_CHROME] = T_CHROME_DARK; break;
    case 4: remap[T_FRAME] = T_CARBON; remap[T_TRAY] = T_GLOSS; remap[T_CHROME] = T_CHROME_DARK; break;
    case 5: remap[T_FRAME] = T_BODY; remap[T_TRAY] = T_GLOSS; break;
    default: break;
    }
    switch (lens) {
    case 1: remap[T_SMOKE] = T_RED; break;
    case 2: remap[T_RED] = T_RED_DARK; remap[T_CLEAR] = T_SMOKE; break;
    case 3: remap[T_RED] = T_SMOKE_DARK; remap[T_CLEAR] = T_SMOKE_DARK; remap[T_SMOKE] = T_SMOKE_DARK; break;
    case 4: remap[T_RED] = T_CLEAR; remap[T_SMOKE] = T_CLEAR; break;
    default: break;
    }
}

static std::atomic<int> g_tailSeamCut{0}, g_tailSeamMoved{0};
void tailSeamStats(int& cut, int& moved) { cut = g_tailSeamCut; moved = g_tailSeamMoved; }
std::vector<Part> buildTailLamps(int kind, const TailLampFit& fit, const TailDesign* own) {
    std::vector<Part> out;
    if (!fit.tail || fit.tail->np < 3 || fit.tail->nt < 2) return out;
    if (own) kind = 0;
    const std::shared_ptr<const Lamp> made = lampFor(kind);
    const Lamp& L = own ? *own : made ? *made : lamps()[size_t(std::max(0, std::min(tailLampCount() - 1, kind)))];
    static const double fine[4] = {1.0, 1.6, 2.4, 3.6}; const double f = fine[std::max(0, std::min(3, fit.lod))];
    Skin S(*fit.tail, 0.66, fit.yLow);
    const double half = S.x.back(), yTop = S.vAt(0.25, 0.955), room = yTop - (fit.yLow + 0.020);
    if (room < 0.020) return out;
    Frame F; F.h = std::min(L.h * (1 + 0.30 * fit.size), 0.98 * room);
    const double yc = fit.yLow + 0.020 + 0.5 * F.h + std::min(1.0, std::max(0.0, L.at + 0.45 * fit.y)) * (room - F.h);
    F.y0 = yc - 0.5 * F.h;
    if (L.y > 0) F.y0 = std::max(fit.yLow + 0.012, std::min(yTop - F.h, L.y + 0.1 * fit.y - 0.5 * F.h));
    const double front = S.arcOfX(0.925 * half), last = S.a.back() - 0.030;
    F.a1 = mix(front, last, L.wrap);
    F.a0 = S.arcOfX(L.in * half);
    { const double mid = F.a1 - 0.5 * (F.a1 - F.a0), w = (F.a1 - F.a0) * (1 + 0.22 * fit.size); F.a1 = std::min(last, mid + 0.5 * w); F.a0 = std::max(0.05, F.a1 - w); }
    if (fit.x < 0) { F.a0 += 0.09 * fit.x; F.a1 += 0.09 * fit.x; F.a0 = std::max(0.05, F.a0); }
    else { const double d = std::min(0.09 * fit.x, last - F.a1); F.a0 += d; F.a1 += d; }
    bool round = true; for (auto& u : L.u) round &= u.round;
    double lim = fit.gateX > 0 ? S.arcOfX(fit.gateX) : 0;
    const bool tall = L.tall && lim > 0 && !fit.bed;      // the upright lamp stands beside the tailgate
    if (tall && last - lim > 0.075) { F.a0 = lim + (own ? 0.016 : 0.012); F.a1 = std::min(last, F.a0 + 0.152); }
    if (fit.bed && lim > 0) { F.a0 = lim + 0.012; F.a1 = std::max(F.a0 + 0.055, std::min(last, F.a0 + 0.105)); F.h = std::min(0.98 * room, std::max(F.h, 0.24)); F.y0 = yTop - F.h; }
    // A pickup has only a narrow fixed strip beside its drop gate. Round
    // units must fit horizontally too, otherwise the skin lookup clamps their tips.
    if (fit.bed && round) {
        F.h = std::min(F.h, (F.a1-F.a0)/(L.roundW > 0 ? L.roundW : L.u.size()>1 ? 2.02 : 1.0));
        F.y0 = yTop-F.h;
    }
    if (round) {      // circles keep their shape: the pair takes the width it needs
        const double need = (L.roundW > 0 ? L.roundW : L.u.size() > 1 ? 2.02 : 1.0) * F.h, m1 = std::max(F.a1 - need, 0.05); F.a0 = m1; F.a1 = m1 + need;
        if (lim > 0 && !fit.bed && F.a1 > lim - 0.012 && F.a0 < lim) { const double d = F.a1 - (lim - 0.012); F.a0 -= d; F.a1 -= d; }      // never cut a round lamp in half
    }
    // The lid's shut line never runs through a chamber: it falls in the gap between two chambers, or past the lamp's
    // end. Real lamps split between wing and lid do so where their housings part. The lamp moves sideways the least
    // it must; where nothing within reach keeps a chamber whole, it stays as it was.
    // A drawn lamp keeps its two ends and lays the gap between two of its chambers on the shut line: one part on the
    // wing, one on the lid, as they are made.
    if (own && lim > 0 && !fit.bed && !tall && !round && L.u.size() > 1 && last - lim > 0.055) {
        const double clear = 0.0068 + 0.0045 + 0.001; double best = 1e9;
        std::vector<std::pair<double, double>> e; for (auto& u : L.u) { double lo = 1e9, hi = -1e9; for (auto& q : u.o) { lo = std::min(lo, q.x); hi = std::max(hi, q.x); } e.push_back({lo, hi}); }
        F.a1 = std::max(F.a1, std::min(last, lim + clear + 0.045)); F.a0 = std::max(0.05, std::min(F.a0, lim - clear - 0.060));
        const double want = (lim - F.a0) / (F.a1 - F.a0);
        for (auto& a : e) {      // a gap: every chamber ends before it or begins after it
            double g0 = a.second, g1 = 1e9; bool ok = g0 < 0.98; for (auto& b : e) if (b.second > g0 + 1e-6) g1 = std::min(g1, b.first);
            ok = ok && g1 > g0 + 1e-4 && g1 < 1e8;
            if (ok && std::fabs(0.5 * (g0 + g1) - want) < best) { best = std::fabs(0.5 * (g0 + g1) - want); F.g0 = g0; F.g1 = g1; F.m0 = lim - clear; F.m1 = lim + clear; }
        }
    }
    if (lim > 0 && !fit.bed && !tall && !round && F.g1 <= F.g0) {
        std::vector<std::pair<double, double>> ext;      // each chamber's sideways reach on the skin
        for (auto& u : L.u) { double lo = 1e9, hi = -1e9; for (auto& q : unitOutline(u, F, f)) { lo = std::min(lo, q.x); hi = std::max(hi, q.x); } ext.push_back({lo, hi}); }
        const double clear = 0.0068 + 0.0045 + 0.002;      // the gap each half keeps, its wall, and a little air
        auto through = [&](double d) { for (auto& e : ext) if (lim > e.first + d - clear && lim < e.second + d + clear) return true; return false; };
        if (through(0)) {
            ++g_tailSeamCut;
            double best = 1e9;
            for (int k = 1; k <= 90; ++k) for (int sg : {1, -1}) {
                const double d = sg * 0.002 * k;
                if (F.a0 + d < 0.05 || F.a1 + d > last) continue;
                if (!through(d) && std::fabs(d) < std::fabs(best)) best = d;
            }
            if (best < 1e8) { F.a0 += best; F.a1 += best; ++g_tailSeamMoved; }
            else {      // one chamber too wide to clear: the whole lamp goes onto the wing, or onto the lid, a little narrower if it must
                const double w = F.a1 - F.a0, out = last - (lim + clear), in = (lim - clear) - 0.05;
                auto onto = [&](bool wing, double ww) {
                    if (wing) { F.a0 = lim + clear; F.a1 = F.a0 + ww; } else { F.a1 = lim - clear; F.a0 = F.a1 - ww; }
                    for (auto& e : ext) { e.first = 0; e.second = 0; }      // spent
                    ++g_tailSeamMoved;
                };
                if (out >= 0.80 * w) onto(true, std::min(w, out));
                else if (in >= 0.80 * w) onto(false, std::min(w, in));
                else if (std::max(out, in) >= 0.62 * w) onto(out >= in, std::max(out, in));
            }
        }
    }
    {   // the lamp stays under where the skin turns to face up, in every column it covers (after
        // every other placement rule: a pickup's posts used to go straight up to the top)
        double vt = 1e9; for (int k = 0; k <= 16; ++k) vt = std::min(vt, S.vTop(S.phiOf(mix(F.a0, F.a1, k / 16.0)), fit.yLow + 0.060));
        const double top = vt - 0.006, bot = fit.yLow + 0.020;
        if (F.y0 + F.h > top) { F.y0 = std::max(bot, top - F.h); F.h = std::min(F.h, std::max(0.04, top - F.y0)); }
    }
    const bool split = lim > 0 && !fit.bed && F.a0 < lim - 0.02 && F.a1 > lim + 0.02, inner = lim > 0 && !fit.bed && F.a1 <= lim + 0.02;
    const double gap = 0.0068;      // as in putUnit
    // The guide is symmetric. Build and smooth one half and reflect the finished
    // part, preserving the separate hinges on the moving and fixed halves.
    int remap[T_COUNT];
    {   const int own = tailLookFor(kind);
        tailRemap(fit.trim > 0 ? fit.trim : L.trim > 0 ? L.trim : own & 15, fit.lens > 0 ? fit.lens : L.lensLook > 0 ? L.lensLook : own >> 4, remap); }
    auto pair=[&](Builder& b,const char* name,int host) {
        if (b.m.F.empty()) return;
        out.push_back(toPart(b,name,host,fit.matBase,remap));
        Part other=out.back();
        other.name.back()='R';
        for (auto& v:other.verts) { v.pos[0]=-v.pos[0]; v.nrm[0]=-v.nrm[0]; }
        for (size_t k=0;k<other.indices.size();k+=3) std::swap(other.indices[k+1],other.indices[k+2]);
        out.push_back(std::move(other));
    };
    Builder fixed{S,f,{},{}}, moving{S,f,{},{}};
    if (split) {
        for (size_t i=0;i<L.u.size();++i) {
            const double r=frameReach(L,i,F,f);
            putUnit(fixed,L.u[i],F,lim+gap,false,true,r);
            putUnit(moving,L.u[i],F,lim-gap,true,true,r);
        }
    } else for(size_t i=0;i<L.u.size();++i) putUnit(inner?moving:fixed,L.u[i],F,0,false,false,frameReach(L,i,F,f));
    pair(fixed,"Taillamp_L",PK_STATIC);
    pair(moving,"Taillamp_Gate_L",PK_TRUNK);
    if (L.across && !fit.bed) {
        const double y0=F.y0+0.36*F.h, y1=F.y0+0.78*F.h, a1=F.a0-0.0102;     // the two frames (4.8 mm each) keep apart
        Builder bar{S,f,{},{}};
        bar.housing({{0.0052,y0},{a1,y0},{a1,y1},{0.0052,y1}},T_RED,T_TRAY,false);     // its frame stops short of the other half's
        bar.strip({{0.0092,F.y0+0.62*F.h},{a1-0.004,F.y0+0.62*F.h}},0.0075,T_LIGHT);
        pair(bar,"Taillamp_Bar_L",lim>0 ? PK_TRUNK : PK_STATIC);
    }
    return out;
}

}  // namespace vg
