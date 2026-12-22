// vk_damage.h - everything a game needs to take a generated car apart. The damage itself (what breaks when, how far a
// panel bends) belongs to the engine; this file only prepares the pieces:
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
};
std::vector<DamagePiece> buildDamage(const VehicleMesh& m, const DamageOptions& o = DamageOptions());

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
};
struct Shard { Part mesh; float center[3]; float area = 0, mass = 0; };   // mesh: closed, same materials as the car
std::vector<Shard> shatterPane(const VehicleMesh& m, const GlassPane& p, const ShatterOptions& o = ShatterOptions());
void removePane(VehicleMesh& m, const GlassPane& p);   // takes the whole window out; indices keep their place, so other panes stay valid

void refinePanels(VehicleMesh& m, float maxEdge);      // body panels only: shell, doors, bonnet, boot, bumpers

}  // namespace vg
