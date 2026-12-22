// vk_trim.h - the small parts bolted to the finished skin: window mouldings, wipers, fuel door, emblems and lettering,
// roof strips and the aerial. Every piece is laid on the car's own surface and belongs to the panel it sits on, so it opens
// and breaks off with that panel.
#pragma once
#include "vehgen.h"
#include "vk_bsurf.h"
#include "vk_bodymesh.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace vg::gen {

// Pairs of (name of the panel, geometry to add to it). windowTrim: 0 black, 1 bright, 2 none.
std::vector<std::pair<std::string, Part>> buildTrim(const Body& b, const HalfMesh& hm, int windowTrim, const std::function<int(const char*)>& mat, double lodScale);

// Adds src to dst; the submeshes stay one per material, in order.
void appendPart(Part& dst, const Part& src);

}  // namespace vg::gen
