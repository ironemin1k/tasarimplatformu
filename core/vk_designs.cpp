// Class recipes fitted offline with fitDimensions. Keep the hot path to parameter writes only.
// Each row starts with the body donor followed by physical slider values, not kit byte offsets.
#include "vehgen.h"
#include "vk_form.h"
#include "vk_lamp.h"
#include "vk_pages.h"
#include "vk_taillamp.h"
#include <algorithm>
#include <cstdio>
#include <iterator>
#include <vector>

namespace vg {
namespace {
struct Setting { int param; float value; };
struct Design { const char* name; int body; std::vector<Setting> settings; };
const Design designs[] = {
    {"Orta motorlu hiper spor", 0, {
        {P_FORM, 22}, {P_WHEELBASE, 0.016f}, {P_REAR_OH, -0.196f}, {P_ROOF, 0.082f}, {P_TYRE_D, 0.006f}, {P_STYLE, 4}, {P_HEADLAMP, 9}, {P_GRILLE, 8}, {P_WHEEL, 17}, {P_TAILLAMP, 9},
        {P_BUMPER_F, 1}, {P_BUMPER_R, 1}, {P_HOOD_MOD, 0}, {P_SPOILER, 1}, {P_MIRROR, 1}, {P_PAINT_R, 0.1f},
        {P_PAINT_G, 0.16f}, {P_PAINT_B, 0.34f}, {P_HEAD_SIZE, 1}, {P_SIDE_INTAKE, 1}, {P_HEAD_Y, 0.9f}, {P_ENGINE, 0},
        {P_INTAKE, 1}, {P_GRILLE_W, 1}, {P_GRILLE_H, 1}, {P_FACE, 0.6f}, {P_HOOD_LINE, 0.2f}, {P_CABIN, 6}}},
    {"Premium coupé", 4, {
        {P_FORM, 18}, {P_WHEELBASE, -0.046f}, {P_REAR_OH, -0.046f}, {P_WIDTH, -0.019f}, {P_ROOF, -0.037f}, {P_TYRE_D, -0.046f}, {P_STYLE, 2}, {P_DOORS, 1}, {P_HEADLAMP, 6}, {P_GRILLE, 7}, {P_WHEEL, 20},
        {P_TAILLAMP, 0}, {P_BUMPER_F, 7}, {P_BUMPER_R, 2}, {P_HOOD_MOD, 0}, {P_SPOILER, 1}, {P_MIRROR, 0},
        {P_PAINT_R, 0.55f}, {P_PAINT_G, 0.57f}, {P_PAINT_B, 0.6f}, {P_HEAD_SIZE, 1}, {P_HEAD_Y, 0.9f}, {P_GRILLE_W, 1},
        {P_GRILLE_H, 1}, {P_INTAKE, 0.6f}, {P_FACE, 0.7f}, {P_HOOD_LINE, 0.6f}, {P_CABIN, 7}, {P_TAILL_SIZE, 0.80f}}},
    {"Üst orta sınıf sedan", 5, {
        {P_FORM, 3}, {P_WHEELBASE, 0.019f}, {P_REAR_OH, 0.171f}, {P_WIDTH, -0.003f}, {P_ROOF, 0.077f}, {P_TYRE_D, -0.024f}, {P_STYLE, 1}, {P_DOORS, 2}, {P_HEADLAMP, 6}, {P_GRILLE, 0}, {P_WHEEL, 22},
        {P_TAILLAMP, 11}, {P_BUMPER_F, 2}, {P_BUMPER_R, 2}, {P_HOOD_MOD, 0}, {P_SPOILER, 0}, {P_PAINT_R, 0.06f},
        {P_PAINT_G, 0.07f}, {P_PAINT_B, 0.09f}, {P_HEAD_SIZE, 1}, {P_MIRROR, 0}, {P_HEAD_Y, 0.8f}, {P_WINDOW_TRIM, 1},
        {P_GRILLE_W, 1}, {P_GRILLE_H, 1}, {P_INTAKE, -0.4f}, {P_FACE, 0.3f}, {P_HOOD_LINE, 0.6f}, {P_CABIN, 1}}},
    {"90'lar kompakt sedan", 3, {
        {P_FORM, 19}, {P_STYLE, 1}, {P_DOORS, 2}, {P_HEADLAMP, 3}, {P_GRILLE, 18}, {P_WHEEL, 15},
        {P_TAILLAMP, 6}, {P_BUMPER_F, 8}, {P_BUMPER_R, 8}, {P_HOOD_MOD, 0}, {P_SPOILER, 0}, {P_PAINT_R, 0.5f},
        {P_PAINT_G, 0.07f}, {P_PAINT_B, 0.08f}, {P_HEAD_SIZE, 1}, {P_MIRROR, 3}, {P_HEAD_Y, 0.9f}, {P_GRILLE_W, 1},
        {P_GRILLE_H, 0.5f}, {P_FACE, -0.5f}, {P_HOOD_LINE, 0.4f}, {P_SKIRT, 2}, {P_SIDE_STRIP, 1}, {P_CALIPER, 6},
        {P_CABIN, 3}}},
    {"Arkadan motorlu spor", 8, {
        {P_FORM, 17}, {P_WIDTH, -0.010f}, {P_ROOF, 0.010f}, {P_TYRE_D, -0.014f}, {P_STYLE, 8}, {P_SPOILER, 0}, {P_HEADLAMP, 0}, {P_GRILLE, 19}, {P_WHEEL, 22},
        {P_TAILLAMP, 1}, {P_BUMPER_F, 6}, {P_BUMPER_R, 6}, {P_HOOD_MOD, 0}, {P_PAINT_R, 0.78f}, {P_PAINT_G, 0.62f},
        {P_PAINT_B, 0.1f}, {P_HEAD_SIZE, 0.8f}, {P_MIRROR, 1}, {P_HEAD_Y, 1}, {P_INTAKE, 1}, {P_FACE, 0.2f},
        {P_HOOD_LINE, -1}, {P_CABIN, 2}}},
    {"Önden motorlu GT", 8, {
        {P_FORM, 5}, {P_WHEELBASE, -0.093f}, {P_REAR_OH, 0.047f}, {P_WIDTH, 0.029f}, {P_ROOF, -0.070f}, {P_TYRE_D, -0.020f}, {P_STYLE, 3}, {P_HEADLAMP, 9}, {P_GRILLE, 12}, {P_WHEEL, 17}, {P_TAILLAMP, 9},
        {P_BUMPER_F, 5}, {P_BUMPER_R, 5}, {P_HOOD_MOD, 3}, {P_SPOILER, 0}, {P_MIRROR, 1}, {P_PAINT_R, 0.62f},
        {P_PAINT_G, 0.03f}, {P_PAINT_B, 0.04f}, {P_HEAD_SIZE, 1}, {P_HEAD_Y, 0.9f}, {P_GRILLE_W, 1}, {P_GRILLE_H, 0.6f},
        {P_INTAKE, 1}, {P_FACE, 0.8f}, {P_HOOD_LINE, 0.7f}, {P_FENDER_VENT, 3}, {P_CABIN, 2}, {P_TAILL_SIZE, 0.80f}}},
    {"Kompakt hatchback", 1, {
        {P_FORM, 14}, {P_WHEELBASE, -0.012f}, {P_REAR_OH, 0.060f}, {P_WIDTH, -0.011f}, {P_ROOF, 0.043f}, {P_TYRE_D, -0.019f}, {P_STYLE, 5}, {P_DOORS, 2}, {P_HEADLAMP, 6}, {P_GRILLE, 13}, {P_WHEEL, 20},
        {P_TAILLAMP, 8}, {P_BUMPER_F, 7}, {P_BUMPER_R, 7}, {P_HOOD_MOD, 0}, {P_SPOILER, 4}, {P_PAINT_R, 0.75f},
        {P_PAINT_G, 0.77f}, {P_PAINT_B, 0.8f}, {P_HEAD_SIZE, 1}, {P_MIRROR, 0}, {P_HEAD_Y, 0.9f}, {P_GRILLE_W, 1},
        {P_GRILLE_H, 0.4f}, {P_INTAKE, 1}, {P_FACE, 1}, {P_HOOD_LINE, 0.6f}, {P_CABIN, 7}}},
    {"Muscle coupé", 8, {
        {P_FORM, 20}, {P_STYLE, 3}, {P_DOORS, 1}, {P_HEADLAMP, 3}, {P_GRILLE, 3}, {P_WHEEL, 14},
        {P_TAILLAMP, 12}, {P_BUMPER_F, 3}, {P_BUMPER_R, 3}, {P_HOOD_MOD, 4}, {P_SPOILER, 1}, {P_MIRROR, 0},
        {P_PAINT_R, 0.8f}, {P_PAINT_G, 0.34f}, {P_PAINT_B, 0.05f}, {P_HEAD_SIZE, 1}, {P_HEAD_Y, 1}, {P_ENGINE, 4},
        {P_GRILLE_W, 1}, {P_GRILLE_H, 0.4f}, {P_FACE, 0.7f}, {P_HOOD_LINE, 1}, {P_CABIN, 2}}},
    {"Çift kabin pikap", 7, {
        {P_FORM, 16}, {P_WHEELBASE, 0.016f}, {P_REAR_OH, -0.033f}, {P_WIDTH, 0.020f}, {P_ROOF, 0.075f}, {P_TYRE_D, -0.002f}, {P_STYLE, 11}, {P_DOORS, 2}, {P_HEADLAMP, 8}, {P_GRILLE, 3}, {P_WHEEL, 7},
        {P_TAILLAMP, 5}, {P_BUMPER_F, 4}, {P_BUMPER_R, 4}, {P_HOOD_MOD, 0}, {P_MIRROR, 4}, {P_PAINT_R, 0.2f},
        {P_PAINT_G, 0.3f}, {P_PAINT_B, 0.42f}, {P_HEAD_SIZE, 1}, {P_HEAD_Y, 0.6f}, {P_GRILLE_H, 1}, {P_GRILLE_W, 1},
        {P_WINDOW_TRIM, 1}, {P_FACE, 0}, {P_HOOD_LINE, 0.8f}, {P_ARCH_TRIM, 2}, {P_SKIRT, 5}, {P_CABIN, 4}}},
    {"Yolcu minibüsü", 2, {
        {P_FORM, 13}, {P_STYLE, 10}, {P_DOORS, 2}, {P_TWOTONE, 0}, {P_HEADLAMP, 8}, {P_GRILLE, 18},
        {P_WHEEL, 12}, {P_TAILLAMP, 5}, {P_BUMPER_F, 11}, {P_BUMPER_R, 9}, {P_HOOD_MOD, 0}, {P_SPOILER, 0},
        {P_PAINT_R, 0.62f}, {P_PAINT_G, 0.2f}, {P_PAINT_B, 0.1f}, {P_HEAD_SIZE, 0.66f}, {P_MIRROR, 5}, {P_HEAD_Y, 0.50f},
        {P_WINDOW_TRIM, 1}, {P_FACE, -1}, {P_SKIRT, 1}, {P_CABIN, 4}, {P_TAILL_SIZE, 0.85f}, {P_TAILL_X, -0.8f},
        {P_GRILLE_W, 0.8f}, {P_GRILLE_H, 0.75f}}},
    {"90'lar köşeli coupé", 3, {
        {P_FORM, 19}, {P_WHEELBASE, -0.014f}, {P_REAR_OH, 0.207f}, {P_WIDTH, 0.040f}, {P_ROOF, -0.070f}, {P_TYRE_D, 0.047f}, {P_STYLE, 1}, {P_DOORS, 1}, {P_HEADLAMP, 4}, {P_GRILLE, 18}, {P_WHEEL, 22},
        {P_TAILLAMP, 3}, {P_BUMPER_F, 9}, {P_BUMPER_R, 8}, {P_HOOD_MOD, 0}, {P_SPOILER, 2}, {P_PAINT_R, 0.16f},
        {P_PAINT_G, 0.28f}, {P_PAINT_B, 0.62f}, {P_HEAD_SIZE, 1}, {P_MIRROR, 3}, {P_HEAD_Y, 0.9f}, {P_ENGINE, 2},
        {P_GRILLE_W, 1}, {P_GRILLE_H, 0.5f}, {P_INTAKE, 1}, {P_FACE, 0.3f}, {P_HOOD_LINE, 0.5f}, {P_CABIN, 3}}},
    {"90'lar yuvarlak coupé", 8, {
        {P_FORM, 21}, {P_STYLE, 3}, {P_DOORS, 1}, {P_HEADLAMP, 5}, {P_GRILLE, 19}, {P_WHEEL, 1},
        {P_TAILLAMP, 7}, {P_BUMPER_F, 10}, {P_BUMPER_R, 0}, {P_HOOD_MOD, 0}, {P_SPOILER, 2}, {P_MIRROR, 0},
        {P_PAINT_R, 0.85f}, {P_PAINT_G, 0.85f}, {P_PAINT_B, 0.84f}, {P_HEAD_SIZE, 0.9f}, {P_HEAD_Y, 0.4f}, {P_ENGINE, 2},
        {P_INTAKE, 0.6f}, {P_GRILLE_W, 0.6f}, {P_FACE, -0.3f}, {P_HOOD_LINE, -0.5f}, {P_CABIN, 8}}},
    {"Kama hiper spor", 0, {
        {P_FORM, 1}, {P_STYLE, 4}, {P_HEADLAMP, 13}, {P_GRILLE, 19}, {P_WHEEL, 17}, {P_TAILLAMP, 13},
        {P_BUMPER_F, 13}, {P_BUMPER_R, 11}, {P_SPOILER, 1}, {P_MIRROR, 1}, {P_PAINT_R, 0.42f}, {P_PAINT_G, 0.62f},
        {P_PAINT_B, 0.08f}, {P_SIDE_INTAKE, 0.8f}, {P_HEAD_SIZE, 0.85f}, {P_INTAKE, 1}, {P_DIFFUSER, 0.6f}, {P_FACE, 1},
        {P_HOOD_LINE, 0.6f}, {P_HOOD_MOD, 0}, {P_CABIN, 6}, {P_HEAD_SLANT, 0.75f}, {P_HEAD_Y, 0.94f}, {P_TAILL_SIZE, 0}}},
    {"Büyük GT", 8, {
        {P_FORM, 2}, {P_STYLE, 3}, {P_HEADLAMP, 14}, {P_GRILLE, 25}, {P_WHEEL, 20}, {P_TAILLAMP, 14},
        {P_BUMPER_F, 5}, {P_BUMPER_R, 1}, {P_HOOD_MOD, 0}, {P_MIRROR, 1}, {P_PAINT_R, 0.2f}, {P_PAINT_G, 0.26f},
        {P_PAINT_B, 0.3f}, {P_GRILLE_W, 0}, {P_GRILLE_H, 0}, {P_HEAD_SIZE, 0.4f}, {P_DOORS, 1}, {P_FENDER_VENT, 3},
        {P_HOOD_LINE, 0.8f}, {P_FACE, 0.4f}, {P_SPOILER, 0}, {P_CABIN, 1}, {P_TAILL_SIZE, 0}}},
    {"Spor sedan", 3, {
        {P_GRILLE_W, -0.1f}, {P_GRILLE_H, 0}, {P_GRILLE_Y, -0.4f}, {P_FORM, 3}, {P_STYLE, 1}, {P_HEADLAMP, 6}, {P_GRILLE, 8}, {P_WHEEL, 23}, {P_TAILLAMP, 8},
        {P_BUMPER_F, 7}, {P_BUMPER_R, 3}, {P_MIRROR, 0}, {P_PAINT_R, 0.6f}, {P_PAINT_G, 0.03f}, {P_PAINT_B, 0.04f},
        {P_HEAD_SIZE, 0.6f}, {P_DOORS, 2}, {P_INTAKE, 0.4f}, {P_FACE, 0.8f}, {P_HOOD_LINE, 0.7f}, {P_SPOILER, 1},
        {P_CABIN, 2}}},
    {"Uzun burunlu klasik", 8, {
        {P_GRILLE_W, 0}, {P_FORM, 4}, {P_STYLE, 3}, {P_HEADLAMP, 15}, {P_GRILLE, 21}, {P_WHEEL, 13}, {P_TAILLAMP, 10},
        {P_BUMPER_F, 15}, {P_BUMPER_R, 13}, {P_HOOD_MOD, 0}, {P_MIRROR, 2}, {P_PAINT_R, 0.1f}, {P_PAINT_G, 0.22f},
        {P_PAINT_B, 0.14f}, {P_WINDOW_TRIM, 1}, {P_GRILLE_H, 0}, {P_DOORS, 1}, {P_SKIRT, 1}, {P_FACE, -1},
        {P_HOOD_LINE, -1}, {P_SPOILER, 0}, {P_CALIPER, 6}, {P_CABIN, 5}}},
    {"İtalyan GT", 8, {
        {P_FORM, 5}, {P_STYLE, 3}, {P_HEADLAMP, 5}, {P_GRILLE, 23}, {P_WHEEL, 22}, {P_TAILLAMP, 16},
        {P_BUMPER_F, 2}, {P_BUMPER_R, 5}, {P_MIRROR, 0}, {P_PAINT_R, 0.08f}, {P_PAINT_G, 0.12f}, {P_PAINT_B, 0.26f},
        {P_GRILLE_W, 0}, {P_GRILLE_H, 0}, {P_HEAD_SIZE, 0.6f}, {P_DOORS, 1}, {P_FENDER_VENT, 1}, {P_HOOD_MOD, 0},
        {P_FACE, 0.4f}, {P_HOOD_LINE, 0.3f}, {P_SPOILER, 0}, {P_CABIN, 2}, {P_TAILL_SIZE, 0}}},
    {"Klasik muscle", 8, {
        {P_FORM, 6}, {P_STYLE, 3}, {P_HEADLAMP, 1}, {P_GRILLE, 3}, {P_HEAD_SIZE, 1}, {P_WHEEL, 14}, {P_TAILLAMP, 12},
        {P_BUMPER_F, 15}, {P_BUMPER_R, 13}, {P_MIRROR, 2}, {P_PAINT_R, 0.55f}, {P_PAINT_G, 0.12f}, {P_PAINT_B, 0.03f},
        {P_GRILLE_H, 0}, {P_WINDOW_TRIM, 1}, {P_DOORS, 1}, {P_SKIRT, 1}, {P_HOOD_MOD, 0}, {P_FACE, -0.6f},
        {P_HOOD_LINE, 0.9f}, {P_SPOILER, 0}, {P_CALIPER, 6}, {P_CABIN, 5}}},
    {"Ralli sedanı", 3, {
        {P_FORM, 7}, {P_STYLE, 1}, {P_HEADLAMP, 16}, {P_GRILLE, 1}, {P_WHEEL, 22}, {P_TAILLAMP, 8},
        {P_BUMPER_F, 7}, {P_BUMPER_R, 3}, {P_HOOD_MOD, 1}, {P_SPOILER, 2}, {P_MIRROR, 0}, {P_PAINT_R, 0.03f},
        {P_PAINT_G, 0.12f}, {P_PAINT_B, 0.5f}, {P_RIM_COLOR, 4}, {P_HEAD_SIZE, 0.8f}, {P_DOORS, 2}, {P_INTAKE, 0.5f},
        {P_FACE, 1}, {P_HOOD_LINE, 0.6f}, {P_CABIN, 3}}},
    {"Hafif rotor motorlu coupé", 8, {
        {P_FORM, 8}, {P_STYLE, 3}, {P_HEADLAMP, 5}, {P_GRILLE, 19}, {P_WHEEL, 1}, {P_TAILLAMP, 7},
        {P_BUMPER_F, 10}, {P_BUMPER_R, 5}, {P_SPOILER, 2}, {P_MIRROR, 0}, {P_PAINT_R, 0.7f}, {P_PAINT_G, 0.05f},
        {P_PAINT_B, 0.04f}, {P_HEAD_SIZE, 0.2f}, {P_DOORS, 1}, {P_HOOD_MOD, 0}, {P_FACE, -0.4f}, {P_HOOD_LINE, -1},
        {P_CABIN, 8}}},
    {"80'ler köşeli wagon", 3, {
        {P_FORM, 9}, {P_STYLE, 9}, {P_HEADLAMP, 2}, {P_GRILLE, 22}, {P_WHEEL, 16}, {P_TAILLAMP, 5},
        {P_BUMPER_F, 8}, {P_BUMPER_R, 8}, {P_MIRROR, 3}, {P_PAINT_R, 0.5f}, {P_PAINT_G, 0.42f}, {P_PAINT_B, 0.26f},
        {P_DOORS, 2}, {P_WINDOW_TRIM, 1}, {P_GRILLE_H, 0.6f}, {P_SIDE_STRIP, 1}, {P_ROOF_RACK, 1}, {P_FACE, -1},
        {P_HOOD_LINE, 0.8f}, {P_SKIRT, 1}, {P_SPOILER, 0}, {P_CABIN, 3}}},
    {"Köşeli arazi", 7, {
        {P_TAILL_SIZE, -1}, {P_FORM, 10}, {P_STYLE, 7}, {P_HEADLAMP, 0}, {P_GRILLE, 5}, {P_WHEEL, 12}, {P_TAILLAMP, 3},
        {P_BUMPER_F, 4}, {P_BUMPER_R, 4}, {P_MIRROR, 4}, {P_PAINT_R, 0.2f}, {P_PAINT_G, 0.3f}, {P_PAINT_B, 0.2f},
        {P_DOORS, 2}, {P_TWOTONE, 1}, {P_ARCH_TRIM, 2}, {P_SKIRT, 5}, {P_ROOF_RACK, 2}, {P_SPARE, 1},
        {P_FACE, -1}, {P_HOOD_LINE, 0}, {P_HOOD_MOD, 0}, {P_CABIN, 4}}},
    {"Kısa arazi", 7, {
        {P_FORM, 11}, {P_STYLE, 7}, {P_HEADLAMP, 2}, {P_GRILLE, 5}, {P_WHEEL, 18}, {P_TAILLAMP, 5},
        {P_BUMPER_F, 4}, {P_BUMPER_R, 4}, {P_MIRROR, 4}, {P_PAINT_R, 0.7f}, {P_PAINT_G, 0.36f}, {P_PAINT_B, 0.04f},
        {P_DOORS, 1}, {P_ARCH_TRIM, 3}, {P_SKIRT, 5}, {P_SPARE, 1}, {P_FACE, -1}, {P_HOOD_LINE, 0.3f},
        {P_HOOD_MOD, 0}, {P_CABIN, 9}}},
    {"Önden motorlu modern spor", 8, {
        {P_FORM, 12}, {P_STYLE, 3}, {P_HEADLAMP, 13}, {P_GRILLE, 19}, {P_WHEEL, 20}, {P_TAILLAMP, 15},
        {P_BUMPER_F, 13}, {P_BUMPER_R, 3}, {P_HOOD_MOD, 3}, {P_SPOILER, 1}, {P_MIRROR, 1}, {P_PAINT_R, 0.75f},
        {P_PAINT_G, 0.52f}, {P_PAINT_B, 0.02f}, {P_HEAD_SIZE, 0.8f}, {P_DOORS, 1}, {P_INTAKE, 0.6f}, {P_FENDER_VENT, 3},
        {P_FACE, 1}, {P_HOOD_LINE, 1}, {P_CABIN, 8}, {P_TAILL_SIZE, 0}}},
    {"Kompakt crossover", 2, {
        {P_WHEELBASE, -0.045f}, {P_REAR_OH, -0.10f}, {P_ROOF, -0.060f}, {P_WIDTH, -0.018f},
        {P_FORM, 15}, {P_STYLE, 6}, {P_HEADLAMP, 8}, {P_MIRROR, 0}, {P_TAILLAMP, 8}, {P_BUMPER_F, 14},
        {P_BUMPER_R, 12}, {P_CABIN, 7}, {P_HOOD_MOD, 0}, {P_SPOILER, 4}}},
    {"Aile SUV", 6, {
        {P_WHEELBASE, 0.040f}, {P_REAR_OH, 0.08f}, {P_ROOF, 0.080f}, {P_WIDTH, 0.018f},
        {P_FORM, 15}, {P_STYLE, 6}, {P_HEADLAMP, 8}, {P_MIRROR, 4}, {P_TAILLAMP, 11}, {P_BUMPER_F, 14},
        {P_BUMPER_R, 12}, {P_CABIN, 1}, {P_HOOD_MOD, 0}, {P_SPOILER, 0}}},
};

// PCG output permutation. Nearby user-supplied seeds must not pick the same class.
struct Stream {
    uint32_t state;
    uint32_t next() {
        state = state * 747796405u + 2891336453u;
        uint32_t x = ((state >> ((state >> 28) + 4)) ^ state) * 277803737u;
        return (x >> 22) ^ x;
    }
    int pick(std::initializer_list<int> choices) { return choices.begin()[next() % choices.size()]; }
    float unit() { return float(next() >> 8) / 16777216.f; }
    float spread(float d) { const float a = unit(); return d * (a - unit()); }
};

// ---- cars drawn as one design (vk_pages): chance only decides what the page leaves open, so every one of them holds together
struct Swatch { float r,g,b; int finish; };
const std::vector<Swatch>& paints(const std::string& set) {
    static const std::vector<Swatch> modern={
        {0.90f,0.90f,0.88f,2},{0.93f,0.93f,0.92f,0},{0.64f,0.65f,0.67f,1},{0.34f,0.36f,0.38f,1},{0.16f,0.17f,0.19f,1},{0.030f,0.032f,0.038f,1},{0.05f,0.11f,0.27f,1},{0.19f,0.31f,0.46f,1},
        {0.04f,0.19f,0.23f,1},{0.06f,0.17f,0.12f,1},{0.22f,0.014f,0.030f,1},{0.42f,0.014f,0.020f,2},{0.30f,0.22f,0.16f,1},{0.62f,0.56f,0.47f,1},{0.42f,0.47f,0.42f,0},{0.46f,0.47f,0.48f,0}};
    static const std::vector<Swatch> sport={
        {0.44f,0.010f,0.013f,1},{0.82f,0.51f,0.016f,0},{0.76f,0.175f,0.012f,1},{0.34f,0.48f,0.035f,1},{0.014f,0.095f,0.46f,1},{0.15f,0.38f,0.60f,0},{0.03f,0.25f,0.13f,1},{0.92f,0.92f,0.90f,2},
        {0.62f,0.63f,0.65f,1},{0.030f,0.032f,0.038f,1},{0.20f,0.21f,0.23f,1},{0.20f,0.06f,0.31f,1},{0.50f,0.22f,0.10f,1},{0.46f,0.47f,0.48f,0}};
    static const std::vector<Swatch> classic={
        {0.84f,0.79f,0.66f,0},{0.50f,0.62f,0.68f,0},{0.04f,0.15f,0.09f,0},{0.52f,0.03f,0.03f,0},{0.27f,0.03f,0.05f,1},{0.62f,0.63f,0.64f,1},{0.05f,0.10f,0.22f,1},{0.030f,0.031f,0.034f,0},{0.60f,0.53f,0.42f,0},{0.88f,0.86f,0.80f,0},{0.24f,0.30f,0.26f,1}};
    static const std::vector<Swatch> work={
        {0.92f,0.92f,0.91f,0},{0.45f,0.46f,0.47f,0},{0.57f,0.51f,0.39f,0},{0.27f,0.29f,0.18f,0},{0.07f,0.17f,0.13f,1},{0.09f,0.21f,0.37f,1},{0.52f,0.05f,0.04f,0},{0.74f,0.31f,0.06f,1},{0.035f,0.037f,0.042f,1},{0.62f,0.63f,0.64f,1},{0.20f,0.21f,0.23f,1}};
    return set=="sport" ? sport : set=="classic" ? classic : set=="work" ? work : modern;
}
Spec randomPage(const Kit& kit, Stream& rng, uint32_t seed, int cls) {
    const auto& pages=pagesOfClass(cls);
    const int page=pages[rng.next()%pages.size()];
    Spec s=factorySpec(kit,designs[cls].body);
    pageSpec(page,s);
    for (int t=0;t<PG_PARTS;++t) s.seti(pageParam(t),255-int(rng.next()%uint32_t(pageAlternatives(page,t))));
    for (auto& c:pageChoices(page)) {
        if (!c.v.empty()) s.seti(c.param,c.v[rng.next()%c.v.size()]);
        else s.set(c.param,s.get(c.param)+rng.spread(c.d));
    }
    const auto& P=paints(pageColours(page));
    const Swatch& w=P[rng.next()%P.size()];
    const float k=1+rng.spread(0.08f);
    s.set(P_PAINT_R,k*w.r); s.set(P_PAINT_G,k*w.g); s.set(P_PAINT_B,k*w.b); s.seti(P_FINISH,w.finish);
    std::snprintf(s.name,sizeof(s.name),"%s-%08X",pageNames()[page],unsigned(seed));
    return s;
}
} // namespace

int designCount() { return int(std::size(designs)); }
const char* designName(int i) { return i>=0 && i<designCount() ? designs[i].name : ""; }
Spec designSpec(const Kit& kit, int index) {
    if (index<0 || index>=designCount()) return factorySpec(kit,0);
    const auto& d=designs[index];
    Spec s=factorySpec(kit,d.body);
    if (!pagesOfClass(index).empty()) {      // the class wears its first page, in the paint the class is known for
        pageSpec(pagesOfClass(index).front(),s);
        for (auto [param,value]:d.settings) if (param==P_PAINT_R || param==P_PAINT_G || param==P_PAINT_B) s.set(param,value);
        std::snprintf(s.name,sizeof(s.name),"%s",d.name);
        return s;
    }
    for (auto [param,value]:d.settings) s.set(param,value);
    std::snprintf(s.name,sizeof(s.name),"%s",d.name);
    return s;
}

Spec randomSpec(const Kit& kit, uint32_t seed, int index) {
    Stream rng{seed};
    if (index<0 || index>=designCount()) index=int(rng.next()%designCount());
    return randomPage(kit,rng,seed,index);
}
void leavePage(Spec& s) {
    const int page=s.geti(P_PAGE); if (page<=0) return;
    const int cls=pageClass(page);
    for (int t=0;t<PG_PARTS;++t) {
        const int p=pageParam(t); if (ownPart(s.geti(p))<0) continue;
        s.seti(p,0);
        if (cls>=0 && cls<designCount()) for (auto [param,value]:designs[cls].settings) if (param==p) s.set(p,value);
    }
    if (s.lamp.empty() && s.geti(P_HEADLAMP)<0) s.seti(P_HEADLAMP,0);
    s.seti(P_PAGE,0);
}
} // namespace vg
