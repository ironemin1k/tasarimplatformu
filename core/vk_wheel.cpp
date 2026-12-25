// vk_wheel.cpp - rim designs built at run time (see vk_wheel.h)
//
// A rim is a turned barrel with a lip, a turned hub and one sector of the face that is repeated around the axle. A
// sector is lofted from the hub to the barrel: at every radius it has an angle, a half width, a front height and a back
// height. Slim sectors are spokes; sectors that touch their neighbours leave holes between them, so discs with round or
// oval openings come from the same loft.
#include "vk_wheel.h"
#include "vk_cabin_mesh.h"
#include <functional>
#include <map>
#include <memory>
#include <mutex>

namespace vg {
using namespace gen::cab;
namespace {
enum { WM_MAIN, WM_BARREL, WM_CHROME, WM_BLACK, WM_FACE, WM_STEEL, WM_COUNT };
constexpr double R = RIM_R, X0 = RIM_X0, X1 = RIM_X1;

struct Look { const char* name; int main; bool polishedLip, darkBarrel; };      // main: 0 silver, 1 gunmetal, 2 black, 3 painted steel, 4 polished
const Look LOOK[] = {
    {"Çelik jant", 3, false, true},
    {"Telli jant", 4, true, false},
    {"Klasik beş kol", 1, true, false},
    {"Çapraz örgü", 0, true, false},
    {"Türbin", 0, false, false},
    {"Dövme çift Y", 1, false, true},
    {"Arazi kilitli", 2, false, true},
    {"Delikli monoblok", 0, false, false},
    {"Elmas kesim on kol", 2, false, true},
    {"Yaprak", 4, true, true},
    {"İnce yedi çift kol", 1, false, true},
    {"Pervane bıçak", 2, false, true},
    {"Çelik, krom çember", 3, true, true},
    {"Ralli sekiz kol", 0, false, true},
    {"Yelpaze disk", 0, false, true},
    {"Altı kol klasik", 4, true, true},
    {"Kasırga", 1, false, true},
    {"Yirmi ince kol", 0, false, true},
    {"Yıldız, ayrık kol", 0, false, true},
    {"Dört yuva", 4, true, true},
    {"Beş çift kol", 0, false, true},
    {"Kapak, on iki dilim", 0, false, true},
    {"Altı blok", 2, false, true},
    {"Merkez somun Y", 1, false, true},
    {"Kapalı bıçak", 2, false, true},
    {"Rüzgâr gülü", 6, false, true},
};
constexpr int COUNT = int(sizeof(LOOK) / sizeof(LOOK[0]));

struct Rib {      // one lofted sector; every function takes the radius
    std::function<double(double)> ang, half, front, back;      // angle, half width (m along the arc), x of the front, x of the back
    double r0, r1, bevel = 0.0030, crown = 0, groove = 0, tilt = 0;      // crown: middle stands out; groove: channel along the middle; tilt: one edge deeper
    int face = WM_MAIN, side = WM_MAIN, steps = 20;
    std::vector<double> at;      // more radii that need a row
    std::function<double(double)> edge;      // scales the bevel along the way
};

struct Rim {
    Msh m; double f; int lod;
    int n(double k, int lo) const { return std::max(lo, int(std::lround(k / f))); }
    static V pt(double r, double a, double x) { return {x, r * std::cos(a), r * std::sin(a)}; }

