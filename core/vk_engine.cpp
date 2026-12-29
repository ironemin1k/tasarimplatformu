// vk_engine.cpp - engine bay and load space (see vk_engine.h).
//
// Every item asks the car how much height there is above its own footprint, so nothing ever reaches the bonnet.
#include "vk_engine.h"
#include "vk_bodyaux.h"
#include "vk_cabin_mesh.h"
#include <cmath>

namespace vg::gen {
using namespace cab;

void addEngineMaterials(std::vector<Material>& mats) {
    Material b{};
    for (auto& m : mats) if (m.name == "Dash_Soft") b = m;
    if (b.name.empty()) return;
    auto add = [&](const char* n, float r, float g, float bl, float metal, float rough, float cc = 0) {
        Material m = b; m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = bl; m.metallic = metal; m.roughness = rough; m.clearcoat = cc; m.clearcoatRoughness = 0.08f;
        mats.push_back(m);
    };
    add("Eng_Cast", 0.40f, 0.40f, 0.41f, 0.9f, 0.46f);
    add("Eng_Plastic", 0.022f, 0.022f, 0.024f, 0, 0.52f);
    add("Eng_Red", 0.40f, 0.018f, 0.012f, 0.1f, 0.42f, 0.4f);
    add("Eng_Tank", 0.60f, 0.58f, 0.50f, 0, 0.36f);
    add("Eng_Yellow", 0.72f, 0.46f, 0.02f, 0, 0.45f);
    add("Eng_Blue", 0.02f, 0.10f, 0.38f, 0, 0.45f);
    add("Eng_Steel", 0.55f, 0.55f, 0.56f, 1, 0.34f);
}

int engineOf(int style, int choice) {
    static const int own[BODY_STYLE_COUNT + 1] = {0, 1, 2, 3, 4, 0, 2, 1, 5, 0, 0, 2};      // sedan, fastback, coupe, mid-engined, hatch, suv, off-roader, rear-engined, wagon, van, pickup
    return choice > 0 ? std::min(choice - 1, 5) : own[style > 0 && style <= BODY_STYLE_COUNT ? style : 0];
}

namespace {
enum Kind { EN_CLASSIC, EN_MODERN, EN_SPORT, EN_UPRIGHT };

// outline of the bonnet or boot lid seen from above
struct Lid {
    double z0 = 1e9, z1 = -1e9; std::vector<double> front, back, side;      // foremost and rearmost z over |x| in 2 cm steps; widest |x| over z
    Lid(const HalfMesh& hm, int lab) {
        for (size_t t = 0; t < hm.T.size(); ++t) if (hm.L[t] == lab) for (int q : hm.T[t]) z0 = std::min(z0, hm.P[size_t(q)].z), z1 = std::max(z1, hm.P[size_t(q)].z);
        if (z1 < z0) return;
        front.assign(64, -1e9); back.assign(64, 1e9); side.assign(size_t((z1 - z0) / 0.02) + 2, 0);
        for (size_t t = 0; t < hm.T.size(); ++t) if (hm.L[t] == lab) for (int k = 0; k < 3; ++k) for (int e = 0; e <= 4; ++e) {
            const auto &A = hm.P[size_t(hm.T[t][size_t(k)])], &C = hm.P[size_t(hm.T[t][size_t((k + 1) % 3)])]; double w = 0.25 * e, x = mix(A.x, C.x, w), z = mix(A.z, C.z, w);
            size_t q = std::min<size_t>(63, size_t(std::max(0.0, x) / 0.02)); front[q] = std::max(front[q], z); back[q] = std::min(back[q], z); double& s = side[std::min(side.size() - 1, size_t((z - z0) / 0.02))]; s = std::max(s, x);
        }
        for (size_t i = 1; i < front.size(); ++i) if (front[i] < -1e8) front[i] = front[i - 1], back[i] = back[i - 1];
        for (size_t i = 1; i < side.size(); ++i) if (side[i] <= 0) side[i] = side[i - 1];
    }
    static double at(const std::vector<double>& t, double u) { u = std::min(std::max(u, 0.0), double(t.size()) - 1.001); size_t i = size_t(u); return mix(t[i], t[i + 1], u - double(i)); }
    double zf(double x) const { return at(front, std::fabs(x) / 0.02 - 0.5); }
    double zb(double x) const { return at(back, std::fabs(x) / 0.02 - 0.5); }
    double xs(double z) const { return at(side, (z - z0) / 0.02 - 0.5); }
};

// the height of the skin above one end of the car, read off a grid: the pieces ask for it tens of thousands of times
struct Roof {
    static constexpr double S = 0.02; double z0 = 0; int nx = 0, nz = 0; std::vector<double> h;
    Roof(const Body& b, double za, double zb) : z0(za) {
        nx = int(1.10 / S) + 2; nz = std::max(2, int((zb - za) / S) + 2); h.resize(size_t(nx) * size_t(nz));
        parallelTasks(nz, [&](int j) {
            std::vector<double> x(static_cast<size_t>(nx)), z(static_cast<size_t>(nx), z0 + S * j);
            for (int i = 0; i < nx; ++i) x[size_t(i)] = S * i;
            b.top_y(x.data(), z.data(), h.data() + size_t(j) * size_t(nx), size_t(nx));
        });
    }
    Roof(const std::function<double(double, double)>& top, double za, double zb) : z0(za) {      // any other skin
        nx = int(1.10 / S) + 2; nz = std::max(2, int((zb - za) / S) + 2); h.resize(size_t(nx) * size_t(nz)); for (int j = 0; j < nz; ++j) for (int i = 0; i < nx; ++i) h[size_t(j) * size_t(nx) + size_t(i)] = top(S * i, z0 + S * j);
    }
    double operator()(double x, double z) const {
        double u = std::min(std::fabs(x) / S, nx - 1.001), v = std::min(std::max((z - z0) / S, 0.0), nz - 1.001); size_t i = size_t(u), j = size_t(v), n = size_t(nx);
        return mix(mix(h[j * n + i], h[j * n + i + 1], u - double(i)), mix(h[(j + 1) * n + i], h[(j + 1) * n + i + 1], u - double(i)), v - double(j));
    }
};

struct Bay {
    const Body* b; const Design* d; const Roof& roof;
    TubDims t; double dir;               // dir +1: bulkhead behind the engine, -1: engine behind the cabin
    double z0, len;                      // bulkhead, usable length
    double lenB;                         // the same, for what stands beside the engine: ends where lamps narrow the bay
    double f; Kind kind; bool fine, brace;
    struct { int cast, plastic, red, tank, yellow, blue, steel, rubber, paint, metal, felt, orange, cover, sport; } m;      // sport: the covers of a sporty engine; cover: the moulded cover and the covers of the others, -1: as they are
    const char* word = "VALTORRE"; int layout = -1; bool across = false, turbo = false;      // set for a bay that belongs to no design
    double towC = 0, tow = 0; double edge(double c, double half) const { return tow > 0 && std::fabs(c - towC) < half + 0.15 ? t.xw - tow : t.xw; }      // where the wall stands beside a piece: strut towers reach into the bay
    int n(double k, int lo) const { return std::max(lo, int(std::lround(k / f))); }
    // an engine across the car: its own (across, along the crank) turned a quarter into the bay's (a, c)
    bool cross = false; double ax = 0, cx = 0, hwA = 0;
    P2 map(double a, double c) const { return cross ? P2{c - ax, cx - a} : P2{a, c}; }
    double half() const { if (hwA > 0) return hwA; double w = std::min(0.30, std::max(0.17, 0.54 * t.xw)); return t.xw - w < 0.12 ? std::min(0.30, t.xw - 0.055) : w; }      // half width of the engine
    double z(double c) const { return z0 + dir * c; }
    double top(double x, double zz) const { return roof(x, zz); }
    // height free above a footprint centred at (a, c)
    double room(double a, double c, double ha, double hc) const {
        double y = 1e9;
        for (int i = -1; i <= 1; ++i) for (int j = -2; j <= 2; ++j) { P2 q = map(a + i * ha, c + 0.5 * j * hc); y = std::min(y, top(q.x, z(q.y))); }
        return y - 0.052;
    }
    // (a to the viewer's right, b away from the viewer, h up): somebody bending over the bay from the open end
    Chart lie(double a, double c, double y) const {
        if (cross) return [=, B = *this](double u, double v, double h) { return B.at(a + u, y + h, c - v); };
        return [=, D = dir, Z = z(c)](double u, double v, double h) { return V{D * a + D * u, y + h, Z - D * v}; };
    }
    V at(double a, double y, double c) const { P2 q = map(a, c); return {dir * q.x, y, z(q.y)}; }
};

void cap(Msh& m, const Chart& c, double r, double h, int mat, int seg) {      // ribbed screw cap
    std::vector<P2> o; for (int i = 0; i < seg; ++i) { double t = 2 * PI * i / seg, q = r * (i % 2 ? 0.94 : 1.0); o.push_back({q * std::cos(t), q * std::sin(t)}); }
    plate(m, c, o, 0, h, 0.18 * r, 1, mat, mat);
    plate(m, shifted(c, 0, 0, h), rrect(1.3 * r, 0.32 * r, 0.12 * r, 1), 0, 0.22 * r, 0.05 * r, 1, mat, mat);
}

void hose(Msh& m, const Bay& B, const std::vector<V>& p, double r, int mat, int clampMat, bool ribs = false) {
    auto c = spline(p, B.n(ribs ? 14 : 8, 3));
    sweep(m, c, {0, 0, 0}, circle(r, B.n(14, 5)), [&](int i) { return ribs && B.fine && i > 2 && i + 3 < int(c.size()) ? 1 + 0.075 * (i % 2) : 1.0; }, mat, false, 1);
    if (!B.fine || clampMat < 0) return;
    for (int e = 0; e < 2; ++e) {
        size_t i = e ? c.size() - 2 : 1; V d = unit(c[i + 1 < c.size() ? i + 1 : i] - c[i - 1]);
        tube(m, {c[i] - d * 0.005, c[i] + d * 0.005}, r * 1.09, B.n(16, 6), clampMat, false, 1);
    }
}

struct Eng {
    bool ok = false, box = false, cross = false; int n = 4, banks = 1; const char* name = "";
    double L = 0, hw = 0, c0 = 0, c1 = 0, cm = 0, yT = 0, yB = 0;
    V thr{0, 0, 0}, thrDir{0, 0, 1}, neck{0, 0, 0};      // where the intake duct and the coolant hose meet the engine
};

// Layout, size and place of the engine. B becomes the engine's own frame (turned when it stands across the car).
Eng planEngine(Bay& B) {
    static const struct { int n, banks; bool box; const char* name; } kind[10] = {{4, 1, false, "16V"}, {6, 1, false, "24V"}, {6, 2, false, "V6"}, {8, 2, false, "V8"}, {12, 2, false, "V12"}, {6, 2, true, "B6"}, {3, 1, false, "12V"}, {5, 1, false, "20V"}, {10, 2, false, "V10"}, {4, 2, true, "B4"}};
    const std::string st = B.d ? B.d->style : std::string();
    BodyStyle bs; const int t = B.layout >= 0 ? std::min(B.layout, 9) : engineOf(body_style_from_name(st, bs) ? int(bs) + 1 : 0, B.d->engine);
    Eng e; e.n = kind[t].n; e.banks = kind[t].banks; e.box = kind[t].box; e.name = kind[t].name;
    const int per = e.n / e.banks; const double want = per * (e.box ? 0.112 : e.banks == 2 ? 0.106 : 0.098) + 0.10, xw = B.t.xw;
    e.hw = e.box ? std::min(0.36, xw - 0.06) : e.banks == 2 ? std::min(0.30, std::max(0.17, xw - 0.19)) : std::min(0.225, std::max(0.16, xw - 0.19));
    B.cross = B.dir > 0 && !e.box && per <= 5 && (B.d ? per <= 4 && (st == "hatch" || st == "van" || st == "wagon") : B.across) && want + (B.d ? 0.27 : 0.20) < 2 * xw && B.len > (B.d ? 0.52 : 0.46);
    e.cross = B.cross;
    if (B.cross) {
        e.hw = std::min(e.hw, 0.5 * (B.len - 0.20)); e.L = want; e.c0 = 0; e.c1 = e.L; e.cm = 0.5 * e.L;
        B.ax = e.cm + 0.045; B.cx = 0.06 + e.hw; B.hwA = 0.5 * e.L + 0.055;
    } else {
        const double room = (e.hw + 0.02 > B.t.lx ? B.lenB + 0.10 : B.len) - (B.dir > 0 ? 0.13 : 0.06), first = B.dir > 0 ? 0.085 : 0.035;
        e.L = std::min(want, room - first); e.c0 = first + (e.box && B.dir < 0 ? 0.9 : 0.30) * std::max(0.0, room - first - e.L); e.c1 = e.c0 + e.L; e.cm = 0.5 * (e.c0 + e.c1); B.hwA = std::min(e.hw, xw - 0.05);
    }
    if (e.L < 0.22 || e.hw < 0.14) return e;
    e.yB = B.t.ybot + 0.012;
    e.yT = std::min(B.room(0, e.cm, e.hw, 0.5 * e.L), B.t.ybot + (e.box ? 0.50 : 0.62)) - (B.brace && B.kind == EN_SPORT ? 0.030 : 0.0);
    if (B.dir < 0) e.yT = std::min(e.yT, B.t.ytop + (e.box ? 0.0 : 0.03));      // under the rear shelf
    if (e.yT - e.yB < 0.16) return e;
    e.ok = true;
    const double aP = e.box || e.banks == 2 ? 0.0 : -0.66 * e.hw;
    e.thr = B.at(aP, e.yT - (e.box ? 0.080 : 0.058), e.c1 + 0.012); e.thrDir = unit(B.at(aP, 0, 1) - B.at(aP, 0, 0));
    e.neck = B.cross ? B.at(-0.80 * e.hw, e.yT - 0.17, e.c1 - 0.10) : B.at(0.34 * e.hw, e.yT - 0.120, e.c1 + 0.004);
    return e;
}

void engineItself(const Bay& B, const Eng& e, Msh& m) {
    if (!e.ok) return;
    const double hw = e.hw, L = e.L, cm = e.cm, c0 = e.c0, c1 = e.c1, yT = e.yT, yB = e.yB;
    const int sg = B.n(3, 1), rs = B.n(4, 1), per = e.n / e.banks;
    const bool vee = e.banks == 2 && !e.box, sport = B.kind == EN_SPORT, bare = sport || B.kind == EN_CLASSIC;
    auto cyl = [&](int i) { return cm + ((i + 0.5) / per - 0.5) * L * 0.86; };
    auto block = [&](double w, double l, double y0, double y1) {
        plate(m, B.lie(0, cm, y0), rrect(w, l, 0.03, rs), 0, y1 - y0, 0.012, sg, B.m.cast, B.m.cast);
        if (!B.fine) return;
        for (int k = 0; k < 3; ++k) plate(m, B.lie(0, cm, y1 - 0.040 - 0.052 * k), rrect(w + 0.018, l + 0.018, 0.034, rs), 0, 0.009, 0.003, 1, B.m.cast, B.m.cast);
        for (int s = -1; s <= 1; s += 2) for (int i = 0; i < per; ++i) {      // ribs and core plugs of the casting
            Chart q = [=, &B](double u, double v, double h) { return B.at(s * (0.5 * w + h), y0 + 0.5 * (y1 - y0) + v, cyl(i) - s * u); };
            plate(m, q, circle(0.020, 16), -0.002, 0.004, 0.002, 1, B.m.steel, B.m.steel);
            plate(m, shifted(q, 0.42 * L / per, 0), rrect(0.008, 0.62 * (y1 - y0), 0.003, 1), -0.002, 0.009, 0.003, 1, B.m.cast, B.m.cast);
        }
    };
    // a cylinder head with its cover, leaning outwards by th; its own chart is returned for what bolts on
    auto head = [&](int s, double aH, double w, double th, double yTop, int coverMat, bool ribs) {
        const double hC = 0.078, co = std::cos(th), si = std::sin(th), yH = yTop - hC * co - 0.5 * w * si;
        Chart b = B.lie(s * aH, cm, yH), c = [=](double u, double v, double h) { return b(u * co + s * h * si, v, h * co - s * u * si); };
        plate(m, c, rrect(w * 0.94, L * 0.92, 0.018, rs), -0.075, 0.002, 0.004, 1, B.m.cast, B.m.cast);
        plate(m, c, rrect(w + 0.016, L * 0.93, 0.020, rs), 0, 0.014, 0.003, 1, B.m.cast, B.m.cast);
        plate(m, c, rrect(w, L * 0.905, 0.024, rs), 0.013, hC, 0.016, sg, coverMat, coverMat, 0.004, B.n(2, 0));
        if (B.fine) {
            for (int i = 0; i < 5; ++i) for (int q = -1; q <= 1; q += 2) plate(m, shifted(c, q * (0.5 * w + 0.001), (i / 4.0 - 0.5) * L * 0.80, 0.013), circle(0.0058, 6), 0, 0.007, 0.0012, 1, B.m.steel, B.m.steel);
            if (ribs) for (int q = -1; q <= 1; q += 2) for (int k = 0; k < 3; ++k) plate(m, shifted(c, q * w * (0.24 + 0.075 * k), 0, hC - 0.002), rrect(0.0055, L * 0.70, 0.0025, 1), 0, 0.0055, 0.0018, 1, B.m.steel, B.m.steel);
            for (int i = 0; i < per; ++i) {      // a coil on every plug, with its connector
                Chart q = shifted(c, 0, cm - cyl(i), hC - 0.002);
                plate(m, q, rrect(0.036, std::min(0.052, 0.52 * L / per), 0.007, 3), 0, 0.013, 0.004, 2, B.m.plastic, B.m.plastic);
                plate(m, shifted(q, -s * 0.026, 0), rrect(0.020, 0.018, 0.003, 1), 0.001, 0.011, 0.002, 1, B.m.plastic, B.m.plastic);
                plate(m, shifted(q, 0.010, 0.012, 0.012), circle(0.0045, 6), 0, 0.004, 0.001, 1, B.m.steel, B.m.steel);
            }
            tube(m, spline({c(-s * 0.036, -0.42 * L, hC + 0.003), c(-s * 0.036, 0, hC + 0.005), c(-s * 0.036, 0.40 * L, hC + 0.003), c(-s * 0.020, 0.46 * L, hC - 0.020)}, 8), 0.0055, 8, B.m.rubber);      // loom
        }
        if (s > 0) cap(m, shifted(c, 0.24 * w, L * 0.37, hC - 0.001), 0.021, 0.020, B.m.plastic, B.n(20, 8));
        return c;
    };
    // tubular manifold: one pipe per cylinder from the head down into a collector at the bulkhead end
    auto headers = [&](int s, double a0, double a1, double y0) {
        if (y0 - 0.17 < yB) return;
        const double yc = std::max(yB + 0.035, y0 - 0.20), r = 0.0165; const V col = B.at(s * a1, yc, c0 + 0.10 * L);
        for (int i = 0; i < per; ++i) {
            const double c = cyl(i);
            if (B.fine) { Chart q = [=, &B](double u, double v, double h) { return B.at(s * (a0 + h), y0 + v, c - s * u); }; plate(m, q, rrect(0.056, 0.046, 0.010, 2), -0.004, 0.006, 0.002, 1, B.m.steel, B.m.steel); }
            if (B.f < 3) tube(m, spline({B.at(s * (a0 - 0.004), y0, c), B.at(s * mix(a0, a1, 0.75), y0 - 0.010, c), B.at(s * a1, y0 - 0.065, c - 0.010), B.at(s * (a1 + 0.002), mix(y0 - 0.065, yc, 0.7), mix(c, c0 + 0.16 * L, 0.45)), col}, B.n(5, 2)), r, B.n(12, 5), B.m.steel);
        }
        tube(m, {col + unit(B.at(0, 0, 1) - B.at(0, 0, 0)) * 0.05, col, B.at(s * a1, yc - 0.015, c0 - 0.02)}, 0.029, B.n(16, 6), B.m.steel);
    };
    auto throttle = [&](double a, double y) {      // butterfly housing at the open end of the plenum
        Chart q = [=, &B](double u, double v, double h) { return B.at(a + u, y + v, c1 - 0.030 + h); };
        plate(m, q, rrect(0.082, 0.082, 0.016, rs), 0, 0.012, 0.003, 1, B.m.cast, B.m.cast);
        lathe(m, q, {{0.034, 0.010}, {0.034, 0.052}, {0.030, 0.054}, {0.028, 0.030}, {0, 0.029}}, B.n(22, 8), {B.m.cast, B.m.cast, B.m.cast, B.m.metal});
        if (B.fine) plate(m, shifted(q, 0.046, 0), rrect(0.026, 0.044, 0.006, 2), 0.012, 0.040, 0.005, 2, B.m.plastic, B.m.plastic);
    };
    if (e.box) {
        // flat engine: wide and low, a log with three runners a side, and the cooling fan facing the lid
        const double y1 = yB + 0.52 * (yT - yB);
        block(0.80 * hw, L * 0.94, yB, y1);
        for (int s = -1; s <= 1; s += 2) {
            Chart c = [=, &B](double u, double v, double h) { return B.at(s * (0.40 * hw + h), yB + 0.30 * (yT - yB) + v, cm - s * u); };
            plate(m, c, rrect(L * 0.90, 0.40 * (yT - yB), 0.018, rs), 0, 0.42 * hw, 0.006, 1, B.m.cast, B.m.cast);
            plate(m, c, rrect(L * 0.88, 0.37 * (yT - yB), 0.024, rs), 0.42 * hw, 0.56 * hw, 0.014, sg, sport ? B.m.sport : B.m.cast, sport ? B.m.sport : B.m.cast);
            if (B.fine) for (int k = 0; k < 6; ++k) plate(m, B.lie(s * (0.46 + 0.055 * k) * hw, cm, yB + 0.505 * (yT - yB)), rrect(0.0045, L * 0.86, 0.001, 1), -0.010, 0.012, 0.001, 1, B.m.cast, B.m.cast);
            const double aL = 0.40 * hw, yL = yT - 0.062;
            sweep(m, {B.at(s * aL, yL, c0 + 0.02), B.at(s * aL, yL, c0 + 0.035), B.at(s * aL, yL, c1 - 0.075), B.at(s * aL, yL, c1 - 0.055)}, {0, 1, 0}, circle(0.036, B.n(22, 8)), [](int i) { return i == 0 || i == 3 ? 0.82 : 1.0; }, B.m.cast);
            for (int i = 0; i < per; ++i) {
                double c = cyl(i) - 0.015; if (B.f > 3) break;
                tube(m, spline({B.at(s * (aL + 0.020), yL - 0.004, c), B.at(s * (aL + 0.075), yL - 0.010, c), B.at(s * 0.76 * hw, yL - 0.050, c), B.at(s * 0.78 * hw, y1 - 0.02, c)}, B.n(5, 2)), 0.0195, B.n(14, 6), B.m.cast);
                if (B.fine) tube(m, {B.at(s * (0.76 * hw + 0.004), yL - 0.075, c), B.at(s * (0.76 * hw + 0.005), yL - 0.090, c)}, 0.0235, 16, B.m.steel, false, 1);
            }
            tube(m, spline({B.at(s * (aL - 0.01), yL, c1 - 0.075), B.at(s * 0.20 * hw, yL - 0.004, c1 - 0.060), B.at(0, yL - 0.018, c1 - 0.045)}, B.n(6, 3)), 0.026, B.n(16, 6), B.m.cast);
        }
        throttle(0, yT - 0.080);
        const double rf = std::min(0.105, 0.46 * (yT - yB)), cf = c0 + 0.30 * L;      // the fan lies on top, blowing down over the cylinders
        Chart q = B.lie(0, cf, yT - 0.070);
        bezel(m, q, circle(rf + 0.012, B.n(44, 14)), circle(rf, B.n(44, 14)), -0.02, 0.046, -0.006, 0.005, B.m.plastic, B.m.plastic);
        lathe(m, q, {{0.040, 0.0}, {0.040, 0.034}, {0.034, 0.040}, {0, 0.041}}, B.n(24, 8), {B.m.cast});
        if (B.f < 3) for (int k = 0; k < 11; ++k) {
            const double a0 = 2 * PI * k / 11; size_t f0 = m.F.size();
            sheet(m, 5, 3, [&](int i, int j) { double r = mix(0.039, rf - 0.002, i / 4.0), a = a0 + 0.40 * j / 2.0 + 0.25 * i / 4.0; return q(r * std::cos(a), r * std::sin(a), 0.006 + 0.011 * j); }, [&](int, int) { return B.m.steel; });
            m.towards(f0, {0, 1, 0});
        }
    } else if (vee) {
        const double th = e.n == 12 ? 0.42 : 0.52, w = 0.46 * hw + 0.010, aH = 0.66 * hw;
        block(1.16 * hw, L * 0.96, yB, yT - 0.170);
        for (int s = -1; s <= 1; s += 2) {
            head(s, aH, w, th, yT - (bare ? 0.022 : 0.030), sport ? B.m.sport : bare ? (B.m.cover >= 0 ? B.m.cover : B.m.cast) : B.m.plastic, bare);
            headers(s, aH + 0.36 * w, std::min(0.99 * hw, aH + 0.36 * w + 0.07), yT - 0.150);
        }
        const double yP = yT - 0.058;
        if (!bare) {      // moulded cover over the valley
            const double wC = 1.02 * hw; Chart c = B.lie(0, cm, yT - 0.066);
            plate(m, c, rpoly({{-0.5 * wC, -0.47 * L, 0.045}, {0.5 * wC, -0.47 * L, 0.045}, {0.44 * wC, 0.46 * L, 0.035}, {-0.44 * wC, 0.46 * L, 0.035}}, rs), -0.02, 0.050, 0.018, sg, B.m.plastic, B.m.plastic, 0.005, B.n(3, 0));
            plate(m, c, rrect(0.46 * wC, 0.70 * L, 0.028, rs), 0.050, 0.062, 0.006, sg, B.m.cover >= 0 ? B.m.cover : B.m.plastic, B.m.cover >= 0 ? B.m.cover : B.m.plastic, 0.002, 1);
            if (B.fine) {
                for (int s = -1; s <= 1; s += 2) plate(m, shifted(c, s * 0.29 * wC, 0, 0.051), rrect(0.012, 0.70 * L, 0.005, 2), 0, 0.0055, 0.002, 1, B.m.metal, B.m.metal);
                text(m, c, e.name, 0, 0.10 * L, 0.048, 0.0645, B.m.metal, 0.17); text(m, c, B.word, 0, -0.20 * L, 0.018, 0.0645, B.m.metal, 0.15);
            }
            throttle(0, yP);
        } else {
            const int logs = e.n == 12 ? 2 : 1;      // the V12 breathes through two logs, the others through one
            for (int g = 0; g < logs; ++g) {
                const double aL = logs == 2 ? (g ? 0.115 : -0.115) * hw / 0.30 : 0.0, rL = logs == 2 ? 0.027 : 0.038;
                sweep(m, {B.at(aL, yP, c0 + 0.03), B.at(aL, yP, c0 + 0.045), B.at(aL, yP, c1 - 0.045), B.at(aL, yP, c1 - 0.030)}, {0, 1, 0}, circle(rL, B.n(22, 8)), [](int i) { return i == 0 || i == 3 ? 0.80 : 1.0; }, B.m.cast);
                for (int s = -1; s <= 1; s += 2) for (int i = 0; i < per && B.f < 3; ++i) {      // crossed over for the V12, short for the V8
                    if (logs == 2 && (s > 0) == (aL > 0)) continue;
                    const double c = cyl(i), aE = s * (aH - 0.60 * w);
                    tube(m, spline({B.at(aL + s * 0.6 * rL, yP - 0.012, c), B.at(mix(aL, aE, 0.55), yP - (logs == 2 ? 0.036 : 0.014), c), B.at(aE, yP - 0.070, c)}, B.n(5, 2)), logs == 2 ? 0.0140 : 0.0175, B.n(12, 5), B.m.cast);
                    if (B.fine) tube(m, {B.at(aE - s * 0.012, yP - 0.036, c + 0.022), B.at(aE - s * 0.004, yP - 0.075, c + 0.022)}, 0.0060, 8, B.m.plastic, false, 1);      // injector
                }
            }
            if (B.fine) for (int s = -1; s <= 1; s += 2) tube(m, {B.at(s * (aH - 0.60 * w - 0.012), yP - 0.032, c0 + 0.05 * L), B.at(s * (aH - 0.60 * w - 0.012), yP - 0.032, c1 - 0.05 * L)}, 0.0068, 10, B.m.steel, false, 1);      // fuel rail
            if (B.kind == EN_CLASSIC && e.n == 8) {      // round air cleaner on top of the valley
                const double r = std::min(0.150, 0.40 * L), y = yT - 0.044; Chart q = B.lie(0, cm, y);
                lathe(m, q, {{0, -0.004}, {r - 0.008, -0.004}, {r, 0.002}, {r, 0.008}, {r - 0.012, 0.010}, {r - 0.012, 0.030}, {r, 0.032}, {r, 0.038}, {r - 0.010, 0.043}, {0.030, 0.048}, {0, 0.048}}, B.n(56, 16), {B.m.metal, B.m.metal, B.m.metal, B.m.metal, B.m.felt, B.m.metal, B.m.metal, B.m.metal, B.m.metal, B.m.metal});
                if (B.fine) { lathe(m, shifted(q, 0, 0, 0.048), {{0.016, 0}, {0.016, 0.004}, {0.006, 0.006}, {0.006, 0.014}, {0, 0.015}}, 18, {B.m.steel}); text(m, q, "V8", 0, -0.095, 0.034, 0.0465, B.m.red, 0.18); }
            }
            throttle(0, yP);
        }
    } else {
        // in line: cover on one side, plenum with a runner per cylinder on the other, exhaust below the cover
        const double aH = 0.26 * hw, w = std::min(0.215, 0.98 * hw), th = B.cross ? 0.10 : 0.20, aP = -0.66 * hw, yP = yT - 0.058;
        block(1.20 * hw, L * 0.96, yB, yT - 0.140);
        head(1, aH, w, th, yT - 0.006, sport ? B.m.sport : B.m.cover >= 0 ? B.m.cover : bare ? B.m.cast : B.m.plastic, true);
        headers(1, aH + 0.46 * w, std::min(1.02 * hw, aH + 0.46 * w + 0.065), yT - 0.140);
        sweep(m, {B.at(aP, yP, c0 + 0.02), B.at(aP, yP, c0 + 0.036), B.at(aP, yP, c1 - 0.045), B.at(aP, yP, c1 - 0.030)}, {0, 1, 0}, circle(0.040, B.n(22, 8)), [](int i) { return i == 0 || i == 3 ? 0.82 : 1.0; }, bare ? B.m.cast : B.m.plastic);
        for (int i = 0; i < per && B.f < 3; ++i) {
            const double c = cyl(i), aE = aH - 0.50 * w;
            tube(m, spline({B.at(aP - 0.010, yP - 0.030, c), B.at(aP - 0.020, yP - 0.085, c), B.at(aP + 0.040, yP - 0.115, c), B.at(aE + 0.008, yP - 0.095, c)}, B.n(5, 2)), 0.0190, B.n(13, 5), bare ? B.m.cast : B.m.plastic);
            tube(m, spline({B.at(aP + 0.026, yP - 0.006, c), B.at(0.5 * (aP + aE) + 0.01, yP - 0.012, c), B.at(aE + 0.004, yP - 0.066, c)}, B.n(5, 2)), 0.0175, B.n(13, 5), bare ? B.m.cast : B.m.plastic);
        }
        if (B.fine) {
            tube(m, {B.at(aH - 0.5 * w - 0.018, yP - 0.028, c0 + 0.05 * L), B.at(aH - 0.5 * w - 0.018, yP - 0.028, c1 - 0.05 * L)}, 0.0068, 10, B.m.steel, false, 1);
            Chart c = B.lie(aP, cm, yP + 0.0385); plate(m, c, rrect(0.034, 0.17, 0.005, 2), -0.004, 0.0030, 0.0015, 1, B.m.plastic, B.m.plastic);
            text(m, [=](double x, double y, double h) { return c(-y, x, h); }, e.name, 0, 0, 0.018, 0.0036, B.m.metal, 0.17);
        }
        throttle(aP, yP);
    }
    { Chart q = [=, o = e.neck, &B](double u, double v, double h) { return B.cross ? B.at(-0.80 * hw - h, o.y + v, c1 - 0.10 + u) : B.at(0.34 * hw + u, o.y + v, c1 + h - 0.012); };
      lathe(m, q, {{0.030, -0.03}, {0.030, 0.004}, {0.020, 0.008}, {0.0165, 0.018}, {0, 0.018}}, B.n(18, 7), {B.m.cast}); }      // thermostat housing
    if (B.fine) {      // dipstick
        V r = B.at(-0.93 * hw, yT - 0.055, c0 + 0.62 * L); std::vector<V> o; for (int i = 0; i < 14; ++i) o.push_back(r + V{0, 0.013 * std::sin(2 * PI * i / 14), 0.013 * std::cos(2 * PI * i / 14)});
        tube(m, o, 0.0030, 6, B.m.yellow, true); tube(m, {r + V{0, -0.013, 0}, B.at(-0.60 * hw, yT - 0.20, c0 + 0.60 * L)}, 0.0035, 6, B.m.steel);
    }
    struct Pul { double a, y, r; } P[4] = {{0.0, yT - 0.30, 0.070}, {0.52 * hw, yT - 0.185, 0.036}, {-0.50 * hw, yT - 0.195, 0.045}, {0.02, yT - 0.170, 0.030}};
    if (B.f < 3 && yT - 0.37 > yB && !e.box) {
        const double cF = c1 - 0.004;
        for (auto& p : P) {
            Chart c = [=](double x, double y, double h) { return B.at(p.a + x, p.y + y, cF + h); };
            lathe(m, c, {{0, 0}, {p.r, 0}, {p.r, 0.004}, {p.r - 0.004, 0.006}, {p.r - 0.004, 0.022}, {p.r, 0.024}, {p.r, 0.028}, {0.6 * p.r, 0.026}, {0.5 * p.r, 0.016}, {0.24 * p.r, 0.016}, {0.22 * p.r, 0.030}, {0, 0.031}}, B.n(24, 8), {B.m.steel});
            plate(m, c, circle(std::max(0.012, 0.35 * p.r), B.n(12, 6)), -0.05, 0.002, 0.002, 1, B.m.cast, B.m.cast);
        }
        std::vector<V> belt; auto arc = [&](const Pul& p, double t0, double t1) { int k = B.n(9, 4); for (int i = 0; i <= k; ++i) { double t = (t0 + (t1 - t0) * i / k) * PI / 180; belt.push_back(B.at(p.a + (p.r - 0.001) * std::cos(t), p.y + (p.r - 0.001) * std::sin(t), cF + 0.014)); } };
        arc(P[0], -150, -25); arc(P[1], -25, 85); arc(P[3], 80, 100); arc(P[2], 95, 205);
        sweep(m, belt, unit(B.at(0, 0, 1) - B.at(0, 0, 0)), rrect(0.0035, 0.017, 0.001, 1), [](int) { return 1.0; }, B.m.rubber, true);
        plate(m, [=](double x, double y, double h) { return B.at(0.56 * hw + x, yT - 0.185 + y, c1 - 0.115 + h); }, circle(0.054, B.n(20, 8)), 0, 0.100, 0.010, sg, B.m.cast, B.m.cast);      // alternator
    }
}

// front axle carrier, steering rack and stabiliser on the floor of the bay
void carrier(const Bay& B, const Eng& e, Msh& m) {
    if (e.ok) {
        const double a = e.cross ? 0.06 + 2 * e.hw : e.c1, cS = 0.5 * (a + B.len) + 0.01, yF = B.t.ybot, W = std::min(B.t.xw - B.tow, B.lenB < cS + 0.08 ? B.t.lx : 1e9) - 0.012; const int sg = B.n(3, 1);
        if (B.len - a > 0.16 && W > 0.15) {
            plate(m, B.lie(0, cS, yF), rrect(2 * W, 0.105, 0.012, B.n(3, 1)), 0.001, 0.052, 0.012, sg, B.m.plastic, B.m.plastic);
            if (B.fine) for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 3; ++k) plate(m, B.lie(s * W * (0.25 + 0.27 * k), cS, yF + 0.052), circle(0.021, 20), -0.001, 0.004, 0.002, 1, k % 2 ? B.m.steel : B.m.rubber, k % 2 ? B.m.steel : B.m.rubber);
            const double cR = cS - 0.078;
            tube(m, {B.at(-0.72 * W, yF + 0.050, cR), B.at(0.72 * W, yF + 0.050, cR)}, 0.024, B.n(16, 6), B.m.cast);
            for (int s = -1; s <= 1; s += 2) {
                std::vector<V> p{B.at(s * 0.70 * W, yF + 0.050, cR), B.at(s * W, yF + 0.050, cR)};
                sweep(m, spline({p[0], p[1]}, B.n(18, 2)), {0, 1, 0}, circle(0.029, B.n(16, 6)), [&](int i) { return B.fine ? (i % 2 ? 1.0 : 0.78) : 0.9; }, B.m.rubber);
            }
            tube(m, spline({B.at(-W, yF + 0.085, cS + 0.060), B.at(-0.8 * W, yF + 0.070, cS + 0.072), B.at(0.8 * W, yF + 0.070, cS + 0.072), B.at(W, yF + 0.085, cS + 0.060)}, B.n(6, 2)), 0.0105, B.n(10, 5), B.m.red);
        }
    }
}

// the fans on the back of the radiator
void fans(const Bay& B, Msh& m) {
    const double y0 = B.t.ybot + 0.02, y1 = std::min(B.room(0, B.len - 0.03, 0.28, 0.05), B.t.ytop + 0.02) - 0.015, h = y1 - y0, wide = std::min(0.31, std::min(B.t.xw, B.t.lx) - 0.03);
    if (h < 0.18 || wide < 0.16) return;
    const int k = wide > 0.70 * h ? 2 : 1; const double r = std::min(0.5 * h - 0.018, wide / k - 0.014), cF = B.len - 0.012;
    Chart c = [=](double u, double v, double w) { return B.at(-u, 0.5 * (y0 + y1) + v, cF - w); };
    for (int s = 0; s < k; ++s) {
        Chart q = shifted(c, k == 1 ? 0.0 : (s ? 0.5 : -0.5) * wide, 0); const double hwS = k == 1 ? wide : 0.5 * wide;
        const auto in = circle(r, B.n(40, 16)); auto out = in; for (auto& p : out) p = p * std::min(hwS / std::max(1e-6, std::fabs(p.x)), 0.5 * h / std::max(1e-6, std::fabs(p.y)));
        bezel(m, q, out, in, 0, 0.030, 0.004, 0.004, B.m.plastic, B.m.plastic);
        lathe(m, q, {{0.30 * r, 0.004}, {0.30 * r, 0.026}, {0.24 * r, 0.031}, {0, 0.032}}, B.n(22, 8), {B.m.plastic});
        if (B.f < 3) for (int i = 0; i < 7; ++i) {
            const double a0 = 2 * PI * i / 7; size_t f0 = m.F.size();
            sheet(m, 5, 3, [&](int a, int b) { double rr = mix(0.29, 0.95, a / 4.0) * r, t = a0 + 0.55 * b / 2.0 + 0.40 * a / 4.0; return q(rr * std::cos(t), rr * std::sin(t), 0.008 + 0.007 * b); }, [&](int, int) { return B.m.plastic; });
            m.towards(f0, {0, 0, -B.dir});
        }
    }
}

// a turbocharger on the hot side: rusty turbine behind, cast compressor in front, its boost pipe on to the cooler ahead of the radiator
void turbo(const Bay& B, const Bay& A, const Eng& e, Msh& m) {
    if (!e.ok || B.f > 3) return;
    const double a = (e.banks == 2 ? 0.86 : 0.92) * e.hw + 0.045, y = std::max(e.yB + 0.10, e.yT - 0.265), c = e.c0 + (e.cross ? 0.50 : 0.80) * e.L; if (a + 0.085 > (e.cross ? 1e9 : B.edge(c, 0.10))) return;
    const auto snail = [&](double z0, double dir, double R, double r, int mat) {      // the volute grows all the way round and leaves along a tangent
        std::vector<V> p; std::vector<double> w; const int n = B.n(26, 9); for (int i = 0; i <= n; ++i) { const double t = 2 * PI * (0.02 + 0.90 * i / n), q = mix(0.34, 1.0, double(i) / n); p.push_back(B.at(a + dir * (R + 0.2 * r * q) * std::sin(t), y + (R + 0.2 * r * q) * std::cos(t), z0)); w.push_back(q); }
        const V d = unit(p.back() - p[p.size() - 2]); p.push_back(p.back() + d * 0.03); w.push_back(1.02); p.push_back(p.back() + d * 0.03); w.push_back(1.04);
        sweep(m, p, unit(B.at(0, 0, 1) - B.at(0, 0, 0)), circle(r, B.n(16, 6)), [&](int i) { return w[size_t(i)]; }, mat, false, 1); return p.back(); };
    const Chart q = [=, &B](double u, double v, double h) { return B.at(a + u, y + v, c + h); };
    const V out = snail(c + 0.046, 1, 0.044, 0.0195, B.m.cast); snail(c - 0.046, -1, 0.040, 0.0205, B.m.steel);
    lathe(m, q, {{0, -0.082}, {0.030, -0.082}, {0.032, -0.070}, {0.046, -0.062}, {0.046, -0.028}, {0.026, -0.022}, {0.024, 0.022}, {0.047, 0.027}, {0.050, 0.060}, {0.034, 0.068}, {0.031, 0.094}, {0.027, 0.094}, {0.022, 0.066}, {0, 0.064}}, B.n(30, 10), {B.m.steel, B.m.steel, B.m.steel, B.m.steel, B.m.steel, B.m.cast, B.m.cast, B.m.cast, B.m.cast, B.m.cast, B.m.cast, B.m.cast, B.m.cast});
    if (B.fine) {      // clamp, wastegate can on its rod, oil feed
        for (double z : {-0.024, 0.024}) { std::vector<V> o; for (int i = 0; i < 26; ++i) o.push_back(q(0.049 * std::cos(2 * PI * i / 26), 0.049 * std::sin(2 * PI * i / 26), z)); tube(m, o, 0.0034, 6, B.m.steel, true, 1); }
        const Chart g = shifted(q, -0.02, 0.082, 0.055); lathe(m, g, {{0, -0.022}, {0.017, -0.022}, {0.023, -0.016}, {0.023, 0.010}, {0.018, 0.018}, {0, 0.018}}, 24, {B.m.metal}); tube(m, {g(0, 0, -0.022), g(0, -0.012, -0.10)}, 0.0026, 6, B.m.steel);
        tube(m, spline({q(0, 0.024, 0), q(-0.004, 0.060, -0.002), q(-0.05, 0.085, -0.02), q(-0.09, 0.05, -0.03)}, 6), 0.0036, 7, B.m.steel); }
    // inlet from the air box side, boost pipe forward and down past the radiator
    const V in = q(0, 0, 0.092), fw = unit(B.at(0, 0, 1) - B.at(0, 0, 0));
    hose(m, B, {in - fw * 0.012, in + fw * 0.030, in + fw * 0.075 + V{0, 0.030, 0}, in + fw * 0.10 + V{0, 0.09, 0}}, 0.0285, B.m.rubber, B.m.steel, true);
    const V down = A.at(A.dir * out.x * 0.92, B.t.ybot + 0.10, A.len - 0.02), d = unit(out - B.at(a, y, c + 0.046));
    hose(m, B, {out, out + V{d.x * 0.02, d.y * 0.02 - 0.035, 0}, (out + down) * 0.5 + V{0, -0.05, 0}, down + V{0, 0, -0.06 * A.dir}, down}, 0.024, B.m.rubber, B.m.steel);
}

// an electric car: the power electronics on top of the drive unit, orange cables between them, no belt, no exhaust
void electricDrive(const Bay& B, Msh& m) {
    const double cm = 0.5 * B.len - 0.02, W = std::min(0.56, 2 * B.t.xw - 0.50), D = std::min(0.40, B.len - 0.16), top = std::min(B.room(0, cm, 0.5 * W, 0.5 * D), B.t.ytop + 0.02) - 0.004, base = B.t.ybot + 0.03; const int sg = B.n(3, 1), rs = B.n(4, 1); if (W < 0.24 || D < 0.18 || top - base < 0.16) return;
    const double h = std::min(0.13, 0.42 * (top - base)), y0 = top - h; const Chart c = B.lie(0, cm, y0);
    // drive unit: motor lying across, reducer at its end
    { const double r = std::min(0.135, 0.5 * (y0 - base) - 0.004), ym = base + r; if (r > 0.05) { const Chart q = [=, &B](double u, double v, double w) { return B.at(-0.04 + w, ym + v, cm - u); }; const double L = 0.62 * W; std::vector<P2> o{{0, -0.5 * L}, {r * 0.80, -0.5 * L}, {r * 0.96, -0.5 * L + 0.012}}; const int k = B.fine ? 9 : 1; for (int i = 0; i < k; ++i) { const double z0 = mix(-0.5 * L + 0.02, 0.5 * L - 0.02, double(i) / k), z1 = mix(-0.5 * L + 0.02, 0.5 * L - 0.02, (i + 1.0) / k); o.push_back({r * 0.94, z0}); o.push_back({r * 0.94, z0 + 0.55 * (z1 - z0)}); o.push_back({r, z0 + 0.62 * (z1 - z0)}); o.push_back({r, z1 - 0.004}); } o.push_back({r * 0.96, 0.5 * L - 0.012}); o.push_back({0, 0.5 * L}); lathe(m, q, o, B.n(44, 12), {B.m.cast});
        plate(m, shifted(q, 0.03, 0, 0.5 * L), rpoly({{-1.12 * r, -0.80 * r, 0.5 * r}, {1.30 * r, -0.96 * r, 0.6 * r}, {1.30 * r, 0.62 * r, 0.6 * r}, {-0.5 * r, 1.0 * r, 0.5 * r}}, B.n(6, 2)), -0.004, 0.115, 0.014, sg, B.m.cast, B.m.cast); if (B.fine) for (int i = 0; i < 9; ++i) { const double t = 2 * PI * i / 9 + 0.2; plate(m, shifted(q, 0.03 + 0.96 * r * std::cos(t), 0.80 * r * std::sin(t), 0.5 * L + 0.112), circle(0.0065, 6), 0, 0.006, 0.001, 1, B.m.steel, B.m.steel); } } }
    // housing with a finned lid
    plate(m, c, rrect(W, D, 0.028, rs), 0, h * 0.70, 0.006, sg, B.m.cast, B.m.cast); plate(m, c, rrect(W + 0.014, D + 0.014, 0.032, rs), h * 0.66, h * 0.76, 0.003, 1, B.m.cast, B.m.cast); plate(m, c, rrect(W * 0.98, D * 0.97, 0.028, rs), h * 0.75, h, 0.010, sg, B.m.cover >= 0 ? B.m.cover : B.m.cast, B.m.cover >= 0 ? B.m.cover : B.m.cast, 0.002, 1);
    if (B.fine) {
        for (int i = -8; i <= 8; ++i) if (std::abs(i) > 2) plate(m, shifted(c, i * W * 0.052, 0, h - 0.001), rrect(0.0060, D * 0.74, 0.003, 2), 0, 0.0075, 0.0022, 1, B.m.cast, B.m.cast);
        for (int i = 0; i < 12; ++i) { const double u = i < 8 ? ((i % 4) / 3.0 - 0.5) * W * 0.93 : (i % 2 ? 0.5 : -0.5) * (W + 0.004), v = i < 8 ? (i < 4 ? -0.5 : 0.5) * (D + 0.004) : (i < 10 ? -0.18 : 0.18) * D; plate(m, shifted(c, u, v, h * 0.76), circle(0.0068, 6), 0, 0.006, 0.001, 1, B.m.steel, B.m.steel); }
        text(m, c, B.word, 0, 0.10 * D, 0.020, h + 0.0030, B.m.metal, 0.15); const Chart w = shifted(c, 0, -0.18 * D, h + 0.0019); plate(m, w, rrect(0.075, 0.046, 0.004, 2), 0, 0.0010, 0.0004, 1, B.m.yellow, B.m.yellow); plate(m, shifted(w, -0.018, 0, 0.0010), rpoly({{-0.013, -0.011, 0.002}, {0.013, -0.011, 0.002}, {0, 0.012, 0.002}}, 2), 0, 0.0004, 0.0002, 1, B.m.plastic, B.m.plastic); for (int i = 0; i < 3; ++i) plate(m, shifted(w, 0.014, 0.010 - 0.010 * i, 0.0010), rrect(0.030, 0.0035, 0.001, 1), 0, 0.0004, 0.0002, 1, B.m.plastic, B.m.plastic);
        // connectors along the front face
        for (int i = 0; i < 4; ++i) { const double u = (i - 1.5) * 0.17 * W; const Chart q = [=](double x, double y, double z) { return c(u + x, -0.5 * D - z, h * 0.36 + y); }; plate(m, q, rrect(0.044, 0.034, 0.007, 2), -0.004, 0.012, 0.002, 1, B.m.cast, B.m.cast); plate(m, q, rrect(0.034, 0.026, 0.006, 2), 0.010, 0.040, 0.004, 2, B.m.orange, B.m.orange); plate(m, shifted(q, 0, 0.015), rrect(0.016, 0.006, 0.002, 1), 0.014, 0.034, 0.002, 1, B.m.plastic, B.m.plastic); } }
    // orange cables: two down to the battery under the floor, two to the drive unit and the compressor
    if (B.f < 4) for (int i = 0; i < 4; ++i) { const double u = (i - 1.5) * 0.17 * W; const V p = c(u, -0.5 * D - 0.036, h * 0.36), fw = unit(B.at(0, 0, 1) - B.at(0, 0, 0)); std::vector<V> s{p, p + fw * 0.030, p + fw * (0.050 + 0.006 * (i % 2)) + V{0, -0.030, 0}}; if (i < 2) { s.push_back(B.at(-0.5 * W - 0.055 - 0.024 * i, y0 - 0.055, cm + 0.42 * D)); s.push_back(B.at(-0.5 * W - 0.060 - 0.024 * i, y0 - 0.12, cm - 0.2 * D)); s.push_back(B.at(-0.5 * W - 0.055 - 0.024 * i, base + 0.02, 0.05)); } else { s.push_back(p + fw * 0.030 + V{0, -0.11, 0}); s.push_back(B.at(i == 2 ? 0.06 : 0.26 * W, base + 0.10, cm + 0.36 * D)); } tube(m, spline(s, B.n(9, 4)), 0.0088, B.n(12, 5), B.m.orange, false, 1); }
    // compressor of the air conditioning and coolant pump at the front, their pipes along the housing
    { const Chart q = [=, &B](double u, double v, double w) { return B.at(0.24 * W + w, base + 0.085 + v, B.len - 0.105 - u); }; lathe(m, q, {{0, -0.085}, {0.046, -0.085}, {0.052, -0.078}, {0.052, 0.010}, {0.058, 0.013}, {0.058, 0.030}, {0.052, 0.033}, {0.050, 0.082}, {0, 0.086}}, B.n(30, 9), {B.m.cast}); if (B.fine) { plate(m, [=](double x, double y, double z) { return q(-y, 0.050 + z, x - 0.02); }, rrect(0.070, 0.050, 0.008, 2), 0, 0.022, 0.004, 1, B.m.plastic, B.m.plastic); }
      hose(m, B, {B.at(0.24 * W + 0.03, base + 0.13, B.len - 0.10), B.at(0.24 * W + 0.05, base + 0.20, B.len - 0.12), B.at(0.5 * W + 0.05, y0 - 0.02, cm + 0.2 * D), B.at(0.5 * W + 0.05, y0 - 0.02, 0.10), B.at(0.5 * W + 0.02, y0 + 0.02, 0.03)}, 0.0085, B.m.steel, -1);
      hose(m, B, {B.at(-0.26, B.t.ybot + 0.12, B.len + 0.01), B.at(-0.26, B.t.ybot + 0.13, B.len - 0.06), B.at(-0.30 * W, y0 - 0.03, cm + 0.60 * D), B.at(-0.36 * W, y0 + 0.03, cm + 0.5 * D + 0.004)}, 0.0145, B.m.rubber, B.m.steel); }
}

// boxes, tanks and lines around the engine; the +a side is the driver's when the engine sits in front
void ancillaries(const Bay& B, const Eng& e, Msh& m) {
    const double xw = B.t.xw, hw = B.half(); struct Place { double w, a; }; const auto place = [&](double c, double l) { const double x = B.edge(c, 0.5 * l), in = !B.b && e.cross && c - 0.5 * l > 0.07 + 2 * e.hw ? 0.10 : hw, w = std::min(0.185, x - in - 0.030 - 0.012); return Place{w, x - 0.5 * w - 0.014}; };      // how wide a piece may be there, and its middle
    const int sg = B.n(3, 1), rs = B.n(4, 1);
    if (place(-9, 0).w < 0.075) return;
    const double base = B.t.ybot + 0.10;
    auto box = [&](double s, double c, double l, double h, double& y0, double& y1) {      // room for a box; false when there is none
        const Place at = place(c, l); const double w = at.w, a = at.a; if (w < 0.075) return false;
        y1 = std::min(B.room(s * a, c, 0.5 * w, 0.5 * l), B.t.ytop + 0.03); y0 = std::max(base, y1 - h); return y1 - y0 > 0.09;
    };
    double y0, y1;
    // ---- air box with a ribbed lid, corrugated duct to the throttle
    const double lA = std::min(0.23, 0.32 * B.lenB), cA = B.lenB - (B.lenB < B.len ? 0.02 : 0.07) - 0.5 * lA;
    const bool electric = !B.b && B.layout < 0;
    if (!electric && box(1, cA, lA, 0.20, y0, y1)) {
        const Place at = place(cA, lA); const double w = at.w, a = at.a; Chart c = B.lie(a, cA, y0); double h = y1 - y0;
        plate(m, c, rrect(w * 0.96, lA * 0.96, 0.022, rs), 0, h * 0.62, 0.004, 1, B.m.plastic, B.m.plastic);
        plate(m, c, rrect(w, lA, 0.025, rs), h * 0.60, h - 0.008, 0.014, sg, B.m.plastic, B.m.plastic, 0.002, 1);
        if (B.fine) {
            for (int k = -2; k <= 2; ++k) plate(m, shifted(c, 0, k * lA * 0.15, h - 0.008), rrect(w * 0.70, 0.010, 0.004, 2), 0, 0.006, 0.002, 1, B.m.plastic, B.m.plastic);
            for (int k = -1; k <= 1; k += 2) { Chart q = [=](double x, double y, double z) { return c(-0.5 * w - z, k * lA * 0.28 + x, h * 0.58 + y); }; plate(m, q, rrect(0.016, 0.042, 0.004, 2), 0, 0.005, 0.0015, 1, B.m.steel, B.m.steel); }
        }
        if (e.ok) {      // corrugated duct to the throttle
            const V t = e.thr, q = e.thrDir; const double yb = y0 + 0.55 * h;
            std::vector<V> p{B.at(a - 0.5 * w + 0.012, yb, cA - (e.cross ? 0.30 * lA : 0.0)), B.at(a - 0.5 * w - 0.020, yb + 0.004, cA - (e.cross ? 0.30 * lA : 0.0))};
            p.push_back(t + q * 0.075 + V{0, 0.002, 0}); p.push_back(t + q * 0.020); p.push_back(t);
            hose(m, B, p, 0.031, B.m.rubber, B.m.steel, true);
        }
    }
    // ---- battery on the other side, by the bulkhead
    const double lB = std::min(0.25, 0.34 * B.lenB), cB = 0.055 + 0.5 * lB;
    if (box(-1, cB, lB, 0.19, y0, y1)) {
        const Place at = place(cB, lB); const double w = at.w, a = at.a; Chart c = B.lie(-a, cB, y0); double h = y1 - y0 - 0.018;
        plate(m, c, rrect(w * 0.94, lB, 0.008, 1), 0, h * 0.80, 0.002, 1, B.m.plastic, B.m.plastic);
        plate(m, c, rrect(w * 0.96, lB * 1.01, 0.010, rs), h * 0.79, h, 0.005, sg, B.m.felt, B.m.felt);
        for (int s = -1; s <= 1; s += 2) {
            Chart q = shifted(c, -0.28 * w, s * 0.34 * lB, h);
            lathe(m, q, {{0.0125, -0.002}, {0.0105, 0.014}, {0.0, 0.0145}}, B.n(12, 6), {B.m.steel});
            if (s > 0) plate(m, shifted(q, 0.008, 0), rrect(0.052, 0.040, 0.008, rs), 0.001, 0.0165, 0.004, sg, B.m.red, B.m.red);
        }
        if (B.fine) {
            plate(m, c, rrect(w * 1.02, 0.026, 0.004, 1), h * 0.70, h + 0.003, 0.002, 1, B.m.plastic, B.m.plastic);
            for (int k = 0; k < 6; ++k) plate(m, shifted(c, 0.20 * w, (k - 2.5) * 0.13 * lB, h), circle(0.0085, 12), 0, 0.003, 0.001, 1, B.m.plastic, B.m.plastic);
            tube(m, spline({c(-0.24 * w, 0.34 * lB, h + 0.010), c(0.30 * w, 0.30 * lB, h + 0.012), c(0.56 * w, 0.10 * lB, h * 0.6), c(0.60 * w, -0.50 * lB, h * 0.35)}, 7), 0.0055, 7, B.m.red);
            tube(m, spline({c(-0.28 * w, -0.34 * lB, h + 0.008), c(-0.46 * w, -0.46 * lB, h + 0.004), c(-0.44 * w, -0.56 * lB, h * 0.5)}, 6), 0.0055, 7, B.m.rubber);
        }
    }
    // ---- coolant tank and fuse box ahead of it
    const double cT = B.lenB - (B.lenB < B.len ? 0.11 : 0.17);
    if (cT - 0.10 > cB + 0.5 * lB + 0.03 && box(-1, cT, 0.17, 0.15, y0, y1)) {
        const Place at = place(cT, 0.17); const double w = at.w, a = at.a; Chart c = B.lie(-a, cT, 0.5 * (y0 + y1) - 0.010); double h = 0.5 * (y1 - y0) - 0.014;
        pillow(m, c, 0.46 * w, 0.080, h, 0.55, 0.55, B.n(26, 8), B.n(14, 4), B.m.tank);
        if (B.fine) { std::vector<V> o; auto r = rrect(0.93 * w, 0.163, 0.05, 5); for (auto& q : r) o.push_back(c(q.x, q.y, 0)); sweep(m, o, {0, 1, 0}, rrect(0.005, 0.004, 0.001, 1), [](int) { return 1.0; }, B.m.tank, true); }
        cap(m, shifted(c, 0.12 * w, 0.02, h - 0.004), 0.022, 0.020, B.kind == EN_CLASSIC ? B.m.steel : B.m.plastic, B.n(24, 8));
        hose(m, B, {c(-0.10 * w, 0.050, -h * 0.4), c(-0.55 * w - 0.01, 0.10, -h * 0.5), B.at(-hw * 0.80, y0 + 0.03, cT - 0.18)}, 0.011, B.m.rubber, -1);
    }
    const double cM = 0.5 * (cB + 0.5 * lB + cT - 0.09);
    if (cT - 0.09 - (cB + 0.5 * lB) > 0.15 && box(-1, cM, 0.12, 0.12, y0, y1)) {
        const Place at = place(cM, 0.12); const double w = at.w, a = at.a; Chart c = B.lie(-a, cM, y0); double h = y1 - y0 - 0.010;
        plate(m, c, rrect(w * 0.80, 0.115, 0.012, rs), 0, h * 0.7, 0.003, 1, B.m.plastic, B.m.plastic);
        plate(m, c, rrect(w * 0.84, 0.121, 0.014, rs), h * 0.68, h, 0.008, sg, B.m.plastic, B.m.plastic);
        if (B.fine) for (int k = -1; k <= 1; ++k) plate(m, shifted(c, k * 0.20 * w, 0, h), rrect(0.12 * w, 0.078, 0.004, 2), 0, 0.0035, 0.0012, 1, B.m.plastic, B.m.plastic);
    }
    // ---- brake servo, master cylinder and reservoir on the driver's side
    const double rS = std::min(0.105, 0.5 * place(0.10, 0.20).w + 0.004), aS = B.edge(0.10, 0.10) - rS - 0.014; const double yS = std::min(B.room(aS, 0.07, rS, 0.07) - rS - 0.004, B.t.ytop - 0.6 * rS);
    if (B.dir > 0 && yS - rS > base - 0.05) {
        Chart c = [=](double x, double y, double h) { return B.at(aS + x, yS + y, 0.006 + h); };
        lathe(m, c, {{0, 0}, {rS * 0.92, 0}, {rS, 0.008}, {rS, 0.034}, {rS * 0.965, 0.040}, {rS * 0.95, 0.052}, {rS * 0.80, 0.072}, {rS * 0.40, 0.080}, {0.026, 0.082}, {0.026, 0.092}, {0.017, 0.096}, {0.017, 0.185}, {0.012, 0.190}, {0, 0.190}}, B.n(36, 10), {B.m.plastic, B.m.plastic, B.m.plastic, B.m.plastic, B.m.plastic, B.m.plastic, B.m.plastic, B.m.plastic, B.m.cast});
        double yR = yS + 0.018, hR = std::min(0.055, B.room(aS, 0.145, 0.04, 0.06) - yR - 0.020);
        if (hR > 0.020) { Chart q = B.lie(aS, 0.150, yR); plate(m, q, rrect(0.060, 0.100, 0.012, rs), 0, hR, 0.008, sg, B.m.tank, B.m.tank); cap(m, shifted(q, 0, 0.015, hR), 0.019, 0.015, B.m.yellow, B.n(20, 8)); }
        if (B.fine) for (int k = 0; k < 2; ++k) tube(m, spline({c(-0.014, -0.004, 0.120 + 0.035 * k), c(-0.045, 0.004, 0.125 + 0.035 * k), c(-0.055 - 0.012 * k, -0.06, 0.10), c(-0.06 - 0.012 * k, -0.10, 0.012)}, 6), 0.0028, 6, B.m.steel);
    }
    // ---- washer filler behind the air box
    double cW = cA - 0.5 * lA - 0.075;
    const Place pW = place(cW, 0.06);
    if (cW > 0.27) { const double w = pW.w, a = pW.a; double yW = B.room(a + 0.25 * w, cW, 0.03, 0.03) - 0.028; Chart q = B.lie(a + 0.22 * w, cW, yW); tube(m, {q(0, 0, -0.16), q(0, 0, 0.001)}, 0.014, B.n(12, 6), B.m.tank, false, 1); cap(m, q, 0.023, 0.014, B.m.blue, B.n(22, 8)); }
    // ---- radiator hoses and the lines along the bulkhead
    if (B.dir > 0) {
        double yh = std::min(B.room(0.6 * hw, B.len - 0.04, 0.03, 0.05) - 0.045, B.t.ytop - 0.03);
        if (e.ok) { const V q = e.cross ? B.at(0, 0, 0) - B.at(1, 0, 0) : e.thrDir; hose(m, B, {B.at(0.27, yh - 0.03, B.len - 0.008), B.at(0.26, yh - 0.03, B.len - 0.055), e.neck + q * 0.085, e.neck + q * 0.022, e.neck + q * 0.004}, 0.0185, B.m.rubber, B.m.steel); }
        hose(m, B, {B.at(-0.30, B.t.ybot + 0.09, B.len + 0.015), B.at(-0.29, B.t.ybot + 0.09, B.len - 0.05), B.at(-0.6 * hw, B.t.ybot + 0.13, B.len - 0.12), B.at(-0.5 * hw, B.t.ybot + 0.16, B.len - 0.20)}, 0.0185, B.m.rubber, B.m.steel);
    }
    if (B.fine) for (int k = 0; k < 2; ++k) {
        double y = B.room(0, 0.03, xw * 0.8, 0.02) - 0.045 - 0.022 * k;
        tube(m, spline({B.at(-xw * 0.80, y - 0.09, 0.022), B.at(-xw * 0.72, y - 0.01, 0.020), B.at(-xw * 0.3, y, 0.020), B.at(xw * 0.18, y, 0.020), B.at(xw * 0.27, y - 0.05, 0.024), B.at(xw * 0.28, y - 0.16, 0.050)}, 7), k ? 0.0065 : 0.0045, 8, k ? B.m.steel : B.m.rubber);
    }
}

// inner wings with the strut towers, and the bulkhead out to the skin: painted like the shell
void structure(const Bay& B, Msh& m) {
    const Body& b = *B.b; const Design& d = *B.d; const double xw = B.t.xw;
    auto skin = [&](double z, double y) {
        double ye = b.y_e(z); if (y < ye - 0.02) return b.X(z, y);
        double lo = 0, hi = b.x_e(z); for (int i = 0; i < 22; ++i) { double c = 0.5 * (lo + hi); (B.top(c, z) > y ? lo : hi) = c; }
        return lo;
    };
    const int ax = B.dir > 0 ? 0 : 1; const double zh = ax ? b.zR : b.zF, yh = ax ? d.rr : d.rf;
    const double R = std::max((ax ? d.Rar : d.Raf) + 0.022, yh + d.bumpTravel(ax) + 0.020);
    auto arch = [&](double z) { double q = R * R - (z - zh) * (z - zh); return q > 0 ? yh + std::sqrt(q) : -1e9; };
    if (B.dir > 0) {
        const double z = B.t.za;
        double lo = std::max(d.y_sill + 0.03, arch(z) + 0.006), hi = std::max(B.t.ytop - 0.004, std::min(B.top(xw, z), B.top(0.9 * skin(z, B.t.ytop), z)) - 0.055); int n = B.n(8, 3);
        if (hi - lo > 0.05) for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 2; ++k) {
            size_t f0 = m.F.size();
            sheet(m, n + 1, 2, [&](int i, int j) { double y = mix(lo, hi, double(i) / n), xo = std::max(xw, skin(z, std::min(y, B.t.ytop - 0.004)) - 0.058); return V{s * (j ? xo : xw - 0.004), y, z + (k ? 0.003 : -0.003)}; }, [&](int, int) { return B.m.plastic; });
            m.towards(f0, {0, 0, k ? 1.0 : -1.0});
        }
    }
    const double zs = B.t.za + 0.004, ze = B.dir > 0 ? std::min(B.t.zb - 0.01, B.t.lz - 0.01) : B.t.zb - 0.01;
    if (ze - zs < 0.15) return;
    const int n = B.n(16, 5);
    auto shelf = [&](double z) { return std::max(B.t.ytop - 0.030, arch(z) + 0.004); };
    auto outer = [&](double z) { double y = shelf(z); return std::max(xw + 0.004, skin(z, y) - 0.060); };
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 2; ++k) {
            size_t f0 = m.F.size();
            sheet(m, n + 1, 3, [&](int i, int j) { double z = mix(zs, ze, double(i) / n), xo = outer(z), y = std::min(shelf(z), B.top(xo, z) - 0.030); return V{s * (j == 0 ? xw - 0.003 : j == 1 ? xo - 0.010 : xo), y - (k ? 0.003 : 0) + (j == 2 ? 0.010 : 0), z}; }, [&](int, int) { return B.m.paint; });
            m.towards(f0, {0, k ? -1.0 : 1.0, 0});
        }
        // strut tower
        double zt = std::min(ze - 0.09, std::max(zs + 0.09, zh - 0.03)), r = std::min(0.078, 0.5 * (outer(zt) - xw) - 0.006), x = 0.5 * (outer(zt) + xw);
        double y0 = shelf(zt) - 0.004, h = std::min(0.050, B.top(x + r, zt) - 0.050 - y0);
        for (int q = -1; q <= 1; ++q) h = std::min(h, B.top(x + r, zt + q * r) - 0.050 - y0);
        if (r > 0.032 && h > 0.012) {
            Chart c = [=](double u, double v, double w) { return V{s * (x + u), y0 + w, zt + v}; };
            lathe(m, c, {{r, 0}, {r * 0.93, h * 0.55}, {r * 0.80, h * 0.86}, {r * 0.62, h * 0.92}, {r * 0.56, h * 0.80}, {r * 0.30, h * 0.80}, {r * 0.27, h * 1.0}, {0, h * 1.04}}, B.n(30, 9), {B.m.paint, B.m.paint, B.m.paint, B.m.paint, B.m.rubber, B.m.rubber, B.m.steel});
            if (B.fine) for (int q = 0; q < 3; ++q) { double t = 2.1 * q + 0.5; plate(m, shifted(c, 0.71 * r * std::cos(t), 0.71 * r * std::sin(t), h * 0.88), circle(0.0075, 6), 0, 0.010, 0.0015, 1, B.m.steel, B.m.steel); }
            if (B.kind == EN_SPORT && s > 0 && B.brace) {      // brace from tower to tower, arched over the engine
                std::vector<V> p; double yb = y0 + h + 0.004, yc = std::min(B.top(0, zt), B.top(0.5 * x, zt)) - 0.062;
                if (yc > yb - 0.02) { for (int i = -6; i <= 6; ++i) { double u = i / 6.0; p.push_back({u * x, mix(std::max(yc, yb), yb, std::pow(std::fabs(u), 3.0)), zt}); } sweep(m, p, {0, 1, 0}, rrect(0.034, 0.018, 0.008, B.n(3, 1)), [](int) { return 1.0; }, B.m.steel); }
            }
        }
    }
}

