// vk_detail.h - fine surface detail that geometry does not carry: leather grain, cloth, carpet, soft dash skin, tyre
// sidewall and tread, turned and drilled brake discs, 2x2 twill carbon fibre. Leather, cloth, carpet, moulded plastic and wood come from
// scanned materials (Poly Haven, CC0) that travel in the .vkit and are there once a kit is loaded; tyre, disc and carbon are computed (the
// skin of rubber and the scratches of steel on them come from scans too), and so is everything else while no scans are loaded. All of them repeat without a seam. The editor preview, the .glb export and a game use the same ones:
//   detailKind(material)      which pattern a material wears (DK_NONE: smooth)
//   detailTexture(kind)       the pattern; bake it to BC5 / BC7 or upload it as it is (ask after the kit is loaded)
//   applyDetailUVs(mesh)      replaces the uv (region id by default) with texture coordinates for those patterns
#pragma once
#include "vehgen.h"

namespace vg {

enum DetailKind : int { DK_NONE, DK_LEATHER, DK_CLOTH, DK_CARPET, DK_SOFT, DK_TYRE, DK_DISC, DK_CARBON,
                       DK_NAPPA, DK_AGED, DK_KNIT, DK_WEAVE, DK_LOOP, DK_PLASTIC, DK_BELT, DK_WALNUT, DK_BURL,
                       // what only a wreck shows: bare mill finish, painted inner sheet, raw moulded and broken plastic, castings, expanded foam, cooler fins, felt, rusty exhaust sheet, embossed foil
                       DK_MILL, DK_COAT, DK_RAW, DK_TORN, DK_CAST, DK_FOAM, DK_FIN, DK_FELT, DK_RUST, DK_FOIL,
                       DK_CERAMIC,      // carbon ceramic brake disc: bundles of short carbon fibre in every direction, silicon between them
                       DK_HOUND,        // houndstooth: four dark and four light threads each way in a 2/2 twill, the check tailors call pied-de-poule
                       DK_TREAD,        // a tyre like DK_TYRE, for one whose grooves are cut in the mesh
                       DK_PERL,         // engine turning: overlapping round spots ground into bright metal, row upon row
                       DK_COUNT };
inline bool tyreKind(int k) { return k == DK_TYRE || k == DK_TREAD; }      // v 0..0.5 sidewall, 0.5..1 tread

struct DetailTexture {
    int size = 0;                      // square, a power of two
    std::vector<uint8_t> px;           // RGBA8, linear: normal x, normal y (tangent space, +y up the v axis), roughness factor, occlusion
    int toneSize = 0;                  // scanned kinds and those of a wreck (0: none): where the material is lighter or darker than its own colour
    float slope2 = 0;                  // mean square slope of the relief: roughness to add (to alpha squared) where the relief is too fine for the screen
    std::vector<uint8_t> tone;         // RGBA8, linear: colour factor per channel, coded c = sqrt(factor / 2): base colour * 2 * c * c; a = 255
};
int detailKind(const Material& m);
float detailTile(int kind);            // metres per repeat (flat kinds); round kinds repeat detailTurns() times per turn
int detailTurns(int kind);             // 0: a flat kind, laid on by the main direction of the normal
const DetailTexture& detailTexture(int kind);   // made on first use (20 ms computed, up to 150 ms scanned), thread safe
void loadDetailScans(const uint8_t* vkit, size_t n);   // the scans at the end of a .vkit (tools/doku_hazirla.py); loadKit calls it
bool detailScanned(int kind);
// The studio's road: a scanned panorama that may travel with the materials (a game needs none of it). Decoded at every call, about a second.
struct RoadScan {
    int w = 0, h = 0; float eye = 1.6f;                // size, height of the camera that saw it
    std::vector<uint8_t> px;                           // RGB8, light x coded c = sqrt(x / (x + 1)); the sun is taken out
    float sun[3] = {}, sunLight[3] = {}, skyLight[3] = {};   // direction, light across it, light of the sky on flat ground
    float turn = 0, flip = 0;                          // u = turn + (flip ? 1 : -1) * atan2(x, z) / 2 pi
};
bool roadScan(RoadScan& r);

// Round kinds: v runs over the part's own section. out = inner radius, outer radius, x min, x max of the submesh.
void detailSection(const Part& p, const Submesh& s, float out[4]);
void detailUVs(Part& p, const std::vector<Material>& materials, int first = 0);      // one part, only what wears material number `first` or a later one
void applyDetailUVs(VehicleMesh& m);   // flat kinds: box projection in the part's rest pose; may add vertices at seams

}  // namespace vg
