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

// Matching assemblies travel together. Front and rear bumper indices are not interchangeable.
struct Package { int head, grille, front, rear, tail; };
// What may be fitted to a kind of car. Every list holds only parts of its class and time: no lorry mirror on a sports car, no
// slim LED lamp on a car with chrome bumpers.
struct Family {
    std::vector<int> mix;                    // forms whose lines may flow into this one
    std::vector<Package> packs;
    std::vector<int> mirror, wheel, spoiler, hood, side, cabin, skirt, arch;
    float grilleY = 0;
};
enum Theme { HYPER, TOURING, EXECUTIVE, SQUARE, REAR, CITY, MUSCLE, TRUCK, VAN, ROUND, VINTAGE, ITALIAN, CLASSIC_V8, RALLY, WAGON, TRAIL, SHORT_TRAIL, FRONT_SPORT, CROSSOVER, FASTSEDAN, FAMILY_SUV, THEMES };
constexpr Theme themes[] = {
    HYPER, FASTSEDAN, EXECUTIVE, SQUARE, REAR, ITALIAN, CITY, MUSCLE, TRUCK, VAN, SQUARE, ROUND,
    HYPER, TOURING, EXECUTIVE, VINTAGE, ITALIAN, CLASSIC_V8, RALLY, ROUND, WAGON, TRAIL, SHORT_TRAIL, FRONT_SPORT,
    CROSSOVER, FAMILY_SUV
};
static_assert(std::size(themes)==std::size(designs));
const std::vector<Family>& families() {
    static const std::vector<Family> F = {
        /* HYPER */      {{1, 22, 12}, {{13, 19, 13, 11, 13}, {13, 19, 1, 1, 4}, {9, 19, 5, 11, 15}, {14, 19, 1, 1, 13}}, {1}, {9, 17, 20, 22, 23}, {0, 1, 1, 3}, {0}, {0, 0, 8}, {2, 6}, {3}, {1}},
        /* TOURING */    {{2, 5, 12}, {{14, 25, 5, 1, 14}, {14, 12, 5, 5, 8}, {6, 25, 2, 5, 14}, {5, 25, 5, 2, 16}}, {0, 1}, {17, 20, 22, 23}, {0, 0, 1}, {0, 0, 3}, {0, 0, 1}, {1, 2, 7}, {2}, {1}},
        /* EXECUTIVE */  {{3, 18}, {{6, 8, 7, 3, 8}, {6, 0, 2, 2, 11}, {16, 10, 2, 2, 0}, {6, 17, 7, 7, 0}, {7, 6, 12, 10, 1}}, {0}, {3, 4, 20, 22, 23}, {0, 0, 1}, {0}, {0, 0, 1, 2}, {1, 7}, {2}, {1}},
        /* SQUARE */     {{19}, {{4, 18, 9, 8, 6}, {3, 22, 8, 8, 6}, {2, 22, 8, 8, 6}, {4, 0, 9, 8, 7}}, {3}, {1, 10, 15, 16, 22}, {0, 0, 1, 2}, {0}, {0, 5}, {3, 8}, {1}, {1}},
        /* REAR */       {{17, 21}, {{15, 19, 6, 6, 1}, {5, 19, 6, 6, 7}, {15, 19, 10, 6, 16}}, {0, 1}, {9, 17, 20, 22, 23}, {0, 0, 1, 2}, {0}, {0}, {2, 8}, {2}, {1}},
        /* CITY */       {{14}, {{16, 1, 7, 7, 8}, {6, 13, 0, 0, 0}, {6, 6, 12, 10, 1}, {5, 18, 0, 7, 16}}, {0}, {1, 6, 16, 20, 22}, {0, 4, 4}, {0}, {0, 1}, {7, 8}, {2}, {1}},
        /* MUSCLE */     {{20, 6}, {{6, 3, 3, 3, 3}, {9, 3, 3, 3, 15}, {16, 16, 7, 5, 12}, {1, 3, 3, 3, 12}}, {0}, {8, 14, 17, 20, 22}, {0, 1, 1}, {0, 1, 2, 4}, {0, 1}, {2}, {2}, {1}},
        /* TRUCK */      {{16}, {{8, 3, 4, 4, 5}, {11, 5, 4, 4, 5}, {8, 16, 14, 4, 5}}, {4}, {7, 12, 18}, {0}, {0}, {0, 7}, {4}, {4, 5}, {2, 3, 4}},
        /* VAN */        {{13}, {{8, 0, 11, 9, 5}, {6, 13, 12, 9, 5}, {16, 18, 11, 9, 5}}, {4, 5}, {2, 12, 19, 20}, {0, 0, 4}, {0}, {0}, {4}, {1, 2}, {1}},
        /* ROUND */      {{8, 21, 17}, {{5, 19, 10, 5, 7}, {5, 21, 10, 0, 3}, {15, 19, 10, 5, 7}, {5, 19, 10, 5, 1}}, {0}, {1, 9, 10, 22}, {0, 1, 2}, {0}, {0}, {8, 2}, {2}, {1}},
        /* VINTAGE */    {{4}, {{15, 21, 15, 13, 10}, {0, 21, 15, 13, 10}, {15, 9, 15, 13, 3}, {0, 9, 15, 13, 9}}, {2}, {13, 13, 14}, {0}, {0}, {0}, {5}, {1}, {1}},
        /* ITALIAN */    {{5, 2, 21}, {{5, 23, 2, 5, 16}, {14, 23, 5, 5, 16}, {5, 9, 2, 5, 11}, {14, 19, 5, 1, 14}}, {0, 1}, {17, 20, 22, 23}, {0, 0, 1}, {0, 0, 3}, {0}, {1, 2}, {2}, {1}},
        // Hidden lamps scale with the available grille cut, which is too narrow on this form.
        /* CLASSIC_V8 */ {{6}, {{1, 3, 15, 13, 12}, {1, 22, 15, 13, 3}, {1, 3, 15, 13, 3}, {0, 3, 15, 13, 12}}, {2}, {8, 14, 15}, {0}, {0, 1, 4}, {0}, {5}, {1}, {1}},
        // The deep splitter folds back into the rally car's short nose at traffic detail.
        /* RALLY */      {{7, 3}, {{16, 1, 7, 3, 8}, {9, 1, 7, 7, 0}, {16, 12, 7, 3, 11}}, {0}, {9, 10, 11, 22}, {1, 2, 2}, {1}, {0, 1}, {3, 2}, {3}, {1}},
        /* WAGON */      {{9}, {{2, 22, 8, 8, 5}, {3, 18, 8, 8, 5}, {4, 22, 9, 8, 5}}, {3}, {1, 15, 16}, {0}, {0}, {0, 5}, {3}, {1}, {1}},
        /* TRAIL */      {{10}, {{0, 5, 4, 4, 3}, {2, 2, 4, 4, 5}, {2, 5, 4, 4, 6}}, {4}, {7, 12, 18}, {0}, {0}, {0, 7}, {4, 9}, {4, 5}, {2, 3, 4}},
        /* SHORT_TRAIL */{{11, 10}, {{2, 5, 4, 4, 5}, {0, 2, 4, 4, 5}, {3, 5, 4, 4, 3}}, {4}, {7, 12, 18}, {0}, {0}, {0}, {9, 4}, {5}, {3, 4}},
        /* FRONT_SPORT */{{12, 1, 8}, {{13, 19, 13, 3, 15}, {9, 19, 13, 5, 15}, {13, 12, 5, 11, 4}, {14, 25, 13, 3, 13}}, {1}, {9, 17, 20, 22, 23}, {0, 1, 1, 3}, {0, 3}, {0, 1}, {2, 8}, {3}, {1}},
        /* CROSSOVER */  {{15, 14}, {{8, 7, 14, 12, 8}, {6, 0, 14, 12, 11}, {7, 8, 14, 12, 0}, {16, 1, 14, 12, 1}}, {0}, {3, 6, 20, 22}, {0, 4}, {0}, {0, 1}, {7}, {4}, {2}},
        /* FASTSEDAN */  {{18, 3, 2}, {{6, 7, 7, 2, 8}, {14, 25, 2, 5, 14}, {7, 6, 12, 10, 1}, {16, 10, 7, 3, 11}}, {0}, {3, 20, 22, 23}, {0, 1}, {0}, {0, 0, 1, 2}, {7, 1}, {2}, {1}},
        /* FAMILY_SUV */ {{15}, {{6, 8, 14, 12, 11}, {8, 0, 14, 12, 8}, {16, 7, 14, 12, 1}}, {4}, {6, 12, 22}, {0, 4}, {0}, {0, 1}, {1}, {4}, {2}},
    };
    return F;
}
// ---- cars drawn as one design (vk_pages): chance only decides what the page leaves open, so every one of them holds together
struct Swatch { float r,g,b; int finish; };
const std::vector<Swatch>& paints(const std::string& set) {
    static const std::vector<Swatch> modern={
        {0.90f,0.90f,0.88f,2},{0.93f,0.93f,0.92f,0},{0.64f,0.65f,0.67f,1},{0.34f,0.36f,0.38f,1},{0.16f,0.17f,0.19f,1},{0.030f,0.032f,0.038f,1},{0.05f,0.11f,0.27f,1},{0.19f,0.31f,0.46f,1},
        {0.04f,0.19f,0.23f,1},{0.06f,0.17f,0.12f,1},{0.29f,0.03f,0.06f,1},{0.58f,0.03f,0.04f,2},{0.30f,0.22f,0.16f,1},{0.62f,0.56f,0.47f,1},{0.42f,0.47f,0.42f,0},{0.46f,0.47f,0.48f,0}};
    static const std::vector<Swatch> sport={
        {0.66f,0.02f,0.02f,0},{0.93f,0.66f,0.03f,0},{0.86f,0.27f,0.03f,1},{0.45f,0.60f,0.06f,1},{0.03f,0.17f,0.60f,1},{0.26f,0.54f,0.76f,0},{0.03f,0.25f,0.13f,1},{0.92f,0.92f,0.90f,2},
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
    if (!pagesOfClass(index).empty()) return randomPage(kit,rng,seed,index);
    const Family& fam=families()[themes[index]];
    const Theme theme=themes[index];
    auto one=[&](const std::vector<int>& v) { return v[rng.next()%v.size()]; };
    Spec s=designSpec(kit,index);
    const Package& pack=fam.packs[rng.next()%fam.packs.size()];
    s.seti(P_HEADLAMP,pack.head); s.seti(P_GRILLE,pack.grille); s.seti(P_BUMPER_F,pack.front); s.seti(P_BUMPER_R,pack.rear); s.seti(P_TAILLAMP,pack.tail);
    s.seti(P_MIRROR,one(fam.mirror)); s.seti(P_WHEEL,one(fam.wheel)); s.seti(P_SPOILER,one(fam.spoiler)); s.seti(P_HOOD_MOD,one(fam.hood));
    s.seti(P_SIDE_FORM,one(fam.side)); s.seti(P_CABIN,one(fam.cabin)); s.seti(P_SKIRT,one(fam.skirt)); s.seti(P_ARCH_TRIM,one(fam.arch));
    if (theme==VAN) s.seti(P_TWOTONE,rng.pick({0,0,1}));
    if (theme==VINTAGE || theme==CLASSIC_V8) { s.seti(P_BRIGHT,0); s.seti(P_WINDOW_TRIM,1); }

    // The lines: the design's own form, with up to about half of a related one mixed in
    const int second=one(fam.mix);
    if (second!=s.geti(P_FORM)) { s.seti(P_FORM_B,second); s.set(P_FORM_MIX,0.10f+0.45f*rng.unit()); }
    auto vary=[&](int p,float d){ s.set(p,s.get(p)+rng.spread(d)); };
    for (int p:{P_FRONT_OH,P_REAR_OH}) vary(p,0.07f);
    vary(P_WHEELBASE,0.035f); vary(P_ROOF,0.05f); vary(P_WIDTH,0.022f); vary(P_RIDE,0.012f); vary(P_WHEEL_SIZE,0.03f);
    // Leave room at the outer shoulder for 50 mm of bump travel. Keep the
    // original stance distribution on high-clearance cars and manual edits.
    if (const float gap = formArchGap(s); gap > 0)
        s.set(P_RIDE, std::max(s.get(P_RIDE), 0.050f - gap));
    for (int p:{P_BOX,P_BELT,P_TUMBLE,P_RAKE,P_DASH_AXLE,P_WS_RAKE,P_RW_RAKE,P_NOSE_H,P_DECK_H,P_NOSE_CURVE,P_TAIL_CURVE,P_ROOF_CROWN,P_CPILLAR}) vary(p,0.28f);
    for (int p:{P_ARCH_SPREAD,P_FENDER_R,P_FENDER_F,P_FLARE_F,P_FLARE_R,P_FACE,P_HOOD_LINE,P_CREASE,P_SWAGE,P_DLO_KICK}) vary(p,0.34f);
    // Preserve the daylight opening as the roof and belt vary. A higher
    // roof carries part of the shoulder up with it, especially on the van.
    const bool upright = theme==TRAIL || theme==SHORT_TRAIL || theme==VAN || theme==TRUCK;
    const float roof = s.get(P_ROOF);
    const float shoulder = theme==TRAIL ? 0.62f : theme==VAN ? 0.48f : theme==TRUCK ? 0.24f :
                           theme==SHORT_TRAIL ? 0.14f : theme==CITY || theme==CROSSOVER ? -0.20f : 0.f;
    s.set(P_BELT, shoulder + 0.52f*s.get(P_BELT) + 1.8f*roof);
    s.set(P_WS_RAKE, 0.62f*s.get(P_WS_RAKE));
    s.set(P_RW_RAKE, 0.60f*s.get(P_RW_RAKE));
    s.set(P_DLO_KICK, (upright ? 0.35f : 0.64f)*s.get(P_DLO_KICK));
    if (upright) {
        s.set(P_CPILLAR, 0.50f*s.get(P_CPILLAR));
        s.set(P_BOX, 0.40f*s.get(P_BOX)-0.15f);
        s.seti(P_SIDE_STRIP,theme==VAN ? 1 : 3);
    }
    const bool shallow = theme==CITY || theme==CROSSOVER || theme==FAMILY_SUV;
    // The base flank already has an upper crease and a rising lower swage.
    // Keep the unpressed variants light instead of cutting a second outline.
    if (!s.geti(P_SIDE_FORM) && (shallow || theme==EXECUTIVE || theme==FASTSEDAN)) {
        s.set(P_CREASE,0.36f + 0.58f*s.get(P_CREASE));
        s.set(P_SWAGE,0.29f + 0.56f*s.get(P_SWAGE));
    }
    s.set(P_SIDE_DEPTH,(shallow ? -0.75f : -0.45f)+rng.spread(shallow ? 0.18f : 0.30f));
    s.set(P_HEAD_SIZE,(pack.head<4 ? 0.3f : 0.45f)+rng.spread(0.30f)); vary(P_HEAD_SLANT,0.25f);
    s.set(P_HEAD_Y,0.70f+rng.spread(0.25f));
    s.set(P_TAILL_SIZE,0.10f+rng.spread(0.40f)); vary(P_TAILL_Y,0.18f);
    s.set(P_GRILLE_W,rng.spread(0.40f)); s.set(P_GRILLE_H,rng.spread(0.35f)); s.set(P_GRILLE_Y,rng.spread(0.25f));
    if (theme==CLASSIC_V8) {
        s.set(P_HEAD_SIZE,0.90f+0.25f*s.get(P_HEAD_SIZE));
        s.set(P_GRILLE_W,0.80f+0.4f*s.get(P_GRILLE_W));
        s.set(P_GRILLE_H,0.80f+0.4f*s.get(P_GRILLE_H));
    }
    if (theme==TRUCK || theme==VAN || theme==TRAIL || theme==SHORT_TRAIL || theme==CROSSOVER || theme==FAMILY_SUV) {
        // A tall nose carries big lamps and a big grille, as real trucks, vans and SUVs do: small ones on a tall, blank
        // face read as a cartoon face. These draws use their own stream so the rest of the car stays what its seed gave.
        uint32_t h=seed*2246822519u+0x9E37u; auto u=[&]{ h^=h<<13; h^=h>>17; h^=h<<5; return float(h%10000)/10000.f; };
        s.set(P_HEAD_SIZE,std::min(1.f,0.70f+0.30f*u()));
        s.set(P_GRILLE_W,0.35f+0.55f*u()); s.set(P_GRILLE_H,0.45f+0.50f*u());
    }

    // Lamps: most cars get a headlamp designed for them the way lamps of their kind and era are built (golden-ratio
    // proportions, real construction), and a generated tail lamp of a family that suits them. Sealed-beam classics
    // keep their standard round and rectangular lamps.
    struct LampStyle { int era, build, n, tails[4]; };
    static const LampStyle lampStyle[THEMES]={
        /* HYPER */ {4,0,4,{5,1,0,7}}, /* TOURING */ {3,0,3,{0,1,2}}, /* EXECUTIVE */ {3,1,3,{0,2,7}}, /* SQUARE */ {1,2,3,{3,6,0}},
        /* REAR */ {2,0,3,{4,5,1}}, /* CITY */ {3,1,3,{0,7,3}}, /* MUSCLE */ {2,0,3,{3,2,4}}, /* TRUCK */ {2,2,1,{6}}, /* VAN */ {3,2,1,{6}},
        /* ROUND */ {3,1,2,{4,0}}, /* VINTAGE */ {0,1,2,{4,3}}, /* ITALIAN */ {3,0,3,{4,1,5}}, /* CLASSIC_V8 */ {0,1,2,{3,4}},
        /* RALLY */ {1,1,2,{3,0}}, /* WAGON */ {2,1,3,{6,0,2}}, /* TRAIL */ {3,2,2,{6,3}}, /* SHORT_TRAIL */ {2,2,2,{6,4}},
        /* FRONT_SPORT */ {4,0,3,{1,5,0}}, /* CROSSOVER */ {3,2,4,{0,2,6,7}}, /* FASTSEDAN */ {3,1,4,{0,1,2,7}},
        /* FAMILY_SUV */ {3,2,3,{6,0,7}}};
    const LampStyle& ls=lampStyle[theme];
    const uint32_t lampSeed=rng.next();
    const bool designed=pack.head>=4 && ls.era>0 && rng.unit()<0.85f;
    if (designed) {
        int era=ls.era; const float u=rng.unit();
        if (u<0.15f) era=std::max(1,era-1); else if (u>0.88f) era=std::min(4,era+1);
        LampSpec lamp=designLamp(lampSeed,era,ls.build);
        // Carry the bonnet edge across a modern saloon or hatch instead
        // of fitting a single round lens into its wide headlight bay.
        if (lamp.family==LF_YUVARLAK && (theme==CITY || theme==EXECUTIVE || theme==FASTSEDAN))
            lamp=designLamp(lampSeed,4,ls.build);
        s.lamp=saveLamp(lamp);
        s.seti(P_HEADLAMP,kitModCount(kit,MS_HEADLAMP));
    }
    if (rng.unit()<0.75f) {
        const int style=ls.tails[rng.next()%uint32_t(ls.n)];
        s.seti(P_TAILLAMP,tailLampGenKind(style,int(rng.next()%uint32_t(tailLampGenPerStyle()))));
    }
    // Otherwise preserve the existing custom lamp slot (and older .vveh IDs). Vary real workshop
    // geometry and optics within the selected family, with the same fit solver as manual edits.
    if (!designed && pack.head>=4 && rng.unit()<0.64f) {
        LampSpec l=lampTemplate(pack.head);
        l.sweep+=rng.spread(0.028f);
        l.vcurv+=rng.spread(0.28f);
        l.frit=0.0042f+rng.spread(0.001f);
        if (pack.head!=4) {
            l.finish=rng.pick({LFI_GUNMETAL,LFI_SIYAH,LFI_KOYU_KROM});
            l.led=rng.pick({LLED_SOGUK,LLED_NOTR});
        }
        for (auto& g:l.groups) {
            if(g.type==LP_PROJEKTOR) g.style=rng.pick({0,2,3});
            if(g.type==LP_HUCRE) g.style=rng.pick({0,1});
            if(g.type==LP_MATRIS) g.count=rng.pick({3,4,5});
        }
        s.lamp=saveLamp(l);
        s.seti(P_HEADLAMP,kitModCount(kit,MS_HEADLAMP));
    }
    static constexpr float swatches[][3]={
        {0.63f,0.035f,0.045f},{0.25f,0.02f,0.045f},{0.85f,0.29f,0.06f},{0.96f,0.70f,0.08f},
        {0.045f,0.21f,0.17f},{0.43f,0.55f,0.48f},{0.05f,0.12f,0.24f},{0.15f,0.36f,0.60f},
        {0.90f,0.90f,0.86f},{0.64f,0.65f,0.67f},{0.32f,0.34f,0.37f},{0.06f,0.07f,0.09f},
        {0.43f,0.29f,0.16f},{0.70f,0.60f,0.44f},{0.27f,0.10f,0.21f},{0.14f,0.35f,0.36f}};
    const auto& rgb=swatches[rng.next()%std::size(swatches)];
    const float exposure=1+rng.spread(0.18f);
    for (int k=0;k<3;++k) s.set(P_PAINT_R+k,exposure*rgb[k]);
    s.seti(P_FINISH,rng.pick({0,1,1,1,2,2,4}));
    s.seti(P_RIM_COLOR,rng.pick({0,1,2,3}));
    if (theme==HYPER || theme==FRONT_SPORT || theme==TOURING || theme==ITALIAN || theme==REAR || theme==RALLY || theme==MUSCLE)
        s.seti(P_CALIPER,rng.pick({1,2,6}));
    {   // the tail lamp's finish (frame and tray, lens tint), from its own stream so the rest of the car stays what its seed gave
        uint32_t h=seed*2654435761u+0x51ED27u; auto nx=[&]{ h^=h<<13; h^=h>>17; h^=h<<5; return h; };
        const bool sporty=theme==HYPER || theme==FRONT_SPORT || theme==ITALIAN || theme==REAR || theme==RALLY;
        const bool classic=theme==VINTAGE || theme==CLASSIC_V8 || theme==MUSCLE || theme==ROUND;
        const bool work=theme==TRUCK || theme==VAN || theme==TRAIL || theme==SHORT_TRAIL;
        const uint32_t a=nx()%100, b=nx()%100;
        int trim=0, lens=0;
        if (sporty) { trim=a<22?4:a<40?1:a<50?3:a<56?5:0; lens=b<25?2:b<40?3:0; }
        else if (classic) { trim=a<30?2:0; lens=b<12?1:0; }
        else if (work) { trim=a<30?1:a<40?3:0; lens=b<10?2:0; }
        else { trim=a<14?1:a<22?3:a<28?5:a<32?4:0; lens=b<14?2:b<20?3:b<24?4:0; }
        s.seti(P_TAIL_TRIM,trim); s.seti(P_TAIL_LENS,lens);
    }
    std::snprintf(s.name,sizeof(s.name),"V%02d-%08X",index+1,unsigned(seed));
    return s;
}
} // namespace vg
