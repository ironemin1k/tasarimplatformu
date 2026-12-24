// vk_sculpt.h - presses recesses, ridges and grooves into a finished sheet: internal to the core
//
// Every shape is an outline drawn in the front view (x, y), or for the flanks in the side view (z, y). The sheet is moved
// straight inwards in that view by a depth that depends on the two coordinates alone, so outer skin, folded edges and inner skin move as one, nothing can fold over or cut through, and whatever is
// placed on the skin afterwards (openings, lamps) finds the pressed surface. The mesh is refined near the outline and split
// exactly along the rounded edges of the pressing, which keeps them clean at any detail level.
#pragma once
#include "vk_format.h"
#include <array>
#include <vector>

namespace vg {

struct Pressing {
    std::vector<std::array<float, 2>> line;   // closed outline, corners already rounded; front view: |x|, y; side view: z, y
    float depth = 0.012f;                     // inwards (m); negative: stands out
    float wall = 0.010f;                      // width of the wall between edge and floor
    float edge = 0.0025f;                     // half width of the rounding at the wall's outer end
    float base = 0;                           // the same at its foot; 0: like the edge
    std::vector<std::array<float, 4>> fade;   // run-outs: direction in the view, start and length
    std::vector<std::array<float, 5>> calm;   // round a wheel: centre in the view, radius, run-out, the share of the depth left inside
    int mat = -1;                             // painted sheet inside the wall takes this material (see pressPaint)
};
// lod: density along the outline. side > 0: the flanks, both at once; only what lies further out than `side` (m) moves.
void press(Part& sheet, const std::vector<Pressing>& P, int lod, float side = 0, float archEnd = 0);
// gives the floors their material; `paint`, `paint2`: what it may replace. After the openings are cut: cutting makes new triangles.
void pressPaint(Part& sheet, const std::vector<Pressing>& P, int paint, int paint2);
std::vector<std::array<float, 2>> roundCorners(const std::vector<std::array<float, 2>>& c, float r);      // may turn inwards too

}  // namespace vg
