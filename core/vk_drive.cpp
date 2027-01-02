// vk_drive.cpp - see vk_drive.h
#include "vk_drive.h"
#include "vk_damage.h"
#include "vk_engine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace vg {
namespace {
constexpr double PI = 3.14159265358979323846, G = 9.81;
double mix(double a, double b, double t) { return a + (b - a) * t; }
double clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
double ramp(double a, double b, double v) { const double t = clamp((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }

using E = EngineType; using B = Breath; using D = Driven; using X = GearboxType; using S = Suspension; using U = CarUse;
// name, use, engine, breath, litres, kW, at rpm, Nm, between rpm, redline, driven, gearbox, gears, top speed, front share, firmness, axles, aids
const DriveBrief kClass[] = {
    // ---- drawn by hand
    {"Levriero", U::Sport, E::V12, B::Free, 6.5f, 588, 8300, 718, {6500, 7000}, 8900, D::Rear, X::DualClutch, 7, 340, .47f, .72f, {S::Wishbone, S::Multilink}, 2},
    {"Albanella", U::Sport, E::V6, B::Turbo, 2.9f, 375, 6500, 600, {2500, 5000}, 7300, D::Rear, X::Converter, 8, 307, .50f, .66f, {S::Wishbone, S::Multilink}, 2},
    {"Razza", U::Super, E::V8, B::Turbo, 3.9f, 530, 8000, 770, {3000, 5500}, 8500, D::Rear, X::DualClutch, 7, 340, .41f, .90f, {S::Wishbone, S::Multilink}, 2},
    {"Istrice", U::Sport, E::I4, B::Turbo, 2.0f, 206, 6000, 392, {2100, 4500}, 6800, D::Front, X::Manual, 6, 250, .63f, .70f, {S::Strut, S::Multilink}, 2},
    {"Muflone", U::Comfort, E::I6, B::Turbo, 3.0f, 280, 5800, 520, {1850, 5000}, 6500, D::All, X::Converter, 8, 250, .51f, .40f, {S::Wishbone, S::Multilink}, 2},
    {"Stambecco", U::OffRoad, E::I6, B::Diesel, 3.0f, 210, 3900, 600, {1400, 3000}, 4800, D::All, X::Converter, 8, 180, .53f, .18f, {S::SolidAxle, S::SolidAxle}, 2},
    {"Renna", U::Utility, E::V8, B::Free, 5.0f, 295, 5750, 555, {3800, 4500}, 6500, D::All, X::Converter, 10, 180, .57f, .22f, {S::Wishbone, S::SolidAxle}, 2},
    {"Damigella", U::Sport, E::I4, B::Free, 2.0f, 135, 7000, 205, {3900, 4400}, 7500, D::Rear, X::Manual, 6, 219, .51f, .55f, {S::Wishbone, S::Multilink}, 2},
    {"Montone", U::Classic, E::V8, B::Free, 6.4f, 276, 5200, 570, {3200, 3700}, 5800, D::Rear, X::Manual, 4, 222, .56f, .30f, {S::Wishbone, S::SolidAxle}, 0},
    {"Camoscio", U::Sport, E::I6, B::Turbo, 3.0f, 290, 6300, 540, {1900, 5000}, 7000, D::Rear, X::Converter, 8, 280, .51f, .58f, {S::Wishbone, S::Multilink}, 2},
    {"Pellicano", U::Comfort, E::V6, B::Free, 3.5f, 210, 6400, 355, {4600, 4900}, 6800, D::Front, X::Converter, 9, 190, .57f, .20f, {S::Strut, S::Multilink}, 2},
    {"Gheppio", U::Super, E::Flat6, B::Free, 4.0f, 375, 8400, 470, {6000, 6400}, 9000, D::Rear, X::DualClutch, 7, 318, .39f, .82f, {S::Wishbone, S::Multilink}, 2},
    {"Garzetta", U::Classic, E::I4, B::Free, 1.8f, 90, 5600, 168, {2900, 3400}, 6500, D::Rear, X::Manual, 5, 190, .54f, .28f, {S::Wishbone, S::SolidAxle}, 0},
    {"Tasso", U::Rally, E::I5, B::Turbo, 2.1f, 225, 6700, 350, {3700, 5500}, 7600, D::All, X::Manual, 5, 250, .58f, .62f, {S::Strut, S::Strut}, 0},
    {"Martora", U::Comfort, E::Electric, B::Electric, 0, 250, 5200, 600, {0, 3900}, 15500, D::All, X::Single, 1, 200, .49f, .42f, {S::Strut, S::Multilink}, 2},
    {"Cigno", U::Comfort, E::V12, B::Turbo, 6.0f, 450, 5500, 850, {1900, 4500}, 6300, D::Rear, X::Converter, 8, 250, .52f, .30f, {S::Wishbone, S::Multilink}, 2},
    {"Ghiro", U::City, E::Electric, B::Electric, 0, 70, 4600, 175, {0, 3600}, 12000, D::Front, X::Single, 1, 150, .56f, .35f, {S::Strut, S::TwistBeam}, 2},
    {"Cetonia", U::Super, E::V12, B::Free, 6.5f, 610, 9000, 740, {6400, 7200}, 9500, D::Rear, X::DualClutch, 8, 350, .42f, .95f, {S::Wishbone, S::Wishbone}, 2},
    {"Pettirosso", U::Classic, E::I4, B::Free, 1.1f, 52, 6000, 96, {3400, 4200}, 6800, D::Rear, X::Manual, 4, 145, .54f, .22f, {S::Wishbone, S::SolidAxle}, 0},
    {"Bracco", U::Sport, E::I6, B::Turbo, 2.8f, 210, 5800, 402, {2300, 4700}, 6600, D::Rear, X::Manual, 5, 250, .53f, .46f, {S::Strut, S::Multilink}, 1},
    {"Sparviero", U::Sport, E::V6, B::Turbo, 3.0f, 345, 6300, 590, {1900, 5200}, 7200, D::All, X::Converter, 8, 290, .54f, .74f, {S::Wishbone, S::Multilink}, 2},
    {"Falena", U::Classic, E::I8, B::Free, 3.3f, 118, 5000, 252, {2700, 3600}, 5600, D::Rear, X::Manual, 4, 185, .50f, .20f, {S::Wishbone, S::SolidAxle}, 0},
    // ---- designs, in the order of designSpec
    {"Kasırga", U::Super, E::V12, B::Free, 6.5f, 580, 8400, 720, {6500, 7000}, 8800, D::Rear, X::DualClutch, 7, 345, .42f, .92f, {S::Wishbone, S::Wishbone}, 2},
    {"Lodos", U::Sport, E::V6, B::Turbo, 3.0f, 270, 5500, 500, {1600, 4500}, 6600, D::Rear, X::Converter, 8, 250, .53f, .52f, {S::Strut, S::Multilink}, 2},
    {"Karayel", U::Comfort, E::I6, B::Turbo, 3.0f, 250, 5500, 480, {1600, 4500}, 6500, D::Rear, X::Converter, 8, 250, .51f, .36f, {S::Wishbone, S::Multilink}, 2},
    {"Alaca", U::Comfort, E::I6, B::Free, 2.5f, 141, 5900, 245, {4000, 4700}, 6500, D::Rear, X::Manual, 5, 233, .51f, .42f, {S::Strut, S::Multilink}, 1},
    {"Kuzgun", U::Sport, E::Flat6, B::Turbo, 3.0f, 331, 6500, 530, {2300, 5000}, 7500, D::Rear, X::DualClutch, 8, 308, .39f, .74f, {S::Strut, S::Multilink}, 2},
    {"Boran", U::Sport, E::V8, B::Turbo, 4.0f, 405, 6000, 700, {2000, 4500}, 7000, D::Rear, X::Converter, 8, 315, .50f, .70f, {S::Wishbone, S::Multilink}, 2},
    {"Martı", U::Comfort, E::I4, B::Turbo, 1.5f, 110, 5500, 250, {1500, 3500}, 6500, D::Front, X::DualClutch, 7, 222, .61f, .38f, {S::Strut, S::Multilink}, 2},
    {"Yağız", U::Sport, E::V8, B::Free, 5.0f, 338, 7000, 560, {4500, 4900}, 7400, D::Rear, X::Manual, 6, 250, .54f, .56f, {S::Strut, S::Multilink}, 2},
    {"Doruk", U::Utility, E::V6, B::Diesel, 3.0f, 184, 3600, 600, {1700, 2600}, 4600, D::All, X::Converter, 10, 180, .56f, .20f, {S::Wishbone, S::SolidAxle}, 2},
    {"Kervan", U::Utility, E::I4, B::Diesel, 2.0f, 140, 3700, 420, {1600, 2700}, 4600, D::Front, X::Converter, 8, 195, .56f, .22f, {S::Strut, S::Multilink}, 2},
    {"Sezgi", U::Comfort, E::I6, B::Free, 2.5f, 125, 5800, 222, {3900, 4400}, 6400, D::Rear, X::Manual, 5, 218, .53f, .46f, {S::Strut, S::Multilink}, 1},
    {"İnci", U::Sport, E::I6, B::Turbo, 3.0f, 206, 5600, 431, {3400, 4500}, 7000, D::Rear, X::Manual, 6, 250, .53f, .64f, {S::Wishbone, S::Wishbone}, 1},
    {"Şimşek", U::Super, E::V12, B::Free, 5.7f, 390, 7000, 580, {5000, 5500}, 7600, D::Rear, X::Manual, 5, 325, .42f, .74f, {S::Wishbone, S::Wishbone}, 1},
    {"Poyraz", U::Sport, E::V8, B::Turbo, 4.0f, 430, 6000, 770, {2000, 4700}, 7000, D::Rear, X::Converter, 8, 318, .51f, .62f, {S::Wishbone, S::Multilink}, 2},
    {"Meridyen", U::Sport, E::I6, B::Turbo, 3.0f, 353, 6250, 550, {2000, 5500}, 7200, D::All, X::Converter, 8, 290, .53f, .68f, {S::Strut, S::Multilink}, 2},
    {"Zarif", U::Classic, E::I6, B::Free, 4.2f, 195, 5400, 384, {3600, 4200}, 5900, D::Rear, X::Manual, 4, 240, .50f, .32f, {S::Wishbone, S::Wishbone}, 0},
    {"Meltem", U::Sport, E::V8, B::Free, 4.7f, 338, 7000, 520, {4600, 5000}, 7500, D::Rear, X::Converter, 6, 299, .48f, .60f, {S::Wishbone, S::Wishbone}, 2},
    {"Kudret", U::Classic, E::V8, B::Free, 7.0f, 280, 4800, 640, {2800, 3400}, 5500, D::Rear, X::Converter, 3, 212, .57f, .14f, {S::Wishbone, S::SolidAxle}, 0},
    {"Akıncı", U::Rally, E::I4, B::Turbo, 2.0f, 221, 6500, 407, {3300, 4600}, 7500, D::All, X::Manual, 6, 250, .60f, .70f, {S::Strut, S::Multilink}, 1},
    {"Kırlangıç", U::Sport, E::I4, B::Turbo, 2.0f, 188, 6600, 294, {3000, 5000}, 7800, D::Rear, X::Manual, 5, 250, .50f, .64f, {S::Wishbone, S::Multilink}, 1},
    {"Göçebe", U::Classic, E::I4, B::Free, 2.3f, 98, 5300, 192, {2900, 3500}, 6000, D::Rear, X::Converter, 4, 178, .52f, .16f, {S::Strut, S::SolidAxle}, 0},
    {"Yayla", U::OffRoad, E::I6, B::Diesel, 3.0f, 210, 3800, 620, {1500, 2900}, 4700, D::All, X::Converter, 9, 192, .52f, .20f, {S::Wishbone, S::SolidAxle}, 2},
    {"Dağcı", U::OffRoad, E::I6, B::Free, 4.0f, 140, 4600, 315, {2800, 3400}, 5300, D::All, X::Manual, 5, 172, .51f, .12f, {S::SolidAxle, S::SolidAxle}, 1},
    {"Yıldırım", U::Sport, E::V8, B::Turbo, 4.0f, 375, 6250, 650, {2000, 4800}, 7100, D::Rear, X::DualClutch, 7, 312, .47f, .80f, {S::Wishbone, S::Wishbone}, 2},
    {"Ada", U::Comfort, E::I4, B::Turbo, 1.5f, 110, 5500, 250, {1500, 3600}, 6300, D::Front, X::DualClutch, 7, 200, .59f, .30f, {S::Strut, S::TwistBeam}, 2},
    {"Kardelen", U::Comfort, E::V6, B::Turbo, 3.0f, 250, 5500, 500, {1500, 4500}, 6500, D::All, X::Converter, 8, 245, .54f, .34f, {S::Wishbone, S::Multilink}, 2},
};
constexpr int kDrawn = 22, kAll = int(sizeof kClass / sizeof *kClass);
// a car put together by sliders alone drives like the design of its style (P_STYLE order)
const int kOfStyle[12] = {2, 2, 1, 5, 0, 6, 25, 21, 4, 20, 9, 8};

// what an engine of another layout makes in the same car
double strength(EngineType t) { switch (t) { case E::I3: return .7; case E::I4: case E::Flat4: return 1; case E::I5: return 1.15; case E::I6: case E::V6: return 1.32; case E::Flat6: return 1.45; case E::V8: case E::I8: return 1.85; case E::V10: return 2.2; case E::V12: return 2.4; default: return 1; } }
}  // namespace

int gen::engineOfDesign(int i) {
    if (i < 0 || i >= kAll - kDrawn) return 0;
    switch (kClass[kDrawn + i].engine) { case E::I4: return 1; case E::I6: return 2; case E::V6: return 3; case E::V8: return 4; case E::V12: return 5; case E::Flat6: return 6; default: return 0; }
}
const char* engineTypeName(EngineType t) { static const char* n[] = {"Elektrikli", "Sıralı 3", "Sıralı 4", "Sıralı 5", "Sıralı 6", "V6", "V8", "V10", "V12", "Boksör 4", "Boksör 6", "Sıralı 8"}; return n[int(t)]; }
const char* gearboxName(GearboxType t) { static const char* n[] = {"düz vites", "otomatik", "çift kavrama", "tek oranlı"}; return n[int(t)]; }
const char* drivenName(Driven d) { static const char* n[] = {"önden çekiş", "arkadan itiş", "dört çeker"}; return n[int(d)]; }
const char* suspensionName(Suspension s) { static const char* n[] = {"gergi kollu", "çift salıncak", "çok kollu", "burulma kirişi", "sabit aks"}; return n[int(s)]; }
int cylinders(EngineType t) { static const int n[] = {0, 3, 4, 5, 6, 6, 8, 10, 12, 4, 6, 8}; return n[int(t)]; }
int driveClassCount() { return kAll; }
const DriveBrief& driveClass(int i) { return kClass[std::max(0, std::min(kAll - 1, i))]; }

DriveBrief driveBrief(const Spec& s) {
    if (const int hand = s.geti(P_HAND); hand > 0 && hand < handCount()) {
        for (int i = 0; i < kDrawn; ++i) if (!std::strcmp(kClass[i].name, handNames()[hand])) return kClass[i];
        return kClass[1];
    }
    const int page = s.geti(P_PAGE), style = std::max(0, std::min(11, s.geti(P_STYLE) > 0 ? s.geti(P_STYLE) : formStyle(s.geti(P_FORM))));
    const bool design = page > 0 && page <= kAll - kDrawn;
    DriveBrief b = kClass[kDrawn + (design ? page - 1 : kOfStyle[style])];
    // the engine that stands in the bay
    static const EngineType layout[6] = {E::I4, E::I6, E::V6, E::V8, E::V12, E::Flat6};
    const int bay = gen::engineOf(style, s.geti(P_ENGINE) > 0 || !design ? s.geti(P_ENGINE) : gen::engineOfDesign(page - 1));
    if (bay >= 0 && b.engine != E::Electric && layout[bay] != b.engine) {
        const double k = strength(layout[bay]) / strength(b.engine);
        b.engine = layout[bay]; b.kW = float(b.kW * k); b.Nm = float(b.Nm * k); b.litres = float(std::round(b.litres * k * 10) / 10); b.topSpeed = float(b.topSpeed * std::pow(k, .25));
    }
    // what can be seen of its trim: bigger wheels, a wing, a low ride belong to the stronger and firmer version
    const double seen = .45 * s.get(P_WHEEL_SIZE) + .30 * (s.geti(P_SPOILER) > 0 ? 1 : -.4) - .25 * s.get(P_RIDE) + .20 * s.get(P_TYRE_W);
    const double t = clamp(seen, -1, 1);
    b.kW = float(b.kW * (1 + .16 * t)); b.Nm = float(b.Nm * (1 + .13 * t)); b.sport = float(clamp(b.sport + .12 * t, .05, 1));
    return b;
}

float DriveSpec::Engine::torque(float rpm) const {
    if (full.empty()) return 0;
    if (rpm <= full.front().rpm) return full.front().Nm;
    for (size_t i = 1; i < full.size(); ++i) if (rpm <= full[i].rpm) { const float t = (rpm - full[i - 1].rpm) / (full[i].rpm - full[i - 1].rpm); return full[i - 1].Nm + (full[i].Nm - full[i - 1].Nm) * t; }
    return 0;
}
float DriveSpec::Engine::power() const { double b = 0; for (auto& p : full) b = std::max(b, double(p.Nm) * p.rpm * PI / 30000); return float(b); }

namespace {
struct Shape { double area = 0, height = 0, width = 0; float lo[3] = {9, 9, 9}, hi[3] = {-9, -9, -9}; };
// the car's outline from the front, on a grid of 2 cm: its area, and the height and width a wind tunnel would see (not an aerial, not the mirrors)
Shape outline(const VehicleMesh& m) {
    Shape s; constexpr double g = .02; constexpr int W = 160, H = 130; std::vector<uint8_t> on(size_t(W * H), 0);
    auto tri = [&](const float* a, const float* b, const float* c, float dx, float dy) {
        const double x[3] = {(a[0] + dx) / g + W / 2, (b[0] + dx) / g + W / 2, (c[0] + dx) / g + W / 2}, y[3] = {(a[1] + dy) / g, (b[1] + dy) / g, (c[1] + dy) / g};
        const int x0 = std::max(0, int(std::floor(std::min({x[0], x[1], x[2]})))), x1 = std::min(W - 1, int(std::floor(std::max({x[0], x[1], x[2]})))), y0 = std::max(0, int(std::floor(std::min({y[0], y[1], y[2]})))), y1 = std::min(H - 1, int(std::floor(std::max({y[0], y[1], y[2]}))));
        const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]); if (std::fabs(area) < 1e-9) return;
        for (int j = y0; j <= y1; ++j) for (int i = x0; i <= x1; ++i) {
            if (on[size_t(j * W + i)]) continue;
            const double px = i + .5, py = j + .5;
            const double u = ((x[1] - px) * (y[2] - py) - (x[2] - px) * (y[1] - py)) / area, v = ((x[2] - px) * (y[0] - py) - (x[0] - px) * (y[2] - py)) / area;
            if (u >= 0 && v >= 0 && u + v <= 1) on[size_t(j * W + i)] = 1;
        }
    };
    for (auto& p : m.parts) {
        const bool out = p.name.rfind("Mirror", 0) == 0;
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) tri(p.verts[p.indices[i]].pos, p.verts[p.indices[i + 1]].pos, p.verts[p.indices[i + 2]].pos, 0, 0);
        if (!out) for (auto& v : p.verts) for (int k = 0; k < 3; ++k) { s.lo[k] = std::min(s.lo[k], v.pos[k]); s.hi[k] = std::max(s.hi[k], v.pos[k]); }
    }
    for (int w = 0; w < 4; ++w) for (auto& p : w < 2 || m.wheelRear.empty() ? m.wheel : m.wheelRear) for (size_t i = 0; i + 2 < p.indices.size(); i += 3) tri(p.verts[p.indices[i]].pos, p.verts[p.indices[i + 1]].pos, p.verts[p.indices[i + 2]].pos, m.wheels[w].pos[0], m.wheels[w].pos[1]);
    for (int j = 0; j < H; ++j) { int n = 0; for (int i = 0; i < W; ++i) n += on[size_t(j * W + i)]; s.area += n * g * g; if (n * g > .5) s.height = (j + 1) * g; }
    s.width = std::max(.5, double(s.hi[0] - s.lo[0])); if (s.height < .5) s.height = std::max(.5f, s.hi[1]);
    return s;
}

