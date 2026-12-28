// vk_crush.h - how a car crushes. The engine-side core gives a car a structure (rails, sills, pillars, engine, soft ends)
// as a lattice of plastic beams, runs an impact through it and keeps what stays bent.
//   CrushModel   the structure of one car, built once per recipe at load time and shared by every instance
//   CrushState   what has happened to one car so far; impacts add up
//   crush()      one impact: wall, box, pole or the hull of another car, with speed and mass
//   CrushField   the damage as one smooth map from the intact car to the crushed one. Every part goes through the same map, so
//                parts keep their order and do not end up inside each other; any level of detail can be bent with it
// Everything is in the space of VehicleMesh::parts (metres, +X left, +Y up, +Z forward), the car at rest.
// No engine types, no global state; a CrushState may be worked on by one thread at a time.
#pragma once
#include "vehgen.h"

namespace vg {

// Where the load carrying members of a car run, read off its parts.
struct CarFrame {
    float front = 2.2f, rear = -2.2f;         // outer ends of the body
    float firewall = .7f, bulkhead = -1.3f;   // front and rear wall of the passenger cell
    float pillarB = -.4f, pillarC = -1.2f;    // z of the pillars behind the front and the rear doors
    float sillX = .78f, sillY = .25f, beltY = .85f, roofY = 1.4f, roofX = .55f, wide = .95f;
    float roofFront = .3f, roofRear = -.9f;   // where the roof begins and ends
    float beamF = .48f, beamR = .5f;          // height of the bumper beams
    bool closed = true, rearEngine = false, bed = false;
    float hub[4][3] = {}, tyreR[4] = {}, tyreW[4] = {};
    float engineLo[3] = {}, engineHi[3] = {}; // the engine block itself
};
CarFrame readFrame(const VehicleMesh& m);

struct CrushOptions {
    float cell = .115f;       // spacing of the lattice; smaller follows a pole more closely and costs more
    float strength = 1.f;     // scales every member: 0.8 an old car without crumple zones, 1.3 a stiff off-roader
    float massKg = 0;         // 0 = the recipe's own
};
class CrushModel {
public:
    static std::shared_ptr<const CrushModel> build(const VehicleMesh& m, const CrushOptions& o = CrushOptions());
    CarFrame frame;
    float cell = .115f, origin[3] = {0, 0, 0}, mass = 0, com[3] = {0, 0, 0}, inertia[3] = {0, 0, 0};
    int dim[3] = {0, 0, 0};
    std::vector<int> nodeAt;           // dim[0]*dim[1]*dim[2], index of the node or -1
    struct Node { short i, j, k; float rest[3], mass, strength; float inside; float out[3]; };   // inside: 1 deep in the car, 0 outside; out: towards the outside
    std::vector<Node> nodes;           // the first `solid` carry load; the rest is a rim around them that only continues the map
    size_t solid = 0;
    struct Rim { int from[6]; float share[6]; };
    std::vector<Rim> rim;              // for node solid + i
    struct Beam { int a, b; float len, yield; };
    std::vector<Beam> beams;           // sorted into groups in which no node occurs twice, so that four are worked on at once
    std::vector<uint32_t> group;       // where each of them begins
    struct Probe { float pos[3]; int count; int node[27]; float w[27]; };      // points of the skin that feel an obstacle, held by load carrying nodes
    std::vector<Probe> probes;
    void weights(const float x[3], int node[27], float w[27]) const;      // quadratic B-spline; nodes that do not exist give the nearest one that does
};

struct CrushState {
    std::shared_ptr<const CrushModel> model;
    std::vector<float> pos;            // xyz per node, in the frame of the undamaged floor
    std::vector<float> length;         // rest length per beam (what is left of it)
    std::vector<float> scrape;         // per node: how hard and how long something rubbed there (0..1 and more)
    double energy = 0;                 // joules absorbed so far
    int hits = 0;
    uint32_t seed = 0;                 // no two sheets are quite alike: small differences in strength and where the folds fall; 0 = the plain car. Set it before the first impact
    explicit CrushState(std::shared_ptr<const CrushModel> m = nullptr);
    void reset();
};

enum ObstacleKind : int { OB_WALL, OB_BOX, OB_POLE, OB_HULL };
struct Obstacle {
    int kind = OB_WALL;
    float pos[3] = {0, 0, 0};          // a point of the wall, the middle of the box, the foot of the pole
    float axis[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};   // unit vectors; a wall faces along axis[2], a pole stands along axis[1]
    float half[3] = {1, 1, 1};         // half size of a box; half[0] is the radius of a pole
    std::vector<float> planes;         // OB_HULL: nx ny nz d per face (n.x <= d inside), about pos and axis
    float box[6] = {0, 0, 0, 0, 0, 0}; // OB_HULL: its middle and half size about pos and axis, to be done quickly with what is far away
    float mass = 0;                    // kg, 0 = it does not move
    int body = -1;                     // obstacles with the same number are parts of one thing and move together (give all of them its mass and velocity)
    float velocity[3] = {0, 0, 0};     // of the obstacle, in the car's axes
    float friction = .45f;
};
void setHull(Obstacle& o, const std::vector<float>& points, const std::vector<uint32_t>& indices);   // from a Hull of vk_damage
struct Impact {
    std::vector<Obstacle> obstacles;   // usually one; several for a hull made of pieces
    float velocity[3] = {0, 0, 0};     // of the car at first contact, in its own axes (m/s)
    float spin[3] = {0, 0, 0};         // rad/s
    float maxTime = .22f;              // seconds of impact followed at most
    bool ground = true;                // the car stands on its wheels: nothing is pushed below the road (off for a car on its side or roof)
    int snapshots = 0;                 // > 0: keep this many states on the way, evenly spaced (replay, slow motion)
};
struct Crushed {
    float velocity[3], spin[3];        // of the car afterwards
    float energy = 0;                  // joules absorbed by the car in this impact
    float depth = 0;                   // the deepest dent (m)
    float peakG = 0, duration = 0;     // seconds until the obstacle let go or everything stood still
    int steps = 0; float ms = 0;
    std::vector<std::vector<float>> frames;  // CrushState::pos on the way
    std::vector<float> frameTime, framePose; // and the car's own movement: 12 floats each, rotation by rows, then position
};
Crushed crush(CrushState& s, const Impact& hit);

// ---------------------------------------------------------------- the damage as a map
struct CrushPoint { float pos[3]; float fold; float squeeze, scrape; float out[3]; float crest; };      // squeeze: how much shorter it got (0..1); out: towards the outside of the car; crest: 1 on the sharp line of a fold
class CrushField {
public:
    explicit CrushField(const CrushState& s);                                  // of the state now
    CrushField(const CrushModel& m, const std::vector<float>& pos, const std::vector<float>& scrape, uint32_t seed = 0);
    CrushPoint at(const float x[3], float folds = 1) const;                    // where the point of the intact car is now
    void move(const float x[3], const float n[3], float outPos[3], float outNrm[3], float folds = 1) const;   // with its normal
    bool touched(const float lo[3], const float hi[3]) const;                  // has anything inside this box moved?
    void rigid(const float c[3], float radius, float R[9], float t[3]) const;  // the best rigid movement of a ball: x' = R (x - c) + c + t
    // for a vertex shader: one texel per lattice point, xyz displacement (m) and fold height (m), x fastest
    void texture(std::vector<float>& rgba, int size[3], float origin[3], float* cell) const;
    const CrushModel& model() const { return *m; }
private:
    void prepare(const std::vector<float>& pos); void begin(uint32_t seed); float phase[4] = {0, 0, 0, 1};      // where the folds of this car fall, how close together
    std::shared_ptr<const CrushModel> keep; const CrushModel* m;
    struct Bend { float u[3], fold, dir[3], squeeze, scrape; };
    std::vector<Bend> n;
    std::vector<uint8_t> moved, quiet;      // quiet: per lattice cell, nothing near it has moved
};

}  // namespace vg
