// vk_hand_cut.cpp - the skin of a hand drawn car: surfaces, the lines they are cut along, panels, gaps, welds and doors
//
//   teker dingil=1.42/-1.42 r=.34/.35 en=.245/.275 jant=.24/.24 iz=.80/.80      axles (z), tyre radius and width, rim radius, half track
//   kaput_otur ic=.012 alt=.004 boy=.30                    the hull runs this far in and below under the bonnet's rim; the bonnet is laid flush over `boy` metres
//   kaynak [mal=Paint_Body] [kapak=PART cizgi=bagaj/bagaj_t] : z r | z r ... how wide the pillar melts into the wing at z (0: a gap or a window foot);  kapak: a lid whose shut line (on kabin / on tekne) crosses the weld;  duzgun: it crosses in one even curve with rolled edges, and `sandik oluk=` closes the mouth;  bindir: the strip's rims go on under the sheets beside it
//   kesim NAME net=tekne bak=yan tur=aralik [kapali] [yumusak] [pay=m] : a b [corner] | ...
//       bak  yan (z y), on / arka (x y), ust / alt (x z), uzay (x y z)      the view the points are drawn in
//            satir hat=FEATURE [pay=m [ince]] [z=from/to]         along a feature of the net; ince: `pay` is walked in half millimetres, for a line that starts in a sharp turn
//            kemer dingil=on|arka r=.40 [yukari=1] [kare=2]      wheel arch
//            disari=.55                                    only on skin at least this far from the middle of the car: a wing that stands clear of the bonnet has two skins one behind the other in the side view (also for `sac`)
//            kaput, taban                                  rim of the bonnet; foot of the upper body (with its weld)
//            camdibi [pay=m]                               where the screen comes out of the bonnet. On kabin: the foot of the glass, `pay` below the bonnet's skin.
//                                                          On kaput: the bonnet's rear edge, `pay` in front of the glass (behind it when negative)
//            es cizgi=NAME                                 another net's line laid over
//       bas=NAME son=NAME   begins / ends at another line drawn before
//       tur  aralik (shut line) kemer (arch) dudak (open lip) cam (pane) siki (close joint) agiz (rim of an opening) yok (only cut)
//   sac PART net=tekne bak=yan mal=Paint_Body [kenar=MATERIAL] [kabart=m] [cam=frit m] [yan|orta] : a b | ...      the fields holding these points
//       bak=camdibi (no points)             the strip the screen comes out of: the cowl, laid lower with kabart=-.014
//       dal=NAME [pay=m] [kalk=silecek]     the sheet dives under the net that line NAME is on, `pay` below it, and is back in its own place at the line `kalk` (a cowl from under the bonnet's rear edge to the foot of the screen)
//   kapi_kabuk [ic=.74] [pay=.03] [tam] [uc=MAT]                    how far in the door's shell and the jamb run: to x = ic, at least `pay` inside the shut line's innermost point;  tam: a door drawn as several sheets has one shell round them all;  uc: the cut ends of the door cards are closed back to the shell;  kart=NET: the net of the door's card, behind which the shell and the jamb end
//   mente PART pivot=x/y/z eksen=x/y/z aci=rad             hinge, where the plain rule does not suit
#include "vk_hand.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>