// black mouldings: the tray at the foot of the windscreen, and the cover from the radiator out to both corners
void covers(const Bay& B, const Lid& lid, Msh& m) {
    if (lid.front.empty()) return;
    const double xw = B.t.xw; const int P = B.m.plastic;
    auto side = [&](double z) { return lid.xs(z) + 0.004; };
    {   // tray: up from the bulkhead, level under the rear of the bonnet, a lip at its front edge
        const double z1 = B.t.za + 0.075, W = std::max(side(z1), side(z1 + 0.06)); const int n = B.n(28, 8);
        auto zr = [&](double x) { return std::min(z1 - 0.045, lid.zb(x) - 0.004); };
        const double fr[6] = {0, 0.02, 0.5, 0.92, 1, 1}, dy[6] = {-0.060, -0.031, -0.032, -0.031, -0.035, -0.050};
        for (int k = 0; k < 2; ++k) {
            size_t f0 = m.F.size();
            sheet(m, 2 * n + 1, 6, [&](int i, int j) { double x = W * (double(i) / n - 1), z = mix(zr(x), z1, fr[j]); return V{x, B.top(x, std::max(z, lid.zb(x) + 0.004)) + dy[j] - (k ? 0.003 : 0), z - (k && j > 3 ? 0.003 : 0)}; }, [&](int, int) { return P; });
            m.towards(f0, {0, k ? -1.0 : 1.0, k ? -0.3 : 0.3});
        }
        if (B.fine) for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 13; ++i) {      // intake louvres
            double x = s * (0.12 + 0.022 * i), z0 = zr(x) + 0.012, z = 0.5 * (z0 + z1); if (std::fabs(x) > W - 0.10 || z1 - z0 < 0.03) break;
            plate(m, [=, &B](double a, double c, double h) { return V{x + a, B.top(x + a, z) - 0.0315 + h, z + c}; }, rrect(0.007, 0.62 * std::min(0.09, z1 - z0), 0.003, 2), 0, 0.004, 0.0015, 1, P, P);
        }
        // from the box up to the tray, between the side panels of the bulkhead
        const int k = B.n(10, 3); size_t f0 = m.F.size();
        sheet(m, 2 * k + 1, 2, [&](int i, int j) { double x = xw * (double(i) / k - 1), z = B.t.za - 0.004; return V{x, j ? std::max(B.t.ytop - 0.012, B.top(x, std::max(z, lid.zb(x) + 0.01)) - 0.038) : B.t.ytop - 0.016, z}; }, [&](int, int) { return P; });
        m.towards(f0, {0, 0, 1});
    }
    const double zr = std::max(B.z(B.len) - 0.012, B.t.za + 0.10), ze = std::min(B.t.zb - 0.01, B.t.lz - 0.01) - 0.012, front = B.d->form ? 0.012 + 0.105 * ramp(0.6, 0.9, B.d->nose_edge) : 0.012, zEnd = lid.zf(0) - front;      // behind a grille that reaches up to the bonnet
    if (zEnd - zr < 0.03) return;
    const double zs = std::max(B.t.za + 0.076, std::min(ze, zr - 0.03));
    std::vector<double> rows; { int a = B.n(9, 3), b = B.n(9, 3); for (int i = 0; i < a; ++i) rows.push_back(mix(zs, zr, double(i) / a)); for (int i = 0; i <= b; ++i) rows.push_back(mix(zr, zEnd, double(i) / b)); }
    const int nA = B.n(9, 3), nB = B.n(20, 6), nz = int(rows.size());
    auto inner = [&](double z) { double x = z < B.t.lz - 0.006 ? xw : std::min(xw, B.t.lx); return std::min(x - 0.006, side(z) - 0.02); };
    // the tray lies 31 mm under the skin along the bonnet's edge and dips behind it; over lamps that sit right under the edge it stays high
    const double high = std::min(1.0, 1.5 * B.d->nose_edge);
    auto depth = [&](double x, double z) {
        const double k = high * ramp(B.t.lx - 0.20, B.t.lx - 0.08, std::fabs(x)) * ramp(0.44, 0.32, lid.zf(x) - z);
        return mix(0.031 + 0.026 * ramp(0.03, 0.16, lid.zf(x) - z) * ramp(0, 0.05, side(z) - std::fabs(x)), 0.020, k);
    };
    auto at = [&](int i, double z) {
        double xi = inner(z), xo = side(z), x = i < nA ? mix(-xo, -xi, double(i) / nA) : i <= nA + nB ? mix(-xi, xi, double(i - nA) / nB) : mix(xi, xo, double(i - nA - nB) / nA);
        z = std::min(z, lid.zf(x) - (B.d->form ? std::max(front, 0.10 * ramp(B.t.lx - 0.10, B.t.lx - 0.02, std::fabs(x))) : front) + 0.002); return V{x, B.top(x, z) - depth(x, z), z};
    };
    const int nx = 2 * nA + nB + 1;
    for (int k = 0; k < 2; ++k) {
        size_t f0 = m.F.size();
        sheet(m, nx, nz, [&](int i, int j) { V v = at(i, rows[size_t(j)]); v.y -= k ? 0.003 : 0; return v; }, [&](int i, int j) { return i >= nA && i < nA + nB && rows[size_t(j)] < zr - 1e-6 ? -1 : P; });
        m.towards(f0, {0, k ? -1.0 : 1.0, 0});
    }
    // its edge towards the engine turns down
    { std::vector<V> e; for (int j = 0; j < nz && rows[size_t(j)] < zr + 1e-6; ++j) e.push_back(at(nA, rows[size_t(j)])); for (int i = nA + 1; i < nA + nB; ++i) e.push_back(at(i, zr)); for (int j = nz - 1; j >= 0; --j) if (rows[size_t(j)] < zr + 1e-6) e.push_back(at(nA + nB, rows[size_t(j)]));
      size_t f0 = m.F.size(); sheet(m, int(e.size()), 2, [&](int i, int j) { V v = e[size_t(i)]; v.y -= j ? 0.022 : 0.0015; return v; }, [&](int, int) { return P; }); size_t f1 = m.F.size(); std::vector<std::array<int, 3>> F(m.F.begin() + long(f0), m.F.begin() + long(f1)); for (auto& q : F) m.tri(q[0], q[2], q[1], P); }
    if (!B.fine) return;
    auto on = [&](double x, double z, double h) { return V{x, B.top(x, z) - depth(x, z) + h, z}; };
    for (int i = -2; i <= 2; ++i) for (int r = 0; r < 2; ++r) {      // push clips
        double x = 0.17 * i, z = r ? lid.zf(x) - (B.d->form ? std::max(front, 0.10 * ramp(B.t.lx - 0.10, B.t.lx - 0.02, std::fabs(x))) + 0.022 : 0.035) : zr + 0.022; if (z < zr + 0.01) continue;
        if (std::fabs(x) > std::max(B.t.lx, 0.26) && z > B.t.lz - 0.06) continue;      // none over the headlamps' pockets
        plate(m, [=](double a, double c, double h) { return on(x + a, z + c, h); }, circle(0.0085, 14), -0.001, 0.0030, 0.0015, 1, B.m.rubber, B.m.rubber);
    }
    const double zc = 0.5 * (zr + zEnd - 0.01);
    if (zEnd - zr > 0.10) for (int i = -7; i <= 7; ++i) plate(m, [=](double a, double c, double h) { return on(0.034 * i + a, zc + c, h); }, rrect(0.013, 0.40 * (zEnd - zr), 0.005, 3), -0.001, 0.0040, 0.0020, 2, P, P);
    for (int s = -1; s <= 1; s += 2) {      // service lids in the corners
        double z = 0.5 * (zs + zr), xi = inner(z), xo = side(z), w = std::min(0.17, xo - xi - 0.05), l = std::min(0.15, zr - zs - 0.03), x = s * 0.5 * (xi + xo); if (w < 0.07 || l < 0.06) continue;
        plate(m, [=](double a, double c, double h) { return on(x + a, z + c, h); }, rrect(w, l, 0.022, 5), -0.001, 0.0065, 0.0030, 2, P, P);
        Chart q = [=](double a, double c, double h) { return on(x + 0.0 + a, z + c, h + 0.006); };
        if (B.t.xw - B.half() < 0.12) cap(m, q, 0.019, 0.010, s > 0 ? B.m.blue : B.m.yellow, 22);
    }
}

