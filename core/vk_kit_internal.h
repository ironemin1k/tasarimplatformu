// vk_kit_internal.h - in-memory kit structures shared by the kit reader / assembler (vk_kit.cpp) and the runtime
// body generator (vk_bodygen.cpp). Not part of the public API.
#pragma once
#include "vehgen.h"
#include "vk_format.h"
#include "vk_panels.h"
#include <memory>
#include <string>
#include <vector>

namespace vg {

// ------------------------------------------------------------------ kit structures
struct KMesh {
    uint32_t nv = 0;
    float qmin[3], qext[3];
    const uint8_t* vb = nullptr; uint32_t vbLen = 0;
    struct Lod { uint32_t ic = 0; std::vector<Submesh> subs; const uint8_t* ib = nullptr; uint32_t ibLen = 0; };
    std::vector<Lod> lods;
};
struct KPart {
    std::string name;
    int kind = 0, category = 0;
    float pivot[3], axis[3], openAngle = 0;
    KMesh mesh;
    std::shared_ptr<const Part> decoded;   // runtime generated bodies: the mesh itself (one LOD), used instead of `mesh`
};
struct KBody {
    std::string name, desc;
    float anchors[A_COUNT];
    float hubs[4][3];
    float tyreR[2], tyreW[2], rimR[2], rimX0[2], rimX1[2];
    uint8_t factory[P_COUNT];
    bool hasShape = false;
    bool hasBays = false;
    BayPatch bays[BAY_COUNT];
    BayPatch wideGrille;             // the grille bay across the whole nose, for a grille that hides the lamps (runtime bodies)
    mutable std::vector<float> shapeL;
    std::vector<Material> mats;
    std::vector<Socket> sockets; std::vector<Screen> screens;
    std::vector<KPart> parts;
    uint64_t genKey = 0;                   // runtime generated bodies: hash of the recipe (0 = from the kit)
    bool recipeShaped = false;             // the shape sliders are already in the generated geometry: assemble must not bend it again
    float curbMassKg = 0;                  // runtime only, not part of .vkit
    EndGuide endF, endR;                   // skin of the nose and tail (generated bodies only)
    PanelSeams seams;                      // where bumpers and fenders part from the shell (generated bodies only)
    float baked[P_COUNT] = {};             // recipeShaped: the slider values the geometry was generated with
};
struct KWheel {
    std::string name;
    float radius, x0, x1;
    std::vector<Material> mats;
    KPart rim;
    int design = -1;                       // >= 0: built at run time (vk_wheel)
};
struct KMod {
    std::string name;
    int slot = 0;
    uint8_t flags = 0;
    float refSpanU = 1.f, refSpanV = 1.f, refDepth = 0.03f;
    std::vector<Material> mats;
    std::vector<KPart> parts;
};
struct Kit {
    uint64_t cacheId = 0;    // loading a kit can reuse the address of a previous one
    std::vector<std::vector<uint8_t>> blobs;   // decompressed
    std::vector<KBody> bodies;
    std::vector<KWheel> wheels;
    std::vector<KMod> mods[MS_COUNT];
    size_t fileSize = 0;
};


// Decodes one LOD of a kit mesh (vk_kit.cpp).
bool decodeMesh(const KMesh& m, int lod, Part& out);

// Builds the body of spec `s` at runtime from its recipe (vk_bodygen.cpp); falls back to nullptr when the recipe
// cannot be generated. Generated bodies are cached by recipe and LOD.
std::shared_ptr<const KBody> generatedBody(const Kit& kit, const Spec& s, int lod, std::string* err = nullptr);
// The shape sliders that the generator turns into recipe values (proportions and P_NOSE_H..P_PLAN_TAPER).
bool recipeSlider(int param);
// Recipe values with no counterpart in the bend field: they always need a newly generated body.
bool recipeOnly(int param);
// Sliders drive the generated recipe (VG_RECIPE=0: they only bend the generated archetype, as on the kit bodies)
bool recipeSlidersEnabled();

}  // namespace vg
