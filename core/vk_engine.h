// vk_engine.h - what is found under the bonnet and in the boot once a panel opens or comes off: engine, ancillaries,
// strut towers, inner wings, bulkhead, and the trim of a hatchback's load space. Computed from the car's own surface.
// Engine coordinates: +X left, +Y up, +Z forward, metres.
#pragma once
#include "vehgen.h"
#include "vk_bsurf.h"
#include "vk_bodymesh.h"
#include "vk_panels.h"
#include <functional>
#include <vector>

namespace vg::gen {

void addEngineMaterials(std::vector<Material>& mats);

// The box under an opening (bonnet or boot): half width, height range, length, and where the lamps begin.
struct TubDims { bool ok = false; double xw = 0, ytop = 0, ybot = 0, za = 0, zb = 0, lx = 0, lz = 0;
    double zcap = 1e9, ysill = 1e9, back = 0; };      // rear engine: covered ahead of zcap (under the rear shelf), open to the tail above ysill
                                                 // back: how far the foot of the rear wall stands ahead of its top, clear of the pockets in the rear bumper
TubDims auxEngineTub(const Body& b, const HalfMesh& hm);      // vk_bodyaux
TubDims auxBootTub(const Body& b, const HalfMesh& hm);

// lodScale: 1 full detail .. 3.4. All inputs must outlive the call only.
Part buildEngine(const Body& b, const HalfMesh& hm, const EndGuide& rear, const PanelSeams& s, const std::function<int(const char*)>& mat, double lodScale);

}  // namespace vg::gen
