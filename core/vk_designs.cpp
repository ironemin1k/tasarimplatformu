// Class recipes fitted offline with fitDimensions. Keep the hot path to parameter writes only.
// Each row starts with the body donor followed by physical slider values, not kit byte offsets.
#include "vehgen.h"
#include "vk_lamp.h"
#include <algorithm>
#include <cstdio>
#include <iterator>

namespace vg {
namespace {
struct Setting { int param; float value; };
struct Design { const char* name; int body; std::vector<Setting> settings; };
const Design designs[] = {
    {"Orta motorlu hiper spor", 0, {
        {P_STYLE, 4}, {P_CREASE, -0.4f}, {P_SWAGE, 0.7f}, {P_BOX, -0.7f}, {P_FENDER_F, 0.35f},
        {P_FENDER_R, 0.5f}, {P_TYRE_W, 0.12f}, {P_DASH_AXLE, -1}, {P_HEADLAMP, 9}, {P_GRILLE, 8},
        {P_WHEEL, 17}, {P_TAILLAMP, 9}, {P_BUMPER_F, 1}, {P_BUMPER_R, 1}, {P_HOOD_MOD, 0},
        {P_SPOILER, 1}, {P_MIRROR, 1}, {P_PAINT_R, 0.1f}, {P_PAINT_G, 0.16f}, {P_PAINT_B, 0.34f},
        {P_HEAD_SIZE, 1}, {P_ARCH_SPREAD, 0.7f}, {P_CPILLAR, 0.5f}, {P_DLO_KICK, 0}, {P_NOSE_DROP, 0.6f},
        {P_CHIN, 0.2f}, {P_WS_RAKE, -0.2f}, {P_BELT, -0.2f}, {P_SIDE_INTAKE, 1}, {P_HEAD_Y, 0.9f},
        {P_NOSE_H, -0.8f}, {P_ENGINE, 0}, {P_INTAKE, 1}, {P_GRILLE_W, 1}, {P_GRILLE_H, 1},
        {P_WHEEL_SIZE, 0.1f}, {P_FACE, 0.6f}, {P_HOOD_LINE, 0.2f}, {P_SIDE_FORM, 3}, {P_SIDE_DEPTH, 0},
        {P_CABIN, 6}, {P_FRONT_OH, -0.05153f}, {P_REAR_OH, -0.13953f}, {P_WHEELBASE, 0.01569f}, {P_WIDTH, 0.02137f},
        {P_ROOF, 0.06216f}, {P_TYRE_D, 0.00787f}}},
    {"Premium coupé", 4, {
        {P_STYLE, 2}, {P_CREASE, 0.9f}, {P_SWAGE, 0.3f}, {P_DOORS, 1}, {P_BOX, -0.15f},
        {P_FENDER_R, 0.35f}, {P_HEADLAMP, 6}, {P_GRILLE, 7}, {P_WHEEL, 20}, {P_TAILLAMP, 0},
        {P_BUMPER_F, 7}, {P_BUMPER_R, 2}, {P_HOOD_MOD, 0}, {P_SPOILER, 1}, {P_MIRROR, 0},
        {P_PAINT_R, 0.55f}, {P_PAINT_G, 0.57f}, {P_PAINT_B, 0.6f}, {P_ARCH_SPREAD, -0.3f}, {P_CPILLAR, 0.1f},
        {P_DLO_KICK, 0.4f}, {P_NOSE_DROP, 0.45f}, {P_HEAD_SIZE, 1}, {P_WS_RAKE, 0}, {P_BELT, -0.1f},
        {P_HEAD_Y, 0.9f}, {P_NOSE_H, -0.8f}, {P_DASH_AXLE, -0.6f}, {P_GRILLE_W, 1}, {P_GRILLE_H, 1},
        {P_INTAKE, 0.6f}, {P_WHEEL_SIZE, 0.12f}, {P_FACE, 0.7f}, {P_HOOD_LINE, 0.6f}, {P_NOSE_FORM, 2},
        {P_SIDE_FORM, 1}, {P_CABIN, 7}, {P_TAILL_SIZE, 0.80f}, {P_SIDE_DEPTH, -0.45f}, {P_REAR_OH, -0.13694f},
        {P_WHEELBASE, -0.08439f}, {P_WIDTH, -0.03745f}, {P_ROOF, -0.05537f}, {P_TYRE_D, -0.07087f}}},
    {"Üst orta sınıf sedan", 5, {
        {P_STYLE, 1}, {P_CREASE, 0.5f}, {P_SWAGE, 0.7f}, {P_DOORS, 2}, {P_BOX, 0.15f},
        {P_HEADLAMP, 6}, {P_GRILLE, 0}, {P_WHEEL, 22}, {P_TAILLAMP, 11}, {P_BUMPER_F, 2},
        {P_BUMPER_R, 2}, {P_HOOD_MOD, 0}, {P_SPOILER, 0}, {P_PAINT_R, 0.06f}, {P_PAINT_G, 0.07f},
        {P_PAINT_B, 0.09f}, {P_ARCH_SPREAD, -0.3f}, {P_CPILLAR, 0}, {P_DLO_KICK, -0.6f}, {P_NOSE_DROP, 0.35f},
        {P_HEAD_SIZE, 1}, {P_WS_RAKE, 0}, {P_DECK_LEN, -0.6f}, {P_MIRROR, 0}, {P_ROOFLINE, -0.12f},
        {P_HEAD_Y, 0.8f}, {P_NOSE_H, -0.5f}, {P_WINDOW_TRIM, 1}, {P_DASH_AXLE, -0.9f}, {P_GRILLE_W, 1},
        {P_GRILLE_H, 1}, {P_INTAKE, -0.4f}, {P_WHEEL_SIZE, 0.1f}, {P_FACE, 0.3f}, {P_HOOD_LINE, 0.6f},
        {P_NOSE_FORM, 4}, {P_SIDE_FORM, 4}, {P_CABIN, 1}, {P_FRONT_OH, 0.02878f}, {P_REAR_OH, -0.13176f},
        {P_WHEELBASE, -0.09647f}, {P_WIDTH, -0.04137f}, {P_ROOF, -0.00894f}, {P_TYRE_D, -0.10709f}}},
    {"90'lar kompakt sedan", 3, {
        {P_STYLE, 1}, {P_CREASE, 0.4f}, {P_SWAGE, -0.4f}, {P_DOORS, 2}, {P_BOX, 0.7f},
        {P_ROOFLINE, -0.45f}, {P_BELT, -0.4f}, {P_TYRE_W, -0.1f}, {P_HEADLAMP, 3}, {P_GRILLE, 18},
        {P_WHEEL, 15}, {P_TAILLAMP, 6}, {P_BUMPER_F, 8}, {P_BUMPER_R, 8}, {P_HOOD_MOD, 0},
        {P_SPOILER, 0}, {P_PAINT_R, 0.5f}, {P_PAINT_G, 0.07f}, {P_PAINT_B, 0.08f}, {P_ARCH_SPREAD, -0.9f},
        {P_CPILLAR, 0}, {P_DLO_KICK, -0.7f}, {P_HEAD_SIZE, 1}, {P_WS_RAKE, -0.4f}, {P_DECK_LEN, -0.3f},
        {P_MIRROR, 3}, {P_HEAD_Y, 0.9f}, {P_NOSE_H, -0.8f}, {P_DASH_AXLE, -0.6f}, {P_GRILLE_W, 1},
        {P_GRILLE_H, 0.5f}, {P_WHEEL_SIZE, 0.02f}, {P_FACE, -0.5f}, {P_HOOD_LINE, 0.4f}, {P_SKIRT, 2},
        {P_SIDE_STRIP, 1}, {P_CALIPER, 6}, {P_SIDE_FORM, 5}, {P_SIDE_DEPTH, -0.3f}, {P_CABIN, 3},
        {P_FRONT_OH, -0.02894f}, {P_REAR_OH, -0.23271f}, {P_WHEELBASE, -0.07576f}, {P_WIDTH, -0.07078f}, {P_ROOF, -0.04522f},
        {P_TYRE_D, -0.09606f}}},
    {"Arkadan motorlu spor", 8, {
        {P_STYLE, 8}, {P_CREASE, -1.0f}, {P_SWAGE, -0.6f}, {P_BOX, -0.6f}, {P_FENDER_F, 0.5f},
        {P_FENDER_R, 0.4f}, {P_SPOILER, 0}, {P_HEADLAMP, 0}, {P_GRILLE, 19}, {P_WHEEL, 22},
        {P_TAILLAMP, 1}, {P_BUMPER_F, 6}, {P_BUMPER_R, 6}, {P_HOOD_MOD, 0}, {P_PAINT_R, 0.78f},
        {P_PAINT_G, 0.62f}, {P_PAINT_B, 0.1f}, {P_ARCH_SPREAD, 0.8f}, {P_CPILLAR, 0.2f}, {P_DLO_KICK, 0.1f},
        {P_NOSE_DROP, 0.75f}, {P_HEAD_SIZE, 0.8f}, {P_MIRROR, 1}, {P_BELT, -0.15f}, {P_HEAD_Y, 1},
        {P_NOSE_H, -0.8f}, {P_INTAKE, 1}, {P_WHEEL_SIZE, 0.1f}, {P_FACE, 0.2f}, {P_HOOD_LINE, -1},
        {P_CABIN, 2}, {P_REAR_OH, 0.02612f}, {P_WHEELBASE, -0.00329f}, {P_WIDTH, -0.00706f}, {P_ROOF, 0.03749f},
        {P_TYRE_D, -0.01732f}}},
    {"Önden motorlu GT", 8, {
        {P_STYLE, 3}, {P_CREASE, 0.2f}, {P_SWAGE, 0.8f}, {P_BOX, -0.45f}, {P_FENDER_F, 0.3f},
        {P_FENDER_R, 0.6f}, {P_DASH_AXLE, 0.5f}, {P_HEADLAMP, 9}, {P_GRILLE, 12}, {P_WHEEL, 17},
        {P_TAILLAMP, 9}, {P_BUMPER_F, 5}, {P_BUMPER_R, 5}, {P_HOOD_MOD, 3}, {P_SPOILER, 0},
        {P_MIRROR, 1}, {P_PAINT_R, 0.62f}, {P_PAINT_G, 0.03f}, {P_PAINT_B, 0.04f}, {P_ARCH_SPREAD, 0.6f},
        {P_CPILLAR, 0.3f}, {P_DLO_KICK, 0.2f}, {P_NOSE_DROP, 0.9f}, {P_HEAD_SIZE, 1}, {P_BELT, -0.3f},
        {P_HEAD_Y, 0.9f}, {P_NOSE_H, -0.8f}, {P_GRILLE_W, 1}, {P_GRILLE_H, 0.6f}, {P_INTAKE, 1},
        {P_WHEEL_SIZE, 0.12f}, {P_FACE, 0.8f}, {P_HOOD_LINE, 0.7f}, {P_FENDER_VENT, 3}, {P_NOSE_FORM, 6},
        {P_SIDE_FORM, 8}, {P_CABIN, 2}, {P_TAILL_SIZE, 0.80f}, {P_SIDE_DEPTH, -0.45f}, {P_REAR_OH, 0.04682f},
        {P_WHEELBASE, -0.05333f}, {P_WIDTH, 0.02529f}, {P_ROOF, -0.10761f}}},
    {"Kompakt hatchback", 1, {
        {P_STYLE, 5}, {P_CREASE, 0.9f}, {P_SWAGE, 0.8f}, {P_DOORS, 2}, {P_ROOFLINE, 0.4f},
        {P_BOX, 0.2f}, {P_HEADLAMP, 6}, {P_GRILLE, 13}, {P_WHEEL, 20}, {P_TAILLAMP, 8},
        {P_BUMPER_F, 7}, {P_BUMPER_R, 7}, {P_HOOD_MOD, 0}, {P_SPOILER, 4}, {P_PAINT_R, 0.75f},
        {P_PAINT_G, 0.77f}, {P_PAINT_B, 0.8f}, {P_ARCH_SPREAD, -0.4f}, {P_CPILLAR, 1}, {P_DLO_KICK, 0.8f},
        {P_NOSE_DROP, 0.5f}, {P_HEAD_SIZE, 1}, {P_MIRROR, 0}, {P_DASH_AXLE, -1}, {P_BELT, 0.2f},
        {P_RAKE, 0.45f}, {P_FENDER_R, 0.4f}, {P_RW_RAKE, -0.3f}, {P_ROOF_CROWN, 0.8f}, {P_HEAD_Y, 0.9f},
        {P_NOSE_H, -0.8f}, {P_WS_RAKE, 0.3f}, {P_GRILLE_W, 1}, {P_GRILLE_H, 0.4f}, {P_INTAKE, 1},
        {P_WHEEL_SIZE, 0.12f}, {P_FACE, 1}, {P_HOOD_LINE, 0.6f}, {P_NOSE_FORM, 2}, {P_SIDE_FORM, 2},
        {P_SIDE_DEPTH, -0.4f}, {P_CABIN, 7}, {P_REAR_OH, 0.24353f}, {P_WHEELBASE, 0.00188f}, {P_WIDTH, -0.02078f},
        {P_ROOF, 0.02298f}, {P_TYRE_D, -0.02205f}}},
    {"Muscle coupé", 8, {
        {P_STYLE, 3}, {P_CREASE, 0.7f}, {P_SWAGE, 0.6f}, {P_DOORS, 1}, {P_BOX, 0.5f},
        {P_FENDER_R, 0.7f}, {P_DASH_AXLE, 0.5f}, {P_HEADLAMP, 3}, {P_GRILLE, 3}, {P_WHEEL, 14},
        {P_TAILLAMP, 2}, {P_BUMPER_F, 3}, {P_BUMPER_R, 3}, {P_HOOD_MOD, 4}, {P_SPOILER, 1},
        {P_MIRROR, 0}, {P_PAINT_R, 0.8f}, {P_PAINT_G, 0.34f}, {P_PAINT_B, 0.05f}, {P_ARCH_SPREAD, 0.3f},
        {P_CPILLAR, 0.8f}, {P_DLO_KICK, 0.6f}, {P_HEAD_SIZE, 1}, {P_NOSE_DROP, 0.1f}, {P_HEAD_Y, 1},
        {P_NOSE_H, -0.4f}, {P_ENGINE, 4}, {P_GRILLE_W, 1}, {P_GRILLE_H, 0.4f}, {P_WHEEL_SIZE, 0.1f},
        {P_FACE, 0.7f}, {P_HOOD_LINE, 1}, {P_NOSE_FORM, 2}, {P_SIDE_FORM, 1}, {P_CABIN, 2},
        {P_REAR_OH, 0.12965f}, {P_WHEELBASE, -0.03608f}, {P_WIDTH, -0.00510f}, {P_ROOF, -0.01039f}, {P_TYRE_D, 0.00787f}}},
    {"Çift kabin pikap", 7, {
        {P_STYLE, 11}, {P_CREASE, 0.0f}, {P_SWAGE, 0.3f}, {P_DOORS, 2}, {P_BOX, 0.3f},
        {P_HEADLAMP, 8}, {P_GRILLE, 3}, {P_WHEEL, 7}, {P_TAILLAMP, 5}, {P_BUMPER_F, 4},
        {P_BUMPER_R, 4}, {P_HOOD_MOD, 0}, {P_MIRROR, 4}, {P_PAINT_R, 0.2f}, {P_PAINT_G, 0.3f},
        {P_PAINT_B, 0.42f}, {P_ARCH_SPREAD, -0.6f}, {P_FLARE_F, 0.6f}, {P_FLARE_R, 0.6f}, {P_HEAD_SIZE, 1},
        {P_WS_RAKE, -0.4f}, {P_BELT, 0.25f}, {P_DASH_AXLE, 0.3f}, {P_HEAD_Y, 0.6f}, {P_GRILLE_H, 1},
        {P_GRILLE_W, 1}, {P_WINDOW_TRIM, 1}, {P_WHEEL_SIZE, 0.02f}, {P_FACE, 0}, {P_HOOD_LINE, 0.8f},
        {P_ARCH_TRIM, 2}, {P_SKIRT, 5}, {P_SIDE_FORM, 4}, {P_CABIN, 4}, {P_REAR_OH, -0.00235f},
        {P_WHEELBASE, 0.00361f}, {P_WIDTH, -0.00510f}, {P_ROOF, 0.02443f}, {P_TYRE_D, -0.00157f}}},
    {"Yolcu minibüsü", 2, {
        {P_STYLE, 10}, {P_CREASE, 0.2f}, {P_SWAGE, -0.3f}, {P_DOORS, 2}, {P_TWOTONE, 0},
        {P_HEADLAMP, 8}, {P_GRILLE, 18}, {P_WHEEL, 12}, {P_TAILLAMP, 5}, {P_BUMPER_F, 11},
        {P_BUMPER_R, 9}, {P_HOOD_MOD, 0}, {P_SPOILER, 0}, {P_PAINT_R, 0.62f}, {P_PAINT_G, 0.2f},
        {P_PAINT_B, 0.1f}, {P_ARCH_SPREAD, -0.7f}, {P_DASH_AXLE, -1}, {P_WS_RAKE, -0.35f}, {P_HEAD_SIZE, 0.66f},
        {P_CPILLAR, 0.3f}, {P_MIRROR, 5}, {P_RW_RAKE, -0.45f}, {P_TUMBLE, -0.6f}, {P_HEAD_Y, 0.50f},
        {P_WINDOW_TRIM, 1}, {P_WHEEL_SIZE, 0}, {P_FACE, -1}, {P_SKIRT, 1}, {P_SIDE_FORM, 5},
        {P_SIDE_DEPTH, -0.68f}, {P_CABIN, 4}, {P_NOSE_FORM, 4}, {P_BOX, 0.62f}, {P_NOSE_EDGE, 0.68f},
        {P_ROOF_CROWN, -0.45f}, {P_TAILL_SIZE, 0.85f}, {P_TAILL_X, -0.8f}, {P_RAKE, 0.10f}, {P_GRILLE_W, 0.8f},
        {P_GRILLE_H, 0.75f}, {P_BELT, 0.6f}, {P_REAR_OH, 0.00282f}, {P_WIDTH, -0.00216f}, {P_ROOF, -0.02055f},
        {P_TYRE_D, -0.00630f}}},
    {"90'lar köşeli coupé", 3, {
        {P_STYLE, 1}, {P_CREASE, 0.6f}, {P_SWAGE, 0.0f}, {P_DOORS, 1}, {P_BOX, 0.65f},
        {P_FENDER_F, 0.3f}, {P_FENDER_R, 0.4f}, {P_ROOFLINE, -0.1f}, {P_HEADLAMP, 4}, {P_GRILLE, 18},
        {P_WHEEL, 22}, {P_TAILLAMP, 3}, {P_BUMPER_F, 9}, {P_BUMPER_R, 8}, {P_HOOD_MOD, 0},
        {P_SPOILER, 2}, {P_PAINT_R, 0.16f}, {P_PAINT_G, 0.28f}, {P_PAINT_B, 0.62f}, {P_ARCH_SPREAD, -0.5f},
        {P_CPILLAR, 0.3f}, {P_DLO_KICK, -0.2f}, {P_HEAD_SIZE, 1}, {P_WS_RAKE, -0.4f}, {P_MIRROR, 3},
        {P_HEAD_Y, 0.9f}, {P_NOSE_H, -0.8f}, {P_ENGINE, 2}, {P_DASH_AXLE, -0.5f}, {P_GRILLE_W, 1},
        {P_GRILLE_H, 0.5f}, {P_INTAKE, 1}, {P_WHEEL_SIZE, 0.06f}, {P_FACE, 0.3f}, {P_HOOD_LINE, 0.5f},
        {P_NOSE_FORM, 4}, {P_SIDE_FORM, 5}, {P_CABIN, 3}, {P_REAR_OH, -0.05929f}, {P_WHEELBASE, -0.08784f},
        {P_WIDTH, -0.04529f}, {P_ROOF, -0.10035f}, {P_TYRE_D, -0.05984f}}},
    {"90'lar yuvarlak coupé", 8, {
        {P_STYLE, 3}, {P_CREASE, -1.0f}, {P_SWAGE, -0.2f}, {P_DOORS, 1}, {P_BOX, -0.8f},
        {P_FENDER_F, 0.4f}, {P_FENDER_R, 0.6f}, {P_HEADLAMP, 5}, {P_GRILLE, 19}, {P_WHEEL, 1},
        {P_TAILLAMP, 7}, {P_BUMPER_F, 10}, {P_BUMPER_R, 0}, {P_HOOD_MOD, 0}, {P_SPOILER, 2},
        {P_MIRROR, 0}, {P_PAINT_R, 0.85f}, {P_PAINT_G, 0.85f}, {P_PAINT_B, 0.84f}, {P_ARCH_SPREAD, 0.5f},
        {P_CPILLAR, 0.4f}, {P_DLO_KICK, 0.3f}, {P_NOSE_DROP, 1}, {P_HEAD_SIZE, 0.9f}, {P_BELT, -0.35f},
        {P_HEAD_Y, 0.4f}, {P_NOSE_H, -0.8f}, {P_ENGINE, 2}, {P_INTAKE, 0.6f}, {P_GRILLE_W, 0.6f},
        {P_WHEEL_SIZE, 0.08f}, {P_FACE, -0.3f}, {P_HOOD_LINE, -0.5f}, {P_NOSE_FORM, 5}, {P_SIDE_FORM, 3},
        {P_CABIN, 8}, {P_REAR_OH, 0.02612f}, {P_WHEELBASE, -0.09647f}, {P_WIDTH, -0.04529f}, {P_ROOF, -0.10906f},
        {P_TYRE_D, -0.07244f}}},
    {"Kama hiper spor", 0, {
        {P_STYLE, 4}, {P_CREASE, 0.9f}, {P_SWAGE, 0.9f}, {P_BOX, 0.5f}, {P_FENDER_F, 0},
        {P_FENDER_R, 0.2f}, {P_TYRE_W, 0.12f}, {P_DASH_AXLE, -1}, {P_HEADLAMP, 6}, {P_GRILLE, 19},
        {P_WHEEL, 17}, {P_TAILLAMP, 4}, {P_BUMPER_F, 13}, {P_BUMPER_R, 11}, {P_SPOILER, 1},
        {P_MIRROR, 1}, {P_PAINT_R, 0.42f}, {P_PAINT_G, 0.62f}, {P_PAINT_B, 0.08f}, {P_NOSE_DROP, 1},
        {P_ARCH_SPREAD, 0.3f}, {P_SIDE_INTAKE, 0.8f}, {P_NOSE_EDGE, 1}, {P_HEAD_SIZE, 0.85f}, {P_INTAKE, 1},
        {P_DIFFUSER, 0.6f}, {P_WS_RAKE, 0.6f}, {P_CPILLAR, 0.4f}, {P_WHEEL_SIZE, 0.12f}, {P_FACE, 1},
        {P_HOOD_LINE, 0.6f}, {P_HOOD_MOD, 0}, {P_NOSE_H, -0.7f}, {P_NOSE_RAKE, 0.7f}, {P_NOSE_FORM, 3},
        {P_SIDE_FORM, 1}, {P_CABIN, 6}, {P_HEAD_SLANT, 0.75f}, {P_HEAD_Y, 0.94f}, {P_SIDE_DEPTH, -0.45f},
        {P_TAILL_SIZE, 0.95f}, {P_REAR_OH, -0.05412f}, {P_WHEELBASE, -0.01882f}, {P_WIDTH, -0.01686f}, {P_ROOF, 0.00412f},
        {P_TYRE_D, -0.03150f}}},
    {"Büyük GT", 8, {
        {P_STYLE, 3}, {P_CREASE, 0.1f}, {P_SWAGE, 0.6f}, {P_BOX, -0.3f}, {P_FENDER_F, 0.3f},
        {P_FENDER_R, 0.7f}, {P_DASH_AXLE, 0.8f}, {P_HEADLAMP, 6}, {P_GRILLE, 8}, {P_WHEEL, 20},
        {P_TAILLAMP, 11}, {P_BUMPER_F, 5}, {P_BUMPER_R, 1}, {P_HOOD_MOD, 0}, {P_MIRROR, 1},
        {P_PAINT_R, 0.2f}, {P_PAINT_G, 0.26f}, {P_PAINT_B, 0.3f}, {P_ARCH_SPREAD, 0.6f}, {P_CPILLAR, 0.3f},
        {P_DLO_KICK, 0.4f}, {P_NOSE_DROP, 0.5f}, {P_GRILLE_W, 1}, {P_GRILLE_H, 1}, {P_HEAD_SIZE, 0.7f},
        {P_NOSE_EDGE, 0.4f}, {P_DOORS, 1}, {P_WHEEL_SIZE, 0.12f}, {P_FENDER_VENT, 3}, {P_HOOD_LINE, 0.8f},
        {P_FACE, 0.4f}, {P_SPOILER, 0}, {P_NOSE_FORM, 6}, {P_SIDE_FORM, 2}, {P_SIDE_DEPTH, -0.45f},
        {P_CABIN, 1}, {P_TAILL_SIZE, 0.80f}, {P_REAR_OH, -0.00753f}, {P_WHEELBASE, -0.00502f}, {P_WIDTH, 0.00765f},
        {P_ROOF, -0.13518f}, {P_TYRE_D, 0.02677f}}},
    {"Spor sedan", 3, {
        {P_STYLE, 1}, {P_CREASE, 0.5f}, {P_SWAGE, 0.8f}, {P_BOX, -0.1f}, {P_FENDER_R, 0.5f},
        {P_FENDER_F, 0.2f}, {P_DASH_AXLE, -0.2f}, {P_HEADLAMP, 6}, {P_GRILLE, 8}, {P_WHEEL, 23},
        {P_TAILLAMP, 0}, {P_BUMPER_F, 7}, {P_BUMPER_R, 3}, {P_MIRROR, 0}, {P_PAINT_R, 0.6f},
        {P_PAINT_G, 0.03f}, {P_PAINT_B, 0.04f}, {P_ARCH_SPREAD, 0.1f}, {P_DLO_KICK, 0.1f}, {P_NOSE_DROP, 0.45f},
        {P_HEAD_SIZE, 0.6f}, {P_NOSE_EDGE, 0.5f}, {P_DOORS, 2}, {P_INTAKE, 0.4f}, {P_WHEEL_SIZE, 0.12f},
        {P_FACE, 0.8f}, {P_HOOD_LINE, 0.7f}, {P_SPOILER, 1}, {P_NOSE_FORM, 1}, {P_SIDE_FORM, 3},
        {P_CABIN, 2}, {P_REAR_OH, -0.16282f}, {P_WHEELBASE, -0.03435f}, {P_WIDTH, -0.01882f}, {P_TYRE_D, -0.04882f}}},
    {"Uzun burunlu klasik", 8, {
        {P_STYLE, 3}, {P_CREASE, -1}, {P_SWAGE, -1}, {P_BOX, -1}, {P_FENDER_F, 0.8f},
        {P_FENDER_R, 0.7f}, {P_DASH_AXLE, 1}, {P_HEADLAMP, 0}, {P_GRILLE, 9}, {P_WHEEL, 13},
        {P_TAILLAMP, 10}, {P_BUMPER_F, 8}, {P_BUMPER_R, 8}, {P_HOOD_MOD, 0}, {P_MIRROR, 2},
        {P_PAINT_R, 0.1f}, {P_PAINT_G, 0.22f}, {P_PAINT_B, 0.14f}, {P_ARCH_SPREAD, 0.7f}, {P_CPILLAR, 0.4f},
        {P_DLO_KICK, 0.5f}, {P_NOSE_DROP, 1}, {P_HOOD_DOME, 1}, {P_NOSE_CURVE, 1}, {P_TYRE_W, -0.3f},
        {P_WINDOW_TRIM, 1}, {P_ROOFLINE, 0.8f}, {P_NOSE_EDGE, -1}, {P_GRILLE_H, -0.6f}, {P_DOORS, 1},
        {P_FRONT_OH, 0.09906f}, {P_WHEEL_SIZE, 0.02f}, {P_SKIRT, 1}, {P_FACE, -1}, {P_HOOD_LINE, -1},
        {P_SPOILER, 0}, {P_CALIPER, 6}, {P_CABIN, 5}, {P_REAR_OH, -0.01529f}, {P_WHEELBASE, -0.13616f},
        {P_WIDTH, -0.09039f}, {P_ROOF, -0.15984f}, {P_TYRE_D, -0.05039f}}},
    {"İtalyan GT", 8, {
        {P_STYLE, 3}, {P_CREASE, 0.2f}, {P_SWAGE, 0.5f}, {P_BOX, -0.45f}, {P_FENDER_F, 0.8f},
        {P_FENDER_R, 0.7f}, {P_DASH_AXLE, 0.7f}, {P_HEADLAMP, 5}, {P_GRILLE, 9}, {P_WHEEL, 22},
        {P_TAILLAMP, 8}, {P_BUMPER_F, 2}, {P_BUMPER_R, 5}, {P_MIRROR, 0}, {P_PAINT_R, 0.08f},
        {P_PAINT_G, 0.12f}, {P_PAINT_B, 0.26f}, {P_ARCH_SPREAD, 0.6f}, {P_CPILLAR, 0.3f}, {P_DLO_KICK, 0.3f},
        {P_NOSE_DROP, 0.7f}, {P_GRILLE_W, 0.8f}, {P_GRILLE_H, 0.6f}, {P_HEAD_SIZE, 0.6f}, {P_NOSE_EDGE, 0},
        {P_DOORS, 1}, {P_WHEEL_SIZE, 0.12f}, {P_FENDER_VENT, 1}, {P_HOOD_MOD, 0}, {P_FACE, 0.4f},
        {P_HOOD_LINE, 0.3f}, {P_SPOILER, 0}, {P_NOSE_FORM, 1}, {P_SIDE_FORM, 6}, {P_CABIN, 2},
        {P_TAILL_SIZE, 0.80f}, {P_SIDE_DEPTH, -0.45f}, {P_REAR_OH, -0.00235f}, {P_WHEELBASE, 0.04329f}, {P_WIDTH, -0.00510f},
        {P_ROOF, -0.05973f}}},
    {"Klasik muscle", 8, {
        {P_STYLE, 3}, {P_CREASE, 0.6f}, {P_SWAGE, 0.9f}, {P_BOX, 0.3f}, {P_FENDER_F, 0.1f},
        {P_FENDER_R, 0.9f}, {P_DASH_AXLE, 0.4f}, {P_HEADLAMP, 1}, {P_GRILLE, 13}, {P_WHEEL, 14},
        {P_TAILLAMP, 3}, {P_BUMPER_F, 8}, {P_BUMPER_R, 8}, {P_MIRROR, 2}, {P_PAINT_R, 0.55f},
        {P_PAINT_G, 0.12f}, {P_PAINT_B, 0.03f}, {P_ARCH_SPREAD, 0}, {P_CPILLAR, 1}, {P_DLO_KICK, 0.8f},
        {P_GRILLE_H, 0.6f}, {P_NOSE_EDGE, 1}, {P_ROOFLINE, 0.4f}, {P_WINDOW_TRIM, 1}, {P_DOORS, 1},
        {P_DECK_LEN, 0.6f}, {P_WHEEL_SIZE, 0.02f}, {P_SKIRT, 1}, {P_HOOD_MOD, 0}, {P_FACE, -0.6f},
        {P_HOOD_LINE, 0.9f}, {P_SPOILER, 0}, {P_CALIPER, 6}, {P_SIDE_FORM, 3}, {P_CABIN, 5},
        {P_FRONT_OH, 0.06894f}, {P_REAR_OH, 0.35482f}, {P_WHEELBASE, 0.05365f}, {P_WIDTH, 0.01059f}, {P_ROOF, -0.05247f},
        {P_TYRE_D, -0.00787f}}},
    {"Ralli sedanı", 3, {
        {P_STYLE, 1}, {P_CREASE, 0.7f}, {P_SWAGE, 0.5f}, {P_BOX, 0.25f}, {P_FENDER_F, 0.3f},
        {P_FENDER_R, 0.3f}, {P_HEADLAMP, 9}, {P_GRILLE, 1}, {P_WHEEL, 22}, {P_TAILLAMP, 8},
        {P_BUMPER_F, 7}, {P_BUMPER_R, 3}, {P_HOOD_MOD, 1}, {P_SPOILER, 2}, {P_MIRROR, 0},
        {P_PAINT_R, 0.03f}, {P_PAINT_G, 0.12f}, {P_PAINT_B, 0.5f}, {P_RIM_COLOR, 4}, {P_FLARE_F, 0.8f},
        {P_FLARE_R, 0.8f}, {P_ARCH_SPREAD, -0.3f}, {P_HEAD_SIZE, 0.8f}, {P_NOSE_DROP, 0.3f}, {P_DOORS, 2},
        {P_INTAKE, 0.5f}, {P_WHEEL_SIZE, 0.09f}, {P_FACE, 1}, {P_HOOD_LINE, 0.6f}, {P_NOSE_FORM, 4},
        {P_SIDE_FORM, 1}, {P_CABIN, 3}, {P_REAR_OH, -0.04894f}, {P_WHEELBASE, -0.09302f}, {P_WIDTH, -0.04137f},
        {P_ROOF, 0.07522f}, {P_TYRE_D, -0.05984f}}},
    {"Hafif rotor motorlu coupé", 8, {
        {P_STYLE, 3}, {P_CREASE, -0.9f}, {P_SWAGE, -0.4f}, {P_BOX, -0.9f}, {P_FENDER_F, 0.6f},
        {P_FENDER_R, 0.7f}, {P_HEADLAMP, 5}, {P_GRILLE, 19}, {P_WHEEL, 1}, {P_TAILLAMP, 1},
        {P_BUMPER_F, 10}, {P_BUMPER_R, 5}, {P_SPOILER, 2}, {P_MIRROR, 0}, {P_PAINT_R, 0.7f},
        {P_PAINT_G, 0.05f}, {P_PAINT_B, 0.04f}, {P_ARCH_SPREAD, 0.7f}, {P_CPILLAR, 0.3f}, {P_DLO_KICK, 0.5f},
        {P_NOSE_DROP, 1}, {P_CHIN, 0.3f}, {P_HEAD_SIZE, 0.2f}, {P_DOORS, 1}, {P_NOSE_EDGE, 0.2f},
        {P_WHEEL_SIZE, 0.06f}, {P_HOOD_MOD, 0}, {P_FACE, -0.4f}, {P_HOOD_LINE, -1}, {P_NOSE_FORM, 6},
        {P_SIDE_FORM, 3}, {P_CABIN, 8}, {P_REAR_OH, -0.08259f}, {P_WHEELBASE, -0.13961f}, {P_WIDTH, -0.06000f},
        {P_ROOF, -0.13373f}, {P_TYRE_D, -0.09134f}}},
    {"80'ler köşeli wagon", 3, {
        {P_STYLE, 9}, {P_CREASE, 0.4f}, {P_SWAGE, -0.6f}, {P_BOX, 1}, {P_HEADLAMP, 2},
        {P_GRILLE, 18}, {P_WHEEL, 16}, {P_TAILLAMP, 5}, {P_BUMPER_F, 8}, {P_BUMPER_R, 8},
        {P_MIRROR, 3}, {P_PAINT_R, 0.5f}, {P_PAINT_G, 0.42f}, {P_PAINT_B, 0.26f}, {P_ARCH_SPREAD, -1},
        {P_WS_RAKE, -0.8f}, {P_RW_RAKE, -0.8f}, {P_ROOF_CROWN, -0.6f}, {P_NOSE_EDGE, 1}, {P_TYRE_W, -0.2f},
        {P_BELT, -0.4f}, {P_DOORS, 2}, {P_WINDOW_TRIM, 1}, {P_ROOFLINE, -1}, {P_NOSE_CURVE, -1},
        {P_TAIL_CURVE, -1}, {P_GRILLE_H, 0.6f}, {P_WHEEL_SIZE, 0}, {P_SIDE_STRIP, 1}, {P_ROOF_RACK, 1},
        {P_FACE, -1}, {P_HOOD_LINE, 0.8f}, {P_SKIRT, 1}, {P_SPOILER, 0}, {P_SIDE_FORM, 5},
        {P_SIDE_DEPTH, -0.5f}, {P_CABIN, 3}, {P_FRONT_OH, 0.06643f}, {P_REAR_OH, 0.18918f}, {P_WHEELBASE, -0.07059f},
        {P_WIDTH, -0.05706f}, {P_ROOF, 0.02153f}, {P_TYRE_D, -0.06614f}}},
    {"Köşeli arazi", 7, {
        {P_STYLE, 7}, {P_CREASE, 0.2f}, {P_SWAGE, -1}, {P_BOX, 1}, {P_HEADLAMP, 0},
        {P_GRILLE, 5}, {P_WHEEL, 12}, {P_TAILLAMP, 3}, {P_BUMPER_F, 4}, {P_BUMPER_R, 4},
        {P_MIRROR, 4}, {P_PAINT_R, 0.2f}, {P_PAINT_G, 0.3f}, {P_PAINT_B, 0.2f}, {P_ARCH_SPREAD, -1},
        {P_WS_RAKE, -1}, {P_RW_RAKE, -1}, {P_TUMBLE, -1}, {P_ROOF_CROWN, -1}, {P_NOSE_EDGE, 1},
        {P_NOSE_CURVE, -1}, {P_TAIL_CURVE, -1}, {P_DOORS, 2}, {P_TWOTONE, 1}, {P_FLARE_F, 0.5f},
        {P_FLARE_R, 0.5f}, {P_DASH_AXLE, 0.4f}, {P_WHEEL_SIZE, 0}, {P_ARCH_TRIM, 2}, {P_SKIRT, 5},
        {P_ROOF_RACK, 2}, {P_SPARE, 1}, {P_FACE, -1}, {P_HOOD_LINE, 0}, {P_HOOD_MOD, 0},
        {P_SIDE_FORM, 7}, {P_CABIN, 4}, {P_REAR_OH, -0.06188f}, {P_WHEELBASE, -0.02918f}, {P_WIDTH, -0.05706f},
        {P_ROOF, 0.15502f}, {P_TYRE_D, -0.01260f}}},
    {"Kısa arazi", 7, {
        {P_STYLE, 7}, {P_CREASE, -0.6f}, {P_SWAGE, -1}, {P_BOX, 1}, {P_HEADLAMP, 0},
        {P_GRILLE, 2}, {P_WHEEL, 18}, {P_TAILLAMP, 5}, {P_BUMPER_F, 4}, {P_BUMPER_R, 4},
        {P_MIRROR, 4}, {P_PAINT_R, 0.7f}, {P_PAINT_G, 0.36f}, {P_PAINT_B, 0.04f}, {P_ARCH_SPREAD, -1},
        {P_WS_RAKE, -1}, {P_RW_RAKE, -1}, {P_TUMBLE, -0.6f}, {P_ROOF_CROWN, -1}, {P_NOSE_EDGE, 1},
        {P_NOSE_CURVE, -1}, {P_TAIL_CURVE, -1}, {P_DOORS, 1}, {P_FLARE_F, 1}, {P_FLARE_R, 1},
        {P_DASH_AXLE, 0.6f}, {P_WHEEL_SIZE, 0}, {P_ARCH_TRIM, 3}, {P_SKIRT, 5}, {P_SPARE, 1},
        {P_FACE, -1}, {P_HOOD_LINE, 0.3f}, {P_HOOD_MOD, 0}, {P_SIDE_FORM, 7}, {P_SIDE_DEPTH, -0.4f},
        {P_CABIN, 9}, {P_FRONT_OH, -0.15192f}, {P_REAR_OH, -0.30000f}, {P_WHEELBASE, -0.15859f}, {P_WIDTH, -0.03353f},
        {P_ROOF, -0.08875f}}},
    {"Önden motorlu modern spor", 8, {
        {P_STYLE, 3}, {P_CREASE, 1}, {P_SWAGE, 1}, {P_BOX, 0.2f}, {P_FENDER_F, 0.5f},
        {P_FENDER_R, 0.6f}, {P_DASH_AXLE, 0.7f}, {P_HEADLAMP, 9}, {P_GRILLE, 19}, {P_WHEEL, 20},
        {P_TAILLAMP, 3}, {P_BUMPER_F, 13}, {P_BUMPER_R, 3}, {P_HOOD_MOD, 3}, {P_SPOILER, 1},
        {P_MIRROR, 1}, {P_PAINT_R, 0.75f}, {P_PAINT_G, 0.52f}, {P_PAINT_B, 0.02f}, {P_ARCH_SPREAD, 0.3f},
        {P_CPILLAR, 0.5f}, {P_DLO_KICK, 0.7f}, {P_NOSE_DROP, 0.6f}, {P_HEAD_SIZE, 0.8f}, {P_NOSE_EDGE, 0.8f},
        {P_DOORS, 1}, {P_INTAKE, 0.6f}, {P_WHEEL_SIZE, 0.12f}, {P_FENDER_VENT, 3}, {P_FACE, 1},
        {P_HOOD_LINE, 1}, {P_NOSE_FORM, 3}, {P_SIDE_FORM, 2}, {P_CABIN, 8}, {P_TAILL_SIZE, 0.80f},
        {P_SIDE_DEPTH, -0.45f}, {P_FRONT_OH, -0.01137f}, {P_REAR_OH, -0.14729f}, {P_WHEELBASE, -0.03953f}, {P_WIDTH, -0.02569f},
        {P_ROOF, -0.14969f}, {P_TYRE_D, -0.03307f}}},
    {"Kompakt crossover", 2, {{P_STYLE,6},{P_HEADLAMP,8},{P_MIRROR,0},{P_TAILLAMP,8},{P_BUMPER_F,14},{P_BUMPER_R,12},{P_CABIN,7},{P_HOOD_MOD,0},{P_SPOILER,4}}},
    {"Aile SUV", 6, {{P_STYLE,6},{P_HEADLAMP,8},{P_MIRROR,4},{P_TAILLAMP,11},{P_BUMPER_F,14},{P_BUMPER_R,12},{P_CABIN,1},{P_HOOD_MOD,0},{P_SPOILER,0}}},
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
enum Theme { TRACK, TOURING, EXECUTIVE, SQUARE, REAR, CITY, MUSCLE, TRUCK, VAN, ROUND, VINTAGE,
             CLASSIC_V8, RALLY, TRAIL, CROSSOVER };
constexpr Theme themes[] = {
    TRACK, TOURING, EXECUTIVE, SQUARE, REAR, TOURING, CITY, MUSCLE, TRUCK, VAN, SQUARE, ROUND,
    TRACK, TOURING, EXECUTIVE, VINTAGE, TOURING, CLASSIC_V8, RALLY, ROUND, SQUARE, TRAIL, TRAIL, TRACK,
    CROSSOVER, CROSSOVER
};
static_assert(std::size(themes)==std::size(designs));
constexpr Package packs[][3] = {
    {{6,19,13,11,4}, {9,19,1,1,9}, {6,6,1,11,1}},
    {{6,9,5,5,11}, {5,12,5,1,9}, {6,8,7,5,0}},
    {{6,0,2,2,11}, {6,10,2,2,0}, {6,7,7,7,8}},
    {{4,18,9,8,6}, {3,13,8,8,6}, {2,18,8,8,6}},
    {{0,19,6,6,1}, {5,19,6,6,7}, {5,6,6,6,0}},
    {{6,1,7,7,8}, {5,7,0,0,0}, {6,13,7,7,11}},
    {{3,3,3,3,2}, {1,13,3,3,3}, {6,3,3,3,2}},
    {{8,3,4,4,5}, {11,5,4,4,5}, {8,2,4,4,5}},
    {{8,0,11,9,5}, {4,18,11,9,5}, {6,13,11,9,5}},
    {{5,19,10,5,7}, {5,12,10,0,7}, {5,19,10,5,3}},
    {{0,9,8,8,10}, {0,18,8,8,10}, {1,9,8,8,3}},
    {{1,13,8,8,3}, {3,3,8,8,2}, {1,3,8,8,6}},
    {{6,1,7,3,8}, {9,1,7,7,0}, {5,7,7,7,8}},
    {{0,5,4,4,5}, {2,5,4,4,6}, {0,2,4,4,5}},
    {{8,7,14,12,8}, {6,0,14,12,11}, {7,8,14,12,0}}
};
static_assert(std::size(packs)==CROSSOVER+1);
} // namespace

int designCount() { return int(std::size(designs)); }
const char* designName(int i) { return i>=0 && i<designCount() ? designs[i].name : ""; }
Spec designSpec(const Kit& kit, int index) {
    if (index<0 || index>=designCount()) return factorySpec(kit,0);
    const auto& d=designs[index];
    Spec s=factorySpec(kit,d.body);
    for (auto [param,value]:d.settings) s.set(param,value);
    std::snprintf(s.name,sizeof(s.name),"%s",d.name);
    return s;
}

Spec randomSpec(const Kit& kit, uint32_t seed, int index) {
    Stream rng{seed};
    if (index<0 || index>=designCount()) index=int(rng.next()%designCount());
    const Theme theme=themes[index];
    Spec s=designSpec(kit,index);
    const Package& pack=packs[theme][rng.next()%3];
    s.seti(P_HEADLAMP,pack.head);
    s.seti(P_GRILLE,pack.grille);
    s.seti(P_BUMPER_F,pack.front);
    s.seti(P_BUMPER_R,pack.rear);
    s.seti(P_TAILLAMP,pack.tail);
    s.seti(P_HOOD_MOD,0);
    s.seti(P_SPOILER,0);
    s.seti(P_MIRROR,0);
    s.seti(P_WHEEL,rng.pick({3,4,9,17,20,22}));
    const int style=s.geti(P_STYLE);
    switch(theme) {
    case TRACK: case REAR: case TOURING:
        s.seti(P_MIRROR,theme==TOURING ? rng.pick({0,1}) : 1);
        s.seti(P_WHEEL,rng.pick({0,9,10,17,20,22,23}));
        s.seti(P_SPOILER,theme==TRACK ? rng.pick({0,1,1,2,3}) : rng.pick({0,0,1}));
        if(style==3) s.seti(P_HOOD_MOD,rng.pick({0,0,3}));
        s.seti(P_SIDE_FORM,style==4 ? rng.pick({2,3,8}) : rng.pick({0,1,2,3,4}));
        if(style==4) s.set(P_SIDE_INTAKE,0.55f+0.42f*rng.unit());
        break;
    case VINTAGE: case CLASSIC_V8:
        s.seti(P_MIRROR,2);
        s.seti(P_WHEEL,theme==VINTAGE ? rng.pick({13,13,14}) : rng.pick({8,14,15}));
        s.seti(P_BRIGHT,0);
        if(theme==CLASSIC_V8) s.seti(P_HOOD_MOD,rng.pick({0,1,4}));
        break;
    case SQUARE: case ROUND:
        s.seti(P_MIRROR,theme==SQUARE ? 3 : 0);
        s.seti(P_WHEEL,rng.pick({1,10,15,16,22}));
        if(style!=9) s.seti(P_SPOILER,rng.pick({0,0,1,2}));
        break;
    case EXECUTIVE:
        s.seti(P_SPOILER,rng.pick({0,0,1}));
        s.seti(P_SIDE_FORM,rng.pick({0,1,3,4}));
        break;
    case RALLY: case MUSCLE:
        s.seti(P_SPOILER,rng.pick({0,1,2,2}));
        s.seti(P_HOOD_MOD,theme==RALLY ? 1 : rng.pick({0,1,2,4}));
        s.seti(P_WHEEL,theme==RALLY ? rng.pick({9,10,11,22}) : rng.pick({8,14,17,20}));
        break;
    case VAN:
        s.seti(P_MIRROR,rng.pick({4,5,5}));
        s.seti(P_WHEEL,rng.pick({2,12,19,20}));
        s.seti(P_TWOTONE,rng.pick({0,0,1}));
        break;
    case TRUCK: case TRAIL:
        s.seti(P_MIRROR,theme==TRUCK ? rng.pick({4,5}) : 4);
        s.seti(P_WHEEL,rng.pick({7,12,18}));
        s.seti(P_ARCH_TRIM,rng.pick({2,3,4}));
        s.seti(P_SKIRT,rng.pick({4,5}));
        break;
    case CITY: case CROSSOVER:
        s.seti(P_MIRROR,theme==CITY ? 0 : rng.pick({0,4}));
        s.seti(P_SPOILER,rng.pick({0,4}));
        s.seti(P_WHEEL,rng.pick({1,2,6,16,20,22}));
        break;
    }

    auto vary=[&](int p,float d){ s.set(p,s.get(p)+rng.spread(d)); };
    for (int p:{P_FRONT_OH,P_REAR_OH}) vary(p,0.065f);
    vary(P_WHEELBASE,0.037f); vary(P_ROOF,0.05f); vary(P_WIDTH,0.022f);
    vary(P_RIDE,0.014f); vary(P_WHEEL_SIZE,0.038f);
    for (int p:{P_BOX,P_BELT,P_TUMBLE,P_RAKE,P_DASH_AXLE,P_ROOFLINE,P_WS_RAKE,P_RW_RAKE}) vary(p,0.25f);
    for (int p:{P_ARCH_SPREAD,P_SCULPT,P_FENDER_R,P_FENDER_F,P_FACE,P_HOOD_LINE,P_CREASE,P_SWAGE}) vary(p,0.34f);
    s.set(P_SIDE_DEPTH,-0.36f+rng.spread(0.31f));
    s.set(P_HEAD_SIZE,0.77f+rng.spread(0.25f)); vary(P_HEAD_SLANT,0.28f);
    s.set(P_HEAD_Y,0.65f+rng.spread(0.29f));
    s.set(P_TAILL_SIZE,(pack.tail==4 || pack.tail==5 ? 0.85f : 0.48f)+rng.spread(0.24f));
    vary(P_TAILL_Y,0.18f); vary(P_GRILLE_W,0.36f); vary(P_GRILLE_H,0.28f);

    // Preserve the existing custom lamp slot (and older .vveh IDs). Vary real workshop
    // geometry and optics within the selected family, with the same fit solver as manual edits.
    if (pack.head>=4 && rng.unit()<0.64f) {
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
    if (theme==TRACK || theme==TOURING || theme==RALLY || theme==MUSCLE)
        s.seti(P_CALIPER,rng.pick({1,2,6}));
    std::snprintf(s.name,sizeof(s.name),"V%02d-%08X",index+1,unsigned(seed));
    return s;
}
} // namespace vg
