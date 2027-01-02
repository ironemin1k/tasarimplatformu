// vk_hand.h - cars drawn by hand from one page of text (tools/yuzeyler/NAME.txt). The page holds everything: the surfaces of
// the body (vk_net), the lines its panels are cut along, lamps, grilles, wheels, the cabin. This builder knows no car: every
// line of the page is an item one of the makers below understands, so what is made for one car can be used by the next.
//
//   surfaces    tekne (hull: bumpers, wings, doors, tail), kaput (bonnet), kabin (screen, roof, deck); any others by name
//   kesim       a line the skin is cut along, seen from the side, the front, the back, from above, or in space
//   sac         a panel: the field between the cuts that holds a given point
//   lamba, serit, mercek, kup, kanat, piksel, yuvarlak ...   lamps and what glows in them
//   izgara, kanal, cita, ayna, kol, egzoz, etek, kanat ...    what is let into the skin or stands on it
//   jant, lastik, fren                                         wheels
//   gogus, konsol, kapi_ic, koltuk, direksiyon, ekran ...      cabin
// The words are listed with their keys at the head of the file that makes them (vk_hand_*.cpp).
#pragma once
#include "vk_parts.h"
#include <array>
#include <set>

namespace vg {
// the pages that come with the core, 1 .. handPageCount(); P_HAND 1 is the Levriero, page n is P_HAND 1 + n
int handPageCount();
const char* handPageName(int page);
const char* handPageText(int page);
bool handPaint(const std::string& text, Spec& s);      // the colours a page asks for (its line `renk`)
VehicleMesh buildHand(const Spec& s, const GenOptions& opt, const std::string& text, std::string* err = nullptr);
std::string handNotes(int hand);      // what the page of a built-in car could not do: a cut that does not hold, a seed beside the surface. Empty when all is well
}  // namespace vg

