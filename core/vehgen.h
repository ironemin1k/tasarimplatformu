// vehgen.h - Valtorre Araç Stüdyosu çekirdeği (public API), sürüm 2
//
// Araçlar Blender'da kurulmuş parça kütüphanesinden (.vkit) birleştirilir:
// gövde kabuğu, camlar ve çıtaları, far/stop üniteleri, kapılar, kokpit,
// tekerlekler ayrı ve temiz parçalar olarak kütüphanede durur. Kullanıcının
// bir aracı ~40 baytlık bir tarif (.vveh) olarak saklanır: hangi gövde,
// oranlar (uzunluk, dingil, genişlik, tavan, yerden yükseklik), hangi jant,
// renkler. Oranlar tüm araca tek bir yumuşak ve tersinir bükme olarak
// uygulanır; bu bükme parçaları birbirinin içine sokamaz.
//
// Bağımlılık yok (kütüphane okuyucu için meshoptimizer'ın çözücüsü dahil),
// C++17. Koordinatlar: metre, +Y yukarı, araç +Z yönüne bakar, sol taraf +X
// (sağ taraf -X). Üçgenler önden bakınca saat yönünün tersine (CCW).
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace vg {

// ---------------------------------------------------------------- mesh output
enum MatFlag : uint32_t {
    MF_TRANSPARENT = 1, MF_EMISSIVE = 2, MF_LIGHT_HEAD = 4, MF_LIGHT_DRL = 8, MF_LIGHT_TAIL = 16,
    MF_LIGHT_BRAKE = 32, MF_LIGHT_INDICATOR = 64, MF_PAINT = 128, MF_FLAKES = 256, MF_LIGHT_REVERSE = 512,
    MF_SCREEN = 1024
};
// What the recipe may recolour
enum MatRole : int {
    R_NONE, R_PAINT, R_RIM, R_RIM_ACCENT, R_CALIPER, R_BRIGHT, R_GLASS, R_LEATHER, R_INT_TRIM, R_ROLE_COUNT
};
struct Material {
    std::string name;
    float base[3];         // linear
    float metallic, roughness;
    float clearcoat, clearcoatRoughness;
    float flakes;          // 0..1 metallic flake strength (shader hint)
    float opacity;         // 1 = opaque
    float emissive[3];     // linear colour, multiplied by emissiveStrength when the light is on
    float emissiveStrength;
    uint32_t flags;
    int role;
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
    float pivot[3] = {0, 0, 0};       // hinge point (doors/hood/trunk)
    float axis[3] = {0, 1, 0};        // hinge axis
    float openAngle = 0;              // radians to fully open (sign included)
};

struct WheelInstance { float pos[3]; bool leftSide; bool front; };
struct Socket { std::string name; float pos[3]; };   // exhaust, lights, camera, centre of mass...

struct VehicleMesh {
    std::vector<Material> materials;
    std::vector<Part> parts;             // body-attached parts (body, doors, hood, ...)
    std::vector<Part> wheel;             // front wheel at origin (right side): rotating + fixed parts
    std::vector<Part> wheelRear;         // rear wheel (may differ in size)
    WheelInstance wheels[4];
    float wheelRadius = 0, wheelRadiusRear = 0;
    float bmin[3], bmax[3];
    std::vector<Socket> sockets;
    size_t triangleCount() const;
    size_t vertexCount() const;
};

// ---------------------------------------------------------------- part library (.vkit)
struct Kit;   // opaque; holds the compressed library, decodes a body on demand
std::shared_ptr<Kit> loadKit(const uint8_t* data, size_t size, std::string* err = nullptr);
std::shared_ptr<Kit> loadKitFile(const char* path, std::string* err = nullptr);
int kitBodyCount(const Kit& k);
const char* kitBodyName(const Kit& k, int i);        // "Sferza"
const char* kitBodyDesc(const Kit& k, int i);
int kitWheelCount(const Kit& k);
const char* kitWheelName(const Kit& k, int i);
size_t kitByteSize(const Kit& k);

// ---------------------------------------------------------------- recipe (.vveh)
enum ParamId : int {
    P_BODY,                                         // which body from the kit
    P_FRONT_OH, P_REAR_OH, P_WHEELBASE, P_WIDTH, P_ROOF, P_RIDE,   // proportions
    P_WHEEL, P_WHEEL_SIZE, P_TRACK,                 // wheels
    P_PAINT_R, P_PAINT_G, P_PAINT_B, P_FINISH,      // paint
    P_RIM_COLOR, P_CALIPER, P_BRIGHT, P_GLASS_TINT, P_INTERIOR,
    P_COUNT
};
struct ParamInfo {
    const char* id;        // stable ascii id
    const char* label;     // Türkçe etiket
    const char* group;
    float minV, maxV, defV;
    int enumCount;         // >0 -> discrete choice (enumNames may be null for kit-defined lists)
    const char* const* enumNames;
    const char* unit;
    const char* tip;
};
const ParamInfo& paramInfo(int id);
int paramCount();

struct Spec {
    uint8_t q[P_COUNT];
    char name[32];
    Spec();
    float get(int id) const;
    int   geti(int id) const;
    void  set(int id, float value);
    void  seti(int id, int v);
    void  setNorm(int id, float n01);
    float norm(int id) const { return q[id] / 255.f; }
};
// .vveh v2: "VVEH", ver=2, count, q[count], nameLen, name, crc16
std::vector<uint8_t> saveSpec(const Spec& s);
bool loadSpec(const uint8_t* data, size_t size, Spec& out, std::string* err = nullptr);
bool saveSpecFile(const Spec& s, const char* path);
bool loadSpecFile(const char* path, Spec& out, std::string* err = nullptr);
std::string specToText(const Spec& s);

// colour palettes used by enum params
int paletteCount(int param);                         // P_RIM_COLOR, P_CALIPER, P_INTERIOR
const char* paletteName(int param, int i);
void paletteColor(int param, int i, float srgb[3]);
int finishCount();
const char* finishName(int i);

// factory look of each body (paint, wheels) as a recipe
Spec factorySpec(const Kit& k, int body);

// ---------------------------------------------------------------- assembly
struct GenOptions {
    int lod = 0;              // 0 = en detaylı, 3 = en hafif
    bool interior = true;
    bool underbody = true;
};
VehicleMesh assemble(const Kit& kit, const Spec& s, const GenOptions& opt = GenOptions());

// Engine convenience: merge everything (wheels expanded) into one buffer
// with per-material submeshes.
Part flatten(const VehicleMesh& m, bool includeWheels = true);

// Baked mesh (.vmesh): quantized + compressed, if the game prefers not to
// ship the kit. glTF 2.0 binary for Blender etc.
std::vector<uint8_t> bakeVMesh(const VehicleMesh& m);
bool loadVMesh(const uint8_t* data, size_t size, VehicleMesh& out, std::string* err = nullptr);
std::vector<uint8_t> buildGLB(const VehicleMesh& m);
bool writeGLB(const VehicleMesh& m, const char* path, std::string* err = nullptr);

// shared helpers
std::vector<uint8_t> lzCompress(const std::vector<uint8_t>& in);
bool lzDecompress(const uint8_t* in, size_t n, std::vector<uint8_t>& out, size_t expect);

}  // namespace vg
