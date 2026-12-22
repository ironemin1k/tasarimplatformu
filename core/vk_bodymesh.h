// vk_bodymesh.h - one welded, crack-free half body mesh with glass / panel / gap labels.
// C++ port of tools/blender_gen/body_mesh.py (charts and seams) and body_features.py (glass outlines, shut lines,
// door cuts as level sets of smooth fields; face labels from the same fields), on top of vk_bsurf (analytic
// surface) and vk_cdt (constrained Delaunay chart mesher).
//
// Engine coordinates: +X left, +Y up, +Z forward, metres. Only the left half (x >= 0) is built.
#pragma once
#include "vk_bsurf.h"
#include <functional>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace vg::gen {

constexpr double GAP = 0.0045;    // panel gap (m)
constexpr double FRIT = 0.030;    // black ceramic band on the glass edge

enum Label : uint8_t {
    LB_BODY, LB_DOOR_F, LB_DOOR_R, LB_GAP, LB_HOOD, LB_TRUNK,
    LB_GLASS_WS, LB_FRIT_WS, LB_GLASS_BK, LB_FRIT_BK,
    LB_GLASS_SF, LB_FRIT_SF, LB_GLASS_SR, LB_FRIT_SR, LB_GLASS_SQ, LB_FRIT_SQ,
    LB_BED,                            // the open load bed of a pickup: no skin here
    LB_VENT,                           // dark mouth of the side intake, part of the body
    LB_COUNT,
    LB_UPPER = 64                      // flag on a chart label while meshing: above the belt line
};
const char* labelName(int l);              // the Python label strings ("body", "door_f", "glass_ws", ...)
inline bool labelIsGlassOrFrit(int l) { return l >= LB_GLASS_WS && l <= LB_FRIT_SQ; }

struct Stations {                          // body_features.stations
    double z_df = 0, z_dr = 0, y_db = 0;
    std::optional<double> z_B;
};
Stations stations(const Body& b);

// Mesh density. The defaults are the Python ones (the kit's LOD0); `scaled(f)` coarsens every length by f.
struct MeshDensity {
    double h = 0.024, hc = 0.012;          // lattice spacing, constraint / seam spacing
    double hMin = 0.005, hMax = 0.030, theta = 0.11;   // curvature adaptive spacing (body_mesh H_MIN, H_MAX, THETA)
    double rowMax = 0.016;                 // longest step along the car
    double fieldStep = 0.005;              // feature field grid (body_features STEP)
    double scale = 1.0;                    // the factor given to scaled()
    MeshDensity scaled(double f) const;
};

struct HalfMesh {
    std::vector<Vec3> P, N;                // welded vertices, surface normals (unit, outward)
    std::vector<std::array<int, 3>> T;     // outward (CCW seen from outside)
    std::vector<uint8_t> L;                // Label per triangle
    std::vector<uint8_t> upper;            // two-tone bodies: 1 = skin above the belt line (empty otherwise)
    Stations st;
    std::vector<double> gatePhis;          // tailgate side gap on the rear edge (empty without a tailgate)
    int turned = 0;                        // triangles that run against the surface (should be 0)
    double ms = 0;                         // build time
};

// fn(0) ... fn(n - 1) on the shared worker threads; the caller works too
void parallelTasks(int n, const std::function<void(int)>& fn);
HalfMesh buildHalf(const Body& b, const MeshDensity& dens = MeshDensity());

}  // namespace vg::gen
