// vk_life.h - what a car looks like once it has been driven: dust that settled, the film the road throws up behind the wheels and onto a steep
// tail, brake dust on the rims, stone chips on what faces the wind, hairline swirls in the varnish, and glass that is clean only where the
// wipers reach.
//
//   where      carLife(mesh): four bytes per vertex, once per car (some 20 ms): dust, road, swirl, chip (0..255), and the ground its wipers sweep
//   how much   LifeAmount: one number for each, given to the shader every frame. 0 is the showroom. A game lets them grow with the kilometres and
//              sets them back at the car wash; nothing has to be computed again
//   the look   vgLife() and vgLifeGlass() of lifeFragmentGLSL(); the path tracer (vk_trace) uses the same numbers from here
#pragma once
#include "vehgen.h"
#include <vector>

namespace vg {

struct Wipe {                       // the ground one blade sweeps, as sixteen floats (a mat4 in the shader)
    float pivot[3], open;           // foot of the arm; how far it turns (rad, with its sign)
    float axis[3], r0;              // axis of the turn; the end of the rubber nearest to it
    float ref[3], r1;               // where the angle 0 lies, square to the axis; the far end of the rubber
    float a0, a1, part, pad;        // angle of the near and of the far end at rest; part: 0 the windscreen, 1 the glass at the back
};
struct LifeAmount { float dust = 0, road = 0, swirl = 0, chip = 0; };
LifeAmount livedIn(float k);        // one slider: 0 as new, .5 a car in use, 1 a winter without a wash
struct CarLife { std::vector<std::vector<uint8_t>> parts, wheel, wheelRear; std::vector<Wipe> wipes; };      // laid out like CarOpenness: parts, wheel, wheelRear of the mesh in their order, four bytes a vertex
CarLife carLife(const VehicleMesh& m);

const char* lifeFragmentGLSL();     // needs nothing but itself; see docs/yasanmislik.md
}  // namespace vg