    void turned(const std::vector<P2>& pr, const std::vector<int>& mats, int seg, bool closed = true) {      // pr: (radius, how far out)
        lathe(m, [](double x, double y, double z) { return V{-z, x, y}; }, pr, seg, mats, closed);
    }
    void ribs(const Rib& b, int count) {
        std::vector<double> rs; const int N = n(b.steps, 5);
        for (int i = 0; i <= N; ++i) rs.push_back(mix(b.r0, b.r1, 0.5 - 0.5 * std::cos(PI * i / N)));
        for (double r : b.at) rs.push_back(r);
        std::sort(rs.begin(), rs.end());
        for (size_t i = 1; i < rs.size();) if (rs[i] - rs[i - 1] < 5e-5) rs.erase(rs.begin() + long(i)); else ++i;
        // section, across from -1 to 1: back edge, side, rounded edge, front, rounded edge, side, back edge
        const int arc = lod == 0 ? 3 : lod == 1 ? 2 : 1, mid = b.groove > 0 ? 6 : b.crown != 0 ? (lod < 2 ? 5 : 3) : (lod < 2 ? 3 : 2);
        const int C = 2 + 2 * (arc + 1) + mid - 2;
        for (int c = 0; c < count; ++c) {
            const double a0 = 2 * PI * c / count; const int b0 = int(m.P.size()); const size_t f0 = m.F.size();
            for (double r : rs) {
                // a spoke that runs to the edge opens out and rises into the lip, as cast metal does: no cut end stands in front of the barrel
                const double into = b.r1 > R * 0.955 ? ramp(R * 0.835, R * 0.950, r) : 0;
                const double hw = b.half(r) + 0.0075 * into * into * into, xf = mix(b.front(r), X0 + 0.0014, into * into), xb = b.back(r), a = a0 + b.ang(r), bv = std::min({b.bevel * (b.edge ? b.edge(r) : 1.0), 0.45 * hw, 0.6 * (xb - xf)});
                auto put = [&](double u, double x) { m.v(pt(r, a + u / r, x + (hw > 1e-6 ? b.tilt * u / hw * ramp(b.r0, b.r0 + 0.02, r) * ramp(b.r1 - 0.002, b.r1 - 0.030, r) : 0) * std::min(1.0, (xb - x) / std::max(1e-4, xb - xf)))); };
                put(-hw, xb);
                for (int k = 0; k <= arc; ++k) { const double q = 0.5 * PI * k / arc; put(-hw + bv * (1 - std::cos(q)), xf + bv * (1 - std::sin(q))); }
                const double w = hw - bv;
                for (int k = 1; k + 1 < mid; ++k) {
                    double u, x = xf;
                    if (b.groove > 0) { const double g[6] = {-1, -0.50, -0.30, 0.30, 0.50, 1}; u = g[k]; x += k == 2 || k == 3 ? b.groove : 0; }
                    else { u = -1 + 2.0 * k / (mid - 1); x -= b.crown * (1 - u * u); }
                    put(u * w, x);
                }
                for (int k = arc; k >= 0; --k) { const double q = 0.5 * PI * k / arc; put(hw - bv * (1 - std::cos(q)), xf + bv * (1 - std::sin(q))); }
                put(hw, xb);
            }
            const int K = int(rs.size());
            for (int i = 0; i + 1 < K; ++i) for (int j = 0; j < C; ++j) {
                const int j2 = (j + 1) % C; const bool front = j >= 1 + arc && j < C - 2 - arc;
                const bool channel = b.groove > 0 && j == 1 + arc + 2;
                m.quad(b0 + i * C + j, b0 + i * C + j2, b0 + (i + 1) * C + j2, b0 + (i + 1) * C + j, front && !channel ? b.face : b.side);
            }
            m.outward(f0);
        }
    }
    // Disc with `count` openings: at radius r an opening is hole(r) metres to either side of its middle
    void disc(int count, double r0, double r1, double h0, double h1, const std::function<double(double)>& hole, const std::function<double(double)>& front, double thick, double bevel, int face, int side) {
        Rib b; b.r0 = r0; b.r1 = r1; b.bevel = bevel; b.face = face; b.side = side; b.steps = 14;
        b.ang = [](double) { return 0.0; }; b.front = front; b.back = [=](double r) { return front(r) + thick; };
        b.half = [=](double r) { return std::max(0.002, PI * r / count - hole(r)); };
        const int K = n(16, 6);
        for (int k = 0; k <= K; ++k) b.at.push_back(mix(h0, h1, 0.5 - 0.5 * std::cos(PI * k / K)));
        b.edge = [=](double r) { return std::max(0.02, std::min(1.0, hole(r) / (1.6 * bevel))); };      // no groove where the sectors meet
        Rib mid = b; mid.r0 = h0; mid.r1 = h1; mid.steps = K; mid.at.clear();
        ribs(mid, count);
        // the solid parts inside and outside of the openings
        const int seg = n(120, 30), S = 5; const double g = 0.0006;
        std::vector<P2> in, out;
        for (int k = 0; k <= S; ++k) { const double r = mix(r0, h0 + g, double(k) / S); in.push_back({r, -front(r)}); }
        in.push_back({h0 + g, -front(h0) - thick}); in.push_back({r0, -front(r0) - thick});
        out.push_back({h1 - g, -front(h1) - thick});
        for (int k = 0; k <= S; ++k) { const double r = mix(h1 - g, r1, double(k) / S); out.push_back({r, -front(r)}); }
        out.push_back({r1, -front(r1) - thick});
        std::vector<int> mi(in.size(), face), mo(out.size(), face); mi[S] = mi[S + 1] = side; mo[0] = side;
        turned(in, mi, seg); turned(out, mo, seg);
    }
    void barrel(double inner, double lip, bool polished) {      // inner: clear radius behind the face; lip: width of the outer lip
        const int L = polished ? WM_CHROME : WM_MAIN, B = WM_BARREL, seg = n(112, 28);
        std::vector<P2> p = {{R * 0.900, 0.02}, {R * 1.000, -X0 - 0.012}, {R * 1.002, -X0 - 0.004}, {R * 0.996, -X0 - 0.0008}, {R * 0.986, -X0}, {R * 0.968, -X0 - 0.0004}, {R * 0.958, -X0 - 0.003}, {R * 0.953, -X0 - 0.007}};
        std::vector<int> t = {B, L, L, L, L, L, L};
        p.push_back({R * 0.948, -X0 - 0.007 - lip}); t.push_back(L);
        p.push_back({R * 0.940, -X0 - 0.012 - lip}); t.push_back(L);
        p.push_back({inner + 0.006, -X0 - 0.030 - lip}); t.push_back(polished ? WM_CHROME : B);
        p.push_back({inner, -X0 - 0.044 - lip}); t.push_back(polished ? WM_CHROME : B);
        p.push_back({inner + 0.002, -X1 + 0.040}); t.push_back(B);
        p.push_back({R * 0.955, -X1 + 0.010}); t.push_back(B);
        p.push_back({R * 0.985, -X1}); t.push_back(B);
        p.push_back({R * 1.000, -X1 + 0.006}); t.push_back(B);
        p.push_back({R * 0.900, 0.02}); t.push_back(B);
        // drawn as an open sheet with known facing: the profile runs round the ring from outside to inside
        const size_t f0 = m.F.size(); turned(p, t, seg, false);
        double vol = 0; for (size_t i = f0; i < m.F.size(); ++i) vol += dot(m.P[size_t(m.F[i][0])], cross(m.P[size_t(m.F[i][1])], m.P[size_t(m.F[i][2])]));
        if (vol < 0) m.flip(f0);
    }
    void hub(double r, double front, double back, double recess, int mat) {      // pad for the bolts
        const double b = 0.0030;
        turned({{0, -back}, {r, -back}, {r, -front - b}, {r - 0.3 * b, -front - 0.3 * b}, {r - b, -front}, {0.038, -front}, {0.0365, -front - 0.0008}, {0.0350, -front - recess}, {0, -front - recess}}, {mat, mat, mat, mat, mat, mat, WM_BLACK, WM_BLACK}, n(56, 16));
    }
    void bolts(int count, double r, double x, int mat, double size = 0.0088) {
        for (int k = 0; k < count; ++k) {
            const double a = 2 * PI * (k + 0.5) / count; const V c = pt(r, a, x), u = unit(V{0, std::cos(a), std::sin(a)}), w{0, -std::sin(a), std::cos(a)};
            const Chart h = [=](double p, double q, double z) { return c + u * p + w * q + V{-z, 0, 0}; };
            if (lod < 2) lathe(m, h, {{size + 0.0042, -0.002}, {size + 0.0042, 0.0004}, {size + 0.0030, 0.0007}, {size + 0.0006, 0.0005}, {size + 0.0006, -0.002}}, n(14, 8), {WM_BLACK});
            lathe(m, h, {{size, -0.004}, {size, 0.0085}, {size * 0.80, 0.0115}, {size * 0.45, 0.0128}, {0, 0.0132}}, 6, {mat});
        }
    }
    void cap(double r, double x, double dome, int mat, int ring) {
        turned({{r, -x - 0.006}, {r, -x + 0.0010}, {r - 0.0012, -x + 0.0022}, {r - 0.0032, -x + 0.0022}, {r - 0.0042, -x + 0.0014}, {0.75 * r, -x + 0.0014 + 0.45 * dome}, {0.4 * r, -x + 0.0014 + 0.85 * dome}, {0, -x + 0.0014 + dome}}, {ring, ring, ring, ring, mat, mat, mat}, n(36, 12));
    }
};

// a spoke that widens towards its ends
std::function<double(double)> waisted(double r0, double r1, double w0, double wm, double w1, double soft = 2.2) {
    return [=](double r) { const double s = clamp01((r - r0) / (r1 - r0)); return wm + (w0 - wm) * std::pow(1 - s, soft) + (w1 - wm) * std::pow(s, soft + 0.8); };
}
std::function<double(double)> dish(double r0, double r1, double x0, double x1, double pw = 1.6) {      // concave from the hub out to the lip
    return [=](double r) { return mix(x0, x1, std::pow(clamp01((r - r0) / (r1 - r0)), pw)); };
}
std::function<double(double)> flat(double v) { return [=](double) { return v; }; }
std::function<double(double)> oval(double rc, double half, double wide, double p = 2) {      // opening around radius rc
    return [=](double r) { const double q = std::fabs(r - rc) / half; return q >= 1 ? 0.0 : wide * std::pow(1 - std::pow(q, p), 1 / p); };
}

Part build(int kind, int lod) {
    Rim b; b.lod = lod; static const double K[4] = {1.0, 1.7, 2.9, 5.0}; b.f = K[std::min(3, std::max(0, lod))];
    const bool pol = LOOK[kind].polishedLip; const double rb = R * 0.885, rs = R * 0.962, back = -0.0660;
    auto rib = [&](double r0, double r1) { Rib q; q.r0 = r0; q.r1 = r1; q.back = [=](double r) { return mix(back, -0.076, ramp(0.72 * R, 0.93 * R, r)); }; q.ang = flat(0); return q; };
    switch (kind) {
    case 0: {      // pressed steel with a small chrome hub cap
        b.barrel(rb, 0.006, false);
        auto x = [](double r) { return mix(-0.0830, -0.1010, ramp(0.080, 0.128, r)) + 0.022 * ramp(0.158, 0.216, r) - 0.006 * ramp(0.066, 0.050, r); };
        b.disc(12, 0.040, R * 0.90, 0.166, 0.200, oval(0.183, 0.017, 0.0165, 2.3), x, 0.0048, 0.0016, WM_MAIN, WM_MAIN);
        b.turned({{0.090, 0.070}, {0.090, 0.0905}, {0.0885, 0.0930}, {0.084, 0.0945}, {0.074, 0.0990}, {0.058, 0.1045}, {0.036, 0.1085}, {0, 0.1100}}, {WM_CHROME}, b.n(64, 18));
        break;
    }
    case 1: {      // wires, laced in two rows, with a two-eared centre nut
        b.barrel(R * 0.895, 0.016, true);
        const int N = lod == 0 ? 36 : lod == 1 ? 36 : 24, c = lod == 0 ? 6 : lod == 1 ? 4 : 3;
        for (int row = 0; row < 2; ++row) for (int k = 0; k < N; ++k) {
            const double a = 2 * PI * (k + 0.5 * row) / N, s = (k & 1) ? 1 : -1, lean = (row ? 0.42 : 0.62) * s;
            const V p = Rim::pt(row ? 0.036 : 0.040, a, row ? -0.1000 : -0.0720), q = Rim::pt(R * 0.905, a + lean * (row ? 0.75 : 0.62), row ? -0.0660 : -0.0780);
            tube(b.m, {p, q}, 0.0019, c, WM_CHROME, false, 0);
            if (lod == 0) tube(b.m, {q + (p - q) * 0.060, q}, 0.0031, 6, WM_CHROME, false, 1);
        }
        b.turned({{0, 0.055}, {0.046, 0.055}, {0.047, 0.068}, {0.043, 0.074}, {0.034, 0.080}, {0.034, 0.096}, {0.039, 0.100}, {0.039, 0.106}, {0.033, 0.110}, {0.020, 0.112}, {0, 0.112}}, {WM_CHROME}, b.n(48, 14));
        b.turned({{0.026, 0.108}, {0.026, 0.119}, {0.022, 0.124}, {0.012, 0.127}, {0, 0.1275}}, {WM_CHROME}, b.n(32, 10));
        for (int e = 0; e < 2; ++e) { Rib q = rib(0.012, 0.058); q.ang = flat(e * PI + 0.5); q.half = [](double r) { return mix(0.0155, 0.0085, ramp(0.015, 0.057, r)) * std::sqrt(std::max(0.05, 1 - std::pow(clamp01((r - 0.046) / 0.0125), 2))); }; q.front = [](double r) { return mix(-0.1270, -0.1215, ramp(0.012, 0.058, r)); }; q.back = [](double r) { return mix(-0.112, -0.1165, ramp(0.012, 0.040, r)); }; q.face = q.side = WM_CHROME; q.crown = 0.0012; q.steps = 12; b.ribs(q, 1); }
        break;
    }
    case 2: {      // five broad tapered spokes, recessed inside a deep polished lip
        b.barrel(rb, 0.026, true);
        Rib q = rib(0.050, R * 0.935); q.half = waisted(0.050, R * 0.93, 0.033, 0.0185, 0.0270, 1.9); q.front = [](double r) { return mix(-0.0925, -0.0850, ramp(0.06, 0.235, r)); }; q.back = [](double) { return -0.0640; };
        q.bevel = 0.0040; q.crown = 0.0030; q.steps = 24; b.ribs(q, 5);
        b.disc(5, 0.204, R * 0.935, 0.2045, 0.2046, flat(0), [](double) { return -0.0815; }, 0.012, 0.002, WM_MAIN, WM_MAIN);
        b.hub(0.072, -0.0930, back, 0.003, WM_MAIN); b.bolts(5, 0.0545, -0.0930, WM_CHROME); b.cap(0.0340, -0.0925, 0.004, WM_CHROME, WM_CHROME);
        break;
    }
    case 3: {      // two sets of thin spokes crossing each other, bolted lip
        b.barrel(rb, 0.020, true);
        for (int s = -1; s <= 1; s += 2) {
            Rib q = rib(0.046, R * 0.935); q.ang = [=](double r) { const double t = clamp01((r - 0.046) / (R * 0.935 - 0.046)); return s * (0.30 - 0.56 * std::pow(t, 0.85)); };
            q.half = waisted(0.046, R * 0.93, 0.0060, 0.0042, 0.0060); const double lift = s > 0 ? 0.0005 : 0; q.front = [=](double r) { return mix(-0.0820, -0.0930, std::pow(clamp01((r - 0.05) / 0.19), 1.3)) - lift; };
            q.back = [](double) { return -0.0690; }; q.bevel = 0.0022; q.steps = 18; b.ribs(q, 16);
        }
        b.turned({{0.224, 0.070}, {0.224, 0.0935}, {0.2255, 0.0952}, {0.2440, 0.0952}, {0.2460, 0.0930}, {0.2460, 0.070}}, {WM_MAIN}, b.n(112, 28));
        if (lod < 2) for (int k = 0; k < 32; ++k) { const V c = Rim::pt(0.2345, 2 * PI * (k + 0.5) / 32, -0.0952); lathe(b.m, [=](double x, double y, double z) { return c + V{-z, x, y}; }, {{0.0036, -0.001}, {0.0036, 0.0018}, {0.0024, 0.0030}, {0, 0.0032}}, lod ? 5 : 8, {WM_CHROME}); }
        b.hub(0.071, -0.0850, back, 0.003, WM_MAIN); b.bolts(5, 0.0545, -0.0850, WM_CHROME); b.cap(0.0340, -0.0850, 0.004, WM_BLACK, WM_CHROME);
        break;
    }
    case 4: {      // many slanted blades around a flat centre
        b.barrel(rb, 0.004, false);
        Rib q = rib(0.098, R * 0.940); q.ang = [](double r) { return 0.16 * clamp01((r - 0.098) / 0.14); }; q.half = [](double r) { return PI * r / 20 - mix(0.0035, 0.0125, ramp(0.105, 0.165, r)) * (1 - 0.65 * ramp(0.205, 0.238, r)); };
        q.front = [](double r) { return mix(-0.1000, -0.1045, ramp(0.10, 0.24, r)); }; q.back = [](double) { return -0.0860; }; q.tilt = 0.0062; q.bevel = 0.0024; q.steps = 14; b.ribs(q, 20);
        b.turned({{0, 0.066}, {0.092, 0.066}, {0.1035, 0.084}, {0.1035, 0.0985}, {0.1010, 0.1010}, {0.072, 0.1010}, {0.069, 0.0995}, {0.066, 0.0920}, {0.038, 0.0920}, {0.0365, 0.0905}, {0, 0.0905}}, {WM_MAIN, WM_MAIN, WM_MAIN, WM_MAIN, WM_FACE, WM_MAIN, WM_MAIN, WM_MAIN, WM_BLACK, WM_BLACK}, b.n(72, 20));
        b.turned({{0.2265, 0.080}, {0.2265, 0.1040}, {0.2285, 0.1062}, {0.2470, 0.1062}, {0.2480, 0.080}}, {WM_MAIN, WM_MAIN, WM_FACE, WM_MAIN}, b.n(112, 28));
        b.bolts(5, 0.0520, -0.0920, WM_CHROME, 0.0078); b.cap(0.0350, -0.0925, 0.005, WM_BLACK, WM_CHROME);
        break;
    }
    case 5: {      // seven forks: a stem that parts into two arms
        b.barrel(rb, 0.002, false);
        const double rf = 0.128;
        for (int s = -1; s <= 1; s += 2) {
            Rib q = rib(0.052, rs); q.ang = [=](double r) { const double t = clamp01((r - rf * 0.72) / (rs - rf * 0.72)); return s * (0.052 * 0.055 / std::max(0.055, r * 0.9) + 0.205 * std::pow(t, 1.15)); };
            q.half = waisted(0.052, rs, 0.0105, 0.0066, 0.0100); q.front = dish(0.052, rs, -0.0800, -0.1125, 1.35); q.back = [=](double r) { return std::max(back - 0.004, 0.0) + mix(back, -0.088, ramp(0.13, 0.235, r)); };
            q.bevel = 0.0020; q.groove = 0; q.steps = 26; q.face = WM_FACE; b.ribs(q, 7);
        }
        b.hub(0.066, -0.0805, back, 0.003, WM_MAIN); b.bolts(5, 0.0525, -0.0805, WM_BLACK); b.cap(0.0335, -0.0800, 0.003, WM_BLACK, WM_FACE);
        break;
    }
    case 6: {      // eight windows and a bolted ring that clamps the tyre
        b.barrel(rb, 0.006, false);
        auto x = [](double r) { return mix(-0.0830, -0.0980, ramp(0.085, 0.150, r)); };
        b.disc(8, 0.040, R * 0.93, 0.122, 0.206, [](double r) { const double q = std::fabs(r - 0.164) / 0.042; return q >= 1 ? 0.0 : mix(0.0180, 0.0370, (r - 0.122) / 0.084) * std::pow(1 - std::pow(q, 5), 0.2); }, x, 0.016, 0.0036, WM_MAIN, WM_MAIN);
        b.turned({{0.2210, 0.100}, {0.2210, 0.1190}, {0.2230, 0.1212}, {0.2590, 0.1212}, {0.2620, 0.1180}, {0.2620, 0.108}}, {WM_FACE}, b.n(112, 28));
        const int B = lod == 0 ? 24 : lod == 1 ? 24 : 12;
        for (int k = 0; k < B; ++k) { const V c = Rim::pt(0.2405, 2 * PI * (k + 0.5) / B, -0.1212); const double z = 2 * PI * (k + 0.5) / B; lathe(b.m, [=](double u, double v, double h) { return c + V{-h, u * std::cos(z) - v * std::sin(z), u * std::sin(z) + v * std::cos(z)}; }, {{0.0062, -0.001}, {0.0062, 0.0042}, {0.0050, 0.0054}, {0, 0.0056}}, 6, {WM_STEEL}); }
        b.hub(0.080, -0.0850, back, 0.003, WM_MAIN); b.bolts(6, 0.0590, -0.0850, WM_STEEL);
        b.turned({{0.0400, 0.080}, {0.0400, 0.1080}, {0.0375, 0.1110}, {0.0260, 0.1120}, {0.0245, 0.1100}, {0, 0.1100}}, {WM_BLACK}, b.n(36, 12));
        break;
    }
    case 7: {      // smooth disc with a ring of round holes
        b.barrel(rb, 0.003, false);
        auto x = [](double r) { return -0.0980 - 0.0085 * std::sin(PI * clamp01((r - 0.05) / 0.20)) + 0.004 * ramp(0.10, 0.07, r); };
        b.disc(15, 0.040, R * 0.945, 0.1695, 0.2085, oval(0.189, 0.0195, 0.0195), x, 0.014, 0.0030, WM_MAIN, WM_BARREL);
        b.turned({{0.0700, 0.066}, {0.0700, 0.0955}, {0.0660, 0.0990}, {0.0350, 0.1015}, {0, 0.1025}}, {WM_MAIN}, b.n(56, 16));
        b.bolts(5, 0.0850, -0.0985, WM_BLACK, 0.0072); b.cap(0.0290, -0.1018, 0.001, WM_BLACK, WM_CHROME);
        break;
    }
    case 8: {      // ten straight spokes with a machined front
        b.barrel(rb, 0.002, false);
        Rib q = rib(0.052, rs); q.half = waisted(0.052, rs, 0.0150, 0.0084, 0.0125, 2.0); q.front = dish(0.052, rs, -0.0830, -0.1130, 1.7); q.bevel = 0.0022; q.steps = 22; q.face = WM_FACE; q.groove = 0; b.ribs(q, 10);
        b.hub(0.069, -0.0838, back, 0.003, WM_MAIN); b.bolts(5, 0.0535, -0.0838, WM_CHROME); b.cap(0.0340, -0.0835, 0.003, WM_BLACK, WM_FACE);
        break;
    }
    case 9: {      // five broad petals on a dark ground
        b.barrel(rb, 0.016, true);
        auto x = [](double r) { return -0.0930 - 0.0070 * std::sin(PI * clamp01((r - 0.045) / 0.20)); };
        Rib q = rib(0.056, R * 0.915); q.half = [](double r) { const double t = clamp01((r - 0.056) / 0.182); return std::min(mix(0.0300, 0.0980, t), PI * r / 5 - 0.0085) * std::sqrt(std::max(0.004, 1 - std::pow(clamp01((t - 0.66) / 0.345), 2.6))); };
        q.front = x; q.back = [=](double r) { return x(r) + 0.012; }; q.bevel = 0.0036; q.crown = 0.0022; q.steps = 30; q.side = WM_BLACK; b.ribs(q, 5);
        b.disc(5, 0.040, R * 0.94, 0.112, 0.214, [](double r) { const double q = std::fabs(r - 0.163) / 0.051; return q >= 1 ? 0.0 : 0.0125 * std::pow(1 - std::pow(q, 3), 1 / 3.0); }, [=](double r) { return x(r) + 0.0095; }, 0.010, 0.002, WM_BLACK, WM_BLACK);
        // the disc's openings lie between the petals
        b.hub(0.066, -0.0985, back, 0.002, WM_MAIN); b.bolts(5, 0.0500, -0.0985, WM_CHROME, 0.0080); b.cap(0.0310, -0.0990, 0.005, WM_CHROME, WM_CHROME);
        break;
    }
    case 10: {      // seven slim pairs
        b.barrel(rb, 0.002, false);
        for (int s = -1; s <= 1; s += 2) { Rib q = rib(0.054, rs); q.ang = [=](double r) { return s * (0.0105 / r + 0.030 * clamp01((r - 0.06) / 0.18)); }; q.half = waisted(0.054, rs, 0.0085, 0.0056, 0.0090, 2.4); q.front = dish(0.054, rs, -0.0790, -0.1125, 1.5); q.bevel = 0.0022; q.steps = 22; b.ribs(q, 7); }
        b.hub(0.067, -0.0800, back, 0.003, WM_MAIN); b.bolts(5, 0.0530, -0.0800, WM_CHROME); b.cap(0.0335, -0.0795, 0.003, WM_BLACK, WM_CHROME);
        break;
    }
    case 12: {      // pressed steel with slots, a bright ring round it and a domed cap: the good wheel of a small car
        b.barrel(rb, 0.010, true);
        auto x = [](double r) { return mix(-0.0800, -0.0985, ramp(0.080, 0.130, r)) + 0.026 * ramp(0.160, 0.212, r); };
        b.disc(10, 0.040, R * 0.90, 0.170, 0.196, oval(0.183, 0.013, 0.0230, 3.2), x, 0.0048, 0.0016, WM_MAIN, WM_MAIN);
        b.turned({{0.2130, 0.070}, {0.2130, 0.0900}, {0.2160, 0.1010}, {0.2230, 0.1090}, {0.2360, 0.1150}, {0.2480, 0.1168}, {0.2530, 0.1150}, {0.2530, 0.1000}}, {WM_CHROME}, b.n(120, 30));
        b.turned({{0.1080, 0.070}, {0.1080, 0.0960}, {0.1060, 0.0990}, {0.1000, 0.1005}, {0.0960, 0.0990}, {0.0850, 0.1080}, {0.0660, 0.1160}, {0.0400, 0.1210}, {0, 0.1225}}, {WM_CHROME}, b.n(72, 20));
        break;
    }
    case 13: {      // eight stout spokes, a deep centre and a flat outer ring: the wheel of a rally car
        b.barrel(rb, 0.004, false);
        auto x = [](double r) { return mix(-0.0780, -0.1030, std::pow(clamp01((r - 0.060) / 0.150), 1.5)); };
        b.disc(8, 0.044, R * 0.94, 0.100, 0.210, [](double r) { const double q = std::fabs(r - 0.158) / 0.052; return q >= 1 ? 0.0 : mix(0.0205, 0.0545, clamp01((r - 0.106) / 0.104)) * std::pow(1 - std::pow(q, 4.5), 1 / 4.5); }, x, 0.026, 0.0040, WM_MAIN, WM_MAIN);
        b.turned({{0.2160, 0.080}, {0.2160, 0.1080}, {0.2185, 0.1105}, {0.2430, 0.1125}, {0.2470, 0.1100}}, {WM_MAIN}, b.n(112, 28));
        b.hub(0.062, -0.0800, back, 0.003, WM_MAIN); b.bolts(4, 0.0490, -0.0800, WM_STEEL, 0.0095); b.cap(0.0300, -0.0800, 0.004, WM_BLACK, WM_BLACK);
        break;
    }
    case 14: {      // a closed fan: twenty shovels on a flat disc
        b.barrel(rb, 0.004, false);
        const auto x = [](double r) { return -0.0985 - 0.0100 * std::sin(PI * clamp01((r - 0.055) / 0.19)); };
        b.disc(20, 0.060, R * 0.945, 0.128, 0.216, [](double r) { const double q = std::fabs(r - 0.172) / 0.044; return q >= 1 ? 0.0 : 0.0105 * std::pow(1 - std::pow(q, 3), 1 / 3.0); }, x, 0.012, 0.0020, WM_MAIN, WM_BLACK);
        { Rib q = rib(0.126, 0.218); q.ang = [](double r) { return 0.0125 / r; }; q.half = [](double r) { return 0.0080 * std::pow(std::max(0.03, 1 - std::pow(std::fabs(r - 0.172) / 0.047, 4)), 0.4); }; q.front = [=](double r) { return x(r) - 0.0055; }; q.back = [=](double r) { return x(r) + 0.004; }; q.tilt = 0.0045; q.bevel = 0.0016; q.steps = 12; b.ribs(q, 20); }
        b.turned({{0.0900, 0.070}, {0.0900, 0.1020}, {0.0860, 0.1050}, {0.0560, 0.1060}, {0.0540, 0.1030}, {0, 0.1030}}, {WM_MAIN, WM_MAIN, WM_MAIN, WM_BLACK, WM_BLACK}, b.n(64, 18));
        b.bolts(5, 0.0700, -0.1056, WM_STEEL, 0.0070); b.cap(0.0360, -0.1030, 0.008, WM_MAIN, WM_CHROME);
        break;
    }
    case 15: {      // six slender rounded spokes in a deep bright lip
        b.barrel(rb, 0.022, true);
        Rib q = rib(0.046, R * 0.935); q.half = waisted(0.046, R * 0.93, 0.0215, 0.0105, 0.0190, 2.2); q.front = [](double r) { return mix(-0.0960, -0.0850, ramp(0.05, 0.235, r)); }; q.back = [](double) { return -0.0660; };
        q.bevel = 0.0060; q.crown = 0.0050; q.steps = 24; b.ribs(q, 6);
        b.hub(0.060, -0.0960, back, 0.003, WM_MAIN); b.bolts(6, 0.0470, -0.0960, WM_CHROME, 0.0075); b.cap(0.0280, -0.0955, 0.007, WM_CHROME, WM_CHROME);
        break;
    }
    case 16: {      // a whirlwind: ten thin blades in five pairs, all bent the same way
        b.barrel(rb, 0.002, false);
        for (int s = 0; s < 2; ++s) {
            Rib q = rib(0.050, rs); q.ang = [=](double r) { const double t = clamp01((r - 0.05) / 0.196); return 0.62 * std::pow(t, 1.25) + (s ? 0.20 + 0.10 * t : 0); };
            q.half = waisted(0.050, rs, 0.0125, 0.0068, 0.0125, 1.7); q.front = dish(0.050, rs, s ? -0.0800 : -0.0830, -0.1130, 1.3); q.bevel = 0.0022; q.tilt = 0.0030; q.steps = 28; q.face = s ? WM_MAIN : WM_FACE; b.ribs(q, 5);
        }
        b.hub(0.064, -0.0835, back, 0.003, WM_MAIN); b.bolts(5, 0.0510, -0.0835, WM_BLACK, 0.0080); b.cap(0.0330, -0.0830, 0.003, WM_BLACK, WM_FACE);
        break;
    }
    case 17: {      // twenty thin straight spokes
        b.barrel(rb, 0.008, false);
        Rib q = rib(0.062, rs); q.half = waisted(0.062, rs, 0.0078, 0.0040, 0.0062, 1.8); q.front = [](double r) { return mix(-0.0900, -0.1040, std::pow(clamp01((r - 0.062) / 0.184), 1.6)); }; q.bevel = 0.0018; q.steps = 18; b.ribs(q, 20);
        b.hub(0.074, -0.0910, back, 0.003, WM_MAIN); b.bolts(5, 0.0560, -0.0910, WM_CHROME); b.cap(0.0350, -0.0905, 0.004, WM_BLACK, WM_CHROME);
        break;
    }
    case 18: {      // a five-pointed star whose arms open like a fork just before the lip
        b.barrel(rb, 0.002, false);
        Rib q = rib(0.048, 0.186); q.half = waisted(0.048, 0.186, 0.0300, 0.0160, 0.0205, 1.7); q.front = dish(0.048, rs, -0.0800, -0.1120, 1.25); q.bevel = 0.0034; q.crown = 0.0010; q.steps = 18; b.ribs(q, 5);
        for (int s = -1; s <= 1; s += 2) {
            Rib e = rib(0.150, rs); e.ang = [=](double r) { return s * mix(0.045, 0.235, std::pow(clamp01((r - 0.150) / (rs - 0.150)), 1.05)); }; e.half = [](double r) { return mix(0.0098, 0.0090, clamp01((r - 0.15) / 0.095)); };
            e.front = [=](double r) { return mix(-0.0800, -0.1120, std::pow(clamp01((r - 0.048) / (rs - 0.048)), 1.25)) - 0.0006; }; e.bevel = 0.0030; e.steps = 14; b.ribs(e, 5);
        }
        b.hub(0.068, -0.0805, back, 0.003, WM_MAIN); b.bolts(5, 0.0530, -0.0805, WM_CHROME); b.cap(0.0335, -0.0800, 0.004, WM_BLACK, WM_CHROME);
        break;
    }
    case 19: {      // a cast dish with five windows, polished and deep: wide wheels under big engines
        b.barrel(rb, 0.030, true);
        auto x = [](double r) { return mix(-0.0960, -0.0780, ramp(0.090, 0.225, r)); };
        b.disc(5, 0.040, R * 0.93, 0.118, 0.206, [](double r) { const double q = std::fabs(r - 0.162) / 0.044; return q >= 1 ? 0.0 : mix(0.0360, 0.0600, clamp01((r - 0.118) / 0.088)) * std::pow(1 - std::pow(q, 3.4), 1 / 3.4); }, x, 0.020, 0.0060, WM_MAIN, WM_BLACK);
        b.hub(0.074, -0.0965, back, 0.004, WM_MAIN); b.bolts(5, 0.0570, -0.0965, WM_CHROME, 0.0092); b.cap(0.0340, -0.0960, 0.010, WM_CHROME, WM_CHROME);
        break;
    }
    case 20: {      // five twin spokes, plain and strong
        b.barrel(rb, 0.004, false);
        for (int s = -1; s <= 1; s += 2) { Rib q = rib(0.050, rs); q.ang = [=](double r) { return s * 0.0190 / r; }; q.half = waisted(0.050, rs, 0.0125, 0.0100, 0.0120, 2.0); q.front = dish(0.050, rs, -0.0900, -0.1080, 1.8); q.bevel = 0.0030; q.steps = 20; b.ribs(q, 5); }
        b.hub(0.070, -0.0905, back, 0.003, WM_MAIN); b.bolts(5, 0.0540, -0.0905, WM_CHROME); b.cap(0.0335, -0.0900, 0.004, WM_BLACK, WM_CHROME);
        break;
    }
    case 21: {      // a cover of twelve slices over a steel wheel
        b.barrel(rb, 0.002, false);
        auto x = [](double r) { return -0.0960 - 0.0110 * std::sin(PI * clamp01((r - 0.02) / 0.225)); };
        Rib q = rib(0.060, R * 0.93); q.half = [](double r) { return std::max(0.004, PI * r / 12 - mix(0.0022, 0.0125, ramp(0.10, 0.215, r))); }; q.front = x; q.back = [=](double r) { return x(r) + 0.008; }; q.bevel = 0.0026; q.crown = 0.0012; q.steps = 16; b.ribs(q, 12);
        b.turned({{0, 0.070}, {R * 0.935, 0.070}, {R * 0.935, 0.0800}, {0, 0.0860}}, {WM_BLACK}, b.n(80, 22));
        b.turned({{0.2160, 0.085}, {0.2160, 0.1040}, {0.2190, 0.1090}, {0.2420, 0.1120}, {0.2500, 0.1080}, {0.2500, 0.0980}}, {WM_MAIN}, b.n(112, 28));
        b.turned({{0.0720, 0.080}, {0.0720, 0.1030}, {0.0690, 0.1060}, {0, 0.1090}}, {WM_MAIN}, b.n(48, 14)); b.cap(0.0300, -0.1085, 0.003, WM_BLACK, WM_CHROME);
        break;
    }
    case 22: {      // six square blocks and a ring of studs: for stones and mud
        b.barrel(rb, 0.006, false);
        Rib q = rib(0.052, rs); q.half = [](double r) { return mix(0.0230, 0.0330, clamp01((r - 0.06) / 0.18)); }; q.front = [](double r) { return mix(-0.0830, -0.1080, ramp(0.085, 0.165, r)); }; q.bevel = 0.0050; q.groove = 0.0060; q.steps = 20; b.ribs(q, 6);
        b.turned({{0.2160, 0.095}, {0.2160, 0.1140}, {0.2185, 0.1165}, {0.2510, 0.1165}, {0.2540, 0.1130}, {0.2540, 0.105}}, {WM_MAIN}, b.n(112, 28));
        for (int k = 0; k < (lod < 2 ? 18 : 6); ++k) { const V c = Rim::pt(0.2350, 2 * PI * (k + 0.5) / 18, -0.1165); lathe(b.m, [=](double u, double v, double h) { return c + V{-h, u, v}; }, {{0.0056, -0.001}, {0.0056, 0.0030}, {0.0040, 0.0044}, {0, 0.0046}}, 6, {WM_STEEL}); }
        b.hub(0.076, -0.0850, back, 0.003, WM_MAIN); b.bolts(6, 0.0580, -0.0850, WM_STEEL); b.cap(0.0360, -0.0850, 0.012, WM_BLACK, WM_BLACK);
        break;
    }
    case 23: {      // five long forks round a single nut
        b.barrel(rb, 0.002, false);
        for (int s = -1; s <= 1; s += 2) {
            Rib q = rib(0.034, rs); q.ang = [=](double r) { const double t = clamp01((r - 0.070) / (rs - 0.070)); return s * (0.0085 / std::max(0.034, r) + 0.300 * std::pow(t, 1.5)); };
            q.half = waisted(0.034, rs, 0.0100, 0.0072, 0.0125, 1.6); q.front = dish(0.034, rs, -0.0740, -0.1140, 1.15); q.back = [=](double r) { return mix(-0.0560, -0.0880, ramp(0.09, 0.235, r)); }; q.bevel = 0.0022; q.steps = 28; q.face = WM_MAIN; b.ribs(q, 5);
        }
        b.turned({{0, 0.052}, {0.052, 0.052}, {0.052, 0.0740}, {0.048, 0.0780}, {0.040, 0.0790}, {0.038, 0.0760}, {0, 0.0760}}, {WM_MAIN}, b.n(48, 14));
        b.turned({{0.0330, 0.070}, {0.0330, 0.0960}, {0.0300, 0.0990}, {0.0190, 0.0990}, {0.0170, 0.0900}, {0, 0.0900}}, {WM_FACE, WM_FACE, WM_FACE, WM_BLACK, WM_BLACK}, 12);
        break;
    }
    case 24: {      // nine solid blades set close: only slits of darkness between them
        b.barrel(rb, 0.002, false);
        Rib q = rib(0.060, rs); q.ang = [](double r) { return -0.20 * std::pow(clamp01((r - 0.06) / 0.186), 1.4); }; q.half = [](double r) { return PI * r / 9 - mix(0.0045, 0.0140, ramp(0.09, 0.215, r)); }; q.front = dish(0.060, rs, -0.0870, -0.1120, 1.5); q.back = [](double) { return -0.0700; };
        q.tilt = 0.0075; q.bevel = 0.0030; q.steps = 22; b.ribs(q, 9);
        b.hub(0.074, -0.0885, back, 0.003, WM_MAIN); b.bolts(5, 0.0560, -0.0885, WM_STEEL); b.cap(0.0350, -0.0880, 0.004, WM_BLACK, WM_FACE);
        break;
    }
    case 25: {      // the wind rose: four long points to the lip and four short ones between, folded along their middle
        b.barrel(rb, 0.006, false);
        for (int s = 0; s < 2; ++s) {
            Rib q = rib(0.040, s ? 0.206 : rs); q.ang = flat(s ? 0.25 * PI : 0.0); const double r1 = s ? 0.206 : rs;
            q.half = [=](double r) { const double t = clamp01((r - 0.040) / (r1 - 0.040)); return s ? mix(0.0260, 0.0030, t) : mix(0.0300, 0.0085, std::pow(t, 0.80)) + 0.012 * ramp(0.90, 1.0, t); };
            q.front = [=](double r) { return mix(-0.0900, s ? -0.0980 : -0.1080, std::pow(clamp01((r - 0.040) / (r1 - 0.040)), 1.4)); }; q.back = [=](double r) { return mix(-0.0700, -0.0860, ramp(0.10, 0.23, r)); }; q.crown = 0.0085; q.bevel = 0.0016; q.steps = 24; q.face = s ? WM_FACE : WM_MAIN; b.ribs(q, 4);
        }
        b.turned({{0.1900, 0.070}, {0.1900, 0.0900}, {0.1920, 0.0920}, {0.2020, 0.0920}, {0.2040, 0.0900}, {0.2040, 0.070}}, {WM_FACE}, b.n(112, 28));
        for (int k = 0; k < 8; ++k) { const double a = 2 * PI * (k + 0.5) / 8; tube(b.m, {Rim::pt(0.196, a, -0.0840), Rim::pt(R * 0.92, a, -0.0960)}, 0.0045, lod == 0 ? 8 : 4, WM_MAIN, false, 0); }
        b.hub(0.046, -0.0930, back, 0.002, WM_FACE); b.cap(0.0330, -0.0925, 0.006, WM_CHROME, WM_CHROME);
        break;
    }
    default: {      // five wide blades with a machined edge, swept
        b.barrel(rb, 0.002, false);
        auto a = [](double r) { return 0.24 * std::pow(clamp01((r - 0.05) / 0.196), 1.2); };
        Rib q = rib(0.050, rs); q.ang = a; q.half = waisted(0.050, rs, 0.0330, 0.0200, 0.0420, 1.7); q.front = dish(0.050, rs, -0.0820, -0.1060, 1.3); q.bevel = 0.0034; q.steps = 24; b.ribs(q, 5);
        for (int s = -1; s <= 1; s += 2) { Rib e = rib(0.070, rs); e.half = waisted(0.070, rs, 0.0030, 0.0040, 0.0075, 1.5); auto h = q.half; e.ang = [=](double r) { return a(r) + s * (h(r) - 0.0085) / r; }; e.front = dish(0.050, rs, -0.0845, -0.1125, 1.3); e.back = [](double) { return -0.078; }; e.bevel = 0.0016; e.steps = 24; e.face = WM_FACE; b.ribs(e, 5); }
        b.hub(0.068, -0.0830, back, 0.003, WM_MAIN); b.bolts(5, 0.0530, -0.0830, WM_BLACK); b.cap(0.0335, -0.0825, 0.003, WM_BLACK, WM_FACE);
        break;
    }
    }
    b.m.shade(36);
    Part p; p.name = "Rim"; p.kind = PK_WHEEL_ROT; p.verts.resize(b.m.P.size());
    for (size_t i = 0; i < b.m.P.size(); ++i) { Vertex& v = p.verts[i]; v = Vertex{}; const V &q = b.m.P[i], &k = b.m.N[i]; v.pos[0] = float(q.x); v.pos[1] = float(q.y); v.pos[2] = float(q.z); v.nrm[0] = float(k.x); v.nrm[1] = float(k.y); v.nrm[2] = float(k.z); }
    std::map<int, std::vector<uint32_t>> by;
    for (size_t i = 0; i < b.m.F.size(); ++i) for (int v : b.m.F[i]) by[b.m.M[i]].push_back(uint32_t(v));
    for (auto& kv : by) { p.submeshes.push_back({kv.first, uint32_t(p.indices.size()), uint32_t(kv.second.size())}); p.indices.insert(p.indices.end(), kv.second.begin(), kv.second.end()); }
    return p;
}
}  // namespace

// What a smooth tyre lacks beside the rim: the bead that guards the edge of the wheel, fine ribs, the maker's name twice round (the same
// word read from either end, since the left wheels are mirror images) and the blocks of the tread that reach round the shoulder.
Part tyreWall(const Part& tyre, float Rt, float rimR, int lod, bool word) {
    Part p; p.name = "Tyre_Wall"; p.kind = PK_WHEEL_ROT; if (lod > 1 || tyre.submeshes.empty()) return p;
    const Submesh* rubber = &tyre.submeshes[0]; for (const Submesh& k : tyre.submeshes) if (k.indexCount > rubber->indexCount) rubber = &k;      // disc and hub are in the same part
    const int B = 64; std::vector<double> wall(B + 1, 1e9);
    for (uint32_t i = 0; i < rubber->indexCount; ++i) { const Vertex& v = tyre.verts[tyre.indices[rubber->firstIndex + i]]; const double r = std::hypot(v.pos[1], v.pos[2]), t = (r - rimR) / (Rt - rimR) * B; for (int k = std::max(0, int(t) - 1); k <= std::min(B, int(t) + 2); ++k) if (std::fabs(t - k) < 1.6) wall[size_t(k)] = std::min(wall[size_t(k)], double(v.pos[0])); }
    for (int k = 1; k <= B; ++k) if (wall[size_t(k)] > 1e8) wall[size_t(k)] = wall[size_t(k - 1)];
    for (int k = B - 1; k >= 0; --k) if (wall[size_t(k)] > 1e8) wall[size_t(k)] = wall[size_t(k + 1)];
    if (wall[B / 2] > 1e8) return p;
    for (int pass = 0; pass < 2; ++pass) { auto w = wall; for (int k = 2; k < B - 1; ++k) wall[size_t(k)] = std::min(w[size_t(k)], (w[size_t(k - 2)] + w[size_t(k - 1)] + w[size_t(k)] + w[size_t(k + 1)] + w[size_t(k + 2)]) / 5); }
    auto x = [&](double r) { const double t = std::max(0.0, std::min(B - 1e-6, (r - rimR) / (Rt - rimR) * B)); const int k = int(t); return mix(wall[size_t(k)], wall[size_t(k + 1)], t - k); };
    Msh m; const double h = Rt - rimR; const int seg = lod ? 72 : 144;
    auto ring = [&](double r, double w, double up) { const size_t f0 = m.F.size(); lathe(m, [&](double a, double b, double z) { return V{-z, a, b}; }, {{r - 0.5 * w, -x(r - 0.5 * w) - 0.0006}, {r - 0.28 * w, -x(r) + up}, {r + 0.28 * w, -x(r) + up}, {r + 0.5 * w, -x(r + 0.5 * w) - 0.0006}}, seg, {0}, false); m.towards(f0, {-1, 0, 0}); };
    ring(rimR + 0.17 * h, std::min(0.0070, 0.10 * h), 0.0026); ring(rimR + 0.30 * h, 0.0016, 0.0007); ring(rimR + 0.70 * h, 0.0016, 0.0007);
    if (lod == 0) {
        const double rc = rimR + 0.50 * h, size = std::min(0.021, 0.30 * h);
        for (int s = 0; word && s < 2; ++s) {      // drawn flat, cut fine, then laid on the curve of the wall
            const double a0 = 0.5 * PI + s * PI; Msh t; text(t, [](double a, double b, double z) { return V{a, b, z}; }, "AMUTUMA", 0, 0, size, 0, 0, 0.20);
            for (int cut = 0; cut < 2; ++cut) { Msh q; for (auto& f : t.F) { const V a = t.P[size_t(f[0])], b = t.P[size_t(f[1])], c = t.P[size_t(f[2])], ab = (a + b) * 0.5, bc = (b + c) * 0.5, ca = (c + a) * 0.5; const int k = int(q.P.size()); for (const V& v : {a, b, c, ab, bc, ca}) q.v(v); q.tri(k, k + 3, k + 5, 0); q.tri(k + 3, k + 1, k + 4, 0); q.tri(k + 5, k + 4, k + 2, 0); q.tri(k + 3, k + 4, k + 5, 0); } t = q; }
            for (V& v : t.P) { const double g = a0 - v.x / rc, r = rc + v.y; v = V{x(r) - 0.0014, r * std::sin(g), r * std::cos(g)}; }
            t.towards(0, {-1, 0, 0}); m.add(t);
        }
        const int N = 92; const double r0 = rimR + 0.84 * h, r1 = rimR + 0.965 * h, up = 0.0006;
        for (int k = 0; k < N; ++k) {
            const double a = 2 * PI * k / N, w = PI / N * 0.62, lean = 0.018; const size_t f0 = m.F.size(); const double inner = k % 2 ? r0 : r0 + 0.04 * h; const int b0 = int(m.P.size());
            for (int i = 0; i < 4; ++i) { const double r = mix(inner, r1, i / 3.0); for (int j = 0; j < 4; ++j) { const double g = a + lean * i / 3.0 + (j == 0 || j == 1 ? -w : w) * (j == 0 || j == 3 ? 1.0 : 0.86); m.v(V{x(r) + (j == 0 || j == 3 || i == 0 ? 0.0006 : -up), r * std::cos(g), r * std::sin(g)}); } }
            for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) m.quad(b0 + 4 * i + j, b0 + 4 * i + j + 1, b0 + 4 * i + j + 5, b0 + 4 * i + j + 4, 0);
            m.towards(f0, {-1, 0, 0});
        }
    }
    m.shade(40);      // every piece was turned outwards by itself: rings, letters and blocks are wound differently
    p.verts.resize(m.P.size());
    for (size_t i = 0; i < m.P.size(); ++i) { Vertex& v = p.verts[i]; v = Vertex{}; const V &q = m.P[i], &k = m.N[i]; v.pos[0] = float(q.x); v.pos[1] = float(q.y); v.pos[2] = float(q.z); v.nrm[0] = float(k.x); v.nrm[1] = float(k.y); v.nrm[2] = float(k.z); }
    for (auto& t : m.F) for (int v : t) p.indices.push_back(uint32_t(v));
    p.submeshes.push_back({rubber->material, 0, uint32_t(p.indices.size())});
    return p;
}