namespace vg::hand {
void Car::fail(const Item& it, const std::string& w) { bad = true; if (err && err->size() < 2000) *err += "satır " + std::to_string(it.line) + " (" + it.kind + " " + it.name + "): " + w + "\n"; }
const Item* Car::first(const std::string& k) const { for (auto& i : D.item) if (i.kind == k) return &i; return nullptr; }
std::vector<const Item*> Car::all(const std::string& k) const { std::vector<const Item*> o; for (auto& i : D.item) if (i.kind == k) o.push_back(&i); return o; }
const Curve* Car::line(const std::string& n) const { for (auto& c : cut) if (c.name == n) return &c; return nullptr; }
std::vector<V> Car::space(const Curve& c) const { std::vector<V> o; const Net& n = net.at(c.net); for (auto& q : c.uv) o.push_back(n.at(q.x, q.y)); return o; }
int Car::row1(const std::string& s, const std::string& f) const { auto d = D.sheet.find(s); auto r = row.find(s); if (d == D.sheet.end() || r == row.end()) return -1; for (size_t i = 0; i < d->second.f.size(); ++i) if (d->second.f[i].name == f) return r->second[i]; return -1; }
int Car::m(const Item& it, const char* k, const char* def) { const std::string n = it.str(k, def); auto f = mats.find(n); if (f != mats.end()) return f->second; fail(it, "malzeme yok: " + n); return 0; }
const Net& Car::skinOf(const std::string& name) {
    auto f = net.find(name); if (f != net.end()) return f->second; const size_t p = name.find('+'); static const Net none; if (p == std::string::npos) return none; f = net.find(name.substr(0, p)); if (f == net.end()) return none;
    // the same surface further out: control points moved until the nodes stand on the offset
    Net n = f->second; const double d = std::strtod(name.c_str() + p + 1, nullptr) * .001; std::vector<V> want; for (int i = 0; i < n.nu; ++i) for (int j = 0; j < n.nv; ++j) want.push_back(n.at(i, j) + n.normal(i, j) * d);
    for (int it = 0; it < 10; ++it) { std::vector<V> e; for (int i = 0; i < n.nu; ++i) for (int j = 0; j < n.nv; ++j) e.push_back(want[size_t(i * n.nv + j)] - n.at(i, j)); for (size_t k = 0; k < e.size(); ++k) n.P[k] = n.P[k] + e[k]; }
    return net[name] = n;
}
V sight(const std::string& v) { return v == "on" ? V{0, 0, 1} : v == "arka" ? V{0, 0, -1} : v == "ust" ? V{0, 1, 0} : v == "alt" ? V{0, -1, 0} : v == "ic" ? V{-1, 0, 0} : V{1, 0, 0}; }
static P2 viewOf(const std::string& v, V p) { return v == "on" || v == "arka" ? P2{p.x, p.y} : v == "ust" || v == "alt" ? P2{p.x, p.z} : P2{p.z, p.y}; }
int kindOf(const std::string& p) { return p.rfind("Door_", 0) == 0 || p.rfind("Mirror", 0) == 0 ? PK_DOOR : p.rfind("Hood", 0) == 0 ? PK_HOOD : p.rfind("Trunk", 0) == 0 || p.rfind("Tailgate", 0) == 0 || p.rfind("Engine_Cover", 0) == 0 || p == "Badge_Lid" ? PK_TRUNK : PK_STATIC; }
float regionOf(const std::string& p) { return p.rfind("Bumper_Cover_F", 0) == 0 || p == "Grille" ? RG_NOSE : p.rfind("Hood", 0) == 0 ? RG_HOOD : p.rfind("Fender", 0) == 0 ? RG_FENDER_F : p.rfind("Quarter", 0) == 0 ? RG_FENDER_R : p.rfind("Bumper_Cover_R", 0) == 0 || p.rfind("Tailgate", 0) == 0 || p.rfind("Trunk", 0) == 0 ? RG_TAIL : p.rfind("Headlamp", 0) == 0 ? RG_HEADLAMPS : p.rfind("Taillamp", 0) == 0 ? RG_TAILLAMPS : p == "Interior" ? RG_INTERIOR : RG_SIDES; }

// ------------------------------------------------------------------ laying drawn lines on a net
namespace {
V dirOf(const Net& n, P2 q, P2 d) { V a, b; n.at(q.x, q.y, &a, &b); return a * d.x + b * d.y; }
// both ends run on a little, so lines that should meet do cross; an end on the middle of the car goes exactly there
void reach(const Net& n, P2v& l, double by, const bool* off = nullptr) {
    if (l.size() < 2) return;
    for (int e = 0; e < 2; ++e) {
        P2 a = e ? l.back() : l.front(), b = e ? l[l.size() - 2] : l[1]; const V p = n.at(a.x, a.y); const double U = n.nu - 1, W = n.nv - 1;
        if (std::fabs(p.x) < .003) { P2 q = a; if (n.u0 == MIRROR && a.x < .3 * U) q.x = 0; else if (n.u1 == MIRROR && a.x > .7 * U) q.x = U; else if (n.v0 == MIRROR && a.y < .3 * W) q.y = 0; else if (n.v1 == MIRROR && a.y > .7 * W) q.y = W; (e ? l.back() : l.front()) = q; continue; }
        if (by <= 0) continue; if (off && off[e] && l.size() > 4) b = e ? l[l.size() - 4] : l[3]; const P2 d = a - b; const double L = len(dirOf(n, a, d)), run = off && off[e] ? .35 : by; if (L < 1e-9) continue; P2 q = a + d * (run / L); if (off && off[e]) { double t = 1; if (q.x < 0) t = std::min(t, a.x / (a.x - q.x)); if (q.x > U) t = std::min(t, (U - a.x) / (q.x - a.x)); if (q.y < 0) t = std::min(t, a.y / (a.y - q.y)); if (q.y > W) t = std::min(t, (W - a.y) / (q.y - a.y)); q = a + (q - a) * t; } q = {std::min(U, std::max(0.0, q.x)), std::min(W, std::max(0.0, q.y))}; if (e) l.push_back(q); else l.insert(l.begin(), q);
    }
}
P2v evenly(const P2v& l, double st) { P2v o; for (size_t i = 0; i + 1 < l.size(); ++i) { const int n = std::max(1, int(std::ceil(len(l[i + 1] - l[i]) / st))); for (int k = 0; k < n; ++k) o.push_back(mix(l[i], l[i + 1], double(k) / n)); } o.push_back(l.back()); return o; }
P2v shiftBy(const Net& n, const P2v& o, const std::vector<double>& d, double pace = .006) {
    P2v r; const size_t k = o.size(); std::vector<V> S; for (auto& q : o) S.push_back(n.at(q.x, q.y));
    for (size_t i = 0; i < k; ++i) { V a, b; n.at(o[i].x, o[i].y, &a, &b); const V N = n.normal(o[i].x, o[i].y) * (n.flip ? -1 : 1), T = unit(S[std::min(k - 1, i + 2)] - S[i > 1 ? i - 2 : 0]), D = cross(N, T); 
        // walk in small steps: the way is long where a pillar melts into the wing
        P2 q = o[i]; const int st = std::max(1, int(std::fabs(d[i]) / pace)); for (int s = 0; s < st; ++s) { V u, v; n.at(q.x, q.y, &u, &v); const V M = n.normal(q.x, q.y); V w = D - M * dot(D, M); w = unit(w) * (d[i] / st); const double E = dot(u, u), F = dot(u, v), G = dot(v, v), p = dot(u, w), g = dot(v, w), Q = std::max(1e-18, E * G - F * F); q.x = std::min(double(n.nu - 1), std::max(0.0, q.x + (p * G - g * F) / Q)); q.y = std::min(double(n.nv - 1), std::max(0.0, q.y + (g * E - p * F) / Q)); }
        r.push_back(q); }
    return r;
}
}  // namespace
P2v drawn(const Car& c, const Net& n, const Item& it, const std::string& view, double step, bool* off) {
    P2v flat; size_t firstOk = 0, lastOk = 0; std::vector<V> sp; (void)c; const bool closed = it.has("kapali"), soft = it.has("yumusak");
    if (view == "uzay") {
        std::vector<V> k; for (auto& p : it.pt) k.push_back({p[0], p.size() > 1 ? p[1] : 0, p.size() > 2 ? p[2] : 0}); if (k.size() < 2) return {};
        if (it.has("otur")) { const P2v f = n.drape(k); if (f.size() == k.size()) for (size_t i = 0; i < k.size(); ++i) k[i] = n.at(f[i].x, f[i].y); }      // the places themselves are set down on the skin first
        if (soft) { Line l; l.build(k, it.has("ayna0"), it.has("ayna1")); const int N = std::max(4, int(l.end() / step)); for (int i = 0; i <= N; ++i) sp.push_back(l.at(l.end() * i / N)); } else for (size_t i = 0; i + 1 < k.size() + (closed ? 1 : 0); ++i) { const V a = k[i], b = k[(i + 1) % k.size()]; const int N = std::max(1, int(len(b - a) / step)); for (int q = 0; q < N; ++q) sp.push_back(a + (b - a) * (double(q) / N)); if (i + 2 == k.size() + (closed ? 1 : 0) && !closed) sp.push_back(b); }
        return n.drape(sp);
    }
    if (it.pt.size() < (closed ? 3u : 1u)) return {};
    if (it.pt.size() == 1) flat = {{it.pt[0][0], it.pt[0][1]}};
    else if (soft) { std::vector<V> k; for (auto& p : it.pt) k.push_back({p[0], p[1], 0}); if (closed) { std::vector<V> r; const size_t K = k.size(); for (size_t i = 0; i < K + 7; ++i) r.push_back(k[(i + K - 3) % K]); Line l; l.build(r, false, false); const double a = l.t[3], b = l.t[3 + K]; const int N = std::max(12, int((b - a) / step)); for (int i = 0; i < N; ++i) { const V p = l.at(mix(a, b, double(i) / N)); flat.push_back({p.x, p.y}); } } else { Line l; l.build(k, it.has("ayna0"), it.has("ayna1")); const int N = std::max(4, int(l.end() / step)); for (int i = 0; i <= N; ++i) { const V p = l.at(l.end() * i / N); flat.push_back({p.x, p.y}); } } }
    else { std::vector<P3> k; for (auto& p : it.pt) k.push_back({p[0], p[1], p.size() > 2 ? p[2] : 0}); fillet(k.data(), int(k.size()), 6, closed, flat); { P2v u; for (auto& p : flat) if (u.empty() || len(p - u.back()) > 1e-6) u.push_back(p); flat = u; } if (closed) { flat.push_back(flat.front()); flat = evenly(flat, step); flat.pop_back(); } else flat = evenly(flat, step); }
    const V d = sight(view); const int w = std::fabs(d.x) > .5 ? 0 : std::fabs(d.z) > .5 ? 1 : 2; P2v o; P2 g{0, 0}; bool have = false; const double far = it.num("disari", 0);
    for (size_t i = 0; i < flat.size(); ++i) {      // points beside the surface are left out
        const P2 p = flat[i]; P2 q = g; const auto out = [&](P2 s) { return far <= 0 || std::fabs(n.at(s.x, s.y).x) >= far; }; bool ok = have && n.find(w, p, q.x, q.y) && dot(n.normal(q.x, q.y), d) > -.05 && out(q);
        if (!ok) {      // the nodes that lie nearest in this view and face the viewer, one after the other, until one leads to the point
            for (const double face : {.25, .05}) { if (ok) break; std::vector<std::pair<double, P2>> near; for (int i = 0; i < n.nu; ++i) for (int j = 0; j < n.nv; ++j) { if (dot(n.normal(i, j), d) <= face || !out({double(i), double(j)})) continue; const P2 e = viewOf(view, n.at(i, j)) - p; near.push_back({std::hypot(e.x, e.y), {double(i), double(j)}}); }
            const size_t N = std::min<size_t>(24, near.size()); std::partial_sort(near.begin(), near.begin() + long(N), near.end(), [](const auto& a, const auto& b) { return a.first < b.first; }); double left = 1e9; P2 keep = q;
            for (size_t k = 0; k < N && !ok; ++k) { q = near[k].second; const bool hit = n.find(w, p, q.x, q.y); if (!out(q)) continue; if (hit && dot(n.normal(q.x, q.y), d) > -.05) { ok = true; break; } const P2 e = viewOf(view, n.at(q.x, q.y)) - p; if (dot(n.normal(q.x, q.y), d) > -.05 && std::hypot(e.x, e.y) < left) { left = std::hypot(e.x, e.y); keep = q; } if (near[k].first > 3 * near[0].first + .02) break; }
            if (!ok) q = keep; } }
        const P2 e = viewOf(view, n.at(q.x, q.y)) - p; if (ok || std::hypot(e.x, e.y) < .0012) { if (!have) firstOk = i; lastOk = i; o.push_back(q); g = q; have = true; }
    }
    if (off) { off[0] = have && firstOk > 0; off[1] = have && lastOk + 1 < flat.size(); }
    return o;
}

// ------------------------------------------------------------------ surfaces
namespace {
void outwards(Net& n, V mid) { double s = 0; for (int i = 1; i < 6; ++i) for (int j = 1; j < 6; ++j) { const double u = (n.nu - 1) * i / 6.0, v = (n.nv - 1) * j / 6.0; const V p = n.at(u, v); s += dot(n.normal(u, v), unit(p - V{0, mid.y, std::min(std::max(p.z, -1.2), 1.2)})); } if (s < 0) n.flip = !n.flip; }
// foot of the upper body: the line where its height over the hull is nothing
bool footLine(Car& c) {
    const Net &C = c.net["kabin"], &T = c.net["tekne"]; const double du = .5, dv = .25; const int NU = int((C.nu - 1) / du) + 1, NV = int((C.nv - 1) / dv) + 1; std::vector<double> f(size_t(NU * NV), 1e9); std::vector<P2> at(f.size());
    auto side = [&](P2 q, P2& g) { const V p = C.at(q.x, q.y); T.nearest(p, g.x, g.y); return dot(p - T.at(g.x, g.y), T.normal(g.x, g.y)); };
    auto start = [&](V p) { double b = 1e9; P2 g{0, 0}; for (int i = 0; i < T.nu; ++i) for (int j = 0; j < T.nv; ++j) { const double d = len(T.at(i, j) - p); if (d < b) { b = d; g = {double(i), double(j)}; } } return g; };
    // near a lip the hull has two skins close together: every place starts from the node that is nearest to it, not from its neighbour's
    std::vector<std::pair<V, P2>> seat; for (int i = 0; i < T.nu; i += 2) for (int j = 0; j < T.nv; ++j) seat.push_back({T.at(i, j), {double(i), double(j)}});
    for (int i = 0; i < NU; ++i) { P2 g = start(C.at(i * du, 0)); for (int j = 0; j < NV; ++j) { const size_t k = size_t(i * NV + j); const V p = C.at(i * du, j * dv); f[k] = side({i * du, j * dv}, g); double was = len(p - T.at(g.x, g.y)), b = 1e9; P2 h = g; for (auto& q : seat) { const V d = q.first - p; const double e = dot(d, d); if (e < b) { b = e; h = q.second; } } if (std::sqrt(b) < was + .02) { const double w = side({i * du, j * dv}, h); if (len(p - T.at(h.x, h.y)) < was - .001) { f[k] = w; g = h; } } at[k] = g; if (g.y < .02) f[k] = 1e9; } }
    // crossings on the edges of the grid, linked cell by cell
    std::map<std::pair<size_t, size_t>, int> id; std::vector<P2> P, G; std::vector<std::vector<int>> next;
    auto cross1 = [&](int i, int j, int i2, int j2) -> int {
        size_t a = size_t(i * NV + j), b = size_t(i2 * NV + j2); if (f[a] > 1e8 || f[b] > 1e8 || (f[a] < 0) == (f[b] < 0)) return -1; auto key = std::make_pair(std::min(a, b), std::max(a, b)); auto it = id.find(key); if (it != id.end()) return it->second;
        P2 lo{i * du, j * dv}, hi{i2 * du, j2 * dv}; if (f[a] > 0) { std::swap(lo, hi); std::swap(a, b); } P2 g = at[a]; for (int k = 0; k < 26; ++k) { const P2 m = mix(lo, hi, .5); if (side(m, g) < 0) lo = m; else hi = m; } const P2 m = mix(lo, hi, .5); side(m, g); P.push_back(m); G.push_back(g); next.push_back({}); return id[key] = int(P.size()) - 1; };
    for (int i = 0; i + 1 < NU; ++i) for (int j = 0; j + 1 < NV; ++j) { int e[4] = {cross1(i, j, i + 1, j), cross1(i + 1, j, i + 1, j + 1), cross1(i, j + 1, i + 1, j + 1), cross1(i, j, i, j + 1)}; std::vector<int> h; for (int k : e) if (k >= 0) h.push_back(k); if (h.size() == 2) { next[size_t(h[0])].push_back(h[1]); next[size_t(h[1])].push_back(h[0]); } }
    std::vector<char> done(P.size(), 0); std::vector<int> best; double most = 0;
    for (int pass = 0; pass < 2; ++pass) for (size_t s = 0; s < P.size(); ++s) { if (done[s] || (!pass && next[s].size() != 1)) continue; std::vector<int> l{int(s)}; done[s] = 1; double L = 0; for (;;) { int n = -1; for (int k : next[size_t(l.back())]) if (!done[size_t(k)]) { n = k; break; } if (n < 0) break; L += len(C.at(P[size_t(n)].x, P[size_t(n)].y) - C.at(P[size_t(l.back())].x, P[size_t(l.back())].y)); done[size_t(n)] = 1; l.push_back(n); } if (L > most) { most = L; best = l; } }
    if (best.size() < 5 || most < .10) return false;      // short for an open car, whose upper body is only the frame of its screen
    if (C.at(P[size_t(best.front())].x, P[size_t(best.front())].y).z < C.at(P[size_t(best.back())].x, P[size_t(best.back())].y).z) std::reverse(best.begin(), best.end());
    // points that crowd together are thinned out
    for (int k : best) { const V p = C.at(P[size_t(k)].x, P[size_t(k)].y); if (!c.base.empty() && len(p - c.base.back()) < .004 && k != best.back()) continue; c.baseC.push_back(P[size_t(k)]); c.baseT.push_back(G[size_t(k)]); c.base.push_back(p); }
    return true;
}
}  // namespace
// the best even curve z = a + b x2 + c x4 + d x6 through points (x, z) in order from the middle of the car
std::array<double, 5> evenArc(const std::vector<P2>& e) {
    double A[4][5] = {}; const double X = std::max(.1, e.back().x); std::array<double, 5> g{}; g[4] = X;
    for (size_t i = 0; i < e.size(); ++i) { const double w = .5 * (e[std::min(e.size() - 1, i + 1)].x - e[i ? i - 1 : 0].x), t = e[i].x / X; const double f[4] = {1, t * t, t * t * t * t, t * t * t * t * t * t}; for (int a = 0; a < 4; ++a) { for (int b = 0; b < 4; ++b) A[a][b] += std::max(1e-5, w) * f[a] * f[b]; A[a][4] += std::max(1e-5, w) * f[a] * e[i].y; } }
    for (int a = 0; a < 4; ++a) { A[a][a] += 1e-9; for (int r = 0; r < 4; ++r) if (r != a) { const double q = A[r][a] / A[a][a]; for (int k = a; k < 5; ++k) A[r][k] -= q * A[a][k]; } } for (int a = 0; a < 4; ++a) g[size_t(a)] = A[a][4] / A[a][a]; return g;
}
double arcAt(const std::array<double, 5>& g, double x) { const double t = x / g[4], q = t * t; return g[0] + q * (g[1] + q * (g[2] + q * g[3])); }
namespace {
// Where the upper body comes out of the bonnet: along every feature line of the net, from the middle of the car outwards, the first place `deep` below the bonnet's skin.
// The line ends on the front end of the foot, where the pillar stands on the wing
P2v sillLine(const Car& c, double deep) {
    const Net &C = c.net.at("kabin"), &K = c.net.at("kaput"); P2v o; const bool mid1 = C.v1 == MIRROR; const double W = C.nv - 1, dv = .125; P2 g{0, 0}; bool have = false;
    const auto over = [&](P2 q, double& h) { const V p = C.at(q.x, q.y); P2 a = g; if (!have) { double b = 1e9; for (int i = 0; i < K.nu; ++i) for (int j = 0; j < K.nv; ++j) { const V k = K.at(i, j); const double d = std::hypot(k.x - p.x, k.z - p.z); if (d < b) { b = d; a = {double(i), double(j)}; } } }
        if (!K.find(2, {p.x, p.z}, a.x, a.y)) return false; g = a; have = true; h = p.y - (K.at(a.x, a.y).y - deep); return true; };
    for (double t = 0; t <= W + 1e-9; t += dv) { const double v = mid1 ? W - t : t; double was = 0; bool seen = false, hit = false; have = false;
        for (double u = 0; u <= C.nu - 1 + 1e-9; u += .25) { double h; if (!over({u, v}, h)) { have = false; if (seen) break; continue; }
            if (seen && was < 0 && h >= 0) { double a = u - .25, b = u; for (int k = 0; k < 30; ++k) { const double m = .5 * (a + b); double x; if (!over({m, v}, x)) break; (x < 0 ? a : b) = m; } o.push_back({.5 * (a + b), v}); hit = true; break; }
            was = h; seen = true; }
        if (!hit && !o.empty()) break; }
    // past the bonnet's rim the wing carries the pillar
    if (!c.base.empty()) { const V f = c.base.front(); while (o.size() > 3 && C.at(o.back().x, o.back().y).x > f.x - .012) o.pop_back(); o.push_back(c.baseC.front()); if (c.baseC.size() > 3) o.push_back(c.baseC[2]); }
    return o;
}
}  // namespace
bool surfaces(Car& c) {
    for (const char* k : {"tekne", "kaput", "kabin"}) if (!c.D.sheet.count(k)) { if (c.err) *c.err += std::string("çizimde ") + k + " yok\n"; return false; }
    if (auto* t = c.first("teker")) for (int i = 0; i < 2; ++i) { c.axle[i] = t->num("dingil", i ? -1.4 : 1.4, i); c.tyreR[i] = t->num("r", .34, i); c.tyreW[i] = t->num("en", .24, i); c.rimR[i] = t->num("jant", .24, i); c.track[i] = t->num("iz", .80, i); }
    const V mid{0, .5, 0};
    c.net["kaput"] = weave(c.D.sheet["kaput"], &c.row["kaput"]); Net& K = c.net["kaput"]; K.care = true; outwards(K, mid);
    Item rim; if (auto* r = c.first("kaput_kenar")) rim = *r; else { if (c.err) *c.err += "kaput_kenar yok\n"; return false; } rim.key["yumusak"] = "1"; rim.key["ayna0"] = "1";
    const Item* sit = c.first("kaput_otur"); Item none; const Item& S = sit ? *sit : none; const double in = S.num("ic", .012), low = S.num("alt", .004), span = S.num("boy", .30);
    { Item r2 = rim; std::vector<V> k; for (auto& p : r2.pt) k.push_back({p[0], p[1], 0}); Line l; l.build(k, true, false); Sheet& t = c.D.sheet["tekne"]; const double zEnd = S.num("son", rim.pt.back()[1]);
      for (auto& q : t.at) { V& p = q[0]; if (p.z < zEnd) continue; double best = 1e9, at = 0; for (int i = 0; i <= 400; ++i) { const V e = l.at(l.end() * i / 400); const double d = std::hypot(e.x - p.x, e.y - p.z); if (d < best) { best = d; at = l.end() * i / 400; } } if (best > .16) continue; const V e = l.at(at), a = l.at(std::max(0.0, at - .01)), b = l.at(std::min(l.end(), at + .01)); V d = unit(b - a); V o{d.y, -d.x, 0}; if (o.x * (0 - e.x) + o.y * (.6 - e.y) < 0) o = o * -1; if (std::fabs(p.x) < 1e-6) o = {0, -1, 0};
          double u = .5 * (K.nu - 1), v = .5 * (K.nv - 1); const P2 w{std::fabs(p.x) < 1e-6 ? 0 : e.x + o.x * in, e.y + o.y * in}; if (K.find(2, w, u, v)) { const V k2 = K.at(u, v); p = {k2.x, k2.y - low, k2.z}; } } }
    for (auto& s : c.D.sheet) if (s.first != "kaput" && c.D.sheet[s.first].at.size() > 1 && (s.first == "tekne" || s.first == "kabin")) { Net& n = c.net[s.first] = weave(s.second, &c.row[s.first]); n.care = true;
        // where a drawn rim comes back to the middle of the car it stays there: a curve that swings past it leaves a slot between the two sides
        for (int j : {0, n.nv - 1}) { const auto x = [&](int i) -> double& { return n.P[size_t(i * n.nv + j)].x; }; int last = -1; for (int i = 0; i < n.nu; ++i) if (x(i) < .004) { if (last >= 0) { double far = 0; for (int k = last; k < i; ++k) far = std::max(far, x(k)); if (far < .06) for (int k = last; k < i; ++k) x(k) = 0; } x(i) = 0; last = i; } } }
    outwards(c.net["tekne"], mid); outwards(c.net["kabin"], mid); const Net& T = c.net["tekne"];
    // yuzey_dis NAME [: x y z]: another sheet of the outside (load bed, roof box, spare wheel); it faces away from that point
    for (auto* i : c.all("yuzey_dis")) { c.outside.insert(i->name); Net& n = sheetOf(c, i->name); if (!n.nu) { c.fail(*i, "yüzey yok"); continue; } const V from = i->pt.empty() || i->pt[0].size() < 3 ? mid : V{i->pt[0][0], i->pt[0][1], i->pt[0][2]}; const double u = .5 * (n.nu - 1), v = .5 * (n.nv - 1); if (dot(n.normal(u, v), n.at(u, v) - from) < 0) n.flip = !n.flip; }
    // the bonnet's rim lies flush on the hull's skin
    { std::vector<V> l; for (auto& q : drawn(c, K, rim, "ust", .02)) l.push_back(K.at(q.x, q.y)); if (l.size() < 4) { c.fail(rim, "kaputun üstünde değil"); return false; } split(K); settle(K, T, l, span); K.flip = false; outwards(K, mid); }
    c.hoodUV = drawn(c, K, rim, "ust", .010); if (c.hoodUV.size() < 4) { c.fail(rim, "kaputun üstünde değil"); return false; } for (auto& q : c.hoodUV) c.hoodEdge.push_back(K.at(q.x, q.y));
    if (!footLine(c)) { if (c.err) *c.err += "kabin tekneye oturmuyor\n"; return false; }
    // the foot runs along the deck; where it stands upright the two skins meet a second time (the underside of a lip, a wall that dives in too late)
    for (size_t i = 0, j = 0; i < c.base.size(); ++i) { while (j < c.base.size() && len(c.base[j] - c.base[i]) < .012) ++j; if (j >= c.base.size()) break; const V d = c.base[j] - c.base[i]; if (std::fabs(d.y) < .75 * len(d)) continue; char t[160]; std::snprintf(t, sizeof t, "kabin gövdeyi iki kez kesiyor: x %.3f y %.3f z %.3f", c.base[i].x, c.base[i].y, c.base[i].z); Item none; none.kind = "kabin"; c.fail(none, t); break; }
    // weld: straight between the drawn places
    const Item* w = c.first("kaynak"); for (auto& p : c.base) { double r = 0; if (w) for (size_t i = 0; i + 1 < w->pt.size(); ++i) { const double z0 = w->pt[i][0], z1 = w->pt[i + 1][0]; if ((p.z - z0) * (p.z - z1) <= 0) r = mix(w->pt[i][1], w->pt[i + 1][1], ramp(0, 1, (p.z - z0) / (z1 - z0 + 1e-12))); } if (w && w->has("x") && p.x < w->num("x", 0)) r = 0; c.weld.push_back(r < .0035 ? 0 : r); } for (size_t i = 0; i < c.weld.size(); ++i) if ((!i || c.weld[i - 1] <= 0) && (i + 1 >= c.weld.size() || c.weld[i + 1] <= 0)) c.weld[i] = 0;
    if (std::getenv("HAND_DEBUG")) { std::fprintf(stderr, "foot of the upper body:"); for (size_t i = 0; i < c.base.size(); i += (std::getenv("HAND_FOOT") ? 1 : 12)) std::fprintf(stderr, " (%.3f %.3f %.3f)", c.base[i].x, c.base[i].y, c.base[i].z); std::fprintf(stderr, "\n"); double w2 = 0; for (size_t i = 0; i < c.hoodUV.size(); i += 6) { const V p = c.hoodEdge[i]; double u = 0, v = 0, b = 1e9; for (int a = 0; a < T.nu; ++a) for (int e = 0; e < T.nv; ++e) { const double d = len(T.at(a, e) - p); if (d < b) { b = d; u = a; v = e; } } T.nearest(p, u, v); const double d = dot(p - T.at(u, v), T.normal(u, v)); w2 = std::max(w2, std::fabs(d)); if (std::fabs(d) > .002) std::fprintf(stderr, "  bonnet off the hull %.1f mm at (%.3f %.3f %.3f)\n", 1000 * d, p.x, p.y, p.z); } std::fprintf(stderr, "  bonnet's rim off at most %.1f mm\n", 1000 * w2); }
    return true;
}

// ------------------------------------------------------------------ fields between lines
bool Face::holds(P2 p) const {
    auto in = [&](const P2v& l) { bool o = false; for (size_t i = 0, n = l.size(), j = n - 1; i < n; j = i++) if ((l[i].y > p.y) != (l[j].y > p.y) && p.x < (l[j].x - l[i].x) * (p.y - l[i].y) / (l[j].y - l[i].y) + l[i].x) o = !o; return o; };
    if (!in(ring)) return false; for (auto& h : inner) if (in(h)) return false; return true;
}
std::vector<Face> partition(const Net& n, const std::vector<Curve>& cut) {
    struct Seg { P2 a, b; int c; Edge e; std::vector<double> t; }; std::vector<Seg> S; const double U = n.nu - 1, W = n.nv - 1;
    for (size_t k = 0; k < cut.size(); ++k) { const auto& l = cut[k].uv; const size_t N = l.size(); for (size_t i = 0; i + (cut[k].closed ? 0 : 1) < N; ++i) { const P2 a = l[i], b = l[(i + 1) % N]; if (len(b - a) < 1e-9) continue; S.push_back({a, b, int(k), cut[k].seg.size() > i ? cut[k].seg[i] : cut[k].seg.empty() ? E_NONE : cut[k].seg.back(), {}}); } }
    for (int i = 0; i < n.nu - 1; ++i) { S.push_back({{double(i), 0}, {double(i + 1), 0}, -1, E_NONE, {}}); S.push_back({{double(i), W}, {double(i + 1), W}, -2, E_NONE, {}}); } for (int j = 0; j < n.nv - 1; ++j) { S.push_back({{0, double(j)}, {0, double(j + 1)}, -3, E_NONE, {}}); S.push_back({{U, double(j)}, {U, double(j + 1)}, -4, E_NONE, {}}); }
    // crossings, found through a coarse grid
    std::unordered_map<long, std::vector<int>> cell; for (size_t i = 0; i < S.size(); ++i) { const int x0 = int(std::floor(std::min(S[i].a.x, S[i].b.x) - 1e-6)), x1 = int(std::floor(std::max(S[i].a.x, S[i].b.x) + 1e-6)), y0 = int(std::floor(std::min(S[i].a.y, S[i].b.y) - 1e-6)), y1 = int(std::floor(std::max(S[i].a.y, S[i].b.y) + 1e-6)); for (int x = x0; x <= x1; ++x) for (int y = y0; y <= y1; ++y) cell[long(x + 10) * 4096 + y + 10].push_back(int(i)); }
    for (auto& kv : cell) for (size_t p = 0; p < kv.second.size(); ++p) for (size_t q = p + 1; q < kv.second.size(); ++q) {
        Seg &A = S[size_t(kv.second[p])], &B = S[size_t(kv.second[q])]; const P2 r = A.b - A.a, s = B.b - B.a, e = B.a - A.a; const double D = r.x * s.y - r.y * s.x; if (std::fabs(D) < 1e-14) continue; const double t = (e.x * s.y - e.y * s.x) / D, u = (e.x * r.y - e.y * r.x) / D, z = 1e-7; if (t < -z || t > 1 + z || u < -z || u > 1 + z) continue; A.t.push_back(clamp01(t)); B.t.push_back(clamp01(u)); }
    // Grid coordinates are measured in 2e-5 steps. The combined key needs
    // more than 32 bits even on Win64, where long is still 32 bits.
    P2v P;
    std::unordered_map<int64_t, std::vector<int>> hash;
    auto node = [&](P2 p) {
        constexpr double h = 2e-5;
        constexpr int64_t stride = 100000007;
        const int64_t x = std::llround(p.x / h), y = std::llround(p.y / h);
        const int64_t key = x * stride + y;
        for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) {
            const auto f = hash.find(key + i * stride + j);
            if (f != hash.end()) for (int k : f->second) if (len(P[size_t(k)] - p) < 1e-5) return k;
        }
        P.push_back(p);
        hash[key].push_back(int(P.size()) - 1);
        return int(P.size()) - 1;
    };
    struct E2 { int a, b, c; Edge e; bool dead; }; std::vector<E2> E; std::set<std::pair<int, int>> have;
    for (auto& s : S) { auto t = s.t; t.push_back(0); t.push_back(1); std::sort(t.begin(), t.end()); int last = -1; for (double k : t) { const int v = node(mix(s.a, s.b, k)); if (last >= 0 && v != last && have.insert({std::min(v, last), std::max(v, last)}).second) E.push_back({last, v, s.c, s.e, false}); last = v; } }
    std::vector<std::vector<int>> at(P.size()); for (size_t i = 0; i < E.size(); ++i) { at[size_t(E[i].a)].push_back(int(i)); at[size_t(E[i].b)].push_back(int(i)); }
    // loose ends go
    std::vector<int> deg(P.size()), todo; for (size_t i = 0; i < P.size(); ++i) { deg[i] = int(at[i].size()); if (deg[i] == 1) todo.push_back(int(i)); }
    while (!todo.empty()) { const int v = todo.back(); todo.pop_back(); if (deg[size_t(v)] != 1) continue; for (int k : at[size_t(v)]) if (!E[size_t(k)].dead) { E[size_t(k)].dead = true; const int o = E[size_t(k)].a == v ? E[size_t(k)].b : E[size_t(k)].a; --deg[size_t(v)]; if (--deg[size_t(o)] == 1) todo.push_back(o); break; } }
    for (size_t v = 0; v < P.size(); ++v) { auto& l = at[v]; l.erase(std::remove_if(l.begin(), l.end(), [&](int k) { return E[size_t(k)].dead; }), l.end()); auto ang = [&](int k) { const P2 o = P[size_t(E[size_t(k)].a == int(v) ? E[size_t(k)].b : E[size_t(k)].a)] - P[v]; return std::atan2(o.y, o.x); }; std::sort(l.begin(), l.end(), [&](int x, int y) { return ang(x) < ang(y); }); }
    // walk round every field with it on the left
    std::vector<char> used(2 * E.size(), 0); struct Loop { std::vector<int> v, e; double area; }; std::vector<Loop> L;
    for (size_t h = 0; h < used.size(); ++h) { if (used[h] || E[h / 2].dead) continue; Loop l; size_t k = h; while (!used[k]) { used[k] = 1; const E2& e = E[k / 2]; const int from = k % 2 ? e.b : e.a, to = k % 2 ? e.a : e.b; l.v.push_back(from); l.e.push_back(int(k / 2)); const auto& a = at[size_t(to)]; size_t i = size_t(std::find(a.begin(), a.end(), int(k / 2)) - a.begin()); const int nx = a[(i + a.size() - 1) % a.size()]; k = 2 * size_t(nx) + (E[size_t(nx)].a == to ? 0 : 1); } P2v q; for (int v : l.v) q.push_back(P[size_t(v)]); l.area = area(q); L.push_back(std::move(l)); }
    auto pieces = [&](const Loop& l, Face& f, bool outer) {
        const size_t N = l.v.size(); size_t s = 0; for (size_t i = 0; i < N; ++i) { const E2 &a = E[size_t(l.e[i])], &b = E[size_t(l.e[(i + N - 1) % N])]; if (a.c != b.c || a.e != b.e) { s = i; break; } }
        std::vector<Piece> o; for (size_t i = 0; i < N;) { const E2& a = E[size_t(l.e[(s + i) % N])]; Piece p; p.e = a.e; size_t j = i; while (j < N && E[size_t(l.e[(s + j) % N])].c == a.c && E[size_t(l.e[(s + j) % N])].e == a.e) p.l.push_back(P[size_t(l.v[(s + j++) % N])]); if (!(i == 0 && j == N)) p.l.push_back(P[size_t(l.v[(s + j) % N])]); else p.l.push_back(p.l.front()); o.push_back(std::move(p)); if (a.c >= 0) f.by.insert(cut[size_t(a.c)].name); else if ((a.c == -3 && n.u0 == MIRROR) || (a.c == -4 && n.u1 == MIRROR) || (a.c == -1 && n.v0 == MIRROR) || (a.c == -2 && n.v1 == MIRROR)) f.middle = true; i = j; }
        P2v r; for (int v : l.v) r.push_back(P[size_t(v)]); if (outer) { f.outline = std::move(o); f.ring = std::move(r); } else { f.holes.push_back(std::move(o)); f.inner.push_back(std::move(r)); } };
    std::vector<Face> F; std::vector<double> A; for (auto& l : L) if (l.area > 1e-6) { F.emplace_back(); pieces(l, F.back(), true); A.push_back(l.area); }
    for (auto& l : L) if (l.area < -1e-6) { const P2 p = P[size_t(l.v[0])]; int in = -1; for (size_t i = 0; i < F.size(); ++i) { if (std::fabs(A[i] + l.area) < 1e-9 * A[i]) continue; Face bare; bare.ring = F[i].ring; bool own = false; for (auto& q : F[i].ring) if (len(q - p) < 1e-9) { own = true; break; } if (!own && bare.holds(p) && (in < 0 || A[i] < A[size_t(in)])) in = int(i); } if (in >= 0) pieces(l, F[size_t(in)], false); }
    return F;
}