// rear engine under a short lid: a moulded deck across the opening with two cooling fans
void fanDeck(const Roof& roof, const Lid& lid, double f, int plastic, int metal, int rubber, Msh& m) {
    const double len = lid.z1 - lid.z0; if (len < 0.08) return;
    auto n = [&](double k, int lo) { return std::max(lo, int(std::lround(k / f))); };
    double W = 0; for (double s : lid.side) W = std::max(W, s);
    W += 0.014;
    const int nx = n(30, 10), nz = n(8, 3);
    // the lid's own outline: rear edge over x (the tail curves), front edge at its foremost row
    auto P = [&](double x, double z, double dy) { return V{x, roof(x, z) + dy, z}; };
    for (int k = 0; k < 2; ++k) {
        size_t f0 = m.F.size();
        sheet(m, 2 * nx + 1, nz + 1, [&](int i, int j) { double x = W * (double(i) / nx - 1), xl = std::min(std::fabs(x), W - 0.016), z = mix(lid.zb(xl) - 0.012, lid.zf(xl) + 0.012, double(j) / nz); return P(x, z, -0.055 - 0.025 * std::pow(1 - std::fabs(2.0 * j / nz - 1), 0.5) * (1 - std::pow(std::fabs(x) / W, 6)) - (k ? 0.003 : 0)); }, [&](int, int) { return plastic; });
        m.towards(f0, {0, k ? -1.0 : 1.0, 0});
    }
    const double r = std::min(0.105, 0.5 * len - 0.018), zc = 0.5 * (lid.z0 + lid.z1); if (r < 0.035) return;
    for (int s = -1; s <= 1; s += 2) {
        V o = P(s * 1.55 * std::max(r, 0.07), zc, -0.079); double sl = (roof(o.x, zc + 0.03) - roof(o.x, zc - 0.03)) / 0.06;
        Chart c = plane(o, {1, 0, 0}, V{0, -sl, -1}); if (c(0, 0, 1).y < o.y) c = plane(o, {1, 0, 0}, V{0, sl, 1});
        if (c(0, 0, 1).y < o.y) c = plane(o, {-1, 0, 0}, V{0, sl, 1});
        bezel(m, c, circle(r + 0.010, n(40, 12)), circle(r, n(40, 12)), 0, 0.011, 0.0015, 0.003, plastic, rubber);
        lathe(m, shifted(c, 0, 0, 0.002), {{0.30 * r, 0}, {0.29 * r, 0.007}, {0, 0.0085}}, n(24, 8), {plastic});
        if (f < 3) for (int k = 0; k < 9; ++k) {      // blades
            double a0 = 2 * PI * k / 9; size_t f0 = m.F.size();
            sheet(m, 5, 3, [&](int i, int j) { double q = mix(0.29, 0.95, i / 4.0) * r, a = a0 + 0.42 * (j / 2.0) + 0.35 * i / 4.0; return c(q * std::cos(a), q * std::sin(a), 0.0025 + 0.0030 * j); }, [&](int, int) { return metal; });
            m.towards(f0, {0, 1, 0});
        }
        if (f < 2) for (int k = 1; k <= 3; ++k) { std::vector<V> p; for (auto& q : circle(r * (0.30 + 0.22 * k), 40)) p.push_back(c(q.x, q.y, 0.0125)); tube(m, p, 0.0013, 5, metal, true); }
        if (f < 2) for (int k = 0; k < 4; ++k) { double a = PI * (0.25 + 0.5 * k); tube(m, {c(0.28 * r * std::cos(a), 0.28 * r * std::sin(a), 0.0125), c((r + 0.003) * std::cos(a), (r + 0.003) * std::sin(a), 0.0125)}, 0.0016, 5, metal); }
    }
}

