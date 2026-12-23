// vk_detail.h - fine surface detail that geometry does not carry: leather grain, cloth, carpet, soft dash skin, tyre
// sidewall and tread, turned and drilled brake discs, 2x2 twill carbon fibre. The patterns are computed (no image files, nothing copied) and
// repeat without a seam. The editor preview, the .glb export and a game all use the same ones:
//   detailKind(material)      which pattern a material wears (DK_NONE: smooth)
//   detailTexture(kind)       the pattern; bake it to BC5 / BC7 or upload it as it is
//   applyDetailUVs(mesh)      replaces the uv (region id by default) with texture coordinates for those patterns
#pragma once
#include "vehgen.h"

namespace vg {

enum DetailKind : int { DK_NONE, DK_LEATHER, DK_CLOTH, DK_CARPET, DK_SOFT, DK_TYRE, DK_DISC, DK_CARBON, DK_COUNT };

struct DetailTexture {
    int size = 0;                      // square, a power of two
    std::vector<uint8_t> px;           // RGBA8, linear: normal x, normal y (tangent space, +y up the v axis), roughness factor, occlusion
};
int detailKind(const Material& m);
float detailTile(int kind);            // metres per repeat (flat kinds); round kinds repeat detailTurns() times per turn
int detailTurns(int kind);             // 0: a flat kind, laid on by the main direction of the normal
const DetailTexture& detailTexture(int kind);   // made on first use (about 20 ms each), thread safe

// Round kinds: v runs over the part's own section. out = inner radius, outer radius, x min, x max of the submesh.
void detailSection(const Part& p, const Submesh& s, float out[4]);
void applyDetailUVs(VehicleMesh& m);   // flat kinds: box projection in the part's rest pose; may add vertices at seams

}  // namespace vg