void engineOf(const DriveBrief& b, DriveSpec& d) {
    auto& e = d.engine; e.type = b.engine; e.breath = b.breath; e.litres = b.litres; e.redline = b.redline; const int n = cylinders(b.engine);
    const double peak = b.kW * 1000, wP = b.rpmPower * PI / 30, tP = std::min(double(b.Nm), peak / wP);
    if (b.engine == E::Electric) {
        e.idle = 0; e.limiter = b.redline; e.inertia = .04f; e.lag = .03f; e.offBoost = 1; e.drag[0] = 1.5f; e.drag[1] = .0004f; e.gramsPerKWh = 0; e.heat = .06f; e.regenNm = b.Nm * .32f; e.firing = 0;
        const double knee = peak / b.Nm * 30 / PI;      // Nm holds until the power is reached
        for (int i = 0; i <= 14; ++i) { const double r = i < 5 ? knee * i / 4 : mix(knee, b.redline, (i - 4) / 10.0); const double fade = 1 - .30 * ramp(b.redline * .55, b.redline, r); e.full.push_back({float(r), float(std::min(double(b.Nm), peak * fade / std::max(1.0, r * PI / 30)))}); }
        return;
    }
    e.idle = b.breath == B::Diesel ? 750 : b.redline > 8000 ? 950 : 800; e.limiter = b.redline * 1.02f;
    e.inertia = float(.055 + .030 * b.litres + (b.use == U::Super ? -.03 : 0)); e.firing = .5f * n;
    e.drag[0] = float(6 + 6.5 * b.litres * (b.breath == B::Diesel ? 1.25 : 1)); e.drag[1] = float(.0021 * b.litres);
    e.lag = b.breath == B::Free ? .05f : b.use == U::Rally || b.use == U::Classic ? .75f : b.breath == B::Diesel ? .45f : float(.24 + .03 * n); e.offBoost = b.breath == B::Free ? 1 : b.breath == B::Diesel ? .45f : .55f;
    e.gramsPerKWh = b.breath == B::Diesel ? 205 : b.use == U::Classic ? 310 : b.breath == B::Free ? 262 : 250; e.heat = b.breath == B::Diesel ? .20f : .19f;
    const double t1 = std::max(double(b.rpmTorque[0]), e.idle * 1.4), t2 = std::min(double(b.rpmTorque[1]), double(b.rpmPower)), low = b.breath == B::Free ? .62 : b.breath == B::Turbo ? .40 : .46;
    auto at = [&](double r) {
        double t;
        if (r < t1) { const double q = clamp((r - e.idle) / (t1 - e.idle), 0, 1); t = b.breath == B::Free ? mix(low, 1, std::sin(.5 * PI * std::pow(q, .85))) : mix(low, 1, ramp(-.25, 1.02, q)); t *= b.Nm; }
        else if (r <= t2) t = b.Nm;
        else if (r <= b.rpmPower) { const double h = b.rpmPower - t2, q = (r - t2) / h, m1 = -tP / b.rpmPower * h; t = b.Nm * (2 * q * q * q - 3 * q * q + 1) + tP * (-2 * q * q * q + 3 * q * q) + m1 * (q * q * q - q * q); }
        else { const double q = (r - b.rpmPower) / b.rpmPower; t = tP * (1 - q - 3.2 * q * q); }
        return std::max(.0, std::min(t, peak / std::max(1.0, r * PI / 30)));
    };
    std::vector<double> r{e.idle}; for (int i = 1; i < 18; ++i) r.push_back(mix(e.idle, e.limiter, i / 18.0)); r.push_back(t1); r.push_back(t2); r.push_back(b.rpmPower); r.push_back(e.limiter);
    std::sort(r.begin(), r.end()); for (double q : r) if (e.full.empty() || q > e.full.back().rpm + 40) e.full.push_back({float(q), float(at(q))});
}

