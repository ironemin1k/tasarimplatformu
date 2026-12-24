// vk_taillamp.h - tail lamps made to measure: drawn on the skin of the tail itself, so they fill their corner, wrap round
// it and stay flush on every car. A lamp that crosses the gap of a tailgate is split there and its inner half opens with it.
// Engine coordinates: +X left, +Y up, +Z forward, metres.
#pragma once
#include "vehgen.h"
#include "vk_panels.h"
#include "vk_drawing.h"

namespace vg {

int tailLampCount();
const char* tailLampName(int i);
// Generated lamps: kinds from tailLampGenFirst() on, tailLampGenStyles() families of tailLampGenPerStyle() each, drawn
// from the kind alone (the recipe still stores one byte). tailLampName() names them too.
int tailLampGenFirst();
int tailLampGenStyles();
int tailLampGenPerStyle();
const char* tailLampGenStyleName(int style);
int tailLampGenKind(int style, int variant);
bool tailLampIsGenerated(int kind);
std::vector<Material> tailLampMaterials();
const char* tailLampTrimName(int i);           // 0..5: the lamp's own, gloss black, chrome, gun metal, carbon, body colour
const char* tailLampLensName(int i);           // 0..4: the lamp's own, red, smoked red, smoke, clear      // appended to the car's materials, the parts count from matBase

struct TailLampFit {
    const EndGuide* tail = nullptr;             // skin of the tail
    float yLow = 0;                             // upper edge of the bumper: the lamps stay above it
    float gateX = 0;                            // half width of a tailgate that reaches down the tail (0: none)
    bool bed = false;                           // pickup: only the posts beside the tailgate
    float size = 0, x = 0, y = 0;               // sliders -1..1
    int lod = 0, matBase = 0;
    int trim = 0, lens = 0;                     // finish: 0 the lamp's own (see tailLampTrimName / tailLampLensName)
};
// left and right lamps; PK_TRUNK marks the pieces that open with the tailgate
std::vector<Part> buildTailLamps(int kind, const TailLampFit& fit, const TailDesign* own = nullptr);      // own: drawn for this car
// test counters since start: lamps whose chamber the lid's shut line would have cut, and how many of them moved clear
void tailSeamStats(int& cut, int& moved);

}  // namespace vg
