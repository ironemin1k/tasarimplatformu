// vehgen.h - Valtorre Araç Stüdyosu çekirdeği (public API)
//
// Bir araç, ~100 baytlık bir "tarif" (.vveh) olarak saklanır. Aynı tarif,
// editörde ve oyunda bu kütüphaneyle bire bir aynı mesh'e dönüştürülür.
// Bağımlılık yok, C++17. Koordinatlar glTF ile aynı: metre, +Y yukarı,
// araç +Z yönüne bakar, sağ taraf -X. Üçgenler saat yönünün tersine (CCW) önden.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace vg {

// ---------------------------------------------------------------- parameters
enum ParamId : int {
    // Ölçüler
    P_LENGTH, P_WIDTH, P_HEIGHT, P_WHEELBASE, P_AXLE_SHIFT, P_CLEARANCE, P_TRACK,
    // Siluet
    P_HOOD_LEN, P_NOSE_H, P_WS_ANGLE, P_ROOF_LEN, P_ROOF_DROP, P_RW_ANGLE, P_DECK_LEN,
    P_DECK_H, P_BELT, P_BELT_RISE, P_NOSE_ROUND, P_NOSE_SHAPE, P_TAIL_ROUND, P_TAIL_SHAPE,
    // Gövde
    P_SIDE_BOX, P_TUMBLE, P_ROOF_BOX, P_SHOULDER, P_FLARE, P_WAIST, P_CREASE, P_CREASE_H,
    P_ROCKER, P_HOOD_BULGE, P_DOORS, P_PILLAR_C, P_ROOF_TYPE,
    // Ön
    P_HEAD_STYLE, P_HEAD_SIZE, P_HEAD_SLANT, P_GRILLE_STYLE, P_GRILLE_SIZE, P_INTAKE, P_SPLITTER,
    // Arka
    P_TAIL_STYLE, P_TAIL_SIZE, P_EXHAUST, P_DIFFUSER, P_SPOILER,
    // Detay
    P_MIRROR, P_HANDLE, P_SIDE_VENT, P_HOOD_VENT, P_CHROME, P_CLADDING,
    // Tekerlek
    P_RIM_IN, P_TIRE_W, P_TIRE_ASPECT, P_RIM_STYLE, P_SPOKES, P_RIM_FINISH, P_CALIPER, P_BRAKE_SIZE,
    // Renk ve malzeme
    P_PAINT_R, P_PAINT_G, P_PAINT_B, P_PAINT_FINISH, P_PAINT2_R, P_PAINT2_G, P_PAINT2_B,
    P_TWO_TONE, P_TRIM, P_GLASS_TINT, P_INTERIOR,
    P_COUNT
};

struct ParamInfo {
    const char* id;        // stable ascii id (for json / scripting)
    const char* label;     // Türkçe etiket
    const char* group;     // UI group
    float minV, maxV, defV;
    int enumCount;         // >0 -> discrete choice
    const char* const* enumNames;
    const char* unit;      // "m", "°", "\"" ...
    const char* tip;       // short help text
};
const ParamInfo& paramInfo(int id);
int paramCount();

// A vehicle recipe. Values are stored quantized (8 bit per param) so that
// editor and game see bit-identical numbers.
struct Spec {
    uint8_t q[P_COUNT];
    char name[32];
    Spec();                                  // defaults
    float get(int id) const;                 // real units
    int   geti(int id) const;                // enum index
    void  set(int id, float value);          // quantizes
    void  setNorm(int id, float n01);
    float norm(int id) const { return q[id] / 255.f; }
};

// .vveh binary: "VVEH", ver, count, q[count], nameLen, name, crc16
std::vector<uint8_t> saveSpec(const Spec& s);
bool loadSpec(const uint8_t* data, size_t size, Spec& out, std::string* err = nullptr);
bool saveSpecFile(const Spec& s, const char* path);
bool loadSpecFile(const char* path, Spec& out, std::string* err = nullptr);
std::string specToText(const Spec& s);   // readable key=value list (debug / diff)

