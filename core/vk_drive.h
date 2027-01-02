// vk_drive.h - what a car drives like: everything a full vehicle simulation has to know about it.
//   DriveBrief  the few facts that make a car what it is: engine, power, driven wheels, gearbox, what it is for
//   DriveSpec   all of it worked out: mass and inertia, torque curve, gears, differentials, springs, dampers, bars, tyres, brakes, steering, aerodynamics
//   driveBrief  the facts of a car of this module (drawn by hand, a design, a random one), from its recipe
//   driveSpec   the brief and the car's own mesh (wheels, tyres, silhouette, room above the wheels) give the whole set
//   DriveSim::wreck (vk_drivesim.h) puts what a crash did to the car on top
// The figures are those of a sound car of its class, not measurements of a real one: change any of them afterwards.
// Axes of VehicleMesh: +X left, +Y up, +Z forward; metres, kilograms, seconds, newtons, radians unless a name says otherwise.
// No engine types, no global state.
#pragma once
#include "vehgen.h"
#include <array>

namespace vg {

enum class EngineType : uint8_t { Electric, I3, I4, I5, I6, V6, V8, V10, V12, Flat4, Flat6, I8 };
enum class Breath : uint8_t { Free, Turbo, Diesel, Electric };      // Diesel: turbocharged
enum class Driven : uint8_t { Front, Rear, All };
enum class GearboxType : uint8_t { Manual, Converter, DualClutch, Single };
enum class Suspension : uint8_t { Strut, Wishbone, Multilink, TwistBeam, SolidAxle };
enum class CarUse : uint8_t { Comfort, Sport, Super, Classic, OffRoad, Utility, City, Rally };
const char* engineTypeName(EngineType t);      // "V8", "Sıralı 6", "Elektrikli"
const char* gearboxName(GearboxType t); const char* drivenName(Driven d); const char* suspensionName(Suspension s);
int cylinders(EngineType t);

struct DriveBrief {
    const char* name = "";                     // of the car or the class it was taken from
    CarUse use = CarUse::Comfort;
    EngineType engine = EngineType::I4; Breath breath = Breath::Turbo;
    float litres = 2.f, kW = 150, rpmPower = 5500, Nm = 300, rpmTorque[2] = {1800, 4500}, redline = 6500;      // Nm is held between the two speeds
    Driven driven = Driven::Front;
    GearboxType box = GearboxType::Converter; int gears = 8;
    float topSpeed = 250;                      // km/h, where the car is geared for or held back
    float front = .53f;                        // share of the mass on the front axle
    float sport = .5f;                         // 0 soft .. 1 as firm as a road car gets
    Suspension axle[2] = {Suspension::Strut, Suspension::Multilink};
    int aids = 2;                              // 0 none, 1 ABS, 2 traction and stability control as well
    float massKg = 0;                          // 0: the mesh's own figure
};
DriveBrief driveBrief(const Spec& s);          // of a recipe of this module. A random car's trim (wheels, spoiler, ride) moves its power and firmness
int driveClassCount(); const DriveBrief& driveClass(int i);      // the table behind it, to start from for a car that does not come from this module

struct TorquePoint { float rpm, Nm; };
struct DriveSpec {
    std::string name; CarUse use = CarUse::Comfort;

    // ---- mass. With a full tank and no driver; the driver is a load of their own
    float mass = 1500, com[3] = {0, .5f, 0}, inertia[3] = {600, 2400, 2300};      // about x (pitch), y (yaw), z (roll), the whole car
    float unsprung[2] = {42, 40};              // one wheel with its share of the arms, front and rear
    float driver[4] = {80, .37f, .75f, -.3f};  // kg and where they sit
    float bodyLo[3] = {-.9f, .15f, -2.3f}, bodyHi[3] = {.9f, 1.4f, 2.3f};      // box around the body, wheels not counted

    struct Engine {
        EngineType type = EngineType::I4; Breath breath = Breath::Turbo; float litres = 2;
        std::vector<TorquePoint> full;         // wide open, at the crankshaft, from idle to the limiter
        float drag[2] = {20, .006f};           // closed throttle: Nm, and Nm per rpm
        float idle = 800, redline = 6500, limiter = 6800, inertia = .16f;      // kg m2 with flywheel
        float lag = .35f, offBoost = .55f;     // turbo: seconds until the pressure is there, share of the torque without it
        float gramsPerKWh = 260, heat = .30f;  // fuel at best; share of the burnt energy the coolant has to carry away
        float regenNm = 0;                     // electric: braking torque with the pedal released
        float firing = 2;                      // power strokes per turn, for the sound
        float torque(float rpm) const;         // full throttle
        float power() const;                   // kW at its best
    } engine;
    float fuel = 55, fuelAt[3] = {0, .35f, -1};                                      // litres (kWh for a battery), where the tank is
    float cooling[2] = {900, 260};             // W per degree at rest with the fan on, and more per m/s of speed

