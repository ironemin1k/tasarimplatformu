// vk_spoiler.cpp - see vk_spoiler.h
#include "vk_spoiler.h"
#include "vk_cabin_mesh.h"

namespace vg::gen {
using namespace cab;
namespace {

struct Deck {     // the sheet under the spoiler
    const BayPatch& b; double hx, zf, zr;      // half width, front and rear end
    explicit Deck(const BayPatch& bay) : b(bay) { hx = 0.5 * (at(1, 0).x - at(-1, 0).x); zf = at(0, 1).z; zr = at(0, -1).z; }
    V at(double u, double v) const { float S[3], N[3], du[3], dv[3]; b.eval(float(u), float(v), S, N, du, dv); return {S[0], S[1], S[2]}; }
    double front(double x) const { return at(x / hx, 1).z; }      // both ends follow the car's plan shape
    double rear(double x) const { return at(x / hx, -1).z; }
    double y(double x, double z) const {
        double u = x / hx, v = 2 * (z - zr) / (zf - zr) - 1; V p{};
        for (int k = 0; k < 5; ++k) { p = at(u, v); u += (x - p.x) / hx; v += 2 * (z - p.z) / (zf - zr); }
        return p.y;
    }
};

// Wing section, counter-clockwise from the trailing edge over the top: x along the chord (0 nose, 1 tail), y up in chords.
std::vector<P2> aerofoil(double t, double camber, int n, double tail) {
    std::vector<P2> o;
    auto half = [&](double x) { return 5 * t * (0.2969 * std::sqrt(x) - 0.126 * x - 0.3516 * x * x + 0.2843 * x * x * x - 0.1015 * x * x * x * x) + 0.5 * tail * x; };
    auto mid = [&](double x) { return -camber * 4 * x * (1 - x); };      // hollow on top: it presses the car down
    for (int i = 0; i <= n; ++i) { double x = 0.5 * (1 + std::cos(PI * i / n)); o.push_back({x, mid(x) + half(x)}); }
    for (int i = 1; i <= n; ++i) { double x = 0.5 * (1 - std::cos(PI * i / n)); o.push_back({x, mid(x) - half(x)}); }
    return o;
}

// A lip that grows out of the deck and breaks off sharply.
void lip(const Deck& D, const SpoilerMats& M, double f, Msh& m) {
    const double L = std::min(0.12, 0.62 * (D.zf - D.zr)), H = 0.034, zt = D.zr - 0.012;
    const int nu = std::max(12, int(48 / f)), nt = std::max(4, int(12 / f)); const size_t f0 = m.F.size();
    std::vector<P2> pr;      // (distance ahead of the tail edge, height share)
    for (int i = 0; i <= nt; ++i) { double t = double(i) / nt; pr.push_back({L * (1 - t) + 0.004 * t, std::pow(t, 1.7)}); }
    pr.push_back({0.0012, 0.985}); pr.push_back({0.0, 0.90}); pr.push_back({0.004, 0.62}); pr.push_back({0.007, 0.30}); pr.push_back({0.004, -0.10});
    sheet(m, nu + 1, int(pr.size()), [&](int i, int j) {
        double u = -0.985 + 1.97 * i / nu, e = ramp(0, 0.30, 0.985 - std::fabs(u)), z = zt + 0.030 * std::pow(std::fabs(u), 3.0) + pr[size_t(j)].x, x = u * D.hx;
        double low = j == int(pr.size()) - 1 ? -0.012 : -0.0035;
        return V{x, D.y(x, z) + mix(low, std::max(low, H * pr[size_t(j)].y), e) , z};
    }, [&](int, int) { return M.paint; });
    m.towards(f0, {0, 1, 0});
}

// The bridge: one section carried up from the deck, round the corner and across.
void bridge(const Deck& D, const SpoilerMats& M, double f, Msh& m) {
    const double W = 0.90 * D.hx, H = 0.128, depth = D.zf - D.zr, z0 = mix(D.zr, D.zf, 0.5) + 0.075, y0 = D.y(W, z0 - 0.07);
    const double cf = std::min(0.150, 0.80 * depth), yc = std::max(H + 0.016, D.y(0, z0 - 0.07) - y0 + 0.092);
    Curve c({{W, -0.006, 0}, {W - 0.022, H, 0.062}, {0, yc, 1.2}, {-W + 0.022, H, 0.062}, {-W, -0.006, 0}}, std::max(4, int(14 / f)));
    auto st = c.stations(0.075 * f, 0.13 * f); auto pr = aerofoil(0.150, 0.006, std::max(5, int(15 / f)), 0.022);
    const size_t f0 = m.F.size();
    sheet(m, int(st.size()), int(pr.size()), [&](int i, int j) {
        double s = st[size_t(i)]; P2 q = c.at(s), n = c.nrm(s); double t = ramp(0, 0.9 * H, q.y), foot = std::pow(1 - clamp01(q.y / 0.035), 2.0);
        double ch = mix(cf, 0.158, t) * (1 + 0.10 * foot), a = pr[size_t(j)].x, b = pr[size_t(j)].y * ch * (1 + 0.35 * foot);
        double z = z0 - 0.034 * t + 0.05 * ch * foot - a * ch; b += (a - 0.45) * ch * 0.12 * t;      // nose down on top
        double x = q.x + n.x * b, y = y0 + q.y + n.y * b;
        return V{x, y + (D.y(x, z) - y0) * (1 - ramp(0, 0.075, q.y)), z};
    }, [&](int, int) { return M.paint; }, false, true);
    m.outward(f0);
}

// The racing wing: carbon section between end plates, hung from two swan necks.
void racing(const Deck& D, const SpoilerMats& M, double f, Msh& m) {
    const double W = std::min(0.80, 1.10 * D.hx), H = 0.225, ch = 0.245, zm = 0.5 * (D.zf + D.zr), zn = zm + 0.055, y0 = D.y(0, zm) + H;
    auto pr = aerofoil(0.115, 0.030, std::max(6, int(18 / f)), 0.010); const double att = std::tan(9 * PI / 180);
    auto wing = [&](double a, double b) { return P2{zn - a * ch, y0 + b * ch + (a - 0.3) * ch * att}; };
    size_t f0 = m.F.size(); const int nx = std::max(2, int(12 / f));
    sheet(m, nx + 1, int(pr.size()), [&](int i, int j) { P2 q = wing(pr[size_t(j)].x, pr[size_t(j)].y); return V{mix(W, -W, double(i) / nx), q.y, q.x}; }, [&](int, int) { return M.carbon; }, false, true);
    m.outward(f0);
    // the flap on its tail
    { P2 q = wing(0.995, 0.006); plate(m, plane({0, q.y + 0.004, q.x - 0.001}, {1, 0, 0}, {0, 1, 0}), rrect(2 * W, 0.018, 0.003, 1), -0.0015, 0.0015, 0.0008, 1, M.carbon, M.carbon, 0, 0, true); }
    // end plates
    for (int s : {1, -1}) {
        auto o = rpoly({{-0.030, -0.075, 0.030}, {0.262, -0.055, 0.018}, {0.285, 0.085, 0.016}, {0.050, 0.060, 0.030}, {-0.030, 0.030, 0.020}}, std::max(1, int(6 / f)));
        Chart c = [=](double a, double b, double h) { return V{s * (W + h), y0 + b, zn - a}; };
        size_t g0 = m.F.size(); plate(m, c, o, -0.003, 0.004, 0.0015, f < 1.5 ? 2 : 1, M.carbon, M.carbon, 0, 0, true); m.outward(g0);
    }
    // necks: from the deck up in front of the wing, over its nose, down onto its back
    const double xn = std::min(0.40, 0.55 * W);
    for (int s : {1, -1}) {
        const double x = s * xn, zf = std::min(D.zf - 0.02, zn + 0.075), yd = D.y(x, zf); P2 top = wing(0.42, 0.0), over = wing(0.10, 0.0);
        auto path = spline({{x, yd - 0.012, zf}, {x, yd + 0.07, zf + 0.012}, {x, mix(yd, y0, 0.72), zf + 0.004}, {x, over.y + 0.052, over.x + 0.018}, {x, over.y + 0.066, over.x - 0.028}, {x, top.y + 0.040, top.x + 0.012}, {x, top.y + 0.002, top.x}}, std::max(2, int(7 / f)));
        const int n = int(path.size());
        sweep(m, path, {1, 0, 0}, rrect(0.046, 0.011, 0.0045, std::max(1, int(3 / f))), [n](int i) { double t = double(i) / (n - 1); return 1.0 + 0.45 * std::pow(1 - t, 3.0) - 0.12 * std::sin(PI * t); }, M.black, false, 1);
        Chart c = [&D, x, zf](double a, double b, double h) { double zz = zf - b, xx = x + a; return V{xx, D.y(xx, zz) + h, zz}; };
        size_t g0 = m.F.size(); plate(m, c, rrect(0.046, 0.120, 0.018, std::max(1, int(5 / f))), -0.004, 0.006, 0.003, 2, M.black, M.black); m.outward(g0);
    }
}

// The roof carried on past its edge, over the glass: plain sides, rear corners rounded in plan.
void roof(const Deck& D, const SpoilerMats& M, double f, Msh& m) {
    const double out = 0.125, th = 0.012, W = D.hx, Rc = 0.055; const int na = std::max(4, int(12 / f));
    const double w = D.zf - D.zr, sl = std::clamp((D.y(0, D.zf) - D.y(0, D.zf - 0.35 * w)) / (0.35 * w), 0.03, 0.17);
    std::vector<double> xs;      // stations: tight at the rounded ends
    for (double d : {0.0, 0.0006, 0.002, 0.004, 0.0065, 0.012, 0.020, 0.030, 0.042, 0.056}) if (f < 2 || (d != 0.0006 && d != 0.004 && d != 0.012 && d != 0.030)) xs.push_back(W - d);
    const int nu = std::max(8, int(36 / f)); const double X = W - 0.075;
    for (int k = 0; k <= nu; ++k) xs.push_back(X - 2 * X * k / nu);
    for (size_t k = xs.size() - size_t(nu) - 1; k-- > 0;) xs.push_back(-xs[k]);
    const size_t f0 = m.F.size();
    sheet(m, int(xs.size()), na + 11, [&](int i, int j) {
        const double x = xs[size_t(i)], d = W - std::fabs(x), r = 1 - clamp01(d / 0.0065), k = std::sqrt(std::max(0.0, 1 - r * r)), c = std::max(0.0, Rc - d);
        const double Zf = D.front(x), Zr = D.rear(x), yf = D.y(x, Zf), zt = Zr - (out - Rc + std::sqrt(std::max(0.0, Rc * Rc - c * c))) + 0.015 * (x / W) * (x / W);
        auto line = [&](double q) { double t = clamp01((Zf - q) / (Zf - Zr + out)); return yf + 0.012 - sl * (Zf - q) + 0.008 * t * t * t; };
        // what the sides come down to: the sheet over the strip, the underside behind it
        auto under = [&](double q) { if (q > Zr + 0.008) return D.y(x, q) - 0.005; double t = (q - zt) / (Zr + 0.008 - zt); return mix(line(q) - th, D.y(x, Zr + 0.008) - 0.005, std::pow(ramp(0.35, 1.0, t), 1.5)); };
        double z, y;
        if (j <= na) {
            z = mix(Zf, zt + 0.0035, double(j) / na); double a = under(z);
            y = mix(a, std::max(a, line(z)), ramp(0, 0.035, Zf - z) * k);
        } else {
            static const P2 edge[5] = {{0.0010, -0.0010}, {0.0, -0.0035}, {0.0, -0.0085}, {0.0010, -0.0110}, {0.0035, -0.0120}};
            const int q = j - na - 1;
            if (q < 5) { z = zt + edge[q].x; y = line(z) + mix(-th, edge[q].y, k); }
            else { static const double at[5] = {0.35, 0.58, 0.75, 0.89, 1.0}; z = mix(zt + 0.0035, Zr + 0.008, at[q - 5]); y = under(z); }
        }
        return V{x, y, z};
    }, [&](int, int j) { return j >= na + 6 ? M.black : M.paint; });
    m.towards(f0, {0, 1, 0});
}

}  // namespace

Part buildSpoiler(int kind, const BayPatch& bay, const SpoilerMats& mt, double f) {
    Msh m; Deck D(bay);
    if (kind == SP_LIP) lip(D, mt, f, m); else if (kind == SP_BRIDGE) bridge(D, mt, f, m); else if (kind == SP_RACING) racing(D, mt, f, m); else if (kind == SP_ROOF) roof(D, mt, f, m);
    m.shade(48);
    Part p; p.name = "Spoiler"; p.kind = PK_STATIC;
    for (size_t i = 0; i < m.P.size(); ++i) { Vertex v{}; v.pos[0] = float(m.P[i].x); v.pos[1] = float(m.P[i].y); v.pos[2] = float(m.P[i].z); v.nrm[0] = float(m.N[i].x); v.nrm[1] = float(m.N[i].y); v.nrm[2] = float(m.N[i].z); p.verts.push_back(v); }
    std::vector<int> mats(m.M); std::sort(mats.begin(), mats.end()); mats.erase(std::unique(mats.begin(), mats.end()), mats.end());
    for (int k : mats) {
        const uint32_t first = uint32_t(p.indices.size());
        for (size_t i = 0; i < m.F.size(); ++i) if (m.M[i] == k) for (int c : m.F[i]) p.indices.push_back(uint32_t(c));
        p.submeshes.push_back({k, first, uint32_t(p.indices.size()) - first});
    }
    return p;
}

}  // namespace vg::gen
