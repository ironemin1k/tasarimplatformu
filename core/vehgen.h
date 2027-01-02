// vehgen.h - Valtorre Araç Stüdyosu çekirdeği (public API), sürüm 5
//
// Araçlar tools/blender_gen/ ile analitik yüzeyden üretilmiş parça kütüphanesinden (.vkit v3)
// birleştirilir: 9 ana gövde arketipi + yüzeye uyumlu (conformal bay) modüler parçalar
// (tamponlar, stoplar, kaput havalandırma/scoop, spoyler, aynalar, jantlar). Farlar (vk_lamp) ve ızgaralar
// (vk_grille) çalışma anında kurulur ve burun sacına gerçekten kesilerek takılır (vk_lampfit).
// Kullanıcının aracı ~90 baytlık bir tarif (.vveh v5; kendi farı varsa +100-250 bayt) olarak saklanır.
// Kendi kendini ayarlayan otomotiv kısıt çözücüsü (kaput-çamurluk kilidi, otomatik iz genişliği,
// çamurluk/davlumbaz koruması ve çakışmasız ön/arka yüz yuva yerleşimi) tüm sürgü kombinasyonlarında
// katlanma, çatlak ve iç içe geçmeyi matematiksel olarak engeller.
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
    MF_SCREEN = 1024, MF_NAPPA = 2048, MF_AGED = 4096,     // leather: smooth, creased with age (vk_detail)
    MF_CUT = 8192       // tyre: its grooves are cut in the mesh, the pattern leaves them out (vk_detail)
};
// What the recipe may recolour
enum MatRole : int {
    R_NONE, R_PAINT, R_RIM, R_RIM_ACCENT, R_CALIPER, R_BRIGHT, R_GLASS, R_LEATHER, R_INT_TRIM, R_BODY_TRIM, R_PAINT2, R_ROLE_COUNT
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

enum PartKind : int {
    PK_STATIC, PK_DOOR, PK_HOOD, PK_TRUNK, PK_WHEEL_ROT, PK_WHEEL_FIXED,
    // moved by the car itself while it drives, see vk_motion.h. A program that does not know them draws them as they stand
    PK_STEER, PK_NEEDLE, PK_PEDAL, PK_WIPER,      // turn about pivot and axis; openAngle: full scale, pedal pressed, blade at the other end
    PK_LINK, PK_SPRING                            // behind the wheels: from pivot on the body to pivot + axis on the hub; a spring gets longer and shorter
};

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
    std::vector<float> restPos;       // xyz per vertex before shaping (GenOptions::keepRest only)
};

inline bool cabinPart(const std::string& name) { return name.rfind("Interior", 0) == 0; }      // "Interior" and what moves in it ("Interior_Steering", ...)
inline bool axlePart(const Part& p) { return p.kind == PK_LINK || p.kind == PK_SPRING; }

struct WheelInstance { float pos[3]; bool leftSide; bool front; };
struct Screen { std::string name; float centre[3], right[3], up[3], size[2]; };      // a lit display in the cabin, as the driver sees it: a program that wants live pictures lays its own over it
struct Socket { std::string name; float pos[3]; };   // exhaust, lights, camera, centre of mass...

// Something between body and wheel (kind PK_LINK or PK_SPRING): it runs from a on the car to b. ka, kb: how much of the wheel's way that end goes along
// (0 on the body, 1 on the hub, between: on an arm). wheel2: the wheel that end a belongs to, for an axle from one wheel to the other. steers: the
// ends that go with the wheel also turn about `about` with it; with ka = kb = 1 the whole part does (the upright).
struct Link { std::string part; int wheel = 0, wheel2 = -1; float a[3], b[3]; float ka = 0, kb = 1; bool stretch = false, steers = false; float about[3] = {}; };

struct VehicleMesh {
    std::vector<Material> materials;
    std::vector<Part> parts;             // body-attached parts (body, doors, hood, modular parts, ...)
    std::vector<Part> wheel;             // front wheel at origin (right side): rotating + fixed parts
    std::vector<Part> wheelRear;         // rear wheel (may differ in size)
    WheelInstance wheels[4];
    float wheelRadius = 0, wheelRadiusRear = 0;
    float bmin[3], bmax[3];
    std::vector<Socket> sockets;
    std::vector<Screen> screens;
    bool electric = false;               // no combustion engine
    std::vector<Link> links;             // suspension and drive shafts: how the parts named here follow the wheels (vk_motion)
    float curbMassKg = 0;              // runtime recipe estimate, independent of render detail (0 = unspecified)
    size_t triangleCount() const;
    size_t vertexCount() const;
};