// fields side by side as one outline: the edges they share go, what is left is walked round
P2v joined(const std::vector<P2v>& rings) {
    P2v P; std::vector<std::pair<int, int>> E; const auto node = [&](P2 p) { for (size_t i = 0; i < P.size(); ++i) if (len(P[i] - p) < 1e-5) return int(i); P.push_back(p); return int(P.size()) - 1; };
    for (P2v q : rings) { if (area(q) < 0) std::reverse(q.begin(), q.end()); std::vector<int> n; for (auto& p : q) n.push_back(node(p)); for (size_t i = 0; i < n.size(); ++i) { const int u = n[i], v = n[(i + 1) % n.size()]; if (u == v) continue; const auto back = std::find(E.begin(), E.end(), std::make_pair(v, u)); if (back != E.end()) E.erase(back); else E.push_back({u, v}); } }
    P2v best; double most = 0; while (!E.empty()) { P2v l; auto e = E.back(); E.pop_back(); const int start = e.first; l.push_back(P[size_t(e.first)]); int at = e.second; while (at != start) { l.push_back(P[size_t(at)]); size_t k = 0; while (k < E.size() && E[k].first != at) ++k; if (k == E.size()) break; at = E[k].second; E.erase(E.begin() + long(k)); } if (std::fabs(area(l)) > most) { most = std::fabs(area(l)); best = l; } } return best.size() > 2 ? best : rings.front();
}
// ------------------------------------------------------------------ a sheet that goes under its neighbour
// The cowl of a real car starts under the rear edge of the bonnet and climbs from there to the foot of the screen
static void dive(Car& c, const Item& it, Panel& g) {
    const Curve* k = c.line(it.str("dal")); if (!k) { c.fail(it, "dalacağı çizgi yok: " + it.str("dal")); return; } const Net& K = c.net[k->net]; std::vector<V> rim; for (auto& q : k->uv) rim.push_back(K.at(q.x, q.y)); std::sort(rim.begin(), rim.end(), [](const V& a, const V& b) { return a.x < b.x; });
    const Curve* top = c.line(it.str("kalk", "silecek")); if (!top) { c.fail(it, "kalkacağı çizgi yok"); return; } P2v foot; for (auto& q : top->uv) { const V p = c.net[top->net.substr(0, top->net.find('+'))].at(q.x, q.y); foot.push_back({std::fabs(p.x), p.z}); }
    const double pay = it.num("pay", .012), X = rim.back().x - .004; double u = k->uv[0].x, v = k->uv[0].y;
    const auto sink = [&](V& p) { const double x = std::min(std::fabs(p.x), X); size_t i = 1; while (i + 1 < rim.size() && rim[i].x < x) ++i; const double end = mix(rim[i - 1].z, rim[i].z, std::min(1.0, std::max(0.0, (x - rim[i - 1].x) / std::max(1e-6, rim[i].x - rim[i - 1].x))));
        double far = 1e9; const P2 at{std::fabs(p.x), p.z}; for (size_t m = 0; m + 1 < foot.size(); ++m) { const P2 a = foot[m], d = foot[m + 1] - a; const double t = std::min(1.0, std::max(0.0, ((at.x - a.x) * d.x + (at.y - a.y) * d.y) / std::max(1e-12, d.x * d.x + d.y * d.y))); far = std::min(far, std::hypot(a.x + d.x * t - at.x, a.y + d.y * t - at.y)); }
        double a = u, b = v; if (!K.find(2, {x, std::max(p.z, end - .20)}, a, b)) { a = k->uv[0].x; b = k->uv[0].y; if (!K.find(2, {x, std::max(p.z, end)}, a, b)) return; } u = a; v = b; const double over = p.y - (K.at(a, b).y - pay - std::min(.07, 1.2 * std::max(0.0, p.z - end - .010))); if (over <= 0) return; far = std::max(0.0, far - .003); const double t = far / std::max(1e-6, far + std::max(0.0, end - p.z)); p.y -= over * t * (2 - t); };
    const auto run = [&](Skin& s) { for (auto& p : s.P) sink(p); }; run(g.face); run(g.edge); for (auto& s : g.kind) run(s);
    std::vector<V> n(g.face.P.size(), V{0, 0, 0}); for (auto& f : g.face.F) { const V &p = g.face.P[size_t(f[0])], w = cross(g.face.P[size_t(f[1])] - p, g.face.P[size_t(f[2])] - p); for (int j = 0; j < 3; ++j) n[size_t(f[size_t(j)])] = n[size_t(f[size_t(j)])] + w; }
    for (size_t i = 0; i < n.size(); ++i) if (len(n[i]) > 1e-12) { const V w = unit(n[i]); g.face.N[i] = dot(w, g.face.N[i]) < 0 ? w * -1.0 : w; }
}

