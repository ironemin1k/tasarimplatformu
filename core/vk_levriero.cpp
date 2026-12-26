// vk_levriero.cpp - Valtorre Levriero: the frame of the build (drawing, surfaces, shared lines, materials)
//
// The idea. A greyhound at full stretch: deep chest over the front wheels, belly drawn up, muscle over the hind legs. The
// car is two bodies, one lying in the other: the hull (wings, doors, tail) and the upper body (bonnet, screen, roof, deck).
// The line where they meet is one stroke of a reed pen: a hairline across the nose, broad where it holds the headlamp, a
// hairline again as bonnet gap, the foot of the windows, broad once more as tail lamp. There is no other line on the car
// that is not a door or a wheel.
#include "vk_levriero_int.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>

namespace vg {
namespace {
const char* const TEXT =
#include "vk_levriero_text.inc"
;
}
namespace lev {
void closeBacks(Car& c) {
    // x0 x1 y0 y1 z0 z1: only the triangles inside this box (|x|, |z|); fine: not needed on the far levels of detail
    struct { const char *part, *mat, *back; double b[6]; int most; } const l[] = {{"Body", "Panel_Gap", "Panel_Gap", {0, .80, .84, 1.26, 0, 2.0}, 1}, {"Tailgate", "Panel_Gap", "Panel_Gap", {0, 9, .84, 1.26, 0, 9}, 1},
        {"Rim", "Rim_Barrel_Dark", "Rim_Barrel_Dark", {0, 9, -9, 9, 0, 9}, 3}, {"Interior", "Headliner_Suede", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1},
        {"Body", "Plastic_Black_Gloss", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1}, {"Tailgate", "Plastic_Black_Gloss", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1}, {"Door_F", "Plastic_Black_Gloss", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1}, {"Quarter", "Plastic_Black_Gloss", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1},
        {"Wheelhouse", "Wheelhouse_Liner", "Panel_Gap", {.60, 9, 0, 9, 0, 9}, 2}, {"Underbody", "Undertray", "Undertray", {0, 9, 0, 9, 1.2, 9}, 2}, {"Underbody", "Carbon_Fibre", "Carbon_Fibre", {0, 9, 0, 9, 0, 9}, 2}, {"Interior", "Carbon_Fibre", "Panel_Gap", {0, 9, 0, .5, 0, 9}, 1}, {"Grille", "Plastic_Black_Satin", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1},
        {"Splitter", "Bay_Liner", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1}, {"Sill", "Bay_Liner", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1}, {"Body", "Door_Jamb_Paint", "Panel_Gap", {.35, .80, .50, .95, .50, 2.0}, 1}, {"Taillamp_Housing", "Tail_Tray", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1}, {"Headlamp_Housing", "Lamp_Black", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1}, {"Headlamp_Housing", "Lamp_Tray", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1}, {"Mirror", "Paint_Body", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 0}, {"Interior", "Carpet", "Panel_Gap", {0, 9, 0, 9, 0, 9}, 1}, {"Body", "Paint_Body", "Panel_Gap", {0, 9, 1.05, 9, 0, 9}, 1}, {"Body", "Bay_Liner", "Panel_Gap", {.46, 9, 0, 9, .45, 2.0}, 1},
        {"Quarter", "Paint_Body", "Panel_Gap", {.55, .98, .62, 1, .85, 1.95}, 0}, {"Fender", "Paint_Body", "Panel_Gap", {.55, .98, .62, 1, .85, 1.95}, 0}};
    for (auto* list : {&c.out.parts, &c.out.wheel, &c.out.wheelRear}) for (auto& p : *list) for (auto& q : l) if (c.lod <= q.most && p.name.rfind(q.part, 0) == 0) backs(p, c.mat(q.mat), c.mat(q.back), q.b, .0008f);
}


static bool frame(Car& c, std::string* err) {
    for (const char* k : {"tekne", "kaput", "kabin"}) if (!c.D.sheet.count(k)) { if (err) *err = std::string("çizimde ") + k + " yok"; return false; }
    for (const char* k : {"kaput_kenar", "kuyruk_kenar", "far_dis", "stop_dis", "kesim_tampon_on", "kesim_tampon_arka", "kapi", "agiz", "kaput_arka", "on_cam_ust", "tavan_arka", "arka_cam_son", "yan_cam_orta", "yan_cam_son", "solungac", "plaka", "kol"}) if (!c.D.line.count(k)) { if (err) *err = std::string("çizimde ") + k + " çizgisi yok"; return false; }
    std::vector<int> row; c.K = weave(c.D.sheet["kaput"]);
    // behind the nose the hull's inner border runs just under the bonnet's edge: lamp glass and wing end a few millimetres below it
    { const P2v e = c.D.curve2("kaput_kenar", 400); Sheet& t = c.D.sheet["tekne"]; const double in = c.D.n("koyun", .03), low = c.D.n("koyun", .005, 1);
      for (auto& q : t.at) { const double z = q[0].z; if (z > c.D.n("koyun", 2.0, 2) || z < c.D.n("koyun", .40, 3)) continue; double x = 0; for (size_t i = 0; i + 1 < e.size(); ++i) if ((e[i].y - z) * (e[i + 1].y - z) <= 0) x = mix(e[i].x, e[i + 1].x, (z - e[i].y) / (e[i + 1].y - e[i].y - 1e-12)); double u = .5 * (c.K.nu - 1), v = .8 * (c.K.nv - 1); if (x > 0 && c.K.find(2, {x - in, z}, u, v)) { const V k = c.K.at(u, v); q[0] = {k.x, k.y - low * ramp(.55, 1.15, z), z}; } } }
    c.T = weave(c.D.sheet["tekne"], &c.rowT); c.C = weave(c.D.sheet["kabin"], &row); c.rayRow = row[2];
    auto out = [](Net& n) { const double u = .5 * (n.nu - 1), v = .5 * (n.nv - 1); if (dot(n.normal(u, v), n.at(u, v) - V{0, .5, 0}) < 0) n.flip = !n.flip; };
    out(c.T); out(c.C);
    if (std::getenv("LEV_DEBUG")) for (auto& q : c.D.curve2("kaput_kenar", 44)) { double u = .5 * (c.K.nu - 1), v = .8 * (c.K.nv - 1), a = 0, b = 0; c.K.find(2, q, u, v); const V k = c.K.at(u, v); double e = 1e9; for (int i = 0; i < c.T.nu; ++i) for (int j = 0; j < c.T.nv; ++j) { const double d = len(c.T.at(i, j) - k); if (d < e) { e = d; a = i; b = j; } } c.T.nearest(k, a, b); const V t = c.T.at(a, b), N = c.T.normal(a, b), M = c.K.normal(u, v); std::fprintf(stderr, "rim z %.3f x %.3f  K.y %.4f  off %+.4f  v %.2f  turn %.1f\n", q.y, q.x, k.y, dot(k - t, N), b, std::acos(std::min(1.0, std::fabs(dot(N, M)))) * 57.3); }
    // the bonnet's rim lies flush on the hull's skin, round the nose and along the lamps
    { std::vector<V> l; for (auto& q : c.D.curve2("kaput_kenar", 60)) if (q.y > c.D.n("kaynak", 2.18, 1)) { double u = 0, v = 0; c.K.find(2, q, u, v); l.push_back(c.K.at(u, v)); } split(c.K); settle(c.K, c.T, l, c.D.n("kaynak", .22)); out(c.K); }
    c.hoodUV = c.K.trace(c.D.curve2("kaput_kenar", 160), {0, 1, 0}); for (auto& q : c.hoodUV) c.hoodEdge.push_back(c.K.at(q.x, q.y));
    // foot of the upper body: where its side dips into the hull
    double u = 0, v = 0; bool first = true;
    for (int i = 4; i <= 4 * (c.C.nu - 1); ++i) {
        const double x = 0.25 * i; auto side = [&](double y) { const V p = c.C.at(x, y); if (first) { double b = 1e9; for (int a = 0; a < c.T.nu; ++a) for (int e = 0; e < c.T.nv / 2; ++e) { const double d = len(c.T.at(a, e) - p); if (d < b) { b = d; u = a; v = e; } } first = false; } c.T.nearest(p, u, v); return dot(p - c.T.at(u, v), c.T.normal(u, v)); };
        double a = 0, b = c.rayRow; if (side(a) > 0 || side(b) < 0) continue;
        for (int k = 0; k < 36; ++k) { const double m = .5 * (a + b); if (side(m) < 0) a = m; else b = m; }
        side(.5 * (a + b)); c.baseC.push_back({x, .5 * (a + b)}); c.baseT.push_back({u, v}); c.baseLine.push_back(c.C.at(x, .5 * (a + b)));
    }
    if (c.baseC.size() < 8) { if (err) *err = "üst gövde tekneye oturmuyor"; return false; }
    return true;
}
}  // namespace lev

bool levrieroSpec(Spec& s) {
    s = Spec(); s.seti(P_HAND, 1); s.set(P_PAINT_R, .090f); s.set(P_PAINT_G, .220f); s.set(P_PAINT_B, .205f); s.seti(P_FINISH, 1);
    s.seti(P_RIM_COLOR, 0); s.seti(P_CALIPER, 0); s.seti(P_BRIGHT, 0); s.seti(P_INTERIOR, 0); s.set(P_GLASS_TINT, 0); std::snprintf(s.name, sizeof s.name, "%s", "Levriero"); return true;
}

VehicleMesh buildLevriero(const Spec& s, const GenOptions& opt, const std::string* text, std::string* err) {
    lev::Car c; c.spec = &s; c.opt = opt; c.lod = std::min(3, std::max(0, opt.lod)); c.den = net::densityOf(c.lod);
    if (!net::readDraft(text ? *text : TEXT, c.D, err)) return {};
    if (!lev::frame(c, err)) return {};
    shop::materials(c); lev::body(c); lev::wheels(c); lev::trim(c); lev::lamps(c); lev::jewels(c); lev::cabin(c); lev::bay(c); lev::closeBacks(c);
    // sizes and wheels
    VehicleMesh& m = c.out; const double z = c.D.n("teker", 1.41), rf = c.D.n("teker", .36, 1), rr = c.D.n("teker", .37, 4);
    m.wheelRadius = float(rf); m.wheelRadiusRear = float(rr); const double tf = c.D.n("iz", .85), tr = c.D.n("iz", .84, 1);
    for (int i = 0; i < 4; ++i) { const bool left = i % 2 == 0, front = i < 2; m.wheels[i] = {{float((left ? 1 : -1) * (front ? tf : tr)), float(front ? rf : rr), float(front ? z : -z)}, left, front}; }
    for (int k = 0; k < 3; ++k) { m.bmin[k] = 1e9f; m.bmax[k] = -1e9f; }
    for (auto& p : m.parts) for (auto& q : p.verts) for (int k = 0; k < 3; ++k) { m.bmin[k] = std::min(m.bmin[k], q.pos[k]); m.bmax[k] = std::max(m.bmax[k], q.pos[k]); }
    m.bmin[1] = 0;
    return m;
}
}  // namespace vg
