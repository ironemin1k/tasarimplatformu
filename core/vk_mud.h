// vk_mud.h - mud that stands on the car: thick where the wheels throw it, lumps and splashes further off, none where the air sweeps it away
//
// vk_life.h colours what is dirty; this lays real thickness on it. A film of road dirt has none, a winter field road does: it cakes behind the wheels
// and along the sills, fills the tread, throws drops over doors and bumpers, and its edge casts a shadow of its own.
//
//   layMud(mesh, how)      adds the crust to every part it lies on, as one more submesh of material "Mud": it opens with the doors, turns with the
//                          wheels and folds with the sheet in a crash. Call it after assemble() and before carLife() and carOpenness().
//   washed(mesh)           takes it off again
#pragma once
#include "vehgen.h"
#include <cstdint>

namespace vg {
struct MudOptions {
    float amount = .6f;        // 0 none, .35 after a field road, .7 a wet season, 1 caked
    float wet = .35f;          // 0 dry and pale, 1 fresh and shining
    uint32_t seed = 1;         // another day, other splashes
    int lod = 0;               // as the mesh: how finely it is laid
    size_t most = 260000;      // triangles at LOD0; less at the others
    int threads = 0;
};
size_t layMud(VehicleMesh& m, const MudOptions& how = MudOptions());      // number of triangles laid
void washed(VehicleMesh& m);
}  // namespace vg
