// vk_wheel.h - rim designs built at run time: pressed steel, wire, classic, mesh, turbine, forged and off-road wheels
#pragma once
#include "vk_format.h"

namespace vg {

int rimCount();
const char* rimName(int i);
std::vector<Material> rimMaterials(int i);
// The rim in the kit's standard size (radius 0.260 m, from x0 outside to x1 inside); assembly fits it to tyre and brake.
constexpr float RIM_R = 0.2600f, RIM_X0 = -0.1165f, RIM_X1 = 0.1125f;
const Part& buildRim(int i, int lod);      // built once and kept

}  // namespace vg
