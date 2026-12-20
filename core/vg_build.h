// vg_build.h - internal mesh building blocks for vehgen
//  * PartBuilder: triangles per material, mirroring, welding
//  * Grid: a parametric surface sampled on a (u,v) lattice
//  * Region emission: the surface is clipped by implicit shapes (f >= t),
//    offset along its normal, and boundary walls are extruded. This single
//    mechanism produces windows, panel gaps, light pockets, grilles, spokes.
#pragma once
#include "vehgen.h"
#include "vg_math.h"
#include <functional>
#include <vector>
#include <string>

namespace vg {

// Internal frame: x forward, y to the RIGHT side (>=0 for the half we build),
// z up. Converted to glTF axes when the part is finalized.

enum Mirror { MIR_NONE, MIR_SAME, MIR_SPLIT };

struct BV { V3 p, n; float u = 0, v = 0; };

struct PartBuilder {
    std::string name;
    int kind = PK_STATIC;
    Mirror mirror = MIR_NONE;
    V3 pivot, axis{0, 0, 1};
    float openAngle = 0;
    std::vector<BV> tris[M_COUNT];   // 3 vertices per triangle, unwelded
    void tri(int mat, const BV& a, const BV& b, const BV& c);
};

struct Builder {
    std::vector<PartBuilder> parts;
    int part(const std::string& name, int kind = PK_STATIC, Mirror m = MIR_SAME);
    int find(const std::string& name) const;
    void tri(int part, int mat, const BV& a, const BV& b, const BV& c) { parts[part].tris[mat].push_back(a), parts[part].tris[mat].push_back(b), parts[part].tris[mat].push_back(c); }
    // finalize: mirror, convert axes, orient, weld, split into Part list
    void finalize(std::vector<Part>& out, float weldEps = 1e-5f) const;
};

// ------------------------------------------------------------------ grid surface
constexpr int NA = 10;  // generic per-vertex attributes for shape functions
struct SV {
    V3 p, n;
    float a[NA] = {0};
};
enum Attr { A_S = 0, A_Q, A_ZBELT, A_ZRE, A_CAB, A_U, A_V, A_SEG, A_W, A_X0 };

struct Grid {
    int nu = 0, nv = 0;
    bool wrapU = false, wrapV = false;
    std::vector<SV> v;
    void resize(int u, int vv) { nu = u; nv = vv; v.assign(size_t(u) * vv, SV()); }
    SV& at(int i, int j) { return v[size_t(i) * nv + j]; }
    const SV& at(int i, int j) const { return v[size_t(i) * nv + j]; }
    void computeNormals(bool fixSeamV0 = false, bool fixSeamV1 = false);
};

using ShapeFn = std::function<float(const SV&)>;

// A shape is evaluated once on all grid vertices, then linearly interpolated.
struct ShapeSet {
    const Grid* grid = nullptr;
    std::vector<std::vector<float>> val;
    int add(const ShapeFn& f);   // returns shape id
};

struct Clip {
    int shape;          // shape id
    float sign = 1;     // +1 keep f >= thr, -1 keep f <= thr
    float thr = 0;
    float wallDepth = 0;   // >0: extrude boundary inward (along -n) by this much
    int wallMat = -1;      // -1 -> region material
    float wallOffset = 0;  // extra start offset of wall
};

struct Region {
    std::vector<Clip> clips;
    int part = 0, mat = 0;
    float offset = 0;      // along surface normal
    bool flip = false;     // inner skin
    float uvScale = 1;
    bool smoothWalls = true;
};

void emitRegion(Builder& B, const Grid& g, const ShapeSet& S, const Region& R);

// ------------------------------------------------------------------ primitives
// Lathe: profile (r, x) points revolved around +x axis (x = axial), segs around.
struct LatheOpts { int segs = 48; float a0 = 0, a1 = 2 * PI; bool smooth = true; float creaseDeg = 40; };
void lathe(Builder& B, int part, int mat, const std::vector<V2>& prof, const V3& center, const V3& axis,
           const LatheOpts& o = LatheOpts());
// Superellipsoid-ish rounded box from centre, half extents, roundness
void roundBox(Builder& B, int part, int mat, const V3& c, const V3& h, float r, int seg,
              const V3& ax = V3(1, 0, 0), const V3& ay = V3(0, 1, 0), const V3& az = V3(0, 0, 1));
// Tube along a polyline with circular section
void tube(Builder& B, int part, int mat, const std::vector<V3>& path, float radius, int segs, bool caps);
// Generic grid emitter (no clipping) with auto normals
void emitGrid(Builder& B, int part, int mat, const Grid& g, float offset = 0, bool flip = false);

void smoothNormals(std::vector<BV>& tris, float creaseDeg);

} // namespace vg
