// vk_hand_optic.cpp - lamps as they were made before light guides: moulded lenses with pressed optics, square mirrors with a bulb in them.
// Both live inside a `lamba` (see vk_hand_lamp.cpp); places are s w d of its bed.
//
//   optik LAMP mal=MAT s=.03/.60 w=.08/.92 d=.004 [adim=.0055/.0055] [boy=.0014] [tip=piramit|yiv|yastik|duz] [dolu [kalin=.0034]] [pay=.0]
//          a field of pressed optics under the pane: small pyramids, upright flutes or cushions, `boy` high.
//          dolu: a closed slab of clear or tinted plastic (Lens_Clear, Lens_Red, Lens_Amber), smooth outside, the optics on its back, so light bends in it
//   aynali LAMP mal=Lamp_High en=w/h [kose=.008] [derin=.055] [odak=.024] [ayna=Lamp_Mirror] [halka=Lamp_Black] [cerceve=.004] [dilim=.012] [ampul=.0062] [isik=Lamp_DRL] [ampulsuz] [yon=x/y/z] : s w d | ...
//          a mirror cut square out of a paraboloid: flat walls above and below, bulb with its cap on two wires, `dilim`: upright facets, isik: a parking bulb low in the corner
//          izle[=.006]: its mouth follows the pane, this far behind it, where the nose bends away; the bowl leans back with it. Without it the mouth is flat
//   huzme LAMP mal=MAT [en=.012] [ayna=Tail_Chrome] : s w d r | ...       a bulb in a round bowl behind a tinted slab: what glows through a tail lamp
#include "vk_hand.h"
#include <algorithm>
#include <cmath>

