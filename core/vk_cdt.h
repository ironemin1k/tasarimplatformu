// vk_cdt.h - 2D constrained Delaunay triangulation and the chart mesher (C++ port of
// tools/blender_gen/chart_mesher.py).
//
//   * cdt(): incremental Delaunay (Bowyer-Watson, BRIO + Hilbert order, walking point location) with
//     exact predicates (floating-point filter + expansion arithmetic fallback), then constraint segments
//     inserted by strip re-triangulation (both sides re-triangulated constrained-Delaunay). Segments that
//     run exactly through vertices are split there, crossing segments are split at a new vertex. Points
//     closer than eps are merged. The output covers the convex hull of the input with CCW triangles.
//   * Chart: one 2D domain (boundary loop + feature lines as constraints, a lattice or caller points kept
//     away from the constraints) meshed with cdt(), triangles outside the boundary dropped, mapped to 3D.
//     Points that carry an exact 3D position (seam samples shared with another chart) keep it bit for bit.
//
// No global mutable state: everything may run concurrently from several threads.
#pragma once
#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

namespace vg { namespace gen {

#ifndef VG_GEN_V2_V3D_DEFINED
#define VG_GEN_V2_V3D_DEFINED
struct V2 { double x, y; };
struct V3d { double x, y, z; };
#endif

// ---- exact predicates (the sign is exact; the magnitude is an approximation) ----
// > 0 if a, b, c are in counterclockwise order, < 0 clockwise, 0 collinear.
double orient2d(V2 a, V2 b, V2 c);
// > 0 if d lies inside the circle through a, b, c (a, b, c counterclockwise), < 0 outside, 0 on it.
double incircle(V2 a, V2 b, V2 c, V2 d);

// ---- 1) plain CDT ----
struct CdtResult {
    std::vector<V2> verts;                  // input points (merged within eps; input order of first occurrence), then intersection points
    std::vector<std::array<int, 3>> tris;   // CCW triangles covering the convex hull
    std::vector<int> origOf;                // per output vertex: smallest input index merged into it, or -1 for an intersection point
    std::vector<int> outOf;                 // per input point: output vertex it ended up in
    std::vector<std::array<int, 2>> cedges; // constrained edges after splitting (output vertex ids), each once
    int failedSegments = 0;                 // constraint pieces that could not be inserted (should stay 0)
};
// points: input points; edges: constraint segments as index pairs into points (out of range / degenerate pairs
// are ignored). If all points are collinear no triangles are produced.
CdtResult cdt(const std::vector<V2>& points, const std::vector<std::array<int, 2>>& edges, double eps = 1e-7);

// ---- helpers shared with the body mesher ----
// Resample a polyline at spacing <= h (chart_mesher.resample_polyline): every original vertex is kept,
// each segment is cut into ceil(L/h - 1e-9) equal pieces. closed: the closing segment is resampled too
// (the first point is not repeated at the end).
std::vector<V2> resamplePolyline(const std::vector<V2>& pts, double h, bool closed = false);
// Point in polygon, even-odd rule, the same arithmetic as chart_mesher.pip (points on the boundary may
// go either way, exactly as in the Python version).
bool pip(V2 p, const std::vector<V2>& poly);
// The same test, accelerated for many queries against one polygon (edges bucketed in horizontal slabs).
class PipIndex {
public:
    PipIndex() = default;
    explicit PipIndex(const std::vector<V2>& poly);
    bool inside(V2 p) const;
private:
    std::vector<double> x1_, y1_, x2_, y2_;
    std::vector<int> start_, items_;
    double y0_ = 0.0, y1max_ = -1.0, inv_ = 0.0;
    int ns_ = 0;
};

// ---- 2) chart mesher (port of chart_mesher.Chart) ----
struct Chart {
    // all callbacks are batch: they receive N uv points and fill N outputs
    std::function<void(const V2* uv, size_t n, V3d* out)> mapFn;               // required
    std::function<void(const V2* uv, size_t n, V3d* out)> normalFn;            // optional (either sign)
    std::function<void(const V2* uvCentroid, size_t n, int* labels)> labelFn;  // optional, default label 0
    std::function<void(std::vector<V2>& pts, std::vector<double>& spacing)> pointsFn; // optional; else staggered lattice
    std::function<V2(V2)> warpFwd, warpBack;                                   // optional pair: the plane the triangles are made in
    double h = 0.024, hc = 0.012;
    // CDT tolerance (Blender's delaunay_2d_cdt epsilon): points closer than eps are merged and a point closer
    // than eps to a constraint segment splits it. Constraint lines that run within ~eps of each other then share
    // their edges instead of leaving slivers between them.
    double eps = 1e-7;

    void setBoundary(std::vector<V2> pts, std::vector<std::optional<V3d>> exact = {});
    // exact empty: no exact positions (and the line is resampled at hc if resample is set)
    void addLine(std::vector<V2> pts, bool closed, std::vector<std::optional<V3d>> exact = {}, bool resample = true);
    void addRegion(int label, std::vector<V2> poly);    // priority order, first wins
    void addExtraPoint(V2 p);
    void build(int staggerAxis = 0);

    // outputs
    std::vector<V2> uv; std::vector<V3d> P, N; std::vector<std::array<int, 3>> tris; std::vector<int> labels;
    int failedSegments = 0;                             // from the CDT (should stay 0)

    // inputs as stored (read-only use)
    struct Line { std::vector<V2> pts; bool closed; std::vector<std::optional<V3d>> exact; };
    std::vector<V2> boundary;
    std::vector<std::optional<V3d>> boundaryExact;
    std::vector<Line> lines;
    std::vector<std::pair<int, std::vector<V2>>> regions;
    std::vector<V2> extraPts;
};

}} // namespace vg::gen
