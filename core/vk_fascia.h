// vk_fascia.h - designs of the front and rear bumper covers: internal to the core
//
// A design is a set of real openings cut into the cover (intakes, fog lamps, exhausts, diffuser), trim areas with a
// sharp border, and parts that follow the skin (lip, splitter, rub strip, skid plate, number plate). Everything is laid
// out in the free height between the lower edge and the grille / lamps of the car it is fitted to, so a design suits
// any nose. Rear covers are handled in a frame turned by 180 degrees: both ends face +Z here.
#pragma once
#include "vk_lampfit.h"
#include "vk_panels.h"
#include "vk_drawing.h"

namespace vg {

int fasciaCount(bool rear);
const char* fasciaName(bool rear, int i);
int fasciaBand(int i);                       // the design wants: 0 one-piece cover, 1 separate bar, -1 as the body style
std::vector<Material> fasciaMaterials();

struct FasciaFit {
    const EndGuide* guide = nullptr;
    float yTopCentre = 0, yTopSide = 0;      // openings end below these heights
    float grilleHalf = 0;                    // half width of what hangs down in the middle
    float yLamp = 0;                         // lower edge of the lamps, 0 none: the housing stands right behind the sheet there, nothing is pressed in
    float yCover = 0;                        // top edge of the cover in the middle
    float archEnd = 0;                       // wheel opening end, in the cover's forward-facing frame
    float work = 0.5f;                       // how strongly the cover is pressed into shape, 0 plain .. 1
    float size = 0;                          // slider -1..1: larger or smaller openings
    std::vector<std::array<float, 5>> behind; // what stands behind the cover: x0, x1, y0, y1 and how far forward it reaches
    bool plate = false, letters = true;      // letters: raised ones on the plate
    const FasciaDesign* own = nullptr;       // the car's own drawing of this end
    int lod = 0;
};
// false: the openings could not be cut (the cover is then left closed)
// cuts the design into `cover` and appends its parts; pipes: ends of the exhausts (left side)
bool buildFascia(bool rear, int design, const FasciaFit& fit, Part& cover, int matBase, const PanelMats& pm, std::vector<Part>& out, std::vector<std::array<float, 3>>* pipes);
std::vector<std::string> takeLostOpenings(const FasciaDesign* own);      // openings of a drawn bumper that could not be cut since the last call (for the tests)

}  // namespace vg