// ---------------------------------------------------------------- modular slots & part library (.vkit)
enum ModSlot : int {
    MS_HEADLAMP = 0,   // Far tasarımı
    MS_GRILLE,         // Ön ızgara tasarımı
    MS_BUMPER_F,       // Ön tampon / splitter tasarımı
    MS_BUMPER_R,       // Arka tampon / difüzör tasarımı
    MS_TAILLAMP,       // Stop lambası tasarımı
    MS_HOOD,           // Kaput havalandırma / scoop (0 = Düz)
    MS_SPOILER,        // Arka spoyler / kanat (0 = Yok)
    MS_MIRROR,         // Yan ayna tasarımı
    MS_COUNT
};

struct Kit;   // opaque; holds the compressed library, decodes bodies and modules on demand
std::shared_ptr<Kit> loadKit(const uint8_t* data, size_t size, std::string* err = nullptr);
std::shared_ptr<Kit> loadKitFile(const char* path, std::string* err = nullptr);
int kitBodyCount(const Kit& k);
const char* kitBodyName(const Kit& k, int i);        // "Sferza"
const char* kitBodyDesc(const Kit& k, int i);
int kitWheelCount(const Kit& k);
const char* kitWheelName(const Kit& k, int i);
int kitModCount(const Kit& k, int slot);
const char* kitModName(const Kit& k, int slot, int i);
int modSlotParam(int slot);                          // ModSlot -> ParamId
int paramModSlot(int param);                         // ParamId -> ModSlot (-1 if not a modular slot)
size_t kitByteSize(const Kit& k);