void gearsOf(const DriveBrief& b, DriveSpec& d) {
    auto& g = d.gearbox; auto& e = d.engine; g.type = b.box; const double r = d.tyre[b.driven == D::Front ? 0 : 1].radius * .97, peak = b.kW * 1000;
    g.efficiency = float((b.box == X::Converter ? .90 : b.box == X::Single ? .95 : .935) - (b.driven == D::All ? .03 : 0) - (b.use == U::Classic ? .04 : 0));
    // the speed at which drag and rolling eat all of the power
    double v = 20; for (int i = 0; i < 400; ++i) { if (peak * g.efficiency < v * (.5 * 1.2 * d.air.area * d.air.drag * v * v + d.mass * G * d.tyre[0].roll * (1 + v * v / 5000))) break; v += .5; }
    const double held = b.topSpeed / 3.6; d.topSpeed = float(b.topSpeed);
    g.clutchNm = b.Nm * 1.55f; g.shift = b.box == X::DualClutch ? .08f : b.box == X::Converter ? (b.aids < 2 ? .55f : .18f) : b.use == U::Classic ? .42f : .30f; g.stall = b.box == X::Converter ? 1.9f : 1; g.inertia = float(.008 + b.Nm * 2e-5);
    if (b.box == X::Single) { const double all = e.redline * .97 * PI / 30 * r / std::min(held, v * 1.05); g.ratio = {1}; g.final = float(all); g.reverse = 1; g.up = 1e9f; g.down = 0; return; }
    const int n = std::max(1, b.gears), top = n <= 5 ? n : n == 6 ? (b.sport > .5 ? 6 : 5) : n - 2; const double vt = std::min(v, held * 1.10);
    const double last = b.rpmPower * (b.breath == B::Diesel ? .98 : 1.0) * PI / 30 * r / vt;
    const double perTon = b.kW / (d.mass / 1000); double v1 = (38 + .10 * perTon) / 3.6; if (b.use == U::OffRoad || b.use == U::Utility) v1 *= .85; if (n <= 4) v1 *= 1.25 + .12 * (4 - n);
    const double first = std::max(last * std::pow(1.22, top - 1), e.redline * PI / 30 * r / v1);
    std::vector<double> all; for (int i = 0; i < n; ++i) { if (i < top) { const double t = top > 1 ? double(i) / (top - 1) : 0; all.push_back(first * std::pow(last / first, t * (1 + .28 * (1 - t)))); } else all.push_back(all.back() * .80); }
    g.final = float(clamp(all[size_t(top - 1)] / (top == n && n < 7 ? 1.0 : 1.03), 2.5, 4.9)); g.ratio.clear(); for (double a : all) g.ratio.push_back(float(a / g.final)); g.reverse = g.ratio[0] * .92f;
    g.up = e.redline * .985f; g.down = std::max(e.idle * 1.45f, std::min(b.rpmTorque[0] * .72f, .30f * b.redline));
}
}  // namespace

