// vk_chassis.h - what stands between the body and the wheels: arms, struts, springs and dampers, tie rods, drive shafts, beam axles. Fitted to the
// car at hand: the makers feel for the liner's wall and roof and for the room beside the tyre. Every piece is a part of its own with a Link that
// tells how it follows its wheel, so it works while the car drives (vk_motion).
#pragma once
#include "vehgen.h"
#include "vk_drive.h"

namespace vg {
void addChassis(VehicleMesh& m, const DriveBrief& b, int lod);      // assemble() does this for every car
}  // namespace vg