// a felt-lined luggage box where the engine is somewhere else
void frontBoot(const Bay& B, Msh& m) {
    const double xw = B.t.xw - 0.016, c0 = 0.02, c1 = B.t.zb - B.t.za - 0.02, y0 = std::max(B.t.ybot + 0.02, B.t.ytop - 0.42);
    double ye = std::min(B.t.zb - B.t.za, B.t.lz > B.t.za + 0.2 ? B.t.lz - B.t.za : 1e9) - 0.015; const double L = std::min(c1, ye) - c0, cm = c0 + 0.5 * L;
    if (L < 0.2 || B.t.ytop - y0 < 0.08) return;
    const int rs = B.n(6, 2); Chart c = B.lie(0, cm, 0);
    auto o = rrect(2 * xw, L, 0.07, rs), i = rrect(2 * xw - 0.05, L - 0.05, 0.05, rs);
    bezel(m, c, o, i, B.t.ytop - 0.030, B.t.ytop - 0.012, y0, 0.006, B.m.plastic, B.m.felt);
    if (B.fine) {
        std::vector<V> p; for (auto& q : rrect(2 * xw - 0.022, L - 0.022, 0.06, 6)) p.push_back(c(q.x, q.y, B.t.ytop - 0.008));
        tube(m, p, 0.006, 8, B.m.rubber, true);
        plate(m, shifted(c, 0, 0, y0), rrect(2 * xw - 0.12, L - 0.12, 0.04, 4), 0, 0.008, 0.004, 2, B.m.felt, B.m.felt);
    }
}