// ------------------------------------------------------------------ cuts and panels
bool cuts(Car& c) {
    static const std::map<std::string, Edge> kinds{{"aralik", E_GAP}, {"kemer", E_ARCH}, {"dudak", E_LIP}, {"cam", E_GLASS}, {"siki", E_TIGHT}, {"agiz", E_RIM}, {"yok", E_NONE}}; const double step = .010; const bool debug = std::getenv("HAND_DEBUG") != nullptr;
    for (auto& it : c.D.item) if (it.kind == "kesim") {
        Curve k; k.name = it.name; k.net = it.str("net", "tekne"); const Net& n = c.skinOf(k.net); if (!n.nu) { c.fail(it, "yüzey yok: " + k.net); continue; }
        const std::string how = it.str("bak", "yan"); auto f = kinds.find(it.str("tur", "aralik")); if (f == kinds.end()) { c.fail(it, "tür yok: " + it.str("tur")); continue; } k.closed = it.has("kapali"); k.back = f->second == E_GAP && !it.has("arkasiz"); double by = it.num("uzat", .014); bool off[2] = {false, false};
        if (how == "kaput") { if (k.net == "kaput") k.uv = c.hoodUV; else k.uv = n.drape(c.hoodEdge); by = 0; reach(n, k.uv, 0); }
        else if (how == "taban") {
            const bool up = k.net == "kabin"; P2v b = up ? c.baseC : c.baseT; const Edge plain = up ? E_GLASS : E_GAP; std::vector<double> d = c.weld;
            if (len(n.normal(b[b.size() / 2].x, b[b.size() / 2].y)) > 0) { P2v t = shiftBy(n, b, std::vector<double>(b.size(), .004)); if (t[b.size() / 2].y < b[b.size() / 2].y) for (double& q : d) q = -q; }
            P2v s = shiftBy(n, b, d);
            for (int e = 0; e < 2 && b.size() > 8; ++e) {      // a weld that comes to the middle of the car ends exactly there; what it was off by is worked out of its last stretch
                const size_t m = b.size(), i0 = e ? m - 1 : 0; if (c.weld[i0] <= 0 || std::fabs(n.at(b[i0].x, b[i0].y).x) > .003 || std::fabs(n.at(s[i0].x, s[i0].y).x) < .0015) continue;
                const P2 was = s[i0]; P2 end = was; if (up) end.y = n.nv - 1; else end.x = e ? n.nu - 1 : 0; const P2 by = end - was; double way = 0; for (size_t q = 0; q + 1 < m; ++q) { const size_t i = e ? m - 1 - q : q, j = e ? i - 1 : i + 1; const double f = 1 - way / .05; if (f <= 0) break; way += len(n.at(s[i].x, s[i].y) - n.at(s[j].x, s[j].y)); s[i] = s[i] + by * (f * f); }
            } for (size_t i = 0; i < b.size(); ++i) { k.uv.push_back(c.weld[i] > 0 ? s[i] : b[i]); if (i + 1 < b.size()) k.seg.push_back(c.weld[i] > 0 || c.weld[i + 1] > 0 ? E_NONE : plain); } if (it.has("tur")) for (Edge& e : k.seg) if (e != E_NONE) e = f->second; k.back = !up;
            reach(n, k.uv, 0); by = 0;
        } else if (how == "camdibi") {
            const double pay = it.num("pay", k.net == "kabin" ? .018 : .022); const Net& C = c.net["kabin"]; P2v l = sillLine(c, k.net == "kabin" ? pay : 0); if (l.size() < 5) { c.fail(it, "cam kaputtan çıkmıyor"); continue; }
            if (k.net == "kabin") k.uv = l;
            else {      // one even arc through the glass, moved clear of it by `pay`
                std::vector<P2> e; for (auto& q : l) { const V p = C.at(q.x, q.y); e.push_back({p.x, p.z}); } const double X = std::max(.1, e.back().x); const auto g = evenArc(e); const auto z = [&](double x) { return arcAt(g, std::min(1.12 * X, x)); }; const double sg = pay < 0 ? -1 : 1; double worst = 0; for (auto& p : e) if (p.x < .97 * X) worst = std::max(worst, sg * (p.y - z(p.x)));
                Item q; for (int i = 0; i <= 24; ++i) { const double x = X * 1.08 * i / 24, h = 1e-3, d = (z(x + h) - z(std::max(0.0, x - h))) / (x > h ? 2 * h : h), L = std::hypot(1.0, d), off2 = sg * (std::fabs(pay) + std::min(.5 * std::fabs(pay), worst)); q.pt.push_back({i ? x - d / L * off2 : 0.0, z(x) + off2 / L}); }
                q.key["yumusak"] = "1"; q.key["ayna0"] = "1"; k.uv = drawn(c, n, q, "ust", step, off); }
        } else if (how == "satir") {
            const int r = c.row1(k.net.substr(0, k.net.find('+')), it.str("hat")); if (r < 0) { c.fail(it, "hat yok: " + it.str("hat")); continue; } P2v l; for (int i = 0; i <= 3 * (n.nu - 1); ++i) l.push_back({i / 3.0, double(r)}); const double pay = it.num("pay", 0), pace = it.has("ince") ? .0005 : .006; if (pay != 0) { P2v t = shiftBy(n, l, std::vector<double>(l.size(), pay), pace); if ((t[l.size() / 2].y - r) * pay < 0) t = shiftBy(n, l, std::vector<double>(l.size(), -pay), pace); l = t; }
            if (it.has("z")) { const double a = it.num("z", 9), b = it.num("z", -9, 1); P2v q; for (auto& p : l) { const double z = n.at(p.x, p.y).z; if ((z - a) * (z - b) <= 0) q.push_back(p); } l = q; } k.uv = l;
        } else if (how == "kemer") {
            const int ax = it.str("dingil", "on") == "arka"; const double R = it.num("r", c.tyreR[ax] + .05), up = it.num("yukari", 1), pw = 2 / it.num("kare", 2), y0 = it.num("y", c.tyreR[ax]), z0 = c.axle[ax] + it.num("kay", 0); Item q; const int N = 90; P2v l; for (int i = 0; i <= N; ++i) { const double w = mix(-.75, PI + .75, double(i) / N), cs = std::cos(w), sn = std::sin(w); l.push_back({z0 + R * std::copysign(std::pow(std::fabs(cs), pw), cs), y0 + (sn > 0 ? up : 1) * R * std::copysign(std::pow(std::fabs(sn), pw), sn)}); }
            for (auto& p : l) q.pt.push_back({p.x, p.y}); if (it.has("disari")) q.key["disari"] = it.str("disari"); k.uv = drawn(c, n, q, "yan", .012, off);
        } else if (how == "es") { const Curve* o = c.line(it.str("cizgi")); if (!o) { c.fail(it, "çizgi yok: " + it.str("cizgi")); continue; } k.uv = n.drape(c.space(*o)); k.closed = o->closed; }
        else k.uv = drawn(c, n, it, how, step, off);
        if (k.uv.size() < 2) { c.fail(it, "çizgi yüzeye düşmüyor"); continue; }
        if (!k.closed && by > 0) reach(n, k.uv, by, off);
        for (const char* e : {"bas", "son"}) if (it.has(e)) { const Curve* o = c.line(it.str(e)); double a, b; if (!o || !meet(k.uv, o->uv, &a, &b, e[0] == 's')) { c.fail(it, std::string(e) + " çizgisi kesmiyor"); break; } const double ov = .02; k.uv = e[0] == 'b' ? part(k.uv, std::max(0.0, a - ov), double(k.uv.size() - 1)) : part(k.uv, 0, std::min(double(k.uv.size() - 1), a + ov)); }      // from / up to another line
        if (k.seg.empty()) k.seg = {f->second};
        c.cut.push_back(std::move(k));
    }
    // where the bonnet's rim ends short of the foot of the screen the two are joined
    { const Curve *r = nullptr, *f = nullptr; for (auto& it : c.D.item) if (it.kind == "kesim" && it.str("net", "tekne") == "tekne") { if (it.str("bak") == "kaput") r = c.line(it.name); if (it.str("bak") == "taban") f = c.line(it.name); } double x, y; if (r && f && !meet(r->uv, f->uv, &x, &y)) { Curve k; k.name = "kaput_kose"; k.net = "tekne"; k.uv = {r->uv.back(), f->uv.front()}; k.uv = evenly(k.uv, .1); k.seg = {E_GAP}; c.cut.push_back(k); } }
    std::map<std::string, std::vector<Curve>> of; for (auto& k : c.cut) of[k.net.substr(0, k.net.find('+'))].push_back(k); for (auto& s : of) c.field[s.first] = partition(c.net[s.first], s.second);
    if (const char* out = std::getenv("HAND_LINES")) if (FILE* fp = std::fopen(out, "w")) { for (auto& k : c.cut) { std::fprintf(fp, "%s %s", k.net.c_str(), k.name.c_str()); for (auto& q : k.uv) std::fprintf(fp, " %.4f %.4f", q.x, q.y); std::fprintf(fp, "\n"); } for (auto& s : c.field) { std::fprintf(fp, "size %s %d %d\n", s.first.c_str(), c.net[s.first].nu - 1, c.net[s.first].nv - 1); for (auto& f : s.second) { std::fprintf(fp, "field %s", s.first.c_str()); for (auto& q : f.ring) std::fprintf(fp, " %.4f %.4f", q.x, q.y); std::fprintf(fp, "\n"); } } std::fclose(fp); }
    // panels
    PanelStyle st(c.lod); if (auto* q = c.first("kemer_dudak")) st.k[E_ARCH].hem.depth = q->num("derin", .012); else st.k[E_ARCH].hem.depth = .012; const int gap = c.mat("Panel_Gap"), black = c.mat("Plastic_Black_Gloss"); std::set<std::string> gaps; std::map<std::pair<std::string, const Face*>, const Item*> filled;
    std::map<std::string, std::vector<P2v>> doorFields; for (auto& it : c.D.item) if (it.kind == "sac") {
        const std::string name = it.str("net", "tekne"), view = it.str("bak", "yan"); if (!c.net.count(name) || !c.field.count(name)) { c.fail(it, "bu yüzeyde kesim yok"); continue; } const double up = it.num("kabart", 0); const Net& base = c.net[name]; const Net& n = up != 0 ? c.skinOf(name + "+" + std::to_string(up * 1000)) : base; const int mat = c.m(it, "mal", "Paint_Body"), edge = it.has("kenar") ? c.m(it, "kenar", "Paint_Body") : it.has("cam") ? black : mat; const int kind = kindOf(it.name); const float rg = it.has("cam") ? float(RG_GREENHOUSE) : regionOf(it.name);
        std::vector<std::vector<double>> seeds = it.pt; if (view == "camdibi") { const P2v l = sillLine(c, 0); if (l.size() > 2) { const V q = c.net["kabin"].at(l[1].x, l[1].y); seeds = {{q.x, q.z}}; } }      // the cowl: the strip of the bonnet's own surface the glass stands in
        for (auto& p : seeds) { Item one = it; one.pt = {p}; const P2v at = drawn(c, base, one, view == "camdibi" ? "ust" : view, step); if (at.empty()) { c.fail(it, "nokta yüzeyde değil: " + std::to_string(p[0]) + " " + std::to_string(p[1])); continue; } const Face* f = nullptr; for (auto& q : c.field[name]) if (q.holds(at[0])) { f = &q; break; } if (!f) { c.fail(it, "alan yok"); continue; }
            if (up == 0) {      // two sheets in one field: a cut between them did not hold. The same sheet named twice is laid once
                const auto had = filled.find({name, f}); if (had != filled.end()) { if (had->second->name != it.name || had->second->str("mal") != it.str("mal")) { char at2[60]; std::snprintf(at2, sizeof at2, "%.3f %.3f", p[0], p[1]); c.fail(it, std::string("bu alanda zaten ") + had->second->name + " " + had->second->str("mal", "Paint_Body") + " var (satır " + std::to_string(had->second->line) + "), aradaki kesim tutmuyor: " + at2); } continue; }
                filled[{name, f}] = &it; }
            const bool two = it.has("yan") || !f->middle; 
            if (debug) { std::fprintf(stderr, "%-16s %-7s %s area %.3f holes %zu:", it.name.c_str(), name.c_str(), two ? "two" : "one", std::fabs(area(f->ring)), f->holes.size()); for (auto& b : f->by) std::fprintf(stderr, " %s", b.c_str()); std::fprintf(stderr, "\n"); }
            Density d = c.den; d.h *= it.num("ince", 1); d.turn *= it.num("ince", 1);
            if (name == "kabin" && !it.has("cam") && kind == PK_DOOR) c.panes.push_back({it.name, name, f->ring, two}); if (it.has("cam")) { c.panes.push_back({it.name, name, f->ring, two}); const Panel g = panel(n, f->outline, f->holes, d, st); const P2v in = net::rim(n, f->outline, d, st, it.num("cam", .012)); go(c, two, it.name, skin(n, {{in, false}}, d), mat, kind, rg); go(c, two, it.name, skin(n, {{g.loops[0], false}, {in, true}}, d), it.has("cerceve") ? c.m(it, "cerceve", "Plastic_Black_Gloss") : black, kind, rg); go(c, two, it.name, g.edge, edge, kind, rg); }
            else { Panel g = panel(n, f->outline, f->holes, d, st); if (it.has("dal")) dive(c, it, g); if (debug) { std::fprintf(stderr, "    %zu faces, %zu loops:", g.face.F.size(), g.loops.size()); for (auto& l : g.loops) std::fprintf(stderr, " %zu points %.2f", l.size(), area(l)); std::fprintf(stderr, "\n"); if (const char* o = std::getenv("HAND_LOOPS")) { FILE* fp = std::fopen(o, "a"); for (auto& l : g.loops) { std::fprintf(fp, "%s", it.name.c_str()); for (auto& q : l) std::fprintf(fp, " %.4f %.4f", q.x, q.y); std::fprintf(fp, "\n"); } std::fclose(fp); } } if (g.face.F.empty()) c.fail(it, "sac örülemedi: kenarında iki çizgi neredeyse üst üste"); go(c, two, it.name, g.face, mat, kind, rg);
                // down in a shut line no light reaches the paint: past the rounded lip its walls are dark, or a light studio wall draws every gap white
                for (int e = 0; e < E_KINDS; ++e) { if (e != E_GAP) { if (!g.kind[e].F.empty()) go(c, two, it.name, g.kind[e], edge, kind, rg); continue; } Skin lip = g.kind[e], wall = g.kind[e]; lip.F.clear(); wall.F.clear(); const size_t ring = 2 * size_t(st.k[e].hem.steps + 1); for (size_t i = 0; i < g.kind[e].F.size(); ++i) (i % ring >= ring - 2 ? wall : lip).F.push_back(g.kind[e].F[i]); if (!lip.F.empty()) go(c, two, it.name, lip, edge, kind, rg); if (!wall.F.empty()) go(c, two, it.name, wall, c.mat("Panel_Frame"), kind, rg); } Skin& s = c.skins[it.name + "/" + name]; const int o = int(s.P.size()); s.P.insert(s.P.end(), g.face.P.begin(), g.face.P.end()); s.N.insert(s.N.end(), g.face.N.begin(), g.face.N.end()); for (auto& q : g.face.F) s.F.push_back({q[0] + o, q[1] + o, q[2] + o}); }
            if (name == "tekne" && kind == PK_DOOR && up == 0) { const Item* shell = c.first("kapi_kabuk"); auto& all = doorFields[it.name]; all.push_back(f->ring); c.doorRing[it.name] = shell && shell->has("tam") && all.size() > 1 ? joined(all) : f->ring; }
            // dark strips behind the shut lines
            // along the foot of the upper body the dark strip goes with its panel, or it would hang in an open doorway; the upper body carries one too, so that no eye slips in between
            const auto foot = [&](const Piece& q) { if (q.l.size() < 2 || c.base.size() < 2) return false; const P2 m = q.l[q.l.size() / 2]; const V p = base.at(m.x, m.y); double b = 1e9; for (size_t i = 0; i + 1 < c.base.size(); ++i) { const V d = c.base[i + 1] - c.base[i]; const double t = std::min(1.0, std::max(0.0, dot(p - c.base[i], d) / std::max(1e-12, dot(d, d)))); b = std::min(b, len(c.base[i] + d * t - p)); } return b < .003; };
            if (up == 0 && (name == "tekne" || name == "kabin")) for (auto& q : f->outline) if ((q.e == E_GAP || q.e == E_GLASS) && foot(q)) { Skin b = backing(n, drapeStep(n, q.l, c.lod == 0 ? .012 : .035), false, name == "tekne" ? .016 : .0085, name == "tekne" ? .012 : .020);
                if (name == "kabin") for (size_t i = 0; i + 1 < b.P.size(); i += 2) { const V m = (b.P[i] + b.P[i + 1]) * .5; V& up2 = b.P[i].y > b.P[i + 1].y ? b.P[i] : b.P[i + 1]; up2 = m + (up2 - m) * .4; }      // down past the strip of the hull, only a little way up behind the glass
                go(c, two, it.name, b, gap, kind, rg); }
            auto strips = [&](const std::vector<Piece>& l) { for (auto& q : l) if (!(up == 0 && name == "tekne" && foot(q)) && (q.e == E_GAP || (q.e == E_GLASS && it.has("dal"))) && q.l.size() > 1) { const P2 a = q.l.front(), b = q.l.back(); char key[96]; std::snprintf(key, sizeof key, "%s %.2f %.2f %.2f %.2f", name.c_str(), std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)); if (gaps.insert(key).second) merged(c, "Body", backing(n, drapeStep(n, q.l, c.lod == 0 ? .012 : .035), false, q.e == E_GLASS ? .0065 : .016, .012), gap); } };
            strips(f->outline); for (auto& h : f->holes) strips(h); }
    }
    // arkali: a tight joint with a dark strip behind it, where a low eye would look through
    for (auto& it : c.D.item) if (it.kind == "kesim" && it.has("arkali")) if (const Curve* k = c.line(it.name)) { const Net& n = c.net[k->net]; if (n.nu && k->uv.size() > 1) merged(c, "Body", backing(n, drapeStep(n, k->uv, c.lod == 0 ? .02 : .05), false, .016, .012), gap); }
    // a field of the hull that only shut lines bound must be a panel: one that no `sac` names is a hole in the skin
    { std::set<std::string> lampLines; for (auto& q : c.D.item) if (q.kind == "lamba") for (const char* k : {"alt", "ust", "ic", "dis"}) if (q.has(k)) lampLines.insert(q.str(k)); std::map<std::string, std::pair<Edge, bool>> kind; for (auto& k : c.cut) if (k.net == "tekne") kind[k.name] = {k.seg.empty() ? E_NONE : k.seg[0], false}; for (auto& q : c.D.item) if (q.kind == "kesim" && (q.str("bak") == "kaput" || q.str("bak") == "taban")) { auto f = kind.find(q.name); if (f != kind.end()) f->second.second = true; } if (kind.count("kaput_kose")) kind["kaput_kose"].second = true;
      const Net& T = c.net["tekne"]; for (auto& f : c.field["tekne"]) { if (filled.count({"tekne", &f})) continue; bool plain = !f.by.empty(), own = false; for (auto& b : f.by) { auto k = kind.find(b); if (k == kind.end()) continue; if (k->second.second) own = true; if ((k->second.first != E_GAP && k->second.first != E_TIGHT && !k->second.second) || lampLines.count(b)) plain = false; } if (!plain || own) continue;
          double A = 0; P2 mid{0, 0}; for (size_t i = 0; i < f.ring.size(); ++i) { const P2 a = f.ring[i], b = f.ring[(i + 1) % f.ring.size()]; A += a.x * b.y - b.x * a.y; mid = mid + a; } mid = mid * (1.0 / double(f.ring.size())); V u, v; const V p = T.at(mid.x, mid.y, &u, &v); const double real = .5 * std::fabs(A) * len(cross(u, v)); if (real < .002) continue; char t[120]; std::snprintf(t, sizeof t, "%.2f m2, x %.2f y %.2f z %.2f çevresinde", real, p.x, p.y, p.z); Item none; none.kind = "sac"; std::string who; for (auto& b : f.by) who += " " + b; c.fail(none, std::string("gövdede boş kalan alan: ") + t + ", sınırları:" + who); } }
    // the same for the upper body: whatever stands clear of the hull and the bonnet must be glass, sheet or roof
    { const Net& C = c.net["kabin"]; std::map<std::string, Edge> kind; for (auto& k : c.cut) if (k.net == "kabin") kind[k.name] = k.seg.empty() ? E_NONE : k.seg[0];
      const Net* base[2] = {&c.net["tekne"], &c.net["kaput"]}; double gu[2] = {0, 0}, gv[2] = {0, 0}; bool have = false;
      for (auto& f : c.field["kabin"]) { if (filled.count({"kabin", &f}) || f.ring.size() < 3 || f.by.empty()) continue; bool plain = true; for (auto& b : f.by) { auto k = kind.find(b); if (k != kind.end() && k->second != E_GLASS && k->second != E_GAP && k->second != E_TIGHT && k->second != E_NONE) plain = false; } if (!plain) continue;
          P2 lo = f.ring[0], hi = lo; for (auto& q : f.ring) { lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}; hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)}; } const double st2 = std::max(.25, std::max(hi.x - lo.x, hi.y - lo.y) / 60); double bare = 0; V mid{0, 0, 0}; have = false;
          for (double x = lo.x + st2 / 2; x < hi.x; x += st2) for (double y = lo.y + st2 / 2; y < hi.y; y += st2) { bool in = false; for (size_t a = 0, b = f.ring.size() - 1; a < f.ring.size(); b = a++) { const P2 &A = f.ring[a], &B = f.ring[b]; if ((A.y > y) != (B.y > y) && x < (B.x - A.x) * (y - A.y) / (B.y - A.y) + A.x) in = !in; } if (!in) continue;
              V u, v; const V p = C.at(x, y, &u, &v); bool clear = true; for (int k = 0; k < 2 && clear; ++k) { const Net& N = *base[k]; if (!have) { double d = 1e9; for (int a = 0; a < N.nu; ++a) for (int b = 0; b < N.nv; ++b) { const double e = len(N.at(a, b) - p); if (e < d) { d = e; gu[k] = a; gv[k] = b; } } } double a = gu[k], b = gv[k]; const double d = N.nearest(p, a, b); gu[k] = a; gv[k] = b; const double s = dot(p - N.at(a, b), N.normal(a, b)); if (s < .006 && (k == 0 || d < .30)) clear = false; if (std::fabs(s) < .8 * d && d > .02 && s < .5 * d) clear = false; }
              have = true; if (clear) { const double r = len(cross(u, v)) * st2 * st2; bare += r; mid = mid + p * r; } }
          if (bare < .0006) continue; const V m = mid * (1 / bare); char t[120]; std::snprintf(t, sizeof t, "%.4f m2, x %.2f y %.2f z %.2f çevresinde", bare, m.x, m.y, m.z); Item none; none.kind = "sac"; std::string who; for (auto& b : f.by) who += " " + b; c.fail(none, std::string("kabinde boş kalan alan: ") + t + ", sınırları:" + who); } }
    // welds: a strip that leaves the pillar and the wing along their own planes
    const auto tucked = [](Skin& s, int R, int W) {      // both rims go on a little way under the sheets beside them: no hair of daylight where two edges follow the same curve with different points
        for (int e = 0; e < 2; ++e) { const int j = e ? W : 0, k = e ? W - 1 : 1, base = int(s.P.size()); for (int i = 0; i < R; ++i) { const size_t q = size_t(i * (W + 1) + j); const V n = s.N[q], o = s.P[q] - s.P[size_t(i * (W + 1) + k)]; const V t = o - n * dot(o, n); const double L = len(t); const V u = L > 1e-7 ? t * (1 / L) : V{0, 0, 0}; s.P.push_back(s.P[q] - u * .0004 - n * .00006); s.N.push_back(n); s.P.push_back(s.P[q] + u * .0022 - n * .0006); s.N.push_back(n); }
            for (int i = 1; i < R; ++i) { const int a = base + 2 * i - 2, b = base + 2 * i, c = a + 1, d = b + 1; for (auto f : {std::array<int, 3>{a, b, d}, std::array<int, 3>{a, d, c}}) { const V g = cross(s.P[size_t(f[1])] - s.P[size_t(f[0])], s.P[size_t(f[2])] - s.P[size_t(f[0])]); if (len(g) < 1e-10) continue; if (dot(g, s.N[size_t(f[0])]) < 0) std::swap(f[1], f[2]); s.F.push_back(f); } } } };
    { const Net &C = c.net["kabin"], &T = c.net["tekne"]; const Curve *a = nullptr, *b = nullptr; for (auto& k : c.cut) if (const Item* i = [&]() -> const Item* { for (auto& q : c.D.item) if (q.kind == "kesim" && q.name == k.name) return &q; return nullptr; }(); i && i->str("bak") == "taban") (k.net == "kabin" ? a : b) = &k;
      if (a && b && c.first("kaynak")) { const int W = c.lod == 0 ? 12 : c.lod == 1 ? 7 : 4; const size_t N = c.weld.size(); const Item* w = c.first("kaynak"); const std::string wing = w->str("parca", "Quarter"), lid = w->str("kapak");
        const auto rowOf = [&](size_t i, std::vector<V>& P, std::vector<V>& Q) { const P2 qa = a->uv[i], qb = b->uv[i]; const V A = C.at(qa.x, qa.y), B = T.at(qb.x, qb.y), na = C.normal(qa.x, qa.y), nb = T.normal(qb.x, qb.y); V D = B - A; const double L = len(D); V ta = D - na * dot(D, na), tb = D - nb * dot(D, nb); ta = unit(ta) * (1.25 * L); tb = unit(tb) * (1.25 * L);
            for (int j = 0; j <= W; ++j) { const double t = double(j) / W, t2 = t * t, t3 = t2 * t; P.push_back(A * (2 * t3 - 3 * t2 + 1) + ta * (t3 - 2 * t2 + t) + B * (3 * t2 - 2 * t3) + tb * (t3 - t2)); Q.push_back(unit(na * (1 - t) + nb * t)); } };
        // where the lid's shut line runs across the strip, as a place along the foot for either rim
        double cut[2] = {-1, -1}; if (!lid.empty()) { const std::string l = w->str("cizgi", "bagaj/bagaj_t"), n0 = l.substr(0, l.find('/')), n1 = l.substr(l.find('/') + 1); double q = 0; for (auto& k : c.cut) { if (k.name == n0 && k.net == "kabin" && !meet(a->uv, k.uv, &cut[0], &q)) cut[0] = -1; if (k.name == n1 && k.net == "tekne" && !meet(b->uv, k.uv, &cut[1], &q)) cut[1] = -1; } if (cut[0] < 0 || cut[1] < 0) c.fail(*w, "kapak çizgileri ayağa değmiyor"); }
        const bool split = cut[0] >= 0 && cut[1] >= 0, lidLast = c.base.back().x < c.base.front().x, even = split && w->has("duzgun");
        const Curve *seam[2] = {nullptr, nullptr}; double on[2] = {0, 0}; if (even) { const std::string l = w->str("cizgi", "bagaj/bagaj_t"); double q = 0; seam[0] = c.line(l.substr(0, l.find('/'))); seam[1] = c.line(l.substr(l.find('/') + 1)); meet(a->uv, seam[0]->uv, &q, &on[0]); meet(b->uv, seam[1]->uv, &q, &on[1]); }
        for (size_t from = 0; from < N;) { if (c.weld[from] <= 0) { ++from; continue; } size_t to = from; while (to + 1 < N && c.weld[to + 1] > 0) ++to; if (to == from) { ++from; continue; }
            if (from) --from; if (to + 1 < N) ++to;      // it starts and ends as a point, where the gap closes
            std::vector<V> P, Q; for (size_t i = from; i <= to; ++i) rowOf(i, P, Q); const int R = int(to - from) + 1; const bool M = w->has("bindir");      // rows where either sheet beside the strip has a corner on its rim, and rims that run straight between those corners as the sheets do
            std::vector<int> ka, kb; std::vector<double> row; for (int i = 0; M && i + 1 < R; ++i) { const size_t g = from + size_t(i); const double h = densityOf(c.lod).hc; ka.push_back(int(refine(C, {a->uv[g], a->uv[g + 1]}, false, h).size()) - 1); kb.push_back(int(refine(T, {b->uv[g], b->uv[g + 1]}, false, h).size()) - 1); std::vector<double> t; for (int q = 0; q < ka.back(); ++q) t.push_back(double(q) / ka.back()); for (int q = 0; q < kb.back(); ++q) t.push_back(double(q) / kb.back()); std::sort(t.begin(), t.end()); for (size_t q = 0; q < t.size(); ++q) if (!q || t[q] - t[q - 1] > 1e-6) row.push_back(i + t[q]); } if (M) row.push_back(R - 1); else for (int i = 0; i < R; ++i) row.push_back(i);
            const auto at = [&](const std::vector<V>& l, double r, int j) { r = std::min(double(R - 1), std::max(0.0, r)); if (M) { const size_t k = size_t(std::min(R - 2, int(r))), i = from + k; const double g = r - double(k); const P2 qa = mix(a->uv[i], a->uv[i + 1], g), qb = mix(b->uv[i], b->uv[i + 1], g); const V na = C.normal(qa.x, qa.y), nb = T.normal(qb.x, qb.y); const double t = double(j) / W; if (&l == &Q) return unit(na * (1 - t) + nb * t); const auto rim = [&](const Net& n, const P2v& uv, int m) { const double x = g * m; const int q = std::min(m - 1, int(x + 1e-9)); const P2 e = mix(uv[i], uv[i + 1], double(q) / m), f = mix(uv[i], uv[i + 1], double(q + 1) / m); return n.at(e.x, e.y) * (1 - (x - q)) + n.at(f.x, f.y) * (x - q); }; const V A = rim(C, a->uv, ka[k]), B = rim(T, b->uv, kb[k]), D = B - A; const double L = 1.25 * len(D), t2 = t * t, t3 = t2 * t; return A * (2 * t3 - 3 * t2 + 1) + unit(D - na * dot(D, na)) * (L * (t3 - 2 * t2 + t)) + B * (3 * t2 - 2 * t3) + unit(D - nb * dot(D, nb)) * (L * (t3 - t2)); } const int k = std::min(R - 2, int(r)); return l[size_t(k * (W + 1) + j)] * (1 - (r - k)) + l[size_t((k + 1) * (W + 1) + j)] * (r - k); };
            // where each row is cut: straight in the numbers of the foot, or on one even curve in space from the line on the upper body to the one on the hull
            std::vector<double> f(size_t(W + 1), 0); for (int j = 0; j <= W && split; ++j) f[size_t(j)] = mix(cut[0], cut[1], double(j) / W) - double(from);
            if (even && f[0] >= 0 && f[0] <= R - 1) { const auto dir = [&](int k) { const Net& n = k ? T : C; const P2v& l = seam[k]->uv; const double s = double(l.size() - 1), x = std::min(s, std::max(0.0, on[k])), g = 1.0; const auto p = [&](double q) { q = std::min(s, std::max(0.0, q)); const size_t i = std::min(l.size() - 2, size_t(q)); const P2 m = mix(l[i], l[i + 1], q - double(i)); return n.at(m.x, m.y); }; return p(x + g) - p(x - g); };
                const V A = at(P, f[0], 0), B = at(P, f[size_t(W)], W), Y = unit(B - A), X = unit(cross(Y, unit(at(Q, f[0], 0) + at(Q, f[size_t(W)], W)))); const double L = len(B - A); V dA = dir(0), dB = dir(1); if (dot(dA, Y) < 0) dA = dA * -1.0; if (dot(dB, Y) < 0) dB = dB * -1.0; const double sa = dot(dA, X) / std::max(.2 * len(dA), dot(dA, Y)) * L, sb = dot(dB, X) / std::max(.2 * len(dB), dot(dB, Y)) * L;
                for (int j = 1; j < W; ++j) { const auto off = [&](double r) { const V d = at(P, r, j) - A; const double t = std::min(1.0, std::max(0.0, dot(d, Y) / L)), t2 = t * t, t3 = t2 * t; return dot(d, X) - (sa * (t3 - 2 * t2 + t) + sb * (t3 - t2)); };
                    double best = f[size_t(j)], far = 1e9; for (double r = 0; r + .25 <= R - 1; r += .25) { double lo = r, hi = r + .25, a0 = off(lo), b0 = off(hi); if ((a0 < 0) == (b0 < 0)) continue; for (int q = 0; q < 24; ++q) { const double m = .5 * (lo + hi); if ((off(m) < 0) == (a0 < 0)) lo = m; else hi = m; } if (std::fabs(lo - f[size_t(j)]) < far) { far = std::fabs(lo - f[size_t(j)]); best = lo; } } f[size_t(j)] = best; } }
            const auto edgeAt = [&](int j, int sgn, V* n, V* out) { const double r = f[size_t(j)]; const V s = at(P, r + .5, j) - at(P, r - .5, j), t = unit(at(P, f[size_t(std::min(W, j + 1))], std::min(W, j + 1)) - at(P, f[size_t(std::max(0, j - 1))], std::max(0, j - 1))); *n = unit(at(Q, r, j)); const V o = unit(cross(t, *n)); const double k = dot(s, o); *out = o * (k * sgn < 0 ? 1.0 : -1.0); double g = .0036 / std::max(1e-4, std::fabs(k)); const V mid = at(P, r, j); for (int q = 0; q < 4; ++q) g *= std::min(2.0, std::max(.5, .0036 / std::max(1e-5, std::fabs(dot(at(P, r + sgn * g, j) - mid, o))))); return g; };      // how far back the skin stays in rows; out: towards the gap
            for (int side = 0; side < (split ? 2 : 1); ++side) { const bool hi = split && (side == 1) == lidLast; Skin s; const int RM = int(row.size()); for (int i = 0; i < RM; ++i) for (int j = 0; j <= W; ++j) { double r = row[size_t(i)]; if (split) { const double e = f[size_t(j)]; const double step = len(at(P, e + .5, j) - at(P, e - .5, j)); double g = .0021 / std::max(1e-4, step); if (even) { V n, o; g = edgeAt(j, hi ? 1 : -1, &n, &o); } r = hi ? std::max(r, e + g) : std::min(r, e - g); } s.P.push_back(at(P, r, j)); s.N.push_back(unit(at(Q, r, j))); }
                for (int i = 1; i < RM; ++i) for (int j = 0; j < W; ++j) { const int p = (i - 1) * (W + 1) + j, q = i * (W + 1) + j; const auto tri = [&](int x, int y, int z) { const V g = cross(s.P[size_t(y)] - s.P[size_t(x)], s.P[size_t(z)] - s.P[size_t(x)]); if (len(g) < 1e-9) return; if (dot(g, s.N[size_t(x)]) > 0) s.F.push_back({x, y, z}); else s.F.push_back({x, z, y}); }; tri(p, q, q + 1); tri(p, q + 1, p + 1); }
                if (s.F.empty()) continue; const std::string pt = side ? lid : wing; if (even && side) c.skins[lid + "/kaynak"] = s; if (w->has("bindir")) tucked(s, RM, W); if (side) merged(c, pt, s, c.m(*w, "mal", "Paint_Body"), kindOf(pt), RG_TAIL); else both(c, pt, s, c.m(*w, "mal", "Paint_Body"), kindOf(pt), RG_FENDER_R);
                if (!even) continue;      // the same rolled lip and dark wall as the panels on either side have
                const Hem h = st.k[E_GAP].hem; Skin lip, wall; const int K = h.steps + 1; for (int j = 0; j <= W; ++j) { V n, o; const double g = edgeAt(j, hi ? 1 : -1, &n, &o); const V p = at(P, f[size_t(j)] + (hi ? g : -g), j); for (int q = 0; q < K; ++q) { const double t = .5 * PI * q / h.steps; lip.P.push_back(p + o * (h.r * std::sin(t)) - n * (h.r * (1 - std::cos(t)))); lip.N.push_back(n * std::cos(t) + o * std::sin(t)); } wall.P.push_back(lip.P.back()); wall.N.push_back(o); wall.P.push_back(p + o * (h.r - h.lean) - n * h.depth); wall.N.push_back(o); }
                const auto knit = [&](Skin& z, int k) { for (int j = 0; j < W; ++j) for (int q = 0; q + 1 < k; ++q) { const int p = j * k + q; for (auto t : {std::array<int, 3>{p, p + 1, p + k + 1}, std::array<int, 3>{p, p + k + 1, p + k}}) { const V g = cross(z.P[size_t(t[1])] - z.P[size_t(t[0])], z.P[size_t(t[2])] - z.P[size_t(t[0])]); if (dot(g, z.N[size_t(t[0])] + z.N[size_t(t[1])] + z.N[size_t(t[2])]) < 0) std::swap(t[1], t[2]); z.F.push_back({t[0], t[1], t[2]}); } } }; knit(lip, K); knit(wall, 2);
                if (side) { merged(c, pt, lip, c.m(*w, "mal", "Paint_Body"), kindOf(pt), RG_TAIL); merged(c, pt, wall, c.mat("Panel_Frame"), kindOf(pt), RG_TAIL); } else { both(c, pt, lip, c.m(*w, "mal", "Paint_Body"), kindOf(pt), RG_FENDER_R); both(c, pt, wall, c.mat("Panel_Frame"), kindOf(pt), RG_FENDER_R); } }
            if (even && f[0] >= 0 && f[0] <= R - 1) {      // the mouth's edge in space: upper body, strip, hull, and along the line the lid ends at
                const auto lay = [&](const Net& n, const P2v& l) { for (auto& q : l) { const V p = n.at(q.x, q.y); if (c.mouth.empty() || len(p - c.mouth.back()[0]) > .003) c.mouth.push_back({p, n.normal(q.x, q.y)}); } }; P2v up = part(seam[0]->uv, 0, on[0]), down = part(seam[1]->uv, on[1], double(seam[1]->uv.size() - 1)); if (C.at(up.front().x, up.front().y).x > .01 && C.at(up.back().x, up.back().y).x < C.at(up.front().x, up.front().y).x) std::reverse(up.begin(), up.end());
                const Item* own = nullptr; for (auto& q : c.D.item) if (q.kind == "kesim" && q.name == seam[1]->name) own = &q; P2v rest; if (own && own->has("son")) if (const Curve* e = c.line(own->str("son"))) { double x = 0, y = 0; if (meet(down, e->uv, &x, &y, true)) { down = part(down, 0, x); rest = part(e->uv, y, double(e->uv.size() - 1)); if (std::fabs(T.at(e->uv.front().x, e->uv.front().y).x) < .002 && std::fabs(T.at(e->uv.back().x, e->uv.back().y).x) > .05) { rest = part(e->uv, 0, y); std::reverse(rest.begin(), rest.end()); } } }      // on to the middle of the car, whichever way the line was drawn
                c.mouth.clear(); lay(C, up); for (int j = 1; j < W; ++j) c.mouth.push_back({at(P, f[size_t(j)], j), unit(at(Q, f[size_t(j)], j))}); lay(T, down); c.mouthBare = c.mouth.size(); lay(T, rest); if (debug) for (auto& q : c.mouth) std::fprintf(stderr, "agiz %.4f %.4f %.4f\n", q[0].x, q[0].y, q[0].z); }
            if (split) { Skin g; for (int j = 0; j <= W; ++j) for (int k = -1; k <= 1; k += 2) { const double e = f[size_t(j)], step = len(at(P, e + .5, j) - at(P, e - .5, j)); const V n = unit(at(Q, e, j)); if (even) { V n2, o; edgeAt(j, k, &n2, &o); g.P.push_back(at(P, e, j) - n2 * .016 - o * .012); } else g.P.push_back(at(P, e + k * .006 / std::max(1e-4, step), j) - n * .005); g.N.push_back(n); } for (int j = 0; j < W; ++j) { const int p = 2 * j; const auto tri = [&](int x, int y, int z) { const V q = cross(g.P[size_t(y)] - g.P[size_t(x)], g.P[size_t(z)] - g.P[size_t(x)]); if (dot(q, g.N[size_t(x)]) > 0) g.F.push_back({x, y, z}); else g.F.push_back({x, z, y}); }; tri(p, p + 1, p + 3); tri(p, p + 3, p + 2); } both(c, wing, g, c.mat("Panel_Gap"), kindOf(wing), RG_FENDER_R); }
            from = to + 1; } } }
    return !c.bad;
}

