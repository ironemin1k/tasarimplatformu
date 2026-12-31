// vk_motion.h - all that moves on a car while it drives: the wheels with their travel and steering, the arms, springs and shafts behind them, the
// steering wheel, the needles of the instruments, pedals and wipers. The car's own simulation fills a MotionState (DriveSim::motion() does), Rig
// turns it into one matrix per part. Works on the intact car and on a wreck (CrashMesh::car).
//
//   vg::Rig rig(mesh);                                  // once per mesh
//   rig.pose(state);                                    // every frame
//   draw mesh.parts[i] with body * rig.part[i];  draw wheel k with body * rig.wheel[k] (its fixed parts, caliper and upright: rig.hub[k])
// Matrices: rotation (or stretch) by rows, then the shift, as everywhere in this module. No engine types, no global state.
#pragma once
#include "vehgen.h"
#include <array>

namespace vg {

struct MotionState {
    float travel[4] = {}, steer[4] = {}, roll[4] = {}, camber[4] = {};      // hub above rest (m), angle about +Y, turned about its axle, lean added to the mesh (rad)
    float steeringWheel = 0;                   // radians, + to the left
    float speed = 0, rpm = 0, throttle = 0, brake = 0, clutch = 0, hand = 0;      // km/h; pedals 0..1
    float fuel = 1, heat = 90, oil = 90, boost = 0, volts = 13.8f;      // share of the tank, degrees, degrees, bar
    float wipers = 0;                          // 0 parked .. 1 at the other end of the stroke
    int gear = 1;
    float clock = -1;                          // hour of the day, 0..24, for a clock with hands; below 0 the hands stand as they were drawn
};

class Rig {
public:
    Rig() = default;
    explicit Rig(const VehicleMesh& m);
    void pose(const MotionState& s);
    using Matrix = std::array<float, 12>;
    std::vector<Matrix> part;                  // per VehicleMesh::parts
    std::vector<uint8_t> moves;                // 1: this part has a matrix of its own (the others keep the identity)
    Matrix wheel[4], hub[4];                   // about the wheel's own mesh, which is built for the right side: mirror x first for a left wheel (WheelInstance::leftSide)
    bool lost[4] = {false, false, false, false};      // set for a wheel that came off: its arms hang down
private:
    struct Thing { int part, kind, what; float pivot[3], axis[3], open, lo, hi; std::vector<float> tilt; float along[3]; };
    struct Bar { int part; Link l; bool slideInner; };
    std::vector<Thing> things; std::vector<Bar> bars; float at[4][3] = {};
    void sweep(const VehicleMesh& m, Thing& t); void reach(const VehicleMesh& m, Thing& t);
};

}  // namespace vg
