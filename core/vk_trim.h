// vk_trim.h - the small parts bolted to the finished skin: window mouldings, wipers, fuel door, emblems and lettering,
// roof strips and the aerial. Every piece is laid on the car's own surface and belongs to the panel it sits on, so it opens
// and breaks off with that panel.
#pragma once
#include "vehgen.h"
#include "vk_bsurf.h"
#include "vk_bodymesh.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace vg::gen {

struct TrimChoice {
    int window = 0;      // 0 black, 1 bright, 2 none
    int skirt = 0;       // 0 by style, 1 none, 2 thin, 3 sport blade, 4 cladding, 5 tube step
    int arch = 0;        // 0 by style, 1 none, 2 narrow plastic, 3 wide flat, 4 bolted
    int strip = 0;       // 0 none, 1 rubber, 2 chrome, 3 wide cladding
    int vent = 0;        // 0 none, 1 slats, 2 chrome frame, 3 upright slot
    int rack = 0;        // 0 none, 1 rails, 2 basket
    std::string badge, letters; // the maker's mark and name, empty: Valtorre's
    double lift = 0;             // the tail's emblem stands this much prouder, over a lamp that runs across (m)
    int aerial = 0;      // 0 by style, 1 rod on the wing, 2 none
};
// Pairs of (name of the panel, geometry to add to it).
std::vector<std::pair<std::string, Part>> buildTrim(const Body& b, const HalfMesh& hm, const TrimChoice& choice, const std::function<int(const char*)>& mat, double lodScale);

// Adds src to dst; the submeshes stay one per material, in order.
void appendPart(Part& dst, const Part& src);

}  // namespace vg::gen
