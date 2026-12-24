// vk_lamp.h - far atölyesi: headlamps built at run time from a small recipe (.vfar)
//
// A headlamp is an outline family with its numbers (or freely drawn points), a few overall
// settings and a list of part groups (projectors, reflector bowls, cells, LEDs, crystals,
// chips, light blades, light guides, rings, fins). buildLamp() turns that into clean meshes:
// lens, housing, the inner parts and the bay the body needs (cut line + pocket). Every part is
// placed by fit rules (distance to the lens edge, gap to every other part), so parts never
// cut each other. The same code runs in the studio and in the game.
//
// Frame of the output: metres, +Y up, the lamp looks along +Z, its outer end towards +X
// (this is the LEFT lamp; mirror X for the right one). Origin: centre of the lamp's opening.
#pragma once
#include "vehgen.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace vg {

enum LampFamily : int {
    LF_BANT, LF_CAPRAZ, LF_BUMERANG, LF_KANCA, LF_IC_L, LF_DIKEY, LF_OK, LF_DAMLA, LF_IKI_KAT,
    LF_YUVARLAK, LF_IKIZ_YUVARLAK, LF_KOSELI, LF_SERBEST, LF_COUNT
};
enum LampShapeParam : int {
    LS_UZUNLUK, LS_GEN_IC, LS_GEN_DIS, LS_GEN_BACAK, LS_INCELME, LS_EGIM, LS_ACI, LS_BACAK, LS_BACAK_ACI,
    LS_BUKUM, LS_UC_IC_EGIM, LS_UC_DIS_EGIM, LS_UC_YUVARLAK, LS_YUKSEKLIK, LS_ARALIK, LS_IKINCI_GEN,
    LS_KOSE, LS_KENAR_SAYISI, LS_YATIK, LS_YUMUSAKLIK, LS_COUNT
};
enum LampPartType : int {
    LP_PROJEKTOR, LP_CANAK, LP_HUCRE, LP_MATRIS, LP_LED_NOKTA, LP_KRISTAL, LP_CIP, LP_BICAK, LP_SERIT,
    LP_KANAT, LP_HALKA, LP_COUNT
};
enum LampFunc : int { LFN_DRL, LFN_KISA, LFN_UZUN, LFN_KISA_UZUN, LFN_SINYAL, LFN_YOK, LFN_COUNT };
enum LampLayout : int { LL_SIRA, LL_KENAR, LL_TEK, LL_COUNT };
enum LampFinish : int { LFI_GUNMETAL, LFI_SIYAH, LFI_KOYU_KROM, LFI_TITANYUM, LFI_KARBON, LFI_BRONZ, LFI_SEDEF, LFI_GOVDE, LFI_COUNT };
enum LampBezel : int { LBZ_DUZ, LBZ_BASAMAK, LBZ_INCE, LBZ_DIKEY, LBZ_COUNT };      // the inner mask: smooth, stepped, finely ribbed, upright ribs
enum LampTint : int { LTN_SEFFAF, LTN_FUME, LTN_KOYU_FUME, LTN_COUNT };      // the outer lens
enum LampLed : int { LLED_SOGUK, LLED_NOTR, LLED_SICAK, LLED_COUNT };

struct LampGroup {
    int type = LP_MATRIS, func = LFN_DRL, layout = LL_SIRA;
    int count = 3, rows = 1, style = 0, pod = 0;
    float start = 0.1f, end = 0.9f;   // along the lamp (0..1)
    float offset = 0.0f;              // sideways from the centre line (-1..1 of the room there)
    float size = 0.008f;              // metres, meaning depends on the type (lampSizeMeaning)
    float angle = 0.0f;               // degrees, relative to the line
    float inset = 0.013f;             // edge layout: distance from the lens edge (m)
};

using P2 = std::array<float, 2>;

struct LampSpec {
    int family = LF_BANT;
    float shape[LS_COUNT];
    std::vector<std::vector<P2>> points;   // LF_SERBEST: one closed outline per opening, metres
    float scale = 1.0f;                    // whole outline
    float sweep = 0.08f;                   // how far the outer end wraps back (m)
    float vcurv = 1.2f;                    // vertical curvature of the lens
    float depth = 0.18f;                   // housing depth (m)
    float frit = 0.005f;                   // black print at the lens edge (m)
    int finish = LFI_GUNMETAL, led = LLED_NOTR;
    int bezel = LBZ_DUZ;                   // stored with the finish byte (upper four bits)
    int tint = LTN_SEFFAF;                 // stored with the led byte (upper four bits), so older .vfar files read clear
    std::vector<LampGroup> groups;
    uint32_t seed = 0;
    char name[32];
    LampSpec();
};

