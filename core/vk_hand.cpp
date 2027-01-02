// vk_hand.cpp - builds a car from its page (see vk_hand.h): order of work, materials, wheels' places, the pages that come with the core
//
//   renk PAINT r g b [kaplama=metalik] ...    (see handSpec)      malzeme NAME taban=r/g/b metal=0 puruz=.5 vernik=0 [opak=1] [isik=r/g/b/s]
//   agirlik kg=1500                                              mass; soket NAME : x y z
#include "vk_hand.h"
#include "vk_levriero.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>

namespace vg {
namespace {
struct Page { const char *name, *kind, *text; };
const Page kPage[] = {
#include "vk_hand_pages.inc"
    {nullptr, nullptr, nullptr}};
constexpr int kPages = int(sizeof kPage / sizeof kPage[0]) - 1;
struct Shared { const char *name, *text; };
const Shared kShared[] = {
#include "vk_hand_shared.inc"
    {nullptr, nullptr}};
const char* shared(const std::string& name) {
    if (const char* dir = std::getenv("HAND_ORTAK")) { static std::map<std::string, std::string> have; auto f = have.find(name); if (f == have.end()) { std::ifstream in(std::string(dir) + "/" + name + ".txt"); std::stringstream b; b << in.rdbuf(); f = have.emplace(name, b.str()).first; } if (!f->second.empty()) return f->second.c_str(); }      // for work on the pages
    for (const Shared* s = kShared; s->name; ++s) if (name == s->name) return s->text; return nullptr; }
const bool kReady = (net::sharedPage = shared, true);
}  // namespace
int handPageCount() { return kPages; }
const char* handPageName(int p) { return p >= 1 && p <= kPages ? kPage[p - 1].name : ""; }
const char* handPageText(int p) { return p >= 1 && p <= kPages ? kPage[p - 1].text : ""; }

bool handPaint(const std::string& text, Spec& s) {
    (void)kReady; net::sharedPage = shared;
    net::Draft d; if (!net::readDraft(text, d, nullptr)) return false;
    for (auto& i : d.item) if (i.kind == "renk") {
        for (int k = 0; k < 3; ++k) { s.set(P_PAINT_R + k, float(i.num("govde", .3, k))); s.set(P_PAINT2_R + k, float(i.num("ikinci", .05, k))); }
        s.seti(P_FINISH, int(i.num("kaplama", 1))); s.seti(P_RIM_COLOR, int(i.num("jant", 0))); s.seti(P_CALIPER, int(i.num("kaliper", 0))); s.seti(P_BRIGHT, 0); s.seti(P_INTERIOR, int(i.num("doseme", 0))); s.set(P_GLASS_TINT, float(i.num("cam", 0))); return true; }
    return true;
}
int handCount() { return 2 + kPages; }
const char* const* handNames() { static const std::vector<const char*> n = [] { std::vector<const char*> v{"Yok", "Levriero"}; for (int i = 0; i < kPages; ++i) v.push_back(kPage[i].name); return v; }(); return n.data(); }
const char* handKind(int h) { return h == 1 ? "Uzun kaputlu GT, V12" : h >= 2 && h < handCount() ? kPage[h - 2].kind : ""; }
bool handSpec(int hand, Spec& s) {
    if (hand == 1) return levrieroSpec(s); if (hand < 2 || hand >= handCount()) return false;
    s = Spec(); s.seti(P_HAND, hand); handPaint(kPage[hand - 2].text, s); std::snprintf(s.name, sizeof s.name, "%s", kPage[hand - 2].name); return true;
}

namespace hand {
static void more(Car& c) {      // materials the Levriero did without
    auto add = [&](const char* n, float r, float g, float b, float met, float ro, float cc = 0, float op = 1, uint32_t fl = 0, int role = R_NONE, float er = 0, float eg = 0, float eb = 0, float es = 0) {
        Material m{}; m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = b; m.metallic = met; m.roughness = ro; m.clearcoat = cc; m.clearcoatRoughness = .02f; m.opacity = op; m.flags = fl; m.role = role;
        m.emissive[0] = er; m.emissive[1] = eg; m.emissive[2] = eb; m.emissiveStrength = es; if (!c.mats.count(n)) { c.mats[n] = int(c.out.materials.size()); c.out.materials.push_back(m); } };
    add("Paint_Second", .02f, .02f, .022f, .4f, .28f, 1, 1, MF_PAINT | MF_FLAKES, R_PAINT2);
    add("Trim_Chrome", .80f, .81f, .83f, 1, .06f, .3f); add("Trim_Satin", .50f, .505f, .52f, 1, .28f); add("Trim_Dark", .060f, .062f, .067f, .9f, .26f, .4f); add("Cladding", .026f, .027f, .029f, 0, .62f); add("Skid_Silver", .20f, .204f, .21f, .3f, .38f); add("Cladding_Light", .10f, .102f, .106f, 0, .58f);
    add("Glass_Clear", .1f, .1f, .1f, 0, .02f, 0, .12f, MF_TRANSPARENT); add("Glass_Lamp_Fluted", .5f, .5f, .52f, 0, .06f, .6f, .26f, MF_TRANSPARENT); add("Tail_Reflex", .34f, .008f, .006f, .15f, .16f, 1); add("Tail_Lens_Red", .42f, .010f, .010f, 0, .03f, 1, .62f, MF_TRANSPARENT); add("Tail_Lens_Amber", .72f, .22f, .010f, 0, .03f, 1, .62f, MF_TRANSPARENT);
    add("Lens_Clear", .93f, .97f, 1.f, 0, .02f, 0, .16f, MF_TRANSPARENT); add("Lens_Red", .55f, .012f, .010f, 0, .02f, 0, .55f, MF_TRANSPARENT); add("Lens_Amber", .80f, .27f, .012f, 0, .02f, 0, .50f, MF_TRANSPARENT); add("Lens_Red_Tail", .55f, .0022f, .0020f, 0, .02f, 0, .994f, MF_TRANSPARENT | MF_EMISSIVE | MF_LIGHT_TAIL | MF_LIGHT_BRAKE, R_NONE, 1, .020f, .010f, .45f); add("Lens_Amber_Turn", .78f, .17f, .002f, 0, .02f, 0, .985f, MF_TRANSPARENT | MF_EMISSIVE | MF_LIGHT_INDICATOR, R_NONE, 1, .42f, .04f, .5f); add("Lens_Clear_Reverse", .95f, .96f, 1.f, 0, .02f, 0, .30f, MF_TRANSPARENT | MF_EMISSIVE | MF_LIGHT_REVERSE, R_NONE, 1, .97f, .92f, .4f);      // moulded lamp glass: solid, coloured through and through, and it glows with the bulb behind it
    add("Seat_Kazayagi", .26f, .225f, .175f, 0, .95f); add("Rezistans", .16f, .075f, .035f, .2f, .5f); add("Lamp_White", .78f, .78f, .76f, 0, .35f, .3f); add("Brake_Disc_Ceramic", .085f, .086f, .090f, .35f, .34f); add("Rim_Barrel_Satin", .024f, .024f, .025f, 0, .60f); add("Rim_Titan", .115f, .108f, .100f, .88f, .30f, .35f, 1, 0, R_NONE); add("Lamp_Chip", .78f, .66f, .12f, 0, .45f);
    add("Engine_Crackle", .30f, .150f, .055f, .60f, .50f); add("Titan", .46f, .425f, .385f, 1, .26f); add("Titan_Saman", .50f, .335f, .150f, 1, .24f); add("Titan_Mavi", .105f, .130f, .330f, 1, .24f); add("Heat_Foil_Gold", .86f, .575f, .200f, 1, .20f); add("Spring_Paint", .62f, .40f, .070f, .3f, .28f, .8f); add("Hose_Braid", .10f, .10f, .105f, .6f, .42f);
    add("Lamp_DRL_Amber", .85f, .55f, .20f, 0, .2f, 0, 1, MF_EMISSIVE | MF_LIGHT_DRL, R_NONE, 1, .55f, .12f, 1); add("Badge_Light", .8f, .8f, .8f, 0, .2f, .4f, 1, MF_EMISSIVE | MF_LIGHT_DRL, R_NONE, 1, .97f, .92f, .5f);
    add("Lamp_Mirror", .82f, .82f, .84f, 1, .17f); add("Whitewall", .62f, .61f, .58f, 0, .6f); add("Rim_Steel", .52f, .53f, .55f, .9f, .26f, .4f, 1, 0, R_RIM); add("Rim_Paint", .5f, .5f, .5f, .5f, .30f, 1, 1, MF_PAINT, R_PAINT);
    add("Seat_Cloth", .070f, .072f, .078f, 0, .92f); add("Seat_Wool", .20f, .18f, .155f, 0, .95f); add("Dash_Wool", .13f, .12f, .105f, 0, .95f); add("Leather_Light", .42f, .36f, .28f, 0, .5f, .1f, 1, MF_NAPPA); add("Leather_Aged", .13f, .055f, .024f, 0, .5f, .1f, 1, MF_AGED); add("Dash_Paint", .5f, .5f, .5f, .4f, .30f, 1, 1, MF_PAINT, R_PAINT); add("Dash_Trim_Oak", .30f, .20f, .115f, 0, .5f, .25f); add("Dash_Chrome", .80f, .81f, .82f, 1, .07f); add("Dash_Dark_Metal", .075f, .077f, .082f, .9f, .30f); add("Headliner_Light", .30f, .285f, .26f, 0, .95f); add("Carpet_Light", .16f, .145f, .125f, 0, .95f); add("Dash_Bakelite", .60f, .57f, .50f, 0, .22f, .6f);
    add("Dash_Screen", .004f, .004f, .005f, 0, .06f, 1); add("Dash_UI_Back", .010f, .013f, .018f, 0, .2f, .9f, 1, MF_EMISSIVE | MF_SCREEN, R_NONE, .030f, .040f, .055f, 1); add("Dash_UI_Blue", .08f, .25f, .5f, 0, .5f, 0, 1, MF_EMISSIVE | MF_SCREEN, R_NONE, .22f, .75f, 1.6f, 1); add("Dash_UI_Green", .1f, .4f, .2f, 0, .5f, 0, 1, MF_EMISSIVE | MF_SCREEN, R_NONE, .25f, 1.2f, .55f, 1); add("Dash_UI_Grey", .2f, .2f, .22f, 0, .5f, 0, 1, MF_EMISSIVE | MF_SCREEN, R_NONE, .28f, .30f, .34f, 1); add("Dash_Ambient", .6f, .5f, .4f, 0, .4f, 0, 1, MF_EMISSIVE | MF_SCREEN, R_NONE, 1.1f, .62f, .30f, 1);
    add("Dial_Face", .010f, .010f, .011f, 0, .35f); add("Dial_Cream", .62f, .58f, .47f, 0, .4f); add("Dial_Ink", .02f, .02f, .02f, 0, .5f); add("Plate_White", .74f, .74f, .72f, 0, .35f, .3f); add("Dash_Trim_Ink", .012f, .012f, .014f, 0, .4f); add("Wood_Bed", .24f, .15f, .08f, 0, .55f, .1f); add("Bed_Liner", .020f, .020f, .021f, 0, .82f);
    for (auto& m : c.out.materials) if (m.name.find("Dash_Trim_") == 0) m.clearcoatRoughness = .20f;      // open pored veneer is oiled or varnished satin, no mirror
    for (auto* it : c.all("malzeme")) { Material m{}; m.name = it->name; auto f = c.mats.find(it->name); if (f != c.mats.end()) m = c.out.materials[size_t(f->second)]; if (it->has("gibi")) { auto g = c.mats.find(it->str("gibi")); if (g == c.mats.end()) { c.fail(*it, "malzeme yok: " + it->str("gibi")); continue; } m = c.out.materials[size_t(g->second)]; m.name = it->name; }
        if (it->has("taban")) for (int k = 0; k < 3; ++k) m.base[k] = float(it->num("taban", 0, k)); if (it->has("metal")) m.metallic = float(it->num("metal", 0)); if (it->has("puruz")) m.roughness = float(it->num("puruz", .5)); if (it->has("vernik")) m.clearcoat = float(it->num("vernik", 0)); m.clearcoatRoughness = .02f; if (it->has("opak") || !(m.opacity > 0)) m.opacity = float(it->num("opak", 1)); if (it->has("isik")) { for (int k = 0; k < 3; ++k) m.emissive[k] = float(it->num("isik", 0, k)); m.emissiveStrength = float(it->num("isik", 1, 3)); m.flags |= MF_EMISSIVE; }
        if (it->has("rolsuz")) m.role = R_NONE;
        if (f != c.mats.end()) c.out.materials[size_t(f->second)] = m; else { c.mats[it->name] = int(c.out.materials.size()); c.out.materials.push_back(m); } }
}
}  // namespace hand

VehicleMesh buildHand(const Spec& s, const GenOptions& opt, const std::string& text, std::string* err) {
    hand::Car c; std::string note; c.err = err ? err : &note; c.spec = &s; c.opt = opt; c.lod = std::min(3, std::max(0, opt.lod)); c.den = net::densityOf(c.lod);
    net::sharedPage = shared; if (!net::readDraft(text, c.D, c.err)) return {};
    shop::materials(c); hand::more(c); if (!hand::surfaces(c)) return {};
    hand::pressings(c, false); hand::cuts(c); hand::sheets(c); hand::pressings(c, true); hand::lamps(c); hand::trim(c); hand::under(c); hand::wheels(c); hand::cabin(c); hand::bay(c); hand::doors(c); hand::finish(c);
    VehicleMesh& m = c.out; if (auto* a = c.first("agirlik")) m.curbMassKg = float(a->num("kg", 1500));
    for (auto* k : c.all("soket")) if (!k->pt.empty() && k->pt[0].size() > 2) m.sockets.push_back({k->name, {float(k->pt[0][0]), float(k->pt[0][1]), float(k->pt[0][2])}});
    m.wheelRadius = float(c.tyreR[0]); m.wheelRadiusRear = float(c.tyreR[1]);
    for (int i = 0; i < 4; ++i) { const bool left = i % 2 == 0; const int ax = i < 2 ? 0 : 1; m.wheels[i] = {{float((left ? 1 : -1) * c.track[ax]), float(c.tyreR[ax]), float(c.axle[ax])}, left, ax == 0}; }
    for (int k = 0; k < 3; ++k) { m.bmin[k] = 1e9f; m.bmax[k] = -1e9f; }
    for (auto& p : m.parts) for (auto& q : p.verts) for (int k = 0; k < 3; ++k) { m.bmin[k] = std::min(m.bmin[k], q.pos[k]); m.bmax[k] = std::max(m.bmax[k], q.pos[k]); }
    m.bmin[1] = 0; m.parts.erase(std::remove_if(m.parts.begin(), m.parts.end(), [](const Part& p) { return p.indices.empty(); }), m.parts.end());
    return m;
}
std::string handNotes(int hand) { std::string err; Spec s; if (hand < 2 || !handSpec(hand, s)) return err; GenOptions o; o.lod = 3; o.runtimeBody = true; buildHand(s, o, handPageText(hand - 1), &err); return err; }
}  // namespace vg