// Built-in presets (Valtorre filosu + gövde tipleri)
int presetCount();
const char* presetName(int i);
const char* presetDesc(int i);
Spec preset(int i);

// ---------------------------------------------------------------- mesh output
enum MatId : int {
    M_PAINT, M_PAINT2, M_TRIM_GLOSS, M_TRIM_MATTE, M_CHROME, M_GLASS, M_LENS_CLEAR, M_LENS_RED,
    M_LIGHT_HOUSING, M_EMIT_HEAD, M_EMIT_DRL, M_EMIT_TAIL, M_EMIT_BRAKE, M_EMIT_INDICATOR,
    M_TIRE, M_RIM, M_RIM2, M_BRAKE_DISC, M_CALIPER, M_INT_MAIN, M_INT_DARK, M_INT_ACCENT,
    M_UNDERBODY, M_GAP, M_PLATE, M_CARBON, M_EXHAUST, M_MIRROR_GLASS, M_COUNT
};
enum MatFlag : uint32_t {
    MF_TRANSPARENT = 1, MF_EMISSIVE = 2, MF_LIGHT_HEAD = 4, MF_LIGHT_DRL = 8, MF_LIGHT_TAIL = 16,
    MF_LIGHT_BRAKE = 32, MF_LIGHT_INDICATOR = 64, MF_PAINT = 128, MF_FLAKES = 256
};
struct Material {
    std::string name;
    float base[3];
    float metallic, roughness;
    float clearcoat, clearcoatRoughness;
    float flakes;          // 0..1 metallic flake strength (shader hint)
    float opacity;         // 1 = opaque
    float emissive[3];     // linear colour, multiplied by emissiveStrength when the light is on
    float emissiveStrength;
    uint32_t flags;
};

struct Vertex { float pos[3]; float nrm[3]; float uv[2]; };

enum PartKind : int { PK_STATIC, PK_DOOR, PK_HOOD, PK_TRUNK, PK_WHEEL_ROT, PK_WHEEL_FIXED };

struct Submesh { int material; uint32_t firstIndex, indexCount; };

struct Part {
    std::string name;
    int kind = PK_STATIC;
    std::vector<Vertex> verts;
    std::vector<uint32_t> indices;
    std::vector<Submesh> submeshes;   // sorted by material
    float pivot[3] = {0, 0, 0};       // hinge point (doors/hood/trunk) or wheel hub
    float axis[3] = {0, 1, 0};        // hinge axis
    float openAngle = 0;              // radians to fully open
};

struct WheelInstance { float pos[3]; bool leftSide; bool front; };

struct VehicleMesh {
    std::vector<Material> materials;     // indexed by MatId
    std::vector<Part> parts;             // body-attached parts (body, doors, hood, ...)
    std::vector<Part> wheel;             // wheel template at origin (right side): rotating + fixed parts
    WheelInstance wheels[4];
    float wheelRadius = 0;
    float bmin[3], bmax[3];
    size_t triangleCount() const;
    size_t vertexCount() const;
};

struct GenOptions {
    int lod = 0;              // 0 = en detaylı, 3 = en hafif
    bool interior = true;
    bool underbody = true;
};

VehicleMesh generate(const Spec& s, const GenOptions& opt = GenOptions());

// Engine convenience: merge everything (wheels expanded) into one buffer
// with per-material submeshes. Parts keep their own transforms = identity.
Part flatten(const VehicleMesh& m, bool includeWheels = true);

// ---------------------------------------------------------------- exporters
// Baked fallback format (.vmesh): quantized positions/normals/uvs, LZ-free.
std::vector<uint8_t> bakeVMesh(const VehicleMesh& m);
bool loadVMesh(const uint8_t* data, size_t size, VehicleMesh& out, std::string* err = nullptr);
std::vector<uint8_t> buildGLB(const VehicleMesh& m);
bool writeGLB(const VehicleMesh& m, const char* path, std::string* err = nullptr);

} // namespace vg