// ---------------------------------------------------------------- recipe (.vveh)
// NOTE: All discrete choices and colour parameters MUST precede P_REGION_FIRST;
// everything from P_REGION_FIRST..P_REGION_END-1 is a continuous [-1, 1] shaping/layout slider.
enum ParamId : int {
    P_BODY,                                         // which body archetype from the kit
    P_FRONT_OH, P_REAR_OH, P_WHEELBASE, P_WIDTH, P_ROOF, P_RIDE,   // global proportions
    P_WHEEL, P_WHEEL_SIZE, P_TRACK,                 // wheels
    P_PAINT_R, P_PAINT_G, P_PAINT_B, P_FINISH,      // paint
    P_RIM_COLOR, P_CALIPER, P_BRIGHT, P_GLASS_TINT, P_INTERIOR,
    P_BODY_TRIM,                                    // lower cladding / aero trim finish
    // modular part choices (v4): conformal bay-fitted 3D modules from the kit
    P_HEADLAMP, P_GRILLE, P_BUMPER_F, P_BUMPER_R,
    P_TAILLAMP, P_HOOD_MOD, P_SPOILER, P_MIRROR,
    // region & silhouette shaping + conformal fascia layout sliders ([-1, 1], 0 = factory):
    P_NOSE_H, P_NOSE_W, P_NOSE_RAKE, P_HOOD_H, P_HOOD_DOME,
    P_WS_RAKE, P_RW_RAKE, P_ROOF_CROWN, P_TUMBLE,
    P_SHOULDER, P_SCULPT, P_SILL, P_FLARE_F, P_FLARE_R,
    P_DECK_H, P_TAIL_W, P_TAIL_RAKE, P_TAIL_LIFT,
    P_DASH_AXLE, P_ROOFLINE, P_RAKE, P_PLAN_TAPER,
    P_HEAD_Y, P_HEAD_SIZE, P_HEAD_X, P_HEAD_SLANT,
    P_GRILLE_W, P_GRILLE_H, P_GRILLE_Y,
    P_TAILL_Y, P_TAILL_SIZE, P_TAILL_X,
    // runtime generated bodies only (v6): the body style as a free choice and the wider shape vocabulary
    P_STYLE,                                        // 0 = the archetype's own style
    P_DOORS,                                        // 0 = the style's own door count
    P_TWOTONE,                                      // the second colour above the belt line
    P_PAINT2_R, P_PAINT2_G, P_PAINT2_B,
    P_TYRE_D, P_TYRE_W,                             // tyre diameter and width
    P_BOX, P_FENDER_F, P_FENDER_R, P_BELT, P_DECK_LEN, P_NOSE_CURVE, P_TAIL_CURVE,
    // bumpers of runtime generated bodies
    P_BUMPER_KIND,                                  // 0 as the design and style want it, 1 one-piece cover, 2 separate bar
    P_INTAKE, P_DIFFUSER,                           // size of the openings in the front and rear bumper
    P_PLATE,                                        // number plates
    P_CREASE, P_SWAGE,                              // sharp lines of the flank: under the shoulder, over the sill
    P_ARCH_SPREAD, P_ARCH_LIP,                      // how far the flares blend into the flank, and the rolled lip around the wheel
    P_CPILLAR, P_DLO_KICK,                          // thickness of the rear pillar and the lean of the window's rear edge
    P_NOSE_DROP, P_CHIN,                            // the bonnet dives late to a low nose; how far the bumper tucks in below
    P_SIDE_INTAKE,                                  // air intake in the flank ahead of the rear wheels
    P_WINDOW_TRIM,                                  // moulding around the side windows: black, bright, body colour
    P_ENGINE,                                       // what stands in the engine bay (0 = what suits the car)
    P_NOSE_EDGE,                                    // edge between bonnet and front face: soft roll .. tight fold with lamps and grille right under it
    P_FACE, P_HOOD_LINE,                            // worked bumper faces; sharp lines over the bonnet
    P_SKIRT, P_ARCH_TRIM, P_SIDE_STRIP,             // add-on trim of the flank: skirts, wheel arch covers, strips
    P_FENDER_VENT, P_ROOF_RACK, P_SPARE,            // outlet behind the front wheel, roof rails, spare wheel on the tailgate
    P_NOSE_FORM,                                    // the whole nose's build: beak, shark, arrow, blunt, bubble, low
    P_CABIN,                                        // layout of the interior (0 = what suits the body)
    P_SIDE_FORM, P_SIDE_DEPTH,                      // how the flanks are pressed: creases, channels, panels; and how deep
    P_FORM, P_FORM_B, P_FORM_MIX,                                         // the drawn form the body starts from (0 = proportions of the style alone)
    P_TAIL_TRIM, P_TAIL_LENS,                       // tail lamp finish: frame and tray, lens tint (0 = the lamp's own)
    P_PAGE,                                         // the drawn car it starts from (vk_pages; 0 = none, all from the tables)
    P_HAND,                                         // a car drawn by hand from its surfaces up (vk_net): 1 Levriero, 2.. the pages of vk_hand; colours and finishes apply, shaping sliders do not (0 = none)
    P_COUNT,
    P_REGION_FIRST = P_NOSE_H, P_REGION_END = P_STYLE, P_REGION_COUNT = P_REGION_END - P_NOSE_H
};
struct ParamInfo {
    const char* id;        // stable ascii id
    const char* label;     // Türkçe etiket
    const char* group;
    float minV, maxV, defV;
    int enumCount;         // >0 -> fixed enum; <0 -> kit-defined list (-1 body, -2 wheel, -(10+slot) mod)
    const char* const* enumNames;
    const char* unit;
    const char* tip;
};
const ParamInfo& paramInfo(int id);
int paramCount();

struct Drawing;
struct Spec {
    uint8_t q[P_COUNT];
    char name[32];
    std::shared_ptr<const Drawing> drawing;   // lines, grille, bumpers and lamps drawn for this very car (vk_drawing.h); null: all from the numbers
    std::vector<uint8_t> lamp;  // the car's own headlamp (.vfar bytes, see vk_lamp.h); used when P_HEADLAMP >= kitModCount(k, MS_HEADLAMP)
    Spec();
    float get(int id) const;
    int   geti(int id) const;
    void  set(int id, float value);
    void  seti(int id, int v);
    void  setNorm(int id, float n01);
    float norm(int id) const;   // 0..1 along the slider
};
// .vveh v6 (loads v2..v5 transparently with new params at factory defaults)
std::vector<uint8_t> saveSpec(const Spec& s);
bool loadSpec(const uint8_t* data, size_t size, Spec& out, std::string* err = nullptr);
bool saveSpecFile(const Spec& s, const char* path);
bool loadSpecFile(const char* path, Spec& out, std::string* err = nullptr);
std::string specToText(const Spec& s);

