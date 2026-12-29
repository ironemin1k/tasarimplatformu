// vk_inner.h - what stands behind the bumpers, lamps and grille of a car: foam, beams with their crush cans, rails, carrier,
// condenser and radiator, horns, washer bottle, looms, lamp pockets, rear panel, silencer (their makers: vk_under.h). An intact
// car never shows it, so assemble() does not build it; vk_wreck asks for it the moment something in front of it comes off.
#pragma once
#include "vk_crush.h"
#include <array>

namespace vg {
struct Inner {
    std::vector<Part> parts;             // Crash_Front, Crash_Rear: what bends like sheet; Crash_Front_Hard, Crash_Rear_Hard: what keeps its shape (binds); Crash_Front_Pack. All belong to the shell
    std::vector<Material> materials;     // to be appended to the car's; part submeshes count from the car's own material count
    // how the things in a _Hard part move: carried along whole (hold 1), or their middle line breaks into straight lengths (hold 2). Entries with hold 0 name brittle things among the sheet
    struct Bind { int part = 0; uint32_t v0 = 0, v1 = 0; int hold = 1; std::vector<std::array<float, 3>> line; float soft = .02f, frail = 0, mid[3] = {0, 0, 0}, half = 0; bool snaps = false, pack = false; };      // vertices v0 .. v1 - 1; soft: how far the line may stray; frail: 0 .. 1; mid, half: where it is and how large
    std::vector<Bind> binds; float packZ = 0;      // Crash_Front_Pack: the cores of the coolers, one behind the other; they and what is marked `pack` keep their distance to the face at z = packZ
    // the dark sheets that only keep an intact car from being see-through; they go when the end is opened
    struct Backing { int part; std::vector<uint32_t> tris; };      // first index of each triangle
    std::vector<Backing> front, rear;
    struct Wall { int nx = 0, ny = 0; float x = 0, y0 = 0, y1 = 0; std::vector<float> z; bool behindSheet = false; } wall;      // the rear panel: how far back it stands, over (-x..x, y0..y1); behindSheet: the body has painted sheet of its own before it
};
Inner buildInner(const VehicleMesh& m, const CarFrame& f, int lod, bool detailUV = false);
void dropTriangles(VehicleMesh& m, const std::vector<Inner::Backing>& b);      // in place: every index keeps its position
void behindWall(VehicleMesh& m, const Inner::Wall& w);      // the lining of the boot may reach further back than the rear panel: it is drawn in to stand before it
}  // namespace vg
