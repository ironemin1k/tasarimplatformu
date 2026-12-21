// vk_shape.h - region shaping: one smooth displacement field over the whole car.
//
// Every region slider (nose height, windscreen rake, fender flare, ...) adds a
// smooth, local displacement d(p) to the field. The field moves every point
// of every part - paint, glass, trim, lamps, mirrors, interior - by the same
// rule, so attached parts stay on the body by construction.
//
// Why it cannot break the mesh: the field is applied as p -> p + d(p). When
// the largest stretch of d (its Lipschitz constant L, the largest norm of its
// gradient) stays below 1, this map is one-to-one (if p + d(p) = q + d(q) then
// |p - q| = |d(q) - d(p)| <= L |p - q|, so p = q) and its Jacobian I + grad d
// is never singular. Surfaces that did not touch cannot be pushed into each
// other and no face can fold over. Each slider's stretch at full travel is
// measured on a grid when the body is loaded; when several sliders together
// would exceed kMaxStretch, all of them are scaled down by the same factor.
// Around each tyre the field fades to zero (the tyres are rigid), so arches
// keep their shape and wheels keep their place.
#pragma once
#include <vector>
#include "vk_shape_term.h"

namespace vg {

struct ShapeBody {               // what the field needs to know about a body
    const float* anchors;        // KitAnchor values
    float hubs[4][3];
    float tyreR[2], tyreW[2];
    bool hasBays = false;        // v3+: lamps/grille use conformal fascia bays, never radial sheetmetal balloons
};



class ShapeField {
public:
    // values[i]: slider value in [-1, 1] for region parameter P_REGION_FIRST + i
    void build(const ShapeBody& b, const float* values, const std::vector<float>* measured = nullptr);
    bool empty() const { return active_.empty(); }
    // displacement d and its gradient G (row-major, G[i*3+j] = d d_i / d p_j)
    void eval(const float p[3], float d[3], float G[9]) const;
    // move a point / its normal (normal by the inverse transpose of I + G)
    void apply(float p[3], float n[3]) const;
    void applyDir(const float p[3], float a[3]) const;
    float scale() const { return scale_; }          // < 1 when the sliders were scaled down together
    float stretch() const { return stretch_; }      // combined stretch bound after scaling
    float raw() const { return raw_; }              // combined stretch before scaling
    // the per-slider stretch at full travel (measured on the body)
    static std::vector<float> measure(const ShapeBody& b);
    // largest movement (m) of slider i at full travel, from measure()'s result
    static float travel(const std::vector<float>& measured, int i);
private:
    struct Active { int term; float s; float lo[3], hi[3]; };   // support box over (|x|, y, z)
    std::vector<Active> active_;
    std::vector<ShapeTerm> terms_;
    const ShapeBody* body_ = nullptr;
    ShapeBody bodyCopy_{};
    float scale_ = 1, stretch_ = 0, raw_ = 0;
};

// region of a point of the original body (before any shaping), for picking
int shapeRegionAt(const ShapeBody& b, const float p[3]);

}  // namespace vg
