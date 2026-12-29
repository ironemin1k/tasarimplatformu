// vk_bodyaux.h - cabin, underbody, module bays, sockets and wheel hubs of a runtime generated body.
//
// C++ port (no Blender) of tools/blender_gen/interior_builder.py (the whole cabin) and of the underbody / bay /
// socket parts of tools/blender_gen/body_builder.py (arch_outline, build_liners, tray_y, build_undertray,
// build_engine_bay, front_point, rear_point, compute_bays with make_patch_from_fn + conform_patch, the sockets
// and hubs of build_vehicle_archetype). Every dimension rule is the Python one. bmesh operators are replaced:
//   * rbox (cube + bevel)       -> rounded box with circular edges of radius r (segs segments per 90 degrees)
//   * recalc_face_normals       -> the same island / farthest-loop rule as Blender's bmesh operator
//   * SOLIDIFY (simple, offset -1) -> copy moved by -thickness along the angle weighted vertex normals,
//                                   flipped (material offset applied to it), boundary rim quads
//   * delaunay_2d_cdt (inside)  -> vg::gen::cdt + centroid inside the outline
//
// Engine coordinates: +X left, +Y up, +Z forward, metres. Triangles CCW seen from the side the normals face.
#pragma once
#include "vehgen.h"
#include "vk_format.h"
#include "vk_bsurf.h"
#include "vk_bodymesh.h"
#include <functional>
#include <utility>
#include <vector>

namespace vg::gen {

// Inboard extent of the front tyre swept through +/-30 degrees, plus 18 mm
// for the liner, tyre shoulder and track adjustment. All dimensions in metres.
inline double steerReach(const Design& d) {
    return 0.5 * d.rf + 0.866025403784 * (0.5 * d.twf) + 0.018;
}

// material name (as in tools/blender_gen/materials.py: "Carpet", "Dash_Soft", "Screen_UI", "Leather_Main",
// "Leather_Secondary", "Headliner_Alcantara", "Wheelhouse_Liner", "Undertray", "Plastic_Black_Satin") -> index
using MatLookup = std::function<int(const char* materialName)>;

struct AuxResult {
    std::vector<Part> moves;         // steering wheel, needles, pedals: parts with a pivot and an axis
    std::vector<Screen> screens;     // lit displays
    Part interior;                   // all cabin pieces, submeshes sorted by material, smooth normals (crease split)
    Part underbody;                  // liners (4), undertray, engine bay / trunk tubs
    BayPatch wideGrille;
    BayPatch bays[BAY_COUNT];        // compute_bays result (hostKind = PK_* values from vehgen.h)
    std::vector<Socket> sockets;     // SKT_COM, SKT_Camera_Driver, SKT_Camera_Hood, SKT_Light_Headlamp_L/R,
                                     // SKT_Light_Taillamp_L/R, SKT_Exhaust_0_L_Out / R_Out
    float hubs[4][3];                // FL FR RL RR (engine coords)
    struct Cabin { double x_drv, y_cf, z_hp_f, y_eye = 0, y_floor = 0; } cabin;   // the build_interior 'ii' values the sockets use
};

// lodScale: 1 = full detail (the Python), up to ~3.4; coarsens the segment counts of round shapes roughly
// proportionally. Thread safe (Body is only read).
AuxResult buildAux(const Body& b, const HalfMesh& hm, const MatLookup& mat, double lodScale = 1.0);

// ---- pieces, exposed for tests (double precision, before any rounding) ----
struct V3a { double x, y, z; };
V3a auxFrontPoint(const Body& b, double s, double vf);        // body_builder.front_point
V3a auxRearPoint(const Body& b, double s, double vf);         // body_builder.rear_point
double auxTrayY(const Body& b, double z);                     // body_builder.tray_y
// make_patch_from_fn positions of bay `bay` (before conform_patch, before rounding), node [iv][iu]
void auxRawBayGrid(const Body& b, const Stations& st, int bay, double pos[5][5][3]);
// body_builder.arch_outline (z, y) pairs and the closed undertray outline (x, z) given to the CDT
std::vector<std::pair<double, double>> auxArchOutline(const Body& b, int axle, int n = 40);
std::vector<std::pair<double, double>> auxUndertrayOutline(const Body& b, double lodScale = 1.0);

}  // namespace vg::gen
