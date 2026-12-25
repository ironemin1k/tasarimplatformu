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
Part& Car::part(const std::string& name, int kind) {
    for (auto& p : out.parts) if (p.name == name) return p;
    out.parts.emplace_back(); out.parts.back().name = name; out.parts.back().kind = kind; return out.parts.back();
}
void both(Car& c, const std::string& name, const Skin& s, int mat, int kind, float rg) { put(c.part(name + "_L", kind), s, mat, false, rg); put(c.part(name + "_R", kind), s, mat, true, rg); }
void merged(Car& c, const std::string& name, const Skin& s, int mat, int kind, float rg) { put(c.part(name, kind), s, mat, false, rg); put(c.part(name, kind), s, mat, true, rg); }
void put(Part& p, Msh m, double crease, bool mirror, float rg) {
    if (m.F.empty()) return;
    if (mirror) m.mirror();
    m.shade(crease); std::map<int, std::vector<uint32_t>> by; const uint32_t base = uint32_t(p.verts.size());
    for (size_t i = 0; i < m.F.size(); ++i) for (int v : m.F[i]) by[m.M[i]].push_back(base + uint32_t(v));
    for (size_t i = 0; i < m.P.size(); ++i) { Vertex v{}; const V &q = m.P[i], &k = m.N[i]; v.pos[0] = float(q.x); v.pos[1] = float(q.y); v.pos[2] = float(q.z); v.nrm[0] = float(k.x); v.nrm[1] = float(k.y); v.nrm[2] = float(k.z); v.uv[1] = rg; p.verts.push_back(v); }
    for (auto& s : p.submeshes) { auto& b = by[s.material]; std::vector<uint32_t> own(p.indices.begin() + s.firstIndex, p.indices.begin() + s.firstIndex + s.indexCount); own.insert(own.end(), b.begin(), b.end()); b.swap(own); }
    p.indices.clear(); p.submeshes.clear();
    for (auto& kv : by) if (!kv.second.empty()) { p.submeshes.push_back({kv.first, uint32_t(p.indices.size()), uint32_t(kv.second.size())}); p.indices.insert(p.indices.end(), kv.second.begin(), kv.second.end()); }
}
// the back of a sheet, for the places where the eye can get behind it: a turned copy .8 mm below, in its own colour
static void backs(Part& p, int src, int col, const double* box, float down) {
    std::map<uint32_t, uint32_t> to; std::vector<uint32_t> add; for (auto& s : p.submeshes) if (s.material == src) for (uint32_t i = s.firstIndex; i + 2 < s.firstIndex + s.indexCount; i += 3) for (int k : {0, 2, 1}) {
        const uint32_t v = p.indices[i + uint32_t(k)]; auto it = to.find(v); if (it == to.end()) { Vertex w = p.verts[v]; for (int a = 0; a < 3; ++a) { w.pos[a] -= down * w.nrm[a]; w.nrm[a] = -w.nrm[a]; } it = to.emplace(v, uint32_t(p.verts.size())).first; p.verts.push_back(w); } add.push_back(it->second); }
    if (add.empty()) return; std::map<int, std::vector<uint32_t>> by; for (auto& s : p.submeshes) by[s.material].assign(p.indices.begin() + s.firstIndex, p.indices.begin() + s.firstIndex + s.indexCount); auto& b = by[col]; b.insert(b.end(), add.begin(), add.end());
    p.indices.clear(); p.submeshes.clear(); for (auto& kv : by) { p.submeshes.push_back({kv.first, uint32_t(p.indices.size()), uint32_t(kv.second.size())}); p.indices.insert(p.indices.end(), kv.second.begin(), kv.second.end()); }
}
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
void both(Car& c, const std::string& name, const Msh& m, double crease, int kind, float rg) { put(c.part(name + "_L", kind), m, crease, false, rg); put(c.part(name + "_R", kind), m, crease, true, rg); }
void merged(Car& c, const std::string& name, const Msh& m, double crease, int kind, float rg) { put(c.part(name, kind), m, crease, false, rg); put(c.part(name, kind), m, crease, true, rg); }

