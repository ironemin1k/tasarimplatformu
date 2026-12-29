// vk_cabin.h - the whole cabin of a runtime body: seats, dashboard, wheel, console, door cards, trims and roof fittings.
//
// Everything is computed from the car's own surface and solver numbers; nothing is loaded. The dashboard, the seats and
// the console come in four themes (classic, modern, sport, upright) picked from the body style and its boxiness.
// Engine coordinates: +X left, +Y up, +Z forward, metres. Triangles CCW seen from the side the normals face.
#pragma once
#include "vehgen.h"
#include "vk_bsurf.h"
#include "vk_bodymesh.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace vg::gen {

// Adds the materials only the cabin uses (decor, screens, stitching, belts ...) derived from "Dash_Soft"; colours follow
// the theme. Names keep the parts the renderer and vk_detail look for ("Dash", "Headliner", "Floor_Mat").
void addCabinMaterials(std::vector<Material>& mats, const Design& d);

struct CabinPlan;   // seating position, dash and door dimensions shared by the pieces
// lodScale: 1 = full detail, 1.5, 2.2, 3.4 for the lower levels. b and hm must outlive the plan.
std::shared_ptr<const CabinPlan> planCabin(const Body& b, const HalfMesh& hm, const std::function<int(const char*)>& mat, double lodScale);
void cabinSeat(const CabinPlan& p, double* x_drv, double* y_cushion, double* z_hip);   // for the camera socket
double cabinFloor(const CabinPlan& p);
double cabinEye(const CabinPlan& p);                                                 // height of the driver's eyes

// "Interior": all that is fixed to the body (uses parallelTasks). moves: steering wheel, needles and pedals, each a part with its pivot and axis
Part buildCabin(const CabinPlan& p, std::vector<Part>* moves = nullptr, std::vector<Screen>* screens = nullptr);

struct CabinMesh {                               // one material per face
    std::vector<Vec3> P, N;
    std::vector<std::array<int, 3>> F;
    std::vector<int> mat;
};
// The inner trim of a side door in car space (door 0 = front, 1 = rear; side +1 left, -1 right); belongs to the door part.
CabinMesh buildDoorCard(const CabinPlan& p, int door, int side);

}  // namespace vg::gen
