// vk_lampfit.h - mounts a far atölyesi lamp (vk_lamp.h) on a body: internal to the core
//
// The lamp is built once at its own size, then placed by moving its points only along the car's Z axis so
// that its lens face falls onto the body skin. Seen from the front the lamp keeps its exact drawing (round
// projectors stay round) and, because the move is a one-to-one shear, parts that did not cut each other in
// the workshop cannot cut each other on the car. The sheet metal is then cut along the lamp's cut lines.
#pragma once
#include "vk_format.h"
#include "vk_lamp.h"
#include <array>
#include <memory>

namespace vg {

// height field z(x, y) of a stretch of the nose, on a regular grid
struct SkinGrid {
    int gx = 0, gy = 0; float x0 = 0, y0 = 0, hx = 1, hy = 1; std::vector<float> H;
    float skin(float x, float y, float* dx = nullptr, float* dy = nullptr) const;
    static bool box(const BayPatch& bay, float& bx0, float& bx1, float& by0, float& by1);   // largest box inside the bay (front view)
    void build(const BayPatch& bay, float bx0, float bx1, float by0, float by1, int nx, int ny);
    void correct(const Part& sheet, float zMin);     // moves the patch onto the real sheet
    bool measure(const Part& sheet, float bx0, float bx1, float by0, float by1, float step);   // the front-most surface of the sheet, holes filled in
};
// cuts the prism over the loops (car x/y) out of the sheet that faces `face` (+1 front, -1 back)
bool cutSheet(Part& p, const std::vector<std::vector<P2>>& loops, int face, float zMin, std::vector<std::vector<float>>* loopZ, std::string* err);
// outer loop counter-clockwise, holes clockwise, as indices into P
bool triangulateLoops(const std::vector<P2>& P, std::vector<int> outer, std::vector<std::vector<int>> holes, std::vector<std::array<int, 3>>& out);
void splitLongEdges(std::vector<P2>& P, std::vector<std::array<int, 3>>& T, float maxLen);   // inner edges only; adds points

struct LampLayout2 { float size = 0, x = 0, y = 0, slant = 0; float grilleEdge = 0, shrink = 1, snug = 0;     float drop = 0, inwards = 0;      // m lower than it would sit: the way out when the cut meets the bonnet's edge
    const float* box = nullptr;      // centre x and y, width, height (m), tilt (degrees): placed by hand
    float edge = -1;                 // with a box, >= 0: hung this far below the bonnet's edge (m) instead of at the box's height
};   // snug 0..1: tilt with the bonnet's edge and move up to it
   // sliders -1..1, grille outer edge (m)

struct LampMount : SkinGrid {
    bool ok = false;
    std::shared_ptr<const LampBuild> build;
    std::vector<std::vector<P2>> cut, cutInner;      // left side, car x/y: opening in the outer / inner sheet
    std::vector<std::vector<float>> skinZ[2];        // height of the skin at every cut point, [0] left [1] right
    // placement: x' = ox + kx (c x - s y), y' = oy + ky (s x + c y), depth behind the face * kz
    float kx = 1, ky = 1, kz = 1, c = 1, s = 0, ox = 0, oy = 0, dz[2] = {0, 0};
    std::vector<std::array<float, 9>> sheet[2];      // the painted triangles round each opening: the pocket's lip stays under them
    void place(const float q[3], const float n[3], int side, float p[3], float pn[3]) const;   // side 0 left, 1 right
};

// recipe of the car: a template by index, or the car's own lamp
std::shared_ptr<const LampBuild> lampForCar(int choice, const std::vector<uint8_t>& own, int lod, std::string* err = nullptr);
LampMount mountLamp(std::shared_ptr<const LampBuild> lamp, const BayPatch& bay, const LampLayout2& lay);
// cuts both openings into the body panel (rest space) and fills skinZ / dz. False: nothing was changed.
bool cutBodyForLamp(Part& body, LampMount& m, std::string* err = nullptr, const std::vector<int>& paint = {});   // paint: the materials of the outer sheet
// the lamp's parts for one side, in rest space
void lampParts(const LampMount& m, int side, int matBase, std::vector<Part>& out);

// ---- grilles (vk_grille.cpp): designs built at final size, cut into the nose
struct Opening {                 // one opening at final size (vk_openings.h)
    std::vector<P2> c; float r = 0;                  // corners counter-clockwise (m), corner radius (m)
    int pattern = 0, frame = 0, frameMat = 0; float frameW = 0, pitch = 0.03f, bar = 0.005f; bool patBright = false;
    float depth = 0.05f;                             // pocket (m)
    bool dark = false;                               // the sheet around it is trim, not paint
    std::vector<std::array<float, 5>> behind;        // what stands behind it (x0, x1, y0, y1, z): the pocket's floor stays in front
};
struct GrilleMount {
    bool ok = false; int design = 0, lod = 0;
    float halfW = 0, hh = 0, oy = 0;                 // half size and height of the centre (m)
    std::vector<std::vector<P2>> cut, cutInner;
    std::vector<std::vector<float>> rimZ;
    SkinGrid skinGrid; bool exactGrid = false;       // exactGrid: measured on the sheet itself
    std::vector<Opening> open;
};
int grilleCount();
bool grilleHidesLamps(int i);      // the grille spans the whole nose and the headlamps sit behind it
const char* grilleName(int i);
struct Drawing;
std::vector<Material> grilleMaterials(int design, const Drawing* own = nullptr);      // own: the car's drawing, which may hold a grille of its own
GrilleMount mountGrille(int design, const BayPatch& bay, float w, float h, float y, float shrink, int lod, float snug = 0, const Drawing* own = nullptr);   // sliders -1..1
bool cutBodyForGrille(Part& body, GrilleMount& m, std::string* err = nullptr);
void grilleParts(const GrilleMount& m, int matBase, std::vector<Part>& out);

}  // namespace vg