// load space of a hatchback, estate or van: a floor above the crash rails, and the sill between floor and tailgate
void loadSpace(const Body& b, const EndGuide& g, const PanelSeams& s, double f, int felt, int plastic, int metal, Msh& m) {
    const Design& d = b.d;
    if (g.np < 4 || !s.ok || s.yTrunk > 100 || d.open_bed || (!d.is_hatch && !d.lid_rear)) return;
    const double yb = g.P[size_t(g.np - 1)][1], yt = g.P.back()[1], rail = yb + 0.42 * (std::min(double(s.yTail), yt) - yb) + 0.05, ySill = s.yTrunk - 0.006;
    double yF = rail + 0.068; if (yF > ySill - 0.004) yF = ySill - 0.004;
    if (yF < rail + 0.056) return;
    float a[3], n[3]; const int N = std::max(6, int(std::lround(26 / f)));
    const double R = d.Rar + 0.09, xIn = b.X(b.zR, d.rr) - d.tuck_r - d.twr - 0.085;
    // the sill follows the tail: (inset, height) from the opening's edge over the beam and down behind it
    struct Row { double in, y; }; const Row r[5] = {{0.022, ySill}, {0.030, ySill + 0.004}, {0.190, ySill + 0.004}, {0.200, ySill - 0.004}, {0.200, yF - 0.004}};
    double phi0 = 1; for (double p = 1; p > 0.05; p -= 0.02) { g.at(float(p), float((ySill - yb) / std::max(0.05, yt - yb)), a, n); if (n[2] < 0.55f) break; phi0 = p; }
    std::vector<V> edge;
    size_t f0 = m.F.size();
    sheet(m, 2 * N + 1, 5, [&](int i, int j) {
        double t = double(i) / N - 1, phi = phi0 + (1 - phi0) * (1 - std::fabs(t)), sx = t > 0 ? -1 : 1;
        g.at(float(phi), float((ySill - yb) / std::max(0.05, yt - yb)), a, n);
        double l = std::hypot(n[0], n[2]) + 1e-9, nx = i == N ? 0 : n[0] / l, nz = i == N ? 1 : n[2] / l;
        V v{sx * std::max(0.0, a[0] - nx * r[j].in - 0.03), r[j].y, -(a[2] - nz * r[j].in)};
        // where the tail rounds off towards the corners the sill stays inside it
        for (int q = 0; q < 12 && b.top_y(std::fabs(v.x), v.z) < v.y + 0.022; ++q) v.z += 0.015, v.x *= 0.97;
        v.y = std::min(v.y, b.top_y(std::fabs(v.x), v.z) - 0.022);
        if (j == 4) edge.push_back(v); return v; }, [&](int, int j) { return j == 2 ? plastic : j < 2 ? plastic : felt; });
    m.towards(f0, {0, 1, 0});
    if (f < 2) for (int k = -1; k <= 1; ++k) { std::vector<V> p; for (int i = N / 2; i <= 2 * N - N / 2; ++i) { double t = double(i) / N - 1, phi = phi0 + (1 - phi0) * (1 - std::fabs(t)); g.at(float(phi), float((ySill - yb) / std::max(0.05, yt - yb)), a, n); p.push_back({(t > 0 ? -1 : 1) * std::max(0.0, a[0] - 0.03), ySill + 0.0045, -(a[2] - 0.110 - 0.016 * k)}); } sweep(m, p, {0, 1, 0}, rrect(0.007, 0.004, 0.0015, 1), [](int) { return 1.0; }, metal); }
    if (!d.is_hatch) return;      // a boot has its own box
    // floor: from the sill to the back of the rear seat, narrow between the wheelhouses
    const double z1 = -b.zR > 0 ? b.zR + 0.10 : b.zR; const int M = std::max(5, int(std::lround(14 / f)));
    size_t f1 = m.F.size();
    sheet(m, 2 * N + 1, M + 1, [&](int i, int j) {
        V e = edge[size_t(i)]; double w = double(j) / M, z = mix(e.z, std::max(z1, e.z + 0.05), w), x = e.x;
        double lim = std::min(b.X(z, yF) - 0.105, std::fabs(z - b.zR) < R ? xIn : 1e9);
        double half = std::fabs(edge[0].x), k = half > 1e-6 ? x / half : 0;
        x = mix(x, k * lim, std::min(1.0, 3 * w)); if (std::fabs(x) > lim) x = std::copysign(lim, x);
        return V{x, yF, z}; }, [&](int, int) { return felt; });
    m.towards(f1, {0, 1, 0});
}