DriveSpec driveSpec(const DriveBrief& b, const VehicleMesh& m) {
    DriveSpec d; d.name = b.name; d.use = b.use; const Shape o = outline(m);
    const bool high = o.height > 1.62, electric = b.engine == E::Electric, mid = b.driven == D::Rear && b.front < .44f; const double sport = b.sport;
    d.mass = b.massKg > 0 ? b.massKg : m.curbMassKg > 0 ? m.curbMassKg : 1500;
    for (int k = 0; k < 3; ++k) { d.bodyLo[k] = o.lo[k]; d.bodyHi[k] = o.hi[k]; }
    // ---- wheels and tyres, off the mesh
    static const float gripOf[8] = {.98f, 1.08f, 1.24f, .84f, .86f, .90f, .93f, 1.03f}, slipOf[8] = {.125f, .11f, .095f, .165f, .15f, .14f, .135f, .125f};
    for (int a = 0; a < 2; ++a) {
        auto& t = d.tyre[a]; auto& x = d.axle[a]; const auto& parts = a && !m.wheelRear.empty() ? m.wheelRear : m.wheel; const auto& w = m.wheels[a ? 2 : 0]; const auto& w2 = m.wheels[a ? 3 : 1];
        x.z = .5f * (w.pos[2] + w2.pos[2]); x.half = .5f * std::fabs(w.pos[0] - w2.pos[0]); t.radius = a && m.wheelRadiusRear > 0 ? m.wheelRadiusRear : m.wheelRadius > 0 ? m.wheelRadius : std::max(.2f, w.pos[1]);
        float lo = 9, hi = -9, rim = 0, disc = 0; for (auto& p : parts) { const bool tyre = p.name.rfind("Tyre", 0) == 0 && p.name != "Tyre_Wall"; for (auto& v : p.verts) { const float q = std::hypot(v.pos[1], v.pos[2]); if (tyre && q > .55f * t.radius) { lo = std::min(lo, v.pos[0]); hi = std::max(hi, v.pos[0]); } if (p.name == "Rim") rim = std::max(rim, q); if (p.name.rfind("Brake_Disc", 0) == 0) disc = std::max(disc, q); } }
        t.width = hi > lo ? clamp(hi - lo, .12, .42) : .22f; t.rim = rim > .1f ? rim : .7f * t.radius; d.brakes.disc[a] = disc > .08f ? disc : t.rim * (a ? .66f : .70f);
        const double mu = gripOf[int(b.use)] * (1 + .06 * (sport - .5));
        t.grip[0] = float(mu * (b.use == U::Classic || b.use == U::OffRoad ? 1.04 : b.use == U::Super || b.use == U::Sport ? 1.15 : 1.12)); t.grip[1] = float(mu * (high ? .95 : 1)); t.slip[1] = slipOf[int(b.use)]; t.slip[0] = t.slip[1] * .82f;
        t.slide[0] = b.use == U::OffRoad ? .86f : .78f; t.slide[1] = b.use == U::Super ? .84f : .88f; t.loadLoss = float(.15 - .05 * sport); t.wet = b.use == U::Super ? .64f : b.use == U::Classic ? .62f : .72f; t.dirt = b.use == U::OffRoad ? .74f : b.use == U::Rally ? .68f : b.use == U::Utility ? .64f : .54f;
        t.roll = b.use == U::Classic ? .014f : b.use == U::OffRoad ? .0155f : electric ? .0085f : b.use == U::Super ? .012f : .0105f; t.pressure = b.use == U::OffRoad ? 2.1f : electric ? 2.8f : b.use == U::Classic ? 1.9f : 2.4f;
        t.stiffness = float((130000 + 480000 * t.width) * (b.use == U::OffRoad ? .85 : b.use == U::Classic ? .85 : 1)); t.damping = 420; t.relax[1] = float(.9 * t.radius + .06); t.relax[0] = .38f * t.relax[1];
        const double wheel = 9 + 44 * t.width * t.radius / .34 + (b.use == U::OffRoad || b.use == U::Utility ? 6 : 0); t.inertia = float(wheel * t.radius * t.radius * .62 + .05);
        x.type = b.axle[a]; d.unsprung[a] = float(wheel + 14 + d.mass * .004 + (x.type == S::SolidAxle ? 26 : x.type == S::Multilink ? 3 : 0));
    }
    const double wb = d.axle[0].z - d.axle[1].z, L = o.hi[2] - o.lo[2], W = o.width, H = o.height;
    // ---- mass
    d.com[0] = 0; d.com[2] = float(d.axle[1].z + b.front * wb);
    d.com[1] = float(H * (b.use == U::OffRoad ? .395 : b.use == U::Utility ? .385 : high ? .385 : mid || b.use == U::Super ? .372 : .374) * (electric ? .87 : b.engine == E::Flat6 || b.engine == E::Flat4 ? .95 : 1));
    const double yaw = d.mass * (L * L + W * W) / 12 * (mid ? .70 : b.front < .47f ? .75 : electric ? .74 : .80);
    d.inertia[1] = float(yaw); d.inertia[0] = float(yaw * (high ? .97 : .93)); d.inertia[2] = float(.068 * d.mass * (W * W + H * H));
    for (auto& s : m.sockets) if (s.name == "SKT_Camera_Driver") { d.driver[1] = s.pos[0]; d.driver[2] = s.pos[1] - .45f; d.driver[3] = s.pos[2] - .05f; }
    // ---- air
    { static const double cd[8] = {.27, .31, .335, .41, .46, .37, .30, .38}; double c = cd[int(b.use)]; if (high && b.use == U::Comfort) c = H > 1.72 ? .31 : .33; if (electric) c -= .025; if (H > 1.9 && b.use == U::Utility) c = .34; d.air.drag = float(c); d.air.area = float(o.area); d.air.height = float(.42 * H); d.air.side = float(L * H * .72);
      const double press = b.use == U::Super ? 1 : b.use == U::Sport || b.use == U::Rally ? ramp(.55, .95, sport) * .55 : 0; d.air.lift[0] = float(mix(b.use == U::Classic ? .17 : .06, -.14, press)); d.air.lift[1] = float(mix(b.use == U::Classic ? .13 : .07, -.24, press)); }
    // ---- springs, dampers, bars
    const double f0 = b.use == U::OffRoad ? 1.18 : b.use == U::Utility ? 1.28 : 1.0 + .88 * sport, zeta = .28 + .17 * sport, grav[2] = {b.front, 1 - b.front};
    double springRoll = 0, axis[2];
    for (int a = 0; a < 2; ++a) {
        auto& x = d.axle[a]; auto& t = d.tyre[a]; const double corner = .5 * d.mass * grav[a] - d.unsprung[a], f = a ? f0 * (b.use == U::Utility ? 1.32 : 1.13) : f0; t.load = float(.5 * d.mass * grav[a] * G);
        const double ride = std::pow(2 * PI * f, 2) * corner; x.spring = float(ride * t.stiffness / (t.stiffness - ride));      // tyre and spring in line give the frequency
        const double cc = 2 * std::sqrt(x.spring * corner); x.bump = float(zeta * .62 * cc); x.rebound = float(zeta * 1.38 * cc); x.stop = float(x.spring * 5 + 60000);
        x.rollCentre = float(x.type == S::SolidAxle ? .78 * t.radius : x.type == S::TwistBeam ? .16 : x.type == S::Multilink ? .10 : x.type == S::Wishbone ? .055 : .07); if (high && x.type != S::SolidAxle) x.rollCentre += .03f;
        x.camberGain = float(x.type == S::SolidAxle ? 0 : x.type == S::Wishbone ? -.55 : x.type == S::Multilink ? -.50 : x.type == S::TwistBeam ? -.15 : -.30);
        x.camber = float(x.type == S::SolidAxle ? 0 : -(.005 + .022 * sport * (b.use == U::Super ? 1.2 : 1)) - (a ? .004 : 0)); x.toe = float(a ? .0018 : b.driven == D::Front ? -.0004 : .0008); if (x.type == S::SolidAxle && a) x.toe = 0; x.anti = a ? .45f : .28f;
        x.caster = b.use == U::Classic ? .04f : float(.07 + .05 * sport); x.trail = float(t.radius * std::sin(x.caster)); x.scrub = b.driven == D::Front ? -.004f : .012f; x.steerAxis = .21f; axis[a] = x.rollCentre; springRoll += .5 * x.spring * 4 * x.half * x.half;
    }
    const double arm = std::max(.12, d.com[1] - (axis[0] * b.front + axis[1] * (1 - b.front))), sprung = d.mass - 2 * (d.unsprung[0] + d.unsprung[1]);
    const double lean = (6.6 - 5.0 * sport + (b.use == U::OffRoad ? 1.2 : b.use == U::Classic ? .9 : 0)) * PI / 180, want = sprung * G * arm * (1 / lean + 1);
    // the front takes a little more of the roll than its share of the weight: the car pushes gently before it lets go
    const double share = clamp(b.front + (b.driven == D::Front ? -.10 : b.driven == D::All ? .01 : .055) + (b.use == U::OffRoad ? .03 : 0), .35, .75);
    for (int a = 0; a < 2; ++a) { auto& x = d.axle[a]; const double tw = 2 * x.half, own = .5 * x.spring * tw * tw, need = want * (a ? 1 - share : share); x.bar = float(std::max(x.type == S::SolidAxle && a ? 0.0 : 500.0, (need - own) / (tw * tw))); }
    (void)springRoll;
    // ---- steering, and how far the wheels may come up: as far as the car's own arches let them
    d.steering.ratio = float(b.use == U::Classic ? 18.5 : b.use == U::OffRoad || b.use == U::Utility ? 17 : mix(16, 12.2, sport)); d.steering.assist = b.use == U::Classic ? .1f : .75f;
    { const float marg = .004f; float lock = high || b.use == U::OffRoad ? .64f : .61f; const float most = b.use == U::OffRoad ? .13f : .10f; float turned = 0;
      for (;; lock -= .045f) { turned = std::min(wheelBumpLimit(m, 0, lock, most, marg), wheelBumpLimit(m, 0, -lock * .86f, most, marg)); if (turned >= .030f || lock < .47f) break; }
      d.steering.lock = lock; d.steering.turns = float(2 * lock * .93 * d.steering.ratio / (2 * PI));
      for (int a = 0; a < 2; ++a) { auto& x = d.axle[a]; const float free = std::max(.035f, wheelBumpLimit(m, a ? 2 : 0, 0, most, marg)); x.up = std::min(free, float(b.use == U::OffRoad ? .13 : b.use == U::Utility ? .10 : .095 - .03 * sport)); x.upTurned = a ? x.up : std::min(x.up, std::max(.022f, turned)); x.down = float(b.use == U::OffRoad ? .14 : .10 - .025 * sport); } }
    // ---- engine, gears, who drives what
    engineOf(b, d); gearsOf(b, d); d.driven = b.driven; d.frontDrive = b.driven == D::Front ? 1.f : b.driven == D::Rear ? 0.f : b.use == U::Rally ? .5f : b.use == U::OffRoad || b.use == U::Utility ? .42f : electric ? .45f : .38f;
    { auto open = DriveSpec::Diff{float(12 + b.Nm * .02), .06f, .06f}; auto lsd = DriveSpec::Diff{float(35 + 50 * sport), float(.18 + .22 * sport), float(.12 + .16 * sport)}; d.diff[0] = d.diff[1] = open; if (b.driven != D::Front && !electric && (sport > .53 || b.use == U::Classic || b.use == U::Rally)) d.diff[1] = lsd; if (b.driven == D::Front && sport > .62) d.diff[0] = {30, .20f, .08f}; if (b.driven == D::All) { d.centre = b.use == U::Rally ? DriveSpec::Diff{90, .35f, .25f} : b.use == U::OffRoad || b.use == U::Utility ? DriveSpec::Diff{120, .30f, .2f} : DriveSpec::Diff{50, .25f, .1f}; if (b.use == U::OffRoad) d.diff[1] = {80, .35f, .25f}; } }
    // ---- brakes: enough to lock the front wheels on dry road, the rear ones a little less eager
    { const double mu = d.tyre[0].grip[0], nf = d.mass * G * (b.front + mu * d.com[1] / wb), nr = std::max(.08 * d.mass * G, d.mass * G - nf); const double over = b.use == U::Classic ? 1.04 : 1.22;
      d.brakes.torque[0] = float(.5 * mu * nf * d.tyre[0].radius * over); d.brakes.torque[1] = float(.5 * mu * nr * d.tyre[1].radius * over * (b.aids ? .98 : .86)); d.brakes.hand = float(.5 * d.mass * G * (1 - b.front) * d.tyre[1].radius * 1.05);
      for (int a = 0; a < 2; ++a) { const double q = d.brakes.disc[a], kg = 7850 * PI * q * q * .7 * (a ? .018 : .024); d.brakes.heat[a] = float(kg * 490 + 900); d.brakes.cool[a] = float(q * q * (a ? 620 : 820)); }
      d.brakes.fade = b.use == U::Classic ? 380.f : b.use == U::Super ? 680.f : float(450 + 180 * sport); d.brakes.abs = b.aids > 0; }
    d.traction = d.stability = b.aids > 1;
    // ---- cooling, tank
    { const double out = electric ? b.kW * 60 : b.kW * 1000 * d.engine.heat / .33, k = out / 72; d.cooling[0] = float(.30 * k); d.cooling[1] = float(.70 * k / 30); }
    d.fuel = electric ? (b.use == U::City ? 42.f : 77.f) : float(clamp(std::round(28 + d.mass * .018 + b.kW * .03), 38, 95)); d.fuelAt[0] = 0; d.fuelAt[1] = .33f; d.fuelAt[2] = electric ? .5f * (d.axle[0].z + d.axle[1].z) : mid ? float(d.com[2] + .35) : d.axle[1].z + .42f;
    return d;
}
DriveSpec driveSpec(const Spec& s, const VehicleMesh& m) { return driveSpec(driveBrief(s), m); }

