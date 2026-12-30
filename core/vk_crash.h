// vk_crash.h - a car that can be wrecked. Ties the crush of the body (vk_crush), the pieces and their joints and the glass
// (vk_damage) and what stands behind the panels (vk_inner) together:
//   auto model = CrashModel::build(car);        once per recipe, on the loading thread (LOD1 is enough; it serves every LOD)
//   CrashCar wreck(model);                      one per car on the road, cheap
//   auto events = wreck.hit(impact);            on a worker thread when the physics reports a hard contact
//   CrashMesh now = wreckMesh(wreck, lodMesh);  the bent meshes of any LOD, to upload; pieces that came off are listed apart
//   wreck.drive                                 what the damage does to the driving
// Every kind of piece has its own ways to fail (Harm): a lamp cracks, is shoved into its pocket, or falls out and swings on its wires; a
// bumper lets go at one corner, hangs to the road, breaks in two. Load, direction and luck decide. The luck comes from CrashCar::seed and from the
// impact itself, so two crashes hardly ever look alike, yet the same car with the same impacts is the same wreck bit for bit.
// The game keeps moving the rigid bodies: the car itself, and every piece that came off, with the velocity given in its event.
#pragma once
#include "vk_crush.h"
#include "vk_damage.h"
#include "vk_inner.h"
#include <array>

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
    std::vector<std::vector<float>> hem;       // per piece: the lowest point of each of 24 strips across it (xyz), to keep what hangs off the road
    struct Bump { float pos[3]; short piece; short view; };      // the outside of the car as seen from the front, the rear, the left and the right (0..3): what hangs loose lies against it
    std::vector<Bump> bumps;
    bool electric = false;                     // no engine block: no oil, no petrol
    std::vector<int> unitOf;                   // per piece: -1, or the piece whose second unit it is (a strip of daytime lights above the headlamp proper, the other wiper): same parts of the mesh, told apart by `feel`
};

enum class PieceState : uint8_t { Fixed, Loose, Off };      // Loose: some joints gone, it hangs on the others
enum class PaneState : uint8_t { Whole, Cracked, Gone };
// In which way a piece failed, the most striking thing about it. Cracked and Smashed pieces may still be firmly bolted on.
enum class Harm : uint8_t {
    None, Cracked, Smashed,                  // brittle things: cracks and a few holes; mostly broken out, the inside in the open
    PushedIn, Crooked, OnWires,              // a lamp or mirror: shoved into its pocket; half out of it; out of it, swinging on its wires
    CornerOut, Leaning, Dragging, Split,     // covers: one end has let go; torn off along the top; one end down on the road; broken, a part of it is gone
    Ajar, FlungOpen, HingeTorn,              // doors and lids: not shut any more; wide open; hanging on one hinge
    Peeled, Dangling, FoldedBack, Gone       // a wing bent away from the car; trim held at one end; a mirror folded away; off the car
};
enum class CrashEventKind : uint8_t { JointBroken, PieceLoose, PieceOff, GlassCracked, GlassBroken, LampOut, TyreBurst, RadiatorHoled, EngineDead, PieceSplit, LensCracked, SheetTorn, Airbag, OilLeak, FuelLeak };      // PieceSplit: a part of a piece came off, see CrashEvent::fragment
// Something light that lasts: a wall the car slides along, a car leaning on the door, a kerb under the sill. Call rub() once per physics step and
// contact. It costs a few dozen microseconds, may run on the physics thread, and says when enough has changed for a new mesh.
struct Rub {
    float pos[3] = {}, normal[3] = {};         // of the contact, in the car's space as it now is; the normal points into the car
    float slide[3] = {};                       // of the other surface along the car (m/s)
    float force = 0, width = .12f, seconds = 1.f / 60;      // newtons pressing; half size of the contact (m)
};
// The car as a rigid body after a crash: give this to the physics once the new mesh is there.
struct WreckBody {
    float mass = 0, com[3] = {}, inertia[3] = {};             // what is still on it, wheels included; moments about the centre of mass (kg m2)
    std::vector<Hull> hulls; std::vector<int> piece;          // convex solids as bent as the car is now, and the piece each belongs to (wheels are left to the game's own)
};
struct CrashEvent {
    CrashEventKind kind; int piece = -1, joint = -1, pane = -1, fragment = -1;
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
    float oil = 0, fuel = 0;                   // leaks, litres a second (cooling water: see cooling); an electric car leaks neither
    bool airbag[4] = {};                       // driver, passenger, left side, right side have gone off
    bool starter = true, battery = true;       // still there and connected
};

