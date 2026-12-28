// vk_damage.h - damage geometry and per-instance state. The game supplies solver impulses,
// rigid body motion and panel deformation.
//   buildDamage()   which parts come off together, where they are held, their mass and convex collision hulls
//   findPanes() / shatterPane()   every window as one pane, broken into closed glass shards around a hit
//   refinePanels()  sheet metal with no edge longer than wanted, for smooth dents (no gaps between neighbours)
// All positions are in the space of VehicleMesh::parts (metres, +X left, +Y up, +Z forward), the car at rest.
#pragma once
#include "vehgen.h"

namespace vg {

enum AttachKind : int { AK_HINGE, AK_LATCH, AK_BOLT, AK_WHEEL };
struct Attachment {
    int kind = AK_BOLT;
    float pos[3] = {0, 0, 0};
    float axis[3] = {0, 1, 0};   // hinge: the hinge axis; otherwise the outward direction
    float breakForce = 0;        // newtons, a starting value to tune
};
struct Hull {                    // convex and closed, outward winding
    std::vector<float> points;   // xyz
    std::vector<uint32_t> indices;
    float volume = 0, center[3] = {0, 0, 0};
    float error = 0;             // how far the mesh may stick out of the hull (m)
};
struct DamagePiece {
    std::string name;
    std::vector<int> parts;      // indices into VehicleMesh::parts (empty for a wheel)
    int wheel = -1;              // index into VehicleMesh::wheels
    int parent = -1;             // the piece it hangs on (0 = the shell, -1 = the shell itself)
    float mass = 0, center[3] = {0, 0, 0};
    std::vector<Attachment> attach;
    std::vector<Hull> hulls;
};
struct DamageOptions {
    int hullPoints = 64;         // most points per hull (64 is also the limit of common physics engines)
    float hullTol = 0.006f;      // a hull stops growing once the mesh is this close to it
    float curbMassKg = 0;        // positive overrides the mesh estimate, including wheels
};
std::vector<DamagePiece> buildDamage(const VehicleMesh& m, const DamageOptions& o = DamageOptions());
// Only which parts belong together and what hangs on what (name, parts, parent; no wheels): the same names at every level of detail.
std::vector<DamagePiece> groupPieces(const VehicleMesh& m);
bool convexHull(const std::vector<float>& points, int maxPoints, float tolerance, Hull& out);

// Available upward hub travel in metres at a fixed steering angle (+Y rotation).
// Precompute on the intact physics mesh. The stepped envelope enclosing the
// rotating tread can stop early at rounded shoulders. Returns zero on overlap or
// missing wheel/tyre data. No camber, flex or suspension linkage motion.
float wheelBumpLimit(const VehicleMesh& m, int wheel, float steerRadians,
                     float maxTravel = 0.100f, float margin = 0.003f);

// One state per simulated car. No allocations on the physics thread after construction.
// Feed each constraint's total reaction impulse once per solver step (not the whole hit
// impulse to every bolt). Remove the constraint on Broken or Detached. Children stay
// with their parent when it separates, until their own constraints break.
enum class BreakEvent { Unchanged, Broken, Detached };
class DamageState {
public:
    explicit DamageState(const std::vector<DamagePiece>& pieces);
    BreakEvent applyImpulse(int piece, int joint, float magnitudeNs, float stepSeconds);
    bool connectedToShell(int piece) const;
    bool intact(int piece, int joint) const;
    void reset();
private:
    struct Link { int parent; size_t first, count, remaining; };
    std::vector<Link> links;
    std::vector<float> thresholds;
    std::vector<uint8_t> broken;
};

struct GlassPane {
    int part = 0;                // index into VehicleMesh::parts
    std::vector<uint32_t> tris;  // first index of each of its triangles in Part::indices (glass and its black edge)
    float area = 0, center[3] = {0, 0, 0};
};
std::vector<GlassPane> findPanes(const VehicleMesh& m);

struct ShatterOptions {
    float size = 0.055f;         // typical shard size away from the hit
    float thickness = 0.004f;
    bool hasImpact = false;
    float impact[3] = {0, 0, 0}; // shards get finer towards this point
    uint32_t seed = 1;
    bool web = false;            // laminated windscreen: rays and rings around the impact instead of crumbs
    int spokes = 13;             // rays of the web
    float rings = 1;             // more: fewer cracks across the rays, further apart
};
struct Shard { Part mesh; float center[3]; float area = 0, mass = 0; uint32_t faceVerts = 0; };   // mesh: closed, same materials as the car; vertices: faceVerts outside, as many inside, then 4 per wall
std::vector<Shard> shatterPane(const VehicleMesh& m, const GlassPane& p, const ShatterOptions& o = ShatterOptions());
void removePane(VehicleMesh& m, const GlassPane& p);   // takes the whole window out; indices keep their place, so other panes stay valid

// Optional for traffic and vehicles that must react within one frame. Prepare once
// per mesh/LOD on a loading thread, then share immutable geometry between cars.
// This fixes the fracture pattern at load time. For an exact impact use shatterPane.
struct PreparedPane { GlassPane pane; std::vector<Shard> shards; };
using GlassSet = std::vector<PreparedPane>;
std::shared_ptr<const GlassSet> prepareGlass(const VehicleMesh& m, const ShatterOptions& o = ShatterOptions());
class GlassState {
public:
    explicit GlassState(std::shared_ptr<const GlassSet> prepared);
    // Returns geometry once per pane. Hide the matching intact triangle ranges
    // in this instance and activate the pre-uploaded shard draws on the engine side.
    const PreparedPane* breakPane(size_t index);
    bool intact(size_t index) const;
    void reset();
private:
    std::shared_ptr<const GlassSet> panes;
    std::vector<uint8_t> broken;
};

void refinePanels(VehicleMesh& m, float maxEdge);      // dentable panels, including wings and bumper covers, excluding trim

}  // namespace vg
