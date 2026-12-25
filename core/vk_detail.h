// vk_detail.h - fine surface detail that geometry does not carry: leather grain, cloth, carpet, soft dash skin, tyre
// sidewall and tread, turned and drilled brake discs, 2x2 twill carbon fibre. Leather, cloth, carpet, moulded plastic and wood come from
// scanned materials (Poly Haven, CC0) that travel in the .vkit and are there once a kit is loaded; tyre, disc and carbon are computed, and so
// is everything else while no scans are loaded. All of them repeat without a seam. The editor preview, the .glb export and a game use the same ones:
//   detailKind(material)      which pattern a material wears (DK_NONE: smooth)
//   detailTexture(kind)       the pattern; bake it to BC5 / BC7 or upload it as it is (ask after the kit is loaded)
//   applyDetailUVs(mesh)      replaces the uv (region id by default) with texture coordinates for those patterns
#pragma once
#include "vehgen.h"

namespace vg {

enum DetailKind : int { DK_NONE, DK_LEATHER, DK_CLOTH, DK_CARPET, DK_SOFT, DK_TYRE, DK_DISC, DK_CARBON,
                       DK_NAPPA, DK_AGED, DK_KNIT, DK_WEAVE, DK_LOOP, DK_PLASTIC, DK_BELT, DK_WALNUT, DK_BURL, DK_COUNT };

struct DetailTexture {
    int size = 0;                      // square, a power of two
    std::vector<uint8_t> px;           // RGBA8, linear: normal x, normal y (tangent space, +y up the v axis), roughness factor, occlusion
    int toneSize = 0;                  // scanned kinds only (0: none): where the material is lighter or darker than its own colour
    float slope2 = 0;                  // mean square slope of the relief: roughness to add (to alpha squared) where the relief is too fine for the screen
    std::vector<uint8_t> tone;         // RGBA8, linear: colour factor per channel, coded c = sqrt(factor / 2): base colour * 2 * c * c; a = 255
};
int detailKind(const Material& m);
float detailTile(int kind);            // metres per repeat (flat kinds); round kinds repeat detailTurns() times per turn
int detailTurns(int kind);             // 0: a flat kind, laid on by the main direction of the normal
const DetailTexture& detailTexture(int kind);   // made on first use (20 ms computed, up to 150 ms scanned), thread safe
void loadDetailScans(const uint8_t* vkit, size_t n);   // the scans at the end of a .vkit (tools/doku_hazirla.py); loadKit calls it
bool detailScanned(int kind);

// Round kinds: v runs over the part's own section. out = inner radius, outer radius, x min, x max of the submesh.
void detailSection(const Part& p, const Submesh& s, float out[4]);
void applyDetailUVs(VehicleMesh& m);   // flat kinds: box projection in the part's rest pose; may add vertices at seams

}  // namespace vg
