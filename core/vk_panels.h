// vk_panels.h - bolts the nose, tail and front fenders onto the shell: internal to the core
//
// The body generator delivers the shell as one sheet (outer and inner skin). Here it is cut along seam surfaces into
// the shell, two bumper covers and two front fenders. The seams are functions of the position in the rest shape, so
// they run through the lamp openings, meet the bonnet's corner and end at the door gap and the wheel arches. Every new
// edge is hemmed inwards and a dark strip closes the view through the gap; the strip stays on the shell.
#pragma once
#include "vk_format.h"
#include <array>
#include <vector>

namespace vg {

struct PanelSeams {              // landmarks of a generated body (rest space), filled in by vk_bodygen
    bool ok = false;
    float zF = 0, archF = 0, rF = 0;      // front axle: position, arch radius, hub height
    float zR = 0, archR = 0, rR = 0;
    float zDoor = 0, xShoulder = 0;       // front door gap; half width of the shoulder there
    float hoodFront[3] = {}, hoodRear[3] = {};   // outer corners of the bonnet
    float yTrunk = 1e9f;                  // lower edge of a boot lid or tailgate that reaches down the tail
    float yTail = 0;                      // lower edge of the tail lamps
    float zTailCorner = 0;                // where the flank turns into the tail
    float yChin = 0, yNose = 0;           // lower and upper edge of the nose
    bool band = false;                    // the style wears a separate bumper bar
};
struct SeamPlan {                // the seams of one car
    bool ok = false, band = false;        // band: a separate bumper bar below the lamps (classic cars, vans, trucks)
    float y0 = 0, z0 = 0, y1 = 0, z1 = 0, y2 = 0, z2 = 0, y3 = 0, z3 = 0;   // arch, lamp (low, high), bonnet corner
    float yBand = 0;
    float ry0 = 0, rz0 = 0, ry1 = 0, rz1 = 0;   // rear: arch, corner of the tail
    PanelSeams s;
};
// `lampLoops`: opening of the left headlamp (car x/y/z points), may be empty; yLow: lowest point of lamps and grille
SeamPlan planSeams(const PanelSeams& s, const std::vector<std::vector<std::array<float, 3>>>& lampLoops, float yLow, bool band);

enum PanelId { PN_BUMPER_F, PN_BUMPER_R, PN_FENDER_L, PN_FENDER_R, PN_COUNT };
extern const char* const kPanelNames[PN_COUNT];
struct PanelMats { int paint = -1, paint2 = -1, jamb = -1, gap = -1, frame = -1; };
// takes the panels out of `body` (and the load bed of a pickup); empty parts when the seams do not apply
void splitPanels(Part& body, Part* bed, const SeamPlan& plan, const PanelMats& mats, Part out[PN_COUNT]);

}  // namespace vg