// ---------------------------------------------------------------- regions (picking + slider groups)
// Every vertex of an assembled car carries its region in uv[1] (as a float id);
// a click on the car finds the region and the editor opens its sliders + modular parts.
enum RegionId : int {
    RG_NOSE, RG_HOOD, RG_HEADLAMPS, RG_GREENHOUSE, RG_REAR_GLASS, RG_SIDES,
    RG_FENDER_F, RG_FENDER_R, RG_TAIL, RG_TAILLAMPS, RG_WHEELS, RG_INTERIOR,
    RG_COUNT
};
const char* regionName(int r);
// sliders/choices of a region (ParamId values), count in *n
const int* regionParams(int r, int* n);
// region of a parameter (-1 for colours and choices that are not tied to a place)
int paramRegion(int param);
// mark the vertices of region r in uv[0] (1 inside, 0 outside) for highlighting
void markRegion(VehicleMesh& m, int r);
// the combined slider scale used for the last assembly of this spec (1 = no scaling)
float shapeScale(const Kit& kit, const Spec& s);
// combined stretch of the region sliders before scaling (0 = factory; scaled down above 0.7)
float shapeStretch(const Kit& kit, const Spec& s);
// how far (m) a region slider moves the body at full travel on this spec's body
float shapeTravel(const Kit& kit, const Spec& s, int param);

// colour palettes used by enum params
int paletteCount(int param);                         // P_RIM_COLOR, P_CALIPER, P_INTERIOR, P_BODY_TRIM
const char* paletteName(int param, int i);
void paletteColor(int param, int i, float srgb[3]);
int finishCount();
const char* finishName(int i);

// factory look of each body (paint, wheels, default matched modules) as a recipe
Spec factorySpec(const Kit& k, int body);

// Drawn body forms (P_FORM). Every form has its own side view, plan, nose, tail and glasshouse; the sliders move them.
int formCount();                                     // including 0, "none"
const char* const* formNames();
int formStyle(int form);                             // P_STYLE value the form is built as

// The drawn cars (P_PAGE), 0 = none. pageSpec turns a recipe into the page's car; colours it leaves out stay.
int pageCount();
const char* const* pageNames();
bool pageSpec(int page, Spec& s);
// Cars drawn surface by surface (P_HAND), 0 = none. handSpec makes a recipe that car in its own colours.
int handCount();
const char* const* handNames();
const char* handKind(int hand);                      // what kind of car it is: "Uzun kaputlu GT, V12"
bool handSpec(int hand, Spec& s);

// Runtime body catalog. Indices are zero based. A negative index selects a class by seed.
int designCount();
const char* designName(int index);
Spec designSpec(const Kit& kit, int index);
Spec randomSpec(const Kit& kit, uint32_t seed, int index = -1);

// Overall dimensions in metres (0 = leave as it is). fitDimensions moves the proportion sliders of a runtime generated
// car until its body measures them; returns what the car measures afterwards. Sliders at their stop or a style whose
// proportions do not allow a size leave a difference: compare the result with the request.
struct Dimensions {
    float length = 0, width = 0, height = 0, wheelbase = 0, frontOverhang = 0;
    float tyreFront = 0, tyreRear = 0;      // tyre diameters
};
Dimensions measureDimensions(const Kit& k, const Spec& s);
Dimensions fitDimensions(const Kit& k, Spec& s, const Dimensions& want);

// ---------------------------------------------------------------- assembly
struct GenOptions {
    int lod = 0;              // 0 = en detaylı, 3 = en hafif
    bool interior = true;
    bool underbody = true;
    // region sliders and proportions bend the body; triangles that would be bent more than
    // this (chord error, metres, at LOD0; doubled per level) are split so a flat triangle
    // never cuts through its neighbour. 0 = no splitting.
    float refineTol = 0.00015f;
    std::string* lampError = nullptr;   // set when the headlamp could not be mounted (the car is then built without it)
    bool keepRest = false;    // tests: fill Part::restPos with the factory position of every vertex
    bool runtimeBody = false; // build the body from its recipe at runtime (vk_bodygen) instead of the kit's baked body
    // runtime bodies (VG_RECIPE): generate from this spec's recipe and bend the difference to the built spec on, as
    // the kit bodies are bent. The editor passes the spec from before a slider drag: every frame of the drag reuses
    // one generated body and its lamp cut, and the exact body is generated once the slider is let go.
    const Spec* recipeBase = nullptr;
    bool plateLetters = true;             // raised letters on the number plates; off for a game that prints its own
};
VehicleMesh assemble(const Kit& kit, const Spec& s, const GenOptions& opt = GenOptions());
void recolourFor(std::vector<Material>& mats, const Spec& s);      // the recipe's colours and finishes on a mesh built another way
void clearAssembleCache();   // drops the cut sheets assemble keeps between builds (memory, tests)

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