std::string driveText(const DriveSpec& d) {
    std::string t = "{\n"; char b[256]; auto num = [&](const char* k, double v, const char* end = ",") { std::snprintf(b, sizeof b, "  \"%s\": %.6g%s\n", k, v, end); t += b; }; auto str = [&](const char* k, const char* v) { std::snprintf(b, sizeof b, "  \"%s\": \"%s\",\n", k, v); t += b; };
    auto row = [&](const char* k, std::initializer_list<double> v, const char* end = ",") { t += std::string("  \"") + k + "\": ["; bool f = true; for (double q : v) { std::snprintf(b, sizeof b, "%s%.6g", f ? "" : ", ", q); t += b; f = false; } t += std::string("]") + end + "\n"; };
    str("name", d.name.c_str()); num("mass", d.mass); row("com", {d.com[0], d.com[1], d.com[2]}); row("inertia_pitch_yaw_roll", {d.inertia[0], d.inertia[1], d.inertia[2]}); row("unsprung", {d.unsprung[0], d.unsprung[1]}); row("body_lo", {d.bodyLo[0], d.bodyLo[1], d.bodyLo[2]}); row("body_hi", {d.bodyHi[0], d.bodyHi[1], d.bodyHi[2]});
    str("engine", engineTypeName(d.engine.type)); num("litres", d.engine.litres); t += "  \"torque\": ["; for (size_t i = 0; i < d.engine.full.size(); ++i) { std::snprintf(b, sizeof b, "%s[%.0f, %.1f]", i ? ", " : "", d.engine.full[i].rpm, d.engine.full[i].Nm); t += b; } t += "],\n";
    row("engine_drag", {d.engine.drag[0], d.engine.drag[1]}); num("idle", d.engine.idle); num("redline", d.engine.redline); num("limiter", d.engine.limiter); num("engine_inertia", d.engine.inertia); num("lag", d.engine.lag); num("off_boost", d.engine.offBoost); num("grams_per_kwh", d.engine.gramsPerKWh); num("regen_nm", d.engine.regenNm); num(d.engine.type == E::Electric ? "battery_kwh" : "fuel_litres", d.fuel); row("fuel_at", {d.fuelAt[0], d.fuelAt[1], d.fuelAt[2]}); row("cooling", {d.cooling[0], d.cooling[1]});
    str("gearbox", gearboxName(d.gearbox.type)); t += "  \"ratios\": ["; for (size_t i = 0; i < d.gearbox.ratio.size(); ++i) { std::snprintf(b, sizeof b, "%s%.4g", i ? ", " : "", d.gearbox.ratio[i]); t += b; } t += "],\n"; num("reverse", d.gearbox.reverse); num("final", d.gearbox.final); num("shift_seconds", d.gearbox.shift); num("clutch_nm", d.gearbox.clutchNm); num("efficiency", d.gearbox.efficiency);
    str("driven", drivenName(d.driven)); num("front_drive", d.frontDrive); row("diff_front", {d.diff[0].preload, d.diff[0].power, d.diff[0].coast}); row("diff_rear", {d.diff[1].preload, d.diff[1].power, d.diff[1].coast}); row("diff_centre", {d.centre.preload, d.centre.power, d.centre.coast});
    for (int a = 0; a < 2; ++a) { const auto& x = d.axle[a]; const auto& y = d.tyre[a]; const std::string p = a ? "rear_" : "front_"; auto k = [&](const char* n) { static thread_local std::string s; s = p + n; return s.c_str(); };
        str(k("suspension"), suspensionName(x.type)); row(k("wheels_z_half_track"), {x.z, x.half}); num(k("spring"), x.spring); num(k("bar"), x.bar); row(k("damper_bump_rebound_knee_fast"), {x.bump, x.rebound, x.knee, x.fast}); row(k("travel_up_turned_down"), {x.up, x.upTurned, x.down}); num(k("bump_stop"), x.stop); row(k("camber_toe_gain"), {x.camber, x.toe, x.camberGain}); num(k("roll_centre"), x.rollCentre); num(k("anti"), x.anti);
        row(k("tyre_radius_width_rim"), {y.radius, y.width, y.rim}); num(k("wheel_inertia"), y.inertia); row(k("tyre_stiffness_damping"), {y.stiffness, y.damping}); num(k("tyre_load"), y.load); row(k("grip_along_across"), {y.grip[0], y.grip[1]}); num(k("load_loss"), y.loadLoss); row(k("peak_slip"), {y.slip[0], y.slip[1]}); row(k("slide"), {y.slide[0], y.slide[1]}); row(k("relaxation"), {y.relax[0], y.relax[1]}); num(k("rolling"), y.roll); num(k("wet"), y.wet); num(k("dirt"), y.dirt); num(k("brake_nm"), d.brakes.torque[a]); }
    num("steering_ratio", d.steering.ratio); num("steering_lock", d.steering.lock); num("steering_turns", d.steering.turns); num("handbrake_nm", d.brakes.hand); num("abs", d.brakes.abs); num("traction", d.traction); num("stability", d.stability);
    num("frontal_area", d.air.area); num("drag_coefficient", d.air.drag); row("lift", {d.air.lift[0], d.air.lift[1]}); num("top_speed_kmh", d.topSpeed, ""); return t + "}\n";
}

}  // namespace vg
