// vk_drawing.h - a car drawn by hand in a page of text: its own body lines, grille, bumpers, lamps and the parts bolted
// to it, instead of one entry from each table. A drawing travels with the recipe (Spec::drawing); whatever it does not
// say still comes from the recipe's numbers. The words of the text are listed in vk_drawing.cpp.
#pragma once
#include "vehgen.h"
#include "vk_bsurf.h"
#include "vk_cabin_mesh.h"
#include <memory>
#include <string>
#include <vector>

namespace vg {
using Curve2 = std::vector<std::array<double, 2>>;
using Point2 = std::array<float, 2>;

// ---- the lines of a body (vk_form.cpp). Lengthwise measures run from the front axle to the rear in metres (the nose is
// negative), heights from the ground.
struct Form {
    const char* name; gen::BodyStyle style;
    double L, W, H, WB, FOH;
    double rf, rr, wf, wr, rimf = 0.70, rimr = 0.70;      // tyre radii and widths, rim radius as a share of the tyre's
    double gap = 0.030, sill = 0.14, chin = 0.17, tailBot = 0.26;
    Curve2 shoulder;                                      // height of the shoulder line
    Curve2 valley = {{-3, 0}, {1, 0}, {6, 0}};            // the middle of bonnet and deck lies this much below it
    Curve2 plan;                                          // half width without flares, relative to the widest
    double cowl, hdr, rhdr, blb;                          // foot and head of windscreen and rear screen
    double wsBow = 0.012, bkBow = 0.010, roofArc = 0.030, peak = 0.10, kHdr = 0.11, kRhdr = 0.20, kRail = 0.060, rail = 0.030;
    double tumble = 24, roofCrown = 0.040, wallCurv = 0.7, cowlInset = 0.12, deckInset = 0.10, taperF = 0.05, taperR = 0.05, wsWrap = 0.10, bkWrap = 0.07;
    Curve2 nose = {{0, 0.06}, {0.3, 0}, {1, 0.12}};       // stand-back of the front face over its height
    double noseTop = 0.05, noseChin = 0.05, noseFace = 0.60, noseBow = 0.10, prow = 0.0, prowW = 0.8, noseEdge = 0.85;
    Curve2 tail = {{0, 0.05}, {0.4, 0}, {1, 0.05}};
    double tailTop = 0.05, tailChin = 0.05, tailFace = 0.74, tailBow = 0.07;
    double hoodCrown = 0.035, deckCrown = 0.024, bulge = 0.022, undercut = 0.055, shoulderR = 0.040, waist = 0.012;
    double flareF = 0.025, flareR = 0.035, archWf = 0.20, archWr = 0.24, trap = 0, lip = 0.004, blister = 0.18;
    double line = 0.4, swage = 0.3, crease = 0.15, cPillar = 0.16, dloLean = 0.3, ledge = 0.014;
    double trackF = -1, trackR = -1;                      // published track of the real cars the form is drawn after (m); -1: the style's tuck
    double tailShelf = -1, tailCove = -1;                 // the tail's lamp band set in under the deck's lip, its middle deeper still (m); -1: as the style has it
    double hoodRun = 0;                                   // how much of the bonnet's pair of lines is left at the edge of the nose (0: they die out before it)
    bool cladding = false, blind = false;                 // blind: a panel van, sheet instead of glass behind the front doors
};

// ---- grilles (vk_grille.cpp)
struct GrilleOutline {           // corners counter-clockwise, -1..1 of the design box; r = corner radius (share of the height)
    std::vector<Point2> c; float r;
};
struct GrilleDesign {
    const char* name;
    float w, h, y;               // share of the bay's width and height; place in the free height (0 bottom .. 1 top)
    std::vector<GrilleOutline> o;
    int pattern; int frame; float frameW;   // m
    float pitch, bar;            // m
    bool patBright;
    float depth;                 // pocket (m)
    bool metres = false;         // w: half width, h: height, y: height of the centre over the ground
};

// ---- bumpers (vk_fascia.cpp)
struct FasciaHole {
    int zone; std::vector<Point2> c;             // x: share of the usable half width, y: 0 lower edge .. 1 top of the zone (metres in the zones that say so)
    float r;                                 // corner radius as a share of the hole's height
    int pattern, frame, mat; float frameW, pitch, bar; bool bright; float depth;
};
struct FasciaStrip { float y, h, t; int mat; float phi; };      // height (share of the cover), size, thickness, where it ends (0 = the arch)
// a pressing of the cover itself, laid out like the holes; depths and radii in metres, depth < 0 stands out
struct FasciaRelief {
    int zone; std::vector<Point2> c; float r, depth, wall;
    int run = 0; float from = 0, len = 0;    // fades in along: 1 outwards, 2 inwards, 3 upwards, 4 downwards; start (share), length (m)
    int mat = -1;
    float end = 0;                           // > 0: runs out sideways before this share of the width
};
struct FasciaDesign {
    const char* name; int band;
    std::vector<FasciaHole> holes;
    int lip;
    float darkY, darkX;                      // trim area: height (share of the zone), half width (share; >= 1: all round)
    std::vector<FasciaStrip> strips;
    std::vector<FasciaRelief> relief;
    float bevel = 0.018f, bevelDepth = 0.010f;      // sheet pressed in around every opening
    float plateY = 0;                        // height of the number plate's middle (m), 0: where there is room
    float seam = 0;                          // height of the cover's upper edge (m), 0: from lamps and grille
};

// ---- tail lamps (vk_taillamp.cpp)
// Coordinates of outlines and elements: x 0 inner .. 1 outer end, y 0 .. 1 of the lamp's height; radii and widths in metres.
struct TailElement { int kind; std::vector<gen::cab::P2> p; double w, w2; int mat; bool closed = false; };
struct TailUnit { std::vector<gen::cab::P3> o; int lens, tray; std::vector<TailElement> el; bool round = false; };      // round: a circle, centre o[0], radius o[0].r in heights
struct TailDesign {
    const char* name; double in, wrap, h, at;      // inner end as a share of the half width, reach round the corner 0..1, height (m), position 0..1
    std::vector<TailUnit> u; bool across = false;  // across: a strip joins both lamps
    bool tall = false;                             // stands upright beside a tailgate
    double roundW = 0;                             // round units: width of the set in heights (0: 1 for one unit, 2.02 for more)
    std::string label;                             // generated lamps: their name
    double y = 0;                                  // > 0: height of the lamp's middle over the ground (m)
    int trim = 0, lensLook = 0;                    // finish (tailLampTrimName / tailLampLensName), 0 the lamp's own
};

// ---- parts bolted on (vk_extras.cpp)
struct DrawnExtra {
    enum Kind { Pod, Bezel, Trace, Patch, Louvres, Scoop, Wing, Flaps, Guard, Exhaust, Fin, Canard, Strakes, Skirt, Load, Snorkel, Hooks };
    int kind = Pod; std::vector<float> v; std::vector<std::string> words; std::vector<Point2> p;
    bool has(const char* w) const { for (auto& q : words) if (q == w) return true; return false; }
};

struct Drawing {
    std::string text;                              // as it was read
    uint64_t mark = 0;                             // of the text: part of every cache key
    bool hasForm = false, hasGrille = false, hasFront = false, hasRear = false, hasTail = false, hasLampBox = false, hasLampBay = false, hasGrilleBay = false;
    Form form{};
    GrilleDesign grille{};
    FasciaDesign front{}, rear{};
    TailDesign tail{};
    float lampBox[5] = {};                         // centre x and y, width, height in the front view (m), tilt (degrees, outer end up)
    float lampEdge = -1;                           // >= 0: the lamp hangs from the bonnet's edge, this far below it (m)
    float lampBay[4] = {};                         // stretch of the face the lamp may lie on: along 0 middle .. 1 corner, up 0 .. 1
    float grilleBay[3] = {};                       // half width (0..1), from, to
    std::vector<uint8_t> lamp;                     // built-in pages: the lamp drawn on them (.vfar bytes)
    std::vector<DrawnExtra> extras;
    std::string badge, letters;                    // the maker's mark on nose and tail (vk_trim.cpp) and the name under it; empty: Valtorre's own
    int aerial = 0;                                // 0 by style, 1 rod on the wing, 2 none
    int tyre = 0;                                  // look of its wall, for the renderer: 0 plain, 1 white band, 2 white letters, 3 coloured line, 4 coarse blocks
};
// Reads a drawing over `out` (numbers of the recipe the text names are set, the rest stays). False: `err` holds the line that is wrong.
bool readDrawing(const std::string& text, Spec& out, std::string* err = nullptr);
const Drawing* drawn(const Spec& s);              // the car's own drawing, else that of its page (vk_pages); null: all from the numbers
uint64_t drawnMark(const Spec& s);

}  // namespace vg
