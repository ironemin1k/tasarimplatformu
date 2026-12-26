// vk_levriero_int.h - what the files that build the Levriero share
#pragma once
#include "vk_levriero.h"
#include "vk_parts.h"

namespace vg::lev {
using namespace shop;

struct Car : Shop {
    Draft D; Net T, K, C;                       // hull, bonnet, upper body
    std::vector<int> rowT;                      // rows of the hull's features: ic kret omuz yanak karin oyuk etek alt
    int rayRow = 0;                             // row of the upper body that is the roof bow
    // lines every maker needs, on the left half
    std::vector<V> hoodEdge;                    // rim of the bonnet: middle of the nose .. screen, in space
    P2v hoodUV; std::vector<V> baseLine; P2v baseC, baseT;      // where the upper body stands on the hull: in space, on both nets
    P2v lampOut, lampIn;                        // rim of the headlamp on the hull: outer and inner side, front tip first
    P2v vent, plate, handle, door; P2v mouth, archF, archR;                    // rim of the mouth, top middle first; wheel arches, front foot first (hull)
    Skin hood, bow;                                   // the painted bow, for its lining
    std::vector<V> tailLo, tailUp;              // slot of the tail lamp, middle of the car first: lip of the hull, edge of the deck
};
void body(Car& c);
void wheels(Car& c);
void trim(Car& c);
void lamps(Car& c);
void jewels(Car& c);
void cabin(Car& c);
void bay(Car& c);
}  // namespace vg::lev
