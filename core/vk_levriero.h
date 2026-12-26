// vk_levriero.h - Valtorre Levriero, the car at the top of the range: a long bonnet grand tourer drawn surface by surface
// (vk_net) instead of being solved from proportions. Everything on it is made for this car.
#pragma once
#include "vehgen.h"
#include <string>

namespace vg {
// text: another drawing than the one that comes with the core (tools/yuzeyler/levriero.txt), for work on the design
bool levrieroSpec(Spec& s);
VehicleMesh buildLevriero(const Spec& s, const GenOptions& opt, const std::string* text = nullptr, std::string* err = nullptr);
}  // namespace vg
