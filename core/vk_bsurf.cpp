// vk_bsurf.cpp - analytic car body surface and proportion solver, see vk_bsurf.h.
// Faithful port of tools/blender_gen/{archetypes,proportions,body_surface}.py. Expressions keep the Python /
// numpy operation order so results agree to rounding; comments name the Python source where it helps.
#include "vk_bsurf.h"
#include <cstring>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <limits>
#include <stdexcept>

namespace vg::gen {

namespace {

constexpr double kPi = 3.14159265358979323846;

// numpy power with a scalar exponent: ndarray ** 2 is square(), ** 0.5 is sqrt(), anything else pow().
inline double npow(double x, double p) {
    if (p == 2.0) return x * x;
    if (p == 0.5) return std::sqrt(x);
    return std::pow(x, p);
}
// np.clip(v, lo, hi) == minimum(maximum(v, lo), hi)
inline double npclip(double v, double lo, double hi) { return std::min(std::max(v, lo), hi); }
// proportions.clamp: lo wins if v < lo, even when lo > hi
inline double clamp_py(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double radians(double x) { return x * (kPi / 180.0); }  // math.radians
inline double degrees(double x) { return x * (180.0 / kPi); }  // math.degrees

// body_surface.arclen for 2D polylines
std::vector<double> arclen2(const std::vector<double>& a, const std::vector<double>& b) {
    std::vector<double> s(a.size());
    if (a.empty()) return s;
    s[0] = 0.0;
    for (std::size_t i = 1; i < a.size(); ++i) {
        double dx = a[i] - a[i - 1], dy = b[i] - b[i - 1];
        s[i] = s[i - 1] + std::sqrt(dx * dx + dy * dy);
    }
    return s;
}
std::vector<double> arclen3(const std::vector<Vec3>& p) {
    std::vector<double> s(p.size());
    if (p.empty()) return s;
    s[0] = 0.0;
    for (std::size_t i = 1; i < p.size(); ++i) {
        double dx = p[i].x - p[i - 1].x, dy = p[i].y - p[i - 1].y, dz = p[i].z - p[i - 1].z;
        s[i] = s[i - 1] + std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    return s;
}

// np.gradient(f, x) with edge_order=1 and coordinate array x
std::vector<double> np_gradient(const std::vector<double>& f, const std::vector<double>& x) {
    const std::size_t n = f.size();
    std::vector<double> out(n);
    std::vector<double> dx(n - 1);
    for (std::size_t i = 0; i + 1 < n; ++i) dx[i] = x[i + 1] - x[i];
    bool uniform = true;
    for (std::size_t i = 1; i < dx.size(); ++i)
        if (dx[i] != dx[0]) {
            uniform = false;
            break;
        }
    if (uniform) {
        for (std::size_t i = 1; i + 1 < n; ++i) out[i] = (f[i + 1] - f[i - 1]) / (2.0 * dx[0]);
        out[0] = (f[1] - f[0]) / dx[0];
        out[n - 1] = (f[n - 1] - f[n - 2]) / dx[0];
    } else {
        for (std::size_t i = 1; i + 1 < n; ++i) {
            double dx1 = dx[i - 1], dx2 = dx[i];
            double a = -(dx2) / (dx1 * (dx1 + dx2));
            double b = (dx2 - dx1) / (dx1 * dx2);
            double c = dx1 / (dx2 * (dx1 + dx2));
            out[i] = a * f[i - 1] + b * f[i] + c * f[i + 1];
        }
        out[0] = (f[1] - f[0]) / dx[0];
        out[n - 1] = (f[n - 1] - f[n - 2]) / dx[n - 2];
    }
    return out;
}

std::string fmt(const char* f, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, f);
    std::vsnprintf(buf, sizeof(buf), f, ap);
    va_end(ap);
    return buf;
}

// cache keys: Python round(float(z), 7) / round(float(phi), 8)
// The exact number is the key. With a rounded one, two positions a hair apart shared the value of whichever thread came
// first, and the same recipe gave cars that differed in the last digits from run to run.
inline int64_t keyOf(double z) { z += 0.0; int64_t k; std::memcpy(&k, &z, sizeof k); return k; }

}  // namespace

// ============================================================================================ archetypes
const Archetype ARCHETYPES[ARCHETYPE_COUNT] = {
    // 0: Sferza - mid-engine super GT
    {"sferza", "Sferza", "Orta motorlu s\xC3\xBCper GT", 2, "supercar",
     4.56, 1.95, 1.17, 2.67, 0.96,
     0.340, 0.355, 0.255, 0.305, 0.258, 0.270,
     0.026, 0.028, 0.012, 0.012,
     0.115, 0.38, 0.56, 0.75, 0.74, 0.82,
     0.83, 0.78, 0.24, 0.24,
     0.86, 0.62, 1.02, 0.67, 0.042,
     0.81, 0.85, 0.28, 0.18,
     0.036, 0.056, 0.034, 0.072, 0.048, 0.0,
     false,
     {0.04f, 0.34f, 0.26f}, {0.44f, 0.23f, 0.11f}, {0.94f, 0.72f, 0.05f},
     0, {9, 1, 1, 1, 4, 3, 2, 1}},
    // 1: Gemma - compact 5-door hot hatch
    {"gemma", "Gemma", "Kompakt spor hatchback", 4, "hatch",
     4.12, 1.80, 1.445, 2.60, 0.80,
     0.327, 0.327, 0.225, 0.225, 0.235, 0.235,
     0.032, 0.032, 0.014, 0.014,
     0.155, 0.56, 0.75, 0.91, 0.90, 0.97,
     0.98, 0.95, 0.25, 0.30,
     0.76, 1.38, 0.56, 0.72, 0.044,
     0.85, 0.86, 0.22, 0.16,
     0.024, 0.028, 0.014, 0.058, 0.034, 0.0,
     false,
     {0.72f, 0.10f, 0.08f}, {0.08f, 0.08f, 0.09f}, {0.78f, 0.06f, 0.05f},
     1, {5, 1, 0, 0, 0, 0, 4, 0}},
    // 2: Ondina - compact crossover SUV
    {"ondina", "Ondina", "Kompakt crossover SUV", 4, "suv",
     4.33, 1.84, 1.575, 2.66, 0.86,
     0.348, 0.348, 0.235, 0.235, 0.245, 0.245,
     0.048, 0.048, 0.015, 0.015,
     0.195, 0.66, 0.88, 1.02, 1.00, 1.07,
     1.08, 1.05, 0.30, 0.34,
     0.78, 1.46, 0.58, 0.70, 0.046,
     0.86, 0.86, 0.22, 0.16,
     0.028, 0.032, 0.014, 0.062, 0.036, 0.25,
     true,
     {0.14f, 0.34f, 0.58f}, {0.12f, 0.12f, 0.14f}, {0.16f, 0.17f, 0.19f},
     2, {7, 0, 0, 0, 1, 0, 4, 0}},
    // 3: Lucerna - E-segment executive sport sedan
    {"lucerna", "Lucerna", "E segment spor i\xC5\x9F sedan\xC4\xB1", 4, "sedan",
     4.92, 1.89, 1.430, 2.92, 0.92,
     0.347, 0.347, 0.245, 0.255, 0.256, 0.256,
     0.034, 0.034, 0.014, 0.014,
     0.150, 0.55, 0.74, 0.92, 0.91, 0.97,
     0.99, 0.95, 0.25, 0.42,
     0.84, 1.12, 0.86, 0.70, 0.048,
     0.82, 0.83, 0.24, 0.18,
     0.030, 0.036, 0.018, 0.065, 0.038, 0.0,
     false,
     {0.18f, 0.20f, 0.23f}, {0.42f, 0.22f, 0.11f}, {0.14f, 0.15f, 0.16f},
     3, {6, 0, 2, 2, 0, 0, 0, 0}},
    // 4: Solenne - F-segment luxury fastback
    {"solenne", "Solenne", "F segment l\xC3\xBCks fastback GT", 4, "fastback",
     5.08, 1.93, 1.405, 3.02, 0.94,
     0.355, 0.355, 0.255, 0.275, 0.266, 0.266,
     0.030, 0.030, 0.013, 0.013,
     0.145, 0.52, 0.72, 0.90, 0.89, 0.96,
     0.98, 0.93, 0.24, 0.48,
     0.86, 0.94, 1.12, 0.69, 0.046,
     0.82, 0.84, 0.26, 0.20,
     0.034, 0.044, 0.024, 0.068, 0.042, 0.0,
     false,
     {0.06f, 0.09f, 0.18f}, {0.76f, 0.70f, 0.60f}, {0.55f, 0.42f, 0.24f},
     4, {10, 0, 2, 2, 1, 0, 1, 0}},
    // 5: Sovrana - G-segment flagship sedan
    {"sovrana", "Sovrana", "G segment amiral gemisi sedan", 4, "sedan",
     5.30, 1.95, 1.490, 3.18, 0.96,
     0.365, 0.365, 0.255, 0.265, 0.270, 0.270,
     0.036, 0.036, 0.015, 0.015,
     0.155, 0.62, 0.84, 0.97, 0.96, 1.00,
     1.02, 0.98, 0.26, 0.48,
     0.82, 1.32, 0.82, 0.72, 0.046,
     0.85, 0.86, 0.20, 0.16,
     0.026, 0.030, 0.012, 0.064, 0.038, 0.0,
     false,
     {0.04f, 0.04f, 0.05f}, {0.74f, 0.68f, 0.58f}, {0.18f, 0.18f, 0.20f},
     5, {7, 2, 2, 2, 0, 0, 0, 0}},
    // 6: Rocca - midsize athletic SUV
    {"rocca", "Rocca", "Orta boy atletik SUV", 4, "suv",
     4.72, 1.92, 1.700, 2.85, 0.91,
     0.380, 0.380, 0.255, 0.255, 0.262, 0.262,
     0.056, 0.056, 0.016, 0.016,
     0.220, 0.74, 0.98, 1.11, 1.08, 1.14,
     1.15, 1.12, 0.34, 0.38,
     0.82, 1.62, 0.56, 0.69, 0.048,
     0.86, 0.85, 0.22, 0.16,
     0.032, 0.036, 0.014, 0.064, 0.038, 0.35,
     true,
     {0.36f, 0.33f, 0.27f}, {0.10f, 0.10f, 0.11f}, {0.72f, 0.06f, 0.04f},
     6, {8, 1, 0, 0, 0, 0, 4, 3}},
    // 7: Corteo - 4x4 overland off-roader
    {"corteo", "Corteo", "4x4 Overland arazi SUV", 4, "offroad",
     4.78, 1.94, 1.865, 2.88, 0.86,
     0.405, 0.405, 0.275, 0.275, 0.242, 0.242,
     0.082, 0.082, 0.014, 0.014,
     0.285, 0.86, 1.10, 1.18, 1.16, 1.18,
     1.19, 1.18, 0.42, 0.36,
     0.52, 2.16, 0.26, 0.77, 0.032,
     0.91, 0.92, 0.12, 0.10,
     0.046, 0.046, 0.006, 0.052, 0.036, 0.55,
     true,
     {0.28f, 0.32f, 0.25f}, {0.34f, 0.20f, 0.11f}, {0.14f, 0.15f, 0.16f},
     7, {0, 5, 4, 4, 5, 4, 0, 3}},
    // 8: Ruvera (id "strale" kept for old files) - front-engine fastback / muscle GT coupe
    {"strale", "Ruvera", "\xC3\x96nden motorlu Fastback / Muscle GT", 2, "fastback_gt",
     4.76, 1.92, 1.368, 2.82, 0.94,
     0.345, 0.350, 0.255, 0.285, 0.250, 0.254,
     0.030, 0.032, 0.013, 0.013,
     0.140, 0.54, 0.76, 0.89, 0.88, 0.95,
     0.97, 0.93, 0.25, 0.54,
     0.78, 0.74, 1.12, 0.73, 0.044,
     0.89, 0.88, 0.18, 0.14,
     0.036, 0.052, 0.028, 0.066, 0.042, 0.0,
     false,
     {0.58f, 0.04f, 0.04f}, {0.07f, 0.07f, 0.08f}, {0.76f, 0.05f, 0.04f},
     8, {1, 3, 3, 1, 2, 2, 1, 2}},
};

// Styles no archetype has. Proportions from public dimensions of the class, not from any one car.
static const Archetype kRearEngine =
    {"arka_motorlu", "Arka motorlu", "Arka motorlu spor coup\xC3\xA9", 2, "rear_engine",
     4.50, 1.86, 1.295, 2.46, 0.99,
     0.342, 0.356, 0.250, 0.305, 0.258, 0.266,
     0.028, 0.030, 0.012, 0.012,
     0.125, 0.50, 0.64, 0.86, 0.845, 0.90,
     0.89, 0.755, 0.25, 0.42,
     0.76, 0.66, 1.20, 0.72, 0.050,
     0.80, 0.82, 0.30, 0.22,
     0.034, 0.056, 0.026, 0.066, 0.046, 0.0,
     false, {0.5f, 0.5f, 0.5f}, {0.08f, 0.08f, 0.09f}, {0.72f, 0.06f, 0.05f}, 0, {0, 0, 1, 1, 0, 0, 0, 1}};
static const Archetype kWagon =
    {"station", "Station wagon", "Uzun tavanl\xC4\xB1 aile arac\xC4\xB1", 4, "wagon",
     4.78, 1.85, 1.455, 2.84, 0.90,
     0.340, 0.340, 0.235, 0.235, 0.248, 0.248,
     0.034, 0.034, 0.014, 0.014,
     0.150, 0.56, 0.75, 0.92, 0.91, 0.97,
     0.99, 0.96, 0.27, 0.42,
     0.82, 2.06, 0.40, 0.72, 0.044,
     0.83, 0.85, 0.24, 0.16,
     0.026, 0.030, 0.016, 0.062, 0.036, 0.0,
     false, {0.5f, 0.5f, 0.5f}, {0.08f, 0.08f, 0.09f}, {0.2f, 0.2f, 0.2f}, 3, {6, 0, 2, 2, 0, 0, 0, 0}};
static const Archetype kVan =
    {"minibus", "Minib\xC3\xBCs", "Tek hacimli yolcu minib\xC3\xBCs\xC3\xBC", 4, "van",
     4.90, 1.90, 1.970, 3.00, 0.92,
     0.342, 0.342, 0.225, 0.225, 0.225, 0.225,
     0.042, 0.042, 0.014, 0.014,
     0.210, 0.62, 0.98, 1.14, 1.12, 1.15,
     1.16, 1.13, 0.32, -0.42,
     0.84, 3.10, 0.22, 0.86, 0.040,
     0.90, 0.95, 0.24, 0.08,
     0.016, 0.016, 0.008, 0.052, 0.036, 0.15,
     false, {0.5f, 0.5f, 0.5f}, {0.12f, 0.12f, 0.13f}, {0.2f, 0.2f, 0.2f}, 3, {7, 0, 0, 0, 0, 0, 0, 3}};
static const Archetype kPickup =
    {"pikap", "Pikap", "\xC3\x87ift kabinli pikap", 4, "pickup",
     5.36, 1.92, 1.850, 3.26, 0.90,
     0.388, 0.388, 0.265, 0.265, 0.235, 0.235,
     0.075, 0.075, 0.014, 0.014,
     0.300, 0.84, 1.10, 1.20, 1.17, 1.20,
     1.21, 1.20, 0.50, 0.44,
     0.72, 1.30, 0.20, 0.80, 0.034,
     0.90, 0.94, 0.16, 0.08,
     0.040, 0.040, 0.006, 0.052, 0.036, 0.45,
     true, {0.5f, 0.5f, 0.5f}, {0.12f, 0.12f, 0.13f}, {0.2f, 0.2f, 0.2f}, 7, {0, 5, 4, 4, 5, 0, 0, 3}};

const Archetype& style_template(BodyStyle s, int* donor) {
    auto give = [&](const Archetype& a, int d) -> const Archetype& {
        if (donor) *donor = d;
        return a;
    };
    switch (s) {
        case BodyStyle::sedan: return give(ARCHETYPES[3], 3);
        case BodyStyle::fastback: return give(ARCHETYPES[4], 4);
        case BodyStyle::fastback_gt: return give(ARCHETYPES[8], 8);
        case BodyStyle::supercar: return give(ARCHETYPES[0], 0);
        case BodyStyle::hatch: return give(ARCHETYPES[1], 1);
        case BodyStyle::suv: return give(ARCHETYPES[2], 2);
        case BodyStyle::offroad: return give(ARCHETYPES[7], 7);
        case BodyStyle::rear_engine: return give(kRearEngine, 8);
        case BodyStyle::wagon: return give(kWagon, 3);
        case BodyStyle::van: return give(kVan, 2);
        case BodyStyle::pickup: return give(kPickup, 7);
    }
    return give(ARCHETYPES[3], 3);
}

const char* body_style_name(BodyStyle s) {
    switch (s) {
        case BodyStyle::sedan: return "sedan";
        case BodyStyle::fastback: return "fastback";
        case BodyStyle::fastback_gt: return "fastback_gt";
        case BodyStyle::supercar: return "supercar";
        case BodyStyle::hatch: return "hatch";
        case BodyStyle::suv: return "suv";
        case BodyStyle::offroad: return "offroad";
        case BodyStyle::rear_engine: return "rear_engine";
        case BodyStyle::wagon: return "wagon";
        case BodyStyle::van: return "van";
        case BodyStyle::pickup: return "pickup";
    }
    return "?";
}

bool body_style_from_name(const std::string& name, BodyStyle& out) {
    static const BodyStyle all[] = {BodyStyle::sedan, BodyStyle::fastback, BodyStyle::fastback_gt, BodyStyle::supercar,
                                    BodyStyle::hatch, BodyStyle::suv, BodyStyle::offroad, BodyStyle::rear_engine,
                                    BodyStyle::wagon, BodyStyle::van, BodyStyle::pickup};
    for (BodyStyle s : all)
        if (name == body_style_name(s)) {
            out = s;
            return true;
        }
    return false;
}

// ============================================================================================ proportions
const StyleWindow& style_window(BodyStyle s) {
    //                                WB_D          L_D         FOH_L           ROH_L           H_D
    //                                W_D           belt_H        ws        bl        tumble    roof_L
    static const StyleWindow sedan = {{3.95, 4.60}, {6.6, 8.1}, {0.165, 0.215}, {0.190, 0.250}, {1.95, 2.30},
                                      {2.55, 2.90}, {0.60, 0.70}, {56, 64}, {58, 70}, {20, 27}, {0.20, 0.30}};
    static const StyleWindow fastback = {{4.00, 4.60}, {6.8, 8.1}, {0.170, 0.210}, {0.195, 0.240}, {1.90, 2.15},
                                         {2.60, 2.95}, {0.60, 0.70}, {58, 66}, {66, 76}, {22, 30}, {0.16, 0.24}};
    static const StyleWindow fastback_gt = {{3.70, 4.40}, {6.4, 7.6}, {0.170, 0.225}, {0.190, 0.245}, {1.80, 2.10},
                                            {2.65, 2.95}, {0.62, 0.72}, {58, 66}, {66, 76}, {22, 30}, {0.13, 0.20}};
    static const StyleWindow supercar = {{3.60, 4.10}, {6.0, 7.0}, {0.180, 0.230}, {0.190, 0.250}, {1.60, 1.85},
                                         {2.75, 3.05}, {0.62, 0.72}, {64, 72}, {68, 80}, {28, 36}, {0.11, 0.17}};
    static const StyleWindow hatch = {{3.80, 4.35}, {5.8, 7.2}, {0.170, 0.215}, {0.150, 0.225}, {2.05, 2.35},
                                      {2.60, 2.85}, {0.60, 0.68}, {55, 62}, {30, 52}, {18, 25}, {0.30, 0.40}};
    static const StyleWindow suv = {{3.45, 4.00}, {5.9, 7.0}, {0.180, 0.220}, {0.190, 0.240}, {2.20, 2.55},
                                    {2.45, 2.80}, {0.60, 0.68}, {52, 60}, {28, 48}, {16, 23}, {0.32, 0.42}};
    static const StyleWindow offroad = {{3.30, 3.70}, {5.5, 6.2}, {0.160, 0.200}, {0.180, 0.230}, {2.20, 2.50},
                                        {2.30, 2.60}, {0.60, 0.68}, {30, 48}, {6, 22}, {8, 16}, {0.38, 0.48}};
    static const StyleWindow rear_engine = {{3.35, 3.90}, {6.0, 7.0}, {0.195, 0.235}, {0.215, 0.265}, {1.80, 2.05},
                                            {2.55, 2.95}, {0.62, 0.72}, {56, 66}, {66, 76}, {22, 32}, {0.11, 0.19}};
    static const StyleWindow wagon = {{3.95, 4.60}, {6.5, 7.8}, {0.170, 0.215}, {0.190, 0.245}, {1.95, 2.35},
                                      {2.55, 2.90}, {0.59, 0.69}, {55, 64}, {20, 48}, {17, 26}, {0.36, 0.50}};
    static const StyleWindow van = {{3.40, 4.90}, {6.2, 8.2}, {0.165, 0.260}, {0.170, 0.260}, {2.55, 3.15},
                                    {2.45, 3.00}, {0.52, 0.62}, {36, 56}, {6, 24}, {6, 15}, {0.50, 0.74}};
    static const StyleWindow pickup = {{3.90, 4.60}, {6.3, 7.4}, {0.150, 0.195}, {0.195, 0.260}, {2.15, 2.50},
                                       {2.25, 2.65}, {0.58, 0.68}, {40, 56}, {6, 24}, {8, 17}, {0.20, 0.32}};
    switch (s) {
        case BodyStyle::rear_engine: return rear_engine;
        case BodyStyle::wagon: return wagon;
        case BodyStyle::van: return van;
        case BodyStyle::pickup: return pickup;
        case BodyStyle::sedan: return sedan;
        case BodyStyle::fastback: return fastback;
        case BodyStyle::fastback_gt: return fastback_gt;
        case BodyStyle::supercar: return supercar;
        case BodyStyle::hatch: return hatch;
        case BodyStyle::suv: return suv;
        case BodyStyle::offroad: return offroad;
    }
    return sedan;
}

Design resolve(const Archetype& cfg, const Tune& tune) {
    Design d;
    std::vector<std::string>& notes = d.notes;
    BodyStyle st;
    if (!body_style_from_name(cfg.body_style, st)) throw std::invalid_argument("unknown body_style");
    using BS = BodyStyle;
    const bool van = st == BS::van, pick = st == BS::pickup, reng = st == BS::rear_engine;
    const bool sup = st == BS::supercar, off = st == BS::offroad || pick, suv = st == BS::suv;
    const bool fb = st == BS::fastback || st == BS::fastback_gt || reng;
    StyleWindow S = style_window(st);
    const double sweep = clamp_py(tune.roofline, -1.0, 1.0);
    const bool live = tune.free_nose;    // a recipe (not the Python reference): the style leaves more room
    if (live) {
        S.ws[0] -= van ? 4.0 : sup ? 6.0 : 9.0;
        if (st == BS::hatch) { S.roof_L[1] = 0.50; S.bl[0] = 22.0; }
        if (st == BS::wagon || suv) { S.roof_L[1] += 0.06; S.bl[0] -= 6.0; }
        if (st == BS::sedan) { S.roof_L[1] += 0.03; S.bl[0] -= 8.0; }
        if (van) { S.bl[0] = 4.0; S.tumble[0] = 4.0; S.roof_L[1] = 0.80; }
        if (pick) { S.bl[0] = 3.0; S.roof_L[1] = 0.36; }
        if (st == BS::fastback_gt) { S.WB_D[0] = 3.55; S.W_D[0] = 2.42; S.H_D[0] = 1.72; S.L_D[0] = 6.1; S.L_D[1] = 7.9; }
        if (st == BS::offroad) { S.WB_D[0] = 2.85; S.L_D[0] = 4.45; S.W_D[0] = 2.12; S.H_D[1] = 2.72; S.ws[0] = 11.0; S.bl[0] = 2.0; S.tumble[0] = 5.0; S.FOH_L[0] = 0.135; S.ROH_L[0] = 0.15; S.roof_L[1] = 0.62; }
    }
    if (tune.exact)
        for (double* w : {S.WB_D, S.L_D, S.FOH_L, S.ROH_L, S.H_D, S.W_D, S.belt_H, S.roof_L}) { w[0] = -50.0; w[1] = 50.0; }
    if (tune.exact) for (double* w : {S.ws, S.bl, S.tumble}) { w[0] = 2.0; w[1] = 82.0; }
    const bool gate_style = st == BS::hatch || suv || st == BS::offroad || st == BS::wagon || van;
    if (sweep > 0 && !pick) {   // towards a fastback: a flatter rear screen under a shorter roof
        S.bl[1] += sweep * std::max(0.0, (gate_style ? 68.0 : 77.0) - S.bl[1]);
        S.roof_L[0] += sweep * std::min(0.0, (gate_style ? 0.22 : 0.13) - S.roof_L[0]);
    } else if (sweep < 0 && !pick) {   // towards a notchback: a steeper screen under a longer roof
        S.bl[0] -= -sweep * std::max(0.0, S.bl[0] - (gate_style ? 10.0 : 34.0));
        S.roof_L[1] += -sweep * 0.08;
    }

    auto fit = [&](const char* name, double v, double lo, double hi) {
        double w = clamp_py(v, lo, hi);
        if (std::fabs(w - v) > 1e-6) notes.push_back(fmt("%s: %.3f -> %.3f", name, v, w));
        return w;
    };

    const double rf = cfg.tyre_r_f, rr = cfg.tyre_r_r;
    const double D = 2.0 * std::max(rf, rr);
    d.slug = cfg.slug;
    d.name = cfg.name;
    d.style = body_style_name(st);
    d.doors = cfg.doors;
    d.D = D;
    d.rf = rf;
    d.rr = rr;
    d.twf = cfg.tyre_w_f;
    d.twr = cfg.tyre_w_r;
    d.rimf = cfg.rim_r_f;
    d.rimr = cfg.rim_r_r;
    d.cladding = cfg.cladding; d.blind = cfg.blind;
    d.arch_trap = cfg.arch_trap;

    // ---- 1. footprint
    double WB = fit("WB", cfg.WB, S.WB_D[0] * D, S.WB_D[1] * D);
    double L = fit("L", cfg.L, S.L_D[0] * D, S.L_D[1] * D);
    double FOH = fit("FOH", cfg.FOH, S.FOH_L[0] * L, S.FOH_L[1] * L);
    double ROH = fit("ROH", L - WB - FOH, S.ROH_L[0] * L, S.ROH_L[1] * L);
    const double gap_hi = off ? 0.13 * D / 0.7 : 0.075 * D / 0.7;
    double gap_f = clamp_py(cfg.arch_gap_f, 0.022 * D / 0.7, gap_hi);
    double gap_r = clamp_py(cfg.arch_gap_r, 0.022 * D / 0.7, gap_hi);
    double Raf = rf + gap_f, Rar = rr + gap_r;
    const double ends = tune.exact && off ? 0.18 : 0.24;      // metal between a wheel opening and the end of the car; a short off-roader has little
    FOH = std::max(FOH, Raf + ends);
    ROH = std::max(ROH, Rar + ends);
    L = WB + FOH + ROH;
    d.L = L;
    d.WB = WB;
    d.FOH = FOH;
    d.ROH = ROH;
    d.Raf = Raf;
    d.Rar = Rar;
    d.zF = 0.5 * WB;
    d.zR = -0.5 * WB;
    d.z_nose = d.zF + FOH;
    d.z_tail = d.zR - ROH;

    const double H = fit("H", cfg.H, S.H_D[0] * D, S.H_D[1] * D);
    const double W = fit("W", cfg.W, S.W_D[0] * D, S.W_D[1] * D);
    d.H = H;
    d.W = W;

    // ---- 2. lower body
    d.y_sill = clamp_py(cfg.sill_y, 0.18 * D, 0.45 * D);
    d.flare_f = clamp_py(cfg.flare_f, 0.0, 0.06);
    d.flare_r = clamp_py(cfg.flare_r, 0.0, 0.07);
    d.w_base = 0.5 * W - std::max(d.flare_f, d.flare_r);
    d.waist = clamp_py(cfg.waist_tuck, 0.0, 0.035);
    d.undercut = clamp_py(cfg.undercut, 0.035, 0.075);
    d.r_top = clamp_py(cfg.catwalk, 0.028, 0.050);
    d.y_chin = d.y_sill + (pick ? 0.12 : (suv || off) ? 0.07 : 0.03);
    d.y_tail_bot = clamp_py(cfg.tail_bot_y, d.y_sill + 0.04, 0.45 * H);

    // ---- 3. belt / shoulder / hood heights
    const double belt_lo = S.belt_H[0] * H, belt_hi = S.belt_H[1] * H;
    d.y_belt_f = fit("belt_f", cfg.belt_f_y, belt_lo, belt_hi);
    d.y_belt_r = fit("belt_r", cfg.belt_r_y, d.y_belt_f, std::min(belt_hi + 0.04 * H, d.y_belt_f + 0.09));
    d.d_ledge = !off ? 0.014 : 0.010;
    const double arch_top_f = rf + Raf;
    const double arch_top_r = rr + Rar;
    d.y_hf = clamp_py(cfg.hood_front_y, d.y_chin + 0.30, d.y_belt_f - 0.05);
    d.y_fender_f = std::max(arch_top_f + (sup ? 0.062 : 0.075), std::min(d.y_belt_f - 0.02, d.y_hf + 0.06));
    d.y_fender_r = std::max(arch_top_r + 0.075, d.y_belt_r - 0.03);
    if (!tune.exact && d.y_fender_f > d.y_belt_f - d.d_ledge) {
        notes.push_back("belt_f raised to clear front arch");
        d.y_belt_f = d.y_fender_f + d.d_ledge + 0.01;
        d.y_belt_r = std::max(d.y_belt_r, d.y_belt_f);
    }
    d.y_tt = clamp_py(cfg.deck_tip_y, d.y_tail_bot + 0.30, d.y_belt_r + 0.02);
    d.hood_crown = clamp_py(cfg.roof_crown * 0.95, 0.030, 0.048);
    d.deck_crown = !off ? 0.026 : 0.018;
    d.hood_pow = van ? 2.6 : sup ? 1.55 : off ? 2.4 : suv ? 1.9 : 1.75;
    d.hood_pow *= 1.0 + (tune.nose_drop > 0 ? 0.45 : 0.30) * tune.nose_drop;
    d.hood_dome = sup ? 0.008 : st == BS::fastback_gt ? 0.012 : st == BS::fastback ? 0.009 : off ? 0.010 : 0.007;
    d.crease = off ? 0.10 : suv ? 0.20 : sup ? 0.22 : 0.24;
    d.bumper_step = off ? 0.030 : suv ? 0.022 : sup ? 0.012 : 0.016;

    // ---- 4. greenhouse
    d.is_hatch = gate_style || (fb && !reng);
    d.gate_rear = gate_style || pick;
    d.open_bed = pick;
    if (reng) { d.fender_f = 0.030; d.fender_r = 0.0; }
    d.H_roof = H;
    const double dash = van ? clamp_py(cfg.dash_to_axle, std::max(-0.48, 0.46 - FOH), 0.10)   // the nose keeps room for a bonnet
                             : clamp_py(cfg.dash_to_axle, sup ? (live ? 0.02 : 0.18) : live && st == BS::hatch ? 0.12 : 0.26, 0.72);
    d.z_cowl = d.zF - dash;
    d.y_cowl = d.y_belt_f - (!off ? 0.015 : 0.0);
    const double p = 2.0 + 1.4 * d.arch_trap;
    bool raised = false;
    for (int it = 0; it < 80 && !tune.exact; ++it) {
        const double zA = d.z_cowl, yA = d.y_belt_f - d.d_ledge, Lz = d.z_nose - d.z_cowl;
        double worst = 9.0, at = 0.0;
        for (int k = -20; k <= 20; ++k) {
            const double f = k / 20.0;
            const double za = d.zF + f * Raf;
            const double ya = rf + Raf * std::pow(std::max(0.0, 1.0 - std::pow(std::fabs(f), p)), 1.0 / p);
            const double yh = yA - (yA - d.y_hf) * std::pow(std::max(0.0, za - zA) / Lz, d.hood_pow);
            if (yh - ya < worst) {
                worst = yh - ya;
                at = f;
            }
        }
        if (worst >= (sup ? 0.058 : 0.070)) break;
        if (tune.free_nose && d.hood_pow < (van ? 3.2 : 4.2)) { d.hood_pow += 0.12; continue; }
        raised = true;
        if (at > 0.0 && d.y_hf < d.y_belt_f - 0.10) {
            d.y_hf += 0.01;
        } else {
            d.y_belt_f += 0.01;
            d.y_belt_r = std::max(d.y_belt_r, d.y_belt_f);
        }
    }
    if (raised) {
        notes.push_back(fmt("nose/belt raised over the front arch: y_hf %.2f, belt %.2f", d.y_hf, d.y_belt_f));
        d.y_cowl = d.y_belt_f - (!off ? 0.015 : 0.0);
    }
    const double ws = fit("ws_rake", degrees(std::atan2(cfg.ws_len, std::max(0.2, H - d.y_cowl))), S.ws[0], S.ws[1]);
    d.ws_rake = ws;
    d.z_hdr = d.z_cowl - (H - d.y_cowl) * std::tan(radians(ws));
    const double roof_lo = S.roof_L[0] * L, roof_hi = S.roof_L[1] * L;
    double bl = fit("bl_rake", degrees(std::atan2(cfg.rw_len, std::max(0.2, H - cfg.deck_front_y))), S.bl[0], S.bl[1]);
    double deck_k = 0;
    switch (st) {
        case BS::sedan: deck_k = 0.185; break;
        case BS::fastback: deck_k = 0.085; break;
        case BS::fastback_gt: deck_k = 0.090; break;
        case BS::supercar: deck_k = 0.17; break;
        case BS::hatch: deck_k = 0.021; break;
        case BS::suv: deck_k = 0.020; break;
        case BS::offroad: deck_k = 0.017; break;
        case BS::rear_engine: deck_k = 0.105; break;
        case BS::wagon: deck_k = 0.020; break;
        case BS::van: deck_k = 0.012; break;
        case BS::pickup: deck_k = 0.340; break;
    }
    if (!gate_style && !pick) deck_k += sweep > 0 ? sweep * std::min(0.0, 0.080 - deck_k) : -sweep * std::max(0.0, 0.205 - deck_k);
    if (!gate_style) deck_k += (pick ? 0.045 : 0.035) * clamp_py(tune.deck_len, -1.0, 1.0);
    const double deck = deck_k * L;
    if (sweep > 0 && !pick) bl += sweep * (S.bl[1] - bl);
    if (sweep < 0 && !pick) bl += sweep * (bl - S.bl[0]);
    double y_blb;
    if (pick)
        y_blb = d.y_belt_r - 0.01;
    else if (d.is_hatch && !fb)
        y_blb = d.y_tt + 0.02;
    else if (fb)
        y_blb = d.y_tt + (live && reng ? 0.105 : 0.03);      // the tail of a rear-engine car keeps falling behind the glass
    else
        y_blb = clamp_py(cfg.deck_front_y, d.y_belt_r + 0.0, d.y_belt_r + 0.06);
    const double hb = std::max(0.2, H - y_blb);
    double z_blb = d.z_tail + deck;
    double roof_len = d.z_hdr - z_blb - hb * std::tan(radians(bl));
    if (roof_len < roof_lo || roof_len > roof_hi) {
        const double target = clamp_py(roof_len, roof_lo, roof_hi);
        const double bl_new =
            clamp_py(degrees(std::atan2(std::max(0.0, d.z_hdr - target - z_blb), hb)), S.bl[0], S.bl[1]);
        notes.push_back(fmt("bl_rake: %.1f -> %.1f (roof %.2f -> window)", bl, bl_new, roof_len));
        bl = bl_new;
        roof_len = d.z_hdr - z_blb - hb * std::tan(radians(bl));
    }
    if (roof_len < roof_lo) {
        z_blb = std::max(d.z_tail + 0.04, d.z_hdr - roof_lo - hb * std::tan(radians(bl)));
        roof_len = d.z_hdr - z_blb - hb * std::tan(radians(bl));
        notes.push_back("deck shortened for roof length");
    }
    d.roof_len = roof_len;
    d.bl_rake = bl;
    d.z_rhdr = d.z_hdr - roof_len;
    d.z_blb = z_blb;
    d.y_blb = y_blb;
    d.tumble = fit("tumble", degrees(std::atan(std::max(0.05, 1.0 - cfg.tumblehome) * 1.25)), S.tumble[0], S.tumble[1]);
    d.roof_crown = clamp_py(cfg.roof_crown, 0.025, 0.055);
    d.ws_wrap = !off ? 0.10 : 0.03;
    d.bk_wrap = !off ? 0.08 : 0.045;
    d.gh_taper_f = (sup || fb) ? 0.06 : 0.035;
    d.gh_taper_r = (sup || st == BS::fastback_gt) ? 0.09 : 0.04;

    // ---- 5. plan view and ends
    d.z_fc = d.zF + Raf + 0.05;
    d.z_rc = d.zR - Rar - 0.08;
    double soft = 0;
    switch (st) {
        case BS::supercar: soft = 0.55; break;
        case BS::fastback: soft = 0.50; break;
        case BS::fastback_gt: soft = 0.42; break;
        case BS::sedan: soft = 0.45; break;
        case BS::hatch: soft = 0.45; break;
        case BS::suv: soft = 0.40; break;
        case BS::offroad: soft = 0.22; break;
        case BS::rear_engine: soft = 0.60; break;
        case BS::wagon: soft = 0.42; break;
        case BS::van: soft = 0.34; break;
        case BS::pickup: soft = 0.24; break;
    }
    d.front_face = 1.0 - soft * 0.88;
    d.prow = sup ? 0.010 : st == BS::fastback_gt ? 0.022 : suv ? 0.018 : off ? 0.020 : 0.016;
    d.rear_face = 1.0 - soft * 0.65;
    d.bow_f = clamp_py(cfg.nose_curve * 0.55, 0.04, 0.17);
    d.bow_r = clamp_py(cfg.tail_curve * 0.40, 0.02, d.gate_rear ? 0.05 : 0.10);
    d.taper_f = clamp_py((1.0 - cfg.plan_taper_f) * d.w_base * 0.62, 0.01, 0.10);
    d.taper_r = clamp_py((1.0 - cfg.plan_taper_r) * d.w_base * 0.55, 0.01, 0.09);
    switch (st) {  //        r_top_f r_top_r front_rake rear_rake side_bulge
        case BS::supercar: d.r_top_f = 0.12; d.r_top_r = 0.10; d.front_rake = 0.16; d.rear_rake = 0.05; d.side_bulge = 0.030; break;
        case BS::fastback: d.r_top_f = 0.08; d.r_top_r = 0.08; d.front_rake = 0.12; d.rear_rake = 0.05; d.side_bulge = 0.028; break;
        case BS::fastback_gt: d.r_top_f = 0.07; d.r_top_r = 0.07; d.front_rake = 0.08; d.rear_rake = 0.03; d.side_bulge = 0.028; break;
        case BS::sedan: d.r_top_f = 0.065; d.r_top_r = 0.07; d.front_rake = 0.10; d.rear_rake = 0.05; d.side_bulge = 0.024; break;
        case BS::hatch: d.r_top_f = 0.065; d.r_top_r = 0.032; d.front_rake = 0.10; d.rear_rake = 0.018; d.side_bulge = 0.024; break;
        case BS::suv: d.r_top_f = 0.055; d.r_top_r = 0.032; d.front_rake = 0.08; d.rear_rake = 0.018; d.side_bulge = 0.022; break;
        case BS::rear_engine: d.r_top_f = 0.10; d.r_top_r = 0.10; d.front_rake = 0.15; d.rear_rake = 0.07; d.side_bulge = 0.034; break;
        case BS::wagon: d.r_top_f = 0.065; d.r_top_r = 0.032; d.front_rake = 0.10; d.rear_rake = 0.018; d.side_bulge = 0.022; break;
        case BS::van: d.r_top_f = 0.070; d.r_top_r = 0.025; d.front_rake = 0.10; d.rear_rake = 0.008; d.side_bulge = 0.014; break;
        case BS::pickup: d.r_top_f = 0.035; d.r_top_r = 0.022; d.front_rake = 0.03; d.rear_rake = 0.004; d.side_bulge = 0.012; break;
        case BS::offroad: d.r_top_f = 0.03; d.r_top_r = 0.025; d.front_rake = 0.02; d.rear_rake = 0.01; d.side_bulge = 0.010; break;
    }
    d.r_chin = !off ? 0.07 : 0.04;
    d.r_val = !off ? 0.08 : 0.04;

    // ---- 6. paint / trim
    for (int i = 0; i < 3; ++i) {
        d.paint[i] = cfg.paint[i];
        d.leather[i] = cfg.leather[i];
        d.caliper[i] = cfg.caliper[i];
    }
    d.default_wheel = cfg.default_wheel;
    d.default_mods = cfg.default_mods;
    d.desc = cfg.desc;
    d.tuck_f = cfg.tuck_f;
    d.tuck_r = cfg.tuck_r;
    if (pick) {
        d.z_split = d.z_blb - 0.075;
        d.z_bed = d.z_split - 0.045;
        d.gate_x = 0.80;
        d.deck_crown = 0.004;
    }
    if (van) { d.deck_inset = 0.045; d.gh_taper_r = 0.012; d.gh_taper_f = 0.03; }
    if (st == BS::wagon) { d.deck_inset = 0.060; d.gh_taper_r = 0.022; }
    return d;
}

void apply_box(Design& d, double box) {
    box = clamp_py(box, -1.0, 1.0);
    auto mix = [](double a, double b, double t) { return a + (b - a) * t; };
    if (box > 0) {
        d.r_top *= 1.0 - 0.35 * box;
        d.side_bulge *= 1.0 - 0.60 * box;
        d.undercut *= 1.0 - 0.25 * box;
        d.waist *= 1.0 - 0.7 * box;
        d.r_top_f *= 1.0 - 0.50 * box;
        d.r_top_r *= 1.0 - 0.45 * box;
        d.r_chin *= 1.0 - 0.35 * box;
        d.front_rake *= 1.0 - 0.70 * box;
        d.rear_rake *= 1.0 - 0.60 * box;
        d.front_face = mix(d.front_face, std::max(d.front_face, 0.86), box);
        d.rear_face = mix(d.rear_face, std::max(d.rear_face, 0.90), box);
        d.bow_f = mix(d.bow_f, 0.035, 0.75 * box);
        d.bow_r = mix(d.bow_r, 0.020, 0.75 * box);
        d.taper_f *= 1.0 - 0.6 * box;
        d.taper_r *= 1.0 - 0.6 * box;
        d.hood_crown *= 1.0 - 0.30 * box;
        d.roof_crown = mix(d.roof_crown, 0.026, box);
        d.tumble = mix(d.tumble, std::max(8.0, 0.72 * d.tumble), box);
        d.k_hdr = mix(d.k_hdr, 0.070, box);
        d.k_rail = mix(d.k_rail, 0.042, box);
    } else if (box < 0) {
        const double r = -box;
        d.r_top = mix(d.r_top, 0.056, r);
        d.side_bulge += 0.016 * r;
        d.r_top_f = mix(d.r_top_f, std::max(d.r_top_f, 0.13), r);
        d.r_top_r = mix(d.r_top_r, std::max(d.r_top_r, d.gate_rear ? 0.045 : 0.12), r);
        d.front_face = mix(d.front_face, std::min(d.front_face, 0.48), r);
        d.rear_face = mix(d.rear_face, std::min(d.rear_face, 0.60), r);
        d.bow_f = mix(d.bow_f, std::max(d.bow_f, 0.16), r);
        d.bow_r = mix(d.bow_r, std::max(d.bow_r, d.gate_rear ? 0.05 : 0.10), r);
        d.hood_crown = mix(d.hood_crown, 0.055, r);
        d.roof_crown = mix(d.roof_crown, 0.062, r);
        d.crease *= 1.0 - 0.7 * r;
        d.k_hdr = mix(d.k_hdr, 0.14, r);
        d.k_rail = mix(d.k_rail, 0.085, r);
    }
}

Ratios ratios(const Design& d) {
    const double D = d.D;
    return Ratios{d.L / D, d.WB / D, d.FOH / d.L, d.ROH / d.L, d.H / D, d.W / D, d.y_belt_f / d.H,
                  d.ws_rake, d.bl_rake, d.tumble};
}

// ============================================================================================ helpers
double sstep(double t) {
    t = npclip(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
double smin(double a, double b, double k) {
    double h = std::max(k - std::fabs(a - b), 0.0) / k;
    return std::min(a, b) - h * h * k * 0.25;
}
double smax(double a, double b, double k) { return -smin(-a, -b, k); }
double eroll(double q) {
    q = npclip(q, 0.0, 1.0);
    return 1.0 - std::sqrt(std::max(0.0, 1.0 - q * q));
}

// np.interp once j = largest index with xp[j] <= x is known (x inside [xp[0], xp[n-1]])
static inline double interp_at(std::size_t j, double x, const double* xp, const double* fp, std::size_t n) {
    if (j == n - 1) return fp[j];
    if (xp[j] == x) return fp[j];
    const double slope = (fp[j + 1] - fp[j]) / (xp[j + 1] - xp[j]);
    double r = slope * (x - xp[j]) + fp[j];
    if (std::isnan(r)) {
        r = slope * (x - xp[j + 1]) + fp[j + 1];
        if (std::isnan(r) && fp[j] == fp[j + 1]) r = fp[j];
    }
    return r;
}

double np_interp(double x, const double* xp, const double* fp, std::size_t n) {
    if (n == 0) return std::numeric_limits<double>::quiet_NaN();
    if (n == 1 || !(x >= xp[0])) return fp[0];  // x < xp[0] (NaN x also lands here)
    if (x > xp[n - 1]) return fp[n - 1];
    // largest j with xp[j] <= x (numpy binary_search_with_guess)
    std::size_t j = static_cast<std::size_t>(std::upper_bound(xp, xp + n, x) - xp) - 1;
    return interp_at(j, x, xp, fp, n);
}

// np.interp on an (almost) uniform xp such as np.linspace: O(1) cell guess, then settles on exactly the index the
// binary search would give, so the result is identical to np_interp.
static inline double np_interp_uniform(double x, const std::vector<double>& xv, const std::vector<double>& fv,
                                       double inv_step) {
    const double* xp = xv.data();
    const std::size_t n = xv.size();
    if (!(x >= xp[0])) return fv[0];
    if (x > xp[n - 1]) return fv[n - 1];
    double g = (x - xp[0]) * inv_step;
    std::size_t j = g < static_cast<double>(n - 1) ? static_cast<std::size_t>(g) : n - 1;
    while (j + 1 < n && xp[j + 1] <= x) ++j;
    while (j > 0 && xp[j] > x) --j;
    return interp_at(j, x, xp, fv.data(), n);
}

std::vector<double> np_linspace(double a, double b, std::size_t n) {
    std::vector<double> y(n);
    if (n == 0) return y;
    if (n == 1) {
        y[0] = a;
        return y;
    }
    const double div = static_cast<double>(n - 1);
    const double delta = b - a;
    const double step = delta / div;
    if (step == 0.0) {
        for (std::size_t i = 0; i < n; ++i) y[i] = static_cast<double>(i) / div * delta + a;
    } else {
        for (std::size_t i = 0; i < n; ++i) y[i] = static_cast<double>(i) * step + a;
    }
    y[n - 1] = b;
    return y;
}

Pchip::Pchip(const std::vector<double>& xs, const std::vector<double>& ys) : x(xs), y(ys), m(xs.size(), 0.0) {
    const std::size_t n = x.size();
    std::vector<double> h(n - 1), dlt(n - 1);
    for (std::size_t i = 0; i + 1 < n; ++i) {
        h[i] = x[i + 1] - x[i];
        dlt[i] = (y[i + 1] - y[i]) / h[i];
    }
    m[0] = dlt[0];
    m[n - 1] = dlt[n - 2];
    for (std::size_t i = 1; i + 1 < n; ++i) {
        if (dlt[i - 1] * dlt[i] <= 0) {
            m[i] = 0.0;
        } else {
            double w1 = 2 * h[i] + h[i - 1], w2 = h[i] + 2 * h[i - 1];
            m[i] = (w1 + w2) / (w1 / dlt[i - 1] + w2 / dlt[i]);
        }
    }
}

double Pchip::operator()(double t, bool scalar_call) const {
    const std::size_t n = x.size();
    t = npclip(t, x[0], x[n - 1]);
    // np.searchsorted(x, t) (side='left') - 1, clipped to [0, n-2]
    long long i = static_cast<long long>(std::lower_bound(x.begin(), x.end(), t) - x.begin()) - 1;
    i = std::min(std::max(i, 0LL), static_cast<long long>(n) - 2);
    const double x0 = x[i], x1 = x[i + 1];
    const double h = x1 - x0;
    const double s = (t - x0) / h;
    // ndarray ** 3 is pow(), ndarray ** 2 is square(); on a numpy scalar both are pow()
    const double s3 = std::pow(s, 3.0), s2 = scalar_call ? std::pow(s, 2.0) : s * s;
    const double h00 = 2 * s3 - 3 * s2 + 1;
    const double h10 = s3 - 2 * s2 + s;
    const double h01 = -2 * s3 + 3 * s2;
    const double h11 = s3 - s2;
    return h00 * y[i] + h10 * h * m[i] + h01 * y[i + 1] + h11 * h * m[i + 1];
}

double FormCurve::at(double x) const {
    const int n = int(v.size());
    const double t = (x - x0) / step;
    if (t <= 0) return v[0] + t * (v[1] - v[0]);
    if (t >= n - 1) return v[size_t(n - 1)] + (t - (n - 1)) * (v[size_t(n - 1)] - v[size_t(n - 2)]);
    // uniform cubic B-spline through the (already smooth) table: continuous curvature
    const int i = std::min(n - 2, int(t));
    const double w = t - i;
    auto g = [&](int k) { return k < 0 ? 2 * v[0] - v[size_t(-k)] : k >= n ? 2 * v[size_t(n - 1)] - v[size_t(2 * (n - 1) - k)] : v[size_t(k)]; };
    const double a = g(i - 1), b = g(i), c = g(i + 1), e = g(i + 2), w2 = w * w, w3 = w2 * w;
    return (a * (1 - 3 * w + 3 * w2 - w3) + b * (4 - 6 * w2 + 3 * w3) + c * (1 + 3 * w + 3 * w2 - 3 * w3) + e * w3) / 6.0;
}
void FormCurve::build(const std::vector<double>& xs, const std::vector<double>& ys, double sigma, int n) {
    const Pchip p(xs, ys);
    x0 = xs.front(); step = (xs.back() - xs.front()) / (n - 1);
    std::vector<double> a(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) a[size_t(i)] = p(x0 + step * i);
    v = a;
    const int r = int(3 * sigma / step);
    if (r < 1) return;
    std::vector<double> k(size_t(r) + 1); double sum = 0;
    for (int i = 0; i <= r; ++i) { k[size_t(i)] = std::exp(-0.5 * (i * step / sigma) * (i * step / sigma)); sum += i ? 2 * k[size_t(i)] : k[0]; }
    const double s0 = (a[1] - a[0]), s1 = a[size_t(n - 1)] - a[size_t(n - 2)];
    auto g = [&](int i) { return i < 0 ? a[0] + i * s0 : i >= n ? a[size_t(n - 1)] + (i - n + 1) * s1 : a[size_t(i)]; };
    for (int i = 0; i < n; ++i) { double t = k[0] * g(i); for (int j = 1; j <= r; ++j) t += k[size_t(j)] * (g(i - j) + g(i + j)); v[size_t(i)] = t / sum; }
}

// ============================================================================================ Body
Body::Body(const Design& dd) : d(dd) {
    const Design& D = d;
    zF = D.zF;
    zR = D.zR;
    z_fc = D.z_fc;
    z_rc = D.z_rc;
    k_hdr = D.k_hdr;
    k_rail = D.k_rail;
    tanA = std::tan(radians(D.tumble));
    sW = 1.0 / std::tan(radians(D.ws_rake));
    sB = 1.0 / std::tan(radians(D.bl_rake));
    ws_crown = 0.035;
    bk_crown = 0.028;
    x_gh = D.w_base * 0.80;
    wall_curv = D.wall_curv;

    // ---- shoulder height along z
    double zA = std::min(D.z_cowl, zF - 0.16);
    double zC = std::max(std::min(D.z_blb, D.z_rhdr - 0.15), zR + 0.16);
    if (zA - zC < 0.3) {
        double m = 0.5 * (zA + zC);
        zA = m + 0.15;
        zC = m - 0.15;
    }
    const double dl = D.d_ledge;
    double y_ax_r = std::max(D.y_fender_r, std::min(D.y_belt_r - dl, D.y_tt + 0.10));
    y_ax_r = std::min(y_ax_r, D.y_belt_r - dl + 0.0);
    ye_curve = Pchip({z_rc, zR, zC, zA}, {D.y_tt, y_ax_r, D.y_belt_r - dl, D.y_belt_f - dl});
    z_A = zA;
    z_C = zC;
    hl = HoodLine{zA, D.y_belt_f - dl, ye_curve.m.back(), D.z_nose - zA, D.y_hf, D.hood_pow};

    // ---- character line under the shoulder
    double cl[2];
    for (int axle = 0; axle < 2; ++axle) {
        const double zh = axle == 0 ? zF : zR, R = axle == 0 ? D.Raf : D.Rar;
        std::vector<double> zz = np_linspace(zh - R, zh + R, 41);
        double mn = std::numeric_limits<double>::infinity();
        for (double z : zz) mn = std::min(mn, y_e(z, false) - arch_y(axle, z));
        cl[axle] = mn;
    }
    crease_off = std::min(std::max(0.52 * std::min(cl[0], cl[1]), 0.045), 0.092);
    crease_k = D.crease * sstep((crease_off - 0.040) / 0.035);

    // ---- lower edge
    yl_curve = Pchip({z_rc, zR, 0.0, zF, z_fc},
                     {D.y_tail_bot + 0.025, D.y_sill + 0.004, D.y_sill, D.y_sill + 0.004, D.y_chin + 0.025});
    if (D.scoop > 0.0) {      // between the rear end of the door (stations()) and the arch
        const double door = std::max(zR + D.Rar + 0.50, std::min(zF - D.Raf - 0.07, D.z_cowl + 0.02) - 1.22);
        scoop.z1 = zR + D.Rar + 0.070; scoop.z0 = door - 0.022; scoop.zv = scoop.z1 + 0.105;
    }

    build_shoulder();
    front = std::make_unique<EndChart>(*this, +1);
    rear = std::make_unique<EndChart>(*this, -1);
    build_edge_loop();
    build_foot();  // Python builds _foot lazily on the first _bk_foot call (inside _build_centerline)
    build_centerline();
    build_gate();
    // a drawn form stands on the track its real cars have: how far the tyres sit inside the body follows from it
    if (d.form) for (int a = 0; a < 2; ++a) {
        const double track = a ? d.track_r : d.track_f;
        const double z = a ? zR : zF, r = a ? d.rr : d.rf, R = a ? d.Rar : d.Raf;
        const double x = X(z, r);
        double& inset = a ? d.tuck_r : d.tuck_f;
        if (track > 0) inset = std::clamp(x - 0.5 * (a ? d.twr : d.twf) - 0.5 * track, 0.004, 0.14);
        // At full bump the shoulder tucks behind the rolled lip. Check both
        // sides of the crown, since a tapered wing narrows away from the hub.
        double limit = x;
        for (int i = -8; i <= 8; ++i) {
            const double dz = 0.025 * i;
            if (std::fabs(dz) >= r) continue;
            const double y = r + std::sqrt(R*R - dz*dz);
            limit = std::min(limit, X(z + dz, y));
        }
        inset = std::max(inset, std::min(0.065, x - limit + 0.030));
        // Low wings go on leaning in above the opening. For the first 7 cm of spring travel the tyre's outer shoulder has to
        // pass under them, so the wheel sits the few millimetres farther in that this takes, no more than one could see.
        const double edge = r - 0.008, q = 2.0 + 1.4 * d.arch_trap; double need = inset;
        for (int i = -18; i <= 18; ++i) {
            const double dz = edge * i / 20.0, y = r + 0.070 + std::sqrt(edge*edge - dz*dz);
            if (std::pow(std::pow(std::fabs(dz), q) + std::pow(y - r, q), 1 / q) < R - 0.002) continue;      // still inside the opening
            need = std::max(need, x - X(z + dz, y) + 0.024);
        }
        // steered to 30 degrees the outer shoulder swings out: 5 cm of travel there
        if (a == 0) for (int side = -1; side <= 1; side += 2) for (int i = -10; i <= 10; ++i) {
            const double u = edge * i / 20.0, hw = 0.5 * d.twf - 0.006, dz = side * 0.5 * hw + 0.866 * u, dx = 0.866 * hw - side * 0.5 * u, y = r + 0.058 + std::sqrt(edge*edge - u*u);
            if (std::pow(std::pow(std::fabs(dz), q) + std::pow(y - r, q), 1 / q) < R - 0.002) continue;
            need = std::max(need, x + dx - 0.5 * d.twf - X(z + dz, y) + 0.020);
        }
        inset = std::min(need, inset + 0.014);
    }
}

// ------------------------------------------------------------------ tailgate
void Body::build_gate() {
    gate.reset();
    if (!d.gate_rear && !d.lid_rear) return;
    const double x = d.gate_x * sh_x[0];
    std::vector<double> ph = np_linspace(0.0, 1.0, 1500);
    std::vector<Vec3> P(ph.size());
    EndChart::Plan pl = rear->plan(1.0);
    for (std::size_t k = 0; k < ph.size(); ++k) P[k] = rear->point_from_plan(ph[k], 1.0, pl);
    std::vector<double> s = arclen3(P);
    const long long N = static_cast<long long>(P.size());
    long long i = 0;
    double best = std::numeric_limits<double>::infinity();
    for (long long k = 0; k < N; ++k) {
        double a = std::fabs(P[k].x - x);
        if (a < best) {
            best = a;
            i = k;
        }
    }
    auto at = [&](long long k) { return static_cast<std::size_t>(k < 0 ? k + N : k); };  // Python negative index
    const double c = npclip(std::fabs(P[at(i + 3)].x - P[at(i - 3)].x) / (s[at(i + 3)] - s[at(i - 3)]), 0.55, 1.0);
    gate = Gate{x, c, 0.425, P[i].z};
}

std::array<double, 2> Body::gate_phis(double gap) const {
    std::vector<double> ph = np_linspace(0.0, 1.0, 3000);
    std::vector<double> nx(ph.size());
    EndChart::Plan pl = rear->plan(1.0);
    for (std::size_t k = 0; k < ph.size(); ++k) nx[k] = -rear->point_from_plan(ph[k], 1.0, pl).x;
    const Gate& g = *gate;
    std::array<double, 2> r{};
    const int ks[2] = {1, -1};
    for (int i = 0; i < 2; ++i) r[i] = np_interp(-(g.x - ks[i] * g.c * gap / 2), nx, ph);
    return r;
}

// the skin breaks at a line and dives behind it, then comes back slowly: light catches the edge
static double dive(double t, double L) {
    const double e = 0.0035, u = (0.5 * (t + std::sqrt(t * t + e * e)) - 0.5 * e * std::exp(-std::fabs(t) / e)) / L;
    return u * std::exp(1.0 - u);
}
static constexpr double kFlareReach = 1.9;      // drawn forms: how much further the wing reaches along the car than over the tyre
static double softer(double x) { x = npclip(x, 0.0, 1.0); return x * x * x * (x * (6.0 * x - 15.0) + 10.0); }

// ------------------------------------------------------------------ side chart
double Body::hood_k(double z) const {
    if (d.hood_line <= 0.0) return 0.0;
    const double ze = d.z_nose - d.r_top_f - d.front_rake - 0.03;
    return d.hood_line * sstep((z - d.z_cowl - 0.03) / 0.22) * (d.hood_run + (1.0 - d.hood_run) * sstep((ze - z) / 0.16));
}
double Body::hood_x(double z) const {        // in towards the grille
    const double t = npclip((z - d.z_cowl) / (d.z_nose - d.z_cowl), 0.0, 1.0);
    return x_sh(z) * (0.70 - 0.24 * t * (0.55 + 0.45 * t));
}
double Body::fender_bump(double z) const {
    if (d.form) return d.f_valley.at(z);
    double y = 0.0;
    if (d.fender_f != 0.0) {
        const double t = std::fabs(z - (zF + 0.02)) / 0.62;
        if (t < 1.0) { const double k = 1.0 - t * t; y += d.fender_f * k * k * k; }
    }
    if (d.fender_r != 0.0) {
        const double t = std::fabs(z - (zR + 0.03)) / 0.66;
        if (t < 1.0) { const double k = 1.0 - t * t; y += d.fender_r * k * k * k; }
    }
    return y;
}

double Body::y_e(double z, bool scalar_call) const {
    if (d.form) return d.f_shoulder.at(z);
    if (d.fender_f != 0.0 || d.fender_r != 0.0) {
        const double fb = fender_bump(z);
        if (z > hl.zA) {
            const double dz = std::max(z - hl.zA, 0.0);
            return hl.yA + hl.mA * dz - (hl.yA + hl.mA * hl.Lz - hl.yN) * npow(dz / hl.Lz, hl.p) + fb;
        }
        return ye_curve(npclip(z, z_rc, hl.zA), scalar_call) + fb;
    }
    if (z > hl.zA) {
        const double dz = std::max(z - hl.zA, 0.0);
        return hl.yA + hl.mA * dz - (hl.yA + hl.mA * hl.Lz - hl.yN) * npow(dz / hl.Lz, hl.p);
    }
    return ye_curve(npclip(z, z_rc, hl.zA), scalar_call);
}
void Body::y_e(const double* z, double* out, std::size_t n) const {
    for (std::size_t i = 0; i < n; ++i) out[i] = y_e(z[i], false);
}

double Body::arch_y(int axle, double z) const {
    const double zh = axle == 0 ? zF : zR, yh = axle == 0 ? d.rf : d.rr, R = axle == 0 ? d.Raf : d.Rar;
    const double p = 2.0 + 1.4 * d.arch_trap;
    return yh + R * npow(std::max(1.0 - npow(std::min(std::fabs(z - zh) / R, 1.0), p), 0.0), 1.0 / p);
}

double Body::crown(double z) const {
    auto [wh, wd] = zone(z);
    return d.hood_crown * wh + d.deck_crown * wd;
}

double Body::y_low(double z, bool scalar_call) const { return yl_curve(npclip(z, z_rc, z_fc), scalar_call); }
void Body::y_low(const double* z, double* out, std::size_t n) const {
    for (std::size_t i = 0; i < n; ++i) out[i] = y_low(z[i], false);
}

double Body::w_plan(double z) const {
    if (d.form) return d.f_plan.at(z);
    const double tf = sstep((z - zF) / (z_fc - zF + 1e-9));
    const double tr = sstep((zR - z) / (zR - z_rc + 1e-9));
    return d.w_base - d.taper_f * tf * tf - d.taper_r * tr * tr;
}

double Body::arch_dist(int axle, double z, double y, double* Rout) const {
    const double zh = axle == 0 ? zF : zR, yh = axle == 0 ? d.rf : d.rr, R = axle == 0 ? d.Raf : d.Rar;
    const double p = 2.0 + 1.4 * d.arch_trap;
    const double a = std::fabs(z - zh) / R;
    const double b = std::max(y - yh, 0.0) / R;
    if (Rout) *Rout = R;
    return npow(npow(a, p) + npow(b, p), 1.0 / p);
}

double Body::line_y(int which, double z) const {
    const double yl = y_low(z, false), ye = y_e(z, false);
    if (which == 0) return ye - crease_off;
    const double t = npclip((zF - z) / (zF - zR), 0.0, 1.0);     // rises to the rear wheel
    return yl + (ye - yl) * (0.20 + 0.10 * t * t);
}
double Body::line_k(int which, double z) const {
    if (which == 0) return d.line * sstep((crease_off - 0.040) / 0.030) * sstep((z_fc - z) / 0.28) * sstep((z - z_rc) / 0.28);
    return d.swage * sstep((zF - d.Raf - 0.05 - z) / 0.30) * sstep((z - (d.scoop > 0.0 ? scoop.z0 + 0.02 : zR + d.Rar + 0.04)) / 0.24);
}
void Body::scoop_span(double z, double& lo, double& hi) const {
    const double t = npclip((scoop.z0 - z) / (scoop.z0 - scoop.z1), 0.0, 1.0), e = t * (2.0 - t);
    const double bot = d.y_sill + 0.150, top = line_y(0, z) - 0.055, mid = bot + 0.62 * (top - bot), half = 0.5 * (top - bot);
    lo = mid + (bot - mid) * (0.30 + 0.70 * e); hi = mid + (top - mid) * (0.30 + 0.70 * e);      // opens up towards the wheel
    (void)half;
}
double Body::scoop_depth(double z, double y) const {
    if (d.scoop <= 0.0 || z >= scoop.z0 || z <= scoop.z1) return 0.0;
    double lo, hi; scoop_span(z, lo, hi);
    if (y <= lo || y >= hi) return 0.0;
    const double t = (scoop.z0 - z) / (scoop.z0 - scoop.z1), ramp = t * t * (1.6 - 0.6 * t);
    return 0.078 * d.scoop * ramp * sstep((z - scoop.z1) / 0.012) * sstep((y - lo) / 0.026) * sstep((hi - y) / 0.020);
}
Body::FlankCtx Body::flank(double z) const {
    const Design& D = d;
    FlankCtx c;
    c.z = z;
    c.yl = y_low(z, false); c.ye = y_e(z, false);  // Python X always runs on arrays
    c.h = std::max(c.ye - c.yl, 0.05);
    c.hb = std::min(0.15, 0.34 * c.h);
    c.ht = std::min(0.060, 0.20 * c.h);
    const double m = 2.0 * crown(z) / D.w_base * D.r_top / c.ht;
    c.mq = std::sqrt(1.0 + m * m);
    c.w_plan = w_plan(z);
    const double zm = 0.5 * (zF + zR) + 0.05 * D.WB;
    const double ez = (z - zm) / (0.34 * D.WB);
    c.waist = D.waist * std::exp(-(ez * ez));
    c.k0 = c.k1 = c.y1 = 0.0;
    if (D.line > 0.0) c.k0 = line_k(0, z);
    if (D.swage > 0.0) { c.k1 = line_k(1, z); if (c.k1 > 0.0) c.y1 = line_y(1, z); }
    c.p = 2.0 + 1.4 * D.arch_trap;
    for (int axle = 0; axle < 2; ++axle) {
        const double zh = axle == 0 ? zF : zR;
        c.yh[axle] = axle == 0 ? D.rf : D.rr;
        c.R[axle] = axle == 0 ? D.Raf : D.Rar;
        const double a = std::fabs(z - zh) / c.R[axle];
        c.dzh[axle] = std::fabs(z - zh);
        c.wa[axle] = axle == 0 ? D.arch_wf : D.arch_wr;
        if (D.soft) {     // towards the bumper the flare runs out slowly: the corner of the car takes it over
            const double t = npclip((axle == 0 ? z - zh : zh - z) / c.R[axle], 0.0, 1.0);
            c.wa[axle] += std::max(0.0, 0.34 - c.wa[axle]) * t * t * (3.0 - 2.0 * t);
        }
        c.nearArch[axle] = (a - 1.0) * c.R[axle] < c.wa[axle] * (D.form ? kFlareReach : 1.0) + 1e-9;   // further away the flare is exactly nothing
        c.ap[axle] = c.nearArch[axle] ? npow(a, c.p) : 0.0;
        c.hip[axle] = 0.0;
        if (D.form) { const double u = (z - zh) / (0.80 * c.R[axle] + 1.15 * (axle == 0 ? D.arch_wf : D.arch_wr)); c.hip[axle] = (axle == 0 ? D.flare_f : D.flare_r) * std::exp(-u * u); }
    }
    return c;
}


double Body::X_at(const FlankCtx& c, double y) const {
    static const double k009sq = std::pow(0.009, 2.0);  // Python constant 0.009 ** 2
    const Design& D = d;
    const double yl = c.yl, ye = c.ye, h = c.h, hb = c.hb, ht = c.ht;
    const double ins_b = D.undercut * eroll((yl + hb - y) / hb);
    double ins_t = D.r_top * eroll(npclip((y - (ye - ht)) / ht, 0.0, 1.0) / c.mq);
    const double uc = y - (ye - crease_off);
    ins_t = ins_t + crease_k * 0.5 * (uc + std::sqrt(uc * uc + k009sq));
    const double s = npclip((y - yl) / h, 0.0, 1.0);
    const double A = D.side_bulge;
    const double sb = (s - 0.40) / 0.60;
    const double barrel = A * npclip(1.0 - sb * sb, 0.0, 1.0) - A;
    const double wy = sstep((y - yl) / (0.30 * h));
    double fl = 0.0, dist = 1e9;
    const double ring = D.form ? D.blister : 1.0;
    if (D.form) fl = (1.0 - ring) * (c.hip[0] + c.hip[1]) * softer((y - yl) / (0.62 * h));
    for (int axle = 0; axle < 2; ++axle) {
        if (!c.nearArch[axle]) continue;
        const double R = c.R[axle], q = std::max(y - c.yh[axle], 0.0) / R;
        const double r = npow(c.ap[axle] + npow(q, c.p), 1.0 / c.p);
        if (D.form) {      // a drawn wing swells out of the door and the bumper and is tight only over the tyre: no ring round the opening
            const double dz = c.dzh[axle], dy = std::max(y - c.yh[axle], 0.0), lat = dz / std::max(1e-9, std::hypot(dz, dy));
            const double reach = c.wa[axle] * (0.85 + (kFlareReach - 0.85) * lat * lat);
            fl = fl + ring * (axle == 0 ? D.flare_f : D.flare_r) * (1.0 - softer((r - 1.0) * R / reach));
        } else
        fl = fl + ring * (axle == 0 ? D.flare_f : D.flare_r) * (1.0 - (D.soft ? softer((r - 1.0) * R / c.wa[axle]) : sstep((r - 1.0) * R / (axle == 0 ? 0.27 : 0.33))));
        dist = std::min(dist, (r - 1.0) * R);
    }
    if (D.arch_lip > 0.0 && dist < 0.030) { const double t = npclip(1.0 - dist / 0.030, 0.0, 1.0); fl += D.arch_lip * t * t * (3.0 - 2.0 * t); }
    const double sn = std::sin(kPi * npclip((y - yl) / h, 0.0, 1.0));
    const double waist = c.waist * (sn * sn);
    const double x = c.w_plan + fl * wy + barrel - waist - ins_b - ins_t - (D.scoop > 0.0 ? scoop_depth(c.z, y) : 0.0);
    if (c.k0 <= 0.0 && c.k1 <= 0.0) return x;
    double cut = 0.0;
    if (c.k0 > 0.0) cut += 0.0125 * c.k0 * dive(ye - crease_off - y, 0.060) * (0.25 + 0.75 * softer(dist / 0.22));
    if (c.k1 > 0.0) cut += 0.0145 * c.k1 * dive(y - c.y1, 0.080) * sstep((ye - crease_off - 0.05 - y) / 0.10);
    return x - cut;
}
double Body::X(double z, double y) const { return X_at(flank(z), y); }
void Body::X(const double* z, const double* y, double* out, std::size_t n) const {
    for (std::size_t i = 0; i < n; ++i) out[i] = X(z[i], y[i]);
}

std::shared_ptr<const SideProfile> Body::side_profile(double z) const {
    const int64_t key = keyOf(z);
    if (auto p = prof_cache_.find(key)) return p;
    const double yl = y_low(z), ye = y_e(z);
    const std::size_t n = 240;
    static const std::vector<double> t = [] {
        std::vector<double> a = np_linspace(0.0, kPi, 240);
        for (double& v : a) v = 0.5 - 0.5 * std::cos(v);
        return a;
    }();
    auto p = std::make_shared<SideProfile>();
    p->x.resize(n);
    p->y.resize(n);
    FlankCtx fc = flank(z);
    fc.z = 1e9;      // measured without the side intake: its walls may not shift what lies above them
    for (std::size_t i = 0; i < n; ++i) {
        p->y[i] = yl + (ye - yl) * t[i];
        p->x[i] = X_at(fc, p->y[i]);
    }
    p->v = arclen2(p->x, p->y);
    return prof_cache_.insert(key, std::move(p));
}

double Body::side_v_of_y(double z, double y) const {
    auto p = side_profile(z);
    if (y <= p->y[0]) return y - p->y[0];
    return np_interp(y, p->y, p->v);
}

Vec3 Body::side_point(double z, double v) const {
    auto p = side_profile(z);
    if (v <= 0.0) return {p->x[0], p->y[0] + v, z};
    return {np_interp(v, p->v, p->x), np_interp(v, p->v, p->y), z};
}

std::pair<double, double> Body::E(double z) const {
    const double ye = y_e(z);
    return {X(z, ye), ye};
}

// ------------------------------------------------------------------ edge loop and TOP
void Body::build_shoulder() {
    sh_z = np_linspace(z_rc, z_fc, 900);
    sh_inv_ = static_cast<double>(sh_z.size() - 1) / (sh_z.back() - sh_z.front());
    sh_x.resize(sh_z.size());
    for (std::size_t i = 0; i < sh_z.size(); ++i) sh_x[i] = E(sh_z[i]).first;
}

void Body::build_edge_loop() {
    auto [fz, fx] = front->top_edge_plan();  // z ascending from z_fc to the nose
    auto [rz, rx] = rear->top_edge_plan();   // z descending from z_rc to the tail
    edge_z.clear();
    edge_x.clear();
    // rz[::-1][:-1]
    for (std::size_t k = rz.size(); k-- > 1;) {
        edge_z.push_back(rz[k]);
        edge_x.push_back(rx[k]);
    }
    edge_z.insert(edge_z.end(), sh_z.begin(), sh_z.end());
    edge_x.insert(edge_x.end(), sh_x.begin(), sh_x.end());
    edge_z.insert(edge_z.end(), fz.begin() + 1, fz.end());
    edge_x.insert(edge_x.end(), fx.begin() + 1, fx.end());
    z_nose_top = edge_z.back();
    z_tail_top = edge_z.front();
    fe_x.assign(fx.rbegin(), fx.rend());
    fe_z.assign(fz.rbegin(), fz.rend());
    re_x.assign(rx.rbegin(), rx.rend());
    re_z.assign(rz.rbegin(), rz.rend());
}

double Body::x_e(double z) const { return np_interp(z, edge_z, edge_x); }

std::pair<double, double> Body::zone(double z) const {
    const double wh = sstep((z - (d.z_cowl - 0.30)) / 0.30);
    // Spread the change in deck width over the entire rear quarter of a
    // liftback. Both the glass foot and the shoulder use these weights.
    const double fade = d.lid_rear && d.is_hatch ? 0.62 : 0.25;
    const double wd = sstep(((d.z_blb + fade) - z) / fade);
    const double tot = std::max(1.0, wh + wd);
    return {wh / tot, wd / tot};
}

double Body::x_sh(double z) const { return np_interp_uniform(z, sh_z, sh_x, sh_inv_); }

// z-only parts of H; the rest of ZCtx (x_bw, wall foot height, roof height) is filled by zctx()
void Body::zctx_h(double z, bool scalar_call, ZCtx& c) const {
    const Design& D = d;
    c.z = z;
    auto [wh, wd] = zone(z);
    c.wh = wh;
    c.wd = wd;
    c.wc = 1.0 - wh - wd;
    c.xsh = x_sh(z);
    c.ye = y_e(z, scalar_call);
    c.crown = D.hood_crown * wh + D.deck_crown * wd;
    c.ledge = D.d_ledge * c.wc;
    if (D.ledge_end > -1e8) c.ledge *= sstep((z - D.ledge_end) / 0.45);
    const double t = npclip((z - z_A) / (D.z_nose - z_A), 0.0, 1.0);
    c.qd = 0.66 - 0.20 * t;
    c.dome = D.hood_dome * (1.0 - 0.90 * sstep(t)) * sstep((z - z_A + 0.10) / 0.30);
    // between separate fenders the hood and the deck stay where they were
    c.valley = (D.form || D.fender_f != 0.0 || D.fender_r != 0.0) ? fender_bump(z) * (wh + wd) : 0.0;
    c.hk = hood_k(z); c.hx = c.hk > 0.0 ? hood_x(z) : 0.0;
    c.xb = c.Pw = c.rf_y = std::numeric_limits<double>::quiet_NaN();
}

Body::ZCtx Body::zctx(double z, bool scalar_call) const {
    ZCtx c;
    zctx_h(z, scalar_call, c);
    const double wr = 0.036 * c.wc + d.cowl_inset * c.wh + d.deck_inset * c.wd;  // x_bw
    c.xb = x_e(z) - wr - 0.004 - gh_taper(z);
    c.Pw = H_at(c, c.xb);
    const double zm = 0.5 * (d.z_hdr + d.z_rhdr) + d.roof_peak;  // Rf
    const double span = 0.5 * d.roof_len + 0.35;
    const double e = (z - zm) / span;
    c.rf_y = d.H_roof + k_hdr * 0.18 - d.roof_arc * (scalar_call ? std::pow(e, 2.0) : e * e);
    return c;
}

double Body::H_at(const ZCtx& c, double x) const {
    x = std::fabs(x);
    const double q = std::min(x / c.xsh, 1.0);
    double y = c.ye + c.crown * (1.0 - q * q);
    y = y + c.ledge * sstep((c.xsh - x) / 0.036);
    if (c.valley != 0.0) y = y - c.valley * sstep((0.90 - q) / 0.42);
    y = y + c.dome * sstep((c.qd + 0.08 - q) / 0.16);
    if (c.hk > 0.0) y -= 0.0130 * c.hk * dive(x - c.hx, 0.075);
    return y;
}

double Body::H(double x, double z) const {
    ZCtx c;
    zctx_h(z, true, c);
    return H_at(c, x);
}
void Body::H(const double* x, const double* z, double* out, std::size_t n) const {
    ZCtx c;
    bool have = false;
    for (std::size_t i = 0; i < n; ++i) {
        if (!have || z[i] != c.z) {
            zctx_h(z[i], false, c);
            have = true;
        }
        out[i] = H_at(c, x[i]);
    }
}
void Body::H(const double* x, double z, double* out, std::size_t n) const {
    ZCtx c;
    zctx_h(z, true, c);
    for (std::size_t i = 0; i < n; ++i) out[i] = H_at(c, x[i]);
}

double Body::gh_taper(double z) const {
    return d.gh_taper_f * sstep((z - (d.z_cowl - 0.55)) / 0.55) + d.gh_taper_r * sstep(((d.z_blb + 0.55) - z) / 0.55);
}

double Body::x_bw(double z) const {
    auto [wh, wd] = zone(z);
    const double wc = 1.0 - wh - wd;
    const double wr = 0.036 * wc + d.cowl_inset * wh + d.deck_inset * wd;
    return x_e(z) - wr - 0.004 - gh_taper(z);
}

// a screen that bulges: t runs from 0 at its foot to 1 at the roof
static inline double bulge(double bow, double t) { t = npclip(t, -0.30, 1.60); return 4.0 * bow * t * (1.0 - t); }
double Body::W(double x, double z) const {
    const double r = x / x_gh, q = r * r;
    const double z_wsb = d.z_cowl - d.ws_wrap * q;
    double y = d.y_cowl + (z_wsb - z) * sW - ws_crown * q;
    if (d.ws_bow != 0.0) y += bulge(d.ws_bow, (z_wsb - z) / (d.z_cowl - d.z_hdr));
    return y;
}

double Body::Rf(double x, double z, bool scalar_call) const {
    const double zm = 0.5 * (d.z_hdr + d.z_rhdr) + d.roof_peak;
    const double span = 0.5 * d.roof_len + 0.35;
    const double e = (z - zm) / span;
    const double y = d.H_roof + k_hdr * 0.18 - d.roof_arc * (scalar_call ? std::pow(e, 2.0) : e * e);
    const double r = x / x_gh;
    return y - d.roof_crown * (r * r);
}

void Body::build_foot() {
    std::vector<double> z = np_linspace(d.z_tail, d.z_tail + 0.60, 1200);
    std::vector<double> xb(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        xb[i] = x_bw(z[i]);
        if (i) xb[i] = std::max(xb[i - 1], xb[i]);  // np.maximum.accumulate
    }
    std::vector<double> xs = np_linspace(0.0, 1.2, 4801);
    const std::size_t n = xs.size();
    std::vector<double> zs(n);
    for (std::size_t i = 0; i < n; ++i) zs[i] = np_interp(xs[i], xb, z);
    std::vector<double> sl = np_gradient(zs, xs);
    for (double& v : sl) v = std::min(v, 0.55);  // further out the glass goes on straight
    {
        double acc = -std::numeric_limits<double>::infinity();
        for (double& v : sl) {
            acc = std::max(acc, v);
            if (acc >= 0.55) v = 0.55;
        }
    }
    sl[0] = 0.0;
    const std::size_t w = 241, hw = w / 2;
    std::vector<double> pad(hw + n + hw), c(pad.size() + 1);
    for (int it = 0; it < 3; ++it) {  // an even bend: reflections follow the slope
        for (std::size_t k = 0; k < hw; ++k) pad[k] = -sl[hw - k];
        for (std::size_t k = 0; k < n; ++k) pad[hw + k] = sl[k];
        for (std::size_t k = 0; k < hw; ++k) pad[hw + n + k] = sl[n - 1];
        c[0] = 0.0;
        for (std::size_t k = 0; k < pad.size(); ++k) c[k + 1] = c[k] + pad[k];
        for (std::size_t k = 0; k < n; ++k) sl[k] = (c[k + w] - c[k]) / static_cast<double>(w);
    }
    foot_x = xs;
    foot_inv_ = static_cast<double>(n - 1) / (xs[n - 1] - xs[0]);
    foot_z.resize(n);
    const double z0 = zs[0];
    double cum = 0.0;
    foot_z[0] = z0 + 0.0 + 0.024;
    for (std::size_t k = 1; k < n; ++k) {
        cum = cum + 0.5 * (sl[k] + sl[k - 1]) * (xs[k] - xs[k - 1]);
        foot_z[k] = (z0 + cum) + 0.024;
    }
}

double Body::bk_foot(double x) const {
    x = std::fabs(x);
    const double r = x / x_gh;
    const double base = d.z_blb + d.bk_wrap * (r * r);
    return smax(base, np_interp_uniform(x, foot_x, foot_z, foot_inv_), 0.03);
}

double Body::Bk(double x, double z) const {
    const double r = x / x_gh, q = r * r;
    const double f = bk_foot(x);
    double y = d.y_blb + (z - f) * sB - bk_crown * q;
    if (d.bk_bow != 0.0) y += bulge(d.bk_bow, (z - f) / (d.z_rhdr - d.z_blb));
    return y;
}

double Body::Gt_at(const ZCtx& c, double x, double foot) const {
    const double r = x / x_gh, q = r * r;
    const double z = c.z;
    double w = d.y_cowl + ((d.z_cowl - d.ws_wrap * q) - z) * sW - ws_crown * q;
    const double rf = c.rf_y - d.roof_crown * q;
    double bk = d.y_blb + (z - foot) * sB - bk_crown * q;
    if (d.ws_bow != 0.0) w += bulge(d.ws_bow, ((d.z_cowl - d.ws_wrap * q) - z) / (d.z_cowl - d.z_hdr));
    if (d.bk_bow != 0.0) bk += bulge(d.bk_bow, (z - foot) / (d.z_rhdr - d.z_blb));
    return smin(smin(w, rf, k_hdr), bk, d.k_rhdr > 0.0 ? d.k_rhdr : k_hdr);
}

double Body::Gt(double x, double z) const { return smin(smin(W(x, z), Rf(x, z), k_hdr), Bk(x, z), d.k_rhdr > 0.0 ? d.k_rhdr : k_hdr); }

double Body::wall_at(const ZCtx& c, double x) const {
    const double dl = c.xb - x;
    const double m = std::max(dl, 0.0);
    return c.Pw + dl / tanA - wall_curv * (m * m);
}

double Body::wall(double x, double z) const { return wall_at(zctx(z), x); }

double Body::stand(double rise, double s) {
    s = std::max(s, 0.25);
    const double R = npclip(0.044 / (s * s), 0.015, 0.10);
    const double th = std::atan(s);
    const double t = R * std::tan(0.5 * th);
    const double q = rise / s;  // distance from the foot
    const double cq = npclip(q + t, 0.0, R);
    const double arc = R - std::sqrt(std::max(R * R - cq * cq, 0.0));
    return q <= -t ? 0.0 : (q < t * std::cos(th) ? arc : rise);
}

// The same foot with a curvature that swells and fades instead of an arc: where an arc meets the straight wall its curvature
// jumps, and that jump shows as a ragged line in every reflection. Heights and slopes for unit length, over the wall's angle.
namespace {
struct FootTable {
    static constexpr int A = 48, N = 48;
    double x0[A + 1], x1[A + 1], y[A + 1][N + 1], dy[A + 1][N + 1];
    FootTable() {
        const int M = 1536;
        std::vector<double> X(M + 1), Y(M + 1), F(M + 1);
        for (int a = 0; a <= A; ++a) {
            const double th = 0.20 + (1.52 - 0.20) * a / A;
            auto phi = [&](double s) { return th * s * s * (3.0 - 2.0 * s); };
            X[0] = Y[0] = F[0] = 0;
            for (int i = 1; i <= M; ++i) {
                const double f = phi((i - 0.5) / M);
                X[size_t(i)] = X[size_t(i - 1)] + std::cos(f) / M; Y[size_t(i)] = Y[size_t(i - 1)] + std::sin(f) / M; F[size_t(i)] = phi(double(i) / M);
            }
            const double foot = X[M] - Y[M] / std::tan(th);      // where the straight wall would meet the body
            x0[a] = -foot; x1[a] = X[M] - foot;
            for (int k = 0; k <= N; ++k) {
                const double x = X[M] * k / N;
                y[a][k] = np_interp(x, X, Y); dy[a][k] = std::tan(np_interp(x, X, F)) * X[M] / N;
            }
        }
    }
};
const FootTable& foot_table() { static const FootTable t; return t; }
}  // namespace
double Body::soft_foot(double rise, double s) {
    s = std::max(s, 0.25);
    const double th = std::min(std::atan(s), 1.519), R = npclip(0.044 / (s * s), 0.015, 0.10), len = 1.75 * R * th;
    const FootTable& T = foot_table();
    const double fa = (th - 0.20) / (1.52 - 0.20) * FootTable::A; const int a = std::min(FootTable::A - 1, std::max(0, int(fa))); const double wa = fa - a;
    const double x = rise / s / len, xa = T.x0[a] + (T.x0[a + 1] - T.x0[a]) * wa, xb = T.x1[a] + (T.x1[a + 1] - T.x1[a]) * wa;
    if (x <= xa) return 0.0;
    if (x >= xb) return rise;
    const double u = (x - xa) / (xb - xa) * FootTable::N; const int k = std::min(FootTable::N - 1, int(u)); const double w = u - k, w2 = w * w, w3 = w2 * w;
    auto at = [&](int r) { return (2 * w3 - 3 * w2 + 1) * T.y[r][k] + (w3 - 2 * w2 + w) * T.dy[r][k] + (3 * w2 - 2 * w3) * T.y[r][k + 1] + (w3 - w2) * T.dy[r][k + 1]; };
    return len * (at(a) * (1 - wa) + at(a + 1) * wa);
}

// The edge between screen and side keeps its rounding down to the body and dies into it: both rises are blended first and
// stood on the body together. Blending two feet instead leaves a knife edge where the pillar gets low.
double Body::soft_stand(double ra, double sa, double rb, double sb) const {
    // where the plan turns in at the tail the wall runs away sideways and its slope along the car grows without limit; with
    // that slope a point far below the foot counted as standing next to it and the deck got a ragged ridge
    sb = std::min(sb, 1.25 / std::fabs(tanA));
    const double t = npclip(0.5 + 0.5 * (rb - ra) / k_rail, 0.0, 1.0);
    return soft_foot(smin(ra, rb, k_rail), sb + (sa - sb) * t * t * (3.0 - 2.0 * t));
}

TopParts Body::top_y_at(const ZCtx& c, const ZCtx& cp, const ZCtx& cm, double x) const {
    const double e = 0.0015;
    const double h = H_at(c, x);
    const double yw = wall_at(c, x);
    const double f0 = bk_foot(x);
    const double gt = Gt_at(c, x, f0);
    // _belt
    const double xp = x + e, xm = x - e;
    const double fp = bk_foot(xp), fm = bk_foot(xm);
    const double g = std::hypot(Gt_at(c, xp, fp) - Gt_at(c, xm, fm), Gt_at(cp, x, f0) - Gt_at(cm, x, f0)) / (2.0 * e);
    const double wx = std::fabs(wall_at(c, xp) - wall_at(c, xm)) / (2.0 * e);
    const double wz = std::fabs(wall_at(cp, x) - wall_at(cm, x)) / (2.0 * e);
    if (d.soft) return TopParts{h + soft_stand(gt - h, g, yw - h, std::hypot(wx, wz)), h, gt, yw, smin(gt, yw, k_rail)};
    const double a = stand(gt - h, g), cc = stand(yw - h, std::hypot(wx, wz));
    const double y = h + smin(a, cc, std::max(std::min(k_rail, 2.0 * std::min(a, cc)), 1e-9));
    return TopParts{y, h, gt, yw, smin(gt, yw, k_rail)};
}

double Body::belt(double x, double z, double h, double gt, double yw) const {
    const double e = 0.0015;
    const double g = std::hypot(Gt(x + e, z) - Gt(x - e, z), Gt(x, z + e) - Gt(x, z - e)) / (2.0 * e);
    const double wx = std::fabs(wall(x + e, z) - wall(x - e, z)) / (2.0 * e);
    const double wz = std::fabs(wall(x, z + e) - wall(x, z - e)) / (2.0 * e);
    if (d.soft) return h + soft_stand(gt - h, g, yw - h, std::hypot(wx, wz));
    const double a = stand(gt - h, g), c = stand(yw - h, std::hypot(wx, wz));
    return h + smin(a, c, std::max(std::min(k_rail, 2.0 * std::min(a, c)), 1e-9));
}

TopParts Body::top_y_parts(double x, double z) const {
    const double e = 0.0015;
    return top_y_at(zctx(z), zctx(z + e), zctx(z - e), x);
}
double Body::top_y(double x, double z) const { return top_y_parts(x, z).y; }

void Body::top_y(const double* x, const double* z, double* out, std::size_t n) const {
    const double e = 0.0015;
    ZCtx c{}, cp{}, cm{};
    bool have = false;
    for (std::size_t i = 0; i < n; ++i) {
        if (!have || z[i] != c.z) {
            c = zctx(z[i], false);
            cp = zctx(z[i] + e, false);
            cm = zctx(z[i] - e, false);
            have = true;
        }
        out[i] = top_y_at(c, cp, cm, x[i]).y;
    }
}
void Body::top_y(const double* x, double z, double* out, std::size_t n) const {
    const double e = 0.0015;
    const ZCtx c = zctx(z), cp = zctx(z + e), cm = zctx(z - e);
    for (std::size_t i = 0; i < n; ++i) out[i] = top_y_at(c, cp, cm, x[i]).y;
}

std::shared_ptr<const Section> Body::section(double z) const {
    const int64_t key = keyOf(z);
    if (auto s = sec_cache_.find(key)) return s;
    const double e = 0.0015;
    const ZCtx c = zctx(z), cp = zctx(z + e), cm = zctx(z - e);
    const double xe = x_e(z);
    const std::size_t n = static_cast<std::size_t>(std::max<long long>(24, static_cast<long long>(xe / 0.0018)));
    std::vector<double> xs = np_linspace(0.0, xe, n), ys(n);
    for (std::size_t i = 0; i < n; ++i) ys[i] = top_y_at(c, cp, cm, xs[i]).y;
    // even steps along the curve, not across the car
    std::vector<double> u = arclen2(xs, ys);
    const std::size_t M = std::max<std::size_t>(n, static_cast<std::size_t>(static_cast<long long>(u.back() / 0.0016)));
    std::vector<double> lu = np_linspace(0.0, u.back(), M);
    auto s = std::make_shared<Section>();
    s->x.resize(M);
    for (std::size_t i = 0; i < M; ++i) s->x[i] = np_interp(lu[i], u, xs);
    s->x[M - 1] = xe;
    s->y.resize(M);
    s->h.resize(M);
    s->gt.resize(M);
    s->yw.resize(M);
    bool has_gh = false;
    for (std::size_t i = 0; i < M; ++i) {
        TopParts tp = top_y_at(c, cp, cm, s->x[i]);
        s->y[i] = tp.y;
        s->h[i] = tp.h;
        s->gt[i] = tp.gt;
        s->yw[i] = tp.yw;
        if (tp.ghw > tp.h + 0.004) has_gh = true;
    }
    s->y[M - 1] = (z > z_fc || z < z_rc) ? H_at(c, xe) : y_e(z);
    s->u = arclen2(s->x, s->y);
    const std::vector<double>& uu = s->u;
    const double xb = c.xb;
    double uB = np_interp(std::min(xb, xe), s->x, uu);
    double uR = uB;
    if (has_gh) {
        // rail: first sign change of f1 = gt - yw from < 0 to >= 0
        for (std::size_t k = 0; k + 1 < M; ++k) {
            const double f1a = s->gt[k] - s->yw[k], f1b = s->gt[k + 1] - s->yw[k + 1];
            if (f1a < 0 && f1b >= 0) {
                const double t = -f1a / (f1b - f1a);
                uR = uu[k] + t * (uu[k + 1] - uu[k]);
                break;
            }
        }
        // belt: last sign change of f2 = yw - h from > 0 to <= 0
        for (std::size_t k = M - 1; k-- > 0;) {
            const double f2a = s->yw[k] - s->h[k], f2b = s->yw[k + 1] - s->h[k + 1];
            if (f2a > 0 && f2b <= 0) {
                const double t = f2a / (f2a - f2b);
                uB = uu[k] + t * (uu[k + 1] - uu[k]);
                break;
            }
        }
        uR = std::min(uR, uB);
    }
    s->z = z;
    s->L = uu.back();
    s->uR = uR;
    s->uB = uB;
    s->has_gh = has_gh;
    return sec_cache_.insert(key, std::move(s));
}

void Body::build_centerline() {
    cl_z = np_linspace(z_tail_top, z_nose_top, 2400);
    std::vector<double> x0(cl_z.size(), 0.0), yc(cl_z.size());
    top_y(x0.data(), cl_z.data(), yc.data(), cl_z.size());
    cl_l = arclen2(cl_z, yc);
    cl_inv_ = static_cast<double>(cl_z.size() - 1) / (cl_z.back() - cl_z.front());
}

double Body::ell(double z) const { return np_interp_uniform(z, cl_z, cl_l, cl_inv_); }
double Body::z_of_ell(double l) const { return np_interp(l, cl_l, cl_z); }

Vec3 Body::top_point(double z, double u) const {
    auto s = section(z);
    u = std::min(std::max(u, 0.0), s->L);
    return {np_interp(u, s->u, s->x), np_interp(u, s->u, s->y), z};
}
double Body::top_x_at_u(double z, double u) const {
    auto s = section(z);
    return np_interp(u, s->u, s->x);
}
double Body::top_u_at_x(double z, double x) const {
    auto s = section(z);
    return np_interp(x, s->x, s->u);
}

// ============================================================================================ EndChart
EndChart::EndChart(const Body& body, int sgn_) : b(&body), sgn(sgn_) {
    const Design& D = body.d;
    if (sgn > 0) {
        z_end = body.z_fc;
        z_tip = D.z_nose - D.prow;
        y_bot_c = D.y_chin;
        r_top = D.r_top_f * (1.0 - 0.55 * D.nose_edge);
        r_bot = D.r_chin;
        rake = D.front_rake;
        bow = D.bow_f;
        face = D.front_face;
        prow = D.prow;
        tau_bump = D.bump_f;
        step = D.bumper_step;
        chin = D.chin_f;
        t_step[0] = 0.33;
        t_step[1] = 0.44;
    } else {
        z_end = body.z_rc;
        z_tip = D.z_tail;
        y_bot_c = D.y_tail_bot;
        r_top = D.r_top_r;
        r_bot = D.r_val;
        rake = D.rear_rake;
        bow = D.bow_r;
        face = D.rear_face;
        prow = 0.0;
        tau_bump = 0.36;
        step = 0.8 * D.bumper_step;
        chin = D.chin_r;
        t_step[0] = D.gate_rear ? 0.31 : 0.37;
        t_step[1] = D.gate_rear ? 0.40 : 0.47;
    }
    if (D.face > 0.0) {      // a crisp shelf instead of a soft one
        t_step[1] = t_step[0] + (t_step[1] - t_step[0]) * (1.0 - 0.62 * D.face);
        step *= 1.0 + 0.55 * D.face;
    }
    if (D.form) { rake = (sgn > 0 ? D.f_nose : D.f_tail).at(1.0); step = 0.0; }
    // the face must stay ahead of the corner start: scale the insets down if the overhang is short
    const double room = std::fabs(z_tip - z_end) - 0.10;
    const double need = r_top + rake + bow + step;
    if (need > 0.85 * room) {
        const double k = std::max(0.2, 0.85 * room / need);
        r_top *= k;
        rake *= k;
        bow *= k;
        step *= k;
        fit = k;
    }
    yl_end = body.y_low(z_end);
    ye_end = body.y_e(z_end);
    const double z1 = z_tip - sgn * (r_top + rake + step);
    y_top_c = body.H(0.0, z1);
    const double y2 = body.H(0.0, z1 - sgn * 0.02);
    top_slope = std::max(0.0, (y2 - y_top_c) / 0.02);
    has_top_phi = false;
    pk_h = std::max(0.2, y_top_c - y_bot_c);
    // corner share of the parameter from the geometry at mid height
    const Plan P = plan(0.5);
    const double d0 = P.Pf[0] - P.Ps[0], d1 = P.Pf[1] - P.Ps[1];
    const double lc = std::sqrt(d0 * d0 + d1 * d1) * 1.12;
    const double lf = P.xff * 1.02;
    phi_c = lc / (lc + lf);
    S_ref = lc + lf;
    plan_top_ = plan(1.0);
    prof_tau_ = np_linspace(0.0, 3.14159265358979323846, 150);
    for (double& t : prof_tau_) t = 0.5 - 0.5 * std::cos(t);
    prof_plans_.resize(prof_tau_.size());
    for (std::size_t i = 0; i < prof_tau_.size(); ++i) prof_plans_[i] = plan(prof_tau_[i]);
    top_phi_ph = np_linspace(0.0, 1.0, 400);
    top_phi_y.resize(top_phi_ph.size());
    for (std::size_t i = 0; i < top_phi_ph.size(); ++i) {
        const Vec3 q = point_from_plan(top_phi_ph[i], 1.0, plan_top_);
        top_phi_y[i] = body.H(q.x, q.z);
    }
    top_phi_y[0] = ye_end;
    has_top_phi = true;
}

double EndChart::pocket_x(double tau) const { return b->sh_x.back() * (sgn > 0 ? 0.585 + 0.090 * tau / t_step[0] : 0.60 + 0.05 * tau / t_step[0]); }
double EndChart::pocket(double x, double phi, double tau) const {
    if (tau >= t_step[0]) return 0.0;
    const double xi = pocket_x(tau);
    if (x <= xi) return 0.0;
    return pk_d * softer((x - xi) / 0.030) * sstep(phi / (0.80 * phi_c)) * softer((t_step[0] - tau) * pk_h / 0.026) * sstep((tau - 0.02) * pk_h / 0.060);
}
double EndChart::y_side(double tau) const { return yl_end + (ye_end - yl_end) * tau; }
// The tail of a drawn form is worked like pressed sheet: between a bumper that stands proud and the lip of the deck the
// lamp band lies further in, deepest between the lamps, and the whole band dies out round the corners into the flank.
// The heights follow the lamp bay (tau 0.50 .. 0.90) and the bumper seam just below it (vk_panels: 22 mm under the lamps).
double EndChart::sculpt(double x, double phi, double tau, const Plan& P) const {
    const Design& D = b->d; const double h = std::max(0.2, pk_h);
    auto smooth = [](double a, double c, double t) { const double u = std::max(0.0, std::min(1.0, (t - a) / (c - a))); return u * u * (3 - 2 * u); };
    const double ws = std::max(0.013, 0.62 * D.tail_shelf) / h, wl = std::max(0.011, 0.62 * (D.tail_shelf + D.tail_cove)) / h;      // never steeper than a pressing can be drawn
    const double ts = 0.52 - 0.020 / h + ws, tl = std::min(0.985 - wl, std::max(ts + ws + wl + 0.10, 0.92 + 0.020 / h - 0.10 * D.r_top_r));      // the top edge, where the deck meets the tail, stays where it was      // the step starts right over the bumper's seam: the cover and its openings stay as drawn
    if (tau <= ts - ws || tau >= tl + wl) return 0.0;
    const double band = smooth(ts - ws, ts + ws, tau) * (1.0 - smooth(tl - wl, tl + wl, tau));
    const double q = x / std::max(0.2, 0.94 * P.Ps[0]), round = smooth(0.12 * phi_c, 0.90 * phi_c, phi);
    return round * band * (D.tail_shelf + D.tail_cove * (1.0 - smooth(0.10, 0.42, q)));
}

double EndChart::zc(double tau) const {
    const double h = std::max(y_top_c - y_bot_c, 0.1);
    const double tb = std::min(0.13 / h, 0.30);
    const double tt = std::min((sgn > 0 ? 0.11 - 0.066 * b->d.nose_edge : 0.11) / h, 0.28);
    double ins = r_bot * eroll((tb - tau) / tb) +
                 r_top * eroll(npclip((tau - (1.0 - tt)) / tt, 0.0, 1.0) / std::hypot(1.0, top_slope * r_top / (tt * h)));
    if (b->d.form) return z_tip - sgn * (ins + fit * (sgn > 0 ? b->d.f_nose : b->d.f_tail).at(npclip(tau, 0.0, 1.0)));
    const double a1 = npclip((tau - tau_bump) / (1.0 - tau_bump), 0.0, 1.0);
    ins = ins + rake * (a1 * a1);
    const double a2 = npclip((tau_bump - tau) / tau_bump, 0.0, 1.0);
    ins = ins + chin * (a2 * a2);
    // the bumper stands proud of the upper face
    ins = ins + step * sstep((tau - t_step[0]) / (t_step[1] - t_step[0]));
    return z_tip - sgn * ins;
}

EndChart::Plan EndChart::plan(double tau) const {
    const Body& B = *b;
    Plan P;
    const double ys = y_side(tau);
    const double ze = z_end;
    const double xs = B.X(ze, ys);
    const double dz = 1e-3 * sgn;
    // follow the shoulder as it falls or rises
    const double dye = B.y_e(z_end) - B.y_e(z_end - dz);
    const double dxdz = (xs - B.X(ze - dz, ys - tau * dye)) / dz;
    {
        const double a = dxdz * sgn, c = 1.0 * sgn;
        const double nn = std::sqrt(a * a + c * c);
        P.ts[0] = a / nn;
        P.ts[1] = c / nn;
    }
    P.zc = zc(tau);
    P.xff = face * xs;
    P.Pf[0] = P.xff;
    P.Pf[1] = P.zc - sgn * bow;
    {
        const double a = -1.0, c = sgn * 2.0 * bow / P.xff;
        const double nn = std::sqrt(a * a + c * c);
        P.tf[0] = a / nn;
        P.tf[1] = c / nn;
    }
    P.Ps[0] = xs;
    P.Ps[1] = ze;
    return P;
}

Vec3 EndChart::point_from_plan(double phi, double tau, const Plan& P) const {
    double x, z;
    if (phi <= phi_c) {
        const double t = phi / phi_c;
        const double d0 = P.Pf[0] - P.Ps[0], d1 = P.Pf[1] - P.Ps[1];
        const double m = std::sqrt(d0 * d0 + d1 * d1) * 1.12;
        const double t3 = std::pow(t, 3.0), t2 = std::pow(t, 2.0);  // Python float ** -> pow()
        const double h00 = 2 * t3 - 3 * t2 + 1;
        const double h10 = t3 - 2 * t2 + t;
        const double h01 = -2 * t3 + 3 * t2;
        const double h11 = t3 - t2;
        const double a = h10 * m, c = h11 * m;
        x = h00 * P.Ps[0] + a * P.ts[0] + h01 * P.Pf[0] + c * P.tf[0];
        z = h00 * P.Ps[1] + a * P.ts[1] + h01 * P.Pf[1] + c * P.tf[1];
    } else {
        const double t = (phi - phi_c) / (1.0 - phi_c);
        x = P.xff * (1.0 - t);
        z = P.zc - sgn * bow * std::pow(1.0 - t, 2.0);
    }
    if (prow != 0.0) {
        // the centre of the nose stands forward and carries the grille
        const double q = x / b->sh_x.back();
        const double w = sstep((tau - t_step[0]) / (t_step[1] - t_step[0]));
        z = z + sgn * prow * w * sstep((b->d.prow_w - q) / b->d.prow_w);
    }
    if (pk_d > 0.0) z -= sgn * pocket(x, phi, tau);
    if (sgn < 0 && b->d.form && (b->d.tail_shelf > 0.0 || b->d.tail_cove > 0.0)) z -= sgn * sculpt(x, phi, tau, P);
    const double bl = sstep(phi / std::max(phi_c, 1e-3));
    const double yb = yl_end * (1.0 - bl) + y_bot_c * bl;
    const double yt = has_top_phi ? np_interp(phi, top_phi_ph, top_phi_y) : ye_end * (1.0 - bl) + y_top_c * bl;
    return {x, yb + (yt - yb) * tau, z};
}

Vec3 EndChart::points(double phi, double tau) const { return point_from_plan(phi, tau, plan(tau)); }

void EndChart::points(double phi, const double* tau, std::size_t n, Vec3* out) const {
    for (std::size_t i = 0; i < n; ++i) out[i] = point_from_plan(phi, tau[i], tau[i] == 1.0 ? plan_top_ : plan(tau[i]));
}

std::vector<Vec3> EndChart::points(double phi, const std::vector<double>& tau) const {
    std::vector<Vec3> r(tau.size());
    points(phi, tau.data(), tau.size(), r.data());
    return r;
}

std::shared_ptr<const EndProfile> EndChart::profile(double phi) const {
    const int64_t key = keyOf(phi);
    if (auto p = cache_.find(key)) return p;
    auto p = std::make_shared<EndProfile>();
    const std::size_t n = prof_tau_.size();
    p->tau = prof_tau_;
    p->pts.resize(n);
    for (std::size_t i = 0; i < n; ++i) p->pts[i] = point_from_plan(phi, prof_tau_[i], prof_plans_[i]);
    p->v = arclen3(p->pts);
    return cache_.insert(key, std::move(p));
}

Vec3 EndChart::point(double phi, double v) const {
    auto p = profile(phi);
    if (v <= 0.0) {
        Vec3 r = p->pts[0];
        r.y += v;
        return r;
    }
    const std::size_t n = p->pts.size();
    // np.interp per component; the profile is small, so gather into a scratch array
    double cx[150], cy[150], cz[150];
    std::vector<double> bx, by, bz;
    double *px = cx, *py = cy, *pz = cz;
    if (n > 150) {
        bx.resize(n);
        by.resize(n);
        bz.resize(n);
        px = bx.data();
        py = by.data();
        pz = bz.data();
    }
    for (std::size_t i = 0; i < n; ++i) {
        px[i] = p->pts[i].x;
        py[i] = p->pts[i].y;
        pz[i] = p->pts[i].z;
    }
    return {np_interp(v, p->v.data(), px, n), np_interp(v, p->v.data(), py, n), np_interp(v, p->v.data(), pz, n)};
}

double EndChart::v_of_tau(double phi, double tau) const {
    auto p = profile(phi);
    return np_interp(tau, p->tau, p->v);
}

std::pair<std::vector<double>, std::vector<double>> EndChart::top_edge_plan() const {
    std::vector<double> phis = np_linspace(0.0, 1.0, 700);
    std::vector<double> z(phis.size()), x(phis.size());
    for (std::size_t i = 0; i < phis.size(); ++i) {
        const Vec3 q = point_from_plan(phis[i], 1.0, plan_top_);
        z[i] = q.z;
        x[i] = q.x;
    }
    x.back() = 0.0;
    return {z, x};
}

std::pair<Vec3, double> EndChart::eval_xt(double x, double tau) const {
    const Plan P = tau == 1.0 ? plan_top_ : plan(tau);
    double lo = 0.0, hi = 1.0;
    for (int i = 0; i < 40; ++i) {
        const double mid = 0.5 * (lo + hi);
        if (point_from_plan(mid, tau, P).x > x)
            lo = mid;
        else
            hi = mid;
    }
    return {point_from_plan(0.5 * (lo + hi), tau, P), 0.5 * (lo + hi)};
}

}  // namespace vg::gen