// ---------------------------------------------------------------- tables for the UI
struct LampParamInfo { const char* id; const char* label; float minV, maxV; bool integer; };
const LampParamInfo& lampParamInfo(int p);
const char* lampFamilyName(int f);
const char* lampFamilyId(int f);
const int* lampFamilyParams(int f, int* n);
void lampRandomRange(int family, int p, float* lo, float* hi);
const char* lampPartName(int t);
const char* lampPartId(int t);
const char* lampFuncName(int f);
const char* lampLayoutName(int l);
const char* lampFinishName(int f);
const char* lampLedName(int l);
const char* lampTintName(int t);
const char* lampBezelName(int t);
int lampStyleCount(int t);
const char* lampStyleName(int t, int s);
void lampSizeRange(int t, float* lo, float* hi);
const char* lampSizeMeaning(int t);

// ---------------------------------------------------------------- recipes
void lampDefaultShape(LampSpec& s, int family);
LampGroup lampDefaultGroup(int type);
LampSpec randomLamp(uint32_t seed, int family = -1);
// A lamp designed the way headlamps of an era are built, in golden-ratio proportions (random cars use these).
// era 1 nineties reflectors, 2 two-thousands halo projectors, 3 LED era, 4 slim future lamps; build 0 sports car,
// 1 saloon or tourer, 2 upright (SUV, van, truck).
LampSpec designLamp(uint32_t seed, int era, int build);
LampSpec mixLamps(const LampSpec& a, const LampSpec& b, float t, uint32_t seed = 0);
int lampTemplateCount();
const char* lampTemplateName(int i);
const char* lampTemplateDesc(int i);
LampSpec lampTemplate(int i);
// Explicit editor action only. Returns true if the full-width grille with
// built-in lights had to give way to a grille with separate lamp openings.
bool selectHeadlamp(Spec& car, int choice);

// .vfar: "VFAR" ver, family, shape, overall settings, points, groups, name, crc16
std::vector<uint8_t> saveLamp(const LampSpec& s);
bool loadLamp(const uint8_t* data, size_t size, LampSpec& out, std::string* err = nullptr);
bool saveLampFile(const LampSpec& s, const char* path);
bool loadLampFile(const char* path, LampSpec& out, std::string* err = nullptr);

// ---------------------------------------------------------------- building
struct LampOutline { std::vector<P2> loop, spine; };            // face plane (x: outer, y: up)
// outlines only (fast, for the 2D editor); false when the numbers give a broken outline
bool lampOutlines(const LampSpec& s, std::vector<LampOutline>& out, std::string* err = nullptr);

struct LampPlaced { int type, func, group; float x, y, angle, size; };   // face-plane positions
struct LampFootprint { float x, y, hx, hy, r, angle; };

struct LampBuild {
    VehicleMesh mesh;      // one Part per object: lens, housing, each kind of inner part, the bay
    std::vector<LampOutline> outlines;
    std::vector<std::vector<std::array<float, 3>>> cutLines;   // where the body is cut (3D, output frame)
    std::vector<std::vector<P2>> cutInner;      // wider opening for the inner sheet of a double-skinned panel (face plane)
    float faceY0 = 0, faceY1 = 1, faceSweep = 0, faceCurv = 0;
    // z of the lamp's outer face at (x, y), with its slopes
    float faceZ(float x, float y, float* dx = nullptr, float* dy = nullptr) const {
        float L = faceY1 - faceY0 > 1e-6f ? faceY1 - faceY0 : 1e-6f, t = (x - faceY0) / L, u = t < 0 ? 0 : (t > 1.2f ? 1.2f : t);
        if (dx) *dx = (t > 0 && t < 1.2f) ? -2 * faceSweep * u / L : 0;
        if (dy) *dy = -2 * faceCurv * y;
        return -faceSweep * u * u - faceCurv * y * y;
    }
    std::vector<LampPlaced> placed;
    std::vector<LampFootprint> footprints;
    int skipped = 0;            // parts that did not fit even at 55 % size
    bool fallbackMain = false;  // no low beam fitted, a row of small cells was added first
    float size[3] = {0, 0, 0};  // width, height, depth (m)
};
// withPanel adds "Preview_Panel": painted body around the opening, for the studio view only
bool buildLamp(const LampSpec& s, LampBuild& out, std::string* err = nullptr, bool shellOnly = false, bool withPanel = false, bool carSignals = false);

}  // namespace vg