    struct Gearbox {
        GearboxType type = GearboxType::Converter; std::vector<float> ratio; float reverse = 3.4f, final = 3.4f;
        float shift = .2f, clutchNm = 500, efficiency = .92f, inertia = .02f;      // seconds without drive; what the clutch can pass
        float up = 6000, down = 2200;          // where an automatic changes at full throttle, and never below
        float stall = 2.0f;                    // torque multiplication of a converter at rest
    } gearbox;
    Driven driven = Driven::Rear; float frontDrive = 0;                              // share of the torque that goes forward
    struct Diff { float preload = 0, power = 0, coast = 0; };                        // locking: Nm always, share of the torque under power and off it
    Diff diff[2], centre;                      // front, rear, between the axles

    struct Axle {
        Suspension type = Suspension::Strut; float z = 1.4f, half = .78f;           // of the wheels
        float spring = 30000, bar = 12000;     // N/m at the wheel; the bar per metre of difference between its two wheels
        float bump = 1800, rebound = 4200, knee = .13f, fast = .45f;                 // Ns/m at the wheel, slow; above `knee` m/s only this share of it is added
        float up = .08f, down = .09f;          // travel from rest until the stop (m); up is what the body leaves free above the wheel,
        float upTurned = .05f;                 // and what is left of it at full lock
        float stop = 160000;                   // N/m of the rubber at the end
        float camber = -.012f, toe = 0;        // at rest; toe in positive
        float camberGain = -.35f;              // rad per m of bump; a solid axle has none
        float rollCentre = .06f, anti = .25f;  // height; share of the pitch from braking (front) or drive (rear) the arms carry
        float caster = .08f, trail = .02f, steerAxis = .20f, scrub = .01f;           // of the steered axle
    } axle[2];
    struct Steering { float ratio = 14.5f, lock = .60f, turns = 2.6f, ackermann = .6f, assist = .75f; } steering;      // lock: of the inner wheel; turns lock to lock

    struct Tyre {
        float radius = .34f, width = .24f, rim = .25f, inertia = 1.3f, pressure = 2.4f;      // bar
        float stiffness = 240000, damping = 400;                                     // N/m and Ns/m, upright
        float load = 4000;                     // N at which the figures below hold
        float grip[2] = {1.05f, 1.02f};        // along and across, dry road
        float loadLoss = .12f;                 // grip lost for each `load` more
        float slip[2] = {.10f, .125f};         // where the grip is at its best: slip ratio, tangent of the slip angle
        float slide[2] = {.78f, .86f};         // share of it that is left when the tyre slides
        float relax[2] = {.12f, .36f};         // metres it rolls until the force is there
        float roll = .011f, camberThrust = .9f, wet = .70f;                          // rolling resistance; force per load and radian; grip on a wet road
        float dirt = .55f;                     // on loose ground
    } tyre[2];

    struct Brakes { float torque[2] = {3200, 1700}, hand = 1800, disc[2] = {.17f, .16f}, heat[2] = {5200, 3600}, cool[2] = {28, 24}, fade = 520; bool abs = true; } brakes;      // Nm per wheel at full pedal; radius; J per degree; W per degree; degrees C where they begin to weaken
    struct Air { float area = 2.2f, drag = .30f, lift[2] = {.05f, .05f}, height = .5f, side = 1.6f; } air;      // m2 from the car's own outline; coefficients on that area, lift per axle (negative presses down)
    bool traction = true, stability = true;
    float topSpeed = 250;                      // km/h, held there

    float wheelbase() const { return axle[0].z - axle[1].z; }
    float frontShare() const { return (com[2] - axle[1].z) / wheelbase(); }
};
DriveSpec driveSpec(const DriveBrief& b, const VehicleMesh& m);
DriveSpec driveSpec(const Spec& s, const VehicleMesh& m);
std::string driveText(const DriveSpec& d);     // everything as JSON, for a tuning file

}  // namespace vg