// A loose piece is turned about a pivot and shifted, after it was bent with the body. This grows from nothing at `from` to the full amount at `to`
// along dir, measured on the intact car (a plastic cover droops in an arc); from >= to: the piece moves as a whole.
struct PieceBend { float pivot[3] = {}, axis[3] = {}, angle = 0, shift[3] = {}, dir[3] = {}, from = 0, to = 0; };
// A ragged break through a cover, on the intact car. reach 0: right through it, the side the normal points to has come off; otherwise a gash of
// that half length along `along`, gaping by `open`.
// metal: a tear in sheet steel: only the outer skin opens, one lip is pressed in and the other curls out.
struct Rip { float point[3] = {}, normal[3] = {}, along[3] = {}, reach = 0, open = 0; uint32_t seed = 0; bool metal = false; };

class CrashCar {
public:
    explicit CrashCar(std::shared_ptr<const CrashModel> m = nullptr);
    std::vector<CrashEvent> hit(const Impact& i);          // runs the impact; see the timing in docs/ezilme.md
    std::vector<CrashEvent> settle(const Crushed& c, const float velocityBefore[3]);   // the consequences alone, when the game steps crush() itself
    std::vector<CrashEvent> rub(const Rub& r, bool* newMesh = nullptr);      // a light contact, see Rub
    void reset();
    void detach(int piece);                                // the game's own physics tore it off
    using Frozen = std::shared_ptr<const std::vector<float>>;      // the lattice at the moment something left the car
    struct Fragment { Rip cut; bool paint = false; Frozen frozen, frozenScrape; float mass = 0, center[3] = {0, 0, 0}; };      // a part of a piece that is off; paint: its painted shell (the cap of a mirror)
    struct Wires { int state = 0; float root[3] = {}, lip[3] = {}, plug[3] = {}; };      // 1: the piece hangs on them, 2: torn, a stub hangs out. root, lip: on the bent car; plug: on the intact piece
    struct Swing { bool on = false; float pivot[3] = {}, axis[2][3] = {}, low[2] = {}, high[2] = {}, rate = 0, damp = 0; };      // how it can move from where it hangs (radians), see Sway
    struct Piece {
        PieceState state = PieceState::Fixed; Harm harm = Harm::None; std::vector<uint8_t> broken;
        float strain = 0, hurt = 0; uint32_t seed = 0; uint8_t free = 0; bool dark = false;   // dark: a lamp that no longer lights; hurt: 1 is where this kind of piece begins to fail; seed: its luck, drawn when it first suffered; free: ends of a cover that let go (1 left, 2 middle, 4 right)
        float chips = 0, star[3] = {0, 0, 0};                          // lenses, mirror glass: share that has broken out, where the cracks run out from
        std::vector<PieceBend> bends; std::vector<Rip> gashes; std::vector<Fragment> lost; Wires wires; Swing swing;
        Frozen frozen, frozenScrape;                                   // once it is off
    };
    std::vector<Piece> pieces;
    struct Pane { PaneState state = PaneState::Whole; float at[3] = {0, 0, 0}, hurt = 0; };      // at: where it was hit; hurt: how far its frame is out of true (m)
    std::vector<Pane> panes;
    DriveDamage drive;
    CrushState crush;
    Crushed last;                                          // figures of the latest impact
    bool openFront = false, openRear = false;              // something came off: the structure behind has to be drawn
    std::shared_ptr<const CrashModel> model;
    uint32_t seed = 1;                                     // luck of this car: give every car on the road its own, keep it with a recording
    uint32_t stir = 0;                                     // luck of the latest impact, from its own numbers
private:
    void opened(const DamagePiece& q); float rubbed = 0;
};
WreckBody wreckBody(const CrashCar& c);
uint32_t impactLuck(const Impact& i);                      // from every number of the impact: a hair's difference gives another crash