// Piston housings, their seals and the bolts that hold the halves together, on the outer cheek of a finished caliper.
Part caliperDetail(const Part& cal, int steel, int lod) {
    Part p; p.name = "Caliper_Detail"; p.kind = cal.kind; if (lod > 1 || cal.verts.empty() || cal.submeshes.empty()) return p;
    double sa = 0, ca = 0, r0 = 1e9, r1 = 0; for (const Vertex& v : cal.verts) { const double a = std::atan2(v.pos[2], v.pos[1]), r = std::hypot(v.pos[1], v.pos[2]); sa += std::sin(a); ca += std::cos(a); r0 = std::min(r0, r); r1 = std::max(r1, r); }
    const double am = std::atan2(sa, ca); double half = 0; for (const Vertex& v : cal.verts) { double d = std::atan2(v.pos[2], v.pos[1]) - am; while (d > PI) d -= 2 * PI; while (d < -PI) d += 2 * PI; half = std::max(half, std::fabs(d)); }
    auto face = [&](double r, double a) {      // how far out the cheek reaches there
        double best = 1e9, x = 0; for (size_t i = 0; i + 2 < cal.indices.size(); i += 3) { V c{0, 0, 0}; for (int k = 0; k < 3; ++k) { const float* q = cal.verts[cal.indices[i + size_t(k)]].pos; c = c + V{q[0], q[1], q[2]} * (1 / 3.0); } if (c.x > -0.2 * std::fabs(r1 - r0) + 0.0) continue; const double d = std::hypot(c.y - r * std::cos(a), c.z - r * std::sin(a)); if (d < best) { best = d; x = c.x; } } return x; };
    Msh m; const double rm = mix(r0, r1, 0.50), s = (r1 - r0) / 0.098;
    auto at = [&](double r, double a, double lift) { const V c{face(r, a) - lift, r * std::cos(a), r * std::sin(a)}; return Chart([=](double u, double v, double z) { return c + V{-z, u, v}; }); };
    for (int k = -1; k <= 1; ++k) lathe(m, at(rm, am + k * 0.60 * half, 0), {{0.0165 * s, -0.012}, {0.0165 * s, 0.0016}, {0.0152 * s, 0.0032}, {0.0118 * s, 0.0032}, {0.0106 * s, 0.0014}, {0, 0.0014}}, lod ? 14 : 28, {0});
    for (int e : {-1, 1}) for (double t : {0.16, 0.86}) lathe(m, at(mix(r0, r1, t), am + e * 0.90 * half, 0), {{0.0052 * s, -0.012}, {0.0052 * s, 0.0044}, {0.0040 * s, 0.0056}, {0, 0.0056}}, 6, {1});
    m.shade(36); p.verts.resize(m.P.size());
    for (size_t i = 0; i < m.P.size(); ++i) { Vertex& v = p.verts[i]; v = Vertex{}; const V &q = m.P[i], &k = m.N[i]; v.pos[0] = float(q.x); v.pos[1] = float(q.y); v.pos[2] = float(q.z); v.nrm[0] = float(k.x); v.nrm[1] = float(k.y); v.nrm[2] = float(k.z); }
    for (int w = 0; w < 2; ++w) { const uint32_t f0 = uint32_t(p.indices.size()); for (size_t i = 0; i < m.F.size(); ++i) if (m.M[i] == w) for (int v : m.F[i]) p.indices.push_back(uint32_t(v)); if (p.indices.size() > f0) p.submeshes.push_back({w ? steel : cal.submeshes[0].material, f0, uint32_t(p.indices.size()) - f0}); }
    return p;
}

