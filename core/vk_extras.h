// vk_extras.h - parts bolted onto a drawn car (Drawing::extras): auxiliary lamps, lamp rings, bright lines laid on the
// skin, louvres, scoops, wings, mud flaps, guards, tailpipes and what is tied to the roof. They are made to measure on
// the finished car: every piece finds the skin it stands on by itself.
#pragma once
#include "vk_drawing.h"
#include "vk_lampfit.h"

namespace vg {
// Adds the parts and their materials to `car`. lamp: the mounted headlamp, whose openings the rings follow (may be null).
void buildExtras(const Drawing& d, VehicleMesh& car, const LampMount* lamp, double fine);
}  // namespace vg