namespace vg::hand {
using namespace shop;

struct Curve { std::string name, net; P2v uv; std::vector<Edge> seg; bool closed = false, back = false; };      // seg: kind of every segment (one: all the same)
struct Face { std::vector<Piece> outline; std::vector<std::vector<Piece>> holes; P2v ring; std::vector<P2v> inner; bool middle = false; std::set<std::string> by; bool holds(P2 p) const; };
std::vector<Face> partition(const Net& n, const std::vector<Curve>& cut);      // all fields the lines cut the surface into

// place inside a lamp or a strip between two rims: s 0..1 along it, w 0..1 from the first rim to the second, d metres under the skin
struct Bed { const Net* n = nullptr; P2v a, b; std::vector<double> sa, sb; double L = 0; Bed() = default; Bed(const Net& net, P2v lo, P2v up);
    double wide(double s) const; V at(double s, double w, double d, V* nrm = nullptr) const; };

struct Lamp { std::string name, net, part; int kind = PK_STATIC; bool front = true, two = true; Bed bed; double depth = .05; float rg = RG_HEADLAMPS; };

struct Car : Shop {
    Draft D; std::string* err = nullptr; bool bad = false;
    std::map<std::string, Net> net; std::map<std::string, std::vector<int>> row;
    std::vector<Curve> cut; std::map<std::string, std::vector<Face>> field;
    std::map<std::string, Lamp> lamp;
    // the foot of the upper body: on both nets, in space, and how wide the weld to the hull is there (0: a gap)
    P2v baseC, baseT; std::vector<V> base; std::vector<double> weld;
    std::vector<std::array<V, 2>> mouth; size_t mouthBare = 0;      // the edge of the boot's opening with the skin's normals, one half, from the middle at the front to the middle at the back (kaynak duzgun); mouthBare: from there on the sheet has no flange
    std::vector<V> hoodEdge; P2v hoodUV;
    double axle[2] = {1.4, -1.4}, tyreR[2] = {.34, .34}, tyreW[2] = {.24, .24}, rimR[2] = {.24, .24}, track[2] = {.8, .8};
    std::map<std::string, Skin> skins;            // faces of the panels already made, by part, for linings
    struct Pane { std::string part, net; P2v ring; bool two; }; std::vector<Pane> panes;      // glass, for its seals
    std::set<std::string> outside;                // drawn sheets that belong to the outside of the car
    std::map<std::string, P2v> doorRing;          // outline of the doors on the hull
    void fail(const Item& it, const std::string& w);
    const Item* first(const std::string& kind) const; std::vector<const Item*> all(const std::string& kind) const;
    const Net& skinOf(const std::string& name);   // a net by name, also "tekne+8": the hull 8 mm further out
    const Curve* line(const std::string& name) const;
    std::vector<V> space(const Curve& c) const;
    int row1(const std::string& netName, const std::string& feature) const;
    int m(const Item& it, const char* key, const char* def);      // material named by an item
};
// how far out the belly may reach beside a wheel: a front wheel turned by 30 degrees needs room at its inner corners
inline double beside(const Car& c, int ax) { const double w = .5 * c.tyreW[ax]; return ax ? c.track[1] - w - .04 : std::min(c.track[0] - w - .16, c.track[0] - .5 * c.tyreR[0] - .866 * w - .016); }
// one part or a left and a right one
// the faces from f0 on get a back of their own
inline void backed(Msh& m, size_t f0, int mat = -1) { const size_t n = m.F.size(); for (size_t i = f0; i < n; ++i) { const auto f = m.F[i]; m.F.push_back({f[0], f[2], f[1]}); m.M.push_back(mat < 0 ? m.M[i] : mat); } }
// a turned lining d metres under a skin; where the skin curls tighter than that the faces that would turn over are left out
inline Skin liningOf(const Skin& s, double d) { Skin r = net::offset(s, -d, true); size_t n = 0; for (size_t i = 0; i < r.F.size(); ++i) { const auto& f = r.F[i]; const V g = cross(r.P[size_t(f[1])] - r.P[size_t(f[0])], r.P[size_t(f[2])] - r.P[size_t(f[0])]), w = r.N[size_t(f[0])] + r.N[size_t(f[1])] + r.N[size_t(f[2])]; const V g0 = cross(s.P[size_t(s.F[i][1])] - s.P[size_t(s.F[i][0])], s.P[size_t(s.F[i][2])] - s.P[size_t(s.F[i][0])]); if (dot(g, w) > 0 && len(g) > .55 * len(g0)) r.F[n++] = f; } r.F.resize(n); return r; }
template <class S, class... A> void go(Car& c, bool two, const std::string& name, const S& s, A... a) { if (two) both(c, name, s, a...); else merged(c, name, s, a...); }
V sight(const std::string& view);                // yan, on, arka, ust, alt, ic (from the middle of the cabin outwards): unit vector towards the viewer
P2v drawn(const Car& c, const Net& n, const Item& it, const std::string& view, double step, bool* off = nullptr);      // the points of an item laid on a net
int kindOf(const std::string& part); float regionOf(const std::string& part);

// ---- places (vk_hand_place.cpp)
//   on the skin:      net=tekne bak=yan|on|arka|ust|alt : a b [lift] ...        the point as seen in that view; x < 0: the right side
//   on a drawn sheet: ag=NAME : s t [lift] ...                                  s 0..1 along its stations, t counted in its features (0 first, 1.5 half way between the second and the third)
//                     agx=NAME / agz=NAME : x t ...  the same, but the first number is x (or z) itself
//   in space:         [yon=x/y/z] [ust=x/y/z] : x y z ...
// `don`: turned about the normal (degrees).  iki: once more on the other side;  sol: only on the left half of a part that comes in two
struct Spot { V o, n, up; Chart ch; };
bool spot(Car& c, const Item& it, const std::vector<double>& p, Spot& s);
V onNet(Car& c, const std::string& net, double s, double t, double lift = 0, V* nrm = nullptr);      // ag=NAME places
double rowAt(const Car& c, const std::string& net, double t);
double stationAt(Car& c, const std::string& net, char axis, double want, double t);
std::vector<double> onSheet(Car& c, const Item& it, std::vector<double> p, std::string& net);
bool pairLike(const std::string& part);      // parts that come as NAME_L and NAME_R
void emit(Car& c, const Item& it, const char* def, const Msh& m, double crease, float rg = -1);      // puts a mesh into the item's part (parca=, else def)
void emit(Car& c, const Item& it, const char* def, const Skin& s, int mat, float rg = -1);
const Face* fieldAt(Car& c, const Item& it, const std::vector<double>& p, const std::string& netName, const std::string& view, P2* at = nullptr);
// a line on a net: cizgi=CUT [bas=CUT] [son=CUT] [z=a/b] [x=a/b] or the item's own points; pay moves it sideways
bool runOn(Car& c, const Item& it, P2v& uv, const Net** n);

std::array<double, 5> evenArc(const std::vector<P2>& e); double arcAt(const std::array<double, 5>& g, double x);      // a smooth even curve z(x) through places seen from above
Net& sheetOf(Car& c, const std::string& name);      // a drawn sheet, woven when first asked for
bool surfaces(Car& c);        // nets, foot of the upper body
void pressings(Car& c, bool inside);      // vk_hand_press.cpp: what the press leaves in the outer skin, and in the sheets of the cabin
bool cuts(Car& c);            // lines -> fields -> panels, gaps, welds
void doors(Car& c);           // shells, jambs, hinges
void lamps(Car& c);
void sheets(Car& c);          // the drawn sheets of the cabin, before anything is set on them
void trim(Car& c);
void frameOf(Car& c, const Item& it);         // vk_hand_frame.cpp
struct Floor { double y = .165, bow = 0, bow0 = 1.3, tail = 0, tail0 = -1.8, front = 2, back = -2; double at(double z) const; };      // height of the floor at z: flat, with a rise towards the nose and the tail
Floor floorOf(const Car& c);
void under(Car& c);           // floor, arch liners, diffuser, exhausts
void wheels(Car& c);
void cabin(Car& c);
void bay(Car& c);
void pressed(Car& c, Lamp& l, const Item& it); void squareMirror(Car& c, Lamp& l, const Item& it); void bowlLight(Car& c, Lamp& l, const Item& it);      // vk_hand_optic.cpp
void warmWires(Car& c, const Item& it); void rearWiper(Car& c, const Item& it); void gasStrut(Car& c, const Item& it); void openingFrame(Car& c, const Item& it); void loadDeck(Car& c, const Item& it); void roller(Car& c, const Item& it); void cargoNet(Car& c, const Item& it); void lashing(Car& c, const Item& it);      // vk_hand_wagon.cpp
void deck(Car& c, const Item& it); void heater(Car& c, const Item& it); void handbrake(Car& c, const Item& it); void sillPlate(Car& c, const Item& it);      // vk_hand_deck.cpp
void roofSheet(Car& c); void sunVisor(Car& c, const Item& it); void readingLamp(Car& c, const Item& it, const Spot& s); void coatHook(Car& c, const Item& it, const Spot& s);      // vk_hand_roof.cpp
void doorPocket(Car& c, const Item& it); void slats(Car& c, const Item& it); void openerCup(Car& c, const Item& it, const Spot& s);      // vk_hand_door.cpp
void wingWheel(Car& c, const Item& it); void towerDial(Car& c, const Item& it, const Spot& s, const std::string& what); void turnKnob(Car& c, const Item& it, const Spot& s);      // vk_hand_helm.cpp
bool richPage(Car& c, Msh& m, const Chart& ch, double w, double h, const Item& it);      // vk_hand_page.cpp
void showEngine(Car& c, const Item& it);      // vk_hand_engine.cpp
void oldEngine(Car& c, const Item& it);       // vk_hand_engine_old.cpp
void bootMouth(Car& c, const Item& it);      // vk_hand_boot.cpp
void veeEngine(Car& c, const Item& it);      // vk_hand_engine_vee.cpp
void sixEngine(Car& c, const Item& it);       // vk_hand_engine_six.cpp
void eightEngine(Car& c, const Item& it);     // vk_hand_engine_eight.cpp
void closeBacks(Car& c);
void clearArches(Car& c);    // vk_hand_finish.cpp
void doubled(Car& c, const std::string& part, const std::string& material, int mat, double d);
void budget(Car& c, size_t most);
void finish(Car& c);
}  // namespace vg::hand