// ------------------------------------------------------------------ doors
void doors(Car& c) {
    const Net& T = c.net["tekne"]; const int jamb = c.mat("Door_Jamb_Paint"), rubber = c.mat("Dash_Rubber"); const Item* k = c.first("kapi_kabuk"); const double X = k ? k->num("ic", .74) : .74;
    for (auto& kv : c.doorRing) {
        P2v l = drapeStep(T, kv.second, c.lod ? .05 : .025); if (area(l) < 0) std::reverse(l.begin(), l.end()); const P2v in = net::inset(T, l, .0095); const int n = int(l.size()); std::vector<V> a, b, d, e, f, g; double x0 = 9; for (auto& q : l) x0 = std::min(x0, T.at(q.x, q.y).x); double mid = 0, cardLow = -9; for (auto& q : l) mid += T.at(q.x, q.y).z / n; if (k && k->has("kart") && c.net.count(k->str("kart"))) { const Net& K = c.net[k->str("kart")]; cardLow = 9; for (int i = 0; i < K.nu; ++i) for (int j = 0; j < K.nv; ++j) cardLow = std::min(cardLow, K.at(i, j).y); cardLow += .01; } const double w = std::min(X, x0 - (k ? k->num("pay", .03) : .03));
        // the shell and the jamb run inwards from the edge; where the shoulder falls towards the glass they stay under it
        // with a card drawn for it, the shell ends behind that card instead of standing out past it into the cabin
        const auto toCard = [&](V r) { if (!k || !k->has("kart") || !c.net.count(k->str("kart"))) return r; const Net& K = c.net[k->str("kart")]; const double into = r.z > mid ? -1 : 1; for (int i = 0; i < 12; ++i) { double u = .5 * (K.nu - 1), v = .5 * (K.nv - 1); if (K.find(0, {r.z + into * .012 * i, std::max(r.y, cardLow)}, u, v)) { r.x = std::max(r.x, K.at(u, v).x + .004); break; } } return r; };
        const auto under = [&](P2 at, V r0) { const V r1 = toCard(r0); V r = r1; double u = at.x, v = at.y; const V edge = T.at(at.x, at.y); r.x = std::min(r.x, std::max(r0.x, edge.x - .004)); if (r.x > edge.x - 1e-6) return r; if (T.find(2, {r.x, r.z}, u, v)) { if (T.normal(u, v).y > .2) r.y = std::min(r.y, T.at(u, v).y - .006); } else if (T.normal(at.x, at.y).y > .5) r.y = std::min(r.y, T.at(at.x, 0).y - .006); return r; };
        for (int i = 0; i < n; ++i) { const V p = T.at(in[size_t(i)].x, in[size_t(i)].y), N = T.normal(in[size_t(i)].x, in[size_t(i)].y), q = T.at(l[size_t(i)].x, l[size_t(i)].y), M = T.normal(l[size_t(i)].x, l[size_t(i)].y); a.push_back(p - N * .0165); bool sill = l[size_t(i)].y < .5; for (auto& r : c.base) if (len(r - q) < .022) { sill = true; break; }
            // at the foot of the glass the door's lining takes over: a small turned flange, no shelf
            if (sill) { b.push_back(p - N * .0165 + V{-.002, -.004, 0}); d.push_back(p - N * .0165 + V{-.003, -.012, 0}); } else { b.push_back(under(in[size_t(i)], {mix(p.x, w, .55), p.y, p.z})); d.push_back(under(in[size_t(i)], {std::min(p.x, w + .002), p.y, p.z})); } e.push_back(q - M * .017); f.push_back(under(l[size_t(i)], {mix(q.x, w, .6), q.y, q.z})); g.push_back(under(l[size_t(i)], {std::min(q.x, w + .004), q.y, q.z})); }
        auto face = [&](Msh& s, const std::vector<V>& ring, double way) { double o = 0; V mid{0, 0, 0}; for (auto& p : ring) mid = mid + p * (1.0 / n); for (auto& t : s.F) { const V p = s.P[size_t(t[0])]; V r = p - mid; r.x = 0; o += dot(cross(s.P[size_t(t[1])] - p, s.P[size_t(t[2])] - p), r); } if (o * way < 0) s.flip(0); };
        Msh s; loft(s, {a, b, d}, {jamb, rubber}, true); face(s, b, 1); both(c, kv.first, s, 40, PK_DOOR, RG_SIDES); Msh j; { // along the foot of the glass there is no jamb: the door is open there
            std::vector<char> top(size_t(n), 0); for (int i = 0; i < n; ++i) { const V p = T.at(l[size_t(i)].x, l[size_t(i)].y); top[size_t(i)] = l[size_t(i)].y < .5; for (auto& q : c.base) if (len(q - p) < .022) { top[size_t(i)] = 1; break; } } const int b0 = int(j.P.size()); for (auto* r : {&e, &f, &g}) for (auto& p : *r) j.v(p); for (int r = 0; r < 2; ++r) for (int i = 0; i < n; ++i) { const int k2 = (i + 1) % n; if (top[size_t(i)] && top[size_t(k2)]) continue; j.quad(b0 + r * n + i, b0 + r * n + k2, b0 + (r + 1) * n + k2, b0 + (r + 1) * n + i, r ? rubber : jamb); } } face(j, f, -1); both(c, "Body", j, 40, PK_STATIC, RG_SIDES);
        // hinge: along the front edge, a little inside the skin
        V lo{0, 9, 0}, hi{0, -9, 0}; double zf = -9, xf = 0; for (auto& q : l) { const V p = T.at(q.x, q.y); zf = std::max(zf, p.z); if (p.y < lo.y) lo = p; if (p.y > hi.y) hi = p; } for (auto& q : l) { const V p = T.at(q.x, q.y); if (p.z > zf - .03) xf = std::max(xf, p.x); }
        for (int sd = 0; sd < 2; ++sd) for (std::string nm : {kv.first, kv.first == "Door_F" ? std::string("Mirror") : std::string()}) { if (nm.empty()) continue; Part& p = c.part(nm + (sd ? "_R" : "_L"), PK_DOOR); const float sg = sd ? -1.f : 1.f; p.pivot[0] = sg * float(xf - .02); p.pivot[1] = float(.5 * (lo.y + hi.y)); p.pivot[2] = float(zf - .02); const V ax = unit(V{-.06 * sg, 1, -.05}); p.axis[0] = float(ax.x); p.axis[1] = float(ax.y); p.axis[2] = float(ax.z); p.openAngle = -1.10f * sg; }
    }
    auto box = [&](const std::string& n, V& lo, V& hi) { lo = {9, 9, 9}; hi = {-9, -9, -9}; for (auto& p : c.out.parts) if (p.name == n) for (auto& v : p.verts) { lo.y = std::min(lo.y, double(v.pos[1])); hi.y = std::max(hi.y, double(v.pos[1])); lo.z = std::min(lo.z, double(v.pos[2])); hi.z = std::max(hi.z, double(v.pos[2])); } return hi.y > lo.y; };
    V lo, hi; if (box("Hood", lo, hi)) { Part& p = c.part("Hood"); p.pivot[0] = 0; p.pivot[1] = float(hi.y - .02); p.pivot[2] = float(lo.z + .01); p.axis[0] = 1; p.axis[1] = p.axis[2] = 0; p.openAngle = -.95f; }
    for (const char* n : {"Tailgate", "Trunk_Lid", "Engine_Cover"}) if (box(n, lo, hi)) { Part& p = c.part(n); p.pivot[0] = 0; p.pivot[1] = float(hi.y - .015); p.pivot[2] = float(hi.z - .02); p.axis[0] = 1; p.axis[1] = p.axis[2] = 0; p.openAngle = 1.10f; }
    // whatever else sits on the lid, the bonnet or a door turns with it
    for (auto* it : c.all("mente")) for (auto& p : c.out.parts) { const bool L = p.name == it->name + "_L", R = p.name == it->name + "_R"; if ((p.name != it->name && !L && !R) || ((L || R) && p.openAngle == 0)) continue; const float sg = R ? -1.f : 1.f; if (it->has("pivot")) { p.pivot[0] = sg * float(it->num("pivot", 0)); p.pivot[1] = float(it->num("pivot", 0, 1)); p.pivot[2] = float(it->num("pivot", 0, 2)); } if (it->has("eksen")) { const V a = unit(V{sg * it->num("eksen", 0), it->num("eksen", 1, 1), it->num("eksen", 0, 2)}); p.axis[0] = float(a.x); p.axis[1] = float(a.y); p.axis[2] = float(a.z); } if (it->has("aci")) p.openAngle = float((L || R ? sg : 1.f) * it->num("aci", 1)); }
    for (auto* it : c.all("bagaj_agzi")) bootMouth(c, *it);
    for (auto* it : c.all("amortisor")) gasStrut(c, *it);      // they need to know how the lid turns
    for (auto& p : c.out.parts) { const Part* lead = nullptr; for (auto& q : c.out.parts) if (&q != &p && q.kind == p.kind && q.openAngle != 0 && ((p.kind == PK_TRUNK && (q.name == "Tailgate" || q.name == "Trunk_Lid" || q.name == "Engine_Cover")) || (p.kind == PK_HOOD && q.name == "Hood"))) { lead = &q; break; } if (lead && p.openAngle == 0) { std::copy(lead->pivot, lead->pivot + 3, p.pivot); std::copy(lead->axis, lead->axis + 3, p.axis); p.openAngle = lead->openAngle; } }
}
}  // namespace vg::hand
