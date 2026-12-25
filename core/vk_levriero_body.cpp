// vk_levriero_body.cpp - the Levriero's skin: panels cut from the drawn surfaces, glass, gaps and what stands behind them
#include "vk_levriero_int.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace vg::lev {
namespace {
P2v flip(P2v l) { std::reverse(l.begin(), l.end()); return l; }
P2v join(P2v a, const P2v& b) { a.insert(a.end(), b.begin(), b.end()); return a; }
P2v rounded(const std::vector<V>& k, int n) { std::vector<P3> c; for (auto& q : k) c.push_back({q.x, q.y, q.z}); P2v r; fillet(c.data(), int(c.size()), n, false, r); return r; }      // corners (a, b, radius)
void add(Car& c, const std::string& name, const Panel& p, int paint, int edge, int kind, float rg) { both(c, name, p.face, paint, kind, rg); both(c, name, p.edge, edge, kind, rg); }
void addM(Car& c, const std::string& name, const Panel& p, int paint, int edge, int kind, float rg) { merged(c, name, p.face, paint, kind, rg); merged(c, name, p.edge, edge, kind, rg); }
}  // namespace

void body(Car& c) {
    const Net &T = c.T, &K = c.K, &C = c.C; Draft& D = c.D; const Density& d = c.den; PanelStyle st(c.lod); st.k[E_ARCH].hem.depth = .009;      // a short lip: the tyre comes up behind it
    const int paint = c.mat("Paint_Body"), gap = c.mat("Panel_Gap"), black = c.mat("Plastic_Black_Gloss"), dark = c.mat("Bay_Liner");
    const double Tu = T.nu - 1, Tv = T.nv - 1;
    auto show = [&](const char* w, const std::vector<Piece>& o, const Net& n) { if (!std::getenv("LEV_DEBUG")) return; std::fprintf(stderr, "== %s\n", w); for (auto& q : o) std::fprintf(stderr, "  %d: %zu  (%.2f %.2f) .. (%.2f %.2f)\n", int(q.e), q.l.size(), q.l.front().x, q.l.front().y, q.l.back().x, q.l.back().y); const P2v l = net::rim(n, o, c.den, PanelStyle(c.lod)); std::fprintf(stderr, "  area %.3f, %zu\n", area(l), l.size()); };

    // ---------------------------------------------------------------- lines on the hull
    // the bonnet's rim on the hull, middle of the nose to the foot of the screen
    P2v rim = T.drape(c.hoodEdge); rim.front().x = 0;
    P2v lampO = T.drape(D.curve("far_dis", 90)); double a0 = 0, b0 = 0, a1 = 0, b1 = 0; const P2v lo = lampO;
    { P2v e = lampO; const P2 s = e.front() - e[1], q = e.back() - e[e.size() - 2]; e.insert(e.begin(), e.front() + s * 6); e.push_back(e.back() + q * 6); meet(e, rim, &a0, &b0); meet(e, rim, &a1, &b1, true); lampO = part(e, a0, a1); }
    c.lampOut = lampO; c.lampIn = part(rim, b0, b1);
    // foot of the windows, from the bonnet's corner on, up to the tail lamp; the tail lamp's rim; lower lip of the slot in the tail
    P2v foot = c.baseT, tailO = T.drape(D.curve("stop_dis", 90)); tailO.back().x = Tu; double ta = 0, tb = 0;
    { P2v e = tailO; e.insert(e.begin(), e.front() + (e.front() - e[1]) * 8); if (meet(e, foot, &ta, &tb)) { tailO = part(e, ta, double(e.size() - 1)); foot = part(foot, 0, tb); } }
    for (auto& q : flip(drapeStep(T, tailO, .008))) c.tailLo.push_back(T.at(q.x, q.y) - T.normal(q.x, q.y) * .006); const double tailTip = tb;
    // bonnet's corner to the first foot point
    P2v top = join(rim, foot);
    const P2v cutBF = T.drape(D.curve("kesim_tampon_on", 48)), cutRB = T.trace(D.curve2("kesim_tampon_arka", 60), {1, 0, 0});
    // straight pieces of a drawn cut get points of their own, so it stays straight where the hull folds over the shoulder
    auto fine = [](const P2v& l, double st) { P2v o; for (size_t i = 0; i + 1 < l.size(); ++i) { const int n = std::max(1, int(std::ceil(len(l[i + 1] - l[i]) / st))); for (int k = 0; k < n; ++k) o.push_back(mix(l[i], l[i + 1], double(k) / n)); } o.push_back(l.back()); return o; };
    const P2v doorL = T.trace(fine(rounded(D.line["kapi"], 8), c.lod == 0 ? .006 : c.lod == 1 ? .012 : 9), {1, 0, 0});
    auto arch = [&](int ax) { const double z0 = (ax ? -1 : 1) * D.n("teker", 1.41), y0 = D.n("teker", .36, ax ? 4 : 1), R = D.n("davlumbaz", .39, ax); P2v l; const int n = 72; const double lo2 = -0.62; for (int i = 0; i <= n; ++i) { const double w = mix(lo2, PI - lo2, double(i) / n); l.push_back({z0 + R * std::cos(w), y0 + R * std::sin(w)}); }
        P2v r; for (auto& q : l) if (q.y > 0.19) { const P2v one = T.trace({q}, {1, 0, 0}); if (one.empty()) continue; const V p = T.at(one[0].x, one[0].y); if (std::hypot(p.z - q.x, p.y - q.y) < .002) r.push_back(q); } return T.trace(r, {1, 0, 0}); };      // only where the hull reaches down to it      // front foot over the top to the rear foot
    const P2v archF = arch(0), archR = arch(1); c.archF = archF; c.archR = archR;
    auto down = [&](P2 p) { return P2v{p, {p.x, Tv}}; };      // from the arch's foot straight to the lower edge
    auto pt = [](const P2v& l, double t) { const size_t i = std::min(l.size() - 2, size_t(t)); return mix(l[i], l[i + 1], t - double(i)); };

    // ---------------------------------------------------------------- hull panels
    double p, q, r, s;
    // front bumper: hairline over the nose, the lamp's rim down to the cut, along the cut to the arch
    meet(lampO, cutBF, &p, &q); meet(cutBF, archF, &r, &s);
    const double lampCut = p, archCut = s;
    {
        std::vector<Piece> o{{part(rim, 0, b0), E_GAP}, {part(lampO, 0, p), E_TIGHT}, {part(cutBF, q, r), E_GAP}, {part(archF, s, 0), E_ARCH}, {join(down(archF.front()), {{0, Tv}}), E_NONE}, {{{0, Tv}, {0, rim.front().y}}, E_NONE}};
        P2v m = T.trace(rounded(D.line["agiz"], 8), {0, 0, 1}); m.front().x = 0; m.back().x = 0; c.mouth = m;      // the mouth opens the outline at the middle
        o.back().l = {{0, m.front().y}, {0, rim.front().y}}; o.insert(o.end() - 1, {m.size() ? flip(m) : m, E_RIM}); o.insert(o.end() - 2, {{{0, Tv}, {0, m.back().y}}, E_NONE});
        addM(c, "Bumper_Cover_F", panel(T, o, {}, d, st), paint, paint, PK_STATIC, RG_NOSE);
        merged(c, "Body", backing(T, part(rim, 0, b0), false, .016, .012), gap); both(c, "Fender", backing(T, part(cutBF, q, r), false, .016, .012), gap, PK_STATIC, RG_FENDER_F);
    }
    // front wing: lamp's rim from the cut on, bonnet gap, down the front edge of the door
    double df, dt2; meet(doorL, top, &df, &dt2); double dr, dt3; meet(doorL, top, &dr, &dt3, true);
    size_t low = 0; for (size_t i = 0; i < doorL.size(); ++i) if (T.at(doorL[i].x, doorL[i].y).y < T.at(doorL[low].x, doorL[low].y).y - 1e-4) low = i;      // first of the lowest points: the front lower corner
    {
        std::vector<Piece> o{{part(lampO, lampCut, double(lampO.size() - 1)), E_TIGHT}, {part(top, b1, dt2), E_GAP}, {part(doorL, df, double(low)), E_GAP}, {down(doorL[low]), E_NONE}, {{{doorL[low].x, Tv}, {archF.back().x, Tv}}, E_NONE}, {flip(down(archF.back())), E_NONE}, {part(archF, double(archF.size() - 1), archCut), E_ARCH}, {part(cutBF, r, q), E_GAP}};
        c.vent = T.trace(rounded(D.line["solungac"], 10), {1, 0, 0}); if (area(c.vent) < 0) c.vent = flip(c.vent);
        const Panel fp = panel(T, o, {{{c.vent, E_RIM}}}, d, st); add(c, "Fender", fp, paint, paint, PK_STATIC, RG_FENDER_F);
    }
    // door
    { std::vector<Piece> o{{part(top, dt2, dt3), E_GAP}, {part(doorL, dr, df), E_GAP}}; c.handle = T.trace(rounded(D.line["kol"], 6), {1, 0, 0}); c.door = join(part(top, dt2, dt3), part(doorL, dr, df)); add(c, "Door_F", panel(T, o, {{{c.handle, E_TIGHT}}}, d, st), paint, paint, PK_DOOR, RG_SIDES); { P2v h = c.handle; if (area(h) < 0) h = flip(h); add(c, "Door_F", panel(T, {{h, E_TIGHT}}, {}, d, st), paint, paint, PK_DOOR, RG_SIDES); both(c, "Door_F", backing(T, h, true, .010, .008), gap, PK_DOOR); } both(c, "Body", backing(T, part(doorL, df, dr), false, .016, .012), gap); }
    // rear wing with the sill: window foot, tail lamp's rim, slot, middle of the tail down to the bumper, arch, sill, round the door
    double x0, x1, y0, y1; meet(cutRB, archR, &x0, &x1); { P2v e = cutRB; e.back().x = Tu; }
    {
        P2v cut = part(cutRB, x0, double(cutRB.size() - 1)); cut.back().x = Tu;
        std::vector<Piece> o{{part(top, dt3, double(top.size() - 1)), E_GAP}, {tailO, E_TIGHT}, {{{Tu, tailO.back().y}, {Tu, cut.back().y}}, E_NONE}, {flip(cut), E_GAP}, {part(archR, x1, 0), E_ARCH}, {join(down(archR.front()), {{doorL[low].x, Tv}}), E_NONE}, {flip(down(doorL[low])), E_NONE}, {part(doorL, double(low), dr), E_GAP}};
        both(c, "Quarter", panel(T, o, {}, d, st).face, paint, PK_STATIC, RG_FENDER_R); both(c, "Quarter", panel(T, o, {}, d, st).edge, paint, PK_STATIC, RG_FENDER_R);
        std::vector<Piece> b{{cut, E_GAP}, {{{Tu, cut.back().y}, {Tu, Tv}}, E_NONE}, {join({{Tu, Tv}}, {{archR.back().x, Tv}}), E_LIP}, {flip(down(archR.back())), E_NONE}, {part(archR, double(archR.size() - 1), x1), E_ARCH}};
        { P2v m = T.trace(rounded(D.line["plaka"], 8), {0, 0, -1}); m.front().x = m.back().x = Tu; c.plate = m; b[1].l = {{Tu, cut.back().y}, {Tu, m.front().y}}; b.insert(b.begin() + 2, {m, E_LIP}); b.insert(b.begin() + 3, {{{Tu, m.back().y}, {Tu, Tv}}, E_NONE}); }
        addM(c, "Bumper_Cover_R", panel(T, b, {}, d, st), paint, paint, PK_STATIC, RG_TAIL); both(c, "Quarter", backing(T, cut, false, .016, .012), gap, PK_STATIC, RG_FENDER_R);
    }
    (void)y0; (void)y1;

    // ---------------------------------------------------------------- bonnet
    {
        const P2v back = K.trace(D.curve2("kaput_arka", 40), {0, 1, 0}); double e, f; meet(c.hoodUV, back, &e, &f); P2v h = part(c.hoodUV, 0, e); h.front().y = 0; P2v bk = part(back, f, 0); bk.back().y = 0;
        std::vector<Piece> o{{h, E_GAP}, {bk, E_GAP}, {{bk.back(), h.front()}, E_NONE}}; const Panel hp = panel(K, o, {}, d, st); c.hood = hp.face; addM(c, "Hood", hp, paint, paint, PK_HOOD, RG_HOOD);
        P2v ho = part(c.hoodUV, e, double(c.hoodUV.size() - 1)); std::vector<Piece> cw{{flip(bk), E_NONE}, {ho, E_NONE}, {{ho.back(), {ho.back().x, 0}}, E_NONE}, {{{ho.back().x, 0}, bk.back()}, E_NONE}};
        merged(c, "Body", offset(panel(K, cw, {}, d, st).face, -.012), black, PK_STATIC, RG_HOOD);      // the cowl
        both(c, "Body", backing(K, h, false, .009, .012), gap);
    }

    // ---------------------------------------------------------------- upper body
    {
        const double Cv = C.nv - 1, ray = c.rayRow; const P2v tail = [&] { P2v t = C.trace(D.curve2("kuyruk_kenar", 80), {0, 1, 0}); t.front().y = Cv; return t; }();      // rim of the deck, middle first
        // edges of the bow: a little below and above the roof line, measured on the skin
        const double below = D.n("yay", .012), above = D.n("yay", .026, 1), aboveR = D.n("yay", .045, 2);
        auto off = [&](double u, double m) { V a, b; double v = ray; for (int i = 0; i < 24; ++i) { C.at(u, v, &a, &b); v += m / 24 / len(b); } return v; };
        P2v lowL, highL; for (int i = 8; i <= 4 * (C.nu - 1); ++i) { const double u = .25 * i, z = C.at(u, ray).z; lowL.push_back({u, off(u, -below)}); highL.push_back({u, off(u, mix(above, aboveR, ramp(-.9, -1.9, z)))}); }
        P2v foot2 = shift(C, c.baseC, 0);
        // the dark channel from the screen to the end of the rear window
        P2v end = C.trace(D.curve2("arka_cam_son", 30), {0, 1, 0}); end.front().y = Cv; double h0, h1; meet(highL, end, &h0, &h1); const P2v chE = part(end, h1, 0), high = part(highL, 0, h0);
        auto across = [&](const char* name) { P2v l = C.trace(D.curve2(name, 30), {0, 1, 0}); l.front().y = Cv; double e, f; meet(high, l, &e, &f); return std::make_pair(part(l, 0, f), e); };
        const auto hdr = across("on_cam_ust"), mid = across("tavan_arka");
        const int ws = c.mat("Glass_Windscreen"), roof = c.mat("Glass_Privacy"), sg = c.mat("Glass_Side");
        auto pane = [&](const std::vector<Piece>& o, int glass, double frit, const std::string& name, int kind, bool two, float rg) {
            const Panel g = panel(C, o, {}, d, st); const P2v in = net::rim(C, o, d, st, frit);
            const Skin f = skin(C, {{g.loops[0], false}, {in, true}}, d), k = skin(C, {{in, false}}, d);
            auto go = [&](const Skin& x, int m) { if (two) both(c, name, x, m, kind, rg); else merged(c, name, x, m, kind, rg); }; go(k, glass); go(f, black); go(g.edge, black);
        };
        pane({{{{high.front().x, Cv}, high.front()}, E_NONE}, {part(high, 0, hdr.second), E_GLASS}, {flip(hdr.first), E_GLASS}, {{{hdr.first.front().x, Cv}, {high.front().x, Cv}}, E_NONE}}, ws, .034, "Body", PK_STATIC, false, RG_GREENHOUSE);
        pane({{hdr.first, E_GLASS}, {part(high, hdr.second, mid.second), E_GLASS}, {flip(mid.first), E_GLASS}, {{{mid.first.front().x, Cv}, {hdr.first.front().x, Cv}}, E_NONE}}, roof, .030, "Body", PK_STATIC, false, RG_GREENHOUSE);
        pane({{mid.first, E_GLASS}, {part(high, mid.second, double(high.size() - 1)), E_GLASS}, {chE, E_GLASS}, {{{chE.back().x, Cv}, {mid.first.front().x, Cv}}, E_NONE}}, ws, .034, "Tailgate", PK_TRUNK, false, RG_REAR_GLASS);
        // cross members under the joints of the panes: they reach under the bow, so the rounded corners of the glass never open into the cabin
        for (const P2v* l : {&hdr.first, &mid.first}) {
            P2v q = *l; { const P2 a = q[q.size() - 2], b = q.back(); const double w = .040 / std::max(1e-6, len(C.at(b.x, b.y) - C.at(a.x, a.y))); q.push_back({b.x + (b.x - a.x) * w, b.y + (b.y - a.y) * w}); }
            const int n = int(q.size()); for (int face = 0; face < 2; ++face) { Msh m; sheet(m, n, 7, [&](int i, int j) { const P2 p = q[size_t(i)]; V a, b; C.at(p.x, p.y, &a, &b); const double e = (j - 3) / 3.0, u = p.x + e * .029 / len(a); return C.at(u, p.y) - C.normal(u, p.y) * ((face ? .0175 : .0080) + (face ? -.0085 * e * e * e * e : 0)); }, [&](int, int) { return face ? c.mat("Headliner_Suede") : black; });
                m.towards(0, face ? V{0, -1, 0} : V{0, 1, 0}); if (face && c.lod < 2) for (int side = -1; side <= 1; side += 2) { std::vector<V> e; for (auto& p : q) { V a, b; C.at(p.x, p.y, &a, &b); const double u = p.x + side * .029 / len(a); e.push_back(C.at(u, p.y) - C.normal(u, p.y) * .0098); } tube(m, e, .0024, c.lod ? 5 : 8, c.mat("Leather_Secondary"), false, 0); } merged(c, "Body", m, 50, PK_STATIC, RG_GREENHOUSE); }
        }
        // side windows: between the foot and the bow's lower edge, closed behind by a drawn line
        P2v rearS = C.trace(D.curve2("yan_cam_son", 24), {1, 0, 0}), post = C.trace(D.curve2("yan_cam_orta", 12), {1, 0, 0}); double e, f, g, h, k0, k1;
        meet(lowL, foot2, &k0, &k1);      // front tip
        meet(rearS, lowL, &e, &f); meet(rearS, foot2, &g, &h); double pa, pb, pc, pd; meet(post, lowL, &pa, &pb); meet(post, foot2, &pc, &pd);
        pane({{part(lowL, k0, pb), E_GLASS}, {part(post, pa, pc), E_GLASS}, {part(foot2, pd, k1), E_GLASS}}, sg, .012, "Door_F", PK_DOOR, true, RG_GREENHOUSE);
        pane({{part(lowL, pb, f), E_GLASS}, {part(rearS, e, g), E_GLASS}, {part(foot2, h, pd), E_GLASS}, {part(post, pc, pa), E_GLASS}}, sg, .012, "Quarter", PK_STATIC, true, RG_GREENHOUSE);
        // the painted bow: up the screen pillar, over the door, down to the deck
        double w0, w1; const P2v deckIn = C.trace(D.curve2("kapak", 30), {0, 1, 0}); (void)deckIn; meet(tail, foot2, &w0, &w1);
        P2v fo = part(foot2, 0, w1), tl = part(tail, 0, w0);
        for (auto& q : join(tl, part(foot2, w1, tailTip))) c.tailUp.push_back(C.at(q.x, q.y) - C.normal(q.x, q.y) * .011);
        std::vector<Piece> o{{part(foot2, 0, k1), E_GAP}, {part(lowL, k0, f), E_GLASS}, {part(rearS, e, g), E_GLASS}, {part(foot2, h, w1), E_GAP}, {flip(tl), E_GAP}, {{{tail.front().x, Cv}, {chE.back().x, Cv}}, E_NONE}, {flip(chE), E_GLASS}, {flip(high), E_GLASS}, {{high.front(), {high.front().x, foot2.front().y}, foot2.front()}, E_NONE}};
        show("bow", o, C); const Panel bw = panel(C, o, {}, d, st); c.bow = skin(C, {{net::rim(C, o, d, st, -.014), false}}, d); /* the lining reaches a little under the panes' black edges */ merged(c, "Body", bw.face, paint, PK_STATIC, RG_GREENHOUSE); merged(c, "Body", bw.kind[E_GLASS], black, PK_STATIC, RG_GREENHOUSE); merged(c, "Body", bw.kind[E_GAP], paint, PK_STATIC, RG_GREENHOUSE);
        both(c, "Body", backing(C, fo, false, .012, .012), gap);
    }
    (void)dark;
}
}  // namespace vg::lev