// Two cars run into each other: what to give to hit() of each. body: how the car stands in the world (rotation by rows, then position), velocity and
// spin in world axes at first contact. Each one meets the other as the solid pieces it still has; since in truth both give way, each takes half of
// the blow. The car's movement afterwards stays with the game's physics.
void carsMeet(const CrashCar& a, const float bodyA[12], const float velocityA[3], const float spinA[3],
              const CrashCar& b, const float bodyB[12], const float velocityB[3], const float spinB[3], Impact& forA, Impact& forB);

bool plasticPiece(const std::string& part);      // a painted part of plastic, not of sheet: covers, mirrors, sills, spoilers
struct DamagePaint { uint8_t scratch, crease, hold, dirt; };      // per vertex, for vgWear() of vk_damage_glsl.h: bare scratches, chipped folds, dust. hold: how firmly a hanging piece is held here (255: does not swing), for vgSway()
struct CrashMesh {
    VehicleMesh car;                                       // everything still on the car, wheels included (car.wheels moved)
    std::vector<std::vector<DamagePaint>> paint;           // per part of car
    float wheelPose[4][9];                                 // rotation of each wheel about its hub (by rows)
    bool wheelOff[4] = {};
    float flat[4] = {};                                    // a burst tyre: how far the hub sinks towards the road (m), see flatTyre()
    struct Debris { int piece; int fragment = -1; std::vector<Part> parts; std::vector<std::vector<DamagePaint>> paint; float center[3]; float mass; std::vector<Hull> hulls; };
    std::vector<Debris> off;                               // pieces (fragment -1) and parts of pieces that came off, in the car's space at the moment they left
    // What hangs loose and swings while the car moves: turn the vertices of these parts about the pivot, each by (1 - hold) of the way.
    struct Hanging { int piece; std::vector<int> parts; CrashCar::Swing swing; uint32_t seed; };
    std::vector<Hanging> hanging;
    // Broken lens, glass and plastic for the road, in the car's space where each bit broke out. One mesh with the car's materials; every bit has its own
    // range of vertices. key: the same bit again after the next impact. The normal of its first vertex points away from its flat side.
    struct Bit { uint32_t key; int piece; uint32_t vertex, vertices, index, indices; float center[3], velocity[3], half; };
    Part litter; std::vector<Bit> bits;
    float ms = 0;
};
struct WreckOptions { bool refine = true; bool folds = true; bool debris = true; bool cracks = true; bool litter = true; bool detailUV = false; };      // detailUV: the mesh handed in went through applyDetailUVs(), so what a wreck adds gets such coordinates too
// A burst tyre keeps its flat side down while the wheel turns: apply to each vertex after the wheel's own rotation, about the hub
// (vgFlatTyre() of vk_damage_glsl.h is the same in a vertex shader).
void flatTyre(float x[3], float n[3], float radius, float sink);
// How the wreck stands on what is left of its wheels: rotation by rows, then shift (y = 0 is the road).
void standing(const CrashMesh& c, float body[12]);
std::vector<Part> wheelParts(const CrashMesh& c, int wheel);   // one wheel as ordinary parts in the car's space, bent and flat as it is
CrashMesh wreckMesh(const CrashCar& c, const VehicleMesh& intact, int lod, const WreckOptions& o = WreckOptions());

// Lets the hanging pieces of a wreck swing: a lamp on its wires, a bumper that lost its clips, a door ajar. A few operations per piece and step.
class Sway {
public:
    void start(const CrashMesh& m, float kick = 1);        // kick: how much the crash has set them swinging
    bool step(float seconds, const float push[3], const float spin[3]);      // acceleration of the car (m/s2, without gravity) and its turning (rad/s), in its own axes; false: all at rest
    std::vector<std::array<float, 12>> pose;               // per CrashMesh::hanging: rotation by rows, then shift
private:
    struct One { CrashCar::Swing s; float a[2], v[2]; }; std::vector<One> all; void write();
};
}  // namespace vg
