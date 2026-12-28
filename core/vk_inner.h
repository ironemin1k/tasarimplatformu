// vk_inner.h - what stands behind the bumpers, lamps and grille of a car: beams with their crush boxes, radiator and its frame,
// lamp buckets, looms, rear panel, silencer. An intact car never shows it, so assemble() does not build it; vk_crash asks for
// it the moment something in front of it comes off.
#pragma once
#include "vk_crush.h"

namespace vg {
struct Inner {
    std::vector<Part> parts;             // Crash_Front, Crash_Rear (belong to the shell); empty for cars that bring their own (Crash_Structure)
    std::vector<Material> materials;     // to be appended to the car's; part submeshes count from the car's own material count
    // the dark sheets that only keep an intact car from being see-through; they go when the end is opened
    struct Backing { int part; std::vector<uint32_t> tris; };      // first index of each triangle
    std::vector<Backing> front, rear;
    struct Wall { int nx = 0, ny = 0; float x = 0, y0 = 0, y1 = 0; std::vector<float> z; bool behindSheet = false; } wall;      // the rear panel: how far back it stands, over (-x..x, y0..y1); behindSheet: the body has painted sheet of its own before it
};
Inner buildInner(const VehicleMesh& m, const CarFrame& f, int lod);
void dropTriangles(VehicleMesh& m, const std::vector<Inner::Backing>& b);      // in place: every index keeps its position
void behindWall(VehicleMesh& m, const Inner::Wall& w);      // the lining of the boot may reach further back than the rear panel: it is drawn in to stand before it
}  // namespace vg
