// vk_engine.h - what is found under the bonnet and in the boot once a panel opens or comes off: engine, ancillaries,
// strut towers, inner wings, bulkhead, and the trim of a hatchback's load space. Computed from the car's own surface.
// Engine coordinates: +X left, +Y up, +Z forward, metres.
#pragma once
#include "vehgen.h"
#include "vk_bsurf.h"
#include "vk_bodymesh.h"
#include "vk_panels.h"
#include "vk_cabin_mesh.h"
#include <functional>
#include <vector>

namespace vg::gen {

void addEngineMaterials(std::vector<Material>& mats);

// The box under an opening (bonnet or boot): half width, height range, length, and where the lamps begin.
struct TubDims { bool ok = false; double xw = 0, ytop = 0, ybot = 0, za = 0, zb = 0, lx = 0, lz = 0;
    double zcap = 1e9, ysill = 1e9, back = 0; };      // rear engine: covered ahead of zcap (under the rear shelf), open to the tail above ysill
                                                 // back: how far the foot of the rear wall stands ahead of its top, clear of the pockets in the rear bumper
TubDims auxEngineTub(const Body& b, const HalfMesh& hm);      // vk_bodyaux
TubDims auxBootTub(const Body& b, const HalfMesh& hm);

// lodScale: 1 full detail .. 3.4. All inputs must outlive the call only.
// Which engine stands in the bay of a style (P_STYLE order, 0 = unknown) for a choice of P_ENGINE: 0 inline 4, 1 inline 6, 2 V6, 3 V8, 4 V12, 5 flat 6.
int engineOf(int style, int choice);
int engineOfDesign(int design);      // the P_ENGINE choice that goes with a design (vk_drive's table), 0 if it has none

Part buildEngine(const Body& b, const HalfMesh& hm, const EndGuide& rear, const PanelSeams& s, const std::function<int(const char*)>& mat, double lodScale);

// The same engines for a bay that belongs to no design: whoever draws the car says how much room there is and what stands in it.
struct BayPlan {
    double xw = .6, ybot = .4, ytop = .8, za = .8, zb = 1.9;      // half width, floor, upper edge of the walls, both end walls
    bool rear = false, across = false, turbo = false;            // behind the seats; crankshaft across the car
    int layout = 0;                                              // 0 inline 4, 1 inline 6, 2 V6, 3 V8, 4 V12, 5 flat 6, 6 inline 3, 7 inline 5, 8 V10, 9 flat 4, -1 electric
    int look = 1;                                                // 0 classic, 1 covered, 2 sporty, 3 working car
    int cover = -1; const char* word = "VALTORRE";              // material of the covers, the name on them
    double towerZ = 0, tower = 0;                                // strut towers stand this far into the bay at towerZ, .15 to both sides
    double most = 1e9; std::function<double(double, double)> top;      // nothing above `most`; the skin over a place (x, z)
};
void fillBay(const BayPlan& p, const std::function<int(const char*)>& mat, double lodScale, std::vector<cab::Msh>& out);

}  // namespace vg::gen
