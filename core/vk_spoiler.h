// vk_spoiler.h - rear spoilers made to measure: lip, bridge wing, racing wing on swan necks, roof spoiler. Drawn in
// metres on the car's own deck or roof, so chord, thickness and height are right on every car and the feet grow out of the sheet.
// Engine coordinates: +X left, +Y up, +Z forward, metres.
#pragma once
#include "vehgen.h"
#include "vk_format.h"

namespace vg::gen {

enum SpoilerKind { SP_NONE, SP_LIP, SP_BRIDGE, SP_RACING, SP_ROOF };   // order of the kit's spoiler modules
struct SpoilerMats { int paint = 0, carbon = 0, black = 0; };
// lodScale: 1 full detail .. 3.4
Part buildSpoiler(int kind, const BayPatch& bay, const SpoilerMats& m, double lodScale);

}  // namespace vg::gen
