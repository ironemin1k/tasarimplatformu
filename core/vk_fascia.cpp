// vk_fascia.cpp - front and rear bumper designs (see vk_fascia.h)
#include "vk_fascia.h"
#include "vk_openings.h"
#include "vk_sculpt.h"
#include <cstring>

namespace vg {
using namespace op;
namespace {

enum Zone { Z_MID, Z_SIDE, Z_MID_M, Z_SIDE_M };      // measured in the middle zone, or in the taller one below the lamps (mirrored); _M: drawn in metres, x from the middle, y from the ground
using Hole = FasciaHole; using Strip = FasciaStrip; using Relief = FasciaRelief; using Fascia = FasciaDesign;
enum Lip { L_NONE, L_THIN, L_SPLIT, L_SKID, L_RUBBER };
std::vector<P2> quad(float x0, float x1, float y0, float y1, float in0 = 0, float in1 = 0) { return {{x0, y0}, {x1, y0}, {x1 - in1, y1}, {x0 + in0, y1}}; }
std::vector<P2> mid(float wb, float wt, float y0, float y1) { return {{-wb, y0}, {wb, y0}, {wt, y1}, {-wt, y1}}; }
const float kRound = -1;                     // a circle: c = {centre, {radius (m), 0}}

// a crease across the cover: sharp at its upper edge, under which the sheet falls back and comes out again further down
Relief brow(float x0, float y0, float x1, float y1, float depth, float len) { return {Z_MID, {{-x1, -0.10f}, {x1, -0.10f}, {x1, y1}, {x0, y0}, {-x0, y0}, {-x1, y1}}, 0.010f, depth, 0.009f, 3, y0, len, -1, x1 < 1 ? x1 : 0.f}; }
void frontReliefs(std::vector<Fascia>& D) {
    // Şehir: one calm crease that rises towards the wheels, a valance below
    D[0].relief = {brow(0.62f, 0.96f, 1.05f, 1.22f, 0.013f, 0.090f)};
    // Hiper Kanal: the whole corner is a black channel, the middle stands out between them like a keel
    D[1].relief = {{Z_SIDE, {{0.56f, -0.02f}, {1.04f, 0.00f}, {1.08f, 1.02f}, {0.86f, 0.92f}, {0.60f, 0.60f}}, 0.018f, 0.032f, 0.017f, 2, 1.06f, 0.12f, G_FRAME}};
    // Prestij Krom: wide recess behind the lower intakes, a fine line above
    D[2].relief = {{Z_SIDE, {{0.56f, 0.02f}, {1.10f, 0.05f}, {1.10f, 0.62f}, {0.60f, 0.52f}}, 0.026f, 0.017f, 0.013f, 2, 1.08f, 0.14f}, {Z_SIDE, {{0.60f, 0.76f}, {1.08f, 0.88f}, {1.08f, 0.96f}, {0.60f, 0.82f}}, 0.008f, 0.008f, 0.008f, 1, 0.60f, 0.12f}};
    // Kas: heavy brow over the mouth, lamps sunk in square corners
    D[3].relief = {brow(0.66f, 1.12f, 1.05f, 1.16f, 0.016f, 0.075f), {Z_SIDE, {{0.68f, 0.06f}, {1.08f, 0.10f}, {1.08f, 0.68f}, {0.72f, 0.68f}}, 0.022f, 0.022f, 0.013f, 2, 1.06f, 0.12f}};
    // Arazi Çeliği: a steel beam: raised centre plate, pressed ends
    D[4].relief = {{Z_MID, mid(0.52f, 0.50f, 0.02f, 1.02f), 0.020f, -0.016f, 0.014f}, {Z_SIDE, quad(0.58f, 0.90f, 0.14f, 0.92f), 0.018f, 0.013f, 0.011f}};
    // Üç Ağız GT: slim upright channels at the corners, open towards the wheel
    D[5].relief = {{Z_SIDE, {{0.68f, -0.04f}, {1.06f, 0.00f}, {1.12f, 1.02f}, {0.84f, 0.96f}}, 0.020f, 0.030f, 0.016f, 2, 1.09f, 0.13f, G_FRAME}, brow(0.60f, 1.10f, 0.80f, 1.12f, 0.011f, 0.070f)};
    // Arkadan Motorlu: one long recess for lamp line and intake
    D[6].relief = {{Z_SIDE, {{0.42f, -0.02f}, {1.10f, 0.00f}, {1.10f, 0.82f}, {0.42f, 0.80f}}, 0.026f, 0.017f, 0.012f, 2, 1.09f, 0.14f}};
    // Petek Spor: boomerang corners in black behind the honeycomb, a slash above
    D[7].relief = {{Z_SIDE, {{0.60f, -0.02f}, {1.06f, 0.00f}, {1.10f, 0.96f}, {0.93f, 0.88f}, {0.62f, 0.42f}}, 0.014f, 0.030f, 0.015f, 2, 1.08f, 0.11f, G_FRAME}, {Z_SIDE, {{0.66f, 0.80f}, {1.06f, 1.10f}, {1.06f, 1.19f}, {0.66f, 0.88f}}, 0.006f, 0.010f, 0.009f, 1, 0.66f, 0.10f}};
    D[8].relief = {{Z_MID, quad(-0.92f, 0.92f, 0.06f, 0.54f), 0.012f, 0.007f, 0.008f}};
    // Köşeli Klasik: stepped apron
    D[9].relief = {{Z_MID, quad(-0.94f, 0.94f, 0.02f, 0.76f), 0.012f, 0.012f, 0.009f}};
    // Yuvarlak Ağız: soft dish around the openings
    D[10].relief = {{Z_SIDE, {{0.48f, 0.00f}, {1.06f, 0.04f}, {1.06f, 0.58f}, {0.54f, 0.56f}}, 0.040f, 0.018f, 0.022f, 2, 1.05f, 0.12f}};
    D[11].relief = {{Z_MID, mid(0.64f, 0.64f, 0.20f, 0.90f), 0.020f, 0.009f, 0.010f}};
    // Elektrikli: closed face with a smooth panel let into it
    D[12].relief = {{Z_MID, {{-0.72f, 0.02f}, {0.72f, 0.02f}, {0.78f, 0.62f}, {-0.78f, 0.62f}}, 0.040f, 0.012f, 0.011f}, {Z_SIDE, {{0.80f, 0.02f}, {1.08f, 0.03f}, {1.12f, 0.98f}, {0.84f, 0.94f}}, 0.016f, 0.024f, 0.014f, 2, 1.09f, 0.10f, G_FRAME}};
    // Pist: two storeys of ducts divided by a blade
    D[13].relief = {{Z_SIDE, {{0.715f, -0.02f}, {1.08f, 0.00f}, {1.12f, 0.96f}, {0.79f, 0.90f}, {0.71f, 0.44f}}, 0.012f, 0.034f, 0.016f, 2, 1.10f, 0.11f, G_FRAME}, brow(0.62f, 1.12f, 0.74f, 1.12f, 0.012f, 0.060f)};
    D[14].relief = {{Z_SIDE, {{0.62f, 0.08f}, {1.08f, 0.10f}, {1.08f, 0.70f}, {0.66f, 0.64f}}, 0.020f, 0.024f, 0.013f, 2, 1.07f, 0.12f, G_TRIM}, {Z_SIDE, {{0.62f, 0.84f}, {1.06f, 0.94f}, {1.06f, 1.02f}, {0.62f, 0.90f}}, 0.008f, 0.009f, 0.008f, 1, 0.62f, 0.10f}};
}
void rearReliefs(std::vector<Fascia>& D) {
    // recess for an outlet or a reflector at the corner, open towards the wheel; black in the sporting designs
    const auto corner = [](float y0, float y1, float depth, int mat) { return Relief{Z_SIDE, {{0.74f, y0}, {1.12f, y0 + 0.02f}, {1.12f, y1 + 0.03f}, {0.80f, y1}}, 0.014f, depth, 0.014f, 2, 1.09f, 0.12f, mat}; };
    const auto slim = [](float y0, float y1) { return Relief{Z_SIDE, {{0.54f, y0}, {1.10f, y0 + 0.03f}, {1.10f, y1 + 0.05f}, {0.54f, y1}}, 0.012f, 0.012f, 0.009f, 2, 1.08f, 0.14f}; };
    D[0].relief = {slim(0.44f, 0.63f)};
    D[1].relief = {{Z_SIDE, {{0.54f, 0.02f}, {1.10f, 0.04f}, {1.12f, 0.82f}, {0.66f, 0.66f}}, 0.016f, 0.030f, 0.016f, 2, 1.09f, 0.12f, G_FRAME}};
    D[2].relief = {slim(0.46f, 0.64f), brow(0.70f, 0.86f, 1.06f, 0.92f, 0.010f, 0.060f)};
    D[3].relief = {slim(0.55f, 0.72f), {Z_MID, mid(0.86f, 0.80f, -0.04f, 0.48f), 0.020f, 0.014f, 0.012f}};
    D[4].relief = {{Z_SIDE, quad(0.60f, 0.94f, 0.16f, 0.84f), 0.018f, 0.013f, 0.011f}};
    D[5].relief = {{Z_MID, mid(0.90f, 0.80f, -0.04f, 0.58f), 0.024f, 0.016f, 0.014f}, corner(0.66f, 0.90f, 0.014f, -1)};
    D[6].relief = {{Z_SIDE, {{0.72f, 0.04f}, {1.10f, 0.06f}, {1.12f, 0.80f}, {0.80f, 0.76f}}, 0.016f, 0.026f, 0.014f, 2, 1.09f, 0.12f, G_FRAME}};
    D[7].relief = {slim(0.49f, 0.66f), {Z_SIDE, {{0.60f, 0.76f}, {1.06f, 0.84f}, {1.06f, 0.92f}, {0.60f, 0.82f}}, 0.006f, 0.009f, 0.008f, 1, 0.60f, 0.10f}};
    D[8].relief = {{Z_MID, quad(-0.92f, 0.92f, 0.05f, 0.46f), 0.012f, 0.007f, 0.008f}};
    D[9].relief = {slim(0.44f, 0.70f)};
    D[10].relief = {slim(0.47f, 0.65f), brow(0.72f, 0.84f, 1.06f, 0.90f, 0.012f, 0.070f)};
    D[11].relief = {{Z_SIDE, {{0.68f, 0.00f}, {1.10f, 0.02f}, {1.12f, 0.92f}, {0.76f, 0.80f}}, 0.012f, 0.034f, 0.016f, 2, 1.10f, 0.11f, G_FRAME}};
    D[12].relief = {slim(0.52f, 0.71f)};
}
const std::vector<Fascia>& fronts() {
    static const std::vector<Fascia> D = [&] { std::vector<Fascia> D = {
        {"Şehir", -1, {{Z_MID, mid(0.50f, 0.46f, 0.10f, 0.80f), 0.30f, PT_HORIZ, FR_GLOSS, G_FRAME, 0.007f, 0.022f, 0.006f, false, 0.055f},
                       {Z_SIDE, {{0.80f, 0.36f}, {0.040f, 0}}, kRound, PT_FOG, FR_GLOSS, G_FRAME, 0.006f, 0.03f, 0.005f, false, 0.050f}},
         L_THIN, 0, 0, {}},
        {"Hiper Kanal", 0, {{Z_MID, {{-0.40f, 0.10f}, {0.40f, 0.10f}, {0.50f, 0.95f}, {-0.50f, 0.95f}}, 0.16f, PT_HEX, FR_GLOSS, G_FRAME, 0.005f, 0.022f, 0.0035f, false, 0.070f},
                            {Z_SIDE, {{0.62f, 0.10f}, {0.95f, 0.18f}, {0.99f, 0.74f}, {0.72f, 0.60f}}, 0.14f, PT_BLADES, FR_GLOSS, G_FRAME, 0.007f, 0.050f, 0.009f, false, 0.075f}},
         L_SPLIT, 0.10f, 2, {}},
        {"Prestij Krom", 0, {{Z_MID, mid(0.44f, 0.52f, 0.14f, 0.86f), 0.22f, PT_HORIZ, FR_BRIGHT, G_CHROME, 0.007f, 0.024f, 0.0055f, false, 0.055f},
                             {Z_SIDE, {{0.61f, 0.10f}, {0.92f, 0.14f}, {0.98f, 0.46f}, {0.66f, 0.38f}}, 0.24f, PT_HORIZ, FR_BRIGHT, G_CHROME, 0.007f, 0.024f, 0.0055f, false, 0.055f}},
         L_THIN, 0, 0, {}},
        {"Kas", 0, {{Z_MID, {{-0.56f, 0.10f}, {0.56f, 0.10f}, {0.60f, 0.60f}, {0.50f, 0.92f}, {-0.50f, 0.92f}, {-0.60f, 0.60f}}, 0.14f, PT_DIAMOND, FR_GLOSS, G_FRAME, 0.007f, 0.034f, 0.0040f, false, 0.070f},
                    {Z_SIDE, {{0.80f, 0.40f}, {0.052f, 0}}, kRound, PT_FOG, FR_BRIGHT, G_CHROME, 0.008f, 0.03f, 0.005f, false, 0.055f}},
         L_SPLIT, 0, 0, {}},
        {"Arazi Çeliği", 1, {{Z_MID, mid(0.42f, 0.42f, 0.24f, 0.74f), 0.16f, PT_HORIZ, FR_SATIN, G_TRIM, 0.010f, 0.032f, 0.010f, false, 0.060f},
                             {Z_SIDE, quad(0.62f, 0.80f, 0.34f, 0.72f), 0.16f, PT_FOG, FR_SATIN, G_TRIM, 0.010f, 0.03f, 0.005f, false, 0.050f}},
         L_SKID, 2, 2, {}},
        {"Üç Ağız GT", 0, {{Z_MID, {{-0.44f, 0.08f}, {0.44f, 0.08f}, {0.56f, 0.40f}, {0.50f, 0.96f}, {-0.50f, 0.96f}, {-0.56f, 0.40f}}, 0.24f, PT_HEX, FR_GLOSS, G_FRAME, 0.005f, 0.026f, 0.0038f, false, 0.080f},
                           {Z_SIDE, {{0.76f, 0.08f}, {0.90f, 0.12f}, {0.97f, 0.80f}, {0.88f, 0.78f}}, 0.10f, PT_BLADES, FR_GLOSS, G_FRAME, 0.005f, 0.075f, 0.007f, false, 0.070f}},
         L_SPLIT, 0, 0, {}},
        {"Arkadan Motorlu", 0, {{Z_MID, mid(0.36f, 0.40f, 0.12f, 0.62f), 0.26f, PT_HORIZ, FR_GLOSS, G_FRAME, 0.005f, 0.020f, 0.0050f, false, 0.055f},
                                {Z_SIDE, {{0.48f, 0.08f}, {0.93f, 0.10f}, {0.97f, 0.48f}, {0.45f, 0.44f}}, 0.20f, PT_BLADES, FR_GLOSS, G_FRAME, 0.006f, 0.038f, 0.008f, false, 0.070f},
                                {Z_SIDE, {{0.52f, 0.62f}, {0.92f, 0.65f}, {0.92f, 0.71f}, {0.52f, 0.68f}}, 0.45f, PT_NONE, FR_LIGHT, G_FRAME, 0.0042f, 0.02f, 0.004f, false, 0.020f}},
         L_THIN, 0, 0, {}},
        {"Petek Spor", 0, {{Z_MID, {{-0.42f, 0.08f}, {0.42f, 0.08f}, {0.56f, 0.70f}, {0.52f, 0.94f}, {-0.52f, 0.94f}, {-0.56f, 0.70f}}, 0.12f, PT_HEX, FR_GLOSS, G_FRAME, 0.008f, 0.030f, 0.0042f, false, 0.065f},
                           {Z_SIDE, {{0.66f, 0.10f}, {0.93f, 0.14f}, {0.98f, 0.62f}, {0.90f, 0.66f}, {0.70f, 0.36f}}, 0.12f, PT_HEX, FR_GLOSS, G_FRAME, 0.012f, 0.026f, 0.0040f, false, 0.055f}},
         L_SPLIT, 0.12f, 2, {}},
        {"Klasik Bant", 1, {{Z_MID, mid(0.40f, 0.40f, 0.12f, 0.48f), 0.24f, PT_HORIZ, FR_SATIN, G_TRIM, 0.005f, 0.020f, 0.0060f, false, 0.055f},
                            {Z_SIDE, {{0.74f, 0.30f}, {0.040f, 0}}, kRound, PT_FOG, FR_SATIN, G_TRIM, 0.006f, 0.03f, 0.005f, false, 0.045f}},
         L_RUBBER, 0, 0, {{0.74f, 0.044f, 0.011f, G_TRIM, 0.02f}}},
        {"Köşeli Klasik", 1, {{Z_MID, mid(0.34f, 0.34f, 0.10f, 0.62f), 0.10f, PT_BLADES, FR_SATIN, G_TRIM, 0.005f, 0.036f, 0.011f, false, 0.065f},
                              {Z_SIDE, quad(0.42f, 0.60f, 0.12f, 0.60f), 0.10f, PT_BLADES, FR_SATIN, G_TRIM, 0.005f, 0.036f, 0.011f, false, 0.065f},
                              {Z_SIDE, quad(0.67f, 0.84f, 0.18f, 0.58f), 0.12f, PT_FOG, FR_SATIN, G_TRIM, 0.006f, 0.03f, 0.005f, false, 0.045f}},
         L_SPLIT, 0, 0, {{0.86f, 0.020f, 0.006f, G_TRIM, 0.02f}}},
        {"Yuvarlak Ağız", 0, {{Z_MID, {{-0.30f, 0.06f}, {0.30f, 0.06f}, {0.42f, 0.36f}, {0.42f, 0.70f}, {0.30f, 0.98f}, {-0.30f, 0.98f}, {-0.42f, 0.70f}, {-0.42f, 0.36f}}, 0.40f, PT_DIAMOND, FR_GLOSS, G_FRAME, 0.005f, 0.026f, 0.0034f, false, 0.075f},
                              {Z_SIDE, {{0.56f, 0.10f}, {0.90f, 0.14f}, {0.92f, 0.42f}, {0.60f, 0.42f}}, 0.46f, PT_HORIZ, FR_GLOSS, G_FRAME, 0.005f, 0.026f, 0.005f, false, 0.065f}},
         L_THIN, 0, 0, {}},
        {"Ticari", 1, {{Z_MID, mid(0.52f, 0.52f, 0.34f, 0.76f), 0.24f, PT_HORIZ, FR_SATIN, G_TRIM, 0.006f, 0.024f, 0.0090f, false, 0.050f},
                       {Z_SIDE, {{0.80f, 0.52f}, {0.042f, 0}}, kRound, PT_FOG, FR_SATIN, G_TRIM, 0.007f, 0.03f, 0.005f, false, 0.045f}},
         L_RUBBER, 0.86f, 2, {}},
        {"Elektrikli", 0, {{Z_MID, mid(0.48f, 0.52f, 0.12f, 0.48f), 0.40f, PT_HORIZ, FR_GLOSS, G_FRAME, 0.004f, 0.016f, 0.0060f, false, 0.045f},
                           {Z_SIDE, {{0.84f, 0.14f}, {0.90f, 0.14f}, {0.94f, 0.78f}, {0.88f, 0.78f}}, 0.10f, PT_NONE, FR_LIGHT, G_FRAME, 0.005f, 0.02f, 0.004f, false, 0.040f}},
         L_THIN, 0, 0, {}},
        {"Pist", 0, {{Z_MID, {{-0.60f, 0.06f}, {0.60f, 0.06f}, {0.64f, 0.50f}, {0.54f, 0.98f}, {-0.54f, 0.98f}, {-0.64f, 0.50f}}, 0.10f, PT_BLADES, FR_GLOSS, G_FRAME, 0.005f, 0.060f, 0.007f, false, 0.085f},
                     {Z_SIDE, {{0.78f, 0.06f}, {0.96f, 0.10f}, {0.98f, 0.40f}, {0.76f, 0.34f}}, 0.12f, PT_NONE, FR_GLOSS, G_FRAME, 0.005f, 0.05f, 0.007f, false, 0.080f},
                     {Z_SIDE, {{0.77f, 0.49f}, {0.98f, 0.54f}, {0.98f, 0.76f}, {0.83f, 0.71f}}, 0.12f, PT_BLADES, FR_GLOSS, G_FRAME, 0.005f, 0.04f, 0.006f, false, 0.060f}},
         L_SPLIT, 0.10f, 2, {}},
        {"Crossover", 0, {{Z_MID, {{-0.44f, 0.22f}, {0.44f, 0.22f}, {0.54f, 0.60f}, {0.48f, 0.94f}, {-0.48f, 0.94f}, {-0.54f, 0.60f}}, 0.12f, PT_HEX, FR_SATIN, G_TRIM, 0.008f, 0.032f, 0.0050f, false, 0.060f},
                          {Z_SIDE, {{0.68f, 0.20f}, {0.92f, 0.22f}, {0.95f, 0.50f}, {0.72f, 0.46f}}, 0.16f, PT_FOG, FR_SATIN, G_TRIM, 0.012f, 0.03f, 0.005f, false, 0.050f}},
         L_SKID, 0.52f, 2, {}},
        {"Krom Bıçak", 1, {{Z_MID, mid(0.44f, 0.44f, 0.04f, 0.34f), 0.20f, PT_HORIZ, FR_SATIN, G_TRIM, 0.004f, 0.018f, 0.0050f, false, 0.050f}},
         L_NONE, 0, 0, {{0.62f, 0.078f, 0.034f, G_CHROME, 0.02f}}},
        };
        frontReliefs(D);
        return D; }();
    return D;
}
const std::vector<Fascia>& rears() {
    const auto reflector = [](float x0, float x1, float y0, float y1) { return Hole{Z_SIDE, quad(x0, x1, y0, y1), 0.42f, PT_REFLECTOR, FR_GLOSS, G_FRAME, 0.002f, 0.03f, 0.005f, false, 0.018f}; };
    const auto pipe = [](float x, float y, float r) { return Hole{Z_SIDE, {{x, y}, {r, 0}}, kRound, PT_PIPE, FR_GLOSS, G_STEEL, 0.004f, 0.03f, 0.005f, false, 0.100f}; };
    static const std::vector<Fascia> D = [&] { std::vector<Fascia> D = {
        {"Şehir", -1, {reflector(0.60f, 0.84f, 0.50f, 0.57f), pipe(0.56f, 0.20f, 0.034f)}, L_THIN, 0.36f, 0.62f, {}},
        {"Hiper Difüzör", 0, {{Z_SIDE, {{0.19f, 0.06f}, {0.44f, 0.06f}, {0.48f, 0.50f}, {0.19f, 0.50f}}, 0.10f, PT_FINS, FR_GLOSS, G_FRAME, 0.004f, 0.075f, 0.006f, false, 0.090f},
                              pipe(0.075f, 0.28f, 0.050f),
                              {Z_SIDE, {{0.56f, 0.12f}, {0.88f, 0.16f}, {0.92f, 0.60f}, {0.62f, 0.52f}}, 0.12f, PT_HEX, FR_GLOSS, G_FRAME, 0.006f, 0.024f, 0.0036f, false, 0.060f}},
         L_SPLIT, 0.10f, 2, {}},
        {"Prestij Çift", 0, {{Z_SIDE, {{0.46f, 0.12f}, {0.78f, 0.12f}, {0.82f, 0.34f}, {0.50f, 0.34f}}, 0.34f, PT_PIPE, FR_BRIGHT, G_CHROME, 0.006f, 0.03f, 0.005f, false, 0.090f}, reflector(0.62f, 0.86f, 0.52f, 0.58f)},
         L_THIN, 0.42f, 0.90f, {}},
        {"Kas Dörtlü", 0, {{Z_MID, mid(0.34f, 0.30f, 0.08f, 0.46f), 0.12f, PT_FINS, FR_GLOSS, G_FRAME, 0.004f, 0.10f, 0.007f, false, 0.080f}, pipe(0.50f, 0.27f, 0.048f), pipe(0.655f, 0.27f, 0.048f), reflector(0.70f, 0.88f, 0.60f, 0.67f)},
         L_THIN, 0.52f, 0.80f, {}},
        {"Arazi Çeliği", 1, {reflector(0.70f, 0.86f, 0.44f, 0.54f), {Z_MID, mid(0.30f, 0.30f, 0.62f, 0.86f), 0.10f, PT_NONE, FR_SATIN, G_TRIM, 0.006f, 0.03f, 0.005f, false, 0.020f}},
         L_SKID, 2, 2, {}},
        {"GT Dörtlü", 0, {{Z_MID, {{-0.40f, 0.06f}, {0.40f, 0.06f}, {0.34f, 0.48f}, {-0.34f, 0.48f}}, 0.12f, PT_FINS, FR_GLOSS, G_FRAME, 0.004f, 0.085f, 0.006f, false, 0.095f}, pipe(0.54f, 0.34f, 0.050f), pipe(0.695f, 0.34f, 0.050f)},
         L_SPLIT, 0.56f, 0.84f, {}},
        {"Arkadan Motorlu", 0, {{Z_SIDE, {{0.30f, 0.10f}, {0.54f, 0.10f}, {0.54f, 0.32f}, {0.30f, 0.32f}}, 0.40f, PT_PIPE, FR_GLOSS, G_STEEL, 0.005f, 0.03f, 0.005f, false, 0.090f},
                                {Z_SIDE, {{0.80f, 0.20f}, {0.88f, 0.20f}, {0.92f, 0.66f}, {0.84f, 0.66f}}, 0.12f, PT_BLADES, FR_GLOSS, G_FRAME, 0.004f, 0.036f, 0.006f, false, 0.050f}, reflector(0.52f, 0.76f, 0.62f, 0.67f)},
         L_THIN, 0.40f, 0.66f, {}},
        {"Petek Spor", 0, {{Z_MID, mid(0.36f, 0.42f, 0.08f, 0.40f), 0.18f, PT_HEX, FR_GLOSS, G_FRAME, 0.005f, 0.026f, 0.0040f, false, 0.065f}, {Z_SIDE, {{0.52f, 0.10f}, {0.74f, 0.10f}, {0.76f, 0.34f}, {0.54f, 0.34f}}, 0.48f, PT_PIPE, FR_GLOSS, G_STEEL, 0.005f, 0.03f, 0.005f, false, 0.090f}, reflector(0.66f, 0.88f, 0.54f, 0.61f)},
         L_SPLIT, 0.48f, 0.86f, {}},
        {"Klasik Bant", 1, {pipe(0.48f, 0.16f, 0.030f)}, L_RUBBER, 0, 0, {{0.62f, 0.044f, 0.011f, G_TRIM, 0.02f}}},
        {"Ticari", 1, {reflector(0.62f, 0.84f, 0.52f, 0.62f)}, L_RUBBER, 0.86f, 2, {}},
        {"Elektrikli", 0, {{Z_MID, mid(0.46f, 0.40f, 0.10f, 0.42f), 0.16f, PT_FINS, FR_GLOSS, G_FRAME, 0.004f, 0.16f, 0.006f, false, 0.055f}, reflector(0.58f, 0.88f, 0.54f, 0.58f)}, L_THIN, 0.50f, 0.74f, {}},
        {"Pist", 0, {{Z_SIDE, {{0.20f, 0.05f}, {0.66f, 0.05f}, {0.58f, 0.50f}, {0.20f, 0.50f}}, 0.08f, PT_FINS, FR_GLOSS, G_FRAME, 0.004f, 0.085f, 0.006f, false, 0.110f}, pipe(0.080f, 0.27f, 0.052f),
                     {Z_SIDE, {{0.74f, 0.10f}, {0.90f, 0.14f}, {0.93f, 0.70f}, {0.80f, 0.62f}}, 0.12f, PT_BLADES, FR_GLOSS, G_FRAME, 0.005f, 0.05f, 0.006f, false, 0.060f}},
         L_SPLIT, 0.10f, 2, {}},
        {"Crossover", 0, {{Z_SIDE, {{0.46f, 0.26f}, {0.78f, 0.26f}, {0.80f, 0.36f}, {0.48f, 0.36f}}, 0.40f, PT_PIPE, FR_BRIGHT, G_CHROME, 0.006f, 0.03f, 0.005f, false, 0.060f}, reflector(0.64f, 0.88f, 0.58f, 0.65f)},
         L_SKID, 0.50f, 2, {}},
        {"Krom Bıçak", 1, {pipe(0.50f, 0.10f, 0.026f), pipe(0.62f, 0.10f, 0.026f)}, L_NONE, 0, 0, {{0.60f, 0.078f, 0.034f, G_CHROME, 0.02f}}},
        };
        rearReliefs(D);
        return D; }();
    return D;
}
const Fascia& pick(bool rear, int i) { auto& D = rear ? rears() : fronts(); return D[size_t(std::max(0, std::min(int(D.size()) - 1, i)))]; }

// ------------------------------------------------------------------ parts that follow the skin
struct Skin {
    const EndGuide& g;
    float tauAt(float phi, float y) const {      // the guide's height runs evenly with tau
        float a[3], b[3], n[3]; g.at(phi, 0, a, n); g.at(phi, 1, b, n);
        return std::max(0.f, std::min(1.f, (y - a[1]) / std::max(0.05f, b[1] - a[1])));
    }
};
struct Sec { float w, h; };                      // out from the skin (horizontal), up
// a closed section swept from arch to arch; y(phi): height of the section's origin
template <class Y> void sweep(Mesher& M, int mat, const EndGuide& g, const std::vector<Sec>& sec, float phi0, float phi1, Y y, float taper, int lod, float smooth = 0.6f) {
    const int half = lod >= 2 ? 14 : lod == 1 ? 26 : 48, n = 2 * half + (phi1 < 1 ? 1 : 0), ns = int(sec.size());
    Skin S{g};
    // two mirrored runs that meet in the middle
    std::vector<P2> nn(sec.size());
    for (int s = 0; s < ns; ++s) { const Sec &a = sec[size_t(s)], &b = sec[size_t((s + 1) % ns)]; float dw = b.w - a.w, dh = b.h - a.h, l = std::hypot(dw, dh) + 1e-9f; nn[size_t(s)] = {dh / l, -dw / l}; }
    double area = 0; for (int s = 0; s < ns; ++s) { const Sec &a = sec[size_t(s)], &b = sec[size_t((s + 1) % ns)]; area += a.w * b.h - b.w * a.h; }
    if (area < 0) for (auto& q : nn) { q[0] = -q[0]; q[1] = -q[1]; }
    struct Fr { float p[3], o[2]; float k; };
    std::vector<Fr> fr;
    for (int i = 0; i <= n; ++i) {
        float t = 2.f * i / n - 1, at = std::fabs(t), phi = phi0 + (phi1 - phi0) * (1 - at);
        Fr f; float nr[3]; float yy = y(phi); g.at(phi, S.tauAt(phi, yy), f.p, nr);
        f.p[1] = yy; float l = std::hypot(nr[0], nr[2]) + 1e-6f; f.o[0] = nr[0] / l; f.o[1] = nr[2] / l;
        if (t > 0) { f.p[0] = -f.p[0]; f.o[0] = -f.o[0]; }
        if (at < 1e-4f && phi1 >= 1) { f.p[0] = 0; f.o[0] = 0; f.o[1] = 1; }
        float e = taper > 0 ? std::min(1.f, (1 - at) * (phi1 - phi0) / taper) : 1; f.k = e * e * (3 - 2 * e);
        fr.push_back(f);
    }
    for (int s = 0; s < ns; ++s) {
        const Sec &a = sec[size_t(s)], &b = sec[size_t((s + 1) % ns)];
        const P2 &c = nn[size_t(s)], &p = nn[size_t((s + ns - 1) % ns)], &q = nn[size_t((s + 1) % ns)];
        P2 na = c, nb = c; if (c[0] * p[0] + c[1] * p[1] > smooth) na = {c[0] + p[0], c[1] + p[1]}; if (c[0] * q[0] + c[1] * q[1] > smooth) nb = {c[0] + q[0], c[1] + q[1]};
        uint32_t base = uint32_t(M.p.verts.size());
        for (auto& f : fr) for (int e = 0; e < 2; ++e) {
            const Sec& v = e ? b : a; const P2& m = e ? nb : na; float w = v.w > 0 ? v.w * f.k : v.w, h = v.h * (0.35f + 0.65f * f.k);
            M.v(f.p[0] + f.o[0] * w, f.p[1] + h, -(f.p[2] + f.o[1] * w), f.o[0] * m[0], m[1], f.o[1] * m[0]);
        }
        for (uint32_t i = 0; i + 1 < fr.size(); ++i) { uint32_t k = base + 2 * i; M.tri(mat, k, k + 1, k + 3); M.tri(mat, k, k + 3, k + 2); }
    }
    for (int end = 0; end < 2; ++end) {          // caps
        const Fr& f = end ? fr.back() : fr.front(); float dx = end ? -f.o[1] : f.o[1], dz = end ? f.o[0] : -f.o[0];
        uint32_t base = uint32_t(M.p.verts.size()); float cw = 0, ch = 0; for (auto& v : sec) { cw += v.w / ns; ch += v.h / ns; }
        auto put = [&](float vw, float vh) { float w = vw > 0 ? vw * f.k : vw; M.v(f.p[0] + f.o[0] * w, f.p[1] + vh * (0.35f + 0.65f * f.k), -(f.p[2] + f.o[1] * w), dx, 0, dz); };
        put(cw, ch); for (auto& v : sec) put(v.w, v.h);
        for (int s = 0; s < ns; ++s) M.tri(mat, base, base + 1 + uint32_t(s), base + 1 + uint32_t((s + 1) % ns));
    }
}

void plate(Mesher& M, float w, float h, float y, float z, float tilt, bool letters) {     // European size, on a black holder
    auto slab = [&](float hw, float hh, float r, float z0, float z1, int face, int rim) {
        std::vector<P2> L; for (int c = 0; c < 4; ++c) for (int i = 0; i <= 4; ++i) { float a = 1.5707963f * (c + i / 4.f); L.push_back({(c == 0 || c == 3 ? hw - r : r - hw) + r * std::cos(a), (c < 2 ? hh - r : r - hh) + r * std::sin(a)}); }
        auto P = [&](const P2& q, float zz, float nx, float ny, float nz) { return M.v(q[0], y + q[1], -(z + zz - tilt * q[1]), nx, ny, nz); };
        uint32_t b = P({0, 0}, z1, 0, 0, 1); for (auto& q : L) P(q, z1, 0, 0, 1);
        uint32_t n = uint32_t(L.size()); for (uint32_t i = 0; i < n; ++i) M.tri(face, b, b + 1 + i, b + 1 + (i + 1) % n);
        for (uint32_t i = 0; i < n; ++i) { const P2 &u = L[i], &v = L[(i + 1) % n]; float nx = v[1] - u[1], ny = u[0] - v[0]; uint32_t k = P(u, z0, nx, ny, 0); P(v, z0, nx, ny, 0); P(v, z1, nx, ny, 0); P(u, z1, nx, ny, 0); M.tri(rim, k, k + 1, k + 2); M.tri(rim, k, k + 2, k + 3); }
    };
    slab(0.5f * w + 0.007f, 0.5f * h + 0.007f, 0.008f, -0.030f, 0.0f, G_TRIM, G_TRIM);
    slab(0.5f * w, 0.5f * h, 0.006f, -0.001f, 0.0022f, G_SOOT, G_PLATE);
    slab(0.5f * w - 0.0035f, 0.5f * h - 0.0035f, 0.004f, 0.0f, 0.0028f, G_PLATE, G_SOOT);
    if (!letters) return;
    // raised letters, drawn with straight strokes in a 2 x 4 box
    static const struct { char c; std::vector<std::vector<P2>> s; } F[] = {
        {'V', {{{0, 4}, {1, 0}, {2, 4}}}}, {'A', {{{0, 0}, {1, 4}, {2, 0}}, {{0.38f, 1.3f}, {1.62f, 1.3f}}}}, {'L', {{{0, 4}, {0, 0}, {1.8f, 0}}}}, {'T', {{{0, 4}, {2, 4}}, {{1, 4}, {1, 0}}}},
        {'O', {{{0.6f, 0}, {1.4f, 0}, {2, 0.7f}, {2, 3.3f}, {1.4f, 4}, {0.6f, 4}, {0, 3.3f}, {0, 0.7f}, {0.6f, 0}}}}, {'R', {{{0, 0}, {0, 4}, {1.5f, 4}, {2, 3.5f}, {2, 2.4f}, {1.5f, 1.9f}, {0, 1.9f}}, {{1.0f, 1.9f}, {2, 0}}}}, {'E', {{{1.8f, 4}, {0, 4}, {0, 0}, {1.8f, 0}}, {{0, 2.05f}, {1.5f, 2.05f}}}}};
    const char* text = "VALTORRE"; const float u = 0.0155f, step = 0.053f; float x = -0.5f * (7 * step + 2 * u);
    for (const char* t = text; *t; ++t, x += step) for (auto& f : F) if (f.c == *t) for (auto& line : f.s) {
        std::vector<P2> q; for (auto& v : line) q.push_back({x + v[0] * u, (v[1] - 2) * u});
        size_t first = M.p.verts.size(); slat(M, G_SOOT, q, 0.0085f, -0.0040f, -0.0026f);
        for (size_t i = first; i < M.p.verts.size(); ++i) { auto& v = M.p.verts[i]; v.pos[2] += z - tilt * v.pos[1]; v.pos[1] += y; }
    }
}
}  // namespace

void EndGuide::at(float phi, float tau, float p[3], float n[3]) const {
    float fp = std::max(0.f, std::min(1.f, phi)) * (np - 1), ft = std::max(0.f, std::min(1.f, tau)) * (nt - 1);
    int i = std::min(np - 2, int(fp)), j = std::min(nt - 2, int(ft)); fp -= i; ft -= j;
    float l = 0;
    for (int k = 0; k < 3; ++k) {
        auto mix = [&](const std::vector<std::array<float, 3>>& A) { auto q = [&](int a, int b) { return A[size_t(b) * np + a][size_t(k)]; }; return (q(i, j) * (1 - fp) + q(i + 1, j) * fp) * (1 - ft) + (q(i, j + 1) * (1 - fp) + q(i + 1, j + 1) * fp) * ft; };
        p[k] = mix(P); n[k] = mix(N); l += n[k] * n[k];
    }
    l = std::sqrt(l) + 1e-12f; for (int k = 0; k < 3; ++k) n[k] /= l;
}

int fasciaCount(bool rear) { return int((rear ? rears() : fronts()).size()); }
const char* fasciaName(bool rear, int i) { return pick(rear, i).name; }
int fasciaBand(int i) { return pick(false, i).band; }

std::vector<Material> fasciaMaterials() {
    std::vector<Material> M = grilleMaterials(1);
    M.resize(G_COUNT);
    auto mk = [](const char* n, float r, float g, float b, float met, float rough, float cc, uint32_t flags = 0, int role = R_NONE) {
        Material m{}; m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = b; m.metallic = met; m.roughness = rough; m.clearcoat = cc; m.clearcoatRoughness = 0.03f; m.opacity = 1; m.flags = flags; m.role = role; return m;
    };
    M[G_FRAME].name = "Bumper_Gloss";
    M[G_TRIM] = mk("Bumper_Trim", 0.014f, 0.014f, 0.015f, 0, 0.52f, 0, 0, R_BODY_TRIM);
    M[G_CHROME] = mk("Bumper_Chrome", 0.80f, 0.80f, 0.81f, 1, 0.09f, 0, 0, R_BRIGHT);
    M[G_STEEL] = mk("Exhaust_Steel", 0.62f, 0.60f, 0.57f, 1, 0.16f, 0);
    M[G_SOOT] = mk("Exhaust_Inside", 0.007f, 0.007f, 0.007f, 0, 0.75f, 0);
    M[G_RED] = mk("Reflector_Red", 0.36f, 0.006f, 0.008f, 0, 0.12f, 1);
    M[G_PLATE] = mk("Number_Plate", 0.80f, 0.80f, 0.78f, 0, 0.35f, 0.3f);
    M[G_FOG] = mk("Fog_Lamp", 0.72f, 0.74f, 0.76f, 0, 0.10f, 1, MF_EMISSIVE | MF_LIGHT_HEAD); M[G_FOG].emissive[0] = 1; M[G_FOG].emissive[1] = 0.93f; M[G_FOG].emissive[2] = 0.80f; M[G_FOG].emissiveStrength = 6;
    M[G_LENS] = mk("Fog_Glass", 0.92f, 0.94f, 0.96f, 0, 0.03f, 1, MF_TRANSPARENT); M[G_LENS].opacity = 0.18f;
    return M;
}

static std::mutex g_lostMtx; static std::vector<std::pair<const FasciaDesign*, std::string>> g_lost;
static void noteLost(const FasciaDesign* own, const char* what) { if (!own) return; std::lock_guard<std::mutex> g(g_lostMtx); if (g_lost.size() < 4096) g_lost.push_back({own, what}); }
std::vector<std::string> takeLostOpenings(const FasciaDesign* own) {
    std::lock_guard<std::mutex> g(g_lostMtx); std::vector<std::string> r;
    for (size_t i = 0; i < g_lost.size();) if (g_lost[i].first == own) { r.push_back(g_lost[i].second); g_lost.erase(g_lost.begin() + long(i)); } else ++i;
    return r;
}
bool buildFascia(bool rear, int design, const FasciaFit& fit, Part& cover, int matBase, const PanelMats& pm, std::vector<Part>& out, std::vector<std::array<float, 3>>* pipes) {
    const Fascia& D = fit.own ? *fit.own : pick(rear, design);
    const EndGuide& g = *fit.guide;
    if (g.np < 4 || cover.indices.empty()) return true;
    const char* const pre = rear ? "Bumper_R" : "Bumper_F";
    Skin S{g};
    float a[3], n[3];
    // ---- the usable face: as far out as the skin still looks forward
    const float faceOut = fit.own ? 0.36f : 0.50f;      // a drawn opening may reach round the corner; the tables' were tried out on the flatter part
    float xMax = 0.3f, yTopC = fit.yTopCentre, yTopS = fit.yTopSide;
    for (float phi = 1; phi > 0.02f; phi -= 0.01f) { float tau = S.tauAt(phi, 0.5f * (yTopC + g.P[size_t(g.np - 1)][1])); g.at(phi, tau, a, n); if (n[2] >= faceOut) xMax = std::max(xMax, a[0]); }      // (the wall of a recessed corner looks sideways for a moment)
    auto bottom = [&](float x) { float best = 0; for (float phi = 1; phi >= 0; phi -= 0.02f) { g.at(phi, 0, a, n); best = a[1]; if (a[0] >= x) break; } return best + (D.lip == L_SKID ? 0.030f : 0.026f); };
    const float yb0 = bottom(0);
    // ---- openings
    GrilleMount m; m.lod = fit.lod; m.exactGrid = true;
    float gx = 0, gy0 = 1e9f, gy1 = -1e9f, grow = 1 + 0.22f * fit.size;
    for (auto& h : D.holes) {
        bool side = h.zone == Z_SIDE || h.zone == Z_SIDE_M; const bool metres = h.zone >= Z_MID_M;
        float hx = 0, lx = 1e9f; for (auto& q : h.c) { hx = std::max(hx, q[0]); lx = std::min(lx, q[0]); }
        float yb = side ? std::max(yb0, bottom(xMax * (h.r == kRound ? h.c[0][0] : hx))) : yb0, yt = side ? yTopS : yTopC;
        if (side && xMax * lx < fit.grilleHalf + 0.035f) yt = std::min(yt, yTopC);
        if (metres) yt = fit.yCover - 0.012f, yb = bottom(std::min(xMax, h.r == kRound ? h.c[0][0] : hx)) - 0.010f;
        if (yt - yb < 0.050f) continue;          // the grille reaches down to the lip: no room here
        std::vector<P2> c; float r;
        if (metres && h.r == kRound) {
            const float rad = h.c[1][0] * grow, cx = std::min(h.c[0][0], xMax - rad), cy = std::max(h.c[0][1], yb + rad + 0.012f);      // whole on the sheet that faces this way
            for (int i = 0; i < 20; ++i) { float t = 6.2831853f * (i + 0.5f) / 20; c.push_back({cx + rad * std::cos(t), cy + rad * std::sin(t)}); }
            r = 6 * rad;
        } else if (metres) {
            float y0 = 1e9f, y1 = -1e9f;
            const float in = side && hx > xMax ? std::min(hx - xMax, std::max(0.f, lx - fit.grilleHalf - 0.030f)) : 0;      // an opening drawn past the corner moves in as a whole, up to the grille
            for (auto& q : h.c) { c.push_back({std::max(-xMax, std::min(xMax, q[0] - in)), std::max(yb, std::min(yt, q[1]))}); y0 = std::min(y0, c.back()[1]); y1 = std::max(y1, c.back()[1]); }
            if (y1 - y0 < 0.012f) continue;
            r = h.r * (y1 - y0);
        } else if (h.r == kRound) {
            float rad = std::min(h.c[1][0] * grow, 0.44f * (yt - yb)), cy = yb + h.c[0][1] * (yt - yb); cy = std::max(yb + rad + 0.004f, std::min(yt - rad - 0.004f, cy));
            float cx = std::max(xMax * h.c[0][0], h.pattern == PT_PIPE && h.c[0][0] < 0.12f ? rad + 0.012f : 0.f);
            for (int i = 0; i < 20; ++i) { float t = 6.2831853f * (i + 0.5f) / 20; c.push_back({cx + rad * std::cos(t), cy + rad * std::sin(t)}); }
            r = 6 * rad;
        } else {
            float y0 = 1e9f, y1 = -1e9f;
            for (auto& q : h.c) { c.push_back({q[0] * xMax, yb + q[1] * (yt - yb)}); y0 = std::min(y0, c.back()[1]); y1 = std::max(y1, c.back()[1]); }
            float cx = 0, cy = 0.5f * (y0 + y1); for (auto& q : c) cx += q[0] / float(c.size());
            float k = fit.size > 0 ? 1 + 0.10f * fit.size : grow;       // larger openings may not meet each other or the edges
            for (auto& q : c) { q[0] = cx + (q[0] - cx) * k; q[1] = std::max(yb, std::min(yt, cy + (q[1] - cy) * grow)); }
            y0 = 1e9f; y1 = -1e9f; for (auto& q : c) { y0 = std::min(y0, q[1]); y1 = std::max(y1, q[1]); }
            if (y1 - y0 < 0.012f) continue;
            r = h.r * (y1 - y0);
        }
        float hh = 0; { float y0 = 1e9f, y1 = -1e9f; for (auto& q : c) { y0 = std::min(y0, q[1]); y1 = std::max(y1, q[1]); } hh = y1 - y0; }
        for (int s = 0; s < (side ? 2 : 1); ++s) {
            Opening o; o.c = c; if (s) { std::reverse(o.c.begin(), o.c.end()); for (auto& q : o.c) q[0] = -q[0]; }
            o.r = r; o.pattern = h.pattern; o.frame = h.frame; o.frameMat = h.mat; o.frameW = std::min(h.frameW, 0.16f * hh); o.pitch = h.pitch; o.bar = h.bar; o.patBright = h.bright; o.depth = h.depth;
            float cy = 0; for (auto& q : o.c) { gx = std::max(gx, std::fabs(q[0])); gy0 = std::min(gy0, q[1]); gy1 = std::max(gy1, q[1]); cy += q[1] / float(o.c.size()); }
            if (o.pattern == PT_PIPE && !s && pipes) { float cx = 0; for (auto& q : o.c) cx += q[0] / float(o.c.size()); pipes->push_back({cx, cy, 0}); }
            o.dark = D.darkY > 0 && cy < yb0 + D.darkY * (yTopC - yb0) && D.darkX * xMax > gx * 0.6f;
            m.open.push_back(std::move(o));
        }
    }
    // ---- the cover is pressed into shape before anything is cut into it
    std::vector<Pressing> shape; const float xFace = xMax;
    const float work = std::min(1.15f, 1.25f * fit.work);
    if (work > 0.1f) {
        for (auto& f : D.relief) {
            const bool side = f.zone == Z_SIDE || f.zone == Z_SIDE_M, metres = f.zone >= Z_MID_M; const float yt = metres ? 1.f : side ? yTopS : yTopC, yb = metres ? 0.f : yb0, xMax = metres ? 1.f : xFace;
            if (yt - yb < 0.050f) continue;
            std::vector<P2> c; for (auto& q : f.c) c.push_back({q[0] * xMax, yb + q[1] * (yt - yb)});
            Pressing p; p.line = roundCorners(c, f.r); p.depth = f.depth * work; p.wall = f.wall; p.edge = 0.0026f;
            p.mat = f.mat >= 0 ? matBase + f.mat : -1;
            if (f.run) {
                const float d = f.run == 1 || f.run == 3 ? 1.f : -1.f; const bool x = f.run <= 2;
                p.fade.push_back({x ? d : 0.f, x ? 0.f : d, d * (x ? f.from * xMax : yb + f.from * (yt - yb)) - (x ? 0.f : f.len), f.len});
            }
            if (f.end > 0) p.fade.push_back({-1.f, 0.f, -f.end * xMax, 0.12f});
            if ((side || f.run == 3) && fit.yLamp > 0) p.fade.push_back({0.f, -1.f, -(fit.yLamp - 0.018f), 0.030f});
            if (f.mat >= 0) for (auto& o : m.open) {       // openings in a black field have black lips
                float cx = 0, cy = 0; for (auto& q : o.c) { cx += std::fabs(q[0]) / float(o.c.size()); cy += q[1] / float(o.c.size()); }
                bool in = false; const auto& L = p.line;
                for (size_t i = 0, j = L.size() - 1; i < L.size(); j = i++) if ((L[j][1] > cy) != (L[i][1] > cy) && cx < L[j][0] + (L[i][0] - L[j][0]) * (cy - L[j][1]) / (L[i][1] - L[j][1])) in = !in;
                if (in) o.dark = true;
            }
            shape.push_back(std::move(p));
        }
        for (size_t i = 0; i < m.open.size(); ++i) {
            const Opening& o = m.open[i]; if (o.pattern == PT_REFLECTOR || o.frame == FR_LIGHT || D.bevel <= 0) continue;
            float cx = 0; for (auto& q : o.c) cx += q[0] / float(o.c.size()); if (cx < -0.02f) continue;       // both sides at once
            Ring R; R.init(o, 0.012f, 8); std::vector<P2> L, K; R.at(0, K);
            float room = D.bevel;
            for (size_t j = 0; j < m.open.size(); ++j) if (j != i) { Ring Q; Q.init(m.open[j], 0.012f, 4); Q.at(0, L); for (auto& a : K) for (auto& b : L) room = std::min(room, 0.46f * std::hypot(a[0] - b[0], a[1] - b[1])); }
            if (room < 0.007f) continue;
            R.at(-room, L);
            Pressing p; p.line = L; p.wall = 0.62f * room; p.depth = D.bevelDepth * work * room / D.bevel; p.edge = 0.0024f; shape.push_back(std::move(p));
        }
        press(cover, shape, fit.lod, 0, fit.archEnd);
    }
    if (!m.open.empty() && m.skinGrid.measure(cover, -gx - 0.05f, gx + 0.05f, gy0 - 0.03f, gy1 + 0.05f, 0.008f)) {
        for (auto& o : m.open) {                 // the pocket ends in front of the floor and the crash beam
            float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, z = 1e9f;
            for (auto& q : o.c) { x0 = std::min(x0, q[0]); x1 = std::max(x1, q[0]); y0 = std::min(y0, q[1]); y1 = std::max(y1, q[1]); z = std::min(z, m.skinGrid.skin(q[0], q[1])); }
            // the recessed corner can lie deeper in the middle of an opening than at its corners
            float mx = 0, my = 0; for (auto& q : o.c) { mx += q[0] / float(o.c.size()); my += q[1] / float(o.c.size()); }
            for (size_t i = 0; i < o.c.size(); ++i) { const P2 &u = o.c[i], &w = o.c[(i + 1) % o.c.size()]; for (int e = 0; e < 8; ++e) for (int r = 1; r <= 4; ++r) { float t = e / 8.f, X = u[0] + (w[0] - u[0]) * t, Y = u[1] + (w[1] - u[1]) * t; z = std::min(z, m.skinGrid.skin(mx + (X - mx) * 0.25f * r, my + (Y - my) * 0.25f * r)); } }
            for (auto& b : fit.behind) if (b[1] > x0 - 0.004f && b[0] < x1 + 0.004f && b[3] > y0 - 0.004f && b[2] < y1 + 0.004f) { o.depth = std::max(0.014f, std::min(o.depth, z - b[4] - 0.006f)); o.behind.push_back(b); }
        }
        auto shrink = [](Opening& o, float k) { float cx = 0, cy = 0; for (auto& q : o.c) { cx += q[0] / float(o.c.size()); cy += q[1] / float(o.c.size()); } for (auto& q : o.c) { q[0] = cx + (q[0] - cx) * k; q[1] = cy + (q[1] - cy) * k; } };
        for (int tries = 0; tries < 6 && !m.ok; ++tries) {      // a slightly smaller set meets other triangles
            if (tries) for (auto& o : m.open) shrink(o, 0.988f);
            openingCuts(m); m.ok = true;
            m.ok = cutBodyForGrille(cover, m);
        }
        if (!m.ok) {       // two outlines spoil it together: add them one by one, fit the stubborn one by itself, leave it out only if nothing helps
            std::vector<Opening> all; all.swap(m.open);
            GrilleMount best = m; Part done = cover;
            auto midX = [](const Opening& o) { float x = 0; for (auto& q : o.c) x += q[0] / float(o.c.size()); return x; };
            for (size_t i = 0; i < all.size();) {
                const size_t n = i + 1 < all.size() && std::fabs(midX(all[i])) > 0.02f && std::fabs(midX(all[i]) + midX(all[i + 1])) < 1e-3f ? 2 : 1;     // left and right stay a pair
                GrilleMount t = m; t.open = best.open; t.open.insert(t.open.end(), all.begin() + long(i), all.begin() + long(i + n)); i += n;
                bool fits = false; Part copy; std::string why;
                for (int k = 0; k < 8 && !fits; ++k) { if (k) for (size_t j = 0; j < n; ++j) shrink(t.open[t.open.size() - 1 - j], 0.965f); openingCuts(t); t.ok = true; copy = cover; std::string w; fits = cutBodyForGrille(copy, t, &w); why = w; }
                if (!fits) { const auto& c = all[i - n].c; float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; for (auto& q : c) { x0 = std::min(x0, q[0]); x1 = std::max(x1, q[0]); y0 = std::min(y0, q[1]); y1 = std::max(y1, q[1]); }
                    char b[200]; std::snprintf(b, sizeof(b), "%s tampon, x %.3f..%.3f y %.3f..%.3f: %s", rear ? "arka" : "ön", x0, x1, y0, y1, why.c_str()); noteLost(fit.own, b); }
                if (fits) { best = std::move(t); done = std::move(copy); }
            }
            if (!best.open.empty()) { m = std::move(best); m.ok = true; cover = std::move(done); }
            bool pipe = false; for (auto& o : m.open) pipe |= o.pattern == PT_PIPE;
            if (pipes && !pipe) pipes->clear();
            if (std::getenv("VG_PROF")) std::fprintf(stderr, "  [fascia] openings refitted: %zu of %zu\n", m.open.size(), all.size());
        }
        if (m.ok) {
            const std::string nm[3] = {std::string(pre) + "_Bay", std::string(pre) + "_Frame", std::string(pre) + "_Pattern"}; const char* const c[3] = {nm[0].c_str(), nm[1].c_str(), nm[2].c_str()};
            openingParts(m, matBase, c, out);
            if (pipes) for (auto& p : *pipes) p[2] = m.skinGrid.skin(p[0], p[1]) + 0.016f;
        } else if (pipes) pipes->clear();
    }
    pressPaint(cover, shape, pm.paint, pm.paint2);
    // ---- trim area with a sharp border
    if (D.darkY > 0) {
        double yd = D.darkY > 1.5f ? 1e3 : yb0 + D.darkY * (yTopC - yb0), xd = D.darkX > 1.5f ? 1e3 : D.darkX * double(xMax);
        repaint(cover, [=](double x, double y, double) { return std::min(yd - y, (xd - std::fabs(x) - 0.45 * (y - yb0)) * 0.91); }, pm, matBase + G_TRIM);
    }
    // ---- lip, strips, plate
    Mesher M;
    auto low = [&](float phi) { float q[3], k[3]; g.at(phi, 0, q, k); return q[1]; };
    if (D.lip == L_THIN) sweep(M, G_TRIM, g, {{-0.030f, -0.010f}, {0.004f, -0.013f}, {0.010f, -0.009f}, {0.010f, -0.003f}, {0.002f, 0.004f}, {-0.030f, 0.004f}}, 0.03f, 1, low, 0.10f, fit.lod);
    if (D.lip == L_SPLIT) sweep(M, G_TRIM, g, {{-0.040f, -0.014f}, {0.026f, -0.014f}, {0.031f, -0.011f}, {0.031f, -0.006f}, {0.026f, -0.003f}, {0.004f, 0.003f}, {-0.040f, 0.003f}}, 0.02f, 1, low, 0.22f, fit.lod);
    if (D.lip == L_RUBBER) sweep(M, G_TRIM, g, {{-0.030f, -0.030f}, {-0.010f, -0.036f}, {-0.002f, -0.032f}, {0.002f, -0.004f}, {-0.002f, 0.003f}, {-0.030f, 0.003f}}, 0.03f, 1, low, 0.10f, fit.lod);
    if (D.lip == L_SKID) sweep(M, G_STEEL, g, {{-0.050f, -0.018f}, {-0.004f, -0.014f}, {0.007f, -0.004f}, {0.0085f, 0.036f}, {0.006f, 0.044f}, {-0.004f, 0.046f}, {-0.050f, 0.040f}}, 0.62f, 1, low, 0.05f, fit.lod);
    for (auto& s : D.strips) {
        float y = yb0 + s.y * (fit.yCover - 0.02f - yb0), h = 0.5f * s.h, t = s.t;
        sweep(M, s.mat, g, {{-0.006f, -h}, {0.35f * t, -h}, {0.8f * t, -0.82f * h}, {t, -0.45f * h}, {t, 0.45f * h}, {0.8f * t, 0.82f * h}, {0.35f * t, h}, {-0.006f, h}}, s.phi, 1, [y](float) { return y; }, 0.05f, fit.lod, 0.5f);
    }
    if (fit.plate) {
        // where the middle is free: above the intake if there is a bar, otherwise over it
        float h = 0.112f, y = rear ? yb0 + 0.76f * (fit.yCover - yb0) : std::max(yb0 + 0.075f, std::min(fit.yCover - 0.075f, yTopC - 0.01f)), z = -1e9f;
        y = std::min(y, fit.yCover - 0.074f); y = std::max(y, yb0 + 0.062f);
        if (D.plateY > 0) y = D.plateY;
        for (float x : {0.f, 0.13f, 0.265f}) for (float dy : {-0.06f, 0.f, 0.06f}) for (float phi = 1; phi >= 0; phi -= 0.02f) { g.at(phi, S.tauAt(phi, y + dy), a, n); if (a[0] >= x) { z = std::max(z, a[2]); break; } }
        plate(M, 0.52f, h, y, z + 0.022f, 0.06f, fit.letters);
    }
    bool any = false; for (auto& b : M.by) any = any || !b.empty();
    if (any) {
        Part p = M.finish((std::string(pre) + "_Trim").c_str());
        for (auto& sm : p.submeshes) sm.material += matBase;
        out.push_back(std::move(p));
    }
    return m.ok || m.open.empty();
}

}  // namespace vg