int rimCount() { return COUNT; }
const char* rimName(int i) { return i >= 0 && i < COUNT ? LOOK[i].name : ""; }

std::vector<Material> rimMaterials(int i) {
    auto mk = [](const char* n, float r, float g, float b, float met, float rough, float coat, int role) { Material m{}; m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = b; m.metallic = met; m.roughness = rough; m.clearcoat = coat; m.clearcoatRoughness = 0.05f; m.opacity = 1; m.role = role; return m; };
    const int k = LOOK[std::max(0, std::min(COUNT - 1, i))].main;
    static const float C[7][6] = {{0.60f, 0.61f, 0.62f, 1, 0.26f, 0.6f}, {0.105f, 0.108f, 0.115f, 0.9f, 0.32f, 0.6f}, {0.014f, 0.014f, 0.015f, 0.2f, 0.30f, 0.8f}, {0.40f, 0.41f, 0.42f, 0.55f, 0.38f, 0.3f}, {0.80f, 0.80f, 0.80f, 1, 0.10f, 0}, {0.60f, 0.61f, 0.62f, 1, 0.26f, 0.6f}, {0.62f, 0.44f, 0.17f, 1, 0.24f, 0.6f}};
    const float* c = C[k]; const bool dark = LOOK[std::max(0, std::min(COUNT - 1, i))].darkBarrel;
    std::vector<Material> m(WM_COUNT);
    m[WM_MAIN] = mk("Rim_Main", c[0], c[1], c[2], c[3], c[4], c[5], R_RIM);
    m[WM_BARREL] = dark ? mk("Rim_Barrel_Dark", 0.030f, 0.030f, 0.032f, 0.6f, 0.40f, 0, 0) : mk("Rim_Barrel_Dark", 0.24f, 0.24f, 0.25f, 0.9f, 0.36f, 0, 0);
    m[WM_CHROME] = mk("Chrome", 0.86f, 0.86f, 0.87f, 1, 0.07f, 0, 0);
    m[WM_BLACK] = mk("Plastic_Black_Gloss", 0.010f, 0.010f, 0.011f, 0, 0.12f, 0.5f, 0);
    m[WM_FACE] = mk("Rim_Machined", 0.74f, 0.75f, 0.76f, 1, 0.17f, 0.4f, 0);
    m[WM_STEEL] = mk("Alu_Satin", 0.46f, 0.46f, 0.47f, 1, 0.34f, 0, 0);
    return m;
}

const Part& buildRim(int i, int lod) {
    static std::mutex mx; static std::map<std::pair<int, int>, std::unique_ptr<Part>> kept;
    std::lock_guard<std::mutex> l(mx);
    auto& p = kept[{i, lod}];
    if (!p) p = std::make_unique<Part>(build(std::max(0, std::min(COUNT - 1, i)), lod));
    return *p;
}

}  // namespace vg
