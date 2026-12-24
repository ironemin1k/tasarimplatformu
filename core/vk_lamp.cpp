// vk_lamp.cpp - far atölyesi (see vk_lamp.h)
//
// Internally the lamp is built in a "lamp frame": x forward (out of the lens), y towards the
// car's outer side, z up. The output frame of vehgen is X = y, Y = z, Z = x (a rotation, so
// triangle winding is kept).
#if defined(__GNUC__) && !defined(__clang__)
// GCC 13 warns wrongly about assigning a brace list of points to a vector
#pragma GCC diagnostic ignored "-Wnonnull"
#endif
#include "vk_lamp.h"
#include "vk_cdt.h"
#include "vk_format.h"
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <queue>
#include <random>
#include <unordered_map>

namespace vg {

// ================================================================== tables
static const LampParamInfo kParams[LS_COUNT] = {
    {"uzunluk", "Boy", 0.12f, 0.80f, false},
    {"gen_ic", "İç uç yüksekliği", 0.030f, 0.280f, false},
    {"gen_dis", "Dış uç yüksekliği", 0.026f, 0.200f, false},
    {"gen_bacak", "Bacak kalınlığı", 0.024f, 0.100f, false},
    {"incelme", "İncelme eğrisi", 0.5f, 2.2f, false},
    {"egim", "Dış ucun yükselmesi", -0.06f, 0.08f, false},
    {"aci", "Çapraz açı (derece)", -35.f, 35.f, false},
    {"bacak", "Bacak boyu", 0.06f, 0.30f, false},
    {"bacak_aci", "Bacak eğimi (derece)", -25.f, 35.f, false},
    {"bukum", "Büküm yarıçapı", 0.015f, 0.100f, false},
    {"uc_ic_egim", "İç uç kesim açısı", -0.8f, 0.8f, false},
    {"uc_dis_egim", "Dış uç kesim açısı", -0.8f, 0.8f, false},
    {"uc_yuvarlak", "Uç yuvarlaklığı", 0.2f, 1.0f, false},
    {"yukseklik", "Yükseklik", 0.05f, 0.42f, false},
    {"aralik", "İki parça arası", 0.035f, 0.100f, false},
    {"ikinci_gen", "Üst parça kalınlığı", 0.020f, 0.060f, false},
    {"kose", "Köşe yarıçapı", 0.0095f, 0.040f, false},
    {"kenar_sayisi", "Kenar sayısı (4 / 6)", 4.f, 6.f, true},
    {"yatik", "Yatıklık", -0.25f, 0.25f, false},
    {"yumusaklik", "En küçük köşe yarıçapı", 0.0095f, 0.040f, false},
};
const LampParamInfo& lampParamInfo(int p) { return kParams[std::max(0, std::min(LS_COUNT - 1, p))]; }

static const char* kFamName[LF_COUNT] = {"Bant (yatay, incelen)", "Çapraz (eğik iner ya da çıkar)", "Bumerang (dış uç aşağı döner)",
    "Kanca (dış uç yukarı döner)", "İç L (iç uç aşağı iner)", "Dikey (köşede dik)", "Ok (V, içe bakan)", "Damla (badem)",
    "İki kat (ince üst + ana alt)", "Yuvarlak / oval", "İkiz yuvarlak", "Köşeli (yamuk, altıgen)", "Serbest (nokta nokta)"};
static const char* kFamId[LF_COUNT] = {"bant", "capraz", "bumerang", "kanca", "ic_L", "dikey", "ok", "damla", "iki_kat",
    "yuvarlak", "ikiz_yuvarlak", "koseli", "serbest"};
const char* lampFamilyName(int f) { return (f >= 0 && f < LF_COUNT) ? kFamName[f] : "?"; }
const char* lampFamilyId(int f) { return (f >= 0 && f < LF_COUNT) ? kFamId[f] : "?"; }

static const std::vector<int> kFamParams[LF_COUNT] = {
    {LS_UZUNLUK, LS_GEN_IC, LS_GEN_DIS, LS_INCELME, LS_EGIM, LS_UC_IC_EGIM, LS_UC_DIS_EGIM, LS_UC_YUVARLAK},
    {LS_UZUNLUK, LS_GEN_IC, LS_GEN_DIS, LS_INCELME, LS_ACI, LS_UC_IC_EGIM, LS_UC_DIS_EGIM, LS_UC_YUVARLAK},
    {LS_UZUNLUK, LS_GEN_IC, LS_GEN_DIS, LS_GEN_BACAK, LS_EGIM, LS_BACAK, LS_BACAK_ACI, LS_BUKUM, LS_UC_IC_EGIM, LS_UC_DIS_EGIM, LS_UC_YUVARLAK},
    {LS_UZUNLUK, LS_GEN_IC, LS_GEN_DIS, LS_GEN_BACAK, LS_EGIM, LS_BACAK, LS_BACAK_ACI, LS_BUKUM, LS_UC_IC_EGIM, LS_UC_DIS_EGIM, LS_UC_YUVARLAK},
    {LS_UZUNLUK, LS_GEN_IC, LS_GEN_DIS, LS_GEN_BACAK, LS_EGIM, LS_BACAK, LS_BACAK_ACI, LS_BUKUM, LS_UC_IC_EGIM, LS_UC_DIS_EGIM, LS_UC_YUVARLAK},
    {LS_YUKSEKLIK, LS_GEN_IC, LS_GEN_DIS, LS_YATIK, LS_UC_IC_EGIM, LS_UC_DIS_EGIM, LS_UC_YUVARLAK},
    {LS_UZUNLUK, LS_YUKSEKLIK, LS_GEN_IC, LS_GEN_DIS, LS_BUKUM, LS_UC_DIS_EGIM, LS_UC_YUVARLAK},
    {LS_UZUNLUK, LS_GEN_IC, LS_GEN_DIS, LS_INCELME, LS_EGIM, LS_UC_YUVARLAK},
    {LS_UZUNLUK, LS_GEN_IC, LS_GEN_DIS, LS_IKINCI_GEN, LS_ARALIK, LS_EGIM, LS_UC_IC_EGIM, LS_UC_DIS_EGIM, LS_UC_YUVARLAK},
    {LS_UZUNLUK, LS_YUKSEKLIK, LS_YATIK},
    {LS_UZUNLUK, LS_YUKSEKLIK, LS_ARALIK},
    {LS_UZUNLUK, LS_YUKSEKLIK, LS_GEN_DIS, LS_KOSE, LS_KENAR_SAYISI, LS_YATIK, LS_EGIM},
    {LS_YUMUSAKLIK},
};
const int* lampFamilyParams(int f, int* n) {
    f = std::max(0, std::min(LF_COUNT - 1, f));
    *n = int(kFamParams[f].size());
    return kFamParams[f].data();
}

// ranges for random lamps, from real lamp sizes (see moduller_ornek/far_atolyesi/README.md)
struct RR { int fam, p; float lo, hi; };
static const RR kRanges[] = {
    {LF_BANT, LS_UZUNLUK, 0.42f, 0.75f}, {LF_BANT, LS_GEN_IC, 0.08f, 0.22f}, {LF_BANT, LS_GEN_DIS, 0.04f, 0.14f}, {LF_BANT, LS_EGIM, -0.03f, 0.05f},
    {LF_CAPRAZ, LS_UZUNLUK, 0.42f, 0.72f}, {LF_CAPRAZ, LS_GEN_IC, 0.07f, 0.18f}, {LF_CAPRAZ, LS_GEN_DIS, 0.04f, 0.12f}, {LF_CAPRAZ, LS_ACI, -30.f, 30.f},
    {LF_BUMERANG, LS_UZUNLUK, 0.45f, 0.75f}, {LF_BUMERANG, LS_GEN_IC, 0.06f, 0.18f}, {LF_BUMERANG, LS_GEN_DIS, 0.04f, 0.10f},
    {LF_BUMERANG, LS_GEN_BACAK, 0.035f, 0.08f}, {LF_BUMERANG, LS_BACAK, 0.08f, 0.25f}, {LF_BUMERANG, LS_EGIM, -0.02f, 0.04f},
    {LF_KANCA, LS_UZUNLUK, 0.45f, 0.75f}, {LF_KANCA, LS_GEN_IC, 0.06f, 0.18f}, {LF_KANCA, LS_GEN_DIS, 0.04f, 0.10f},
    {LF_KANCA, LS_GEN_BACAK, 0.035f, 0.08f}, {LF_KANCA, LS_BACAK, 0.08f, 0.22f}, {LF_KANCA, LS_EGIM, -0.02f, 0.04f},
    {LF_IC_L, LS_UZUNLUK, 0.45f, 0.72f}, {LF_IC_L, LS_GEN_IC, 0.04f, 0.10f}, {LF_IC_L, LS_GEN_DIS, 0.05f, 0.14f},
    {LF_IC_L, LS_GEN_BACAK, 0.035f, 0.08f}, {LF_IC_L, LS_BACAK, 0.08f, 0.22f}, {LF_IC_L, LS_EGIM, -0.02f, 0.04f},
    {LF_DIKEY, LS_YUKSEKLIK, 0.22f, 0.42f}, {LF_DIKEY, LS_GEN_IC, 0.08f, 0.16f}, {LF_DIKEY, LS_GEN_DIS, 0.07f, 0.16f},
    {LF_OK, LS_UZUNLUK, 0.35f, 0.60f}, {LF_OK, LS_YUKSEKLIK, 0.12f, 0.26f}, {LF_OK, LS_GEN_IC, 0.035f, 0.07f}, {LF_OK, LS_GEN_DIS, 0.035f, 0.07f}, {LF_OK, LS_BUKUM, 0.03f, 0.07f},
    {LF_DAMLA, LS_UZUNLUK, 0.40f, 0.65f}, {LF_DAMLA, LS_GEN_IC, 0.14f, 0.26f}, {LF_DAMLA, LS_GEN_DIS, 0.05f, 0.10f}, {LF_DAMLA, LS_UC_YUVARLAK, 0.7f, 1.0f},
    {LF_IKI_KAT, LS_UZUNLUK, 0.45f, 0.75f}, {LF_IKI_KAT, LS_GEN_IC, 0.07f, 0.16f}, {LF_IKI_KAT, LS_GEN_DIS, 0.06f, 0.13f}, {LF_IKI_KAT, LS_IKINCI_GEN, 0.025f, 0.05f},
    {LF_YUVARLAK, LS_UZUNLUK, 0.14f, 0.30f}, {LF_YUVARLAK, LS_YUKSEKLIK, 0.10f, 0.26f},
    {LF_IKIZ_YUVARLAK, LS_UZUNLUK, 0.10f, 0.18f}, {LF_IKIZ_YUVARLAK, LS_YUKSEKLIK, 0.10f, 0.18f},
    {LF_KOSELI, LS_UZUNLUK, 0.20f, 0.70f}, {LF_KOSELI, LS_YUKSEKLIK, 0.10f, 0.26f}, {LF_KOSELI, LS_GEN_DIS, 0.06f, 0.20f},
};
void lampRandomRange(int family, int p, float* lo, float* hi) {
    *lo = kParams[p].minV; *hi = kParams[p].maxV;
    for (auto& r : kRanges) if (r.fam == family && r.p == p) { *lo = r.lo; *hi = r.hi; return; }
}

static const char* kPartName[LP_COUNT] = {"Projektör", "Çanak (reflektör + ampul)", "Kare / altıgen hücre", "Matris kabı", "LED nokta",
    "Kristal", "LED çip", "Işık bıçağı", "Işık şeridi", "Süs kanadı", "Işık halkası"};
static const char* kPartId[LP_COUNT] = {"projektor", "canak", "hucre", "matris", "led_nokta", "kristal", "cip", "bicak", "serit", "kanat", "halka"};
const char* lampPartName(int t) { return (t >= 0 && t < LP_COUNT) ? kPartName[t] : "?"; }
const char* lampPartId(int t) { return (t >= 0 && t < LP_COUNT) ? kPartId[t] : "?"; }
static const char* kFuncName[LFN_COUNT] = {"Gündüz ışığı", "Kısa far", "Uzun far", "Kısa + uzun (sırayla)", "Sinyal", "Işıksız (süs)"};
const char* lampFuncName(int f) { return (f >= 0 && f < LFN_COUNT) ? kFuncName[f] : "?"; }
static const char* kLayoutName[LL_COUNT] = {"Sıra (orta çizgi boyunca)", "Kenar boyunca", "Tek"};
const char* lampLayoutName(int l) { return (l >= 0 && l < LL_COUNT) ? kLayoutName[l] : "?"; }
static const char* kFinishName[LFI_COUNT] = {"Tabanca metali", "Parlak siyah", "Koyu krom", "Titanyum", "Karbon", "Bronz", "Sedef beyaz", "Gövde rengi"};
const char* lampFinishName(int f) { return (f >= 0 && f < LFI_COUNT) ? kFinishName[f] : "?"; }
static const char* kLedName[LLED_COUNT] = {"Soğuk beyaz", "Nötr beyaz", "Sıcak beyaz"};
const char* lampLedName(int l) { return (l >= 0 && l < LLED_COUNT) ? kLedName[l] : "?"; }
static const char* kBezelName[LBZ_COUNT] = {"Düz kalıp", "Basamaklı", "İnce çizgili", "Dikey çizgili"};
const char* lampBezelName(int t) { return (t >= 0 && t < LBZ_COUNT) ? kBezelName[t] : "?"; }
static const char* kTintName[LTN_COUNT] = {"Şeffaf", "Füme", "Koyu füme"};
const char* lampTintName(int t) { return (t >= 0 && t < LTN_COUNT) ? kTintName[t] : "?"; }

static const std::vector<const char*> kStyles[LP_COUNT] = {
    {"basamaklı çerçeve", "ince halka", "krom çerçeve", "ışık halkalı"},
    {"küçük kapak", "orta kapak", "büyük kapak"},
    {"kare", "altıgen"},
    {"krom", "saten"},
    {"siyah taban", "krom taban"},
    {"krom yuva", "siyah yuva"},
    {"tek tek", "bitişik"},
    {"orta", "ince", "kalın"},
    {"sürekli", "kesik kesik"},
    {"saten", "krom", "siyah"},
    {"tek halka", "çift halka"},
};
int lampStyleCount(int t) { return (t >= 0 && t < LP_COUNT) ? int(kStyles[t].size()) : 1; }
const char* lampStyleName(int t, int s) {
    if (t < 0 || t >= LP_COUNT) return "?";
    s = std::max(0, std::min(int(kStyles[t].size()) - 1, s));
    return kStyles[t][s];
}
// real sizes: projector lenses are 40-80 mm across (Hella), reflector bowls up to a 7" (178 mm) sealed beam
static const float kSize[LP_COUNT][2] = {
    {0.020f, 0.052f}, {0.016f, 0.080f}, {0.006f, 0.020f}, {0.0045f, 0.012f}, {0.0018f, 0.0045f}, {0.004f, 0.010f},
    {0.006f, 0.014f}, {0.020f, 0.250f}, {0.0035f, 0.012f}, {0.006f, 0.014f}, {0.010f, 0.060f}};
void lampSizeRange(int t, float* lo, float* hi) { t = std::max(0, std::min(LP_COUNT - 1, t)); *lo = kSize[t][0]; *hi = kSize[t][1]; }
static const char* kSizeMeaning[LP_COUNT] = {"yarıçap", "yarıçap", "yarım genişlik", "yarıçap", "yarıçap", "yarıçap", "çip boyu",
    "bıçak boyu", "şerit kalınlığı", "kanat derinliği", "halka yarıçapı"};
const char* lampSizeMeaning(int t) { return (t >= 0 && t < LP_COUNT) ? kSizeMeaning[t] : "?"; }

LampSpec::LampSpec() {
    for (int i = 0; i < LS_COUNT; ++i) shape[i] = 0.5f * (kParams[i].minV + kParams[i].maxV);
    shape[LS_KENAR_SAYISI] = 6; shape[LS_YUMUSAKLIK] = 0.012f;
    std::memset(name, 0, sizeof(name));
    std::snprintf(name, sizeof(name), "Far");
}

// ================================================================== 2D geometry (lamp face plane: a = y outer, b = z up)
namespace {
const double PI = 3.14159265358979323846;
struct D2 { double a = 0, b = 0; };
inline D2 operator+(D2 p, D2 q) { return {p.a + q.a, p.b + q.b}; }
inline D2 operator-(D2 p, D2 q) { return {p.a - q.a, p.b - q.b}; }
inline D2 operator*(D2 p, double s) { return {p.a * s, p.b * s}; }
inline double len(D2 p) { return std::hypot(p.a, p.b); }
inline D2 nrm(D2 p) { double l = len(p); return l > 1e-15 ? D2{p.a / l, p.b / l} : D2{0, 0}; }
inline double cross(D2 p, D2 q) { return p.a * q.b - p.b * q.a; }
inline double dot(D2 p, D2 q) { return p.a * q.a + p.b * q.b; }
inline D2 leftOf(D2 p) { return {-p.b, p.a}; }
using Loop = std::vector<D2>;

double area(const Loop& L) {
    double s = 0;
    for (size_t i = 0; i < L.size(); ++i) { const D2& p = L[(i + L.size() - 1) % L.size()]; const D2& q = L[i]; s += p.a * q.b - q.a * p.b; }
    return 0.5 * s;
}
Loop resample(const Loop& pts, double step, bool closed) {
    Loop P = pts; if (closed && !pts.empty()) P.push_back(pts[0]);
    if (P.size() < 2) return pts;
    std::vector<double> L(P.size(), 0.0);
    for (size_t i = 1; i < P.size(); ++i) L[i] = L[i - 1] + len(P[i] - P[i - 1]);
    int n = std::max(8, int(std::lround(L.back() / step)));
    Loop out; size_t i = 0;
    for (int k = 0; k < n + (closed ? 0 : 1); ++k) {
        double d = L.back() * k / n;
        while (i < L.size() - 2 && L[i + 1] < d) ++i;
        double f = (d - L[i]) / std::max(L[i + 1] - L[i], 1e-15);
        f = std::max(0.0, std::min(1.0, f));
        out.push_back(P[i] + (P[i + 1] - P[i]) * f);
    }
    return out;
}
double polyLen(const Loop& P) { double s = 0; for (size_t i = 1; i < P.size(); ++i) s += len(P[i] - P[i - 1]); return s; }
void atLength(const Loop& P, double d, D2& pt, D2& tan) {
    double acc = 0;
    for (size_t i = 1; i < P.size(); ++i) {
        double l = len(P[i] - P[i - 1]);
        if (acc + l >= d || i == P.size() - 1) {
            double f = l > 0 ? std::max(0.0, std::min(1.0, (d - acc) / l)) : 0.0;
            pt = P[i - 1] + (P[i] - P[i - 1]) * f; tan = nrm(P[i] - P[i - 1]);
            return;
        }
        acc += l;
    }
    pt = P.back(); tan = P.size() > 1 ? nrm(P.back() - P[P.size() - 2]) : D2{1, 0};
}
// arc replacing corner P (incoming a, outgoing b) with radius r; returns tangent length
double filletCorner(D2 P, D2 a, D2 b, double r, int n, Loop& out) {
    double c = std::max(-1.0, std::min(1.0, dot(a, b)));
    double defl = std::acos(c);
    if (defl < 1e-4) { out.push_back(P); return 0; }
    double t = r * std::tan(defl / 2);
    D2 S = P - a * t;
    double sg = cross(a, b) > 0 ? 1.0 : -1.0;
    D2 C = S + leftOf(a) * (r * sg);
    double a0 = std::atan2(S.b - C.b, S.a - C.a), a1 = a0 + sg * defl;
    for (int k = 0; k <= n; ++k) { double an = a0 + (a1 - a0) * k / n; out.push_back({C.a + r * std::cos(an), C.b + r * std::sin(an)}); }
    return t;
}
Loop filletPolyline(const Loop& ctrl, const std::vector<double>& radii, double step) {
    Loop pts{ctrl[0]};
    for (size_t i = 1; i + 1 < ctrl.size(); ++i) {
        D2 a = nrm(ctrl[i] - ctrl[i - 1]), b = nrm(ctrl[i + 1] - ctrl[i]);
        filletCorner(ctrl[i], a, b, radii[i], 24, pts);
    }
    pts.push_back(ctrl.back());
    return resample(pts, step, false);
}
Loop filletPolygon(const Loop& corners, double r, int n = 12) {
    Loop pts; size_t m = corners.size();
    for (size_t i = 0; i < m; ++i) {
        D2 a = nrm(corners[i] - corners[(i + m - 1) % m]), b = nrm(corners[(i + 1) % m] - corners[i]);
        filletCorner(corners[i], a, b, r, n, pts);
    }
    return pts;
}
inline double orient(D2 p, D2 q, D2 r) { return (q.a - p.a) * (r.b - p.b) - (q.b - p.b) * (r.a - p.a); }
// a clear crossing only: segments that just touch (an orientation within rounding of zero)
// do not count, so the answer does not depend on the last bit of a sine or cosine
bool segCross(D2 a, D2 b, D2 c, D2 d) {
    const double e = 1e-14;
    double o1 = orient(a, b, c), o2 = orient(a, b, d), o3 = orient(c, d, a), o4 = orient(c, d, b);
    return ((o1 > e && o2 < -e) || (o1 < -e && o2 > e)) && ((o3 > e && o4 < -e) || (o3 < -e && o4 > e));
}
bool simpleLoop(const Loop& L) {
    size_t n = L.size();
    if (n < 4) return n == 3;
    // bucket grid to keep this fast for long outlines
    double mn[2] = {1e9, 1e9}, mx[2] = {-1e9, -1e9};
    for (auto& p : L) { mn[0] = std::min(mn[0], p.a); mn[1] = std::min(mn[1], p.b); mx[0] = std::max(mx[0], p.a); mx[1] = std::max(mx[1], p.b); }
    double cell = std::max(0.004, std::max(mx[0] - mn[0], mx[1] - mn[1]) / 64.0);
    std::unordered_map<long long, std::vector<int>> grid;
    auto key = [&](int x, int y) { return (long long)x * 100003LL + y; };
    for (size_t i = 0; i < n; ++i) {
        D2 a = L[i], b = L[(i + 1) % n];
        int x0 = int(std::floor((std::min(a.a, b.a) - mn[0]) / cell)), x1 = int(std::floor((std::max(a.a, b.a) - mn[0]) / cell));
        int y0 = int(std::floor((std::min(a.b, b.b) - mn[1]) / cell)), y1 = int(std::floor((std::max(a.b, b.b) - mn[1]) / cell));
        for (int x = x0; x <= x1; ++x) for (int y = y0; y <= y1; ++y) grid[key(x, y)].push_back(int(i));
    }
    for (auto& kv : grid) {
        auto& v = kv.second;
        for (size_t s = 0; s < v.size(); ++s)
            for (size_t t = s + 1; t < v.size(); ++t) {
                int i = v[s], j = v[t];
                if (i == j || (i + 1) % int(n) == j || (j + 1) % int(n) == i) continue;
                if (segCross(L[i], L[(i + 1) % n], L[j], L[(j + 1) % n])) return false;
            }
    }
    return true;
}
Loop offsetLoop(const Loop& P, double d) {
    size_t n = P.size(); Loop out(n);
    for (size_t i = 0; i < n; ++i) {
        D2 a = P[(i + n - 1) % n], b = P[(i + 1) % n];
        D2 t = nrm(b - a);
        out[i] = {P[i].a + t.b * d, P[i].b - t.a * d};
    }
    return out;
}
Loop rdp(const Loop& pts, double eps) {
    if (pts.size() < 3) return pts;
    D2 a = pts.front(), b = pts.back(); D2 ab = b - a; double L = std::max(len(ab), 1e-12);
    double dmax = 0; size_t idx = 0;
    for (size_t i = 1; i + 1 < pts.size(); ++i) { double d = std::fabs(cross(ab, pts[i] - a)) / L; if (d > dmax) { dmax = d; idx = i; } }
    if (dmax <= eps) return {a, b};
    Loop l(pts.begin(), pts.begin() + idx + 1), r(pts.begin() + idx, pts.end());
    Loop A_ = rdp(l, eps), B_ = rdp(r, eps);
    A_.pop_back(); A_.insert(A_.end(), B_.begin(), B_.end());
    return A_;
}

// ---------------------------------------------------------------- a lamp opening
struct Pod {
    Loop loop, spine;
    std::vector<double> ya, za, dy, dz, l2;
    Pod() = default;
    Pod(const Loop& L, const Loop& S) : loop(L), spine(S) {
        if (area(loop) < 0) std::reverse(loop.begin(), loop.end());
        size_t n = loop.size(); ya.resize(n); za.resize(n); dy.resize(n); dz.resize(n); l2.resize(n);
        for (size_t i = 0; i < n; ++i) {
            D2 p = loop[i], q = loop[(i + 1) % n];
            ya[i] = p.a; za[i] = p.b; dy[i] = q.a - p.a; dz[i] = q.b - p.b; l2[i] = std::max(dy[i] * dy[i] + dz[i] * dz[i], 1e-18);
        }
    }
    // signed distance to the border, positive inside
    double clear(double y, double z) const {
        double d2 = 1e18; bool in = false;
        size_t n = ya.size();
        for (size_t i = 0; i < n; ++i) {
            double t = ((y - ya[i]) * dy[i] + (z - za[i]) * dz[i]) / l2[i];
            t = t < 0 ? 0 : (t > 1 ? 1 : t);
            double ex = ya[i] + dy[i] * t - y, ez = za[i] + dz[i] * t - z;
            d2 = std::min(d2, ex * ex + ez * ez);
            double z0 = za[i], z1 = za[i] + dz[i];
            if ((z0 > z) != (z1 > z)) { double xc = ya[i] + (z - z0) * dy[i] / dz[i]; if (y < xc) in = !in; }
        }
        double d = std::sqrt(d2);
        return in ? d : -d;
    }
};

Loop axisSpine(const Loop& loop) {
    double cy = 0, cz = 0; for (auto& p : loop) { cy += p.a; cz += p.b; } cy /= loop.size(); cz /= loop.size();
    double sxx = 0, sxy = 0, syy = 0;
    for (auto& p : loop) { double x = p.a - cy, y = p.b - cz; sxx += x * x; sxy += x * y; syy += y * y; }
    double th = 0.5 * std::atan2(2 * sxy, sxx - syy);
    D2 ax{std::cos(th), std::sin(th)}; if (ax.a < 0) ax = ax * -1.0;
    Pod pod(loop, {});
    double t0 = 1e9, t1 = -1e9;
    for (int k = 0; k <= 400; ++k) { double t = -1.0 + 2.0 * k / 400; if (pod.clear(cy + ax.a * t, cz + ax.b * t) > 0) { t0 = std::min(t0, t); t1 = std::max(t1, t); } }
    Loop out;
    if (t0 > t1) { out.push_back({cy, cz}); out.push_back({cy + 0.001, cz}); return out; }
    for (int k = 0; k <= 40; ++k) { double t = t0 + (t1 - t0) * k / 40; out.push_back({cy + ax.a * t, cz + ax.b * t}); }
    return out;
}

// longest path through the inside that keeps to the middle (works for L, V and hooks)
Loop geodesicSpine(const Loop& loop, double step = 0.006) {
    Pod pod(loop, {});
    double mn[2] = {1e9, 1e9}, mx[2] = {-1e9, -1e9};
    for (auto& p : loop) { mn[0] = std::min(mn[0], p.a); mn[1] = std::min(mn[1], p.b); mx[0] = std::max(mx[0], p.a); mx[1] = std::max(mx[1], p.b); }
    int i0 = int(std::floor(mn[0] / step)), i1 = int(std::ceil(mx[0] / step)), j0 = int(std::floor(mn[1] / step)), j1 = int(std::ceil(mx[1] / step));
    int W = i1 - i0 + 1, H = j1 - j0 + 1;
    std::vector<int> id(size_t(W) * H, -1);
    std::vector<D2> co; std::vector<double> cl; std::vector<std::pair<int, int>> ij;
    for (int i = i0; i <= i1; ++i)
        for (int j = j0; j <= j1; ++j) {
            double y = i * step, z = j * step, c = pod.clear(y, z);
            if (c > 0.003) { id[size_t(i - i0) * H + (j - j0)] = int(co.size()); co.push_back({y, z}); cl.push_back(c); ij.push_back({i - i0, j - j0}); }
        }
    if (co.size() < 6) return axisSpine(loop);
    double cmax = *std::max_element(cl.begin(), cl.end());
    static const int nb[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    auto dijkstra = [&](int src, bool weighted, std::vector<double>& dist, std::vector<int>& prev) {
        dist.assign(co.size(), 1e18); prev.assign(co.size(), -1);
        using QE = std::pair<double, int>;
        std::priority_queue<QE, std::vector<QE>, std::greater<QE>> q;
        dist[src] = 0; q.push({0, src});
        while (!q.empty()) {
            auto [d, u] = q.top(); q.pop();
            if (d > dist[u]) continue;
            for (auto& o : nb) {
                int x = ij[u].first + o[0], y = ij[u].second + o[1];
                if (x < 0 || y < 0 || x >= W || y >= H) continue;
                int v = id[size_t(x) * H + y]; if (v < 0) continue;
                double w = step * std::hypot(double(o[0]), double(o[1]));
                if (weighted) { double m = 0.5 * (cl[u] + cl[v]); w *= (cmax / m) * (cmax / m); }
                if (d + w < dist[v]) { dist[v] = d + w; prev[v] = u; q.push({dist[v], v}); }
            }
        }
    };
    std::vector<double> dist; std::vector<int> prev;
    int centre = int(std::max_element(cl.begin(), cl.end()) - cl.begin());
    auto far_ = [&](const std::vector<double>& d) { int b = 0; double bd = -1; for (size_t k = 0; k < d.size(); ++k) if (d[k] < 1e17 && d[k] > bd) { bd = d[k]; b = int(k); } return b; };
    dijkstra(centre, false, dist, prev); int A_ = far_(dist);
    dijkstra(A_, false, dist, prev); int B_ = far_(dist);
    dijkstra(A_, true, dist, prev);
    std::vector<int> path{B_};
    while (path.back() != A_ && prev[path.back()] != -1) path.push_back(prev[path.back()]);
    std::reverse(path.begin(), path.end());
    Loop pts; for (int k : path) pts.push_back(co[k]);
    for (int it = 0; it < 8; ++it) {
        Loop q = pts;
        for (size_t k = 1; k + 1 < pts.size(); ++k) q[k] = (pts[k - 1] + pts[k] * 2.0 + pts[k + 1]) * 0.25;
        pts = q;
    }
    if (polyLen(pts) < 0.01) return axisSpine(loop);
    return resample(pts, 0.004, false);
}

// thick pen line: centre line, widths at the control points, end cuts
// why the last stroke() failed, for a clearer message to the user
thread_local const char* gStrokeWhy = "";
bool stroke(const Loop& ctrl, const std::vector<double>& widths, const std::vector<double>& bends, double capIn, double capOut,
            double round_, Loop& loopOut, Loop& spineOut, double step = 0.003) {
    double wmax = *std::max_element(widths.begin(), widths.end());
    D2 t0 = nrm(ctrl[1] - ctrl[0]), t1 = nrm(ctrl.back() - ctrl[ctrl.size() - 2]);
    double ext = wmax * 1.2;
    Loop cx; cx.push_back(ctrl[0] - t0 * ext); for (auto& p : ctrl) cx.push_back(p); cx.push_back(ctrl.back() + t1 * ext);
    std::vector<double> radii(cx.size(), 0.0);
    for (size_t i = 0; i < bends.size(); ++i) radii[i + 2] = bends[i];
    Loop C = filletPolyline(cx, radii, 0.001);
    std::vector<double> Ls(C.size(), 0.0);
    for (size_t i = 1; i < C.size(); ++i) Ls[i] = Ls[i - 1] + len(C[i] - C[i - 1]);
    double sStart = ext, sEnd = Ls.back() - ext;
    std::vector<double> knots{sStart};
    for (size_t i = 1; i + 1 < ctrl.size(); ++i) {
        size_t best = 0; double bd = 1e18;
        for (size_t j = 0; j < C.size(); ++j) { double d = len(C[j] - ctrl[i]); if (d < bd) { bd = d; best = j; } }
        knots.push_back(Ls[best]);
    }
    knots.push_back(sEnd);
    auto widthRaw = [&](double s) {
        if (s <= knots[0]) return widths[0];
        if (s >= knots.back()) return widths.back();
        for (size_t k = 0; k + 1 < knots.size(); ++k)
            if (s <= knots[k + 1]) { double f = (s - knots[k]) / std::max(knots[k + 1] - knots[k], 1e-9); return widths[k] + (widths[k + 1] - widths[k]) * f; }
        return widths.back();
    };
    // width stays constant where the end caps meet the sides, so a tapered side runs
    // straight into the corner fillet instead of making a small step there
    double span = std::max(sEnd - sStart, 1e-6);
    double zS = std::min(0.6 * widths[0] * (1 + std::fabs(capIn)), 0.3 * span);
    double zE = std::min(0.6 * widths.back() * (1 + std::fabs(capOut)), 0.3 * span);
    auto width = [&](double s) {
        double a = sStart + zS, b = sEnd - zE;
        double u = (std::max(a, std::min(b, s)) - a) / std::max(b - a, 1e-6);
        return widthRaw(sStart + u * span);
    };
    auto side = [&](double s, double sg) { D2 p, t; atLength(C, s, p, t); return p + leftOf(t) * (sg * width(s) / 2); };
    struct Cap { Loop aL, aR; double tl, tr; bool ok; };
    auto cap = [&](double sc, D2 T, double w, double slant) {
        Cap c; c.ok = false;
        D2 N = leftOf(T), P, tt; atLength(C, sc, P, tt);
        D2 PL = P + N * (w / 2) + T * (slant * w / 2), PR = P - N * (w / 2) - T * (slant * w / 2);
        D2 D = nrm(PR - PL);
        double dl = std::acos(std::max(-1.0, std::min(1.0, dot(T, D)))), dr = std::acos(std::max(-1.0, std::min(1.0, dot(D, T * -1.0))));
        double cut = len(PR - PL);
        double rmax = 0.98 * cut / (std::tan(dl / 2) + std::tan(dr / 2));
        double rc = std::max(0.0095, std::min(rmax, w * 0.5) * round_);
        if (rc > rmax) return c;
        c.tl = filletCorner(PL, T, D, rc, 12, c.aL);
        c.tr = filletCorner(PR, D, T * -1.0, rc, 12, c.aR);
        c.ok = true; return c;
    };
    D2 pe, Te; atLength(C, sEnd, pe, Te); double we = width(sEnd);
    Cap ce = cap(sEnd, Te, we, capOut); if (!ce.ok) { gStrokeWhy = "dış uç bu kesim açısına göre çok dar"; return false; }
    D2 ps, Ts; atLength(C, sStart, ps, Ts); double ws = width(sStart);
    Cap cs = cap(sStart, Ts * -1.0, ws, capIn); if (!cs.ok) { gStrokeWhy = "iç uç bu kesim açısına göre çok dar"; return false; }
    double leftEnd = sEnd + capOut * we / 2 - ce.tl, rightEnd = sEnd - capOut * we / 2 - ce.tr;
    double rightStart = sStart - capIn * ws / 2 + cs.tl, leftStart = sStart + capIn * ws / 2 + cs.tr;
    if (leftEnd <= leftStart + 0.01 || rightEnd <= rightStart + 0.01) { gStrokeWhy = "far boyuna göre uçlar çok geniş"; return false; }
    int nL = std::max(4, int((leftEnd - leftStart) / step)), nR = std::max(4, int((rightEnd - rightStart) / step));
    Loop loop;
    for (int k = 0; k <= nL; ++k) loop.push_back(side(leftStart + (leftEnd - leftStart) * k / nL, +1));
    for (size_t k = 1; k + 1 < ce.aL.size(); ++k) loop.push_back(ce.aL[k]);
    for (size_t k = 1; k + 1 < ce.aR.size(); ++k) loop.push_back(ce.aR[k]);
    for (int k = nR; k >= 0; --k) loop.push_back(side(rightStart + (rightEnd - rightStart) * k / nR, -1));
    for (size_t k = 1; k + 1 < cs.aL.size(); ++k) loop.push_back(cs.aL[k]);
    for (size_t k = 1; k + 1 < cs.aR.size(); ++k) loop.push_back(cs.aR[k]);
    loop = resample(loop, step, true);
    if (!simpleLoop(loop)) { gStrokeWhy = "kenar çizgisi kendini kesiyor"; return false; }
    double m0 = sStart + 0.35 * ws, m1 = sEnd - 0.35 * we;
    int n = std::max(8, int((m1 - m0) / 0.004));
    spineOut.clear();
    for (int k = 0; k <= n; ++k) { D2 p, t; atLength(C, m0 + (m1 - m0) * k / n, p, t); spineOut.push_back(p); }
    loopOut = loop;
    return true;
}

Loop ellipse(double cy, double cz, double a, double b, double rot, int n = 160) {
    Loop out; double c = std::cos(rot), s = std::sin(rot);
    for (int k = 0; k < n; ++k) { double x = a * std::cos(2 * PI * k / n), y = b * std::sin(2 * PI * k / n); out.push_back({cy + x * c - y * s, cz + x * s + y * c}); }
    return out;
}

// closed outline from user points: simplified, every corner rounded
bool freeLoop(const std::vector<P2>& pts, double rmin, Loop& out) {
    Loop Q;
    for (auto& p : pts) { D2 q{p[0], p[1]}; if (Q.empty() || len(q - Q.back()) > 1e-5) Q.push_back(q); }
    if (Q.size() > 2 && len(Q.front() - Q.back()) < 1e-5) Q.pop_back();
    if (Q.size() < 3) return false;
    if (Q.size() > 40) { Loop c = Q; c.push_back(Q[0]); c = rdp(c, 0.0006); c.pop_back(); Q = c; }
    if (Q.size() < 3) return false;
    if (area(Q) < 0) std::reverse(Q.begin(), Q.end());
    size_t n = Q.size(); Loop o;
    for (size_t i = 0; i < n; ++i) {
        D2 a = nrm(Q[i] - Q[(i + n - 1) % n]), b = nrm(Q[(i + 1) % n] - Q[i]);
        double defl = std::acos(std::max(-1.0, std::min(1.0, dot(a, b))));
        if (defl < 1e-3) { o.push_back(Q[i]); continue; }
        bool convex = cross(a, b) > 0;
        double need = convex ? rmin : rmin + 0.004, r = need;
        double lp = len(Q[i] - Q[(i + n - 1) % n]), ln = len(Q[(i + 1) % n] - Q[i]);
        double t = r * std::tan(defl / 2), tmax = 0.49 * std::min(lp, ln);
        if (t > tmax) { double r2 = tmax / std::tan(defl / 2); if (r2 < need * 0.98 && defl > 0.35) return false; r = r2; }
        filletCorner(Q[i], a, b, r, std::max(3, int(defl / 0.12)), o);
    }
    out = resample(o, 0.003, true);
    return simpleLoop(out);
}

}  // namespace

// ================================================================== outlines
static bool makePods(const LampSpec& s, std::vector<Pod>& pods, std::string* err) {
    gStrokeWhy = "";
    auto g = [&](int p) { return double(s.shape[p]); };
    pods.clear();
    double L = g(LS_UZUNLUK);
    Loop loop, spine;
    auto add = [&](const Loop& l, const Loop& sp) { pods.emplace_back(l, sp); };
    switch (s.family) {
    case LF_BANT: case LF_CAPRAZ: case LF_DAMLA: {
        Loop ctrl;
        if (s.family == LF_CAPRAZ) { double dz = -L * std::tan(g(LS_ACI) * PI / 180) / 2; ctrl = {{-L / 2, -dz}, {L / 2, dz}}; }
        else ctrl = {{-L / 2, 0}, {L / 2, g(LS_EGIM)}};
        double wi = g(LS_GEN_IC), wo = g(LS_GEN_DIS), p = g(LS_INCELME);
        // width follows a smooth curve along the length, so the sides have no kink
        Loop cl; std::vector<double> ws, rs;
        const int NS = 9;
        for (int i = 0; i < NS; ++i) {
            double t = double(i) / (NS - 1);
            cl.push_back(ctrl[0] + (ctrl[1] - ctrl[0]) * t);
            ws.push_back(wi + (wo - wi) * std::pow(t, p));
            if (i > 0 && i < NS - 1) rs.push_back(0.0);
        }
        bool d = s.family == LF_DAMLA;
        if (stroke(cl, ws, rs, d ? 0.0 : g(LS_UC_IC_EGIM), d ? 0.0 : g(LS_UC_DIS_EGIM),
                   g(LS_UC_YUVARLAK), loop, spine)) add(loop, spine);
        break;
    }
    case LF_BUMERANG: case LF_KANCA: case LF_IC_L: {
        double leg = g(LS_BACAK), lean = g(LS_BACAK_ACI) * PI / 180, wi = g(LS_GEN_IC), wo = g(LS_GEN_DIS), wl = g(LS_GEN_BACAK);
        double rb = std::max(g(LS_BUKUM), 0.55 * std::max(wo, wl) + 0.018);
        Loop ctrl; std::vector<double> widths;
        if (s.family == LF_IC_L) {
            D2 a{-L / 2, 0}, b{L / 2, g(LS_EGIM)};
            D2 foot{a.a - leg * std::sin(lean), a.b - leg * std::cos(lean)};
            ctrl = {foot, a, b}; widths = {wl, wi, wo};
        } else {
            double sg = s.family == LF_BUMERANG ? -1 : 1;
            D2 corner{L / 2, g(LS_EGIM)}, tip{corner.a + leg * std::sin(lean), corner.b + sg * leg * std::cos(lean)};
            ctrl = {{-L / 2, 0}, corner, tip}; widths = {wi, wo, wl};
        }
        if (stroke(ctrl, widths, {rb}, g(LS_UC_IC_EGIM), g(LS_UC_DIS_EGIM), g(LS_UC_YUVARLAK), loop, spine)) add(loop, spine);
        break;
    }
    case LF_DIKEY: {
        double H = g(LS_YUKSEKLIK), lean = g(LS_YATIK), wb = g(LS_GEN_IC), wt = g(LS_GEN_DIS);
        if (stroke({{-lean * H / 2, -H / 2}, {0, 0}, {lean * H / 2, H / 2}}, {wb, (wb + wt) / 2, wt}, {0.0}, g(LS_UC_IC_EGIM), g(LS_UC_DIS_EGIM),
                   g(LS_UC_YUVARLAK), loop, spine)) add(loop, spine);
        break;
    }
    case LF_OK: {
        double H = g(LS_YUKSEKLIK), w = g(LS_GEN_IC), rb = std::max(g(LS_BUKUM), 0.55 * w + 0.018);
        if (stroke({{L / 2, H / 2}, {-L / 2, 0}, {L / 2, -H / 2}}, {g(LS_GEN_DIS), w, g(LS_GEN_DIS)}, {rb}, g(LS_UC_DIS_EGIM), -g(LS_UC_DIS_EGIM),
                   g(LS_UC_YUVARLAK), loop, spine)) add(loop, spine);
        break;
    }
    case LF_IKI_KAT: {
        double gap = g(LS_ARALIK), wt = g(LS_IKINCI_GEN), wm = (g(LS_GEN_IC) + g(LS_GEN_DIS)) / 2, e = g(LS_EGIM);
        double zt = wm / 2 + gap + wt / 2;
        Loop l1, s1, l2, s2;
        bool a = stroke({{-L / 2, zt}, {0, zt + e / 2}, {L / 2, zt + e}}, {wt, wt, wt * 0.9}, {0.0}, g(LS_UC_IC_EGIM), g(LS_UC_DIS_EGIM), g(LS_UC_YUVARLAK), l1, s1);
        double L2 = L * 0.86;
        bool b = stroke({{-L / 2, 0}, {-L / 2 + L2 / 2, e / 2}, {-L / 2 + L2, e * L2 / L}}, {g(LS_GEN_IC), wm, g(LS_GEN_DIS)}, {0.0},
                        g(LS_UC_IC_EGIM), g(LS_UC_DIS_EGIM), g(LS_UC_YUVARLAK), l2, s2);
        if (a && b) { add(l1, s1); add(l2, s2); }
        break;
    }
    case LF_YUVARLAK: {
        Loop l = resample(ellipse(0, 0, L / 2, g(LS_YUKSEKLIK) / 2, g(LS_YATIK) * 0.6), 0.003, true);
        add(l, axisSpine(l));
        break;
    }
    case LF_IKIZ_YUVARLAK: {
        double gap = g(LS_ARALIK), a = L / 2, b = g(LS_YUKSEKLIK) / 2;
        for (int k = 0; k < 2; ++k) {
            double cy = k == 0 ? -(a + gap / 2) : (a + gap / 2);
            Loop l = resample(ellipse(cy, 0, a, b, 0), 0.003, true);
            add(l, axisSpine(l));
        }
        break;
    }
    case LF_KOSELI: {
        double H = g(LS_YUKSEKLIK), lean = g(LS_YATIK), r = g(LS_KOSE), ho = g(LS_GEN_DIS), dz = g(LS_EGIM);
        int n = g(LS_KENAR_SAYISI) < 5 ? 4 : 6;
        Loop c;
        if (n == 4) c = {{-L / 2 - lean * H, -H / 2}, {L / 2, dz - ho / 2}, {L / 2 + lean * ho, dz + ho / 2}, {-L / 2 + lean * H, H / 2}};
        else c = {{-L / 2, -H * 0.25}, {-L / 2 + H * 0.35, -H / 2}, {L / 2 - ho * 0.4, dz - ho / 2}, {L / 2, dz},
                  {L / 2 - ho * 0.4 + lean * ho, dz + ho / 2}, {-L / 2 + H * 0.35 + lean * H, H / 2}, {-L / 2, H * 0.25}};
        if (area(c) < 0) std::reverse(c.begin(), c.end());
        size_t m = c.size(); bool convex = true;
        for (size_t i = 0; i < m; ++i) if (cross(c[i] - c[(i + m - 1) % m], c[(i + 1) % m] - c[i]) <= 0) convex = false;
        if (!convex) break;
        Loop l = resample(filletPolygon(c, r), 0.003, true);
        if (simpleLoop(l)) add(l, geodesicSpine(l));
        break;
    }
    case LF_SERBEST: {
        std::vector<std::vector<P2>> pts = s.points;
        if (pts.empty()) { LampSpec d; lampDefaultShape(d, LF_SERBEST); pts = d.points; }
        for (auto& P : pts) {
            Loop l;
            if (!freeLoop(P, std::max(0.0095, g(LS_YUMUSAKLIK)), l)) { if (err) *err = "Bir köşe çok keskin ya da çizgi kendini kesiyor"; pods.clear(); return false; }
            add(l, geodesicSpine(l));
        }
        break;
    }
    default: break;
    }
    if (pods.empty()) {
        if (err && err->empty()) *err = std::string("Bu ayarlarla şekil kurulamıyor (") + gStrokeWhy + "); bir sürgüyü geri al";
        return false;
    }
    // scale, centre
    double k = s.scale > 0.05f ? s.scale : 1.0;
    double mn[2] = {1e9, 1e9}, mx[2] = {-1e9, -1e9};
    for (auto& p : pods) for (auto& q : p.loop) { mn[0] = std::min(mn[0], q.a); mn[1] = std::min(mn[1], q.b); mx[0] = std::max(mx[0], q.a); mx[1] = std::max(mx[1], q.b); }
    D2 c{(mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2};
    std::vector<Pod> out;
    for (auto& p : pods) {
        Loop l, sp;
        for (auto& q : p.loop) l.push_back((q - c) * k);
        for (auto& q : p.spine) sp.push_back((q - c) * k);
        out.emplace_back(l, sp);
    }
    pods = out;
    for (size_t i = 0; i < pods.size(); ++i)
        for (size_t j = i + 1; j < pods.size(); ++j) {
            double dmin = 1e9;
            for (size_t q = 0; q < pods[i].loop.size(); q += 3) dmin = std::min(dmin, -pods[j].clear(pods[i].loop[q].a, pods[i].loop[q].b));
            if (dmin < 0.034) { if (err) *err = "İki parça birbirine çok yakın (en az 34 mm)"; return false; }
        }
    for (auto& p : pods) {
        double best = 0; for (auto& q : p.spine) best = std::max(best, p.clear(q.a, q.b));
        if (best < 0.016) { if (err) *err = "Far bir yerde 32 mm'den ince kalıyor"; return false; }
        if (!simpleLoop(offsetLoop(p.loop, -0.0066)) || !simpleLoop(offsetLoop(p.loop, 0.0125))) {
            if (err) *err = "Bir köşe kasa ya da yuva için çok keskin"; return false;
        }
    }
    return true;
}

bool lampOutlines(const LampSpec& s, std::vector<LampOutline>& out, std::string* err) {
    std::vector<Pod> pods;
    out.clear();
    if (!makePods(s, pods, err)) return false;
    for (auto& p : pods) {
        LampOutline o;
        for (auto& q : p.loop) o.loop.push_back({float(q.a), float(q.b)});
        for (auto& q : p.spine) o.spine.push_back({float(q.a), float(q.b)});
        out.push_back(o);
    }
    return true;
}

// ================================================================== 3D meshes
namespace {
struct D3 { double x = 0, y = 0, z = 0; };
inline D3 operator+(D3 a, D3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline D3 operator-(D3 a, D3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline D3 operator*(D3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double dot3(D3 a, D3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline D3 cross3(D3 a, D3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double len3(D3 a) { return std::sqrt(dot3(a, a)); }
inline D3 nrm3(D3 a) { double l = len3(a); return l > 1e-15 ? a * (1.0 / l) : D3{0, 0, 0}; }

struct Mesh {
    std::vector<D3> v;
    std::vector<std::array<int, 3>> t;
    std::vector<int> mat;   // per triangle, index into the lamp material table
    int addV(D3 p) { v.push_back(p); return int(v.size()) - 1; }
    void tri(int a, int b, int c, int m) { t.push_back({a, b, c}); mat.push_back(m); }
    void quad(int a, int b, int c, int d, int m) { tri(a, b, c, m); tri(a, c, d, m); }
    void append(const Mesh& o) {
        int base = int(v.size());
        v.insert(v.end(), o.v.begin(), o.v.end());
        for (size_t i = 0; i < o.t.size(); ++i) tri(o.t[i][0] + base, o.t[i][1] + base, o.t[i][2] + base, o.mat[i]);
    }
};

// consistent winding over every connected piece; closed pieces turned outwards
void fixOrientation(Mesh& m, bool outward = true) {
    size_t nt = m.t.size();
    std::unordered_map<unsigned long long, std::vector<int>> edges;
    auto key = [](int a, int b) { if (a > b) std::swap(a, b); return (unsigned long long)a << 32 | unsigned(b); };
    for (size_t i = 0; i < nt; ++i) for (int k = 0; k < 3; ++k) edges[key(m.t[i][k], m.t[i][(k + 1) % 3])].push_back(int(i));
    std::vector<int> comp(nt, -1);
    int nc = 0;
    for (size_t s = 0; s < nt; ++s) {
        if (comp[s] >= 0) continue;
        std::vector<int> stack{int(s)}; comp[s] = nc;
        std::vector<int> members;
        while (!stack.empty()) {
            int u = stack.back(); stack.pop_back(); members.push_back(u);
            for (int k = 0; k < 3; ++k) {
                int a = m.t[u][k], b = m.t[u][(k + 1) % 3];
                for (int w : edges[key(a, b)]) {
                    if (w == u || comp[w] >= 0) continue;
                    // neighbour must run the shared edge the other way
                    bool same = false;
                    for (int j = 0; j < 3; ++j) if (m.t[w][j] == a && m.t[w][(j + 1) % 3] == b) same = true;
                    if (same) std::swap(m.t[w][1], m.t[w][2]);
                    comp[w] = nc; stack.push_back(w);
                }
            }
        }
        if (outward) {
            double vol = 0;
            for (int u : members) { D3 a = m.v[m.t[u][0]], b = m.v[m.t[u][1]], c = m.v[m.t[u][2]]; vol += dot3(a, cross3(b, c)); }
            if (vol < 0) for (int u : members) std::swap(m.t[u][1], m.t[u][2]);
        }
        ++nc;
    }
}

std::vector<D2> roundedRect(double w, double h, double r, int seg = 4, double tilt = 0) {
    r = std::min(r, std::min(w / 2 * 0.999, h / 2 * 0.999));
    std::vector<D2> pts;
    double cs[4][3] = {{w / 2 - r, h / 2 - r, 0}, {-w / 2 + r, h / 2 - r, 90}, {-w / 2 + r, -h / 2 + r, 180}, {w / 2 - r, -h / 2 + r, 270}};
    for (auto& c : cs)
        for (int s = 0; s <= seg; ++s) { double a = (c[2] + 90.0 * s / seg) * PI / 180; pts.push_back({c[0] + r * std::cos(a), c[1] + r * std::sin(a)}); }
    double ct = std::cos(tilt), st = std::sin(tilt);
    for (auto& p : pts) p = {p.a * ct - p.b * st, p.a * st + p.b * ct};
    return pts;
}

// surface of revolution around +X through c; profile (x along the axis, r); r == 0 makes a pole
Mesh lathe(const std::vector<D2>& prof, D3 c, int seg, int m, bool loop = false) {
    Mesh M; D3 ax{1, 0, 0}, e1{0, 0, 1}, e2{0, 1, 0};
    (void)ax;
    std::vector<std::vector<int>> rings;
    for (auto& p : prof) {
        std::vector<int> r;
        if (p.b <= 1e-7) r.push_back(M.addV({c.x + p.a, c.y, c.z}));
        else for (int k = 0; k < seg; ++k) { double a = 2 * PI * k / seg; r.push_back(M.addV({c.x + p.a, c.y + p.b * (e2.y * std::sin(a)), c.z + p.b * std::cos(a) * e1.z})); }
        rings.push_back(r);
    }
    auto band = [&](const std::vector<int>& ra, const std::vector<int>& rb) {
        if (ra.size() == 1) { for (int k = 0; k < seg; ++k) M.tri(ra[0], rb[(k + 1) % seg], rb[k], m); }
        else if (rb.size() == 1) { for (int k = 0; k < seg; ++k) M.tri(ra[k], ra[(k + 1) % seg], rb[0], m); }
        else for (int k = 0; k < seg; ++k) { int k1 = (k + 1) % seg; M.quad(ra[k], ra[k1], rb[k1], rb[k], m); }
    };
    for (size_t i = 0; i + 1 < rings.size(); ++i) band(rings[i], rings[i + 1]);
    if (loop) band(rings.back(), rings[0]);
    return M;
}

// tube along path; section points (a, b) in the frame (N, B), B starts as `up`
Mesh sweep(const std::vector<D3>& path, const std::vector<D2>& sec, bool closed, D3 up, int m) {
    Mesh M; size_t n = path.size(), ns = sec.size();
    std::vector<D3> T(n);
    for (size_t i = 0; i < n; ++i) {
        D3 a = (closed || i > 0) ? path[(i + n - 1) % n] : path[i];
        D3 b = (closed || i + 1 < n) ? path[(i + 1) % n] : path[i];
        T[i] = nrm3(b - a);
    }
    D3 B = nrm3(up - T[0] * dot3(up, T[0]));
    for (size_t i = 0; i < n; ++i) {
        if (i > 0) B = nrm3(B - T[i] * dot3(B, T[i]));
        D3 N = nrm3(cross3(T[i], B));
        for (auto& s : sec) M.addV(path[i] + N * s.a + B * s.b);
    }
    size_t rows = closed ? n : n - 1;
    for (size_t i = 0; i < rows; ++i) {
        size_t i1 = (i + 1) % n;
        for (size_t k = 0; k < ns; ++k) { size_t k1 = (k + 1) % ns; M.quad(int(i * ns + k), int(i * ns + k1), int(i1 * ns + k1), int(i1 * ns + k), m); }
    }
    if (!closed) {
        for (int e = 0; e < 2; ++e) {
            size_t ring = e == 0 ? 0 : n - 1;
            D3 c{0, 0, 0}; for (size_t k = 0; k < ns; ++k) c = c + M.v[ring * ns + k];
            int ci = M.addV(c * (1.0 / ns));
            for (size_t k = 0; k < ns; ++k) M.tri(int(ring * ns + k), int(ring * ns + (k + 1) % ns), ci, m);
        }
    }
    return M;
}

// rings of equal size joined by quads (+ optional closing of the last ring to the first)
void ringMesh(Mesh& M, const std::vector<std::vector<D3>>& rings, const std::vector<int>& matPerBand, int baseIdx[]) {
    (void)baseIdx;
    size_t L = rings[0].size();
    int base = int(M.v.size());
    for (auto& r : rings) for (auto& p : r) M.addV(p);
    for (size_t k = 0; k + 1 < rings.size(); ++k)
        for (size_t q = 0; q < L; ++q) {
            size_t q1 = (q + 1) % L;
            M.quad(base + int(k * L + q), base + int(k * L + q1), base + int((k + 1) * L + q1), base + int((k + 1) * L + q), matPerBand[k]);
        }
}

// ear clipping of a simple polygon; returns index triangles (CCW)
std::vector<std::array<int, 3>> earClip(const Loop& P) {
    std::vector<std::array<int, 3>> out;
    std::vector<int> idx(P.size()); for (size_t i = 0; i < P.size(); ++i) idx[i] = int(i);
    if (area(P) < 0) std::reverse(idx.begin(), idx.end());
    size_t i = 0; int stall = 0;
    while (idx.size() > 3) {
        size_t n = idx.size();
        if (i >= n) i = 0;
        int a = idx[(i + n - 1) % n], b = idx[i], c = idx[(i + 1) % n];
        double cr = orient(P[a], P[b], P[c]);
        bool ear = cr > 1e-14;
        if (ear) {
            double mnx = std::min({P[a].a, P[b].a, P[c].a}), mxx = std::max({P[a].a, P[b].a, P[c].a});
            double mny = std::min({P[a].b, P[b].b, P[c].b}), mxy = std::max({P[a].b, P[b].b, P[c].b});
            for (size_t j = 0; j < n && ear; ++j) {
                int q = idx[j]; if (q == a || q == b || q == c) continue;
                const D2& Q = P[q];
                if (Q.a < mnx || Q.a > mxx || Q.b < mny || Q.b > mxy) continue;
                // only reflex vertices can sit inside an ear
                int qa = idx[(j + n - 1) % n], qc = idx[(j + 1) % n];
                if (orient(P[qa], Q, P[qc]) > 1e-14) continue;
                if (orient(P[a], P[b], Q) >= 0 && orient(P[b], P[c], Q) >= 0 && orient(P[c], P[a], Q) >= 0) ear = false;
            }
        }
        if (ear) { out.push_back({a, b, c}); idx.erase(idx.begin() + i); stall = 0; continue; }
        ++i;
        if (++stall > int(n) + 2) {   // numerically flat corner: drop the flattest vertex
            size_t flat = 0; double fv = 1e18;
            for (size_t k = 0; k < n; ++k) { double v = std::fabs(orient(P[idx[(k + n - 1) % n]], P[idx[k]], P[idx[(k + 1) % n]])); if (v < fv) { fv = v; flat = k; } }
            out.push_back({idx[(flat + n - 1) % n], idx[flat], idx[(flat + 1) % n]});
            idx.erase(idx.begin() + flat); stall = 0;
        }
    }
    if (idx.size() == 3) out.push_back({idx[0], idx[1], idx[2]});
    return out;
}

// split interior edges longer than h (boundary edges are kept so neighbouring strips still meet)
void refine2D(std::vector<D2>& pts, std::vector<std::array<int, 3>>& tris, double h, int passes = 7) {
    auto key = [](int a, int b) { if (a > b) std::swap(a, b); return (unsigned long long)a << 32 | unsigned(b); };
    for (int pass = 0; pass < passes; ++pass) {
        std::unordered_map<unsigned long long, int> cnt;
        for (auto& t : tris) for (int k = 0; k < 3; ++k) cnt[key(t[k], t[(k + 1) % 3])]++;
        std::unordered_map<unsigned long long, int> mid;
        for (auto& t : tris)
            for (int k = 0; k < 3; ++k) {
                int a = t[k], b = t[(k + 1) % 3]; auto kk = key(a, b);
                if (cnt[kk] == 2 && !mid.count(kk) && len(pts[a] - pts[b]) > h) { mid[kk] = int(pts.size()); pts.push_back((pts[a] + pts[b]) * 0.5); }
            }
        if (mid.empty()) break;
        std::vector<std::array<int, 3>> nt;
        for (auto& t : tris) {
            int m[3];
            for (int k = 0; k < 3; ++k) { auto it = mid.find(key(t[k], t[(k + 1) % 3])); m[k] = it == mid.end() ? -1 : it->second; }
            int c = (m[0] >= 0) + (m[1] >= 0) + (m[2] >= 0);
            if (c == 0) { nt.push_back(t); continue; }
            if (c == 3) {
                nt.push_back({t[0], m[0], m[2]}); nt.push_back({m[0], t[1], m[1]}); nt.push_back({m[2], m[1], t[2]}); nt.push_back({m[0], m[1], m[2]});
                continue;
            }
            // rotate so that edge 0 is split
            int r = 0; while (m[r] < 0) ++r;
            int a = t[r], b = t[(r + 1) % 3], cc = t[(r + 2) % 3];
            int ma = m[r], mb = m[(r + 1) % 3], mc = m[(r + 2) % 3];
            if (c == 1) { nt.push_back({a, ma, cc}); nt.push_back({ma, b, cc}); continue; }
            if (mb >= 0) {   // edges ab and bc split
                nt.push_back({ma, b, mb});
                if (len(pts[a] - pts[mb]) < len(pts[ma] - pts[cc])) { nt.push_back({a, ma, mb}); nt.push_back({a, mb, cc}); }
                else { nt.push_back({a, ma, cc}); nt.push_back({ma, mb, cc}); }
            } else {        // edges ab and ca split
                nt.push_back({a, ma, mc});
                if (len(pts[ma] - pts[cc]) < len(pts[b] - pts[mc])) { nt.push_back({ma, b, cc}); nt.push_back({ma, cc, mc}); }
                else { nt.push_back({ma, b, mc}); nt.push_back({b, cc, mc}); }
            }
        }
        tris = nt;
    }
}

// triangulate the inside of a simple loop with extra points on a grid of spacing h (kept
// clear of the border); ear clipping, point insertion and Delaunay edge flips that never
// touch the border edges. pts returns the loop first, then the inside points.
inline double incircle(D2 a, D2 b, D2 c, D2 d) {
    double ax = a.a - d.a, ay = a.b - d.b, bx = b.a - d.a, by = b.b - d.b, cx = c.a - d.a, cy = c.b - d.b;
    return (ax * ax + ay * ay) * (bx * cy - by * cx) - (bx * bx + by * by) * (ax * cy - ay * cx) + (cx * cx + cy * cy) * (ax * by - ay * bx);
}
void cdtFill(const Loop& loop, double h, std::vector<D2>& pts, std::vector<std::array<int, 3>>& tris) {
    pts = loop;
    tris = earClip(loop);
    for (auto& t : tris) if (orient(pts[t[0]], pts[t[1]], pts[t[2]]) < 0) std::swap(t[1], t[2]);
    auto key = [](int a, int b) { if (a > b) std::swap(a, b); return (unsigned long long)a << 32 | unsigned(b); };
    auto flipAll = [&]() {
        for (int pass = 0; pass < 4000; ++pass) {
            std::unordered_map<unsigned long long, std::vector<int>> em;
            em.reserve(tris.size() * 3);
            for (size_t i = 0; i < tris.size(); ++i) for (int k = 0; k < 3; ++k) em[key(tris[i][k], tris[i][(k + 1) % 3])].push_back(int(i));
            std::vector<char> touched(tris.size(), 0);
            int flips = 0;
            for (auto& kv : em) {
                if (kv.second.size() != 2) continue;
                int t1 = kv.second[0], t2 = kv.second[1];
                if (touched[t1] || touched[t2]) continue;
                int a = int(kv.first >> 32), b = int(kv.first & 0xffffffffu);
                int c = -1, d = -1;
                for (int k = 0; k < 3; ++k) { if (tris[t1][k] != a && tris[t1][k] != b) c = tris[t1][k]; if (tris[t2][k] != a && tris[t2][k] != b) d = tris[t2][k]; }
                // orient a,b so that (a,b,c) is CCW
                if (orient(pts[a], pts[b], pts[c]) < 0) std::swap(a, b);
                if (incircle(pts[a], pts[b], pts[c], pts[d]) <= 1e-18) continue;
                // new triangles (c, a, d) and (c, d, b) must both be proper
                if (orient(pts[c], pts[a], pts[d]) <= 1e-16 || orient(pts[c], pts[d], pts[b]) <= 1e-16) continue;
                tris[t1] = {c, a, d}; tris[t2] = {c, d, b};
                touched[t1] = touched[t2] = 1; ++flips;
            }
            if (!flips) break;
        }
    };
    flipAll();
    if (h <= 0) return;
    Pod pod(loop, {});
    double mn[2] = {1e9, 1e9}, mx[2] = {-1e9, -1e9};
    for (auto& p : loop) { mn[0] = std::min(mn[0], p.a); mn[1] = std::min(mn[1], p.b); mx[0] = std::max(mx[0], p.a); mx[1] = std::max(mx[1], p.b); }
    // grid with an odd offset so no point lands on an existing edge
    // a thin strip gets a finer grid, so no long sliver spans a curved cap
    double maxClear = 0, hs = std::max(0.002, std::min(mx[0] - mn[0], mx[1] - mn[1]) / 16);
    for (double y = mn[0] + hs / 2; y < mx[0]; y += hs)
        for (double z = mn[1] + hs / 2; z < mx[1]; z += hs) maxClear = std::max(maxClear, pod.clear(y, z));
    h = std::max(0.003, std::min(h, 0.9 * maxClear));
    for (double y = mn[0] + h * 0.537; y < mx[0]; y += h)
        for (double z = mn[1] + h * 0.419 + (int((y - mn[0]) / h) % 2) * h * 0.5; z < mx[1]; z += h) {
            if (pod.clear(y, z) < 0.35 * h) continue;
            D2 q{y, z};
            for (size_t i = 0; i < tris.size(); ++i) {
                auto t = tris[i];
                D2 A_ = pts[t[0]], B_ = pts[t[1]], C_ = pts[t[2]];
                if (q.a < std::min({A_.a, B_.a, C_.a}) || q.a > std::max({A_.a, B_.a, C_.a}) || q.b < std::min({A_.b, B_.b, C_.b}) || q.b > std::max({A_.b, B_.b, C_.b})) continue;
                if (orient(A_, B_, q) > 1e-14 && orient(B_, C_, q) > 1e-14 && orient(C_, A_, q) > 1e-14) {
                    int ni = int(pts.size()); pts.push_back(q);
                    tris[i] = {t[0], t[1], ni}; tris.push_back({t[1], t[2], ni}); tris.push_back({t[2], t[0], ni});
                    break;
                }
            }
        }
    flipAll();
}

// ---------------------------------------------------------------- materials
enum LM : int { M_HOUSING, M_REFLECTOR, M_SHROUD, M_CHROME, M_BLACK, M_FRIT, M_GLASS, M_GLASS_PROJ, M_GLASS_CRYSTAL,
                M_DRL, M_LOW, M_HIGH, M_TURN, M_PAINT, M_LINER, M_BEZEL, M_OPTIC, M_REFLECTOR_MID, M_REFLECTOR_DIM, M_COUNT };

std::vector<Material> lampMaterials(const LampSpec& s) {
    auto mk = [](const char* n, float r, float g, float b, float met, float rough, float cc = 0, float opac = 1, uint32_t flags = 0, int role = R_NONE) {
        Material m{}; m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = b; m.metallic = met; m.roughness = rough; m.clearcoat = cc;
        m.clearcoatRoughness = 0.03f; m.flakes = 0; m.opacity = opac; m.flags = flags; m.role = role; m.emissiveStrength = 0;
        return m;
    };
    std::vector<Material> M(M_COUNT);
    M[M_HOUSING] = mk("Lamp_Housing", 0.012f, 0.012f, 0.013f, 0, 0.55f);
    M[M_REFLECTOR] = mk("Lamp_Reflector", 0.92f, 0.92f, 0.93f, 1, 0.04f);
    M[M_SHROUD] = mk("Lamp_Shroud", 0.55f, 0.56f, 0.58f, 1, 0.22f);
    M[M_OPTIC] = mk("Lamp_Optic", 0.34f, 0.35f, 0.38f, 1, 0.07f);      // the inside of a projector: seen through its lens it is a dark well, not a mirror
    M[M_CHROME] = mk("Lamp_Chrome", 0.90f, 0.90f, 0.92f, 1, 0.06f);
    M[M_BLACK] = mk("Lamp_Black", 0.006f, 0.006f, 0.007f, 0, 0.25f, 0.6f);
    M[M_FRIT] = mk("Lamp_Frit", 0.004f, 0.004f, 0.005f, 0, 0.08f, 1.0f);
    M[M_GLASS] = mk("Glass_Lamp_Outer", 0.1f, 0.1f, 0.1f, 0, 0.02f, 0, 0.22f, MF_TRANSPARENT);
    M[M_GLASS_PROJ] = mk("Glass_Projector", 0.1f, 0.1f, 0.1f, 0, 0.02f, 0, 0.30f, MF_TRANSPARENT);
    M[M_GLASS_CRYSTAL] = mk("Glass_Crystal", 0.1f, 0.1f, 0.1f, 0, 0.0f, 0, 0.35f, MF_TRANSPARENT);
    auto lamp = [&](int i, const char* n, uint32_t f, float r, float g, float b, float br) {
        M[i] = mk(n, br, br, br, 0, 0.2f);
        M[i].flags = f | MF_EMISSIVE; M[i].emissive[0] = r; M[i].emissive[1] = g; M[i].emissive[2] = b; M[i].emissiveStrength = 1;
    };
    static const float led[3][3] = {{0.86f, 0.92f, 1.0f}, {1.0f, 0.97f, 0.92f}, {1.0f, 0.86f, 0.68f}};
    int li = std::max(0, std::min(2, s.led));
    lamp(M_DRL, "Lamp_DRL", MF_LIGHT_DRL, led[li][0], led[li][1], led[li][2], 0.85f);
    lamp(M_LOW, "Lamp_Low", MF_LIGHT_HEAD, 1.0f, 0.95f, 0.86f, 0.7f);
    lamp(M_HIGH, "Lamp_High", MF_LIGHT_HEAD, 0.92f, 0.95f, 1.0f, 0.7f);
    lamp(M_TURN, "Lamp_Turn_Front", MF_LIGHT_INDICATOR, 1.0f, 0.42f, 0.04f, 0.5f);
    M[M_TURN].base[0] = 0.60f; M[M_TURN].base[1] = 0.56f; M[M_TURN].base[2] = 0.50f;      // off, a light guide of today looks milky; only the light is amber
    // the bowl and the projector's lens carry the light of the bulb they surround
    auto lit = [&](int i, float r, float g, float b, float k) { M[i].flags |= MF_EMISSIVE | MF_LIGHT_HEAD; M[i].emissive[0] = r; M[i].emissive[1] = g; M[i].emissive[2] = b; M[i].emissiveStrength = k; };
    lit(M_REFLECTOR, li == 2 ? 1.0f : 0.96f, li == 2 ? 0.86f : 0.95f, li == 2 ? 0.66f : 0.98f, 0.50f);
    // the facets of a big bowl throw the light different ways: from any one place some are full of it and some nearly dark
    for (int k : {0, 1}) {
        M[size_t(M_REFLECTOR_MID + k)] = M[M_REFLECTOR]; M[size_t(M_REFLECTOR_MID + k)].name = k ? "Lamp_Reflector_Dim" : "Lamp_Reflector_Mid";
        M[size_t(M_REFLECTOR_MID + k)].emissiveStrength = k ? 0.025f : 0.13f;
    }
    lit(M_GLASS_PROJ, 0.95f, 0.97f, 1.0f, 0.50f);
    M[M_PAINT] = mk("Body_Paint", 0.010f, 0.032f, 0.029f, 0.55f, 0.30f, 1.0f, 1, MF_PAINT, R_PAINT);
    M[M_LINER] = mk("Bay_Liner", 0.018f, 0.018f, 0.020f, 0, 0.75f);
    // the inner mask: metallised grey, gloss black, dark chrome or brushed titanium, as real lamps are finished inside
    // (vacuum-metallised plastic is bright and satin, so it catches the studio's light behind the lens instead of reading as a hole)
    // carbon wears the woven pattern (vk_detail), body colour takes the car's paint, bronze is dark anodised (a light copper reads as bare card in a lamp), pearl is a white
    // ceramic-like coat as some lamps have round the projector
    static const float bez[LFI_COUNT][5] = {{0.155f, 0.160f, 0.170f, 0.75f, 0.34f}, {0.010f, 0.010f, 0.011f, 0, 0.16f},
                                            {0.36f, 0.365f, 0.38f, 1.0f, 0.17f}, {0.40f, 0.375f, 0.335f, 0.90f, 0.30f},
                                            {0.030f, 0.031f, 0.034f, 0.25f, 0.30f}, {0.20f, 0.135f, 0.080f, 0.82f, 0.30f},
                                            {0.80f, 0.79f, 0.76f, 0.10f, 0.18f}, {0.3f, 0.3f, 0.3f, 0.5f, 0.3f}};
    int fi = std::max(0, std::min(LFI_COUNT - 1, s.finish));
    const bool coat = fi == LFI_SIYAH || fi == LFI_KARBON || fi == LFI_SEDEF || fi == LFI_GOVDE;
    M[M_BEZEL] = mk(fi == LFI_KARBON ? "Lamp_Bezel_Carbon" : "Lamp_Bezel", bez[fi][0], bez[fi][1], bez[fi][2], bez[fi][3], bez[fi][4], coat ? 1.0f : 0.3f);
    if (fi == LFI_GOVDE) { M[M_BEZEL].flags |= MF_PAINT; M[M_BEZEL].role = R_PAINT; }
    // the outer lens: clear, or smoked as sporting and night editions are (a darker pane over the same lamps)
    static const float tint[LTN_COUNT][2] = {{0.10f, 0.22f}, {0.040f, 0.40f}, {0.016f, 0.56f}};
    const int ti = std::max(0, std::min(LTN_COUNT - 1, s.tint));
    for (int k = 0; k < 3; ++k) M[M_GLASS].base[k] = tint[ti][0];
    M[M_GLASS].opacity = tint[ti][1];
    return M;
}
int funcMat(int fn) {
    switch (fn) { case LFN_DRL: return M_DRL; case LFN_KISA: return M_LOW; case LFN_UZUN: return M_HIGH; case LFN_SINYAL: return M_TURN; default: return -1; }
}
}  // namespace

// ================================================================== the lamp
namespace {
const double WALL = 0.0095;   // every part keeps this far from the lens outline
const double GAP = 0.0020;    // and this far from every other part

struct Box {
    double y, z, hx = 0, hy = 0, r = 0, ang = 0;
    void corners(D2 c[4]) const {
        double cs = std::cos(ang), sn = std::sin(ang);
        double q[4][2] = {{-hx, -hy}, {hx, -hy}, {hx, hy}, {-hx, hy}};
        for (int i = 0; i < 4; ++i) c[i] = {y + q[i][0] * cs - q[i][1] * sn, z + q[i][0] * sn + q[i][1] * cs};
    }
};
double ptSeg(D2 p, D2 a, D2 b) {
    D2 d = b - a; double l2 = dot(d, d);
    double t = l2 == 0 ? 0 : std::max(0.0, std::min(1.0, dot(p - a, d) / l2));
    return len(p - (a + d * t));
}
double segDist(D2 p1, D2 p2, D2 q1, D2 q2) {
    if (segCross(p1, p2, q1, q2)) return 0;
    return std::min(std::min(ptSeg(p1, q1, q2), ptSeg(p2, q1, q2)), std::min(ptSeg(q1, p1, p2), ptSeg(q2, p1, p2)));
}
bool insideQuad(D2 p, const D2 C[4]) {
    int sg = 0;
    for (int i = 0; i < 4; ++i) {
        double cr = orient(C[i], C[(i + 1) % 4], p);
        if (std::fabs(cr) < 1e-15) continue;
        int s = cr > 0 ? 1 : -1;
        if (!sg) sg = s; else if (s != sg) return false;
    }
    return sg != 0;
}
double boxDist(const Box& a, const Box& b) {
    if (a.hx == 0 && a.hy == 0 && b.hx == 0 && b.hy == 0) return std::hypot(a.y - b.y, a.z - b.z) - a.r - b.r;
    if (std::hypot(a.y - b.y, a.z - b.z) > std::hypot(a.hx, a.hy) + std::hypot(b.hx, b.hy) + a.r + b.r + 0.01) return 1.0;
    D2 A_[4], B_[4]; a.corners(A_); b.corners(B_);
    if (a.hx > 0 && a.hy > 0) for (auto& p : B_) if (insideQuad(p, A_)) return -1;
    if (b.hx > 0 && b.hy > 0) for (auto& p : A_) if (insideQuad(p, B_)) return -1;
    double d = 1e9;
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) d = std::min(d, segDist(A_[i], A_[(i + 1) % 4], B_[j], B_[(j + 1) % 4]));
    return d - a.r - b.r;
}

struct Piece { std::string obj; Mesh mesh; };

struct Builder {
    const LampSpec& spec;
    std::vector<Pod> pods;
    double Y0 = 0, Y1 = 0, Zmax = 0, sw = 0, vc = 0, depth = 0;
    std::vector<Box> boxes;
    std::vector<Piece> pieces;
    std::vector<LampPlaced> placed;
    int skipped = 0;
    explicit Builder(const LampSpec& s) : spec(s) {}

    bool init(std::string* err) {
        if (!makePods(spec, pods, err)) return false;
        Y0 = 1e9; Y1 = -1e9; Zmax = 0;
        for (auto& p : pods) for (auto& q : p.loop) { Y0 = std::min(Y0, q.a); Y1 = std::max(Y1, q.a); Zmax = std::max(Zmax, std::fabs(q.b)); }
        double span = Y1 - Y0;
        sw = spec.sweep * std::min(1.0, span / 0.5);
        vc = std::min(double(spec.vcurv), 0.022 / std::pow(std::max(Zmax, 0.02), 2));
        depth = spec.depth;
        return true;
    }
    double u(double y) const { return std::max(0.0, std::min(1.2, (y - Y0) / std::max(Y1 - Y0, 1e-6))); }
    double faceX(double y, double z) const { double uu = u(y); return -sw * uu * uu - vc * z * z; }
    double backX(double y, double z) const { (void)z; double uu = u(y); return -depth - 0.5 * sw * uu * uu; }
    D3 normal(double y, double z) const {
        double e = 1e-4;
        return nrm3({1, -(faceX(y + e, z) - faceX(y - e, z)) / (2 * e), -(faceX(y, z + e) - faceX(y, z - e)) / (2 * e)});
    }
    double depthX(double y, double z, double r, double front) const {
        // the part's flat front has to stay behind the lens everywhere over its footprint, so
        // it goes by the point where the lens falls back the most (sweep, curvature)
        double x0 = faceX(y, z), d = 0;
        for (int ring = 1; ring <= 2; ++ring)
            for (int k = 0; k < 24; ++k) {
                double a = 2 * PI * k / 24, rr = r * ring / 2;
                d = std::max(d, x0 - faceX(y + rr * std::cos(a), z + rr * std::sin(a)));
            }
        return x0 - 0.008 - d - front;
    }
    double backLimit(double y, double z, double r) const {
        double m = -1e9;
        for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) m = std::max(m, backX(y + i * r, z + j * r));
        return m + 0.0065;
    }
    int podAt(double y, double z, double* c = nullptr) const {
        int bi = 0; double best = -1e9;
        for (size_t i = 0; i < pods.size(); ++i) { double v = pods[i].clear(y, z); if (v > best) { best = v; bi = int(i); } }
        if (c) *c = best;
        return bi;
    }
    bool depthOk(double y, double z, double rad, double front, double length) const { return front - length > backLimit(y, z, rad); }

    // ---------------------------------------------------------- shell
    void lens(const Pod& pod, Mesh& M, double frit, bool signal) {
        const Loop& B = pod.loop; size_t n = B.size();
        Loop inner = offsetLoop(B, -frit);
        std::vector<D2> pts; std::vector<std::array<int, 3>> tris;
        cdtFill(inner, 0.010, pts, tris);
        int base = int(M.v.size());
        // front: border ring, inner ring + inside points; back: the same 3 mm behind
        auto F = [&](D2 p) { return D3{faceX(p.a, p.b), p.a, p.b}; };
        for (auto& p : B) M.addV(F(p));                                   // 0..n-1 front border
        int fi = int(M.v.size()); for (auto& p : pts) M.addV(F(p));        // front inner + inside
        int bb = int(M.v.size()); for (auto& p : B) M.addV(F(p) + D3{-0.003, 0, 0});
        int bi = int(M.v.size()); for (auto& p : pts) M.addV(F(p) + D3{-0.003, 0, 0});
        // Use a continuous arc behind the outer lens. It shares the lens
        // edges exactly and needs no extra coplanar faces or cut in the wing.
        double x0 = Y1, x1 = Y0, y0 = Zmax, y1 = -Zmax;
        if (signal) for (auto& p : B) {
            x0 = std::min(x0, p.a); x1 = std::max(x1, p.a);
            y0 = std::min(y0, p.b); y1 = std::max(y1, p.b);
        }
        std::vector<bool> turn;
        if (signal && x1 == Y1 && x1 > x0 && y1 > y0) {
            turn.resize(n);
            double best = -1e9, span = 0;
            size_t corner = 0;
            for (size_t k = 0; k < n; ++k) {
                const size_t k1 = (k + 1) % n;
                const double x = (B[k].a + B[k1].a - x0 - x1) / (x1 - x0);
                const double y = (B[k].b + B[k1].b - y0 - y1) / (y1 - y0);
                if (x > 0.25 && y < -0.35) {
                    turn[k] = true;
                    span += len(B[k1] - B[k]);
                }
                if (x - y > best) { best = x - y; corner = k; }
            }
            // A swept lens can miss the lower outer quadrant entirely.
            // Follow the perimeter from its nearest edge in both directions.
            if (span < 0.018) {
                std::fill(turn.begin(), turn.end(), false);
                turn[corner] = true;
                for (int dir : {-1, 1}) {
                    size_t k = corner;
                    for (double arc = 0; arc < 0.028;) {
                        k = dir < 0 ? (k + n - 1) % n : (k + 1) % n;
                        if (turn[k]) break;
                        turn[k] = true;
                        arc += len(B[(k+1)%n] - B[k]);
                    }
                }
            }
        }
        for (size_t k = 0; k < n; ++k) {
            size_t k1 = (k + 1) % n;
            const int band = !turn.empty() && turn[k] ? M_TURN : M_FRIT;
            M.quad(base + int(k), base + int(k1), fi + int(k1), fi + int(k), M_GLASS);            // front band
            M.quad(bb + int(k), bi + int(k), bi + int(k1), bb + int(k1), band);                   // back band
        }
        for (auto& t : tris) { M.tri(fi + t[0], fi + t[1], fi + t[2], M_GLASS); M.tri(bi + t[0], bi + t[2], bi + t[1], M_GLASS); }
        Loop grown = offsetLoop(B, 0.0006);
        int mid = int(M.v.size()); for (auto& p : grown) M.addV(F(p) + D3{-0.0015, 0, 0});
        for (size_t k = 0; k < n; ++k) {
            size_t k1 = (k + 1) % n;
            M.quad(base + int(k1), base + int(k), mid + int(k), mid + int(k1), M_FRIT);
            M.quad(mid + int(k1), mid + int(k), bb + int(k), bb + int(k1), M_FRIT);
        }
    }
    std::vector<std::vector<D3>> housingRings(const Pod& pod, int K = 8) const {
        const double draft = 0.0050;
        std::vector<std::vector<D3>> rings;
        for (int k = 0; k <= K; ++k) {
            double f = double(k) / K;
            Loop l = offsetLoop(pod.loop, -(0.0015 + draft * std::pow(f, 1.2)));
            std::vector<D3> r;
            for (size_t q = 0; q < l.size(); ++q) {
                double x0 = faceX(pod.loop[q].a, pod.loop[q].b) - 0.0045;
                double x1 = backX(l[q].a, l[q].b);
                r.push_back({x0 + (x1 - x0) * f, l[q].a, l[q].b});
            }
            rings.push_back(r);
        }
        return rings;
    }
    void capFill(Mesh& M, const std::vector<D3>& ring, int ringBase, std::function<double(double, double)> xf, int mat, double h) {
        Loop L; for (auto& p : ring) L.push_back({p.y, p.z});
        std::vector<D2> pts; std::vector<std::array<int, 3>> tris;
        cdtFill(L, h, pts, tris);
        size_t n = L.size();
        int extra = int(M.v.size());
        for (size_t i = n; i < pts.size(); ++i) M.addV({xf(pts[i].a, pts[i].b), pts[i].a, pts[i].b});
        auto id = [&](int i) { return i < int(n) ? ringBase + i : extra + i - int(n); };
        for (auto& t : tris) M.tri(id(t[0]), id(t[1]), id(t[2]), mat);
    }
    void housing(const Pod& pod, Mesh& M) {
        Mesh H;
        auto rings = housingRings(pod);
        int K = int(rings.size()) - 1;
        std::vector<int> mats(K, M_HOUSING);
        // A stepped metallised reveal immediately behind the printed seal.
        // Keep it inside the original wall envelope and well clear of the optics.
        const Loop lip = offsetLoop(pod.loop, -0.0057);
        if (lip.size() == rings.front().size()) {
            std::vector<D3> front, back;
            for (auto& pt : lip) {
                double z = faceX(pt.a,pt.b);
                front.push_back({z-0.009,pt.a,pt.b});
                back.push_back({z-0.012,pt.a,pt.b});
            }
            rings.insert(rings.begin()+1,{front,back});
            mats.insert(mats.begin(),{M_SHROUD,M_CHROME});
            K+=2;
        }
        ringMesh(H, rings, mats, nullptr);
        size_t n = rings[0].size();
        const size_t cap0 = H.t.size();
        capFill(H, rings.back(), int(K * n), [&](double y, double z) { return backX(y, z); }, M_HOUSING, 0.02);
        fixOrientation(H, false);
        // turn it so the inside of the cup faces the lens (+x on the back)
        {
            double sx = 0;
            for (size_t i = cap0; i < H.t.size(); ++i) {
                D3 a = H.v[H.t[i][0]], b = H.v[H.t[i][1]], c = H.v[H.t[i][2]];
                sx += cross3(b - a, c - a).x;
            }
            if (sx < 0) for (auto& t : H.t) std::swap(t[1], t[2]);
        }
        // 2 mm wall behind (away from the inside): vertex normals of the inner surface
        std::vector<D3> vn(H.v.size(), D3{0, 0, 0});
        for (auto& t : H.t) { D3 nn = cross3(H.v[t[1]] - H.v[t[0]], H.v[t[2]] - H.v[t[0]]); for (int k = 0; k < 3; ++k) vn[t[k]] = vn[t[k]] + nn; }
        size_t nv = H.v.size(), nt = H.t.size();
        for (size_t i = 0; i < nv; ++i) H.v.push_back(H.v[i] - nrm3(vn[i]) * 0.002);
        for (size_t i = 0; i < nt; ++i) H.tri(int(nv) + H.t[i][0], int(nv) + H.t[i][2], int(nv) + H.t[i][1], M_HOUSING);
        // rim at the open front
        for (size_t q = 0; q < n; ++q) {
            size_t q1 = (q + 1) % n;
            H.quad(int(q), int(nv + q), int(nv + q1), int(q1), M_HOUSING);
        }
        fixOrientation(H, true);
        M.append(H);
    }
    void bay(const Pod& pod, Mesh& M, std::vector<std::array<float, 3>>& cutOut, double gap = 0.0034) {
        Mesh Bm;
        Loop cut = offsetLoop(pod.loop, gap + 0.0006);
        std::vector<std::vector<D3>> rings;
        std::vector<D3> c3; for (auto& p : cut) c3.push_back({faceX(p.a, p.b), p.a, p.b});
        rings.push_back(c3);
        auto hr = housingRings(pod);
        int K = int(hr.size()) - 1;
        for (int k = 0; k <= K; ++k) {
            Loop yz; for (auto& p : hr[k]) yz.push_back({p.y, p.z});
            Loop off = offsetLoop(yz, 0.0085 + 0.002 * k / K);
            std::vector<D3> r;
            for (size_t q = 0; q < off.size(); ++q) {
                // the body face may fall away outside the lamp (sweep, curvature): the bay wall
                // starts behind the body face at its own place, not at the lamp's
                const D3& h = hr[k][q];
                double drop = std::max(0.0, faceX(pod.loop[q].a, pod.loop[q].b) - faceX(off[q].a, off[q].b));
                double x = std::max(h.x - drop, backX(off[q].a, off[q].b) - 0.008 + 0.003);
                r.push_back({x, off[q].a, off[q].b});
            }
            rings.push_back(r);
        }
        auto bx = [&](double y, double z) { return backX(y, z) - 0.008; };
        std::vector<D3> last; for (auto& p : rings.back()) last.push_back({bx(p.y, p.z), p.y, p.z});
        rings.push_back(last);
        std::vector<int> mats(rings.size() - 1, M_LINER); mats[0] = M_PAINT;
        ringMesh(Bm, rings, mats, nullptr);
        size_t n = last.size();
        capFill(Bm, last, int((rings.size() - 1) * n), bx, M_LINER, 0.02);
        fixOrientation(Bm, false);
        double sx = 0;
        for (size_t i = 0; i < Bm.t.size(); ++i) {
            D3 a = Bm.v[Bm.t[i][0]], b = Bm.v[Bm.t[i][1]], c = Bm.v[Bm.t[i][2]];
            if (std::fabs(a.x - bx(a.y, a.z)) < 1e-6 && std::fabs(b.x - bx(b.y, b.z)) < 1e-6) sx += cross3(b - a, c - a).x;
        }
        if (sx < 0) for (auto& t : Bm.t) std::swap(t[1], t[2]);
        M.append(Bm);
        for (auto& p : c3) cutOut.push_back({float(p.y), float(p.z), float(p.x)});
    }

    // ---------------------------------------------------------- inner mask
    // The styled panel between the lens and the back of a real lamp: a sheet a few centimetres behind the lens, cut
    // open round every optic that reaches back through it, with a short satin reveal round each opening. Lights that
    // stand in front of it sit on it. The openings follow the parts themselves (every triangle that reaches within
    // 1.2 mm of the sheet or behind it is kept 3 mm clear), so the sheet cannot touch any of them.
    void mask(Mesh& M) {
        const double h = 0.0018, margin = 0.0030, wall = 0.007;
        const double dEdge = 0.0185, near = 0.0178;      // the sheet's highest place behind the lens; whatever reaches deeper than `near` gets an opening
        const double dB = std::max(0.030, std::min(0.052, 0.22 * depth));
        for (const Pod& pod : pods) {
            Loop outer = offsetLoop(pod.loop, -0.0090);
            if (outer.size() < 8 || !simpleLoop(outer) || area(outer) <= 0) continue;
            double y0 = 1e9, y1 = -1e9, z0 = 1e9, z1 = -1e9;
            for (auto& p : outer) { y0 = std::min(y0, p.a); y1 = std::max(y1, p.a); z0 = std::min(z0, p.b); z1 = std::max(z1, p.b); }
            bool deepEnough = true;
            for (auto& p : outer) if (faceX(p.a, p.b) - dB - wall < backX(p.a, p.b) + 0.006) { deepEnough = false; break; }
            if (!deepEnough) continue;
            y0 -= 2 * h; z0 -= 2 * h; y1 += 2 * h; z1 += 2 * h;
            const int nx = int(std::ceil((y1 - y0) / h)) + 1, ny = int(std::ceil((z1 - z0) / h)) + 1;
            if (size_t(nx) * size_t(ny) > 600000) continue;
            auto level = [&](double y, double z) { return faceX(y, z) - near; };
            // obstacles: grid nodes under any part triangle that reaches the sheet
            std::vector<char> obs(size_t(nx) * ny, 0);
            for (auto& pc : pieces) for (auto& t : pc.mesh.t) {
                const D3 a = pc.mesh.v[t[0]], b = pc.mesh.v[t[1]], c = pc.mesh.v[t[2]];
                if (a.x > level(a.y, a.z) && b.x > level(b.y, b.z) && c.x > level(c.y, c.z)) continue;
                const double ty0 = std::min({a.y, b.y, c.y}) - h, ty1 = std::max({a.y, b.y, c.y}) + h, tz0 = std::min({a.z, b.z, c.z}) - h, tz1 = std::max({a.z, b.z, c.z}) + h;
                const int i0 = std::max(0, int((ty0 - y0) / h)), i1 = std::min(nx - 1, int((ty1 - y0) / h) + 1), j0 = std::max(0, int((tz0 - z0) / h)), j1 = std::min(ny - 1, int((tz1 - z0) / h) + 1);
                const D2 A{a.y, a.z}, B2{b.y, b.z}, C{c.y, c.z};
                const double ar = orient(A, B2, C);
                for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) {
                    const D2 p{y0 + i * h, z0 + j * h};
                    bool in;
                    if (std::fabs(ar) < 1e-14) in = ptSeg(p, A, B2) < h || ptSeg(p, B2, C) < h || ptSeg(p, C, A) < h;
                    else {
                        const double s0 = orient(A, B2, p) / ar, s1 = orient(B2, C, p) / ar, s2 = orient(C, A, p) / ar;
                        in = (s0 >= 0 && s1 >= 0 && s2 >= 0) || ptSeg(p, A, B2) < 0.75 * h || ptSeg(p, B2, C) < 0.75 * h || ptSeg(p, C, A) < 0.75 * h;
                    }
                    if (in) obs[size_t(j) * nx + i] = 1;
                }
            }
            // distance to the nearest obstacle (exact Euclidean distance transform, two passes of 1D parabolas)
            const double INF = 1e18;
            std::vector<double> d2(size_t(nx) * ny), col(std::max(nx, ny)), out(std::max(nx, ny));
            std::vector<int> vv(std::max(nx, ny)); std::vector<double> zz(std::max(nx, ny) + 1);
            auto dt1 = [&](int n) {
                int k = 0; vv[0] = 0; zz[0] = -INF; zz[1] = INF;
                for (int q = 1; q < n; ++q) {
                    double s;
                    for (;;) { const int p = vv[k]; s = ((col[q] + double(q) * q) - (col[p] + double(p) * p)) / (2.0 * q - 2.0 * p); if (s <= zz[k] && k > 0) --k; else break; }
                    if (s <= zz[k]) { vv[0] = q; zz[0] = -INF; zz[1] = INF; k = 0; continue; }
                    ++k; vv[k] = q; zz[k] = s; zz[k + 1] = INF;
                }
                k = 0;
                for (int q = 0; q < n; ++q) { while (zz[k + 1] < q) ++k; out[q] = double(q - vv[k]) * (q - vv[k]) + col[vv[k]]; }
            };
            for (int i = 0; i < nx; ++i) { for (int j = 0; j < ny; ++j) col[j] = obs[size_t(j) * nx + i] ? 0 : INF; dt1(ny); for (int j = 0; j < ny; ++j) d2[size_t(j) * nx + i] = out[j]; }
            for (int j = 0; j < ny; ++j) { for (int i = 0; i < nx; ++i) col[i] = d2[size_t(j) * nx + i]; dt1(nx); for (int i = 0; i < nx; ++i) d2[size_t(j) * nx + i] = out[i]; }
            // the same for the outline, all the way in: how far a place is from the lamp's wall shapes the sheet
            std::vector<double> e2(size_t(nx) * ny);
            // field: inside the outline and clear of the parts. The distance to the outline is exact within two grid steps of
            // it (segments raster their own neighbourhood); further in, any value over two steps gives the same contour.
            std::vector<double> dOut(size_t(nx) * ny, 1e9);
            std::vector<char> inO(size_t(nx) * ny, 0);
            for (size_t k = 0, n = outer.size(); k < n; ++k) {
                const D2 a = outer[k], b = outer[(k + 1) % n];
                const int i0 = std::max(0, int((std::min(a.a, b.a) - y0) / h) - 2), i1 = std::min(nx - 1, int((std::max(a.a, b.a) - y0) / h) + 3);
                const int j0 = std::max(0, int((std::min(a.b, b.b) - z0) / h) - 2), j1 = std::min(ny - 1, int((std::max(a.b, b.b) - z0) / h) + 3);
                for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) { double& d = dOut[size_t(j) * nx + i]; d = std::min(d, ptSeg(D2{y0 + i * h, z0 + j * h}, a, b)); }
            }
            {   // inside: one scanline per grid row
                std::vector<double> xs;
                for (int j = 0; j < ny; ++j) {
                    const double pz = z0 + j * h; xs.clear();
                    for (size_t k = 0, n = outer.size(); k < n; ++k) { const D2 a = outer[k], b = outer[(k + 1) % n]; if ((a.b > pz) != (b.b > pz)) xs.push_back((b.a - a.a) * (pz - a.b) / (b.b - a.b) + a.a); }
                    std::sort(xs.begin(), xs.end());
                    for (size_t q = 0; q + 1 < xs.size(); q += 2) {
                        const int i0 = std::max(0, int(std::ceil((xs[q] - y0) / h))), i1 = std::min(nx - 1, int(std::floor((xs[q + 1] - y0) / h)));
                        for (int i = i0; i <= i1; ++i) inO[size_t(j) * nx + i] = 1;
                    }
                }
            }
            for (int i = 0; i < nx; ++i) { for (int j = 0; j < ny; ++j) col[j] = inO[size_t(j) * nx + i] ? INF : 0; dt1(ny); for (int j = 0; j < ny; ++j) e2[size_t(j) * nx + i] = out[j]; }
            for (int j = 0; j < ny; ++j) { for (int i = 0; i < nx; ++i) col[i] = e2[size_t(j) * nx + i]; dt1(nx); for (int i = 0; i < nx; ++i) e2[size_t(j) * nx + i] = out[i]; }
            // The sheet is a moulding, not a plate: it falls from the lamp's wall into a well, stands up in a collar round
            // every part, and may be stepped like a louvre (spec.bezel). Real lamps get their depth from exactly this.
            auto grid = [&](const std::vector<double>& A, double y, double z) {
                const double fx = std::max(0.0, std::min(nx - 1.001, (y - y0) / h)), fy = std::max(0.0, std::min(ny - 1.001, (z - z0) / h));
                const int i = int(fx), j = int(fy); const double u = fx - i, v = fy - j;
                auto q = [&](int a, int b) { return std::sqrt(std::min(A[size_t(b) * nx + a], 1e8)) * h; };
                return (1 - u) * (1 - v) * q(i, j) + u * (1 - v) * q(i + 1, j) + u * v * q(i + 1, j + 1) + (1 - u) * v * q(i, j + 1);
            };
            auto soft = [](double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); };
            const int look = std::max(0, std::min(LBZ_COUNT - 1, spec.bezel));
            const double pitch = look == LBZ_INCE ? 0.0042 : look == LBZ_DIKEY ? 0.0085 : 0.0072, amp = look == LBZ_INCE ? 0.0016 : look == LBZ_DIKEY ? 0.0030 : 0.0034;
            const double run = std::min(0.020, 0.30 * std::min(y1 - y0, z1 - z0));
            auto plane = [&](double y, double z) {
                const double eo = std::max(0.0, grid(e2, y, z)), ep = std::max(0.0, grid(d2, y, z) - margin - h);
                double d = dEdge + (dB - dEdge) * soft(eo / run);
                const double free = soft((std::min(eo, ep) - 0.003) / 0.007);
                if (look != LBZ_DUZ) { const double t = (look == LBZ_DIKEY ? y - y0 : z1 - z) / pitch, f = t - std::floor(t); d -= amp * free * f; }      // each step runs out towards the lens and drops back
                d -= std::min(0.010, 0.6 * (d - dEdge)) * (1 - soft(ep / 0.0085));
                return faceX(y, z) - std::max(dEdge, d);
            };
            std::vector<double> F(size_t(nx) * ny);
            for (int j = 0; j < ny; ++j) for (int i = 0; i < nx; ++i) {
                const size_t q = size_t(j) * nx + i;
                const double dmin = std::min(dOut[q], 1e9), dObs = d2[q] >= INF * 0.5 ? 1e9 : std::sqrt(d2[q]) * h;
                F[q] = std::min(inO[q] ? dmin : -dmin, dObs - margin - h);
            }
            auto Fat = [&](double y, double z) {
                const double fx = std::max(0.0, std::min(nx - 1.001, (y - y0) / h)), fy = std::max(0.0, std::min(ny - 1.001, (z - z0) / h));
                const int i = int(fx), j = int(fy); const double u = fx - i, v = fy - j;
                return (1 - u) * (1 - v) * F[size_t(j) * nx + i] + u * (1 - v) * F[size_t(j) * nx + i + 1] + u * v * F[size_t(j + 1) * nx + i + 1] + (1 - u) * v * F[size_t(j + 1) * nx + i];
            };
            // marching squares: segments with the sheet on their left, joined into loops through the grid edges they cross
            auto eid = [&](int i, int j, int dir) { return (int64_t(j) * nx + i) * 2 + dir; };
            std::unordered_map<int64_t, D2> ept;
            auto cross = [&](int i, int j, int dir) {
                const int64_t k = eid(i, j, dir);
                auto it = ept.find(k); if (it != ept.end()) return k;
                const double fa = F[size_t(j) * nx + i], fb = dir == 0 ? F[size_t(j) * nx + i + 1] : F[size_t(j + 1) * nx + i];
                const double t = std::max(0.02, std::min(0.98, fa / (fa - fb)));
                ept[k] = dir == 0 ? D2{y0 + (i + t) * h, z0 + j * h} : D2{y0 + i * h, z0 + (j + t) * h};
                return k;
            };
            std::unordered_map<int64_t, int64_t> nextOf;
            for (int j = 0; j + 1 < ny; ++j) for (int i = 0; i + 1 < nx; ++i) {
                const double f0 = F[size_t(j) * nx + i], f1 = F[size_t(j) * nx + i + 1], f2 = F[size_t(j + 1) * nx + i + 1], f3 = F[size_t(j + 1) * nx + i];
                const int cs = (f0 > 0) | (f1 > 0) << 1 | (f2 > 0) << 2 | (f3 > 0) << 3;
                if (cs == 0 || cs == 15) continue;
                const int64_t E[4] = {eid(i, j, 0), eid(i + 1, j, 1), eid(i, j + 1, 0), eid(i, j, 1)};
                const int eDir[4][3] = {{i, j, 0}, {i + 1, j, 1}, {i, j + 1, 0}, {i, j, 1}};
                std::vector<std::array<int, 2>> segs;
                const bool cen = (f0 + f1 + f2 + f3) > 0;
                switch (cs) {
                case 1: case 14: segs = {{3, 0}}; break;
                case 2: case 13: segs = {{0, 1}}; break;
                case 3: case 12: segs = {{3, 1}}; break;
                case 4: case 11: segs = {{1, 2}}; break;
                case 6: case 9: segs = {{0, 2}}; break;
                case 7: case 8: segs = {{3, 2}}; break;
                case 5: segs = cen ? std::vector<std::array<int, 2>>{{0, 1}, {2, 3}} : std::vector<std::array<int, 2>>{{3, 0}, {1, 2}}; break;
                default: segs = cen ? std::vector<std::array<int, 2>>{{3, 0}, {1, 2}} : std::vector<std::array<int, 2>>{{0, 1}, {2, 3}}; break;
                }
                for (auto sg : segs) {
                    for (int e : sg) cross(eDir[e][0], eDir[e][1], eDir[e][2]);
                    D2 pa = ept[E[sg[0]]], pb = ept[E[sg[1]]];
                    // the corner nearest the segment decides its direction: a positive corner lies on its left
                    const D2 m = (pa + pb) * 0.5, cn[4] = {{y0 + i * h, z0 + j * h}, {y0 + (i + 1) * h, z0 + j * h}, {y0 + (i + 1) * h, z0 + (j + 1) * h}, {y0 + i * h, z0 + (j + 1) * h}};
                    const double fv[4] = {f0, f1, f2, f3};
                    int c = 0; for (int q = 1; q < 4; ++q) if (len(cn[q] - m) < len(cn[c] - m) - 1e-12) c = q;
                    const bool left = orient(pa, pb, cn[c]) > 0;
                    if (left != (fv[c] > 0)) std::swap(sg[0], sg[1]);
                    nextOf[E[sg[0]]] = E[sg[1]];
                }
            }
            std::vector<Loop> loops;
            std::unordered_map<int64_t, char> used;
            for (auto& kv : nextOf) {
                if (used.count(kv.first)) continue;
                Loop L; int64_t k = kv.first; int guard = 0;
                while (!used.count(k) && guard++ < 200000) {
                    used[k] = 1; L.push_back(ept[k]);
                    auto it = nextOf.find(k); if (it == nextOf.end()) break;
                    k = it->second;
                }
                if (k != kv.first || L.size() < 4) continue;      // open chains do not happen on a closed field; skip them if they do
                // the grid leaves steps of up to a grid cell: smooth them (each pass moves a point well under the 3 mm clearance)
                for (int it = 0; it < 3; ++it) { Loop q = L; for (size_t k = 0, n = L.size(); k < n; ++k) L[k] = q[k] * 0.5 + (q[(k + n - 1) % n] + q[(k + 1) % n]) * 0.25; }
                // straight runs need no points along them; corners and curves keep theirs (an error of 0.1 mm stays far inside
                // the 3 mm clearance and cannot reach a neighbouring loop, which is at least one grid step away)
                { Loop q = rdp(L, 0.0001); if (q.size() >= 3 && simpleLoop(q)) L = q; }
                if (L.size() >= 4 && std::fabs(area(L)) > 4e-6) loops.push_back(L);
                else if (L.size() >= 3 && area(L) < 0) loops.push_back(L);     // every opening stays, however small
            }
            if (loops.empty()) continue;
            // triangulate: all loops as constraints, plus an even lattice inside so the sheet follows the lens curve
            std::vector<gen::V2> pts; std::vector<std::array<int, 2>> E;
            for (auto& L : loops) { const int b = int(pts.size()); for (size_t k = 0; k < L.size(); ++k) { pts.push_back({L[k].a, L[k].b}); E.push_back({b + int(k), b + int((k + 1) % L.size())}); } }
            const size_t nb = pts.size(); const double hs = 0.0055;
            if (look == LBZ_DUZ) {
                int row = 0;
                for (double z = z0 + hs * 0.5; z < z1; z += 0.866 * hs, ++row)
                    for (double y = y0 + (row % 2 ? 0.5 * hs : 0.0); y < y1; y += hs) if (Fat(y, z) > 0.45 * hs) pts.push_back({y, z});
            } else {      // rows along the steps: one on each side of every edge, so it stays sharp
                const bool up = look == LBZ_DIKEY; const double L0 = up ? y0 : z0, L1 = up ? y1 : z1, A0 = up ? z0 : y0, A1 = up ? z1 : y1, eps = 0.00045;
                int row = 0;
                for (int k = 0; k * pitch < L1 - L0 + pitch; ++k) for (double f : {eps, 0.5 * pitch, pitch - eps}) {
                    const double c = up ? y0 + k * pitch + f : z1 - k * pitch - f; ++row;
                    if (look == LBZ_INCE && f > eps && f < pitch - eps) continue;
                    if (c <= L0 || c >= L1) continue;
                    for (double a = A0 + (row % 2 ? 0.5 * hs : 0.0); a < A1; a += hs) { const double y = up ? c : a, z = up ? a : c; if (Fat(y, z) > 0.0016) pts.push_back({y, z}); }
                }
            }
            const gen::CdtResult R = gen::cdt(pts, E, 1e-9);
            auto insideAll = [&](D2 p) { int c = 0; for (auto& L : loops) { bool in = false; for (size_t k = 0, n = L.size(); k < n; ++k) { const D2 a = L[k], b = L[(k + 1) % n]; if ((a.b > p.b) != (b.b > p.b) && p.a < (b.a - a.a) * (p.b - a.b) / (b.b - a.b) + a.a) in = !in; } c += in; } return c % 2 == 1; };
            Mesh S; std::vector<int> id(R.verts.size(), -1);
            auto vid = [&](int v) { if (id[size_t(v)] < 0) id[size_t(v)] = S.addV({plane(R.verts[size_t(v)].x, R.verts[size_t(v)].y), R.verts[size_t(v)].x, R.verts[size_t(v)].y}); return id[size_t(v)]; };
            // a triangle on a loop edge is inside exactly when it runs that edge the loop's way (the sheet is on each loop's
            // left); only triangles away from every loop need the point-in-loops test
            std::set<std::pair<int, int>> fwd;
            for (auto& e : E) fwd.insert({R.outOf[size_t(e[0])], R.outOf[size_t(e[1])]});
            for (auto& t : R.tris) {
                int side = 0;
                for (int k = 0; k < 3 && !side; ++k) { const int a = t[k], b = t[(k + 1) % 3]; if (fwd.count({a, b})) side = 1; else if (fwd.count({b, a})) side = -1; }
                const D2 c{(R.verts[size_t(t[0])].x + R.verts[size_t(t[1])].x + R.verts[size_t(t[2])].x) / 3, (R.verts[size_t(t[0])].y + R.verts[size_t(t[1])].y + R.verts[size_t(t[2])].y) / 3};
                if (side < 0 || (side == 0 && !insideAll(c))) continue;
                S.tri(vid(t[0]), vid(t[1]), vid(t[2]), M_BEZEL);      // counter-clockwise in (y, z): faces the lens
            }
            (void)nb;
            {   // its back, `wall` behind: the sheet is a closed solid
                const size_t nv = S.v.size(), nt = S.t.size();
                for (size_t i = 0; i < nv; ++i) S.v.push_back(S.v[i] + D3{-wall, 0, 0});
                for (size_t i = 0; i < nt; ++i) S.tri(int(nv) + S.t[i][0], int(nv) + S.t[i][2], int(nv) + S.t[i][1], M_HOUSING);
            }
            // reveals: each loop turned back by `wall`, satin round the openings, dark at the outer edge
            for (auto& L : loops) {
                const bool hole = area(L) < 0; const int b = int(S.v.size()); const size_t n = L.size();
                for (auto& p : L) S.addV({plane(p.a, p.b), p.a, p.b});
                for (auto& p : L) S.addV({plane(p.a, p.b) - wall, p.a, p.b});
                for (size_t k = 0; k < n; ++k) { const int a0 = b + int(k), a1 = b + int((k + 1) % n); S.quad(a0, a0 + int(n), a1 + int(n), a1, hole ? M_SHROUD : M_HOUSING); }
            }
            M.append(S);
        }
    }

    // a piece of painted body around the opening, for the studio view only
    void panel(Mesh& M, double gap = 0.0034) {
        double half = 0.07;
        for (size_t i = 0; i < pods.size(); ++i)
            for (size_t j = 0; j < pods.size(); ++j) if (i != j)
                for (size_t q = 0; q < pods[i].loop.size(); q += 2) half = std::min(half, -pods[j].clear(pods[i].loop[q].a, pods[i].loop[q].b) * 0.5 - 0.001);
        for (auto& pod : pods) {
            double d = half;
            std::vector<double> offs;
            while (d > gap + 0.006) {
                offs = {gap + 0.0006};
                for (double o : {0.008, 0.014, 0.022, 0.032, 0.045, 0.06, 0.075}) if (o < d - 0.003) offs.push_back(o);
                offs.push_back(d);
                bool ok = true;
                for (double o : offs) if (!simpleLoop(offsetLoop(pod.loop, o))) { ok = false; break; }
                if (ok) break;
                d *= 0.75; offs.clear();
            }
            if (offs.size() < 2) continue;
            std::vector<std::vector<D3>> rings;
            for (double o : offs) {
                Loop l = offsetLoop(pod.loop, o);
                std::vector<D3> r; for (auto& p : l) r.push_back({faceX(p.a, p.b), p.a, p.b});
                rings.push_back(r);
            }
            Mesh P;
            std::vector<int> mats(rings.size() - 1, M_PAINT);
            ringMesh(P, rings, mats, nullptr);
            fixOrientation(P, false);
            double sx = 0;
            for (auto& t : P.t) sx += cross3(P.v[t[1]] - P.v[t[0]], P.v[t[2]] - P.v[t[0]]).x;
            if (sx < 0) for (auto& t : P.t) std::swap(t[1], t[2]);
            M.append(P);
        }
    }

    // ---------------------------------------------------------- parts
    struct Part_ { std::vector<Box> boxes; std::function<void(std::vector<Piece>&)> build; bool ok = false; };

    // sixteen sectors in four rings, each one facet of the reflector
    static void facets(Mesh& M, D3 c, double R) {
        static const int step[4][8] = {{0, 1, 0, 1, 0, 1, 0, 1}, {1, 2, 0, 2, 1, 2, 0, 2}, {2, 1, 2, 0, 2, 1, 2, 1}, {1, 2, 1, 2, 2, 0, 2, 2}};
        for (size_t i = 0; i < M.t.size(); ++i) {
            double y = 0, z = 0; for (int k : M.t[i]) { y += M.v[size_t(k)].y / 3; z += M.v[size_t(k)].z / 3; }
            const double r = std::hypot(y - c.y, z - c.z) / R; if (r > 0.985) continue;      // the rim stays whole
            const int ring = std::min(3, int(4 * r)), sector = int(std::floor((std::atan2(y - c.y, z - c.z) / (2 * PI) + 1.0) * 16)) % 16;
            const int e = step[ring][(sector + 3 * ring) % 8];
            if (e) M.mat[i] = M_REFLECTOR_MID + e - 1;
        }
    }
    static std::vector<D2> shellProfile(const std::vector<D2>& front, double thick = 0.0015) {
        std::vector<D2> p = front;
        for (size_t i = front.size() - 1; i >= 1; --i) p.push_back({front[i].a - thick, front[i].b + (front[i].b > 0 ? thick : 0)});
        p.push_back({front[0].a - thick * 2.2, 0});
        return p;
    }
    static void emit(std::vector<Piece>& P, int fn, Mesh m) {
        int mt = funcMat(fn);
        if (mt < 0) return;
        for (auto& x : m.mat) x = mt;
        static const char* names[] = {"Lamp_DRL_L", "Lamp_Low_L", "Lamp_High_L", "", "Lamp_Turn_Front_L"};
        P.push_back({names[fn == LFN_DRL ? 0 : fn == LFN_KISA ? 1 : fn == LFN_UZUN ? 2 : 4], std::move(m)});
    }
    static Mesh withMat(Mesh m, int mat) { for (auto& x : m.mat) x = mat; return m; }

    Part_ projektor(double y, double z, double R, int fn, int stil) {
        Part_ P; double k = R / 0.034; bool halo = stil == 3;
        double rr = R + (halo ? 0.0085 : 0.0015);
        double cx = depthX(y, z, rr, 0.021 * k);
        if (!depthOk(y, z, rr, cx, 0.060 * k)) return P;
        P.boxes.push_back({y, z, 0, 0, rr, 0}); P.ok = true;
        P.build = [=](std::vector<Piece>& out) {
            D3 c{cx, y, z};
            double rl = 0.026 * k, rb = R;
            std::vector<D2> prof;
            for (int j = 0; j <= 12; ++j) prof.push_back({-0.055 * k + 0.050 * k * std::pow(j / 12.0, 0.55), j ? rb * std::sqrt(j / 12.0) : 0.0});
            out.push_back({"Headlamp_Reflectors_L", lathe(shellProfile(prof), c, 56, M_OPTIC)});
            std::vector<D2> sh;
            if (stil == 1) sh = {{-0.004 * k, rb + 0.0012}, {0.0138 * k, rl + 0.0022 * k}, {0.0136 * k, rl + 0.0010}, {-0.004 * k, rb - 0.0005}};
            else sh = {{-0.004 * k, rb + 0.0015}, {0.0, rb + 0.0015}, {0.004 * k, rl + 0.0045 * k}, {0.012 * k, rl + 0.0040 * k}, {0.014 * k, rl + 0.0022 * k},
                       {0.0138 * k, rl + 0.0010}, {0.008 * k, rl + 0.0010}, {0.001 * k, rb - 0.0005}, {-0.004 * k, rb - 0.0005}};
            out.push_back({"Headlamp_Shrouds_L", lathe(sh, c, 56, (stil == 2 || stil == 3) ? M_CHROME : M_SHROUD, true)});
            std::vector<D2> gl;
            for (int j = 0; j <= 12; ++j) {
                double r = j == 0 ? 0.0 : (rl - 0.0004) * std::sin(j / 12.0 * PI / 2);
                gl.push_back({0.0105 * k + 0.0105 * k * std::pow(std::max(0.0, 1 - (r / rl) * (r / rl)), 0.9), r});
            }
            gl.push_back({0.0095 * k, rl - 0.0004}); gl.push_back({0.0095 * k, 0.0});
            out.push_back({"Headlamp_ProjGlass_L", lathe(gl, c, 56, M_GLASS_PROJ)});
            // Recessed aperture in front of the reflector. Its dark annulus
            // remains visible through the convex optic even with the beam off.
            out.push_back({"Headlamp_Iris_L", lathe({
                {0.0060*k,0.0240*k},{0.0080*k,0.0240*k},{0.0086*k,0.0200*k},
                {0.0080*k,0.0170*k},{0.0060*k,0.0170*k}},c,48,M_BLACK,true)});
            emit(out, fn, lathe({{-0.040 * k, 0}, {-0.040 * k, 0.007 * k}, {-0.043 * k, 0.007 * k}, {-0.043 * k, 0}}, c, 32, 0));
            if (halo) {
                double rh = R + 0.006;
                std::vector<D3> ring;
                for (int j = 0; j < 72; ++j) ring.push_back({cx + 0.010 * k, y + rh * std::cos(2 * PI * j / 72), z + rh * std::sin(2 * PI * j / 72)});
                emit(out, LFN_DRL, sweep(ring, roundedRect(0.0044, 0.0044, 0.0022, 3), true, {1, 0, 0}, 0));
            }
        };
        return P;
    }
    Part_ canak(double y, double z, double R, int fn, int stil) {
        Part_ P; double D = 0.55 * R, F = R * R / (4 * D);
        double cx = depthX(y, z, R + 0.0015, 0.13 * R);
        if (!depthOk(y, z, R + 0.0015, cx, D + 0.004)) return P;
        P.boxes.push_back({y, z, 0, 0, R + 0.0015, 0}); P.ok = true;
        P.build = [=](std::vector<Piece>& out) {
            D3 c{cx, y, z};
            std::vector<D2> prof; for (int j = 0; j <= 16; ++j) prof.push_back({-D + D * (j / 16.0) * (j / 16.0), R * j / 16.0});
            Mesh bowl = lathe(shellProfile(prof), c, 64, M_REFLECTOR);
            facets(bowl, c, R);
            out.push_back({"Headlamp_Bowls_L", std::move(bowl)});
            double fx = -D + F, br = 0.14 * R;
            std::vector<D2> bulb;
            for (int j = 12; j >= 0; --j) bulb.push_back({fx - br * std::cos(PI * j / 12), (j == 0 || j == 12) ? 0.0 : br * std::sin(PI * j / 12)});
            emit(out, fn, lathe(bulb, c, 32, 0));
            double cr = (0.28 + 0.05 * stil) * R;
            out.push_back({"Headlamp_BulbCaps_L", lathe({{fx + 0.22 * R, 0}, {fx + 0.22 * R, cr - 0.002}, {fx + 0.20 * R, cr}, {fx + 0.16 * R, cr}, {fx + 0.16 * R, 0}}, c, 40, M_CHROME)});
        };
        return P;
    }
    static std::vector<D3> polyRing(double y, double z, double x, double w, int n, double ang, double inset = 0, double rnd = 0.18) {
        std::vector<D2> pts;
        if (n == 4) pts = roundedRect(w - 2 * inset, w - 2 * inset, (w - 2 * inset) * rnd, 3, ang);
        else {
            double R = (w / 2 - inset) / std::cos(PI / 6);
            for (int i = 0; i < 6; ++i) {
                double a0 = ang + PI / 6 + i * PI / 3;
                for (int s = -1; s <= 1; ++s) { double a = a0 + s * 0.12, f = s ? 0.93 : 1.0; pts.push_back({R * f * std::cos(a), R * f * std::sin(a)}); }
            }
        }
        std::vector<D3> out; for (auto& p : pts) out.push_back({x, y + p.a, z + p.b});
        return out;
    }
    static Mesh ringsClosed(const std::vector<std::vector<D3>>& rings, int mat) {
        Mesh M; std::vector<int> mats(rings.size() - 1, mat);
        ringMesh(M, rings, mats, nullptr);
        size_t nn = rings[0].size();
        for (int e = 0; e < 2; ++e) {
            size_t ri = e == 0 ? 0 : rings.size() - 1;
            D3 c{0, 0, 0}; for (auto& p : rings[ri]) c = c + p;
            int ci = M.addV(c * (1.0 / nn));
            for (size_t q = 0; q < nn; ++q) M.tri(int(ri * nn + q), int(ri * nn + (q + 1) % nn), ci, mat);
        }
        return M;
    }
    Part_ hucre(double y, double z, double R, int fn, int stil, double ang) {
        Part_ P; double w = 2 * R; int n = stil == 1 ? 6 : 4;
        Box box = n == 4 ? Box{y, z, w / 2, w / 2, 0, ang} : Box{y, z, 0, 0, w / 2 / std::cos(PI / 6) + 0.0005, 0};
        double x0 = depthX(y, z, R * 1.3, 0.0035);
        if (!depthOk(y, z, R * 1.3, x0, 0.021)) return P;
        P.boxes.push_back(box); P.ok = true;
        P.build = [=](std::vector<Piece>& out) {
            std::vector<std::vector<D3>> rings = {polyRing(y, z, x0 - 0.019, w * 0.45, n, ang), polyRing(y, z, x0 - 0.013, w * 0.75, n, ang),
                polyRing(y, z, x0 - 0.0075, w, n, ang), polyRing(y, z, x0 - 0.001, w, n, ang), polyRing(y, z, x0 - 0.001, w, n, ang, 0.0008),
                polyRing(y, z, x0 - 0.0075, w, n, ang, 0.0008), polyRing(y, z, x0 - 0.013, w * 0.75, n, ang, 0.0008), polyRing(y, z, x0 - 0.0182, w * 0.45, n, ang, 0.0008)};
            out.push_back({"Headlamp_Cells_L", ringsClosed(rings, M_CHROME)});
            out.push_back({"Headlamp_CellGlass_L", ringsClosed({polyRing(y, z, x0 - 0.0060, w, n, ang, 0.0015), polyRing(y, z, x0 + 0.0015, w, n, ang, 0.0015)}, M_GLASS_PROJ)});
            emit(out, fn, lathe({{-0.0150, 0}, {-0.0150, 0.36 * R}, {-0.0158, 0.36 * R}, {-0.0158, 0}}, {x0, y, z}, 24, 0));
        };
        return P;
    }
    Part_ matris(double y, double z, double r, int fn, int stil) {
        Part_ P; double q = r / 0.0075;
        double cx = depthX(y, z, r + 0.0008, 0.0005);
        if (!depthOk(y, z, r + 0.0008, cx, 0.0105 * q)) return P;
        P.boxes.push_back({y, z, 0, 0, r + 0.0008, 0}); P.ok = true;
        P.build = [=](std::vector<Piece>& out) {
            D3 c{cx, y, z};
            std::vector<D2> prof{{-0.009 * q, 0}};
            for (int f = 1; f <= 8; ++f) prof.push_back({-0.009 * q + 0.0085 * q * std::pow(f / 8.0, 0.6), r * std::sqrt(f / 8.0)});
            out.push_back({"Headlamp_Matrix_L", lathe(shellProfile(prof, 0.0008), c, 40, stil == 0 ? M_REFLECTOR : M_SHROUD)});
            emit(out, fn, lathe({{-0.0060 * q, 0}, {-0.0060 * q, 0.0018 * q}, {-0.0066 * q, 0.0018 * q}, {-0.0066 * q, 0}}, c, 24, 0));
        };
        return P;
    }
    Part_ ledNokta(double y, double z, double r, int fn, int stil) {
        Part_ P; double rp = 1.8 * r;
        double cx = depthX(y, z, rp, 0.0);
        if (!depthOk(y, z, rp, cx, 0.006)) return P;
        P.boxes.push_back({y, z, 0, 0, rp, 0}); P.ok = true;
        P.build = [=](std::vector<Piece>& out) {
            D3 c{cx, y, z};
            out.push_back({"Headlamp_LedPads_L", lathe({{-0.0030, 0}, {-0.0030, rp - 0.0004}, {-0.0026, rp}, {-0.0018, rp}, {-0.0018, 0}}, c, 24, stil == 0 ? M_BLACK : M_CHROME)});
            std::vector<D2> dome{{-0.0016, 0}};
            for (int j = 0; j <= 6; ++j) dome.push_back({-0.0016 + r * 0.7 * std::sin(PI / 2 * j / 6), j == 6 ? 0.0 : r * std::cos(PI / 2 * j / 6)});
            emit(out, fn, lathe(dome, c, 24, 0));
        };
        return P;
    }
    Part_ kristal(double y, double z, double r, int fn, int stil) {
        Part_ P; double rc = 1.3 * r;
        double cx = depthX(y, z, rc + 0.0006, 0.35 * r);
        if (!depthOk(y, z, rc, cx, 1.05 * r + 0.002)) return P;
        P.boxes.push_back({y, z, 0, 0, rc + 0.0006, 0}); P.ok = true;
        P.build = [=](std::vector<Piece>& out) {
            D3 c{cx, y, z};
            double xm = -0.95 * r + 0.75 * r * 0.5;
            out.push_back({"Headlamp_CrystalCups_L", lathe({{-0.95 * r, 0}, {xm, 0.65 * r}, {-0.2 * r, rc}, {-0.2 * r - 0.0006, rc + 0.0006},
                                                            {xm - 0.0006, 0.65 * r + 0.0004}, {-0.95 * r - 0.0008, 0}}, c, 32, stil == 0 ? M_CHROME : M_BLACK)});
            out.push_back({"Headlamp_Crystals_L", lathe({{-0.70 * r, 0}, {-0.10 * r, r}, {0.0, r}, {0.35 * r, 0.55 * r}, {0.35 * r, 0}}, c, 8, M_GLASS_CRYSTAL)});
            emit(out, fn, lathe({{-0.80 * r, 0}, {-0.80 * r, 0.12 * r}, {-0.76 * r, 0.12 * r}, {-0.76 * r, 0}}, c, 12, 0));
        };
        return P;
    }
    Part_ cip(double y, double z, double w, int fn, int stil, double ang) {
        Part_ P; double h = std::max(0.0035, std::min(0.006, 0.45 * w));
        double pw = w + (stil == 1 ? 0.0012 : 0.003), ph = h + 0.005;
        double x = depthX(y, z, std::max(pw, ph) / 2 + 0.001, 0.0) - 0.002;
        if (!depthOk(y, z, std::max(pw, ph) / 2, x, 0.006)) return P;
        P.boxes.push_back({y, z, pw / 2, ph / 2, 0, ang}); P.ok = true;
        D3 nn = normal(y, z);
        P.build = [=](std::vector<Piece>& out) {
            D3 c{x, y, z};
            // a short tube along the surface normal; its frame has N = -Y, B = +Z
            std::vector<D2> sec; for (auto& p : roundedRect(w, h, 0.0012, 2, ang)) sec.push_back({-p.a, p.b});
            emit(out, fn, sweep({c - nn * 0.0015, c}, sec, false, {0, 0, 1}, 0));
            std::vector<D2> pl; for (auto& p : roundedRect(pw, ph, 0.001, 2, ang)) pl.push_back({-p.a, p.b});
            out.push_back({"Headlamp_ChipPlates_L", sweep({c - nn * 0.0045, c - nn * 0.0030}, pl, false, {0, 0, 1}, M_BLACK)});
        };
        return P;
    }
    Part_ bicak(double y, double z, double Lb, int fn, int stil, double ang) {
        Part_ P; double wb = (stil % 3 == 0) ? 0.0045 : (stil % 3 == 1) ? 0.0030 : 0.0070;
        double cs = std::cos(ang), sn = std::sin(ang), rad = (wb + 0.004) / 2;
        D2 ends[3] = {{y - cs * Lb / 2, z - sn * Lb / 2}, {y + cs * Lb / 2, z + sn * Lb / 2}, {y, z}};
        for (auto& e : ends) if (!depthOk(e.a, e.b, rad, depthX(e.a, e.b, rad, 0), 0.010)) return P;
        P.boxes.push_back({y, z, Lb / 2, 0, rad, ang}); P.ok = true;
        P.build = [=](std::vector<Piece>& out) {
            std::vector<D3> path, back;
            for (int j = 0; j <= 16; ++j) { double t = j / 16.0 - 0.5; double py = y + cs * Lb * t, pz = z + sn * Lb * t; path.push_back({faceX(py, pz) - 0.012, py, pz}); }
            for (auto& p : path) back.push_back(p + D3{-0.004, 0, 0});
            emit(out, fn, sweep(path, roundedRect(wb, 0.003, wb * 0.45, 3), false, {1, 0, 0}, 0));
            out.push_back({"Headlamp_BladePlates_L", sweep(back, roundedRect(wb + 0.004, 0.0015, 0.0012, 2), false, {1, 0, 0}, M_BLACK)});
        };
        return P;
    }
    Part_ kanat(double y, double z, double d, int stil, double ang, double Lf) {
        Part_ P; double cs = std::cos(ang), sn = std::sin(ang);
        P.boxes.push_back({y, z, Lf / 2, 0, 0.002, ang}); P.ok = true;
        P.build = [=](std::vector<Piece>& out) {
            std::vector<D3> path;
            for (int j = 0; j <= 12; ++j) { double t = j / 12.0 - 0.5; double py = y + cs * Lf * t, pz = z + sn * Lf * t; path.push_back({depthX(py, pz, 0.004, 0) - 0.004, py, pz}); }
            int mat = stil % 3 == 0 ? M_SHROUD : stil % 3 == 1 ? M_CHROME : M_BLACK;
            out.push_back({"Headlamp_Fins_L", sweep(path, roundedRect(0.0015, d, 0.0006, 2), false, {1, 0, 0}, mat)});
        };
        return P;
    }
    Part_ halka(double y, double z, double R, int fn, int stil) {
        Part_ P; double tube = 0.0022, rr = R + tube + 0.0005;
        double cx = depthX(y, z, rr, 0.0);
        if (!depthOk(y, z, rr, cx, 0.014)) return P;
        P.boxes.push_back({y, z, 0, 0, rr, 0}); P.ok = true;
        P.build = [=](std::vector<Piece>& out) {
            std::vector<double> rs{R}; if (stil == 1 && R > 0.016) rs.push_back(R * 0.72);
            for (size_t k = 0; k < rs.size(); ++k) {
                std::vector<D3> ring;
                for (int j = 0; j < 72; ++j) ring.push_back({cx - 0.004 - 0.002 * k, y + rs[k] * std::cos(2 * PI * j / 72), z + rs[k] * std::sin(2 * PI * j / 72)});
                emit(out, fn, sweep(ring, roundedRect(2 * tube, 2 * tube, tube * 0.99, 3), true, {1, 0, 0}, 0));
            }
            double rin = std::min(0.009, 0.35 * R);
            bool cup = rin > 0.004 && (stil == 0 || R <= 0.016);
            D3 c{cx, y, z};
            if (cup) {
                double q = rin / 0.0075;
                out.push_back({"Headlamp_RingPlates_L", lathe({{-0.012, rin + 0.0012}, {-0.012, R + 0.0015}, {-0.0105, R + 0.0015}, {-0.0105, rin + 0.0012}}, c, 48, M_BLACK, true)});
                std::vector<D2> prof{{-0.009 * q, 0}};
                for (int f = 1; f <= 8; ++f) prof.push_back({-0.009 * q + 0.0085 * q * std::pow(f / 8.0, 0.6), rin * std::sqrt(f / 8.0)});
                out.push_back({"Headlamp_Matrix_L", lathe(shellProfile(prof, 0.0008), c, 40, M_REFLECTOR)});
                emit(out, LFN_UZUN, lathe({{-0.0060 * q, 0}, {-0.0060 * q, 0.0018 * q}, {-0.0066 * q, 0.0018 * q}, {-0.0066 * q, 0}}, c, 24, 0));
            } else {
                out.push_back({"Headlamp_RingPlates_L", lathe({{-0.012, 0}, {-0.012, R + 0.0015}, {-0.0105, R + 0.0015}, {-0.0105, 0}}, c, 48, M_BLACK)});
            }
        };
        return P;
    }

    bool fits(const std::vector<Box>& bs) const {
        for (auto& b : bs) {
            const Pod& pod = pods[podAt(b.y, b.z)];
            D2 C[4]; b.corners(C);
            double m = pod.clear(b.y, b.z);
            for (int i = 0; i < 4; ++i) { m = std::min(m, pod.clear(C[i].a, C[i].b)); D2 mid = (C[i] + C[(i + 1) % 4]) * 0.5; m = std::min(m, pod.clear(mid.a, mid.b)); }
            if (m - b.r < WALL) return false;
            for (auto& o : boxes) if (boxDist(b, o) < GAP) return false;
        }
        return true;
    }

    struct Pos { double y, z, ang; };
    std::vector<Pos> positions(const LampGroup& g) const {
        const Pod& pod = pods[std::max(0, g.pod) % pods.size()];
        int n = std::max(1, g.count), rows = std::max(1, g.rows);
        std::vector<Pos> out;
        if (g.layout == LL_KENAR) {
            double inset = std::max(double(g.inset), WALL + 0.004);
            Loop path = resample(offsetLoop(pod.loop, -inset), 0.002, true);
            size_t st = 0; for (size_t i = 1; i < path.size(); ++i) if (path[i].a < path[st].a || (path[i].a == path[st].a && path[i].b < path[st].b)) st = i;
            std::rotate(path.begin(), path.begin() + st, path.end());
            Loop closed = path; closed.push_back(path[0]);
            double Lt = polyLen(closed);
            double span = std::fmod(double(g.end) - g.start + 2.0, 1.0); if (span < 1e-6) span = 1.0;
            for (int i = 0; i < n; ++i) {
                double t = std::fmod(g.start + span * (n > 1 ? (i + 0.5) / n : 0.5) + 2.0, 1.0);
                D2 p, T; atLength(closed, t * Lt, p, T);
                out.push_back({p.a, p.b, std::atan2(T.b, T.a) + g.angle * PI / 180});
            }
            return out;
        }
        const Loop& S = pod.spine; double Ls = polyLen(S);
        bool spread = (g.type == LP_CIP || g.type == LP_LED_NOKTA || g.type == LP_KRISTAL || g.type == LP_MATRIS) && n > 1;
        for (int i = 0; i < n; ++i) {
            double t;
            if (g.layout == LL_TEK || n == 1) t = g.layout == LL_TEK ? g.start : 0.5 * (g.start + g.end);
            else t = spread ? g.start + (g.end - g.start) * i / (n - 1) : g.start + (g.end - g.start) * (i + 0.5) / n;
            D2 p, T; atLength(S, std::max(0.0, std::min(1.0, t)) * Ls, p, T);
            D2 N = leftOf(T);
            double half = std::max(0.0, pod.clear(p.a, p.b) - WALL);
            for (int j = 0; j < rows; ++j) {
                double step = (g.type == LP_BICAK || g.type == LP_CIP) ? 0.010 : 2.2 * g.size + 0.004;
                double off = g.offset * half + (j - (rows - 1) / 2.0) * step;
                out.push_back({p.a + N.a * off, p.b + N.b * off, std::atan2(T.b, T.a) + g.angle * PI / 180});
            }
        }
        return out;
    }

    void placeStrip(const LampGroup& g, int gi) {
        const Pod& pod = pods[std::max(0, g.pod) % pods.size()];
        double h = g.size;
        Loop pts; std::vector<char> ok; bool closed = false;
        if (g.layout == LL_KENAR) {
            double inset = std::max(double(g.inset), WALL + h / 2 + 0.0008);
            Loop loop = offsetLoop(pod.loop, -inset);
            for (int it = 0; it < 4; ++it) { Loop q = loop; size_t m = loop.size(); for (size_t i = 0; i < m; ++i) q[i] = (loop[(i + m - 1) % m] + loop[i] * 2.0 + loop[(i + 1) % m]) * 0.25; loop = q; }
            Loop path = resample(loop, 0.003, true);
            size_t st = 0; for (size_t i = 1; i < path.size(); ++i) if (path[i].a < path[st].a || (path[i].a == path[st].a && path[i].b < path[st].b)) st = i;
            std::rotate(path.begin(), path.begin() + st, path.end());
            size_t n = path.size();
            double span = std::fmod(double(g.end) - g.start + 2.0, 1.0);
            closed = span < 1e-6 || span > 0.995;
            if (closed) pts = path;
            else { size_t i0 = size_t(std::fmod(g.start + 2.0, 1.0) * n); size_t cnt = std::max<size_t>(2, size_t(span * n)); for (size_t k = 0; k < cnt; ++k) pts.push_back(path[(i0 + k) % n]); }
            for (auto& p : pts) { double c = pod.clear(p.a, p.b); ok.push_back(c >= WALL + h / 2 - 0.0002 && c >= inset - 0.0015); }
        } else {
            const Loop& S = pod.spine; double Ls = polyLen(S);
            double a = std::min(g.start, g.end), b = std::max(g.start, g.end);
            int cnt = std::max(3, int((b - a) * Ls / 0.003));
            for (int k = 0; k <= cnt; ++k) {
                D2 p, T; atLength(S, (a + (b - a) * k / cnt) * Ls, p, T);
                double half = std::max(0.0, pod.clear(p.a, p.b) - WALL - h / 2);
                double off = g.offset * half;
                pts.push_back({p.a - T.b * off, p.b + T.a * off});
            }
            for (auto& p : pts) ok.push_back(pod.clear(p.a, p.b) >= WALL + h / 2 - 0.0002);
        }
        for (size_t i = 0; i < pts.size(); ++i) {
            if (!ok[i]) continue;
            Box pr{pts[i].a, pts[i].b, 0, 0, h / 2 + 0.0003, 0};
            for (auto& b : boxes) if (boxDist(pr, b) < GAP) { ok[i] = 0; break; }
        }
        std::vector<Loop> runs; Loop cur;
        for (size_t i = 0; i < pts.size(); ++i) { if (ok[i]) cur.push_back(pts[i]); else if (!cur.empty()) { runs.push_back(cur); cur.clear(); } }
        if (!cur.empty()) runs.push_back(cur);
        bool allOk = std::all_of(ok.begin(), ok.end(), [](char c) { return c != 0; });
        std::vector<bool> runClosed(runs.size(), false);
        if (closed && allOk) { runs = {pts}; runClosed = {true}; }
        else if (closed && runs.size() > 1 && ok.front() && ok.back()) {
            Loop j = runs.back(); j.insert(j.end(), runs[0].begin(), runs[0].end());
            std::vector<Loop> r2{j}; for (size_t i = 1; i + 1 < runs.size(); ++i) r2.push_back(runs[i]);
            runs = r2; runClosed.assign(runs.size(), false);
        }
        if (g.style == 1) {   // dashed
            std::vector<Loop> d;
            for (auto& r : runs) for (size_t k = 0; k < r.size(); k += 14) { Loop s(r.begin() + k, r.begin() + std::min(r.size(), k + 10)); if (s.size() >= 4) d.push_back(s); }
            runs = d; runClosed.assign(runs.size(), false);
        }
        int mat = funcMat(g.func);
        for (size_t ri = 0; ri < runs.size(); ++ri) {
            Loop rp = runs[ri];
            bool isC = runClosed[ri];
            if (!isC && rp.size() > 2) { rp.erase(rp.begin()); rp.pop_back(); }
            if (rp.size() < 4 || polyLen(rp) < 0.012) continue;
            std::vector<D3> path; for (auto& p : rp) path.push_back({faceX(p.a, p.b) - 0.012, p.a, p.b});
            Mesh m = sweep(path, roundedRect(h, 0.004, 0.0015, 3), isC, {1, 0, 0}, mat < 0 ? M_SHROUD : mat);
            if (mat >= 0) emit(pieces, g.func, m); else pieces.push_back({"Headlamp_Guides_L", m});
            for (size_t i = 0; i + 1 < rp.size(); ++i) {
                D2 a = rp[i], b = rp[i + 1];
                boxes.push_back({(a.a + b.a) / 2, (a.b + b.b) / 2, len(b - a) / 2, 0, h / 2 + 0.0003, std::atan2(b.b - a.b, b.a - a.a)});
            }
            placed.push_back({LP_SERIT, g.func, gi, float(rp[rp.size() / 2].a), float(rp[rp.size() / 2].b), 0, float(h)});
        }
    }

    void placeGroups(const std::vector<LampGroup>& groups) {
        for (size_t gi = 0; gi < groups.size(); ++gi) {
            const LampGroup& g = groups[gi];
            if (g.type == LP_SERIT) { placeStrip(g, int(gi)); continue; }
            auto pos = positions(g);
            for (size_t idx = 0; idx < pos.size(); ++idx) {
                int fn = g.func;
                if (fn == LFN_KISA_UZUN) fn = (idx % 2 == 0) ? LFN_KISA : LFN_UZUN;
                Part_ part; double size = g.size;
                for (double sc : {1.0, 0.85, 0.7, 0.55}) {
                    size = g.size * sc;
                    double y = pos[idx].y, z = pos[idx].z, a = pos[idx].ang;
                    switch (g.type) {
                    case LP_PROJEKTOR: part = projektor(y, z, size, fn, g.style); break;
                    case LP_CANAK: part = canak(y, z, size, fn, g.style); break;
                    case LP_HUCRE: part = hucre(y, z, size, fn, g.style, a); break;
                    case LP_MATRIS: part = matris(y, z, size, fn, g.style); break;
                    case LP_LED_NOKTA: part = ledNokta(y, z, size, fn, g.style); break;
                    case LP_KRISTAL: part = kristal(y, z, size, fn, g.style); break;
                    case LP_CIP: part = cip(y, z, size, fn, g.style, a); break;
                    case LP_BICAK: part = bicak(y, z, size, fn, g.style, a); break;
                    case LP_KANAT: {
                        double cl; podAt(y, z, &cl);
                        double Lf = 2 * (cl - WALL - 0.003);
                        if (Lf < 0.012) { part = Part_(); break; }
                        part = kanat(y, z, size, g.style, a, Lf * sc);
                        break;
                    }
                    case LP_HALKA: part = halka(y, z, size, fn, g.style); break;
                    default: break;
                    }
                    if (part.ok && fits(part.boxes)) break;
                    part = Part_();
                }
                if (!part.ok) { ++skipped; continue; }
                for (auto& b : part.boxes) boxes.push_back(b);
                part.build(pieces);
                placed.push_back({g.type, fn, int(gi), float(pos[idx].y), float(pos[idx].z), float(pos[idx].ang * 180 / PI), float(size)});
            }
        }
    }
    bool hasMain() const { for (auto& p : placed) if (p.func == LFN_KISA) return true; return false; }
};

// vertex normals that keep edges sharper than `deg`; output in the vehgen frame
vg::Part toPart(const std::string& name, const Mesh& m, double deg) {
    vg::Part P; P.name = name; P.kind = PK_STATIC;
    size_t nt = m.t.size();
    std::vector<D3> fn(nt);
    for (size_t i = 0; i < nt; ++i) fn[i] = cross3(m.v[m.t[i][1]] - m.v[m.t[i][0]], m.v[m.t[i][2]] - m.v[m.t[i][0]]);
    std::vector<std::vector<int>> vf(m.v.size());
    for (size_t i = 0; i < nt; ++i) for (int k = 0; k < 3; ++k) vf[m.t[i][k]].push_back(int(i));
    double ct = std::cos(deg * PI / 180);
    // sort triangles by material so submeshes are contiguous
    std::vector<int> order(nt); for (size_t i = 0; i < nt; ++i) order[i] = int(i);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return m.mat[a] < m.mat[b]; });
    std::unordered_map<std::string, uint32_t> dedupe;
    int curMat = -1;
    for (int ti : order) {
        if (m.mat[ti] != curMat) { curMat = m.mat[ti]; P.submeshes.push_back({curMat, uint32_t(P.indices.size()), 0}); }
        D3 fni = nrm3(fn[ti]);
        for (int k = 0; k < 3; ++k) {
            int vi = m.t[ti][k];
            D3 s{0, 0, 0};
            for (int f : vf[vi]) { D3 o = nrm3(fn[f]); if (dot3(o, fni) >= ct) s = s + fn[f]; }
            D3 n = nrm3(s); if (len3(n) < 0.5) n = fni;
            char key[96];
            std::snprintf(key, sizeof(key), "%d|%d|%d|%d", vi, int(std::lround(n.x * 1000)), int(std::lround(n.y * 1000)), int(std::lround(n.z * 1000)));
            auto it = dedupe.find(key);
            uint32_t id;
            if (it == dedupe.end()) {
                Vertex V{};
                const D3& p = m.v[vi];
                V.pos[0] = float(p.y); V.pos[1] = float(p.z); V.pos[2] = float(p.x);
                V.nrm[0] = float(n.y); V.nrm[1] = float(n.z); V.nrm[2] = float(n.x);
                V.uv[0] = 0; V.uv[1] = float(RG_HEADLAMPS);
                id = uint32_t(P.verts.size()); P.verts.push_back(V); dedupe[key] = id;
            } else id = it->second;
            P.indices.push_back(id);
        }
        P.submeshes.back().indexCount += 3;
    }
    return P;
}
}  // namespace

bool buildLamp(const LampSpec& s, LampBuild& out, std::string* err, bool shellOnly, bool withPanel, bool carSignals) {
    out = LampBuild();
    Builder B(s);
    if (!B.init(err)) return false;
    Mesh lens, housing, bay;
    double frit = std::max(0.0025, std::min(0.0065, double(s.frit)));
    std::vector<std::array<float, 3>> cut;
    for (auto& pod : B.pods) {
        B.housing(pod, housing);
        cut.clear();
        B.bay(pod, bay, cut);
        out.cutLines.push_back(cut);
        std::vector<P2> wide;
        for (auto& q : offsetLoop(pod.loop, 0.0125)) wide.push_back({float(q.a), float(q.b)});
        out.cutInner.push_back(wide);
    }
    out.faceY0 = float(B.Y0); out.faceY1 = float(B.Y1); out.faceSweep = float(B.sw); out.faceCurv = float(B.vc);
    if (!shellOnly) {
        B.placeGroups(s.groups);
        if (!B.hasMain()) {
            // nothing gave a low beam: start again with a row of small cells placed first
            int podI = 0; double best = -1;
            for (size_t i = 0; i < B.pods.size(); ++i) for (auto& q : B.pods[i].spine) { double c = B.pods[i].clear(q.a, q.b); if (c > best) { best = c; podI = int(i); } }
            struct FB { int t; float size; int n; } fbs[] = {{LP_HUCRE, 0.010f, 3}, {LP_HUCRE, 0.0075f, 3}, {LP_MATRIS, 0.006f, 3}, {LP_LED_NOKTA, 0.003f, 4}};
            for (auto& fb : fbs) {
                B.boxes.clear(); B.pieces.clear(); B.placed.clear(); B.skipped = 0;
                LampGroup g = lampDefaultGroup(fb.t); g.func = LFN_KISA; g.count = fb.n; g.start = 0.25f; g.end = 0.75f; g.size = fb.size; g.pod = podI;
                std::vector<LampGroup> gs{g}; gs.insert(gs.end(), s.groups.begin(), s.groups.end());
                B.placeGroups(gs);
                if (B.hasMain()) break;
            }
            out.fallbackMain = true;
        }
    }
    const bool needTurn = carSignals && !shellOnly && std::none_of(B.pieces.begin(), B.pieces.end(),
        [](const Piece& p) { return p.obj == "Lamp_Turn_Front_L" && !p.mesh.t.empty(); });
    for (auto& pod : B.pods) B.lens(pod, lens, frit, needTurn);
    fixOrientation(lens, true);
    if (!shellOnly && !B.pieces.empty()) B.mask(housing);
    out.mesh.materials = lampMaterials(s);
    out.mesh.parts.push_back(toPart("Headlamp_Lens_L", lens, 60));
    out.mesh.parts.push_back(toPart("Headlamp_Housing_L", housing, 40));
    std::map<std::string, Mesh> merged;
    for (auto& p : B.pieces) merged[p.obj].append(p.mesh);
    for (auto& kv : merged) {
        fixOrientation(kv.second, true);
        out.mesh.parts.push_back(toPart(kv.first, kv.second, kv.first.find("Crystal") != std::string::npos ? 20 : 45));
    }
    out.mesh.parts.push_back(toPart("Bay_Headlamp_L", bay, 40));
    if (withPanel) { Mesh pm; B.panel(pm); if (!pm.t.empty()) out.mesh.parts.push_back(toPart("Preview_Panel", pm, 40)); }
    // bounds, wheels unused
    for (int i = 0; i < 3; ++i) { out.mesh.bmin[i] = 1e9f; out.mesh.bmax[i] = -1e9f; }
    for (auto& p : out.mesh.parts)
        for (auto& v : p.verts) for (int i = 0; i < 3; ++i) { out.mesh.bmin[i] = std::min(out.mesh.bmin[i], v.pos[i]); out.mesh.bmax[i] = std::max(out.mesh.bmax[i], v.pos[i]); }
    for (int k = 0; k < 4; ++k) { out.mesh.wheels[k] = WheelInstance{{0, 0, 0}, false, false}; }
    for (auto& pod : B.pods) {
        LampOutline o;
        for (auto& q : pod.loop) o.loop.push_back({float(q.a), float(q.b)});
        for (auto& q : pod.spine) o.spine.push_back({float(q.a), float(q.b)});
        out.outlines.push_back(o);
    }
    out.placed = B.placed;
    for (auto& b : B.boxes) out.footprints.push_back({float(b.y), float(b.z), float(b.hx), float(b.hy), float(b.r), float(b.ang)});
    out.skipped = B.skipped;
    out.size[0] = float(B.Y1 - B.Y0); out.size[1] = float(2 * B.Zmax); out.size[2] = float(B.depth + 0.5 * B.sw + 0.01);
    return true;
}

// ================================================================== recipes
void lampDefaultShape(LampSpec& s, int family) {
    s.family = std::max(0, std::min(LF_COUNT - 1, family));
    int n; const int* ps = lampFamilyParams(s.family, &n);
    for (int i = 0; i < n; ++i) { float lo, hi; lampRandomRange(s.family, ps[i], &lo, &hi); s.shape[ps[i]] = 0.5f * (lo + hi); }
    s.shape[LS_KENAR_SAYISI] = 6; s.shape[LS_YUMUSAKLIK] = 0.012f;
    if (s.family == LF_SERBEST && s.points.empty())
        s.points = {{{-0.30f, -0.05f}, {0.25f, -0.04f}, {0.32f, 0.02f}, {0.30f, 0.07f}, {-0.28f, 0.08f}, {-0.34f, 0.02f}}};
}

LampGroup lampDefaultGroup(int type) {
    LampGroup g; g.type = type;
    float lo, hi; lampSizeRange(type, &lo, &hi); g.size = 0.5f * (lo + hi);
    switch (type) {
    case LP_PROJEKTOR: case LP_CANAK: case LP_HUCRE: g.func = LFN_KISA; g.count = type == LP_HUCRE ? 5 : 2; break;
    case LP_MATRIS: g.func = LFN_UZUN; g.count = 4; break;
    case LP_CIP: g.func = LFN_SINYAL; g.count = 6; break;
    case LP_KANAT: g.func = LFN_YOK; g.count = 4; g.angle = 90; break;
    case LP_SERIT: g.func = LFN_DRL; g.count = 1; g.layout = LL_KENAR; g.start = 0; g.end = 0.5f; g.size = 0.005f; break;
    case LP_HALKA: g.func = LFN_DRL; g.count = 1; break;
    default: g.func = LFN_DRL; g.count = 6; break;
    }
    return g;
}

namespace {
struct Rng {
    std::mt19937 g;
    explicit Rng(uint32_t s) : g(s * 2654435761u + 12345u) {}
    float uni(float a, float b) { return std::uniform_real_distribution<float>(a, b)(g); }
    int i(int a, int b) { return std::uniform_int_distribution<int>(a, b)(g); }
    template <class T> T pick(std::initializer_list<T> l) { int k = i(0, int(l.size()) - 1); return *(l.begin() + k); }
    bool chance(float p) { return uni(0, 1) < p; }
};
LampGroup grp(int type, int func, int layout, int count, float start, float end, float size, float offset = 0, float angle = 0,
              float inset = 0.013f, int pod = 0, int style = 0, int rows = 1) {
    LampGroup g; g.type = type; g.func = func; g.layout = layout; g.count = count; g.start = start; g.end = end; g.size = size;
    g.offset = offset; g.angle = angle; g.inset = inset; g.pod = pod; g.style = style; g.rows = rows;
    return g;
}
std::vector<LampGroup> randomGroups(Rng& r, const std::vector<Pod>& pods, int fam) {
    std::vector<LampGroup> G;
    bool two = pods.size() > 1;
    int mainPod = (two && fam == LF_IKI_KAT) ? 1 : 0, sigPod = 0;
    double halfw = 0, halfMain = 0;
    for (auto& q : pods[0].spine) halfw = std::max(halfw, pods[0].clear(q.a, q.b));
    for (auto& q : pods[mainPod].spine) halfMain = std::max(halfMain, pods[mainPod].clear(q.a, q.b));
    int sig = r.i(0, 6);   // 0,1 edge strip, 2 centre strip, 3 blades, 4 crystals, 5 dots, 6 halo projectors
    if ((fam == LF_YUVARLAK || fam == LF_IKIZ_YUVARLAK) && sig == 2) sig = 0;
    if ((sig <= 1 || sig == 4 || sig == 5) && halfw < 0.034) sig = r.pick({2, 3});
    float a0 = r.uni(0, 0.3f);
    // low beam first (it needs the most room)
    int mt = r.pick({LP_PROJEKTOR, LP_PROJEKTOR, LP_CANAK, LP_HUCRE, LP_HUCRE});
    float z0 = two ? 0.08f : 0.06f, z1 = two ? 0.92f : 0.55f;
    auto fitR = [&](float lo, float hi, float frac) { return std::max(lo, std::min(hi, float(halfMain - WALL) * frac)); };
    if (fam == LF_IKIZ_YUVARLAK) {
        G.push_back(grp(r.pick({LP_PROJEKTOR, LP_CANAK}), LFN_KISA, LL_SIRA, 1, 0.5f, 0.5f, fitR(0.020f, 0.07f, r.uni(0.6f, 0.85f)), 0, 0, 0.013f, 0, sig == 6 ? 3 : r.i(0, 2)));
        G.push_back(grp(LP_PROJEKTOR, LFN_UZUN, LL_SIRA, 1, 0.5f, 0.5f, fitR(0.020f, 0.05f, r.uni(0.55f, 0.8f)), 0, 0, 0.013f, 1, r.i(0, 2)));
    } else if (mt == LP_PROJEKTOR) {
        int n = r.i(1, 3);
        G.push_back(grp(LP_PROJEKTOR, n > 1 && r.chance(0.6f) ? LFN_KISA_UZUN : LFN_KISA, LL_SIRA, n, z0, z1, fitR(0.020f, 0.052f, r.uni(0.55f, 0.85f)), 0, 0, 0.013f, mainPod, sig == 6 ? 3 : r.i(0, 2)));
    } else if (mt == LP_CANAK) {
        G.push_back(grp(LP_CANAK, LFN_KISA, LL_SIRA, r.i(1, 3), z0, z1, fitR(0.020f, 0.080f, r.uni(0.6f, 0.9f)), 0, 0, 0.013f, mainPod, r.i(0, 2)));
    } else {
        G.push_back(grp(LP_HUCRE, LFN_KISA, LL_SIRA, r.i(3, 8), z0, z1, fitR(0.007f, 0.020f, r.uni(0.3f, 0.5f)), 0, 0, 0.013f, mainPod, r.pick({0, 0, 1}),
                        fam == LF_DIKEY ? 1 : r.pick({1, 1, 2})));
    }
    // signature (daytime light)
    if (sig <= 1) {
        bool full = r.chance(0.5f); float span = r.uni(0.35f, 0.7f);
        G.push_back(grp(LP_SERIT, LFN_DRL, LL_KENAR, 1, a0, full ? a0 : std::fmod(a0 + span, 1.0f), r.uni(0.0045f, 0.009f), 0, 0, r.uni(0.0135f, 0.019f), sigPod, r.pick({0, 0, 0, 1})));
    } else if (sig == 2) {
        float k = two ? 0.0f : (halfw >= 0.034 ? r.pick({-0.75f, 0.75f, 0.0f}) : r.pick({-0.85f, 0.85f}));
        G.push_back(grp(LP_SERIT, LFN_DRL, LL_SIRA, 1, 0.04f, 0.96f, r.uni(0.0045f, 0.009f), k, 0, 0.013f, sigPod, r.pick({0, 0, 1})));
    } else if (sig == 3) {
        G.push_back(grp(LP_BICAK, LFN_DRL, LL_SIRA, r.i(2, 5), 0.55f, 0.95f, r.uni(0.03f, 0.07f), 0, r.pick({90.f, 60.f, 120.f, 45.f, 0.f}), 0.013f, sigPod, r.i(0, 2)));
    } else if (sig == 4) {
        G.push_back(grp(LP_KRISTAL, LFN_DRL, LL_KENAR, r.i(5, 12), a0, a0 + r.uni(0.3f, 0.6f), r.uni(0.005f, 0.008f), 0, 0, 0.017f, sigPod, r.i(0, 1)));
    } else if (sig == 5) {
        G.push_back(grp(LP_LED_NOKTA, LFN_DRL, LL_KENAR, r.i(12, 30), a0, a0 + r.uni(0.4f, 0.95f), r.uni(0.0022f, 0.0038f), 0, 0, 0.0135f, sigPod, r.i(0, 1)));
    }
    // high beam (optional)
    int hb = r.i(0, 4);
    float h0 = two ? 0.1f : 0.60f, h1 = two ? 0.9f : 0.80f;
    if (fam != LF_IKIZ_YUVARLAK) {
        if (hb <= 1) G.push_back(grp(LP_MATRIS, LFN_UZUN, LL_SIRA, r.i(3, 6), h0, h1, r.uni(0.005f, 0.010f), 0, 0, 0.013f, mainPod, r.i(0, 1)));
        else if (hb == 2) G.push_back(grp(LP_LED_NOKTA, LFN_UZUN, LL_SIRA, r.i(4, 10), h0, h1, r.uni(0.0025f, 0.004f), 0, 0, 0.013f, mainPod, 0, r.i(1, 3)));
        else if (hb == 4) G.push_back(grp(LP_HALKA, LFN_DRL, LL_SIRA, 1, (h0 + h1) / 2, (h0 + h1) / 2, fitR(0.012f, 0.04f, 0.6f), 0, 0, 0.013f, mainPod, r.i(0, 1)));
    }
    // turn signal
    int ts = r.i(0, 4);
    float t0 = two ? 0.55f : 0.84f, t1 = two ? 0.97f : 0.98f;
    int tp = two ? 0 : mainPod;
    if (ts <= 1) G.push_back(grp(LP_CIP, LFN_SINYAL, LL_SIRA, r.i(4, 10), t0, t1, r.uni(0.007f, 0.012f), r.uni(-0.5f, 0.5f), 0, 0.013f, tp, r.i(0, 1)));
    else if (ts == 2) G.push_back(grp(LP_LED_NOKTA, LFN_SINYAL, LL_SIRA, r.i(5, 12), t0, t1, r.uni(0.0022f, 0.0035f), 0, 0, 0.013f, tp));
    else if (ts == 3) G.push_back(grp(LP_BICAK, LFN_SINYAL, LL_SIRA, r.i(1, 3), t0, t1, r.uni(0.02f, 0.05f), 0, r.pick({0.f, 90.f, 60.f}), 0.013f, tp));
    else G.push_back(grp(LP_SERIT, LFN_SINYAL, LL_SIRA, 1, t0 - 0.06f, t1, r.uni(0.004f, 0.007f), r.uni(-0.6f, 0.6f), 0, 0.013f, tp));
    if (r.chance(0.35f)) G.push_back(grp(LP_KANAT, LFN_YOK, LL_SIRA, r.i(3, 6), 0.6f, 0.82f, r.uni(0.007f, 0.012f), 0, 90, 0.013f, mainPod, r.i(0, 2)));
    // low beam first, then edge strips, then the rest
    std::vector<LampGroup> out;
    for (auto& g : G) if (g.func == LFN_KISA || g.func == LFN_KISA_UZUN) out.push_back(g);
    for (auto& g : G) if (g.type == LP_SERIT && g.layout == LL_KENAR) out.push_back(g);
    for (auto& g : G) if (!(g.func == LFN_KISA || g.func == LFN_KISA_UZUN) && !(g.type == LP_SERIT && g.layout == LL_KENAR)) out.push_back(g);
    return out;
}
}  // namespace

LampSpec randomLamp(uint32_t seed, int family) {
    Rng r(seed);
    LampSpec s;
    std::vector<Pod> pods;
    for (int tries = 0; tries < 60; ++tries) {
        int fam = (family >= 0 && family < LF_SERBEST) ? family : r.i(0, LF_SERBEST - 1);
        lampDefaultShape(s, fam);
        int n; const int* ps = lampFamilyParams(fam, &n);
        for (int i = 0; i < n; ++i) {
            float lo, hi; lampRandomRange(fam, ps[i], &lo, &hi);
            s.shape[ps[i]] = ps[i] == LS_KENAR_SAYISI ? float(r.pick({4, 6})) : r.uni(lo, hi);
        }
        if (makePods(s, pods, nullptr)) break;
    }
    if (pods.empty()) { lampDefaultShape(s, LF_BANT); makePods(s, pods, nullptr); }
    s.sweep = r.uni(0.03f, 0.22f); s.vcurv = r.uni(0.5f, 1.8f); s.depth = r.uni(0.15f, 0.28f);
    s.finish = r.i(0, LFI_COUNT - 1); s.frit = r.uni(0.003f, 0.0065f); s.led = r.i(0, LLED_COUNT - 1);
    s.groups = randomGroups(r, pods, s.family);
    s.seed = seed;
    std::snprintf(s.name, sizeof(s.name), "%s %u", lampFamilyId(s.family), seed);
    return s;
}


// ---------------------------------------------------------------- designed lamps for random cars
// Each lamp follows one of the ways real headlamps are built in its era (complex-surface reflectors; a halo projector over
// a reflector; a bi-LED projector with a light-guide signature; a row of projectors with crystal LEDs; matrix cells with
// light blades; a slim signature over a separate main beam) and golden-ratio proportions: length to height phi^2 ... phi^4
// by era, the outer end 1/phi of the inner end, the main optic centred at 1/phi^2 or 1/phi of the length, a second optic
// 1/phi of the first's radius. Nothing is taken from a real car: the outline numbers and the layout come from the seed.
namespace {
constexpr double kPhi = 1.6180339887498949;
float clampP(int p, double v) { const auto& i = kParams[p]; return float(std::max<double>(i.minV, std::min<double>(i.maxV, v))); }
std::vector<LampGroup> designGroups(Rng& r, const std::vector<Pod>& pods, int fam, int era, int build) {
    std::vector<LampGroup> G;
    const bool two = pods.size() > 1;
    const int mainPod = (two && fam == LF_IKI_KAT) ? 1 : 0, sigPod = 0;
    double halfMain = 0, halfSig = 0;
    for (auto& q : pods[mainPod].spine) halfMain = std::max(halfMain, pods[mainPod].clear(q.a, q.b));
    for (auto& q : pods[sigPod].spine) halfSig = std::max(halfSig, pods[sigPod].clear(q.a, q.b));
    auto fitR = [&](float lo, float hi, double frac) { return std::max(lo, std::min(hi, float((halfMain - WALL) * frac))); };
    const float ip = float(1 / kPhi), ip2 = ip * ip;
    const float at = r.chance(0.5f) ? ip2 : ip;          // the main optic on a golden division of the length
    const float other = at < 0.5f ? ip : ip2;
    double y0 = 1e9, y1 = -1e9; for (auto& q : pods[mainPod].spine) { y0 = std::min(y0, q.a); y1 = std::max(y1, q.a); }
    // two optics on the golden divisions, the second 1/phi of the first: both fit between them with a 2 mm gap
    const float pairMax = float(((ip - ip2) * (y1 - y0) - 0.006) / (1 + ip));
    if (fam == LF_YUVARLAK) {      // modern round: one projector, a ring of LEDs round it
        G.push_back(grp(LP_PROJEKTOR, LFN_KISA_UZUN, LL_TEK, 1, 0.5f, 0.5f, fitR(0.022f, 0.050f, ip), 0, 0, 0.013f, 0, r.pick({0, 2})));
        G.push_back(grp(LP_LED_NOKTA, LFN_DRL, LL_KENAR, r.i(16, 26), 0, 0, r.uni(0.0024f, 0.0034f), 0, 0, 0.0125f, 0, r.i(0, 1)));
        return G;
    }
    int arch;
    switch (era) {
    case 1: arch = 0; break;
    case 2: arch = r.pick({1, 1, 0}); break;
    case 3: arch = two ? 5 : r.pick({2, 2, 3, 4}); break;
    default: arch = two ? 5 : r.pick({4, 4, 2}); break;
    }
    if (build == 2 && !two && era >= 3) arch = r.pick({2, 4});
    const float z0 = two ? 0.10f : 0.06f, z1 = two ? 0.90f : 0.94f;
    switch (arch) {
    case 0: {     // complex-surface reflectors: a big low-beam bowl and a high beam 1/phi its size
        const float R = std::max(0.016f, std::min(pairMax, fitR(0.024f, 0.075f, r.uni(0.70f, 0.82f))));
        G.push_back(grp(LP_CANAK, LFN_KISA, LL_TEK, 1, at, at, R, 0, 0, 0.013f, mainPod, r.i(1, 2)));
        G.push_back(grp(LP_CANAK, LFN_UZUN, LL_TEK, 1, other, other, std::max(0.016f, R * ip), 0, 0, 0.013f, mainPod, r.i(0, 1)));
        G.push_back(grp(LP_HUCRE, LFN_SINYAL, LL_SIRA, r.i(1, 2), 0.90f, 0.96f, fitR(0.007f, 0.016f, 0.5), 0, 0, 0.013f, mainPod, 0));
        break;
    }
    case 1: {     // halo projector over a reflector, LED eyebrow under or over it
        const float R = std::max(0.020f, std::min(pairMax, fitR(0.022f, 0.040f, r.uni(0.62f, 0.75f))));
        G.push_back(grp(LP_PROJEKTOR, LFN_KISA, LL_TEK, 1, at, at, R, 0, 0, 0.013f, mainPod, 3));
        G.push_back(grp(LP_CANAK, LFN_UZUN, LL_TEK, 1, other, other, std::max(0.016f, R * ip), 0, 0, 0.013f, mainPod, 0));
        if (halfSig > 0.040) G.push_back(grp(LP_LED_NOKTA, LFN_DRL, LL_KENAR, r.i(10, 18), r.uni(0.0f, 0.15f), r.uni(0.45f, 0.62f), r.uni(0.0022f, 0.0032f), 0, 0, 0.0135f, sigPod, 0));
        G.push_back(grp(LP_CIP, LFN_SINYAL, LL_SIRA, r.i(4, 7), 0.86f, 0.97f, r.uni(0.007f, 0.010f), 0, 0, 0.013f, mainPod, 1));
        break;
    }
    case 2: {     // bi-LED projector, light-guide signature round the lens edge, sequential amber chips
        const int n = r.pick({1, 1, 2});
        G.push_back(grp(LP_PROJEKTOR, LFN_KISA_UZUN, LL_SIRA, n, n == 1 ? at : z0 + 0.04f, n == 1 ? at : ip, fitR(0.020f, 0.036f, r.uni(0.58f, 0.70f)), 0, 0, 0.013f, mainPod, r.pick({0, 1, 2})));
        const float a0 = r.uni(0.0f, 0.2f);
        G.push_back(grp(LP_SERIT, LFN_DRL, LL_KENAR, 1, a0, r.chance(0.4f) ? a0 : a0 + float(1 / kPhi), r.uni(0.0050f, 0.0075f), 0, 0, r.uni(0.0135f, 0.0170f), sigPod, 0));
        if (r.chance(0.5f)) G.push_back(grp(LP_KANAT, LFN_YOK, LL_SIRA, r.i(3, 5), ip + 0.04f, 0.84f, r.uni(0.007f, 0.011f), 0, 90, 0.013f, mainPod, r.i(0, 2)));
        G.push_back(grp(LP_CIP, LFN_SINYAL, LL_SIRA, r.i(5, 9), 0.86f, 0.97f, r.uni(0.006f, 0.009f), 0, 0, 0.013f, mainPod, 1));
        break;
    }
    case 3: {     // a row of small projectors, crystal LEDs along the upper edge
        const int n = r.i(2, 3);
        G.push_back(grp(LP_PROJEKTOR, LFN_KISA_UZUN, LL_SIRA, n, z0 + 0.04f, ip + 0.06f, fitR(0.020f, 0.028f, ip), 0, 0, 0.013f, mainPod, r.pick({0, 2})));
        G.push_back(grp(LP_KRISTAL, LFN_DRL, LL_KENAR, r.i(6, 11), r.uni(0.05f, 0.2f), r.uni(0.55f, 0.75f), r.uni(0.005f, 0.0075f), 0, 0, 0.017f, sigPod, r.i(0, 1)));
        G.push_back(grp(LP_LED_NOKTA, LFN_SINYAL, LL_SIRA, r.i(6, 10), 0.80f, 0.97f, r.uni(0.0024f, 0.0032f), 0, 0, 0.013f, mainPod, 0));
        break;
    }
    case 4: {     // matrix: a row of reflector cells for the low beam, matrix cups for the high beam, light blades as signature
        G.push_back(grp(LP_HUCRE, LFN_KISA, LL_SIRA, r.i(3, 6), z0, ip, fitR(0.007f, 0.016f, r.uni(0.42f, 0.55f)), 0, 0, 0.013f, mainPod, r.pick({0, 1}), build == 2 ? r.pick({1, 2}) : 1));
        G.push_back(grp(LP_MATRIS, LFN_UZUN, LL_SIRA, r.i(3, 5), ip + 0.03f, 0.84f, r.uni(0.0055f, 0.0090f), 0, 0, 0.013f, mainPod, r.i(0, 1)));
        G.push_back(grp(LP_BICAK, LFN_DRL, LL_SIRA, r.i(2, 4), 0.86f, 0.98f, r.uni(0.030f, 0.060f), 0, r.pick({60.f, 90.f, 120.f}), 0.013f, sigPod, r.i(0, 2)));
        G.push_back(grp(LP_SERIT, LFN_SINYAL, LL_SIRA, 1, z0, ip, r.uni(0.0040f, 0.0060f), r.pick({-0.75f, 0.75f}), 0, 0.013f, mainPod, 0));
        break;
    }
    default: {    // slim signature over a separate main beam
        G.push_back(grp(LP_SERIT, LFN_DRL, LL_SIRA, 1, 0.04f, 0.96f, std::min(0.008f, float(halfSig * 0.55)), 0, 0, 0.013f, sigPod, 0));
        if (r.chance(0.5f)) G.push_back(grp(LP_PROJEKTOR, LFN_KISA_UZUN, LL_SIRA, r.i(1, 2), 0.12f, ip, fitR(0.020f, 0.034f, ip), 0, 0, 0.013f, mainPod, r.pick({0, 2})));
        else G.push_back(grp(LP_HUCRE, LFN_KISA, LL_SIRA, r.i(3, 5), 0.10f, ip, fitR(0.007f, 0.016f, 0.5), 0, 0, 0.013f, mainPod, r.pick({0, 1})));
        G.push_back(grp(LP_LED_NOKTA, LFN_SINYAL, LL_SIRA, r.i(4, 8), 0.72f, 0.94f, r.uni(0.0024f, 0.0032f), 0, 0, 0.013f, mainPod, 0));
        break;
    }
    }
    // low beam first (it needs the most room), then edge strips, then the rest
    std::vector<LampGroup> out;
    for (auto& g : G) if (g.func == LFN_KISA || g.func == LFN_KISA_UZUN) out.push_back(g);
    for (auto& g : G) if (g.type == LP_SERIT && g.layout == LL_KENAR) out.push_back(g);
    for (auto& g : G) if (!(g.func == LFN_KISA || g.func == LFN_KISA_UZUN) && !(g.type == LP_SERIT && g.layout == LL_KENAR)) out.push_back(g);
    return out;
}
}  // namespace

LampSpec designLamp(uint32_t seed, int era, int build) {
    Rng r(seed ^ 0xA511E9B3u);
    era = std::max(1, std::min(4, era)); build = std::max(0, std::min(2, build));
    const double P = kPhi;
    LampSpec s; std::vector<Pod> pods;
    for (int tries = 0; tries < 40; ++tries) {
        int fam;
        if (build == 2) fam = era <= 2 ? r.pick({LF_KOSELI, LF_KOSELI, LF_BANT}) : r.pick({LF_KOSELI, LF_DIKEY, LF_IKI_KAT, LF_BANT});
        else switch (era) {
            case 1: fam = r.pick({LF_KOSELI, LF_BANT, LF_DAMLA}); break;
            case 2: fam = r.pick({LF_DAMLA, LF_BUMERANG, LF_KANCA, LF_BANT}); break;
            case 3: fam = r.pick({LF_BANT, LF_CAPRAZ, LF_IC_L, LF_KANCA, LF_IKI_KAT, LF_BUMERANG, LF_YUVARLAK}); break;
            default: fam = r.pick({LF_CAPRAZ, LF_OK, LF_IKI_KAT, LF_BANT}); break;
        }
        if (tries > 20) fam = LF_BANT;
        lampDefaultShape(s, fam);
        auto set = [&](int p, double v) { s.shape[p] = clampP(p, v); };
        // slenderness: length / height = phi^k
        const double k = era == 1 ? r.uni(1.9f, 2.4f) : era == 2 ? r.uni(2.3f, 2.9f) : era == 3 ? r.uni(2.9f, 3.6f) : r.uni(3.6f, 4.3f);
        double L = build == 2 ? r.uni(0.34f, 0.55f) : r.uni(0.44f, 0.70f);
        const double hIn = L / std::pow(P, k), hOut = hIn / (r.chance(0.7f) ? P : std::sqrt(P));
        set(LS_UZUNLUK, L); set(LS_GEN_IC, hIn); set(LS_GEN_DIS, hOut);
        set(LS_INCELME, r.uni(0.7f, 1.6f)); set(LS_EGIM, r.uni(-0.02f, 0.035f));
        set(LS_UC_IC_EGIM, r.uni(-0.5f, 0.5f)); set(LS_UC_DIS_EGIM, r.uni(-0.6f, 0.6f)); set(LS_UC_YUVARLAK, r.uni(0.3f, 0.9f));
        switch (fam) {
        case LF_CAPRAZ: set(LS_ACI, (r.chance(0.5f) ? 1 : -1) * r.uni(12, 26)); break;
        case LF_BUMERANG: case LF_KANCA: case LF_IC_L:
            set(LS_GEN_BACAK, std::max(0.036, hOut * r.uni(0.9f, 1.2f))); set(LS_BACAK, L / std::pow(P, r.uni(2.2f, 3.0f)));
            set(LS_BACAK_ACI, r.uni(-10, 25)); set(LS_BUKUM, std::max(0.02, s.shape[LS_GEN_BACAK] / P)); break;
        case LF_DAMLA: set(LS_GEN_IC, L / P / P); set(LS_GEN_DIS, L / P / P / P); break;
        case LF_IKI_KAT: {
            const double main = std::max(0.07, hIn * P);
            set(LS_GEN_IC, main); set(LS_GEN_DIS, main / P); set(LS_IKINCI_GEN, std::max(0.026, main / P / P)); set(LS_ARALIK, std::max(0.04, main / P / P / P * 2)); break;
        }
        case LF_KOSELI: {
            L = r.uni(0.24f, 0.50f); set(LS_UZUNLUK, L);
            const double h = L / std::pow(P, build == 2 ? r.uni(0.8f, 1.3f) : r.uni(1.0f, 1.8f));
            set(LS_YUKSEKLIK, h); set(LS_GEN_DIS, h / (r.chance(0.6f) ? P : 1.0)); set(LS_KOSE, r.uni(0.010f, 0.022f));
            s.shape[LS_KENAR_SAYISI] = float(r.pick({4, 4, 6})); set(LS_YATIK, r.uni(-0.12f, 0.12f)); break;
        }
        case LF_DIKEY: { const double h = r.uni(0.24f, 0.36f); set(LS_YUKSEKLIK, h); set(LS_GEN_IC, h / P / P); set(LS_GEN_DIS, h / P / P); set(LS_YATIK, r.uni(-0.1f, 0.1f)); break; }
        case LF_OK: set(LS_UZUNLUK, r.uni(0.38f, 0.56f)); set(LS_YUKSEKLIK, s.shape[LS_UZUNLUK] / P / P); set(LS_GEN_IC, std::max(0.036, s.shape[LS_YUKSEKLIK] / P / P * 1.4)); set(LS_GEN_DIS, s.shape[LS_GEN_IC]); set(LS_BUKUM, 0.04f); break;
        case LF_YUVARLAK: { const double d = r.uni(0.15f, 0.20f); set(LS_UZUNLUK, d * (r.chance(0.6f) ? 1.0 : P / 1.25)); set(LS_YUKSEKLIK, d); set(LS_YATIK, 0); break; }
        default: break;
        }
        if (makePods(s, pods, nullptr)) break;
        pods.clear();
    }
    if (pods.empty()) return randomLamp(seed);
    s.sweep = build == 0 ? r.uni(0.10f, 0.20f) : build == 1 ? r.uni(0.06f, 0.14f) : r.uni(0.025f, 0.07f);
    s.vcurv = r.uni(0.8f, 1.6f); s.depth = r.uni(0.18f, 0.30f); s.frit = r.uni(0.0035f, 0.0055f);
    s.finish = era == 1 ? r.pick({LFI_KOYU_KROM, LFI_TITANYUM}) : era == 4 ? r.pick({LFI_SIYAH, LFI_SIYAH, LFI_GUNMETAL}) : r.i(0, LFI_COUNT - 1);
    s.led = era <= 2 ? r.pick({LLED_SICAK, LLED_NOTR}) : r.pick({LLED_SOGUK, LLED_NOTR, LLED_NOTR});
    s.groups = designGroups(r, pods, s.family, era, build);
    {   // newer finishes and smoked lenses, drawn last so that the rest of a design stays what it was for its seed
        Rng q(seed * 2246822519u + 77u);
        const float u = q.uni(0, 1);
        if (era >= 3 && u < 0.14f) s.finish = LFI_KARBON;
        else if (era >= 3 && u < 0.22f) s.finish = LFI_GOVDE;
        else if (era == 2 && u < 0.10f) s.finish = LFI_BRONZ;
        else if (era >= 2 && u < 0.30f && build == 1) s.finish = LFI_SEDEF;
        const float v = q.uni(0, 1);
        s.tint = era >= 3 && build == 0 ? (v < 0.18f ? LTN_KOYU_FUME : v < 0.40f ? LTN_FUME : LTN_SEFFAF) : era >= 3 ? (v < 0.15f ? LTN_FUME : LTN_SEFFAF) : LTN_SEFFAF;
    }
    s.seed = seed;
    std::snprintf(s.name, sizeof(s.name), "tasarım %u", seed);
    return s;
}

LampSpec mixLamps(const LampSpec& a, const LampSpec& b, float t, uint32_t seed) {
    Rng r(seed ^ (a.seed * 31u) ^ (b.seed * 131u) ^ uint32_t(t * 1000));
    auto pickI = [&](int x, int y) { return r.uni(0, 1) < t ? y : x; };
    auto lerp = [&](float x, float y) { return x + (y - x) * t; };
    LampSpec o = a;
    const LampSpec& base = t >= 0.5f ? b : a;
    const LampSpec& other = t >= 0.5f ? a : b;
    std::vector<Pod> pods;
    for (float shrink : {1.0f, 0.6f, 0.3f, 0.0f}) {
        if (a.family == b.family) {
            float tt = t < 0.5f ? t * shrink : 1 - (1 - t) * shrink;
            o.family = a.family; o.points = t < 0.5f ? a.points : b.points;
            for (int i = 0; i < LS_COUNT; ++i) o.shape[i] = i == LS_KENAR_SAYISI ? (tt < 0.5f ? a.shape[i] : b.shape[i]) : a.shape[i] + (b.shape[i] - a.shape[i]) * tt;
        } else {
            o.family = base.family; o.points = base.points;
            float w = std::min(t, 1 - t) * shrink;
            for (int i = 0; i < LS_COUNT; ++i) o.shape[i] = i == LS_KENAR_SAYISI ? base.shape[i] : base.shape[i] + (other.shape[i] - base.shape[i]) * w;
        }
        if (makePods(o, pods, nullptr)) break;
    }
    o.scale = lerp(a.scale, b.scale); o.sweep = lerp(a.sweep, b.sweep); o.vcurv = lerp(a.vcurv, b.vcurv); o.depth = lerp(a.depth, b.depth); o.frit = lerp(a.frit, b.frit);
    o.finish = pickI(a.finish, b.finish); o.led = pickI(a.led, b.led); o.tint = pickI(a.tint, b.tint);
    o.groups.clear();
    size_t n = std::max(a.groups.size(), b.groups.size());
    for (size_t i = 0; i < n; ++i) {
        const LampGroup* x = i < a.groups.size() ? &a.groups[i] : nullptr;
        const LampGroup* y = i < b.groups.size() ? &b.groups[i] : nullptr;
        if (x && y && x->type == y->type && x->layout == y->layout) {
            LampGroup g = *x;
            g.start = lerp(x->start, y->start); g.end = lerp(x->end, y->end); g.offset = lerp(x->offset, y->offset);
            g.size = lerp(x->size, y->size); g.angle = lerp(x->angle, y->angle); g.inset = lerp(x->inset, y->inset);
            g.count = int(std::lround(lerp(float(x->count), float(y->count)))); g.rows = int(std::lround(lerp(float(x->rows), float(y->rows))));
            g.func = pickI(x->func, y->func); g.style = pickI(x->style, y->style);
            o.groups.push_back(g);
        } else if (x && y) o.groups.push_back(r.uni(0, 1) < t ? *y : *x);
        else if (x && r.uni(0, 1) > t) o.groups.push_back(*x);
        else if (y && r.uni(0, 1) < t) o.groups.push_back(*y);
    }
    o.seed = a.seed * 7919u + b.seed;
    std::snprintf(o.name, sizeof(o.name), "karışım %u-%u", a.seed, b.seed);
    return o;
}

// ---------------------------------------------------------------- real-size templates
namespace {
struct Tmpl { const char* name; const char* desc; std::function<void(LampSpec&)> make; };
std::vector<P2> rectPts(float cx, float cy, float w, float h) { return {{cx - w / 2, cy - h / 2}, {cx + w / 2, cy - h / 2}, {cx + w / 2, cy + h / 2}, {cx - w / 2, cy + h / 2}}; }
const std::vector<Tmpl>& templates() {
    static const std::vector<Tmpl> T = {
        {"Yuvarlak 7 inç (178 mm)", "1940'lardan 80'lere iki farlı araçların standart yuvarlak farı: 178 mm, tek çanak", [](LampSpec& s) {
             lampDefaultShape(s, LF_YUVARLAK); s.shape[LS_UZUNLUK] = 0.178f; s.shape[LS_YUKSEKLIK] = 0.178f; s.shape[LS_YATIK] = 0;
             s.sweep = 0.0f; s.vcurv = 1.6f; s.depth = 0.16f; s.finish = LFI_KOYU_KROM; s.led = LLED_SICAK;
             s.groups = {grp(LP_CANAK, LFN_KISA, LL_SIRA, 1, 0.5f, 0.5f, 0.072f, 0, 0, 0.013f, 0, 2)}; }},
        {"Dörtlü yuvarlak 5¾ inç (146 mm)", "Dört farlı düzenin yuvarlak farı: 146 mm, iç çiftte uzun far", [](LampSpec& s) {
             lampDefaultShape(s, LF_IKIZ_YUVARLAK); s.shape[LS_UZUNLUK] = 0.146f; s.shape[LS_YUKSEKLIK] = 0.146f; s.shape[LS_ARALIK] = 0.04f;
             s.sweep = 0.0f; s.vcurv = 1.6f; s.depth = 0.15f; s.finish = LFI_KOYU_KROM; s.led = LLED_SICAK;
             s.groups = {grp(LP_CANAK, LFN_KISA, LL_SIRA, 1, 0.5f, 0.5f, 0.058f, 0, 0, 0.013f, 1, 1), grp(LP_CANAK, LFN_UZUN, LL_SIRA, 1, 0.5f, 0.5f, 0.058f, 0, 0, 0.013f, 0, 1)}; }},
        {"Dikdörtgen 200×142 mm", "1976'dan sonra iki farlı araçların standart dikdörtgen farı (SAE J1132)", [](LampSpec& s) {
             lampDefaultShape(s, LF_KOSELI); s.shape[LS_UZUNLUK] = 0.200f; s.shape[LS_YUKSEKLIK] = 0.142f; s.shape[LS_GEN_DIS] = 0.142f;
             s.shape[LS_KOSE] = 0.014f; s.shape[LS_KENAR_SAYISI] = 4; s.shape[LS_YATIK] = 0; s.shape[LS_EGIM] = 0;
             s.sweep = 0.0f; s.vcurv = 0.8f; s.depth = 0.15f; s.finish = LFI_KOYU_KROM; s.led = LLED_SICAK;
             s.groups = {grp(LP_CANAK, LFN_KISA, LL_SIRA, 1, 0.5f, 0.5f, 0.055f, 0, 0, 0.013f, 0, 1)}; }},
        {"Dörtlü dikdörtgen 165×100 mm", "Dört farlı düzenin dikdörtgen farları yan yana: 165×100 mm", [](LampSpec& s) {
             lampDefaultShape(s, LF_SERBEST); s.shape[LS_YUMUSAKLIK] = 0.012f;
             s.points = {rectPts(-0.1025f, 0, 0.165f, 0.100f), rectPts(0.1025f, 0, 0.165f, 0.100f)};
             s.sweep = 0.02f; s.vcurv = 0.8f; s.depth = 0.15f; s.finish = LFI_KOYU_KROM; s.led = LLED_SICAK;
             s.groups = {grp(LP_CANAK, LFN_KISA, LL_SIRA, 1, 0.5f, 0.5f, 0.036f, 0, 0, 0.013f, 0, 1), grp(LP_CANAK, LFN_UZUN, LL_SIRA, 1, 0.5f, 0.5f, 0.036f, 0, 0, 0.013f, 1, 1)}; }},
        {"90'lar sedan (kompozit)", "Kompozit camlı yamuk far, iki çanak ve bitişik sinyal", [](LampSpec& s) {
             lampDefaultShape(s, LF_KOSELI); s.shape[LS_UZUNLUK] = 0.46f; s.shape[LS_YUKSEKLIK] = 0.17f; s.shape[LS_GEN_DIS] = 0.12f;
             s.shape[LS_KOSE] = 0.016f; s.shape[LS_KENAR_SAYISI] = 4; s.shape[LS_YATIK] = 0.08f; s.shape[LS_EGIM] = -0.01f;
             s.sweep = 0.10f; s.vcurv = 0.9f; s.depth = 0.20f; s.finish = LFI_KOYU_KROM; s.led = LLED_SICAK;
             s.groups = {grp(LP_CANAK, LFN_KISA, LL_SIRA, 1, 0.12f, 0.12f, 0.058f, 0, 0, 0.013f, 0, 1, 1), grp(LP_CANAK, LFN_UZUN, LL_SIRA, 1, 0.5f, 0.5f, 0.044f, 0, 0, 0.013f, 0, 0),
                         grp(LP_CIP, LFN_SINYAL, LL_SIRA, 5, 0.80f, 0.95f, 0.012f, 0, 0, 0.013f, 0, 1)};
             s.groups[0].layout = LL_TEK; s.groups[1].layout = LL_TEK; s.groups[1].start = 0.52f; }},
        {"2000'ler badem projektör", "Damla biçimli far, 70 mm projektör ve ışık halkası", [](LampSpec& s) {
             lampDefaultShape(s, LF_DAMLA); s.shape[LS_UZUNLUK] = 0.56f; s.shape[LS_GEN_IC] = 0.20f; s.shape[LS_GEN_DIS] = 0.08f; s.shape[LS_EGIM] = 0.02f; s.shape[LS_UC_YUVARLAK] = 0.9f; s.shape[LS_INCELME] = 1.0f;
             s.sweep = 0.16f; s.vcurv = 1.0f; s.depth = 0.24f; s.finish = LFI_TITANYUM; s.led = LLED_SOGUK;
             s.groups = {grp(LP_PROJEKTOR, LFN_KISA, LL_SIRA, 1, 0.16f, 0.16f, 0.046f, 0, 0, 0.013f, 0, 3), grp(LP_CANAK, LFN_UZUN, LL_SIRA, 1, 0.48f, 0.48f, 0.036f, 0, 0, 0.013f, 0, 0),
                         grp(LP_LED_NOKTA, LFN_SINYAL, LL_SIRA, 7, 0.72f, 0.95f, 0.003f)};
             s.groups[0].layout = LL_TEK; s.groups[1].layout = LL_TEK; }},
        {"2010'lar LED sedan", "Bant far, iki projektör, kenar boyu gündüz şeridi, çip sinyal", [](LampSpec& s) {
             lampDefaultShape(s, LF_BANT); s.shape[LS_UZUNLUK] = 0.62f; s.shape[LS_GEN_IC] = 0.15f; s.shape[LS_GEN_DIS] = 0.075f; s.shape[LS_EGIM] = 0.025f;
             s.shape[LS_UC_IC_EGIM] = 0.2f; s.shape[LS_UC_DIS_EGIM] = 0.5f; s.shape[LS_UC_YUVARLAK] = 0.5f;
             s.sweep = 0.17f; s.vcurv = 1.0f; s.depth = 0.24f; s.finish = LFI_GUNMETAL; s.led = LLED_SOGUK;
             s.groups = {grp(LP_PROJEKTOR, LFN_KISA_UZUN, LL_SIRA, 2, 0.06f, 0.50f, 0.042f, 0.14f, 0, 0.013f, 0, 2),
                         grp(LP_SERIT, LFN_DRL, LL_KENAR, 1, 0.0f, 0.55f, 0.007f, 0, 0, 0.015f),
                         grp(LP_HUCRE, LFN_UZUN, LL_SIRA, 4, 0.51f, 0.79f, 0.016f), grp(LP_CIP, LFN_SINYAL, LL_SIRA, 6, 0.82f, 0.96f, 0.010f, 0, 0, 0.013f, 0, 1)}; }},
        {"2020'ler ince şerit + alt far", "Üstte 35 mm ince gündüz şeridi, altta ana far", [](LampSpec& s) {
             lampDefaultShape(s, LF_IKI_KAT); s.shape[LS_UZUNLUK] = 0.68f; s.shape[LS_IKINCI_GEN] = 0.035f; s.shape[LS_GEN_IC] = 0.11f; s.shape[LS_GEN_DIS] = 0.09f;
             s.shape[LS_ARALIK] = 0.05f; s.shape[LS_EGIM] = 0.02f;
             s.sweep = 0.20f; s.vcurv = 1.0f; s.depth = 0.22f; s.finish = LFI_SIYAH; s.led = LLED_SOGUK;
             s.groups = {grp(LP_HUCRE, LFN_KISA, LL_SIRA, 6, 0.08f, 0.70f, 0.016f, 0, 0, 0.013f, 1, 0),
                         grp(LP_SERIT, LFN_DRL, LL_SIRA, 1, 0.03f, 0.97f, 0.009f, 0, 0, 0.013f, 0),
                         grp(LP_MATRIS, LFN_UZUN, LL_SIRA, 3, 0.76f, 0.92f, 0.008f, 0, 0, 0.013f, 1)}; }},
        {"SUV kare far", "Dik köşeli büyük far, 80 mm projektör, matris uzun far", [](LampSpec& s) {
             lampDefaultShape(s, LF_KOSELI); s.shape[LS_UZUNLUK] = 0.56f; s.shape[LS_YUKSEKLIK] = 0.24f; s.shape[LS_GEN_DIS] = 0.20f;
             s.shape[LS_KOSE] = 0.026f; s.shape[LS_KENAR_SAYISI] = 4; s.shape[LS_YATIK] = 0.0f; s.shape[LS_EGIM] = 0.0f;
             s.sweep = 0.12f; s.vcurv = 0.4f; s.depth = 0.26f; s.finish = LFI_GUNMETAL; s.led = LLED_NOTR;
             s.groups = {grp(LP_PROJEKTOR, LFN_KISA, LL_SIRA, 1, 0.22f, 0.22f, 0.050f, 0, 0, 0.013f, 0, 2),
                         grp(LP_SERIT, LFN_DRL, LL_KENAR, 1, 0.0f, 0.0f, 0.009f, 0, 0, 0.016f),
                         grp(LP_MATRIS, LFN_UZUN, LL_SIRA, 4, 0.55f, 0.85f, 0.011f, 0, 0, 0.013f, 0, 0, 2)};
             s.groups[0].layout = LL_TEK; }},
        {"Spor çapraz", "Kenardan öne inen eğik far, hücre sırası ve ışık bıçakları", [](LampSpec& s) {
             lampDefaultShape(s, LF_CAPRAZ); s.shape[LS_UZUNLUK] = 0.58f; s.shape[LS_ACI] = -18; s.shape[LS_GEN_IC] = 0.12f; s.shape[LS_GEN_DIS] = 0.06f;
             s.shape[LS_UC_IC_EGIM] = 0.4f; s.shape[LS_UC_DIS_EGIM] = 0.6f; s.shape[LS_UC_YUVARLAK] = 0.4f;
             s.sweep = 0.20f; s.vcurv = 1.2f; s.depth = 0.22f; s.finish = LFI_SIYAH; s.led = LLED_SOGUK;
             s.groups = {grp(LP_HUCRE, LFN_KISA, LL_SIRA, 5, 0.06f, 0.52f, 0.014f, 0, 0, 0.013f, 0, 0),
                         grp(LP_BICAK, LFN_DRL, LL_SIRA, 4, 0.58f, 0.96f, 0.045f, 0, 70, 0.013f, 0, 0)}; }},
        {"Bumerang (elektrikli)", "Dış ucu kenardan aşağı dönen far, kenar şeridi ve hücreler", [](LampSpec& s) {
             lampDefaultShape(s, LF_BUMERANG); s.shape[LS_UZUNLUK] = 0.60f; s.shape[LS_GEN_IC] = 0.10f; s.shape[LS_GEN_DIS] = 0.07f; s.shape[LS_GEN_BACAK] = 0.06f;
             s.shape[LS_BACAK] = 0.18f; s.shape[LS_BACAK_ACI] = 12; s.shape[LS_BUKUM] = 0.06f;
             s.sweep = 0.22f; s.vcurv = 1.0f; s.depth = 0.22f; s.finish = LFI_SIYAH; s.led = LLED_SOGUK;
             s.groups = {grp(LP_HUCRE, LFN_KISA, LL_SIRA, 4, 0.05f, 0.45f, 0.016f, 0, 0, 0.013f, 0, 1),
                         grp(LP_SERIT, LFN_DRL, LL_KENAR, 1, 0.2f, 0.95f, 0.007f, 0, 0, 0.015f),
                         grp(LP_CIP, LFN_SINYAL, LL_SIRA, 6, 0.80f, 0.97f, 0.010f, 0, 0, 0.013f, 0, 1)}; }},
        {"Pikap dikey", "Köşede dik duran yüksek far, iki çanak üst üste", [](LampSpec& s) {
             lampDefaultShape(s, LF_DIKEY); s.shape[LS_YUKSEKLIK] = 0.36f; s.shape[LS_GEN_IC] = 0.14f; s.shape[LS_GEN_DIS] = 0.12f; s.shape[LS_YATIK] = 0.05f;
             s.sweep = 0.06f; s.vcurv = 0.3f; s.depth = 0.24f; s.finish = LFI_KOYU_KROM; s.led = LLED_NOTR;
             s.groups = {grp(LP_CANAK, LFN_KISA_UZUN, LL_SIRA, 2, 0.15f, 0.65f, 0.052f, 0, 0, 0.013f, 0, 1),
                         grp(LP_CIP, LFN_SINYAL, LL_SIRA, 5, 0.80f, 0.95f, 0.012f, 0, 90, 0.013f, 0, 1)}; }},
        {"Ok (V)", "İçe bakan V far, köşede projektör, kollarda LED", [](LampSpec& s) {
             lampDefaultShape(s, LF_OK); s.shape[LS_UZUNLUK] = 0.48f; s.shape[LS_YUKSEKLIK] = 0.20f; s.shape[LS_GEN_IC] = 0.065f; s.shape[LS_GEN_DIS] = 0.05f;
             s.sweep = 0.18f; s.vcurv = 1.0f; s.depth = 0.22f; s.finish = LFI_SIYAH; s.led = LLED_SOGUK;
             s.groups = {grp(LP_PROJEKTOR, LFN_KISA, LL_SIRA, 1, 0.5f, 0.5f, 0.024f, 0, 0, 0.013f, 0, 1),
                         grp(LP_LED_NOKTA, LFN_DRL, LL_SIRA, 16, 0.05f, 0.95f, 0.003f, 0.6f), grp(LP_CIP, LFN_SINYAL, LL_SIRA, 4, 0.02f, 0.18f, 0.009f, -0.4f)};
             s.groups[0].layout = LL_TEK; }},
        {"Hiper kama", "Alçak burun için dar, dışa doğru yükselen far: iki projektör ve ışık çerçevesi", [](LampSpec& s) {
             lampDefaultShape(s, LF_CAPRAZ); s.shape[LS_UZUNLUK] = 0.50f; s.shape[LS_ACI] = -16; s.shape[LS_GEN_IC] = 0.135f; s.shape[LS_GEN_DIS] = 0.060f;
             s.shape[LS_UC_IC_EGIM] = -0.5f; s.shape[LS_UC_DIS_EGIM] = 0.7f; s.shape[LS_UC_YUVARLAK] = 0.25f;
             s.sweep = 0.22f; s.vcurv = 1.2f; s.depth = 0.22f; s.finish = LFI_SIYAH; s.led = LLED_SOGUK;
             s.groups = {grp(LP_PROJEKTOR, LFN_KISA_UZUN, LL_SIRA, 2, 0.16f, 0.50f, 0.034f, 0.05f, 0, 0.013f, 0, 1),
                         grp(LP_SERIT, LFN_DRL, LL_KENAR, 1, 0.05f, 0.62f, 0.008f, 0, 0, 0.014f),
                         grp(LP_BICAK, LFN_DRL, LL_SIRA, 2, 0.66f, 0.92f, 0.036f, 0, 62, 0.013f, 0, 0)}; }},
        {"Uzun GT", "Çamurluğun üstüne uzanan ince far, tek projektör ve altta ışık çizgisi", [](LampSpec& s) {
             lampDefaultShape(s, LF_DAMLA); s.shape[LS_UZUNLUK] = 0.62f; s.shape[LS_GEN_IC] = 0.150f; s.shape[LS_GEN_DIS] = 0.050f; s.shape[LS_EGIM] = 0.045f; s.shape[LS_UC_YUVARLAK] = 0.75f; s.shape[LS_INCELME] = 1.2f;
             s.sweep = 0.20f; s.vcurv = 1.1f; s.depth = 0.22f; s.finish = LFI_GUNMETAL; s.led = LLED_SOGUK;
             s.groups = {grp(LP_PROJEKTOR, LFN_KISA_UZUN, LL_SIRA, 1, 0.20f, 0.20f, 0.044f, 0.05f, 0, 0.013f, 0, 2),
                         grp(LP_SERIT, LFN_DRL, LL_KENAR, 1, 0.02f, 0.58f, 0.008f, 0, 0, 0.014f),
                         grp(LP_HUCRE, LFN_UZUN, LL_SIRA, 3, 0.42f, 0.64f, 0.014f), grp(LP_CIP, LFN_SINYAL, LL_SIRA, 5, 0.70f, 0.90f, 0.007f)};
             s.groups[0].layout = LL_TEK; }},
        {"Cam kapaklı klasik", "Çamurluğa gömülü yuvarlak far, üstünde damla cam kapak", [](LampSpec& s) {
             lampDefaultShape(s, LF_DAMLA); s.shape[LS_UZUNLUK] = 0.330f; s.shape[LS_GEN_IC] = 0.200f; s.shape[LS_GEN_DIS] = 0.140f; s.shape[LS_EGIM] = 0.010f; s.shape[LS_UC_YUVARLAK] = 1.0f; s.shape[LS_INCELME] = 0.8f;
             s.sweep = 0.10f; s.vcurv = 1.5f; s.depth = 0.20f; s.finish = LFI_KOYU_KROM; s.led = LLED_SICAK;
             s.groups = {grp(LP_CANAK, LFN_KISA_UZUN, LL_SIRA, 1, 0.42f, 0.42f, 0.070f, 0, 0, 0.013f, 0, 2)}; s.groups[0].layout = LL_TEK; }},
        {"C çerçeveli", "Köşeli geniş far, C biçimli gündüz ışığı içinde projektör", [](LampSpec& s) {
             lampDefaultShape(s, LF_KOSELI); s.shape[LS_UZUNLUK] = 0.46f; s.shape[LS_YUKSEKLIK] = 0.150f; s.shape[LS_GEN_DIS] = 0.115f; s.shape[LS_KOSE] = 0.018f; s.shape[LS_KENAR_SAYISI] = 4; s.shape[LS_YATIK] = 0.18f; s.shape[LS_EGIM] = 0.04f;
             s.sweep = 0.17f; s.vcurv = 0.9f; s.depth = 0.22f; s.finish = LFI_SIYAH; s.led = LLED_SOGUK;
             s.groups = {grp(LP_PROJEKTOR, LFN_KISA, LL_SIRA, 1, 0.26f, 0.26f, 0.046f, 0, 0, 0.013f, 0, 2), grp(LP_SERIT, LFN_DRL, LL_KENAR, 1, 0.50f, 1.0f, 0.010f, 0, 0, 0.015f),
                         grp(LP_CANAK, LFN_UZUN, LL_SIRA, 1, 0.58f, 0.58f, 0.034f, 0, 0, 0.013f, 0, 0), grp(LP_CIP, LFN_SINYAL, LL_SIRA, 4, 0.76f, 0.92f, 0.010f, 0, 0, 0.013f, 0, 1)};
             s.groups[0].layout = LL_TEK; s.groups[2].layout = LL_TEK; }},
    };
    return T;
}
}  // namespace
int lampTemplateCount() { return int(templates().size()); }
const char* lampTemplateName(int i) { return templates()[std::max(0, std::min(lampTemplateCount() - 1, i))].name; }
const char* lampTemplateDesc(int i) { return templates()[std::max(0, std::min(lampTemplateCount() - 1, i))].desc; }
LampSpec lampTemplate(int i) {
    LampSpec s;
    const auto& t = templates()[std::max(0, std::min(lampTemplateCount() - 1, i))];
    t.make(s);
    s.seed = 0;
    // the recipe name: the template name without its "(...)" note, cut on a whole UTF-8 letter
    std::string n = t.name;
    size_t par = n.find(" (");
    if (par != std::string::npos) n = n.substr(0, par);
    if (n.size() > sizeof(s.name) - 1) {
        size_t k = sizeof(s.name) - 1;
        while (k > 0 && (uint8_t(n[k]) & 0xC0) == 0x80) --k;
        n = n.substr(0, k);
    }
    std::snprintf(s.name, sizeof(s.name), "%s", n.c_str());
    return s;
}

// ================================================================== .vfar
static uint16_t crc16(const uint8_t* d, size_t n) {
    uint16_t c = 0xFFFF;
    for (size_t i = 0; i < n; ++i) { c ^= uint16_t(d[i]) << 8; for (int k = 0; k < 8; ++k) c = (c & 0x8000) ? uint16_t((c << 1) ^ 0x1021) : uint16_t(c << 1); }
    return c;
}
std::vector<uint8_t> saveLamp(const LampSpec& s) {
    ByteWriter w;
    w.u8('V'); w.u8('F'); w.u8('A'); w.u8('R'); w.u8(1);
    w.u8(uint8_t(s.family));
    int n; const int* ps = lampFamilyParams(s.family, &n);
    w.u8(uint8_t(n));
    for (int i = 0; i < n; ++i) { w.u8(uint8_t(ps[i])); w.f32(s.shape[ps[i]]); }
    w.f32(s.scale); w.f32(s.sweep); w.f32(s.vcurv); w.f32(s.depth); w.f32(s.frit);
    w.u8(uint8_t((s.finish & 15) | ((s.bezel & 15) << 4))); w.u8(uint8_t((s.led & 15) | ((s.tint & 15) << 4))); w.u32(s.seed);
    w.u8(uint8_t(s.family == LF_SERBEST ? s.points.size() : 0));
    if (s.family == LF_SERBEST)
        for (auto& L : s.points) { w.u16(uint16_t(L.size())); for (auto& p : L) { w.f32(p[0]); w.f32(p[1]); } }
    w.u8(uint8_t(std::min<size_t>(s.groups.size(), 255)));
    for (size_t i = 0; i < std::min<size_t>(s.groups.size(), 255); ++i) {
        const LampGroup& g = s.groups[i];
        w.u8(uint8_t(g.type)); w.u8(uint8_t(g.func)); w.u8(uint8_t(g.layout)); w.u8(uint8_t(std::min(255, g.count))); w.u8(uint8_t(g.rows));
        w.u8(uint8_t(g.style)); w.u8(uint8_t(g.pod));
        w.f32(g.start); w.f32(g.end); w.f32(g.offset); w.f32(g.size); w.f32(g.angle); w.f32(g.inset);
    }
    w.str(s.name);
    uint16_t c = crc16(w.b.data(), w.b.size());
    w.u16(c);
    return w.b;
}
bool loadLamp(const uint8_t* data, size_t size, LampSpec& out, std::string* err) {
    if (size < 8 || std::memcmp(data, "VFAR", 4) != 0) { if (err) *err = "VFAR değil"; return false; }
    if (crc16(data, size - 2) != uint16_t(data[size - 2] | (data[size - 1] << 8))) { if (err) *err = "dosya bozuk"; return false; }
    ByteReader r(data, size - 2); r.i = 4;
    int ver = r.u8(); if (ver != 1) { if (err) *err = "sürüm"; return false; }
    LampSpec s;
    s.family = r.u8(); if (s.family >= LF_COUNT) { if (err) *err = "aile"; return false; }
    lampDefaultShape(s, s.family); s.points.clear();
    int n = r.u8();
    for (int i = 0; i < n; ++i) { int p = r.u8(); float v = r.f32(); if (p < LS_COUNT) s.shape[p] = v; }
    s.scale = r.f32(); s.sweep = r.f32(); s.vcurv = r.f32(); s.depth = r.f32(); s.frit = r.f32();
    { const int b = r.u8(); s.finish = b & 15; s.bezel = b >> 4; } { const int b = r.u8(); s.led = b & 15; s.tint = b >> 4; } s.seed = r.u32();
    if (s.finish >= LFI_COUNT) s.finish = LFI_GUNMETAL; if (s.bezel >= LBZ_COUNT) s.bezel = LBZ_DUZ; if (s.led >= LLED_COUNT) s.led = LLED_NOTR; if (s.tint >= LTN_COUNT) s.tint = LTN_SEFFAF;
    int np = r.u8();
    for (int k = 0; k < np; ++k) { int c = r.u16(); std::vector<P2> L; for (int i = 0; i < c; ++i) { float a = r.f32(), b = r.f32(); L.push_back({a, b}); } s.points.push_back(L); }
    if (s.family == LF_SERBEST && s.points.empty()) lampDefaultShape(s, LF_SERBEST);
    int ng = r.u8();
    for (int i = 0; i < ng; ++i) {
        LampGroup g; g.type = r.u8(); g.func = r.u8(); g.layout = r.u8(); g.count = r.u8(); g.rows = r.u8(); g.style = r.u8(); g.pod = r.u8();
        g.start = r.f32(); g.end = r.f32(); g.offset = r.f32(); g.size = r.f32(); g.angle = r.f32(); g.inset = r.f32();
        if (g.type < LP_COUNT) s.groups.push_back(g);
    }
    std::string nm = r.str();
    std::snprintf(s.name, sizeof(s.name), "%s", nm.c_str());
    if (r.bad) { if (err) *err = "dosya kısa"; return false; }
    out = s;
    return true;
}
bool saveLampFile(const LampSpec& s, const char* path) {
    auto b = saveLamp(s);
    FILE* f = std::fopen(path, "wb"); if (!f) return false;
    bool ok = std::fwrite(b.data(), 1, b.size(), f) == b.size();
    std::fclose(f);
    return ok;
}
bool loadLampFile(const char* path, LampSpec& out, std::string* err) {
    FILE* f = std::fopen(path, "rb"); if (!f) { if (err) *err = "açılamadı"; return false; }
    std::vector<uint8_t> b; uint8_t buf[4096]; size_t k;
    while ((k = std::fread(buf, 1, sizeof(buf), f)) > 0) b.insert(b.end(), buf, buf + k);
    std::fclose(f);
    return loadLamp(b.data(), b.size(), out, err);
}

}  // namespace vg