namespace vg::hand {
namespace {
Chart aheadOf(V o, V ax) { ax = unit(ax); const V up = unit(V{0, 1, 0} - ax * ax.y), sd = cross(up, ax); return [=](double a, double b, double z) { return o + sd * a + up * b + ax * z; }; }
void give(Car& c, const Lamp& l, const std::string& name, const Msh& m, double crease) { if (m.F.empty()) return; double in = 9; for (auto& p : m.P) in = std::min(in, std::fabs(p.x)); go(c, l.two || in > .02, l.kind == PK_TRUNK ? "Trunk_" + name : name, m, crease, l.kind, l.rg); }
void outOf(Msh& m, size_t f0, const Bed& b) { double o = 0; V N; b.at(.5, .5, 0, &N); for (size_t f = f0; f < m.F.size(); ++f) { const V p = m.P[size_t(m.F[f][0])]; o += dot(cross(m.P[size_t(m.F[f][1])] - p, m.P[size_t(m.F[f][2])] - p), N); } if (o < 0) m.flip(f0); }
// how far a chart's plane has to go forwards (or back) at a, b to lie d behind the pane: solved on a grid, read off smoothly
struct Follow { std::vector<double> g; int nx = 17, ny = 9; double w = 1, h = 1; bool on = false; double out = 0;
    double node(int i, int j) const { return g[size_t(std::max(0, std::min(nx - 1, i)) * ny + std::max(0, std::min(ny - 1, j)))]; }
    double at(double a, double b) const { if (!on) return 0; const double x = std::max(0.0, std::min(nx - 1.0, (a / w + .5) * (nx - 1))), y = std::max(0.0, std::min(ny - 1.0, (b / h + .5) * (ny - 1))); const int i = std::min(nx - 2, int(x)), j = std::min(ny - 2, int(y)); const double u = x - i, v = y - j; auto cub = [](double p, double q, double r, double t, double k) { return q + .5 * k * (r - p + k * (2 * p - 5 * q + 4 * r - t + k * (3 * (q - r) + t - p))); }; double c[4]; for (int n = -1; n <= 2; ++n) c[n + 1] = cub(node(i - 1, j + n), node(i, j + n), node(i + 1, j + n), node(i + 2, j + n), u); return cub(c[0], c[1], c[2], c[3], v); } };
Follow follow(const Bed& B, const Chart& ch, double s0, double w0, double w, double h, double d) {
    Follow f; f.on = true; f.w = w; f.h = h; const V o = ch(0, 0, 0), S = ch(1, 0, 0) - o, U = ch(0, 1, 0) - o, A = ch(0, 0, 1) - o; f.g.resize(size_t(f.nx * f.ny));
    for (int i = 0; i < f.nx; ++i) for (int j = 0; j < f.ny; ++j) { const double a = w * (double(i) / (f.nx - 1) - .5), b = h * (double(j) / (f.ny - 1) - .5); double s = s0, q = w0; for (int k = 0; k < 14; ++k) { const V p = B.at(s, q, d) - o; const double e0 = a - dot(p, S), e1 = b - dot(p, U); if (std::hypot(e0, e1) < 1e-5) break; const double ds = s < .5 ? .03 : -.03, dq = q < .5 ? .06 : -.06; const V ps = (B.at(s + ds, q, d) - o - p) * (1 / ds), pq = (B.at(s, q + dq, d) - o - p) * (1 / dq); const double m00 = dot(ps, S), m01 = dot(pq, S), m10 = dot(ps, U), m11 = dot(pq, U), D = m00 * m11 - m01 * m10; if (std::fabs(D) < 1e-12) break; s = std::max(0.0, std::min(1.0, s + std::max(-.2, std::min(.2, (e0 * m11 - e1 * m01) / D)))); q = std::max(0.0, std::min(1.0, q + std::max(-.3, std::min(.3, (e1 * m00 - e0 * m10) / D)))); }
        const V p = B.at(s, q, d) - o; f.g[size_t(i * f.ny + j)] = dot(p, A); f.out = std::max(f.out, std::hypot(a - dot(p, S), b - dot(p, U))); }
    return f;
}
}  // namespace

void pressed(Car& c, Lamp& l, const Item& it) {
    const Bed& B = l.bed; const std::string mn = it.str("mal", l.front ? "Lens_Clear" : "Tail_Light"), tip = it.str("tip", "piramit"); const int mat = c.m(it, "mal", mn.c_str());
    const double s0 = it.num("s", .03), s1 = it.num("s", .97, 1), w0 = it.num("w", .06), w1 = it.num("w", .94, 1), d0 = it.num("d", .004), px = it.num("adim", .0055), py = it.num("adim", px, 1), hgt = it.num("boy", .0014), th = it.num("kalin", .0034); const bool solid = it.has("dolu");
    const V a = B.at(s0, .5, 0), b = B.at(s1, .5, 0); double L = 0; { V p = a; for (int i = 1; i <= 24; ++i) { const V q = B.at(mix(s0, s1, i / 24.0), .5, 0); L += len(q - p); p = q; } } (void)b;
    double W = 0; for (int i = 0; i <= 4; ++i) W = std::max(W, B.wide(mix(s0, s1, i / 4.0)) * (w1 - w0)); const double k = c.lod == 0 ? 1 : c.lod == 1 ? 2 : 4; const bool flat = c.lod > 1 || tip == "duz";
    const int sx = flat ? 1 : tip == "piramit" ? 2 : tip == "yiv" ? (c.lod ? 4 : 6) : (c.lod ? 3 : 4), sy = flat ? 1 : tip == "piramit" ? 2 : tip == "yiv" ? 1 : sx; const int NX = std::max(2, int(std::lround(L / (flat ? .03 : px * k)))), NY = std::max(1, int(std::lround(W / (flat || tip == "yiv" ? .02 : py * k))));
    const int nx = NX * sx + 1, ny = NY * sy + 1; Msh m;
    // height of the optics over a cell (x, y 0..1 in it)
    const auto form = [&](int i, int j) { if (flat) return 0.0; const double x = double(i % sx) / sx, y = double(j % sy) / sy; if (tip == "piramit") return (i % 2 && j % 2) ? 1.0 : 0.0; if (tip == "yiv") return std::sin(PI * x); return std::pow(std::max(0.0, std::sin(PI * x) * std::sin(PI * y)), .6); };
    const auto place = [&](int i, int j, double d) { return B.at(mix(s0, s1, double(i) / (nx - 1)), mix(w0, w1, double(j) / (ny - 1)), d); };
    if (!solid) {      // seen from outside: a sheet whose optics stand towards the pane
        sheet(m, nx, ny, [&](int i, int j) { return place(i, j, d0 + hgt * (1 - form(i, j))); }, [&](int, int) { return mat; }); outOf(m, 0, B);
        const int foot = c.mat(l.front ? "Lamp_Black" : "Tail_Frame"); const size_t f0 = m.F.size(); const int b0 = int(m.P.size()); std::vector<std::pair<int, int>> rim; for (int i = 0; i < nx; ++i) rim.push_back({i, 0}); for (int j = 1; j < ny; ++j) rim.push_back({nx - 1, j}); for (int i = nx - 2; i >= 0; --i) rim.push_back({i, ny - 1}); for (int j = ny - 2; j > 0; --j) rim.push_back({0, j});
        const int K = int(rim.size()); for (int q = 0; q < 2; ++q) for (auto& r : rim) m.v(place(r.first, r.second, d0 + hgt + (q ? .010 : 0))); V mid = place(nx / 2, ny / 2, d0 + hgt + .005); for (int q = 0; q < K; ++q) { const int p = (q + 1) % K; m.quad(b0 + q, b0 + p, b0 + K + p, b0 + K + q, foot); } for (size_t f = f0; f < m.F.size(); ++f) { auto& t = m.F[f]; const V p = m.P[size_t(t[0])]; if (dot(cross(m.P[size_t(t[1])] - p, m.P[size_t(t[2])] - p), p - mid) < 0) std::swap(t[1], t[2]); }
        give(c, l, mn, m, tip == "piramit" ? 8 : 34); return;
    }
    const int b0 = 0; for (int q = 0; q < 2; ++q) for (int i = 0; i < nx; ++i) for (int j = 0; j < ny; ++j) m.v(place(i, j, q ? d0 + th + hgt * form(i, j) : d0)); const int S = nx * ny;
    for (int q = 0; q < 2; ++q) for (int i = 0; i + 1 < nx; ++i) for (int j = 0; j + 1 < ny; ++j) { const int p = b0 + q * S + i * ny + j; if (q) { if (((i % 2) ^ (j % 2)) != 0) { m.tri(p, p + ny, p + 1, mat); m.tri(p + 1, p + ny, p + ny + 1, mat); } else { m.tri(p, p + ny + 1, p + 1, mat); m.tri(p, p + ny, p + ny + 1, mat); } } else m.quad(p, p + 1, p + ny + 1, p + ny, mat); }
    for (int i = 0; i + 1 < nx; ++i) for (int j : {0, ny - 1}) { const int p = i * ny + j; if (j) m.quad(p, p + S, p + S + ny, p + ny, mat); else m.quad(p, p + ny, p + S + ny, p + S, mat); } for (int j = 0; j + 1 < ny; ++j) for (int i : {0, nx - 1}) { const int p = i * ny + j; if (i) m.quad(p, p + 1, p + S + 1, p + S, mat); else m.quad(p, p + S, p + S + 1, p + 1, mat); }
    m.outward(0); give(c, l, (l.front ? "Headlamp_" : "Taillamp_") + std::string("Lens"), m, tip == "piramit" ? 8 : 34);
}

void squareMirror(Car& c, Lamp& l, const Item& it) {
    const std::string mn = it.str("mal", l.front ? "Lamp_High" : "Tail_Brake"); const int lit = c.m(it, "mal", mn.c_str()), mirror = c.m(it, "ayna", "Lamp_Mirror"), ring = c.m(it, "halka", "Lamp_Black"), chrome = c.mat("Lamp_Chrome"), black = c.mat("Lamp_Black");
    const double w = it.num("en", .12), h = it.num("en", .10, 1), R = std::min(it.num("kose", .008), .49 * std::min(w, h)), D = it.num("derin", .055), f4 = 4 * it.num("odak", .024), fr = it.num("cerceve", .004), cut = it.num("dilim", 0), b = it.num("ampul", .0062); const V ax = it.has("yon") ? V{it.num("yon", 0), it.num("yon", 0, 1), it.num("yon", 1, 2)} : V{.04, .01, l.front ? 1.0 : -1.0};
    Msh m, g, park; const int n = c.lod == 0 ? 10 : c.lod == 1 ? 5 : 2;
    for (auto& p : it.pt) { const Chart ch = aheadOf(l.bed.at(p[0], p[1], p.size() > 2 ? p[2] : .008), ax); Follow fw; if (it.has("izle")) { fw = follow(l.bed, ch, p[0], p[1], w + 2 * fr, h + 2 * fr, (it.str("izle") == "1" || it.str("izle").empty() ? .006 : it.num("izle", .006)) + .0006); if (fw.out > .0025) c.fail(it, "ağzı lambanın dışına taşıyor: " + std::to_string(fw.out * 1000) + " mm " + std::to_string(l.bed.wide(p[0])) + " " + std::to_string(l.bed.L)); } const Chart rim = fw.on ? Chart([=](double a, double b2, double z) { return ch(a, b2, z + fw.at(a, b2)); }) : ch; const auto o = rrect(w, h, R, n); std::vector<P2> e; for (size_t i = 0; i < o.size(); ++i) { const P2 q = o[i], r = o[(i + 1) % o.size()]; const int K = std::max(1, int(len(r - q) / (c.lod == 0 ? .0035 : .012))); for (int k = 0; k < K; ++k) e.push_back(mix(q, r, double(k) / K)); }
        const int N = int(e.size()), J = c.lod == 0 ? 26 : c.lod == 1 ? 10 : 4; const double hole = b * 1.7; const auto lean = [&](P2 q) { return fw.on ? fw.at(q.x, q.y) * ramp(.10, 1, std::max(std::fabs(q.x) / (.5 * w), std::fabs(q.y) / (.5 * h))) : 0.0; }; const auto deep = [&](P2 q) { double x = q.x; double z = -D + (x * x + q.y * q.y) / f4; if (cut > 0 && c.lod < 2) z += .055 * cut * (std::fabs(std::sin(PI * x / cut)) - .6) * ramp(hole, 3 * hole, std::hypot(q.x, q.y)); return std::min(-.0015, z) + lean(q); };
        const int b0 = int(m.P.size()); const size_t f0 = m.F.size(); for (int j = 0; j <= J; ++j) { const double t = double(j) / J; for (auto& q : e) { const double r = std::hypot(q.x, q.y), s = mix(hole / r, 1, t); m.v(ch(q.x * s, q.y * s, deep({q.x * s, q.y * s}))); } } for (auto& q : e) m.v(rim(q.x, q.y, -.0012));
        for (int j = 0; j <= J; ++j) for (int i = 0; i < N; ++i) { const int k = (i + 1) % N, r = b0 + j * N; m.quad(r + i, r + k, r + N + k, r + N + i, mirror); } { double s = 0; const V mid = ch(0, 0, .2); for (size_t f = f0; f < m.F.size(); ++f) { const V q = m.P[size_t(m.F[f][0])]; s += dot(cross(m.P[size_t(m.F[f][1])] - q, m.P[size_t(m.F[f][2])] - q), mid - q); } if (s < 0) m.flip(f0); }
        if (c.lod < 3) {      // the outside of the bowl: seen from beside through a lens that runs round the corner
            const size_t f1 = m.F.size(); const int b1 = int(m.P.size()), R0 = std::max(1, J / 2), Q = 4; for (int j = 0; j <= Q; ++j) { const double t = mix(double(R0) / J, 1, double(j) / Q); for (auto& q : e) { const double r = std::hypot(q.x, q.y), k = mix(hole / r, 1, t), g2 = (r * k + .0014) / r; m.v(ch(q.x * g2, q.y * g2, deep({q.x * k, q.y * k}) - .0010)); } } for (auto& q : e) { const double r = std::hypot(q.x, q.y); m.v(rim(q.x * (1 + .0014 / r), q.y * (1 + .0014 / r), -.0016)); }
            for (int j = 0; j <= Q; ++j) for (int i = 0; i < N; ++i) { const int k = (i + 1) % N, r = b1 + j * N; m.quad(r + i, r + k, r + N + k, r + N + i, black); } double s = 0; const V mid = ch(0, 0, .2); for (size_t f = f1; f < m.F.size(); ++f) { const V q = m.P[size_t(m.F[f][0])]; s += dot(cross(m.P[size_t(m.F[f][1])] - q, m.P[size_t(m.F[f][2])] - q), mid - q); } if (s > 0) m.flip(f1); }
        if (fr > 0 && !fw.on) bezel(m, ch, rrect(w + 2 * fr, h + 2 * fr, R + fr, n), o, -.020, .0006, -.0016, .0012, ring, ring, false);
        else if (fr > 0) { const auto big = rrect(w + 2 * fr, h + 2 * fr, R + fr, n); std::vector<P2> a2, b2; for (size_t i = 0; i < o.size(); ++i) { const size_t j = (i + 1) % o.size(); const int K = std::max(1, int(len(o[j] - o[i]) / (c.lod == 0 ? .006 : .015))); for (int k = 0; k < K; ++k) { a2.push_back(mix(big[i], big[j], double(k) / K)); b2.push_back(mix(o[i], o[j], double(k) / K)); } } bezel(m, rim, a2, b2, -.014, .0006, -.0016, .0012, ring, ring, false); }
        if (it.has("ampulsuz")) continue;
        // socket, bulb, the cap before it on two wires
        const int sg = c.seg(24, 8); turned(m, ch, {{hole * 1.02, -D - .004}, {hole * 1.02, -D + .003}, {b * 1.1, -D + .005}, {b * .9, -D + .012}}, sg, {black, chrome, chrome}, false); const double z0 = -D + .012, z1 = z0 + .024; std::vector<P2> pr{{b * .72, z0 - .002}, {b * .72, z1 - b}}; for (int i = 1; i <= 7; ++i) { const double a = .5 * PI * i / 7; pr.push_back({b * .72 * std::cos(a), z1 - b + b * std::sin(a)}); } pr.back().x = 0; turned(g, ch, pr, sg, {lit}, false);
        if (l.front && c.lod < 2) { std::vector<P2> cap{{b * 1.02, z1 - .010}, {b * 1.10, z1 - .010}, {b * 1.12, z1 + .001}}; for (int i = 1; i <= 7; ++i) { const double a = .5 * PI * i / 7; cap.push_back({b * 1.12 * std::cos(a), z1 + .001 + .0045 * std::sin(a)}); } cap.back().x = 0; turned(m, ch, cap, sg, {chrome}, false); for (int s = -1; s <= 1; s += 2) tube(m, {ch(s * b * 1.10, 0, z1 - .008), ch(s * b * 1.5, 0, z0 + .004), ch(s * b * 1.45, 0, -D + .001)}, .0007, 6, chrome); }
        if (it.has("isik")) { const P2 q{.30 * w * (p.size() > 3 ? p[3] : 1), -.34 * h}; const double z = deep(q), r = .0048; const Chart k = shifted(ch, q.x, q.y, z); turned(m, k, {{r * 1.7, -.006}, {r * 1.7, .0010}, {r * 1.2, .0030}, {r, .0032}}, c.seg(18, 7), {chrome}, false); std::vector<P2> d; for (int i = 0; i <= 6; ++i) { const double a = .5 * PI * i / 6; d.push_back({r * std::cos(a), .0032 + 1.7 * r * std::sin(a)}); } d.back().x = 0; turned(park, k, d, c.seg(18, 7), {c.m(it, "isik", "Lamp_DRL")}, false); } }
    give(c, l, (l.front ? "Headlamp" : "Taillamp") + std::string("_Housing"), m, 32); give(c, l, mn, g, 50); give(c, l, it.str("isik", "Lamp_DRL"), park, 50);
}

void bowlLight(Car& c, Lamp& l, const Item& it) {
    const std::string mn = it.str("mal", l.front ? "Lamp_Turn_Front" : "Tail_Light"); const int lit = c.m(it, "mal", mn.c_str()), chrome = c.m(it, "ayna", l.front ? "Lamp_Chrome" : "Tail_Chrome"); Msh m, g; const int sg = c.seg(40, 10);
    for (auto& p : it.pt) { V N; const V o = l.bed.at(p[0], p[1], p.size() > 2 ? p[2] : .03, &N); const double r = p.size() > 3 ? p[3] : it.num("r", .030), e = it.num("en", .34 * r); const Chart ch = aheadOf(o, N); std::vector<P2> pr; const int K = c.lod < 2 ? 10 : 4; for (int i = 0; i <= K; ++i) { const double t = 1 - double(i) / K; pr.push_back({mix(e * .8, r, t), .55 * r * t * t}); } pr.push_back({0, -.001}); turned(m, ch, pr, sg, {chrome}, false);
        std::vector<P2> d; for (int i = 0; i <= 7; ++i) { const double a = .5 * PI * i / 7; d.push_back({e * std::cos(a), .10 * r + e * 1.2 * std::sin(a)}); } d.insert(d.begin(), {e * .8, -.002}); d.back().x = 0; turned(g, ch, d, c.seg(24, 8), {lit}, false); }
    give(c, l, (l.front ? "Headlamp" : "Taillamp") + std::string("_Housing"), m, 40); give(c, l, mn, g, 50);
}
}  // namespace vg::hand
