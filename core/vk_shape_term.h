// vk_shape_term.h - building blocks of the region field (internal to vk_shape.cpp)
#pragma once
#include <algorithm>
namespace vg {
// ------------------------------------------------------------------ windows
constexpr float INF = 1e9f;
// 0 below a0, smooth rise to 1 at a1, 1 until b1, smooth fall to 0 at b0
struct Win {
    float a0 = -INF, a1 = -INF, b1 = INF, b0 = INF;
    static float ss(float t, float* dt) {
        if (t <= 0) { *dt = 0; return 0; }
        if (t >= 1) { *dt = 0; return 1; }
        *dt = 6 * t * (1 - t);
        return t * t * (3 - 2 * t);
    }
    float eval(float u, float* du) const {
        float w = 1, d = 0;
        if (a1 > -INF * 0.5f) {
            float dt; float s = ss((u - a0) / (a1 - a0), &dt);
            d = dt / (a1 - a0); w = s;
        }
        if (b1 < INF * 0.5f) {
            float dt; float s = ss((u - b1) / (b0 - b1), &dt);
            float f = 1 - s, df = -dt / (b0 - b1);
            d = d * f + w * df; w *= f;
        }
        *du = d;
        return w;
    }
};
// every ramp is at least kMinRamp wide (landmarks of some bodies sit close together; a
// short ramp would make a steep field and force every slider down)
constexpr float kMinRamp = 0.10f;
inline Win rise(float a0, float a1) { Win w; w.a0 = std::min(a0, a1 - kMinRamp); w.a1 = a1; return w; }
inline Win fall(float b1, float b0) { Win w; w.b1 = b1; w.b0 = std::max(b0, b1 + kMinRamp); return w; }
inline Win band(float a0, float a1, float b1, float b0) {
    Win w = rise(a0, a1); Win f = fall(b1, b0);
    if (f.b1 < w.a1) { float m = 0.5f * (f.b1 + w.a1); w.a1 = f.b1 = m; w.a0 = std::min(w.a0, m - kMinRamp); f.b0 = std::max(f.b0, m + kMinRamp); }
    w.b1 = f.b1; w.b0 = f.b0; return w;
}

// ------------------------------------------------------------------ terms
enum Kind { K_MOVE, K_SCALEX, K_OUTX, K_SHEAR, K_SCALEC };
enum Shape { S_BOX, S_RADIAL_YZ, S_RADIAL_3D };

struct ShapeTerm {
    int param;
    Kind kind; int axis;      // displacement axis (K_MOVE, K_SHEAR)
    float amp;                // metres (or fraction for K_SCALEC)
    Shape shape;
    Win wx, wy, wz;           // S_BOX: windows over |x|, y, z
    float c[3]; float r0, r1; // radial: centre (x mirrored), plateau radius, zero radius
    float y0, ys;             // K_SHEAR: displacement grows with (y - y0) / ys
    float hw;                 // K_SCALEX: x / hw
};

}  // namespace vg