Part join(const char* name, std::vector<Msh>& out) {
    Part part; part.name = name; part.kind = PK_STATIC;
    std::vector<std::vector<uint32_t>> by(256);
    for (auto& m : out) {
        uint32_t base = uint32_t(part.verts.size());
        for (size_t i = 0; i < m.P.size(); ++i) { Vertex v{}; const V &p = m.P[i], &q = m.N[i]; v.pos[0] = float(p.x); v.pos[1] = float(p.y); v.pos[2] = float(p.z); v.nrm[0] = float(q.x); v.nrm[1] = float(q.y); v.nrm[2] = float(q.z); part.verts.push_back(v); }
        for (size_t i = 0; i < m.F.size(); ++i) for (int c : m.F[i]) by[size_t(m.M[i] & 255)].push_back(base + uint32_t(c));
    }
    for (int k = 0; k < 256; ++k) if (!by[size_t(k)].empty()) { part.submeshes.push_back({k, uint32_t(part.indices.size()), uint32_t(by[size_t(k)].size())}); part.indices.insert(part.indices.end(), by[size_t(k)].begin(), by[size_t(k)].end()); }
    return part;
}
}  // namespace

void fillBay(const BayPlan& p, const std::function<int(const char*)>& mat, double lodScale, std::vector<Msh>& out) {
    const double f = np_interp(lodScale, {1.0, 1.5, 2.2, 3.4}, {1.0, 1.7, 3.4, 5.0}); const Roof roof([&](double x, double z) { return std::min(p.top(x, z), p.most + 0.052); }, p.za - 0.10, p.zb + 0.10);
    TubDims t; t.ok = true; t.xw = p.xw; t.ybot = p.ybot; t.ytop = p.ytop; t.za = p.za; t.zb = p.zb; t.lx = p.xw; t.lz = p.zb + 1;
    Bay B{nullptr, nullptr, roof, t, p.rear ? -1.0 : 1.0, p.rear ? p.zb : p.za, 0, 0, f, Kind(p.look), lodScale < 1.9, false, {}};
    B.m = {mat("Eng_Cast"), mat("Eng_Plastic"), mat("Eng_Red"), mat("Eng_Tank"), mat("Eng_Yellow"), mat("Eng_Blue"), mat("Eng_Steel"), mat("Dash_Rubber"), mat("Door_Jamb_Paint"), mat("Dash_Metal"), mat("Carpet"), mat("Eng_Orange"), p.cover, p.cover >= 0 ? p.cover : mat("Eng_Red")};
    B.word = p.word; B.layout = p.layout; B.across = p.across; B.turbo = p.turbo; if (p.tower > 0) { B.tow = p.tower; B.towC = B.dir * (p.towerZ - B.z0); } B.len = B.lenB = p.zb - p.za - 0.02; if (B.len < 0.25) return;
    const size_t n0 = out.size(); Eng e;
    if (p.layout < 0) { out.emplace_back(); electricDrive(B, out.back()); e.hw = 0.5 * std::min(0.56, 2 * B.t.xw - 0.50); B.hwA = e.hw; out.emplace_back(); ancillaries(B, e, out.back()); }
    else { Bay X = B; e = planEngine(X); Bay A = X; A.cross = false; if (!e.cross) A.hwA = X.hwA; out.emplace_back(); engineItself(X, e, out.back()); if (!p.rear) carrier(A, e, out.back()); out.emplace_back(); ancillaries(A, e, out.back()); if (p.turbo) { out.emplace_back(); turbo(X, A, e, out.back()); } }
    for (size_t i = n0; i < out.size(); ++i) out[i].shade(40);
}

