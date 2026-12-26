// vk_script.h - lettering with round bowls for dials and badges: every sign is a few strokes (lines and arcs) in a box of height 1.
// Printed (a flat ribbon) or raised (a bevelled bar that catches the light).
#pragma once
#include "vk_cabin_mesh.h"
#include <string>

namespace vg::script {
using namespace gen::cab;
struct Stroke { std::vector<P2> p; bool closed = false; };
struct Sign { std::vector<Stroke> s; double w = 0; };
inline std::vector<P2> arc(double cx, double cy, double rx, double ry, double from, double to, int n = 18) { std::vector<P2> o; for (int i = 0; i <= n; ++i) { const double a = (from + (to - from) * i / n) * PI / 180; o.push_back({cx + rx * std::cos(a), cy + ry * std::sin(a)}); } return o; }
inline Stroke ring(double cx, double cy, double rx, double ry, int n = 34) { Stroke k; k.closed = true; for (int i = 0; i < n; ++i) { const double a = 2 * PI * i / n; k.p.push_back({cx + rx * std::cos(a), cy + ry * std::sin(a)}); } return k; }
inline Sign sign(char g) {
    auto L = [](std::vector<P2> p) { return Stroke{std::move(p), false}; };
    auto join = [](std::vector<P2> a, const std::vector<P2>& b) { a.insert(a.end(), b.begin(), b.end()); return Stroke{std::move(a), false}; };
    switch (g) {
    case '0': return {{ring(.28, .5, .27, .5)}, .56};
    case '1': return {{L({{.02, .76}, {.22, 1}, {.22, 0}})}, .30};
    case '2': return {{join(arc(.27, .73, .26, .27, 168, -38), {{.02, 0}, {.56, 0}})}, .56};
    case '3': return {{join(arc(.26, .745, .23, .255, 150, -90), arc(.26, .245, .27, .245, 90, -152))}, .54};
    case '4': return {{L({{.42, 0}, {.42, 1}, {0, .29}, {.58, .29}})}, .58};
    case '5': return {{join({{.50, 1}, {.10, 1}, {.055, .54}}, arc(.26, .315, .28, .315, 128, -148))}, .55};
    case '6': return {{ring(.27, .31, .26, .31), L({{.017, .36}, {.045, .52}, {.13, .72}, {.25, .88}, {.40, 1}})}, .54};
    case '7': return {{L({{0, 1}, {.53, 1}, {.36, .62}, {.23, .28}, {.17, 0}})}, .53};
    case '8': return {{ring(.27, .755, .215, .245), ring(.27, .255, .265, .255)}, .54};
    case '9': return {{ring(.27, .69, .26, .31), L({{.523, .64}, {.495, .48}, {.41, .28}, {.29, .12}, {.14, 0}})}, .54};
    case 'A': return {{L({{0, 0}, {.36, 1}, {.72, 0}}), L({{.118, .33}, {.602, .33}})}, .72};
    case 'E': return {{L({{.50, 1}, {0, 1}, {0, 0}, {.50, 0}}), L({{0, .52}, {.43, .52}})}, .50};
    case 'H': return {{L({{0, 0}, {0, 1}}), L({{.62, 0}, {.62, 1}}), L({{0, .52}, {.62, .52}})}, .62};
    case 'I': return {{L({{0, 0}, {0, 1}})}, 0};
    case 'K': return {{L({{0, 0}, {0, 1}}), L({{.56, 1}, {0, .40}}), L({{.20, .61}, {.60, 0}})}, .60};
    case 'L': return {{L({{0, 1}, {0, 0}, {.47, 0}})}, .47};
    case 'M': return {{L({{0, 0}, {.06, 1}, {.40, .22}, {.74, 1}, {.80, 0}})}, .80};
    case 'N': return {{L({{0, 0}, {0, 1}, {.62, 0}, {.62, 1}})}, .62};
    case 'O': return {{ring(.46, .5, .46, .515, 40)}, .92};
    case 'R': { auto p = arc(.25, .745, .27, .255, 90, -90, 14); p.insert(p.begin(), {{0, 0}, {0, 1}}); p.push_back({0, .49}); return {{Stroke{p, false}, L({{.24, .49}, {.56, 0}})}, .56}; }
    case 'S': return {{join(arc(.25, .75, .23, .25, 38, 270, 16), arc(.25, .25, .25, .25, 90, -142, 16))}, .50};
    case 'T': return {{L({{0, 1}, {.64, 1}}), L({{.32, 1}, {.32, 0}})}, .64};
    case 'U': { auto p = arc(.31, .32, .31, .32, 180, 360, 16); p.insert(p.begin(), {0, 1}); p.push_back({.62, 1}); return {{Stroke{p, false}}, .62}; }
    case 'V': return {{L({{0, 1}, {.36, 0}, {.72, 1}})}, .72};
    case 'B': { auto p = arc(.24, .755, .22, .245, 90, -90, 12); p.insert(p.begin(), {{0, .51}, {0, 1}}); p.push_back({0, .51}); auto q = arc(.26, .255, .25, .255, 90, -90, 12); q.insert(q.begin(), {0, .51}); q.push_back({0, 0}); q.push_back({0, .51}); return {{Stroke{p, false}, Stroke{q, false}}, .51}; }
    case 'C': return {{L(arc(.44, .5, .44, .515, 48, 312, 26))}, .76};
    case 'D': { auto p = arc(.26, .5, .40, .5, 90, -90, 20); p.insert(p.begin(), {{0, 0}, {0, 1}}); p.push_back({0, 0}); return {{Stroke{p, false}}, .66}; }
    case 'F': return {{L({{.48, 1}, {0, 1}, {0, 0}}), L({{0, .52}, {.42, .52}})}, .48};
    case 'G': { auto p = arc(.44, .5, .44, .515, 48, 330, 26); p.push_back({.84, .44}); p.push_back({.50, .44}); return {{Stroke{p, false}}, .84}; }
    case 'J': { auto p = arc(.20, .26, .22, .26, 200, 360, 12); p.push_back({.42, 1}); return {{Stroke{p, false}}, .42}; }
    case 'P': { auto p = arc(.25, .73, .27, .27, 90, -90, 14); p.insert(p.begin(), {{0, 0}, {0, 1}}); p.push_back({0, .46}); return {{Stroke{p, false}}, .52}; }
    case 'Q': return {{ring(.46, .5, .46, .515, 40), L({{.56, .26}, {.90, -.06}})}, .92};
    case 'W': return {{L({{0, 1}, {.24, 0}, {.50, .86}, {.76, 0}, {1.0, 1}})}, 1.0};
    case 'X': return {{L({{0, 0}, {.60, 1}}), L({{0, 1}, {.60, 0}})}, .60};
    case 'Y': return {{L({{0, 1}, {.33, .47}, {.66, 1}}), L({{.33, .47}, {.33, 0}})}, .66};
    case 'Z': return {{L({{.02, 1}, {.58, 1}, {0, 0}, {.60, 0}})}, .60};
    case '-': return {{L({{.02, .47}, {.36, .47}})}, .38};
    case '+': return {{L({{.02, .47}, {.44, .47}}), L({{.23, .68}, {.23, .26}})}, .46};
    case '.': return {{L({{0, 0}, {0, .07}})}, .04};
    case ':': return {{L({{.02, .20}, {.02, .30}}), L({{.02, .66}, {.02, .76}})}, .05};
    case '%': return {{ring(.15, .78, .14, .19, 18), ring(.63, .22, .14, .19, 18), L({{.10, 0}, {.68, 1}})}, .78};
    case '<': return {{L({{.34, .82}, {.02, .5}, {.34, .18}})}, .36};
    case '>': return {{L({{.02, .82}, {.34, .5}, {.02, .18}})}, .36};
    case '/': return {{L({{0, -.06}, {.36, 1.06}})}, .36};
    default: return {{}, .34};
    }
}
inline double width(const std::string& s, double wide) { double w = 0; for (size_t i = 0; i < s.size(); ++i) w += sign(s[i]).w + (i + 1 < s.size() ? wide : 0); return w; }
// raised bar along a line: foot on the chart, shoulders, a flat top; ends closed
inline void bar(Msh& m, const Chart& c, const Stroke& k, double w, double h, int mat) {
    const int n = int(k.p.size()), b = int(m.P.size()); const size_t f0 = m.F.size(); static const double q[6] = {.5, .5, .30, -.30, -.5, -.5}, z[6] = {-.25, .62, 1, 1, .62, -.25};
    for (int i = 0; i < n; ++i) {
        const P2 a = k.p[size_t(k.closed ? (i + n - 1) % n : std::max(0, i - 1))], e = k.p[size_t(k.closed ? (i + 1) % n : std::min(n - 1, i + 1))], o = k.p[size_t(i)]; P2 u = o - a, v = e - o; double lu = len(u), lv = len(v); if (lu < 1e-12) { u = v; lu = lv; } if (lv < 1e-12) { v = u; lv = lu; }
        u = u * (1 / std::max(1e-12, lu)); v = v * (1 / std::max(1e-12, lv)); P2 s{-(u.y + v.y), u.x + v.x}; s = s * (w / std::max(.25, .5 * (s.x * s.x + s.y * s.y))); for (int j = 0; j < 6; ++j) m.v(c(o.x + s.x * q[j], o.y + s.y * q[j], h * z[j]));
    }
    for (int i = 0; i < (k.closed ? n : n - 1); ++i) { const int e = (i + 1) % n; for (int j = 0; j < 5; ++j) m.quad(b + 6 * i + j, b + 6 * i + j + 1, b + 6 * e + j + 1, b + 6 * e + j, mat); }
    if (!k.closed) for (int e = 0; e < 2; ++e) { const int r = b + (e ? 6 * (n - 1) : 0); for (int j = 1; j + 1 < 6; ++j) { if (e) m.tri(r, r + j, r + j + 1, mat); else m.tri(r, r + j + 1, r + j, mat); } }
    const V up = c(0, 0, 1) - c(0, 0, 0); double t = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])]; t += dot(up, cross(m.P[size_t(m.F[i][1])] - a, m.P[size_t(m.F[i][2])] - a)); } if (t < 0) m.flip(f0);
}
// a word centred at (x, y); size = height of a letter, weight = stroke width and wide = room between letters, both as parts of the height
inline void write(Msh& m, const Chart& c, const std::string& s, double x, double y, double size, double h, int mat, double weight = .09, double wide = .26, bool raised = false) {
    double at = x - .5 * size * width(s, wide);
    for (char g : s) { const Sign k = sign(g); for (Stroke t : k.s) { for (auto& p : t.p) p = {at + p.x * size, y + (p.y - .5) * size}; if (raised) bar(m, c, t, weight * size, h, mat); else line(m, c, t.p, weight * size, h, mat, t.closed); } at += (k.w + wide) * size; }
}
}  // namespace vg::script
