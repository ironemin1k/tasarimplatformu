// vk_crash.h - a car that can be wrecked. Ties the crush of the body (vk_crush), the pieces and their joints and the glass
// (vk_damage) and what stands behind the panels (vk_inner) together:
//   auto model = CrashModel::build(car);        once per recipe, on the loading thread (LOD1 is enough; it serves every LOD)
//   CrashCar wreck(model);                      one per car on the road, cheap
//   auto events = wreck.hit(impact);            on a worker thread when the physics reports a hard contact
//   CrashMesh now = wreckMesh(wreck, lodMesh);  the bent meshes of any LOD, to upload; pieces that came off are listed apart
//   wreck.drive                                 what the damage does to the driving
// The game keeps moving the rigid bodies: the car itself, and every piece that came off, with the velocity given in its event.
#pragma once
#include "vk_crush.h"
#include "vk_damage.h"
#include "vk_inner.h"

namespace vg {

class CrashModel {
public:
    static std::shared_ptr<const CrashModel> build(const VehicleMesh& m, const CrushOptions& o = CrushOptions());
    std::shared_ptr<const CrushModel> crush;
    std::vector<DamagePiece> pieces;           // piece 0 is the shell
    struct Pane { std::string part; int piece; bool laminated; float center[3], area; std::vector<float> rim; };   // rim: points of the pane that must stay together
    std::vector<Pane> panes;
    int pieceNamed(const std::string& name) const;
    std::vector<std::vector<float>> feel;      // per piece: points of it (xyz), to see how much its own shape has suffered
};

enum class PieceState : uint8_t { Fixed, Loose, Off };      // Loose: some joints gone, it hangs on the others
enum class PaneState : uint8_t { Whole, Cracked, Gone };
enum class CrashEventKind : uint8_t { JointBroken, PieceLoose, PieceOff, GlassCracked, GlassBroken, LampOut, TyreBurst, RadiatorHoled, EngineDead };
struct CrashEvent {
    CrashEventKind kind; int piece = -1, joint = -1, pane = -1;
    float pos[3] = {0, 0, 0};                  // where, in the car's space
    float velocity[3] = {0, 0, 0};             // PieceOff, GlassBroken: how fast it leaves, relative to the car (m/s)
    float spin[3] = {0, 0, 0};                 // rad/s
};
struct DriveDamage {                           // for a "realistic" damage setting; all zero / one for an intact car
    float power = 1;                           // of the engine, 0 = it has stopped for good
    float cooling = 1;                         // 0: the radiator is open and the engine overheats within a minute
    float pull = 0;                            // steering wheel angle needed to go straight, + to the left (radians at the road wheels)
    float drag = 0;                            // extra rolling resistance (part of the car's weight)
    float shift[4][3] = {};                    // of the wheel hubs
    float toe[4] = {}, camber[4] = {};         // radians
    bool burst[4] = {}, lost[4] = {};          // tyre, whole wheel
    bool lamp[4] = {true, true, true, true};   // front left, front right, rear left, rear right still work
};

class CrashCar {
public:
    explicit CrashCar(std::shared_ptr<const CrashModel> m = nullptr);
    std::vector<CrashEvent> hit(const Impact& i);          // runs the impact; see the timing in docs/ezilme.md
    std::vector<CrashEvent> settle(const Crushed& c, const float velocityBefore[3]);   // the consequences alone, when the game steps crush() itself
    void reset();
    void detach(int piece);                                // the game's own physics tore it off
    struct Piece { PieceState state = PieceState::Fixed; std::vector<uint8_t> broken; float strain = 0; float pose[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}; std::shared_ptr<const std::vector<float>> frozen, frozenScrape; };
    std::vector<Piece> pieces;                             // pose: how a loose piece hangs (rotation by rows, then shift), after bending
    struct Pane { PaneState state = PaneState::Whole; float at[3] = {0, 0, 0}; };
    std::vector<Pane> panes;
    DriveDamage drive;
    CrushState crush;
    Crushed last;                                          // figures of the latest impact
    bool openFront = false, openRear = false;              // something came off: the structure behind has to be drawn
    std::shared_ptr<const CrashModel> model;
    uint32_t seed = 1;
};

// Two cars run into each other: what to give to hit() of each. body: how the car stands in the world (rotation by rows, then position), velocity and
// spin in world axes at first contact. Each one meets the other as the solid pieces it still has; since in truth both give way, each takes half of
// the blow. The car's movement afterwards stays with the game's physics.
void carsMeet(const CrashCar& a, const float bodyA[12], const float velocityA[3], const float spinA[3],
              const CrashCar& b, const float bodyB[12], const float velocityB[3], const float spinB[3], Impact& forA, Impact& forB);

struct DamagePaint { uint8_t scratch, crease, spare, dirt; };      // per vertex, for vgWear() of vk_damage_glsl.h: bare scratches, chipped folds, dust
struct CrashMesh {
    VehicleMesh car;                                       // everything still on the car, wheels included (car.wheels moved)
    std::vector<std::vector<DamagePaint>> paint;           // per part of car
    float wheelPose[4][9];                                 // rotation of each wheel about its hub (by rows)
    bool wheelOff[4] = {};
    float flat[4] = {};                                    // a burst tyre: how far the hub sinks towards the road (m), see flatTyre()
    struct Debris { int piece; std::vector<Part> parts; std::vector<std::vector<DamagePaint>> paint; float center[3]; float mass; std::vector<Hull> hulls; };
    std::vector<Debris> off;                               // pieces that came off, in the car's space at the moment they left
    float ms = 0;
};
struct WreckOptions { bool refine = true; bool folds = true; bool debris = true; bool cracks = true; };
// A burst tyre keeps its flat side down while the wheel turns: apply to each vertex after the wheel's own rotation, about the hub
// (vgFlatTyre() of vk_damage_glsl.h is the same in a vertex shader).
void flatTyre(float x[3], float n[3], float radius, float sink);
// How the wreck stands on what is left of its wheels: rotation by rows, then shift (y = 0 is the road).
void standing(const CrashMesh& c, float body[12]);
std::vector<Part> wheelParts(const CrashMesh& c, int wheel);   // one wheel as ordinary parts in the car's space, bent and flat as it is
CrashMesh wreckMesh(const CrashCar& c, const VehicleMesh& intact, int lod, const WreckOptions& o = WreckOptions());
}  // namespace vg
