// vk_drivesim.h - drives a DriveSpec: a car on four springs with its engine, clutch, gears, differentials, tyres, brakes, aids and the air around it.
// Body with six degrees of freedom, four hubs that move on their own, four wheels that turn on their own, an engine that turns on its own. Steps of a
// thousandth of a second, always the same: same start and same controls give the same drive (same program; other compilers may differ in the last digits).
//
//   vg::DriveSim car(vg::driveSpec(spec, mesh));
//   car.place(x, y, z, heading);
//   car.step(dt, controls, road);          // each frame; road tells the height, slope and grip at a place
//   car.matrix(m);                         // where to draw the mesh; car.wheel[i], car.motion() for all that moves on it
//   car.wreck(crashCar);                   // after a crash
//   car.push(point, impulse);              // the game's own collisions
//
// About two microseconds a step: at 60 frames a second one car takes 25 to 40 microseconds of every frame (measured in docs/surus.md).
// Axes of the car: +X left, +Y up, +Z forward; the world is +Y up. No engine types, no global state.
#pragma once
#include "vk_crash.h"
#include "vk_drive.h"
#include "vk_motion.h"
#include <functional>

namespace vg {

struct Road { double height = 0; float normal[3] = {0, 1, 0}; float grip = 1, wet = 0, loose = 0; };      // grip: of the surface, 1 good asphalt; wet, loose: 0..1 (rain, gravel)
using RoadAt = std::function<Road(double x, double z)>;      // none: a level dry road at y = 0

struct Controls {
    float throttle = 0, brake = 0, hand = 0;   // 0..1
    float steer = 0;                           // -1..1 of the full lock, + to the left
    float clutch = -1;                         // 0..1 pressed; negative: the car does it by itself
    int gear = 0;                              // -1 reverse, 1.. held; 0: the car chooses (forward)
    bool neutral = false, start = false;       // start: turns the starter
};

class DriveSim {
public:
    explicit DriveSim(DriveSpec s = DriveSpec());
    void place(double x, double y, double z, double heading, double speed = 0, const RoadAt& road = nullptr);      // y: of the road there (with a road given it finds the height and the slope by itself); heading about +Y; speed in m/s
    void step(double seconds, const Controls& c, const RoadAt& road = nullptr);
    void hurt(const DriveDamage& d);           // what a crash did; from now on, all of it (not on top of an earlier one)
    void wreck(const CrashCar& c);             // hurt() and more: the mass that is left and where it sits now, the shape that drags on the road, leaks of oil and fuel
    void repair();
    void push(const double point[3], const double impulse[3]);                       // Ns at a point of the world
    void skin(const std::vector<float>& points);      // points of the body that touch the road when it rolls over or drags (xyz in the car's space): the hull of the wreck. Set by the constructor from the spec's box
    void load(const float weights[][4], int n);       // people and luggage: kg, x, y, z each

    void matrix(float m[12]) const;            // the mesh in the world: rotation by rows, then position (all twelve as in standing())
    double weight() const { return mass; }      // kg as it stands, with what is loaded and what is left in the tank
    const double* centre() const { return com; }      // its centre of mass, in the car's own axes
    double speed() const;                      // m/s, forward
    MotionState motion() const;

    struct Wheel {
        double travel = 0, rate = 0, spin = 0, turned = 0, steer = 0;      // hub above rest and its speed; rad/s and rad; angle about +Y
        double load = 0, along = 0, across = 0;                            // N: on the road, forces of the tyre
        double slip = 0, angle = 0, use = 0;                               // slip ratio, tangent of the slip angle, share of the best grip in use (over 1: it slides)
        double lean = 0, brakeHeat = 25, heat = 60, u = 0, w = 0, hold = 1;
        double contact[3] = {0, 0, 0}; bool onRoad = true, burst = false, lost = false;
    } wheel[4];                                // as VehicleMesh::wheels: front left, front right, rear left, rear right
    double pos[3] = {0, 0, 0}, rot[4] = {1, 0, 0, 0}, vel[3] = {0, 0, 0}, spin[3] = {0, 0, 0};      // centre of mass in the world, quaternion w x y z, m/s, rad/s in the car's axes
    double push2[3] = {0, 0, 0};               // acceleration without gravity, in the car's axes: what the people in it feel (and Sway wants)
    double rpm = 800, boost = 0, coolant = 90, water = 1, fuel = 1, throttle = 0, steer = 0, steerTorque = 0;      // water, fuel: share left; steerTorque: Nm the driver feels at the rim
    int gear = 1; double shifting = 0; bool running = true, reverse = false;
    double travelled = 0, time = 0;
    double oil = 1, leakWater = 0, leakFuel = 0, leakOil = 0;        // share left; share of the full tank per second
    DriveSpec spec; DriveDamage damage;
private:
    void tick(const Controls& c, const RoadAt& road);
    void intact(); void masses();
    double rest = 0, back = 0, mass = 1500, com[3] = {0, 0, 0}, inertia[3] = {1, 1, 1}, limiter = 0, wait = 0, pressed = 0, clutchNow = 0; std::vector<std::array<double, 4>> weights; std::vector<float> touch, whole; double base[7] = {0, 0, 0, 0, 0, 0, 0};      // mass, centre and moments of the car as it is now, before what is loaded into it
};

// What the finished set does on a level dry road, driven by a careful robot. Half a second of computing.
struct DriveReport {
    float to100 = 0, to200 = 0, quarter = 0, quarterSpeed = 0;      // s, s, s for 402 m, km/h there (0: never reached)
    float top = 0, stop = 0;                   // km/h; metres from 100 km/h
    float corner = 0, lean = 0, leanPerG = 0;  // best steady sideways acceleration (g), degrees of roll at 0.5 g, per g
    float understeer = 0;                      // degrees of steering at the wheels per g more than a neutral car needs
    float dive = 0, squat = 0;                 // degrees, full braking and full throttle
    float litres = 0;                          // per 100 km at a steady 100 km/h (kWh for an electric car)
    bool steady = true;                        // it came out of a hard swerve at 100 km/h on its wheels
};
DriveReport driveReport(const DriveSpec& s, bool swerve = true);

}  // namespace vg
