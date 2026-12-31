// vk_hand_wagon.cpp - what belongs to a tailgate and the room behind it: warm wires in the glass, a wiper at the back, a load space to look at.
//
//   isitma [net=kabin] n=13 y=1.02/1.22 x=.50/.46 [mal=Rezistans] [en=.0009] [parca=Trunk_Glass]        warm wires printed on the inside of the back glass with the bus bar at each end; x: half width below / above;  anten=2: the two topmost feed the radio, set apart
//   arkasilecek pim=x/y uc=x0/y0/x1/y1 [net=kabin] [mal=Plastic_Black_Satin]                             wiper of the back glass: pin on the glass, arm, blade from uc to uc, all lying along the pane
//   amortisor r=.0085 [parca=Trunk_Strut] : x y z x y z | ...                                          gas strut between body and lid, shown on both sides
#include "vk_hand.h"
#include <algorithm>
#include <cmath>

namespace vg::hand {
void warmWires(Car& c, const Item& it) {
    if (c.lod > 1) return; const int n = std::max(2, int(it.num("n", 13))), own = int(it.num("anten", 0)); const double y0 = it.num("y", 1.0), y1 = it.num("y", 1.2, 1), x0 = it.num("x", .5), x1 = it.num("x", x0, 1), w = it.num("en", .0009); Item q = it; if (!q.has("net")) q.key["net"] = "kabin"; q.key["bak"] = "arka"; const int mat = c.m(it, "mal", "Rezistans"); Msh m;
    // a flat ribbon a hair inside the pane, seen from both sides
    const auto run = [&](const std::vector<P2>& l, double wide) { std::vector<V> P, N; for (auto& p : l) { Spot s; if (!spot(c, q, {std::max(.0002, p.x), p.y}, s)) return; P.push_back(s.o - s.n * .0026); N.push_back(s.n); } if (P.size() < 2) return; const int b = int(m.P.size()); const size_t f0 = m.F.size(); for (size_t i = 0; i < P.size(); ++i) { const V T = unit(P[std::min(P.size() - 1, i + 1)] - P[i ? i - 1 : 0]), o = unit(cross(N[i], T)); m.v(P[i] - o * (.5 * wide)); m.v(P[i] + o * (.5 * wide)); } for (size_t i = 0; i + 1 < P.size(); ++i) { const int k = b + int(2 * i); m.quad(k, k + 1, k + 3, k + 2, mat); } m.towards(f0, N[0]); backed(m, f0); };
    const int K = c.lod ? 8 : 18; for (int i = 0; i < n; ++i) { const double t = double(i) / (n - 1) + (own && i >= n - own ? .06 : 0), y = mix(y0, y1, t), X = mix(x0, x1, t); std::vector<P2> l; for (int k = 0; k <= K; ++k) l.push_back({X * k / K, y}); run(l, w); }
    { std::vector<P2> l; const double top = own ? double(n - own - 1) / (n - 1) : 1; for (int k = 0; k <= 8; ++k) { const double t = top * k / 8; l.push_back({mix(x0, x1, t), mix(y0, y1, t)}); } run(l, .007); }
    const std::string part = it.str("parca", "Trunk_Glass"); merged(c, part, m, 40, kindOf(part), RG_GREENHOUSE);
}
void rearWiper(Car& c, const Item& it) {
    if (c.lod > 2) return; Item q = it; if (!q.has("net")) q.key["net"] = "kabin"; q.key["bak"] = "arka"; const int mat = c.m(it, "mal", "Plastic_Black_Satin"), rub = c.mat("Wiper_Rubber"), steel = c.mat("Exhaust_Steel"); Msh m; Spot p; const auto at = [&](double x, double y, double lift, V* n = nullptr) { Spot s; V N{0, 0, -1}, o{x, y, 0}; if (spot(c, q, {x, y}, s)) { o = s.o; N = s.n; } if (n) *n = N; return o + N * lift; };
    const double px = it.num("pim", 0), py = it.num("pim", 1.0, 1), a0 = it.num("uc", -.4), b0 = it.num("uc", 1.0, 1), a1 = it.num("uc", .0, 2), b1 = it.num("uc", 1.0, 3); if (!spot(c, q, {std::fabs(px) < .0002 ? .0002 : px, py}, p)) { c.fail(it, "pim camın dışında"); return; }
    turned(m, p.ch, {{.024, -.004}, {.024, .004}, {.020, .012}, {.016, .016}, {.0155, .026}, {.012, .030}, {0, .031}}, c.seg(36, 10), {mat}, false);      // boss with its cap
    const double mx = .5 * (a0 + a1), my = .5 * (b0 + b1); std::vector<V> arm; const int K = c.lod ? 6 : 14; V n1; for (int i = 0; i <= K; ++i) { const double t = double(i) / K; arm.push_back(at(mix(px, mx, t), mix(py, my, t), mix(.024, .019, ramp(.1, .6, t)))); } at(mx, my, 0, &n1);
    sweep(m, arm, p.n, rrect(.010, .017, .0035, 3), [K](int i) { return mix(1.0, .55, double(i) / K); }, mat);
    std::vector<V> back, lip; const int N = c.lod ? 10 : 24; for (int i = 0; i <= N; ++i) { const double t = double(i) / N, x = mix(a0, a1, t), y = mix(b0, b1, t); back.push_back(at(x, y, .0095 + .0035 * std::sin(PI * t))); lip.push_back(at(x, y, .0040)); } sweep(m, back, n1, rrect(.0045, .008, .0018, 2), [N](int i) { const double t = 2.0 * i / N - 1; return 1 - .45 * t * t; }, mat); sweep(m, lip, n1, rrect(.0075, .0022, .0006, 1), [](int) { return 1.0; }, rub);
    { const Chart k = facing(at(mx, my, .017), n1); turned(m, shifted(k, 0, 0, 0), {{.006, -.004}, {.006, .003}, {.004, .0045}, {0, .0045}}, 12, {steel}, false); }
    const std::string part = it.str("parca", "Trunk_Wiper"); put(c.part(part, kindOf(part)), m, 40, false, RG_GREENHOUSE);
}
void gasStrut(Car& c, const Item& it) {
    if (c.lod > 2) return; const double r = it.num("r", .0085); const int black = c.mat("Plastic_Black_Gloss"), rod = c.mat("Exhaust_Steel"), cup = c.mat("Plastic_Black_Satin"); Msh m; const int s = c.seg(20, 8);
    for (auto& p : it.pt) { if (p.size() < 6) { c.fail(it, "iki uç gerekir: x y z x y z"); continue; } const V a{p[0], p[1], p[2]}, b{p[3], p[4], p[5]}, d = unit(b - a); const double L = len(b - a); const Chart q = facing(a, d); turned(m, q, {{0, .006}, {.0055, .006}, {.0060, .018}, {r, .022}, {r, L * .60}, {r * .80, L * .60 + .004}, {r * .42, L * .60 + .004}, {r * .42, L - .018}, {.0058, L - .016}, {.0058, L - .004}, {0, L - .004}}, s, {cup, cup, cup, black, black, black, rod, cup, cup, cup}, true); for (const V& e : {a, b}) { const Chart k = facing(e - V{.004, 0, 0}, V{1, 0, 0}); turned(m, k, {{.009, 0}, {.009, .006}, {.006, .010}, {0, .012}}, s, {cup}, false); } }
    const std::string part = it.str("parca", "Trunk_Strut"); if (c.lod < 3) both(c, part, m, 40, kindOf(part), RG_TAIL);
}
}  // namespace vg::hand
