// vg_body.h - internal: body layout + body surface generation
#pragma once
#include "vg_build.h"

namespace vg {

struct Layout {
    float L, W, H, hw, gc, WB, xF, xR;
    float rimR, tireW, sidewall, Rw, zW, yW, Ra;
    float xN, xT, capF, capR, nF, nR;
    float zBelt0, rise;
    float xHF, xC, xRF, xRR, xDK, xTT;
    float zHoodF, zCowl, zRR, zDeck, zTail, zBotN, zBotT, zcF, zcR;
    bool hatch, fourDoor;
    float zBelt(float x) const { return zBelt0 - rise * (x / (L * 0.5f)) * 0.5f; }
};
Layout computeLayout(const Spec& s);

// Sampled longitudinal profile (filled by buildBody)
struct Profile {
    int n = 0; float x0 = 0, dx = 0;
    std::vector<float> zt, zb, w, cw;
    float at(const std::vector<float>& a, float x) const;
};

struct BodyInfo {
    Grid grid;           // final body surface (right half), useful for attaching parts
    Profile prof;
    // attach points (internal frame, right side)
    V3 mirrorBase, mirrorN;
    float doorF0, doorF1, doorR0, doorR1, zSill, zDoorHandle;
    float zFaceTop, zFaceBot;      // front fascia usable band
    float zTailTop, zTailBot;
    V3 exhaustL, exhaustR;         // right-side exhaust centre(s)
    float cowlX, cowlZ, wsTopX, wsTopZ;
    float roofRearX, roofZ;
    float deckX, deckZ;
    bool ok = true;
    // returns outermost (max y) point on the side at station x and height z
    bool sidePoint(float x, float z, V3& p, V3& n) const;
    // returns top-centre-ish point at station x and lateral y (searches C segment)
    bool topPoint(float x, float y, V3& p, V3& n) const;
};

void buildBody(Builder& B, const Spec& s, const Layout& L, int lod, BodyInfo& info);

} // namespace vg
