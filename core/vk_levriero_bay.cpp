// vk_levriero_bay.cpp - what shows when the Levriero is opened: V12 behind the front axle, the inside of the bonnet, door shells,
// jambs and sills; and the hinges everything turns on
#include "vk_levriero_int.h"
#include <cmath>
#include <functional>

namespace vg::lev {
namespace {
// Strip from one line to the next, all with the same number of points
void loft(Msh& m, const std::vector<std::vector<V>>& rows, const std::vector<int>& mats, bool closed) {
    const int b = int(m.P.size()), n = int(rows[0].size()); for (auto& r : rows) for (auto& p : r) m.v(p);
    for (size_t r = 0; r + 1 < rows.size(); ++r) for (int i = 0; i < (closed ? n : n - 1); ++i) { const int j = (i + 1) % n; m.quad(b + int(r) * n + i, b + int(r) * n + j, b + int(r + 1) * n + j, b + int(r + 1) * n + i, mats[std::min(r, mats.size() - 1)]); }
}
}  // namespace

void bay(Car& c) {
    const Net &T = c.T, &K = c.K; const int jamb = c.mat("Door_Jamb_Paint"), rubber = c.mat("Dash_Rubber"), liner = c.mat("Bay_Liner"), block = c.mat("Engine_Block"), cover = c.mat("Engine_Cover_Paint"), bronze = c.mat("Bronze_Satin"), alu = c.mat("Alu_Satin"), carbon = c.mat("Carbon_Fibre"), hose = c.mat("Hose_Rubber"), black = c.mat("Plastic_Black_Satin"), steel = c.mat("Exhaust_Steel");
    const float RG = RG_HOOD;
    // ---------------------------------------------------------------- door: the shell behind the skin, and the frame it shuts into
    {
        P2v l = drapeStep(T, c.door, c.lod ? .05 : .025); if (area(l) < 0) std::reverse(l.begin(), l.end()); const P2v in = inset(T, l, .0095); const int n = int(l.size()); std::vector<V> a, b, d, e, f, g;
        for (int i = 0; i < n; ++i) { const V p = T.at(in[size_t(i)].x, in[size_t(i)].y), N = T.normal(in[size_t(i)].x, in[size_t(i)].y), q = T.at(l[size_t(i)].x, l[size_t(i)].y), M = T.normal(l[size_t(i)].x, l[size_t(i)].y); a.push_back(p - N * .0165); b.push_back({mix(p.x, .74, .55), p.y, p.z}); d.push_back({std::min(p.x, .742), p.y, p.z}); e.push_back(q - M * .017); f.push_back({mix(q.x, .74, .6), q.y, q.z}); g.push_back({std::min(q.x, .744), q.y, q.z}); }
        Msh s; loft(s, {a, b, d}, {jamb, rubber}, true); { double o = 0; V mid{0, 0, 0}; for (auto& p : b) mid = mid + p * (1.0 / n); for (auto& t : s.F) { const V p = s.P[size_t(t[0])]; V w = p - mid; w.x = 0; o += dot(cross(s.P[size_t(t[1])] - p, s.P[size_t(t[2])] - p), w); } if (o < 0) s.flip(0); } both(c, "Door_F", s, 40, PK_DOOR, RG_SIDES);
        Msh j; loft(j, {e, f, g}, {jamb, rubber}, true); { double o = 0; V mid{0, 0, 0}; for (auto& p : f) mid = mid + p * (1.0 / n); for (auto& t : j.F) { const V p = j.P[size_t(t[0])]; V w = mid - p; w.x = 0; o += dot(cross(j.P[size_t(t[1])] - p, j.P[size_t(t[2])] - p), w); } if (o < 0) j.flip(0); } both(c, "Body", j, 40, PK_STATIC, RG_SIDES);
        for (int sd = 0; sd < 2; ++sd) for (const char* nm : {"Door_F_", "Mirror_"}) { Part& p = c.part(std::string(nm) + (sd ? "R" : "L"), PK_DOOR); p.pivot[0] = sd ? -.895f : .895f; p.pivot[1] = .55f; p.pivot[2] = .335f; const V ax = unit(V{sd ? .10 : -.10, 1, -.06}); p.axis[0] = float(ax.x); p.axis[1] = float(ax.y); p.axis[2] = float(ax.z); p.openAngle = sd ? 1.10f : -1.10f; }
    }
    // ---------------------------------------------------------------- bonnet: hinged at the nose, ribbed inside
    {
        merged(c, "Hood", offset(c.hood, -.0150, true), jamb, PK_HOOD, RG);
        if (c.lod < 2) { Msh m; auto rib = [&](P2 a, P2 b, double w) { std::vector<V> p; for (int i = 0; i <= 16; ++i) { const P2 q = mix(a, b, i / 16.0); double u = .5 * (K.nu - 1), v = .4 * (K.nv - 1); if (K.find(2, q, u, v)) p.push_back(K.at(u, v) - K.normal(u, v) * .021); } if (p.size() > 3) sweep(m, p, {0, 1, 0}, rrect(w, .012, .005, 2), [](int) { return 1.0; }, jamb, false, 0); };
            rib({.0, .80}, {.42, 1.90}, .05); rib({.52, .80}, {.10, 2.10}, .05); rib({.0, .80}, {.56, .80}, .045); rib({.585, .80}, {.42, 1.95}, .05); rib({.0, 2.12}, {.36, 2.08}, .06); merged(c, "Hood", m, 40, PK_HOOD, RG); }
        Part& h = c.part("Hood", PK_HOOD); h.pivot[0] = 0; h.pivot[1] = .50f; h.pivot[2] = 2.24f; h.axis[0] = 1; h.axis[1] = h.axis[2] = 0; h.openAngle = .92f;
        Part& t = c.part("Tailgate", PK_TRUNK); t.pivot[0] = 0; t.pivot[1] = 1.215f; t.pivot[2] = -1.02f; t.axis[0] = 1; t.axis[1] = t.axis[2] = 0; t.openAngle = .98f;
    }
    c.out.curbMassKg = 1645; for (int sd = 0; sd < 2; ++sd) c.out.sockets.push_back({sd ? "SKT_Exhaust_0_R_Out" : "SKT_Exhaust_0_L_Out", {sd ? -.50f : .50f, .336f, -2.20f}}); c.out.sockets.push_back({"SKT_COM", {0, .47f, -.06f}});
    // ---------------------------------------------------------------- engine bay
    if (c.lod > 2) return;
    Msh tub, one; const int seg = c.seg(28, 8);
    {
        const int n = c.seg(40, 10); auto top = [&](double x, double z) { double u = .5 * (K.nu - 1), v = .7 * (K.nv - 1); return K.find(2, {x, z}, u, v) ? K.at(u, v).y : .8; }; const size_t f0 = tub.F.size();
        const P2v e = c.D.curve2("kaput_kenar", 200); auto edge = [&](double z) { for (size_t i = 0; i + 1 < e.size(); ++i) if ((e[i].y - z) * (e[i + 1].y - z) <= 0) return mix(e[i].x, e[i + 1].x, (z - e[i].y) / (e[i + 1].y - e[i].y - 1e-12)); return .7; };
        sheet(tub, n + 1, 5, [&](int i, int j) { const double z = mix(.50, 1.96, double(i) / n), X = edge(z) - .012, y = top(X - .02, z); static const double y2[5] = {-.0205, -.0235, -.0275, -.12, 0}; const double x[5] = {X, X - .006, std::min(X - .03, .545), std::min(X - .04, .512), std::min(X - .04, .505)}; return V{x[j], j == 4 ? .24 : y + y2[j], z}; }, [&](int, int j) { return j < 2 ? jamb : liner; }); tub.towards(f0, {-1, .3, 0});
        const size_t f1 = tub.F.size(); int b = int(tub.P.size()); for (auto& p : {V{0, .24, .50}, V{.505, .24, .50}, V{.505, .24, 1.92}, V{0, .24, 1.92}}) tub.v(p); tub.quad(b, b + 1, b + 2, b + 3, liner); tub.towards(f1, {0, 1, 0});
        const size_t f2 = tub.F.size(); b = int(tub.P.size()); for (auto& p : {V{0, .24, .505}, V{.70, .24, .505}, V{.70, .845, .505}, V{0, .885, .505}}) tub.v(p); tub.quad(b, b + 1, b + 2, b + 3, liner); tub.towards(f2, {0, 0, 1});
        merged(c, "Body", tub, 40, PK_STATIC, RG);
    }
    {
        // 60 degree V12: crankcase, two banks with bronze covers, twelve trumpets under two plenums, manifolds
        const double z0 = .60, L = .660, yc = .400; Msh half;
        { const std::vector<P3> k = {{0, .235, 0}, {.115, .235, .02}, {.150, .30, .03}, {.150, .40, .03}, {.120, .47, .03}, {0, .52, 0}}; std::vector<P2> o; fillet(k.data(), int(k.size()), 3, false, o); const size_t f0 = half.F.size(); std::vector<V> r0, r1; for (auto& p : o) { r0.push_back({p.x, p.y, z0}); r1.push_back({p.x, p.y, z0 + L}); } loft(half, {r0, r1}, {block}, false); half.towards(f0, {1, .3, 0}); }
        const double a = 30 * PI / 180; const V up{std::sin(a), std::cos(a), 0}, side{std::cos(a), -std::sin(a), 0}; auto slab = [&](double w0, double w1, double h0, double h1, double za, double zb, double bev, int mat) { const Chart q = plane(V{0, yc, z0 + .5 * L} + up * h0, {0, 0, 1}, side * -1); const double la = zb - za; plate(half, shifted(q, .5 * (za + zb) - .5 * L, 0), rrect(la, .5 * (w0 + w1) * 2, .012, c.lod ? 1 : 3), 0, h1 - h0, bev, 2, mat, mat, 0, 0, true); };
        slab(.080, .080, .10, .245, 0, L, .004, block); slab(.074, .074, .245, .262, .004, L - .004, .003, alu); slab(.070, .070, .262, .318, .012, L - .012, .016, bronze);
        if (c.lod < 2) { const Chart q = plane(V{0, yc, z0 + .5 * L} + up * .3182, {0, 0, -1}, side * -1); for (int i = -4; i <= 4; ++i) plate(half, shifted(q, 0, i * .0135 + (i > 0 ? .004 : i < 0 ? -.004 : 0)), rrect(.56, .0042, .002, 1), -.004, .0016, .001, 1, bronze, bronze); for (int i = 0; i < 6; ++i) lathe(half, shifted(q, -.26 + i * .104, 0), {{.0150, -.004}, {.0150, .0052}, {.0130, .0068}, {.0052, .0068}, {.0050, .0040}, {0, .0040}}, seg, {black}, false); for (int i = 0; i < 14; ++i) for (int s = -1; s <= 1; s += 2) lathe(half, shifted(plane(V{0, yc, z0 + .5 * L} + up * .262, {0, 0, -1}, side * -1), -.300 + i * .046, s * .0725), {{.0042, 0}, {.0042, .0045}, {0, .0050}}, 6, {steel}, false); }
        // trumpets and plenum
        for (int i = 0; i < 6; ++i) { const double z = z0 + .070 + i * .104; tube(half, spline({V{.075, .635, z}, V{.058, .690, z}, V{.082, .735, z}, V{.110, .742, z}}, c.lod ? 3 : 6), .021, c.lod ? 8 : 22, alu, false, 0); }
        { std::vector<V> p; for (int i = 0; i <= 14; ++i) p.push_back({.128, .7425, mix(z0 + .01, z0 + L + .02, i / 14.0)}); sweep(half, p, {0, 1, 0}, [&] { std::vector<P2> o; const int k = c.lod ? 10 : 20; for (int i = 0; i < k; ++i) { const double w = 2 * PI * i / k; o.push_back({.046 * std::copysign(std::pow(std::fabs(std::cos(w)), .75), std::cos(w)), .036 * std::copysign(std::pow(std::fabs(std::sin(w)), .75), std::sin(w))}); } return o; }(), [](int i) { return mix(.86, 1.0, std::min(1.0, i / 4.0)); }, cover, false, 2); }
        // from the plenum forward to the filter box beside the radiator
        tube(half, spline({V{.128, .742, z0 + L + .02}, V{.140, .735, z0 + L + .12}, V{.220, .690, z0 + L + .24}, V{.270, .640, z0 + L + .33}}, 6), .038, c.lod ? 10 : 20, hose, false, 0); plate(half, plane({.285, .600, 1.70}, {1, 0, 0}, {0, 0, -1}), rrect(.30, .26, .04, 4), -.16, .055, .014, 3, carbon, carbon, .006, 2);
        // exhaust manifolds
        for (int i = 0; i < 6; ++i) { const double z = z0 + .070 + i * .104; tube(half, spline({V{.225, .545, z}, V{.262, .520, z - .010}, V{.272, .455, z - .03}, V{.250, .370, mix(z, z0 + .2, .5)}}, 4), .0165, c.lod ? 7 : 12, steel, false, 0); }
        tube(half, {{.250, .365, z0 + .50}, {.250, .355, z0 + .02}, {.240, .30, z0 - .08}}, .030, 12, steel, false, 0);
        // brace, dampers, reservoirs
        tube(half, {{.565, .735, 1.30}, {.285, .790, .82}, {0, .800, .60}}, .014, 12, carbon); lathe(half, plane({.505, .690, 1.41}, {1, 0, 0}, {0, 0, -1}), {{.055, -.20}, {.055, .010}, {.048, .018}, {.020, .020}, {.020, .034}, {0, .036}}, seg, {block, bronze, bronze, bronze, alu}, false);
        lathe(half, plane({.470, .665, .76}, {1, 0, 0}, {0, 0, -1}), {{.048, -.16}, {.048, .0}, {.040, .016}, {.022, .018}, {.022, .034}, {0, .036}}, seg, {black, black, black, alu, alu}, false);
        merged(c, "Engine", half, 34, PK_STATIC, RG);
        // front of the engine, spine of the plenums, name
        lathe(one, plane({0, .395, z0 + L}, {1, 0, 0}, {0, 1, 0}), {{.075, 0}, {.075, .020}, {.060, .024}, {.050, .012}, {0, .012}}, c.seg(48, 12), {black, black, alu, alu}, false); for (int s = -1; s <= 1; s += 2) lathe(one, plane({s * .105, .560, z0 + L}, {1, 0, 0}, {0, 1, 0}), {{.042, 0}, {.042, .018}, {.034, .021}, {0, .014}}, c.seg(36, 10), {black, black, alu}, false);
        { const Chart q = plane({0, .752, z0 + .5 * L}, {-1, 0, 0}, {0, 0, 1}); plate(one, q, rrect(.105, L - .02, .012, 3), -.02, .012, .004, 2, carbon, carbon); if (c.lod < 2) { const Chart r = plane({0, .7645, z0 + .5 * L}, {0, 0, 1}, {1, 0, 0}); script::write(one, r, "VALTORRE", 0, 0, .040, .0014, bronze, .085, .55, true); } }
        put(c.part("Engine"), one, 36, false, RG);
    }
}
}  // namespace vg::lev