void materials(Car& c) {
    auto add = [&](const char* n, float r, float g, float b, float met, float ro, float cc = 0, float op = 1, uint32_t fl = 0, int role = R_NONE, float er = 0, float eg = 0, float eb = 0, float es = 0) {
        Material m{}; m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = b; m.metallic = met; m.roughness = ro; m.clearcoat = cc; m.clearcoatRoughness = 0.02f; m.opacity = op; m.flags = fl; m.role = role;
        m.emissive[0] = er; m.emissive[1] = eg; m.emissive[2] = eb; m.emissiveStrength = es; c.mats[n] = int(c.out.materials.size()); c.out.materials.push_back(m); };
    add("Paint_Body", .5f, .5f, .5f, .5f, .28f, 1, 1, MF_PAINT | MF_FLAKES, R_PAINT); add("Door_Jamb_Paint", .5f, .5f, .5f, .5f, .30f, 1, 1, MF_PAINT | MF_FLAKES, R_PAINT);
    add("Panel_Gap", .005f, .005f, .006f, 0, .9f); add("Panel_Frame", .004f, .004f, .004f, 0, .95f);
    add("Glass_Windscreen", .018f, .027f, .026f, 0, .03f, 1, .30f, MF_TRANSPARENT, R_GLASS); add("Glass_Side", .020f, .029f, .027f, 0, .03f, 1, .42f, MF_TRANSPARENT, R_GLASS);
    add("Glass_Privacy", .012f, .015f, .016f, 0, .03f, 1, .74f, MF_TRANSPARENT, R_GLASS); add("Glass_Lamp_Outer", .1f, .1f, .1f, 0, .02f, 0, .16f, MF_TRANSPARENT);
    add("Plastic_Black_Gloss", .010f, .010f, .011f, 0, .08f, 1); add("Plastic_Black_Satin", .030f, .031f, .034f, .04f, .46f); add("Lamp_Frit", .004f, .004f, .005f, 0, .08f, 1);
    add("Bay_Liner", .006f, .006f, .006f, 0, .85f); add("Wheelhouse_Liner", .018f, .018f, .020f, 0, .88f); add("Undertray", .024f, .025f, .027f, .05f, .72f);
    add("Carbon_Fibre", .055f, .058f, .064f, .28f, .28f, 1); add("Bronze_Satin", .46f, .30f, .17f, 1, .30f); add("Tyre_Rubber", .026f, .027f, .029f, 0, .78f); add("Tyre_Letter", .062f, .062f, .064f, 0, .72f); add("Alu_Satin", .46f, .46f, .47f, 1, .34f);
    add("Rim_Main", .105f, .108f, .115f, .9f, .32f, .6f, 1, 0, R_RIM); add("Rim_Machined", .74f, .75f, .76f, 1, .17f, .4f); add("Rim_Barrel_Dark", .030f, .030f, .032f, .6f, .40f); add("Brake_Bell", .055f, .056f, .060f, .85f, .38f); add("Radiator", .035f, .036f, .038f, .5f, .55f); add("Exhaust_Steel", .56f, .55f, .53f, 1, .22f); add("Exhaust_Inner", .02f, .02f, .02f, .3f, .7f); add("Brake_Disc", .20f, .20f, .205f, .35f, .36f); add("Caliper_Paint", .40f, .22f, .10f, .75f, .30f, 1, 1, 0, R_CALIPER);
    add("Lamp_Bezel", .060f, .061f, .065f, .85f, .30f, .3f); add("Lamp_Black", .006f, .006f, .007f, 0, .25f, .6f); add("Lamp_Chrome", .90f, .90f, .92f, 1, .06f); add("Lamp_Optic", .34f, .35f, .38f, 1, .07f);
    add("Lamp_Tray", .010f, .010f, .011f, 0, .62f); add("Lamp_Alu", .58f, .585f, .60f, 1, .24f); add("Lamp_Blade", .105f, .108f, .114f, 1, .27f); add("Lamp_Cell", .42f, .43f, .45f, 0, .10f, 1, 1, MF_EMISSIVE | MF_LIGHT_DRL, R_NONE, .12f, .117f, .112f, 1);
    add("Glass_Projector", .1f, .1f, .1f, 0, .02f, 0, .30f, MF_TRANSPARENT | MF_EMISSIVE | MF_LIGHT_HEAD, R_NONE, .95f, .97f, 1, .5f);
    add("Lamp_DRL", .85f, .85f, .85f, 0, .2f, 0, 1, MF_EMISSIVE | MF_LIGHT_DRL, R_NONE, 1, .97f, .92f, 1); add("Lamp_Low", .014f, .017f, .022f, 0, .05f, 1, 1, MF_EMISSIVE | MF_LIGHT_HEAD, R_NONE, 1, .95f, .86f, 1); add("Lamp_High", .014f, .017f, .022f, 0, .05f, 1, 1, MF_EMISSIVE | MF_LIGHT_HEAD, R_NONE, .92f, .95f, 1, 1);
    add("Lamp_Turn_Front", .60f, .56f, .50f, 0, .2f, 0, 1, MF_EMISSIVE | MF_LIGHT_INDICATOR, R_NONE, 1, .42f, .04f, 1);
    add("Engine_Block", .30f, .30f, .31f, .85f, .42f); add("Engine_Cover_Paint", .030f, .031f, .034f, .35f, .55f); add("Hood_Felt", .030f, .030f, .032f, 0, .95f); add("Tank_Plastic", .55f, .54f, .50f, 0, .38f, .2f); add("Hose_Rubber", .016f, .016f, .017f, 0, .6f);
    // cabin: ink above, saddle leather below, walnut, bronze
    add("Dash_Soft", .016f, .018f, .019f, 0, .62f); add("Leather_Main", .150f, .064f, .028f, 0, .46f, .12f, 1, MF_NAPPA, R_LEATHER); add("Leather_Secondary", .020f, .022f, .023f, 0, .50f, .1f, 1, MF_NAPPA); add("Carpet", .046f, .036f, .029f, 0, .95f); add("Headliner_Suede", .030f, .030f, .031f, 0, .95f);
    add("Dash_Plastic", .022f, .022f, .024f, 0, .52f); add("Dash_Gloss", .006f, .006f, .007f, 0, .10f, 1); add("Dash_Metal", .62f, .62f, .64f, 1, .30f); add("Dash_Trim_Walnut", .150f, .082f, .043f, 0, .42f, .35f); add("Dash_Thread", .42f, .24f, .12f, 0, .7f); add("Dash_Rubber", .014f, .014f, .015f, 0, .85f); add("Dash_Webbing", .050f, .050f, .053f, 0, .75f); add("Dash_Mirror", .86f, .87f, .88f, 1, .02f); add("Dash_Bronze", .40f, .265f, .155f, 1, .27f);
    add("Dash_UI_White", .5f, .5f, .5f, 0, .5f, 0, 1, MF_EMISSIVE | MF_SCREEN, R_NONE, 1.7f, 1.65f, 1.5f, 1); add("Dash_UI_Accent", .4f, .2f, .05f, 0, .5f, 0, 1, MF_EMISSIVE | MF_SCREEN, R_NONE, 1.6f, .62f, .14f, 1); add("Dash_UI_Red", .5f, .03f, .02f, 0, .5f, 0, 1, MF_EMISSIVE | MF_SCREEN, R_NONE, 1.9f, .12f, .05f, 1);
    add("Mirror_Pane", .72f, .74f, .76f, 1, .02f); add("Wiper_Rubber", .012f, .012f, .012f, 0, .7f);
    add("Lamp_DRL_Off", .8f, .8f, .78f, 0, .3f, .5f);
    add("Tail_Frame", .012f, .012f, .013f, 0, .22f, .8f); add("Tail_Tray", .022f, .005f, .005f, 0, .92f); add("Tail_Chrome", .34f, .35f, .37f, 1, .10f);
    add("Tail_Light", .62f, .016f, .011f, .25f, .20f, .6f, 1, MF_EMISSIVE | MF_LIGHT_TAIL, R_NONE, 1, .020f, .010f, 1); add("Tail_Brake", .46f, .010f, .008f, .30f, .20f, .6f, 1, MF_EMISSIVE | MF_LIGHT_BRAKE | MF_LIGHT_TAIL, R_NONE, 1, .015f, .008f, 1);
    add("Tail_Turn", .80f, .26f, .010f, .2f, .20f, .8f, 1, MF_EMISSIVE | MF_LIGHT_INDICATOR, R_NONE, 1, .42f, .04f, 1); add("Tail_Reverse", .74f, .74f, .76f, .5f, .16f, .8f, 1, MF_EMISSIVE | MF_LIGHT_REVERSE, R_NONE, 1, .97f, .92f, 1);
    add("Tail_Lens_Red_Smoked", .16f, .004f, .004f, 0, .03f, 1, .52f, MF_TRANSPARENT); add("Grille_Mesh", .010f, .010f, .010f, 0, .32f, .3f);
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

int handCount() { return 2; }
const char* const* handNames() { static const char* const n[] = {"Yok", "Levriero"}; return n; }
bool handSpec(int hand, Spec& s) {
    if (hand != 1) return false;
    s = Spec(); s.seti(P_HAND, 1); s.set(P_PAINT_R, .090f); s.set(P_PAINT_G, .220f); s.set(P_PAINT_B, .205f); s.seti(P_FINISH, 1);
    s.seti(P_RIM_COLOR, 0); s.seti(P_CALIPER, 0); s.seti(P_BRIGHT, 0); s.seti(P_INTERIOR, 0); s.set(P_GLASS_TINT, 0); std::snprintf(s.name, sizeof s.name, "%s", "Levriero"); return true;
}

VehicleMesh buildLevriero(const Spec& s, const GenOptions& opt, const std::string* text, std::string* err) {
    lev::Car c; c.spec = &s; c.opt = opt; c.lod = std::min(3, std::max(0, opt.lod)); c.den = net::densityOf(c.lod);
    if (!net::readDraft(text ? *text : TEXT, c.D, err)) return {};
    if (!lev::frame(c, err)) return {};
    lev::materials(c); lev::body(c); lev::wheels(c); lev::trim(c); lev::lamps(c); lev::jewels(c); lev::cabin(c); lev::bay(c); lev::closeBacks(c);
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
