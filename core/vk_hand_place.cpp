// vk_hand_place.cpp - where things go: places and lines on the surfaces of a page, and which part of the car they belong to
#include "vk_hand.h"
#include <algorithm>
#include <cmath>

namespace vg::hand {
Net& sheetOf(Car& c, const std::string& name) { auto f = c.net.find(name); if (f == c.net.end() || !f->second.nu) { auto d = c.D.sheet.find(name); if (d != c.D.sheet.end() && d->second.at.size() > 1) c.net[name] = weave(d->second, &c.row[name]); } return c.net[name]; }
double rowAt(const Car& c, const std::string& net, double t) { auto r = c.row.find(net); if (r == c.row.end() || r->second.empty()) return 0; const auto& w = r->second; const double x = std::min(double(w.size() - 1), std::max(0.0, t)); const size_t i = std::min(w.size() - 1, size_t(x)); return i + 1 < w.size() ? mix(w[i], w[i + 1], x - double(i)) : w[i]; }
V onNet(Car& c, const std::string& net, double s, double t, double lift, V* nrm) { const Net& n = sheetOf(c, net); if (!n.nu) return {}; const double u = std::fabs(s) * (n.nu - 1), v = rowAt(c, net, std::fabs(t)); V p = n.at(u, v), N = n.normal(u, v); p = p + N * lift; if (s < 0 || t < 0) { p.x = -p.x; N.x = -N.x; } if (nrm) *nrm = N; return p; }

double stationAt(Car& c, const std::string& net, char axis, double want, double t) {      // where along a drawn sheet x (or z) is `want`, on the row of feature t
    const Net& n = sheetOf(c, net); const double v = rowAt(c, net, t); auto f = [&](double u) { const V p = n.at(u, v); return axis == 'x' ? p.x : axis == 'y' ? p.y : p.z; }; const int N = 4 * (n.nu - 1); double best = 0, off = 1e9; for (int i = 0; i < N; ++i) { double a = i / 4.0, b = (i + 1) / 4.0; const double fa = f(a) - want, fb = f(b) - want; if (std::fabs(fa) < off) { off = std::fabs(fa); best = a; } if (std::fabs(fb) < off) { off = std::fabs(fb); best = b; } if (fa * fb > 0) continue; for (int k = 0; k < 40; ++k) { const double m = .5 * (a + b); if ((f(m) - want) * fa > 0) a = m; else b = m; } return .5 * (a + b) / (n.nu - 1); } return best / (n.nu - 1); }
std::vector<double> onSheet(Car& c, const Item& it, std::vector<double> p, std::string& net) {      // agx= / agz= places: the first number is x (or z) itself
    for (const char* k : {"agx", "agz", "agy"}) if (it.has(k)) { net = it.str(k); if (p.size() > 1 && sheetOf(c, net).nu) { const Net& w = sheetOf(c, net); double left = 0; for (const V& q : w.P) left = std::min(left, q.x); const bool neg = k[2] == 'x' && p[0] < 0 && left > -.02;      // a sheet drawn across the middle knows its own right side
            const double s = stationAt(c, net, k[2], neg ? -p[0] : p[0], std::fabs(p[1])); p[0] = neg ? -std::max(s, 1e-9) : s; } return p; } net = it.str("ag"); return p; }

bool spot(Car& c, const Item& it, const std::vector<double>& p0, Spot& s) {
    std::string sheet; const std::vector<double> p = onSheet(c, it, p0, sheet); const bool drawnOn = it.has("ag") || it.has("agx") || it.has("agz") || it.has("agy");
    if (drawnOn) { if (p.size() < 2) { c.fail(it, "s t gerekir"); return false; } if (!sheetOf(c, sheet).nu) { c.fail(it, "yüzey yok: " + sheet); return false; } s.o = onNet(c, sheet, p[0], p[1], p.size() > 2 ? p[2] : 0, &s.n); }
    else if (it.has("net") || it.has("bak")) {
        const std::string view = it.str("bak", "yan"); const Net& n = c.skinOf(it.str("net", "tekne")); if (!n.nu || p.size() < 2) { c.fail(it, "yer yüzeyde değil"); return false; } Item one; const bool other = p[0] < 0 && (view == "on" || view == "arka" || view == "ust" || view == "alt"); one.pt = {{other ? -p[0] : p[0], p[1]}}; const P2v q = drawn(c, n, one, view, .01); if (q.empty()) { c.fail(it, "yer yüzeyde değil: " + std::to_string(p[0]) + " " + std::to_string(p[1])); return false; }
        s.n = n.normal(q[0].x, q[0].y); s.o = n.at(q[0].x, q[0].y) + s.n * (p.size() > 2 ? p[2] : 0); if (other) { s.o.x = -s.o.x; s.n.x = -s.n.x; }
    } else { if (p.size() < 3) { c.fail(it, "x y z gerekir"); return false; } s.o = {p[0], p[1], p[2]}; s.n = {0, 0, 1}; }
    if (it.has("yon")) s.n = unit(V{it.num("yon", 0) * (it.has("aynayon") && s.o.x < 0 ? -1 : 1), it.num("yon", 0, 1), it.num("yon", 1, 2)});
    V u = it.has("ust") ? V{it.num("ust", 0), it.num("ust", 1, 1), it.num("ust", 0, 2)} : std::fabs(s.n.y) > .82 ? V{0, 0, s.n.y > 0 ? 1.0 : -1.0} : V{0, 1, 0}; u = unit(u - s.n * dot(u, s.n)); V a = cross(u, s.n); if (it.has("don")) { const double w = it.num("don", 0) * PI / 180, cs = std::cos(w), sn = std::sin(w); const V u2 = u * cs - a * sn; a = a * cs + u * sn; u = u2; }
    s.up = u; const V o = s.o, N = s.n; s.ch = [o, a, u, N](double x, double y, double z) { return o + a * x + u * y + N * z; }; return true;
}
bool pairLike(const std::string& p) { for (const char* k : {"Door_", "Fender", "Quarter", "Mirror", "Wheelhouse", "Sill"}) if (p.rfind(k, 0) == 0) return true; return false; }
void emit(Car& c, const Item& it, const char* def, const Msh& m, double cr, float rg) {
    if (m.F.empty()) return; std::string p = it.str("parca", def); const bool one = it.has("sol"), right = it.has("sag"); const int k = kindOf(p); const float r = rg >= 0 ? rg : regionOf(p);
    if (one || right) { if (pairLike(p)) p += right ? "_R" : "_L"; put(c.part(p, k), m, cr, right, r); } else if (it.has("iki") || pairLike(p)) go(c, pairLike(p), p, m, cr, k, r); else put(c.part(p, k), m, cr, false, r);
}
void emit(Car& c, const Item& it, const char* def, const Skin& s, int mat, float rg) {
    if (s.F.empty()) return; std::string p = it.str("parca", def); const int k = kindOf(p); const float r = rg >= 0 ? rg : regionOf(p); if (it.has("sol") || it.has("sag")) { const bool right = it.has("sag"); if (pairLike(p)) p += right ? "_R" : "_L"; net::put(c.part(p, k), s, mat, right, r); } else if (it.has("iki") || pairLike(p)) go(c, pairLike(p), p, s, mat, k, r); else net::put(c.part(p, k), s, mat, false, r);
}
const Face* fieldAt(Car& c, const Item& it, const std::vector<double>& p, const std::string& name, const std::string& view, P2* w) {
    auto f = c.field.find(name); if (f == c.field.end()) { c.fail(it, "bu yüzeyde kesim yok"); return nullptr; } Item one; one.pt = {p}; const P2v at = drawn(c, c.net[name], one, view, .01); if (at.empty()) { c.fail(it, "nokta yüzeyde değil: " + std::to_string(p[0]) + " " + std::to_string(p[1])); return nullptr; }
    if (w) *w = at[0]; for (auto& q : f->second) if (q.holds(at[0])) return &q; c.fail(it, "alan yok"); return nullptr;
}
bool runOn(Car& c, const Item& it, P2v& uv, const Net** np) {
    if (it.has("cizgi")) { const Curve* k = c.line(it.str("cizgi")); if (!k) { c.fail(it, "çizgi yok: " + it.str("cizgi")); return false; } uv = k->uv; if (k->closed && !uv.empty()) uv.push_back(uv.front()); *np = &c.net[k->net.substr(0, k->net.find('+'))]; }
    else if (it.has("ag") || it.has("agx") || it.has("agz") || it.has("agy")) { std::string sheet; Item pl = it; for (auto& p : pl.pt) p = onSheet(c, it, p, sheet); if (sheet.empty()) onSheet(c, it, {}, sheet); const Net& n = sheetOf(c, sheet); if (!n.nu) { c.fail(it, "yüzey yok: " + sheet); return false; } *np = &n; if (it.has("hat")) { int r = -1; { char* end = nullptr; const std::string h = it.str("hat"); const double v = std::strtod(h.c_str(), &end); if (end && !*end) r = int(std::lround(rowAt(c, sheet, v))); else r = c.row1(sheet, h); } if (r < 0) { c.fail(it, "hat yok: " + it.str("hat")); return false; } const double a = it.num("s", 0), b = it.num("s", 1, 1); uv.clear(); for (int i = 0; i <= 200; ++i) uv.push_back({mix(a, b, i / 200.0) * (n.nu - 1), double(r)}); } else { std::vector<V> k; for (auto& p : pl.pt) k.push_back({std::fabs(p[0]) * (n.nu - 1), rowAt(c, sheet, p[1]), 0}); if (k.size() < 2) { c.fail(it, "iki nokta gerekir"); return false; } uv.clear(); if (it.has("duz")) { for (auto& q : k) uv.push_back({q.x, q.y}); } else { Line l; l.build(k, it.has("ayna0"), it.has("ayna1")); for (int i = 0; i <= 160; ++i) { const V q = l.at(l.end() * i / 160); uv.push_back({std::min(double(n.nu - 1), std::max(0.0, q.x)), std::min(double(n.nv - 1), std::max(0.0, q.y))}); } } } }
    else { const Net& n = c.skinOf(it.str("net", "tekne")); if (!n.nu) { c.fail(it, "yüzey yok"); return false; } *np = &n; uv = drawn(c, n, it, it.str("bak", "yan"), .010); }
    if (uv.size() < 2) { c.fail(it, "çizgi yüzeye düşmüyor"); return false; } const Net& n = **np;
    for (const char* e : {"bas", "son"}) if (it.has(e)) { const Curve* k = c.line(it.str(e)); double a, b; if (!k || !meet(uv, k->uv, &a, &b, e[0] == 's')) { c.fail(it, std::string(e) + " çizgisi kesmiyor"); return false; } uv = e[0] == 'b' ? part(uv, a, double(uv.size() - 1)) : part(uv, 0, a); }
    for (const char* e : {"z", "x", "y"}) if (it.has(e)) { const double a = std::min(it.num(e, 0), it.num(e, 0, 1)), b = std::max(it.num(e, 0), it.num(e, 0, 1)); uv = drapeStep(n, uv, .012); P2v best, cur; auto val = [&](P2 q) { const V p = n.at(q.x, q.y); return e[0] == 'z' ? p.z : e[0] == 'x' ? p.x : p.y; }; for (size_t i = 0; i < uv.size(); ++i) { const double v = val(uv[i]); const bool in = v >= a && v <= b; if (in) { if (cur.empty() && i) { const double w = val(uv[i - 1]), lim = w < a ? a : b; cur.push_back(mix(uv[i - 1], uv[i], clamp01((lim - w) / (v - w + 1e-15)))); } cur.push_back(uv[i]); } if (!in || i + 1 == uv.size()) { if (!in && !cur.empty()) { const double w = val(uv[i - 1]), lim = v < a ? a : b; cur.push_back(mix(uv[i - 1], uv[i], clamp01((lim - w) / (v - w + 1e-15)))); } if (cur.size() > best.size()) best = cur; cur.clear(); } } uv = best; }
    if (const double pay = it.num("pay", 0)) uv = shift(n, drapeStep(n, uv, .010), pay); if (uv.size() < 2) { c.fail(it, "çizgi boş kaldı"); return false; } return true;
}
}  // namespace vg::hand