Part buildEngine(const Body& b, const HalfMesh& hm, const EndGuide& rear, const PanelSeams& s, const std::function<int(const char*)>& mat, double lodScale) {
    const Design& d = b.d; const std::string& st = d.style;
    const bool mid = st == "supercar" || st == "rear_engine";
    Kind kind = st == "van" || st == "pickup" || st == "offroad" ? EN_UPRIGHT : d.k_rail < 0.0545 && !mid && st != "suv" ? EN_CLASSIC : mid || st == "fastback_gt" || st == "coupe" ? EN_SPORT : EN_MODERN;
    const double f = np_interp(lodScale, {1.0, 1.5, 2.2, 3.4}, {1.0, 1.7, 3.4, 5.0});
    const TubDims front = auxEngineTub(b, hm), boot = auxBootTub(b, hm);
    const Lid lid(hm, LB_HOOD), tail(hm, LB_TRUNK);
    const Roof roofF(b, lid.z1 > lid.z0 ? std::min(lid.z0, front.ok ? front.za : lid.z0) - 0.06 : 0.0, lid.z1 > lid.z0 ? lid.z1 + 0.06 : 0.0), roofR(b, mid && tail.z1 > tail.z0 ? tail.z0 - 0.06 : 0.0, mid && tail.z1 > tail.z0 ? tail.z1 + 0.10 : 0.0);
    auto bay = [&](const TubDims& t, double dir) {
        Bay B{&b, &d, dir > 0 ? roofF : roofR, t, dir, dir > 0 ? t.za : t.zb, 0, 0, f, kind, lodScale < 1.9, !mid && dir > 0, {}};
        B.m = {mat("Eng_Cast"), mat("Eng_Plastic"), mat("Eng_Red"), mat("Eng_Tank"), mat("Eng_Yellow"), mat("Eng_Blue"), mat("Eng_Steel"), mat("Dash_Rubber"), mat("Door_Jamb_Paint"), mat("Dash_Metal"), mat("Carpet"), mat("Eng_Yellow"), -1, mat("Eng_Red")};
        B.len = t.zb - t.za - 0.02;
        if (dir > 0) B.len = std::min(B.len, auxFrontPoint(b, 0.0, 0.5).z - 0.285 - t.za);      // the radiator pack of the crash structure
        B.lenB = B.len;
        if (dir > 0 && t.lz < t.za + B.len) B.lenB = std::max(0.2, t.lz - t.za - 0.01);
        // a worked tail (shelf and centre cove) sits further in than the lid's rear edge: keep the rear bay's hoses behind it
        if (dir < 0 && d.form) { const double cut = std::min(0.5 * B.len - 0.15, d.tail_shelf + d.tail_cove); if (cut > 0) B.len -= cut, B.lenB -= cut; }
        return B;
    };
    std::vector<Msh> out(6);
    std::vector<std::function<void(Msh&)>> job(6, [](Msh&) {});
    Bay F = bay(front, 1), E = bay(mid ? boot : front, mid ? -1 : 1);
    Bay X = E; Eng eng; if (E.t.ok && E.len > 0.30) eng = planEngine(X);      // X: the engine's own frame, A: the bay around it
    Bay A = X; A.cross = false;
    if (front.ok) job[0] = [&](Msh& m) { structure(F, m); if (mid) frontBoot(F, m); }, job[4] = [&](Msh& m) { covers(F, lid, m); };
    if (E.t.ok && E.len > 0.30) { job[1] = [&](Msh& m) { engineItself(X, eng, m); if (!mid) { carrier(A, eng, m); fans(A, m); } }; job[2] = [&](Msh& m) { ancillaries(A, eng, m); }; }
    else if (mid && !d.lid_rear) { job[1] = [&](Msh& m) { fanDeck(roofR, tail, f, mat("Eng_Plastic"), mat("Eng_Steel"), mat("Dash_Rubber"), m); }; }
    job[3] = [&](Msh& m) { loadSpace(b, rear, s, f, mat("Carpet"), mat("Eng_Plastic"), mat("Dash_Metal"), m); };
    parallelTasks(6, [&](int i) { job[size_t(i)](out[size_t(i)]); out[size_t(i)].shade(i == 0 ? 34 : 40); });
    return join("Engine", out);
}

}  // namespace vg::gen
