// wreck_play.h - the studio's crash bench: an obstacle by name, the pieces that came off falling on the road. The game has its own physics
// for this; here only a plane, gravity and friction, so that a wreck can be looked at.
#pragma once
#include "../core/vk_crash.h"
#include <array>

enum CrashTest : int { CT_FRONT, CT_OFFSET, CT_POLE, CT_SIDE_POLE, CT_SIDE_CAR, CT_REAR, CT_ROOF, CT_COUNT };
extern const char* const kCrashTestName[CT_COUNT];      // for the menu
extern const char* const kCrashTestKey[CT_COUNT];       // for the command line
vg::Impact crashTest(const vg::CarFrame& f, int kind, float kmh);
// the same from another angle (degrees: a wall, a block or the car behind stands askew; a pole or the other car is met at a slant) and at another
// place (-1..1 along the side that is hit; a wall has no place)
vg::Impact crashTest(const vg::CrushModel& m, int kind, float kmh, float angle, float place);

class WreckPlay {
public:
    // events: of the latest impact; pieces that were on the road before it stay where they lie
    void start(const vg::CrashMesh& m, const vg::CrashCar& c, const std::vector<vg::CrashEvent>& events, const vg::Impact& hit);
    bool step(float seconds);                       // false once everything lies still
    float body[12];
    std::vector<std::array<float, 12>> off;         // pose of each CrashMesh::off, for Renderer::poseWreck
    vg::Sway sway;                                  // what hangs loose, swinging
    std::vector<vg::Vertex> litter;                 // CrashMesh::litter where it is now, for Renderer::moveLitter
    void shake() { shaken = 0; }                    // as if the car had been pushed
private:
    struct Bit { int piece, fragment; float c[3], x[3], v[3], w[3], q[4], half[3], mass; std::vector<float> pts; int still; };
    std::vector<Bit> bits; float lo[3], hi[3], wall[4]; bool walled = false;
    struct Crumb { uint32_t key, vertex, vertices; float c[3], v[3], yaw, tip[3], land, stop, half, up; }; std::vector<Crumb> crumbs; std::vector<vg::Vertex> rest; float clock = 0, shaken = 9;
    void write(); void crumble();
};
