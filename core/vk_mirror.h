// vk_mirror.h - door mirrors made to measure: a shaped shell with a recessed glass on an arm that stands on the door
#pragma once
#include "vk_format.h"

namespace vg {

int mirrorCount();
const char* mirrorName(int i);
std::vector<Material> mirrorMaterials();
struct MirrorMats { int paint = 0, black = 0, base = 0; };      // base: first of mirrorMaterials()
Part buildMirror(int kind, const BayPatch& door, const MirrorMats& mats, double coarse);      // the left one

}  // namespace vg
