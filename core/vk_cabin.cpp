// vk_cabin.cpp - the cabin of a runtime body (see vk_cabin.h).
//
// Layout: CabinPlan holds the seating position (the rules of the old rounded box cabin, which the random recipe tests
// have proven) and the measured door openings. Every piece then is a function that fills a Msh of its own; buildCabin
// runs them side by side and joins them in a fixed order.
#include "vk_cabin.h"
#include "vk_bodyaux.h"
#include "vk_cabin_mesh.h"
#include <cstring>
#include <map>
#include <mutex>
#include <algorithm>
#include <string>

namespace vg::gen {
using namespace cab;

enum Theme { TH_CLASSIC, TH_MODERN, TH_SPORT, TH_UPRIGHT };

// The layouts. Each one builds on a theme (seat, trim and lining follow it) and replaces what gives a cabin its period:
// dashboard section, instruments, steering wheel, console, displays.
enum Look { LK_AUTO, LK_MODERN, LK_SPORT, LK_DRIVER, LK_UPRIGHT, LK_RETRO, LK_HYPER, LK_PANORAMA, LK_COCKPIT, LK_FIELD, LK_COUNT };
static int themeOf(const Design& d) {
    static const int base[LK_COUNT] = {-1, TH_MODERN, TH_SPORT, TH_CLASSIC, TH_UPRIGHT, TH_CLASSIC, TH_SPORT, TH_MODERN, TH_CLASSIC, TH_UPRIGHT};
    if (d.cabin > 0 && d.cabin < LK_COUNT) return base[d.cabin];
    const std::string& s = d.style;
    if (s == "van" || s == "pickup" || s == "offroad") return TH_UPRIGHT;
    if (d.k_rail < 0.0545 && s != "supercar" && s != "suv") return TH_CLASSIC;   // tight roof radii: an older, boxier car
    if (s == "supercar" || s == "fastback_gt" || s == "rear_engine") return TH_SPORT;
    return TH_MODERN;
}

void addCabinMaterials(std::vector<Material>& mats, const Design& d) {
    Material b{};
    for (auto& m : mats) if (m.name == "Dash_Soft") b = m;
    if (b.name.empty()) return;
    const int th = themeOf(d);
    for (auto& m : mats) if (m.role == R_LEATHER) m.flags |= th == TH_CLASSIC ? MF_AGED : th == TH_SPORT ? MF_NAPPA : 0;      // which scanned leather it wears (vk_detail)
    auto add = [&](const char* n, float r, float g, float bl, float metal, float rough, float cc = 0) -> Material& {
        Material m = b;
        m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = bl; m.metallic = metal; m.roughness = rough; m.clearcoat = cc; m.clearcoatRoughness = 0.04f;
        mats.push_back(m);
        return mats.back();
    };
    auto glow = [&](const char* n, float r, float g, float bl) {
        Material& m = add(n, 0.02f, 0.02f, 0.02f, 0, 0.4f);
        m.emissive[0] = r; m.emissive[1] = g; m.emissive[2] = bl; m.emissiveStrength = 1; m.flags |= MF_EMISSIVE | MF_SCREEN;
    };
    add("Dash_Plastic", 0.030f, 0.030f, 0.033f, 0, 0.50f);
    add("Dash_Gloss", 0.006f, 0.006f, 0.007f, 0, 0.10f, 1);
    add("Dash_Metal", 0.62f, 0.62f, 0.64f, 1, 0.30f);
    const int lk = d.cabin;
    if (lk == LK_RETRO) add("Dash_Trim_Burl", 0.270f, 0.112f, 0.038f, 0, 0.22f, 1);             // polished walnut
    else if (lk == LK_PANORAMA) add("Dash_Trim_Weave", 0.34f, 0.33f, 0.31f, 0, 0.80f);           // light woven cloth
    else if (lk == LK_FIELD) add("Dash_Trim", 0.16f, 0.17f, 0.165f, 0.3f, 0.5f);           // painted steel
    else if (lk == LK_HYPER) add("Dash_Trim_Carbon", 0.022f, 0.023f, 0.026f, 0.6f, 0.22f, 1);     // carbon fibre
    else if (th == TH_CLASSIC) add("Dash_Trim", 0.115f, 0.118f, 0.125f, 0.35f, 0.42f);         // anthracite
    else if (th == TH_SPORT) add("Dash_Trim_Carbon", 0.050f, 0.053f, 0.060f, 0.55f, 0.28f, 1);   // dark lacquered fibre
    else if (th == TH_UPRIGHT) add("Dash_Trim_Plastic", 0.20f, 0.205f, 0.21f, 0.15f, 0.45f);      // light grey plastic
    else add("Dash_Trim_Walnut", 0.150f, 0.082f, 0.043f, 0, 0.42f, 0.35f);                       // open pore walnut
    if (th == TH_SPORT) add("Dash_Thread", 0.55f, 0.035f, 0.025f, 0, 0.7f); else add("Dash_Thread", 0.50f, 0.48f, 0.44f, 0, 0.7f);
    add("Dash_Rubber", 0.014f, 0.014f, 0.015f, 0, 0.85f);
    add("Dash_Webbing", 0.060f, 0.060f, 0.063f, 0, 0.75f);
    add("Dash_Chrome", 0.80f, 0.80f, 0.81f, 1, 0.09f);
    add("Dash_Mirror", 0.86f, 0.87f, 0.88f, 1, 0.02f);
    add("Dash_Lens", 0.62f, 0.62f, 0.60f, 0, 0.25f, 1);
    add("Floor_Mat", 0.050f, 0.050f, 0.054f, 0, 0.95f);
    if (th == TH_SPORT) add("Headliner_Suede", 0.060f, 0.060f, 0.064f, 0, 0.9f); else add("Headliner_Cloth", 0.40f, 0.385f, 0.36f, 0, 0.9f);
    glow("Dash_UI_White", 1.7f, 1.75f, 1.8f);
    if (lk == LK_COCKPIT) glow("Dash_UI_Accent", 0.10f, 1.5f, 0.45f);
    else if (th == TH_CLASSIC) glow("Dash_UI_Accent", 1.5f, 0.55f, 0.08f); else glow("Dash_UI_Accent", 0.12f, 0.75f, 1.7f);
    glow("Dash_UI_Red", 1.9f, 0.10f, 0.05f);
    glow("Dash_UI_Dim", 0.10f, 0.13f, 0.17f);
}

constexpr double kEyeOverCushion = 0.66;

struct CabinPlan {
    const Body& b; const Design& d; const HalfMesh& hm;
    double f; int theme, look;
    bool van, sport, four, fine;       // fine: stitches, digits and other close-up work
    struct Mat {
        int carpet, mat, soft, leather, leather2, head, plastic, gloss, metal, trim, thread, rubber, belt, lens, white, accent, red, dim, chrome, mirror;
    } m;
    double hp, yFloor, yBelt, zCowl, zToe, zDashF, zDash, yDash, yDashB, zHpF, zHpR, zFloorR, xDrv, xRear, yCush, yCushR, xFloor, zB;
    bool rear, third;
    double yCon, wCon;                 // console top and half width
    V wheel; double tilt;              // steering wheel centre, lean of its rim
    // what moves on its own, gathered while the jobs run side by side
    struct Moves { std::mutex lock; std::vector<Part> part; std::vector<Screen> screen; };
    std::shared_ptr<Moves> moves = std::make_shared<Moves>();
    // door openings along z: lower edge, upper edge and half width there
    struct Door { bool ok = false; double z0 = 0, z1 = 0; std::vector<double> yb, yt, xg; } door[2];

    int n(double k, int lo) const { return std::max(lo, int(std::lround(k / f))); }
    double xin(double z, double y) const { return b.X(z, y) - 0.075; }
    double top(double x, double z) const { return b.top_y(std::fabs(x), z); }
    // half width of the skin at a height, also above the belt line
    double skin(double z, double y) const {
        double ye = b.y_e(z);
        if (y < ye - 0.02) return b.X(z, y);
        double lo = 0, hi = b.x_e(z);
        for (int i = 0; i < 26; ++i) { double c = 0.5 * (lo + hi); (b.top_y(c, z) > y ? lo : hi) = c; }
        return y < ye ? std::max(lo, b.X(z, y) - 0.04) : lo;
    }
    double doorAt(const Door& D, const std::vector<double>& t, double z) const {
        double q = clamp01((z - D.z0) / (D.z1 - D.z0)) * double(t.size() - 1); size_t i = std::min(t.size() - 2, size_t(q));
        return mix(t[i], t[i + 1], q - double(i));
    }
    // clear half width between the door cards (or the side trim where there is no door)
    double side(double z, double y) const {
        double x = b.X(z, std::min(y, b.y_e(z) - 0.03)) - 0.055;
        const Door& D = door[0];
        if (D.ok) x = std::min(x, doorAt(D, D.xg, z) - (z < D.z1 + 0.03 ? 0.024 : 0.012));
        return x;
    }
    struct Tub { double zh, R, xl; };
    Tub tub(int axle) const {
        double zh = axle == 0 ? d.zF : d.zR, yh = axle == 0 ? d.rf : d.rr, R = axle == 0 ? d.Raf : d.Rar;
        return {zh, R + 0.075, b.X(zh, yh) - (axle == 0 ? d.tuck_f : d.tuck_r) - (axle == 0 ? d.twf : d.twr) - 0.135};
    }
    CabinPlan(const Body& B, const HalfMesh& H, double lod) : b(B), d(B.d), hm(H), f(np_interp(lod, {1.0, 1.5, 2.2, 3.4}, {1.18, 1.7, 3.3, 4.5})) { if (d.style == "van") f *= 1.19; }   // a van has a third row to pay for
};

// ------------------------------------------------------------------ plan
std::shared_ptr<const CabinPlan> planCabin(const Body& b, const HalfMesh& hm, const std::function<int(const char*)>& mat, double lodScale) {
    auto pp = std::make_shared<CabinPlan>(b, hm, lodScale);
    CabinPlan& p = *pp;
    const Design& D = b.d;
    const std::string& style = D.style;
    auto M = [&](const char* n) { return std::max(0, mat(n)); };
    auto any = [&](std::initializer_list<const char*> L) { for (const char* n : L) if (mat(n) > 0) return mat(n); return 0; };      // the one this cabin has (0 is the car's paint: not found)
    p.m = {M("Carpet"), M("Floor_Mat"), M("Dash_Soft"), M("Leather_Main"), M("Leather_Secondary"), any({"Headliner_Cloth", "Headliner_Suede"}), M("Dash_Plastic"), M("Dash_Gloss"), M("Dash_Metal"),
           any({"Dash_Trim", "Dash_Trim_Burl", "Dash_Trim_Weave", "Dash_Trim_Carbon", "Dash_Trim_Plastic", "Dash_Trim_Walnut"}), M("Dash_Thread"), M("Dash_Rubber"), M("Dash_Webbing"), M("Dash_Lens"), M("Dash_UI_White"), M("Dash_UI_Accent"), M("Dash_UI_Red"), M("Dash_UI_Dim"), M("Dash_Chrome"), M("Dash_Mirror")};
    p.theme = themeOf(D); p.look = D.cabin > 0 && D.cabin < LK_COUNT ? D.cabin : LK_AUTO; p.van = style == "van"; p.sport = p.theme == TH_SPORT; p.fine = lodScale < 1.3;
    p.four = bool(hm.st.z_B); p.zB = p.four ? *hm.st.z_B : hm.st.z_dr;

    double hp = 0.22;
    if (style == "supercar") hp = 0.11;
    else if (style == "fastback_gt") hp = 0.16;
    else if (style == "fastback") hp = 0.17;
    else if (style == "hatch") hp = 0.24;
    else if (style == "suv") hp = 0.30;
    else if (style == "offroad" || style == "pickup") hp = 0.32;
    else if (style == "rear_engine") hp = 0.15;
    else if (style == "van") hp = 0.34;
    p.hp = hp;
    p.yFloor = D.y_sill + (p.van ? 0.20 : 0.075);   // a van's cabin sits on top of the front wheels
    p.zCowl = D.z_cowl; p.yBelt = D.y_belt_f;
    p.zToe = p.zCowl - 0.20; p.zDashF = p.zCowl - 0.02;
    double hf = p.zCowl - (style == "supercar" ? 1.0 : 1.10);
    if (hm.st.z_B) {
        const double lead = D.form ? std::clamp(p.zCowl - *hm.st.z_B - 0.92, 0.10, 0.265) : 0.10;
        hf = std::max(hf, *hm.st.z_B + lead);
    }
    if (style == "pickup")   // a very short cab: the front seats move up until their backrests clear the cab's rear glass
        while (hf < p.zCowl - 0.86 && p.top(0.45, hf - 0.40) - 0.065 < p.yFloor + hp + 0.62) hf += 0.02;
    bool rear = style != "supercar";
    double hr = hf - 0.84;
    double lim = D.z_blb + (!D.is_hatch ? 0.30 : 0.0);
    if (style == "hatch" || style == "suv" || style == "offroad" || style == "fastback" || style == "fastback_gt" || style == "wagon" || p.van)
        lim = std::max(D.z_tail + 0.55, D.z_rhdr - 0.25);
    if (rear && hr - 0.32 < lim) { hr = lim + 0.32; if (hf - hr < 0.66) rear = false; }
    if (style == "pickup" ? bool(hm.st.z_B) : !rear && style != "supercar") {   // a bench: as far back as its backrest clears the glass, front seats up to 6 cm forwards
        const bool four = bool(hm.st.z_B); const double yb = p.yFloor + hp + (style == "pickup" ? 0.04 : -0.02) - (four ? 0 : 0.10), need = style == "pickup" ? 0.66 : four ? 0.64 : 0.60;
        rear = true; hr = hf - 0.84;
        while (hf + 0.06 - hr >= need && (p.top(0.45, hr - 0.36) - 0.065 < yb + 0.50 || hr - 0.42 < (D.open_bed ? D.z_split + 0.04 : D.z_tail + 0.30))) hr += 0.02;
        if (hf - hr < need) { hf = std::min(hf + 0.06, hr + need); rear = hf - hr > need - 0.005; }
    }
    p.zHpF = hf; p.zHpR = hr; p.rear = rear;
    p.zDash = p.zCowl - std::clamp(p.zCowl - hf - 0.63, 0.36, 0.47);      // a seat close to the screen gets a shallower dash, not a wheel in its lap
    p.xDrv = std::min(0.37, 0.5 * p.xin(hf, p.yBelt - 0.05));
    if (D.form && (p.van || D.open_bed || style == "offroad" || style == "suv")) {
        // Raise the seat with the belt line only where there is headroom.
        const double reserve = p.top(p.xDrv, hf - 0.22) - p.yFloor - hp - 1.015;
        hp += std::clamp(reserve, 0.0, 0.085);
        p.hp = hp;
    }
    {   // what the driver sees decides the height of the seat: eyes 66 cm over the cushion, a head under the cloth, the road
        // over the dash, and the dials not deep below it. Eyes and dash first, comfort second.
        const double dash = D.y_cowl - 0.015, roof = p.top(p.xDrv, hf - 0.02) - 0.0405 - 0.100;
        const double hdr = p.top(p.xDrv, D.z_hdr) - 0.065 - std::max(0.0, D.z_hdr - hf + 0.02) * 0.16;      // 9 degrees of sky under the header
        double e = p.yFloor + hp + kEyeOverCushion;
        e = std::min(e, dash + 0.345); e = std::max(e, std::min(dash + 0.200, e + 0.07)); e = std::min({e, roof, hdr});
        hp = std::max(0.075, e - kEyeOverCushion - p.yFloor); p.hp = hp;
    }
    p.yCush = p.yFloor + hp;
    p.zFloorR = rear ? hr - 0.42 : hf - 0.45;
    if (D.is_hatch && style != "fastback" && style != "fastback_gt") p.zFloorR = D.z_tail + 0.30;
    p.xFloor = 1e9;
    for (double z : np_linspace(p.zFloorR, p.zToe, 12)) p.xFloor = std::min(p.xFloor, p.xin(z, p.yFloor + 0.1));
    p.yDashB = p.yFloor + 0.30; p.yDash = D.y_cowl - 0.015;
    p.xRear = std::min(p.xDrv, 0.5 * p.xin(hr, p.yBelt - 0.05) + 0.02);
    double yr = std::min(p.yCush + 0.04, p.top(p.xRear, hr - 0.1) - 0.945);
    p.yCushR = std::max(yr, p.yFloor + 0.14);
    p.third = p.van && rear && hr - 0.90 - 0.45 > D.z_tail + 0.35;   // a van's third row over the rear axle
    p.yCon = p.yCush + (p.sport ? 0.065 : 0.03); p.wCon = std::min(0.105, p.xDrv - 0.262);
    if (p.look == LK_RETRO || p.look == LK_FIELD) p.yCon = std::min(p.yCush - 0.02, p.yFloor + (p.look == LK_RETRO ? 0.185 : 0.165));      // only the tunnel
    if (p.look == LK_RETRO) p.yDashB = std::max(p.yDashB, p.yDash - 0.235);
    if (p.look == LK_HYPER) p.yDashB = std::max(p.yDashB, p.yDash - 0.270);
    p.tilt = p.theme == TH_UPRIGHT ? 0.52 : 0.40;
    double yw = std::min(p.yCush + 0.37, p.yDash - 0.055);
    p.wheel = {p.xDrv, yw, p.zDash - 0.225};
    if (p.look == LK_PANORAMA || p.look == LK_HYPER) {     // the instruments are read over the rim here: it stands so low that its top ends at the lower edge of the glass
        const double cs = std::cos(p.tilt), sn = std::sin(p.tilt), hy = p.look == LK_HYPER, r = hy ? 0.80 * 0.170 : 0.92 * 0.184, ye = p.yCush + kEyeOverCushion, ze = hf - 0.02, zd = p.zDash - (hy ? 0.045 : 0.024);
        const double edge = p.yDash + (hy ? 0.012 - 0.049 : 0.030 - 0.061) + 0.010, zt = p.wheel.z + sn * r, yt = ye + (edge - ye) * (zt - ze) / (zd - ze);
        p.wheel.y = std::clamp(yt - cs * (r + 0.016) - 0.012, std::max(yw - 0.085, p.yCush + 0.255), yw);
    }

    // ---- door openings, measured on the panel itself in 24 slices
    const int labs[2] = {LB_DOOR_F, LB_DOOR_R};
    for (int k = 0; k < (p.four ? 2 : 1); ++k) {
        auto& R = p.door[k];
        std::vector<char> on(hm.P.size(), 0);
        for (size_t t = 0; t < hm.T.size(); ++t) if (hm.L[t] == labs[k]) for (int c : hm.T[t]) on[size_t(c)] = 1;
        R.z0 = 1e9; R.z1 = -1e9;
        for (size_t i = 0; i < on.size(); ++i) if (on[i]) { R.z0 = std::min(R.z0, hm.P[i].z); R.z1 = std::max(R.z1, hm.P[i].z); }
        if (R.z1 - R.z0 < 0.3) continue;
        const int N = 24;
        std::vector<double> yb(N + 1, 1e9), yt(N + 1, -1e9), xg(N + 1, 0);
        for (size_t i = 0; i < on.size(); ++i) if (on[i]) {
            const Vec3& q = hm.P[i];
            double u = (q.z - R.z0) / (R.z1 - R.z0) * N;
            for (int j = std::max(0, int(std::floor(u - 0.2))); j <= std::min(N, int(std::ceil(u + 0.2))); ++j) {
                if (std::fabs(u - j) > 0.8) continue;
                yb[size_t(j)] = std::min(yb[size_t(j)], q.y);
                if (q.y > yt[size_t(j)]) { yt[size_t(j)] = q.y; xg[size_t(j)] = q.x; }
            }
        }
        bool ok = true;
        for (int j = 0; j <= N; ++j) if (yb[size_t(j)] > 1e8) ok = false;
        if (!ok) continue;
        // smooth, on the safe side: the lower edge never below, the upper one never above its neighbours' mean
        auto smooth = [&](std::vector<double>& v, int dir) {
            for (int it = 0; it < 3; ++it) { auto w = v; for (int j = 0; j <= N; ++j) { double a = (w[size_t(std::max(0, j - 1))] + w[size_t(j)] * 2 + w[size_t(std::min(N, j + 1))]) * 0.25; v[size_t(j)] = dir > 0 ? std::max(w[size_t(j)], a) : dir < 0 ? std::min(w[size_t(j)], a) : a; } }
        };
        smooth(yb, 1); smooth(yt, -1); smooth(xg, -1);
        R.yb = yb; R.yt = yt; R.xg = xg; R.ok = true;
        if (p.yFloor > *std::min_element(yb.begin(), yb.end()) + 0.03) p.xFloor = std::min(p.xFloor, *std::min_element(xg.begin(), xg.end()) - 0.045);   // a high floor ends inside the door cards
    }
    return pp;
}
double cabinFloor(const CabinPlan& p) { return p.yFloor; }
double cabinEye(const CabinPlan& p) { return p.yCush + kEyeOverCushion; }
void cabinSeat(const CabinPlan& p, double* x, double* y, double* z) { *x = p.xDrv; *y = p.yCush; *z = p.zHpF; }

// ------------------------------------------------------------------ upholstered shells
// A cushion is a run of stations along a curve in the (z, y) plane; at each the same half profile across the car is set
// off along the curve's normal and closed towards a core line, so front, sides, top and back are one smooth skin.
struct Sta { P2 a, n, b; double w, h, pl; int zone; };   // surface point, normal, core; scale of width and of bolster height; pleat depth
struct Lat { double x, h, g; int zone; double pl = 1; };  // half profile: across, bolster height, fixed offset, share of the pleats
enum { Z_INSERT = 0, Z_BOLSTER = 1, Z_SIDE = 2 };

template <class Mf, class Xf> static void shell(Msh& m, const std::vector<Sta>& st, const std::vector<Lat>& lat, int nside, double bulge, Mf mat, Xf xf) {
    size_t f0 = m.F.size();
    const int L = int(lat.size()), K = L - 1 + nside + 1, R = 2 * K, n = int(st.size());
    auto pos = [&](int i, int j) {
        int k = j <= K ? j : R - j; double sg = j <= K ? 1 : -1;
        const Sta& s = st[size_t(i)];
        if (k == K) return xf(V{0, s.b.y, s.b.x}, i);
        const Lat& q = lat[size_t(std::min(k, L - 1))];
        P2 e = s.a + s.n * (q.h * s.h + q.g + (q.zone == Z_INSERT ? s.pl * q.pl : 0));
        double x = q.x * s.w;
        if (k >= L) { double t = double(k - L + 1) / nside; e = mix(e, s.b, t); x += bulge * std::sin(PI * t) * s.w; }
        return xf(V{sg * x, e.y, e.x}, i);
    };
    int base = int(m.P.size());
    sheet(m, n, R, pos, [&](int i, int j) { int k = j < K ? j : R - 1 - j; return mat(i, k >= L - 1 ? int(Z_SIDE) : lat[size_t(k)].zone, k, j < K); }, false, true);
    for (int e = 0; e < 2; ++e) {   // ends
        int r = base + (e ? (n - 1) * R : 0); V c{0, 0, 0};
        for (int j = 0; j < R; ++j) c = c + m.P[size_t(r + j)] * (1.0 / R);
        int t = m.v(c), mt = mat(e ? n - 2 : 0, int(Z_SIDE), L, true);
        for (int j = 0; j < R; ++j) { int a = r + j, b = r + (j + 1) % R; if (e) m.tri(t, a, b, mt); else m.tri(t, b, a, mt); }
    }
    m.outward(f0);
}
// path on the shell at a fixed place across (for piping and stitches)
static V onShell(const Sta& s, double x, double off) { P2 e = s.a + s.n * off; return {x * s.w, e.y, e.x}; }

static std::vector<double> pleated(const Curve& c, double ds, double dth, const std::vector<double>& gr, double w) {
    auto s = c.stations(ds, dth);
    std::vector<double> o;
    for (double q : s) { bool nearG = false; for (double g : gr) nearG = nearG || std::fabs(q - g) < 1.35 * w; if (!nearG) o.push_back(q); }
    for (double g : gr) for (double t : {-1.0, -0.42, 0.0, 0.42, 1.0}) o.push_back(g + t * w);
    std::sort(o.begin(), o.end());
    return o;
}
static double pleat(double s, const std::vector<double>& gr, double w, double depth) {
    double h = 0;
    for (double g : gr) { double t = (s - g) / (0.45 * w); h -= depth * std::exp(-t * t); }
    return h;
}

// lateral half profile of a single seat: insert of half width wi, seam, bolster of unit height up to the edge w
static std::vector<Lat> seatProfile(double w, double wi, int nb, int flutes, bool seam) {
    std::vector<Lat> o;
    if (flutes > 0) {
        double p = (wi - 0.008) / flutes;
        for (int k = 0; k < flutes; ++k) {
            o.push_back({k * p, 0, k ? -0.0052 : 0.001, Z_INSERT});
            for (double t : {0.14, 0.5, 0.86}) o.push_back({(k + t) * p, 0, t == 0.5 ? 0.0022 : -0.0006, Z_INSERT});
        }
    } else for (double t : {0.0, 0.5, 0.9}) o.push_back({t * wi, 0, 0.002 * (1 - t), Z_INSERT});
    if (seam) { o.push_back({wi - 0.0035, 0, -0.0005, Z_INSERT, 0.25}); o.push_back({wi, 0, -0.005, Z_BOLSTER}); o.push_back({wi + 0.0035, 0.03, -0.0005, Z_BOLSTER}); }
    else o.push_back({wi, 0, 0, Z_BOLSTER});
    // rise, crest and outer round of the bolster
    static const double X[] = {0.0, 0.22, 0.44, 0.66, 0.84, 0.96, 1.0}, H[] = {0.03, 0.30, 0.74, 1.0, 0.93, 0.62, 0.10};
    Pchip hx(std::vector<double>(X, X + 7), std::vector<double>(H, H + 7));
    double a = seam ? wi + 0.0035 : wi;
    for (int k = 1; k <= nb; ++k) { double t = double(k) / nb; t = 1 - std::pow(1 - t, 1.25); o.push_back({a + (w - a) * t, hx(t), 0, Z_BOLSTER}); }
    return o;
}

// ------------------------------------------------------------------ seats
struct SeatSize { double x, w, hb, rec; bool rest; };
// backrest height and width that stay inside roof, rear glass and side glass
static SeatSize fitSeat(const CabinPlan& p, double x, double zh, double yc, double w, bool rear, bool plain = false) {
    auto roof = [&](double xx, double z) { return p.top(xx, z) - 0.045; };
    {
        double yt = yc + 0.66, zt = zh - 0.30, xo = x + 0.5 * w;
        yt = std::min(yt, roof(x, zh - 0.15) - 0.06);
        double lim = xo;
        while (lim > 0.40 && p.top(lim, zt) < yt + 0.02) lim -= 0.005;
        if (lim < xo) { double q = xo - lim, in = std::min(q, std::max(0.0, x - 0.5 * w - 0.03)); x -= in; w -= std::min(0.12, 2.0 * (q - in)); }
    }
    const bool upright = p.d.uprightCab();
    const double rec = (upright ? (rear ? 18.0 : 16.0) : (rear ? 25.0 : 22.0)) * PI / 180;
    double r = roof(x, zh - 0.15), hb = std::max(0.42, std::min(rear ? 0.62 : 0.66, r - 0.12 - yc));
    auto clear = [&](double h, bool rest) {
        double t = h + (rest ? 0.19 : 0.0), zc = zh - 0.06 - t * std::sin(rec), y = yc + t * std::cos(rec), hw = 0.5 * (rest ? std::min(0.27, w * 0.55) : w);
        for (double dx : {-hw, 0.0, hw}) for (double dz : {-0.10, 0.0}) if (y + 0.015 > roof(x + dx, zc + dz) + 0.01) return false;
        return true;
    };
    while (hb > 0.36 && !((plain || clear(hb, true)) && clear(hb, false))) hb -= 0.01;      // plain: a low back that never carries a headrest
    bool rest = !plain && yc + hb * std::cos(rec) + 0.17 < r - 0.02 && clear(hb, true);
    return {x, w, hb, rec, rest};
}

static void frontSeat(const CabinPlan& p, Msh& m) {   // the driver's; the other one is its mirror image
    const auto& T = p.m;
    const double yc = p.yCush, zh = p.zHpF, f = p.f;
    SeatSize S = fitSeat(p, p.xDrv, zh, yc, 0.50, false, p.look == LK_RETRO);
    if (p.look == LK_RETRO) S.hb = std::min(S.hb, 0.60);      // low backs without headrests
    const double w = 0.5 * S.w, wi = w * 0.575;
    const bool bucket = p.sport && S.rest, classic = p.theme == TH_CLASSIC;
    const double pw = 0.012;
    // which seams run where: longitudinal pipes in older cars, cross pleats in sporty ones, a quilted middle in the rest
    const int flutes = f < 2 && (classic || p.theme == TH_UPRIGHT) ? 3 : 0;
    auto place = [&](V q) { return V{S.x + q.x, yc + q.y, zh + q.z}; };
    {   // ---- cushion: up over the front edge, then back
        const double hz = p.sport ? 0.052 : 0.034;
        Curve c({{0.425, -0.105, 0}, {0.462, -0.055, 0.05}, {0.455, 0.030, 0.045}, {0.30, 0.018, 0.30}, {0.08, -0.018, 0.25}, {-0.10, 0.0, 0}}, 8);
        std::vector<double> gr;
        if (!flutes && f < 2) for (double s = c.L() - 0.16; s > 0.17; s -= p.sport ? 0.052 : 0.075) gr.push_back(s);
        std::vector<Sta> st;
        for (double s : pleated(c, 0.042 * f, 0.26 * f, gr, pw)) {
            P2 a = c.at(s), n = c.nrm(s);
            double k = ramp(0.03, 0.17, s) * (1 - 0.25 * ramp(c.L() - 0.16, c.L(), s)), nar = 1 - 0.10 * (1 - ramp(0.0, 0.16, s));
            st.push_back({a, n, {std::min(0.41, std::max(-0.09, a.x * 0.93)), -0.115}, nar, hz * k, pleat(s, gr, pw, 0.0065), 0});
        }
        auto lat = seatProfile(w, wi, p.n(9, 4), flutes, f < 3);
        shell(m, st, lat, p.n(3, 1), 0.006, [&](int, int z, int, bool) { return z == Z_INSERT ? T.leather : z == Z_BOLSTER ? (p.sport ? T.leather2 : T.leather) : T.leather2; }, [&](V q, int) { return place(q); });
        if (p.fine) for (int sg : {1, -1}) {   // piping in the seam and a line of stitches beside it
            std::vector<V> a, e;
            for (auto& s : st) { a.push_back(place(onShell(s, sg * wi, -0.0038))); e.push_back(place(onShell(s, sg * (wi + 0.009), 0.0012 + 0.08 * s.h))); }
            tube(m, a, 0.0020, 4, T.thread);
            stitches(m, e, {0, 1, 0}, 0.0085, 0.0008, T.thread);
        }
    }
    {   // ---- backrest (local frame: x forward, y up along the back), one shell from the hip over the top to the rear
        const double hb = S.hb, cs = std::cos(S.rec), sn = std::sin(S.rec), hz = p.sport ? 0.070 : 0.046, H = bucket ? hb + 0.175 : hb;
        auto lean = [&](V q, int) { double fo = q.z + 0.048; return place({q.x, q.y * cs + fo * sn, -0.06 + fo * cs - q.y * sn}); };
        std::vector<P3> k = {{-0.02, -0.055, 0}, {0.004, 0.02, 0.05}, {0.022, 0.17, 0.35}, {0.002, 0.40, 0.35}};
        if (bucket) { k.push_back({0.006, hb - 0.02, 0.2}); k.push_back({0.030, hb + 0.06, 0.12}); k.push_back({0.026, H, 0.036}); k.push_back({-0.050, H - 0.012, 0.03}); }
        else { k.push_back({-0.002, hb, 0.034}); k.push_back({-0.074, hb - 0.012, 0.034}); }
        k.push_back({-0.112, 0.16, 0.25}); k.push_back({-0.100, -0.05, 0});
        Curve c(k, 8);
        double sTop = 0; while (c.at(sTop).y < H - 0.03) sTop += 0.005;   // arc length where the front ends
        std::vector<double> gr;
        if (!flutes && f < 2) for (double s = 0.13; s < (bucket ? hb - 0.10 : sTop - 0.09); s += p.sport ? 0.052 : 0.075) gr.push_back(s);
        std::vector<Sta> st; std::vector<double> ss = pleated(c, 0.045 * f, 0.26 * f, gr, pw);
        if (f < 3) {      // the shoulders are curves: enough stations to draw them, in front and behind
            const double st0 = 0.013 * f; std::vector<double> add;
            for (double s = st0; s < c.L() - st0; s += st0) { const double y = c.at(s).y; if (y > hb - (bucket ? 0.24 : 0.14) && y < H + 0.01) add.push_back(s); }
            for (double s : add) { bool near = false; for (double q : ss) near = near || std::fabs(q - s) < 0.45 * st0; if (!near) ss.push_back(s); }
            std::sort(ss.begin(), ss.end());
        }
        for (double s : ss) {
            P2 a = c.at(s), n = c.nrm(s);
            bool back = s > sTop + 0.03;
            double y = a.y, k1 = 1 - 0.14 * (1 - ramp(-0.05, 0.12, y));
            auto round = [](double top, double r, double yy) { double t = clamp01((yy - (top - r)) / r); return r * (1 - std::sqrt(std::max(0.0, 1 - t * t))); };   // corner seen from the front
            if (bucket) {
                double sh = ramp(hb - 0.17, hb + 0.075, y);
                k1 = mix(k1 * (1 - 0.06 * ramp(0.2, 0.42, y)), 0.132 / w, sh) - round(H, 0.05, y) / w;
            } else k1 = k1 * (1 - 0.10 * ramp(0.30, hb, y)) - round(hb, 0.085, y) / w;
            double hh = hz * ramp(-0.04, 0.09, y) * (1 - ramp(bucket ? hb - 0.20 : hb - 0.30, bucket ? hb + 0.03 : hb + 0.01, y));
            hh -= 0.012 * ramp(sTop + 0.01, sTop + 0.12, s);                                                                       // the rear face falls away to its edges
            double mid = std::min(-0.035, 0.5 * (a.x + (back ? 0.01 : -0.10)));
            st.push_back({a, n, {mid, std::min(y, H - 0.045)}, k1, hh, back ? 0 : pleat(s, gr, pw, 0.0065), back});
        }
        auto lat = seatProfile(w, wi, p.n(9, 4), flutes, f < 3);
        shell(m, st, lat, p.n(3, 1), 0.008, [&](int i, int z, int, bool) {
            if (st[size_t(i)].zone) return bucket ? T.gloss : T.leather2;
            return z == Z_INSERT ? T.leather : z == Z_BOLSTER ? (p.sport ? T.leather2 : T.leather) : T.leather2; }, lean);
        if (p.fine) for (int sg : {1, -1}) {
            std::vector<V> a, e; double lim = bucket ? hb + 0.02 : hb - 0.05;
            for (auto& s : st) if (!s.zone && s.a.y < lim) { a.push_back(lean(onShell(s, sg * wi, -0.0038), 0)); e.push_back(lean(onShell(s, sg * (wi + 0.009), 0.0012 + 0.08 * s.h), 0)); }
            tube(m, a, 0.0020, 4, T.thread);
            stitches(m, e, {0, sn, cs}, 0.0085, 0.0008, T.thread);
        }
        if (bucket) {   // belt slots below the head and a badge
            for (int sg : {1, -1}) plate(m, plane(lean({sg * 0.062, hb + 0.012, 0.022}, 0), {-1, 0, 0}, {0, cs, -sn}), rrect(0.070, 0.026, 0.012, p.n(4, 1)), -0.01, 0.004, 0.002, 1, T.gloss, T.rubber);
        } else {        // map pocket on the back
            auto ch = plane(lean({0, 0.24, -0.122}, 0), {1, 0, 0}, {0, cs, -sn});
            if (f < 3) bezel(m, ch, rrect(0.34, 0.25, 0.03, p.n(4, 1)), rrect(0.325, 0.235, 0.025, p.n(4, 1)), -0.012, 0.010, 0.004, 0.003, T.leather2, T.leather2);
        }
        if (S.rest && !bucket) {   // ---- headrest on two posts
            auto hc = [&](double a, double b, double w2) { return lean({-a, b, w2 - 0.030}, 0); };
            Chart ch = [=](double a, double b, double c2) { return hc(a, hb + 0.108 + b, c2); };
            pillow(m, ch, 0.128, 0.078, 0.048, 0.42, 0.62, p.n(22, 8), p.n(12, 5), T.leather, 0.016);
            for (int sg : {1, -1}) {
                tube(m, {hc(sg * 0.062, hb - 0.03, 0), hc(sg * 0.062, hb + 0.05, 0.002)}, 0.0058, p.n(10, 4), T.chrome);
                if (f < 3) lathe(m, plane(hc(sg * 0.062, hb - 0.004, 0), {1, 0, 0}, {0, sn, cs}), {{0.0135, -0.012}, {0.0135, 0.003}, {0.011, 0.005}, {0, 0.005}}, p.n(12, 5), {T.plastic});
            }
            if (p.fine) {
                std::vector<V> l;
                for (int i = 0; i < 40; ++i) { double t = 2 * PI * i / 40, x = 0.100 * std::copysign(std::pow(std::fabs(std::cos(t)), 0.5), std::cos(t)), y = 0.054 * std::copysign(std::pow(std::fabs(std::sin(t)), 0.5), std::sin(t));
                    l.push_back(ch(x, y, 0.0415 + 0.016 * x * x / (0.128 * 0.128) + 0.0035 * (1 - std::fabs(y) / 0.054))); }
                tube(m, l, 0.0016, 4, T.thread, true);
            }
        }
    }
    // ---- base: plastic valance, runners, lever and switches, buckle
    const double yb = yc - 0.112;
    for (int sg : {1, -1}) {
        double xo = sg * (w + 0.004);
        Chart ch = plane({S.x + xo, yc - 0.088, zh + 0.14}, sg > 0 ? V{0, 0, 1} : V{0, 0, -1}, {0, 1, 0});
        std::vector<P3> o = {{0.235, -0.028, 0.02}, {0.245, 0.018, 0.02}, {0.02, 0.026, 0.10}, {-0.15, 0.050, 0.04}, {-0.225, 0.045, 0.03}, {-0.225, -0.022, 0.02}};
        if (sg < 0) for (auto& q : o) q.x = -q.x;
        if (sg < 0) std::reverse(o.begin(), o.end());
        plate(m, ch, rpoly(o, p.n(4, 1)), -0.03, 0.014, 0.006, p.n(2, 1), T.plastic, T.plastic);
        if (sg > 0 && f < 3) {   // recline lever and the adjuster pads on the door side
            sweep(m, {ch(-0.10, 0.010, 0.017), ch(-0.03, 0.012, 0.021), ch(0.03, 0.004, 0.021)}, {1, 0, 0}, rrect(0.022, 0.009, 0.004, 2), [](int i) { return i == 1 ? 1.0 : 0.8; }, T.plastic);
            lathe(m, shifted(ch, -0.10, 0.010, 0.013), {{0.018, 0}, {0.018, 0.006}, {0.014, 0.009}, {0, 0.009}}, p.n(18, 6), {T.metal});
            plate(m, shifted(ch, 0.115, -0.002, 0.013), rrect(0.075, 0.015, 0.007, p.n(4, 1)), 0, 0.007, 0.0025, 2, T.metal, T.metal);
        }
    }
    for (int sg : {1, -1}) {   // runners on the floor with their feet
        double x = S.x + sg * 0.185;
        sweep(m, {{x, p.yFloor + 0.018, zh - 0.12}, {x, p.yFloor + 0.018, zh + 0.40}}, {0, 1, 0}, {{0.02, -0.012}, {0.02, 0.006}, {0.012, 0.012}, {-0.012, 0.012}, {-0.02, 0.006}, {-0.02, -0.012}}, [](int) { return 1.0; }, T.metal, false, 1);
        for (double z : {zh - 0.06, zh + 0.33}) {
            double hgt = yb - (p.yFloor + 0.028);
            if (hgt > 0.004) sweep(m, {{x, p.yFloor + 0.028, z - 0.02}, {x, yb + 0.004, z}}, {0, 0, 1}, rrect(0.030, 0.055, 0.008, 2), [](int) { return 1.0; }, T.plastic, false, 1);
        }
    }
    {   // frame under the cushion
        plate(m, plane({S.x, yb - 0.022, zh + 0.15}, {-1, 0, 0}, {0, 0, 1}), rrect(2 * w - 0.03, 0.47, 0.05, p.n(4, 1)), 0, 0.026, 0.004, 1, T.plastic, T.plastic, 0, 0, true);
    }
    if (f < 3) {   // buckle
        V a{S.x - w - 0.004, yc - 0.075, zh - 0.02}, e{S.x - w - 0.002, yc + 0.028, zh + 0.012}, u = unit(e - a);
        sweep(m, {a, a + (e - a) * 0.55}, {1, 0, 0}, rrect(0.024, 0.006, 0.0025, 1), [](int) { return 1.0; }, T.plastic, false, 1);
        sweep(m, {a + (e - a) * 0.5, e}, {1, 0, 0}, rrect(0.034, 0.016, 0.006, 3), [](int) { return 1.0; }, T.plastic, false, 1);
        plate(m, plane(e, {0, u.z, -u.y}, {-1, 0, 0}), rrect(0.024, 0.009, 0.002, 1), -0.002, 0.004, 0.001, 1, T.red, T.red);
    }
}

// A bench across the car with two shaped places and a folding armrest between them.
static void bench(const CabinPlan& p, Msh& m, double zh, double yc) {
    const auto& T = p.m; const double f = p.f;
    SeatSize S = fitSeat(p, p.xRear, zh, yc, 0.52, true);
    double W = S.x + 0.5 * S.w, xs = S.x;
    {   // the wheel houses take the lower corners: the whole bench stays between them
        const double R = p.d.rr + 0.12, xi = p.b.X(p.d.zR, p.d.rr) - p.d.tuck_r - p.d.twr - 0.040; bool hit = false;
        for (P2 q : std::vector<P2>{{0.40, -0.10}, {0.0, -0.10}, {-0.17, 0.0}, {-0.24, 0.16}, {-0.32, 0.36}, {-0.36, 0.50}}) hit = hit || std::hypot(zh + q.x - p.d.zR, yc + q.y - p.d.rr) < R;
        if (hit && xi < W) { W = std::max(0.42, xi); xs = std::min(xs, W - 0.225); }
    }
    const double pw = 0.012, wi = std::min(0.150, xs - 0.112);
    std::vector<Lat> lat; const bool seam = f < 3;
    auto add = [&](double x, double h, double g, int z, double pl = 1) { lat.push_back({x, h, g, z, pl}); };
    add(0, 0, 0.010, Z_BOLSTER); add(0.070, 0, 0.009, Z_BOLSTER);
    if (seam) { add(0.084, 0, 0.004, Z_BOLSTER); add(0.088, 0, -0.008, Z_BOLSTER); add(0.092, 0, 0.003, Z_BOLSTER); }
    double x0 = xs - wi, x1 = xs + wi;
    if (x0 > 0.105) add(0.5 * (0.092 + x0), 0.12, 0.004, Z_BOLSTER);
    if (seam) { add(x0 - 0.0035, 0.05, 0.001, Z_BOLSTER); add(x0, 0, -0.005, Z_INSERT, 0); add(x0 + 0.0035, 0, -0.001, Z_INSERT, 0.25); add(x0 + 0.016, 0, -0.001, Z_INSERT); } else add(x0, 0, 0, Z_INSERT);
    const int fl = f < 2 && p.theme != TH_SPORT && p.theme != TH_MODERN ? 5 : 0;
    if (fl) for (int k = 0; k < fl; ++k) { double q = (x1 - x0 - 0.014) / fl, a = x0 + 0.007 + k * q; if (k) add(a, 0, -0.012, Z_INSERT); for (double t : {0.16, 0.5, 0.84}) add(a + t * q, 0, (t == 0.5 ? 0.001 : -0.002) - 0.006 * std::sin(PI * (k + t) / fl), Z_INSERT); }
    else for (double t : {0.25, 0.5, 0.75}) add(mix(x0, x1, t), 0, -0.007 * std::sin(PI * t), Z_INSERT);
    if (seam) { if (!fl) add(x1 - 0.016, 0, -0.001, Z_INSERT); add(x1 - 0.0035, 0, -0.001, Z_INSERT, 0.25); add(x1, 0, -0.006, Z_BOLSTER); add(x1 + 0.0035, 0.05, 0, Z_BOLSTER); } else add(x1, 0, 0, Z_BOLSTER);
    {
        static const double H[] = {0.35, 0.8, 1.0, 0.92, 0.6, 0.1}; int nb = p.n(6, 3);
        for (int k = 1; k <= nb; ++k) { double t = double(k) / nb, q = t * 5; int i = std::min(4, int(q)); add(x1 + 0.0035 + (W - x1 - 0.0035) * (1 - std::pow(1 - t, 1.3)), mix(H[i], H[i + 1], q - i), 0, Z_BOLSTER); }
    }
    auto place = [&](V q) { return V{q.x, yc + q.y, zh + q.z}; };
    auto matF = [&](int z) { return z == Z_INSERT ? T.leather : z == Z_BOLSTER ? T.leather : T.leather2; };
    auto pipes = [&](const std::vector<Sta>& st, double lim, const std::function<V(V)>& xf) {
        if (p.fine) for (double x : {-x1, -x0, x0, x1}) {
            std::vector<V> a; for (auto& s : st) if (!s.zone && s.a.y < lim) a.push_back(xf(onShell(s, x, -0.0038)));
            tube(m, a, 0.0021, 4, T.thread);
        }
    };
    {
        Curve c({{0.385, -0.115, 0}, {0.415, -0.05, 0.05}, {0.408, 0.030, 0.045}, {0.25, 0.012, 0.3}, {0.06, -0.018, 0.25}, {-0.10, 0.0, 0}}, 8);
        std::vector<double> gr; if (!fl && f < 2) for (double s = c.L() - 0.17; s > 0.16; s -= 0.075) gr.push_back(s);
        std::vector<Sta> st;
        for (double s : pleated(c, 0.05 * f, 0.30 * f, gr, pw)) { P2 a = c.at(s); st.push_back({a, c.nrm(s), {std::min(0.37, std::max(-0.09, a.x * 0.93)), -0.12}, 1, 0.022 * ramp(0.03, 0.17, s), pleat(s, gr, pw, 0.006), 0}); }
        shell(m, st, lat, p.n(2, 1), 0.004, [&](int, int z, int, bool) { return matF(z); }, [&](V q, int) { return place(q); });
        pipes(st, 1, [&](V q) { return place(q); });
        // base down to the floor
        double h = yc - 0.115 - p.yFloor;
        if (p.van) for (double x : {-W + 0.12, -0.12, 0.12, W - 0.12}) for (double z : {0.0, 0.30}) { if (h > 0.03) sweep(m, {{x, p.yFloor, zh + z}, {x, yc - 0.112, zh + z}}, {0, 0, 1}, rrect(0.03, 0.05, 0.01, 2), [](int) { return 1.0; }, T.plastic, false, 1); }
        else if (h > 0.03) { double x = std::min(W - 0.02, p.xFloor - 0.02); plate(m, plane({0, p.yFloor + 0.5 * h, zh + 0.355}, {-1, 0, 0}, {0, 1, 0}), rrect(2 * x, h, 0.02, 2), -0.30, 0.0, 0.01, 1, T.carpet, T.carpet); }
    }
    {
        const double hb = S.hb, cs = std::cos(S.rec), sn = std::sin(S.rec);
        auto lean = [&](V q) { double fo = q.z + 0.045; return place({q.x, q.y * cs + fo * sn, -0.06 + fo * cs - q.y * sn}); };
        Curve c({{-0.02, -0.055, 0}, {0.006, 0.02, 0.05}, {0.020, 0.17, 0.35}, {0.000, 0.38, 0.35}, {-0.004, hb, 0.034}, {-0.072, hb - 0.008, 0.034}, {-0.105, 0.14, 0.25}, {-0.095, -0.05, 0}}, 8);
        double sTop = 0; while (c.at(sTop).y < hb - 0.03) sTop += 0.005;
        std::vector<double> gr; if (!fl && f < 2) for (double s = 0.14; s < sTop - 0.09; s += 0.075) gr.push_back(s);
        std::vector<Sta> st;
        for (double s : pleated(c, 0.05 * f, 0.30 * f, gr, pw)) {
            P2 a = c.at(s); bool back = s > sTop + 0.03;
            double t = clamp01((a.y - (hb - 0.06)) / 0.06), k = 1 - 0.06 * (1 - std::sqrt(std::max(0.0, 1 - t * t))) / W;
            st.push_back({a, c.nrm(s), {std::min(-0.035, 0.5 * (a.x + (back ? 0.01 : -0.10))), std::min(a.y, hb - 0.045)}, k, back ? 0.0 : 0.024 * ramp(-0.04, 0.09, a.y) * (1 - ramp(hb - 0.18, hb - 0.02, a.y)), back ? 0 : pleat(s, gr, pw, 0.006), back});
        }
        shell(m, st, lat, p.n(2, 1), 0.004, [&](int i, int z, int, bool) { return st[size_t(i)].zone ? T.carpet : matF(z); }, [&](V q, int) { return lean(q); });
        pipes(st, hb - 0.05, lean);
        if (S.rest) for (int sg : {1, -1}) {
            Chart ch = [=](double a, double b, double c2) { return lean({sg * xs - a, hb + 0.092 + b, c2 - 0.034}); };
            pillow(m, ch, 0.125, 0.070, 0.044, 0.42, 0.62, p.n(20, 8), p.n(10, 4), T.leather, 0.012);
            for (int q : {1, -1}) tube(m, {ch(q * 0.055, -0.12, 0), ch(q * 0.055, -0.04, 0)}, 0.0055, p.n(8, 4), T.chrome);
        }
    }
    if (f < 3) for (int sg : {1, -1}) for (double x : {xs - 0.20, xs + 0.17}) {   // buckles between cushion and back
        V e{sg * x, yc + 0.030, zh - 0.005};
        sweep(m, {e - V{0, 0.05, 0.03}, e}, {1, 0, 0}, rrect(0.032, 0.015, 0.005, 2), [](int) { return 1.0; }, T.plastic, false, 1);
    }
}

// ------------------------------------------------------------------ vents, knobs, buttons, dials
// Vent in an opening of the surface: tub, tilted slats, upright vanes behind them, frame and a thumb wheel.
static void vent(const CabinPlan& p, Msh& m, const Chart& c, double w, double h, int slats, int frame) {
    const auto& T = p.m; const int cn = p.n(4, 1);
    auto in = rrect(w - 0.010, h - 0.010, 0.006, cn);
    bezel(m, c, rrect(w + 0.006, h + 0.006, 0.010, cn), in, -0.004, 0.0035, -0.042, 0.0015, frame, T.rubber);
    if (p.f > 3) return;
    const double iw = w - 0.010, ih = h - 0.010;
    std::vector<P2> pr = p.f < 2 ? std::vector<P2>{{0.0085, 0.0}, {0.004, 0.0016}, {-0.006, 0.0014}, {-0.0085, 0}, {-0.006, -0.0014}, {0.004, -0.0016}} : std::vector<P2>{{0.0085, 0}, {0, 0.0016}, {-0.0085, 0}, {0, -0.0016}};
    for (int k = 0; k < slats; ++k) {
        double y = ih * ((k + 0.5) / slats - 0.5);
        V u = unit(c(0, 0.01, 0.0032) - c(0, 0, 0));
        sweep(m, {c(-iw / 2 - 0.001, y, -0.010), c(0, y, -0.010), c(iw / 2 + 0.001, y, -0.010)}, u, pr, [](int) { return 1.0; }, T.plastic, false, 0);
    }
    if (p.f < 2) {
        int nv = std::max(2, int(iw / 0.022));
        for (int k = 0; k < nv; ++k) { double x = iw * ((k + 0.5) / nv - 0.5); sweep(m, {c(x, -ih / 2 - 0.001, -0.029), c(x, ih / 2 + 0.001, -0.029)}, unit(c(0.01, 0, 0) - c(0, 0, 0)), {{0.008, 0}, {0, 0.0011}, {-0.008, 0}, {0, -0.0011}}, [](int) { return 1.0; }, T.rubber, false, 0); }
        double y = ih * ((slats / 2 + 0.5) / slats - 0.5);
        plate(m, shifted(c, 0, y, -0.010), rrect(0.013, 0.0085, 0.002, 1), 0, 0.0115, 0.0015, 1, T.metal, T.metal);
    }
}
// round nozzle that stands out of the surface
static void nozzle(const CabinPlan& p, Msh& m, const Chart& c, double r) {
    const auto& T = p.m; const int n = p.n(36, 10);
    lathe(m, c, {{r * 1.10, -0.004}, {r * 1.10, 0.006}, {r * 1.02, 0.015}, {r * 0.985, 0.0165}, {r * 0.93, 0.0165}, {r * 0.89, 0.014}, {r * 0.86, 0.003}, {r * 0.80, 0.0015}, {0, 0.0015}}, n,
          {T.plastic, T.metal, T.metal, T.metal, T.metal, T.plastic, T.rubber, T.rubber}, false);
    if (p.f > 3) return;
    const int bl = p.f < 2 ? 9 : 5;
    for (int k = 0; k < bl; ++k) {   // turbine blades
        double a = 2 * PI * k / bl, ca = std::cos(a), sa = std::sin(a);
        sweep(m, {c(0.24 * r * ca, 0.24 * r * sa, 0.0085), c(0.87 * r * ca, 0.87 * r * sa, 0.0085)}, unit(c(0, 0, 1) - c(0, 0, 0) + (c(-sa, ca, 0) - c(0, 0, 0)) * 0.7), {{0.0008, 0}, {0, 0.0055}, {-0.0008, 0}, {0, -0.0055}}, [](int) { return 1.0; }, T.plastic, false, 0);
    }
    lathe(m, c, {{0.27 * r, 0.003}, {0.27 * r, 0.0125}, {0.22 * r, 0.0145}, {0, 0.0150}}, p.n(18, 6), {T.plastic, T.metal, T.gloss});
}
static void knob(const CabinPlan& p, Msh& m, const Chart& c, double r, double h, bool mark = true) {
    const auto& T = p.m; const int n = p.n(30, 8);
    lathe(m, c, {{r * 1.28, -0.002}, {r * 1.28, 0.0015}, {r * 1.20, 0.0025}, {r * 1.06, 0.0025}, {r * 1.03, h * 0.3}, {r, h * 0.85}, {r * 0.93, h}, {r * 0.80, h}, {r * 0.77, h - 0.0012}, {0, h - 0.0012}}, n,
          {T.gloss, T.gloss, T.gloss, T.rubber, T.metal, T.metal, T.metal, T.gloss, T.gloss});
    if (mark && p.fine) {
        line(m, c, {{0, r * 0.45}, {0, r * 0.74}}, 0.0014, h - 0.0002, T.white);
        for (int k = 0; k <= 10; ++k) { double a = PI * (1.25 - 1.5 * k / 10); line(m, c, {{r * 1.36 * std::cos(a), r * 1.36 * std::sin(a)}, {r * 1.50 * std::cos(a), r * 1.50 * std::sin(a)}}, 0.0009, 0.0012, T.white); }
    }
}
static void button(const CabinPlan& p, Msh& m, const Chart& c, double w, double h, int mat, int glow = -1, int icon = 0) {
    plate(m, c, rrect(w, h, 0.0028, p.n(3, 1)), -0.002, 0.0034, 0.0011, p.n(2, 1), mat, mat, 0.0003);
    if (!p.fine || glow < 0) return;
    const double s = 0.30 * std::min(w, h), t = 0.0011, z = 0.0046;
    switch (icon) {   // small pictograms
    case 1: line(m, c, {{-s, -0.8 * s}, {s, -0.8 * s}, {0, s}}, t, z, glow, true); break;                                 // hazard triangle
    case 2: for (double y : {-0.6, 0.0, 0.6}) line(m, c, {{-s, y * s}, {s, y * s}}, t, z, glow); break;                  // demister
    case 3: line(m, c, circle(0.75 * s, 12), t, z, glow, true); break;
    case 4: line(m, c, {{-0.6 * s, -s}, {-0.6 * s, 0}, {0.6 * s, 0}, {0.8 * s, -s}}, t, z, glow); line(m, c, circle(0.3 * s, 8, {-0.5 * s, 0.7 * s}), t, z, glow, true); break;   // seat
    case 5: line(m, c, {{-s, 0}, {s, 0}}, t, z, glow); line(m, c, {{0, -s}, {0, s}}, t, z, glow); break;
    default: line(m, c, {{-0.8 * s, 0}, {0.8 * s, 0}}, t, z, glow); break;
    }
}
// takes a mesh out of the cabin as a part of its own that turns about an axis (vk_motion)
static void moving(const CabinPlan& p, Msh& m, const std::string& name, int kind, V pivot, V axis, double open) {
    if (m.F.empty()) return;
    m.shade(); Part q; q.name = name; q.kind = kind; axis = unit(axis); q.pivot[0] = float(pivot.x); q.pivot[1] = float(pivot.y); q.pivot[2] = float(pivot.z); q.axis[0] = float(axis.x); q.axis[1] = float(axis.y); q.axis[2] = float(axis.z); q.openAngle = float(open);
    for (size_t i = 0; i < m.P.size(); ++i) { Vertex v{}; v.pos[0] = float(m.P[i].x); v.pos[1] = float(m.P[i].y); v.pos[2] = float(m.P[i].z); v.nrm[0] = float(m.N[i].x); v.nrm[1] = float(m.N[i].y); v.nrm[2] = float(m.N[i].z); q.verts.push_back(v); }
    std::vector<int> mats(m.M); std::sort(mats.begin(), mats.end()); mats.erase(std::unique(mats.begin(), mats.end()), mats.end());
    for (int k : mats) { Submesh u{k, uint32_t(q.indices.size()), 0}; for (size_t i = 0; i < m.F.size(); ++i) if (m.M[i] == k) for (int v : m.F[i]) q.indices.push_back(uint32_t(v)); u.indexCount = uint32_t(q.indices.size()) - u.firstIndex; q.submeshes.push_back(u); }
    m = Msh(); std::lock_guard<std::mutex> l(p.moves->lock); p.moves->part.push_back(std::move(q));
}
static void lit(const CabinPlan& p, const char* name, const Chart& c, double w, double h) {
    Screen s; s.name = name; const V o = c(0, 0, 0), x = unit(c(1, 0, 0) - o), y = unit(c(0, 1, 0) - o); s.centre[0] = float(o.x); s.centre[1] = float(o.y); s.centre[2] = float(o.z); s.right[0] = float(x.x); s.right[1] = float(x.y); s.right[2] = float(x.z); s.up[0] = float(y.x); s.up[1] = float(y.y); s.up[2] = float(y.z); s.size[0] = float(w); s.size[1] = float(h);
    std::lock_guard<std::mutex> l(p.moves->lock); p.moves->screen.push_back(s);
}
// Round instrument: ring, dial, ticks, numerals and needle. value 0..1 along the 270 degree scale.
static void dial(const CabinPlan& p, Msh& m, const Chart& c, double r, int major, int minor, const char* const* num, double value, int ring, const char* unitText = "", const char* what = "") {
    const auto& T = p.m; const int n = p.n(44, 12);
    lathe(m, c, {{r * 1.06, -0.006}, {r * 1.06, 0.004}, {r * 1.03, 0.0062}, {r * 0.985, 0.0058}, {r * 0.955, 0.0015}, {0, 0.0015}}, n, {ring, ring, ring, T.plastic, T.gloss}, false);
    auto dir = [](double t) { double a = PI * (1.25 - 1.5 * t); return P2{std::cos(a), std::sin(a)}; };
    if (p.f < 2) {
        for (int k = 0; k <= major * minor; ++k) {
            bool M = k % minor == 0; if (!M && !p.fine) continue;
            double t = double(k) / (major * minor); P2 q = dir(t);
            line(m, c, {q * (r * (M ? 0.78 : 0.84)), q * (r * 0.92)}, r * (M ? 0.034 : 0.015), 0.0027, t > 0.82 ? T.red : T.white);
        }
        if (p.fine) for (int k = 0; k <= major; ++k) if (num[k][0]) { P2 q = dir(double(k) / major) * (r * 0.635); if (major < 10 || k % 2 == 0) text(m, c, num[k], q.x, q.y, r * 0.125, 0.0027, T.white); }
        if (p.fine) text(m, c, unitText, 0, -r * 0.38, r * 0.10, 0.0027, T.white);
    }
    if (what[0]) value = 0;
    P2 q = dir(value), s{-q.y, q.x}; Msh own; Msh& nm = what[0] ? own : m;
    std::vector<P2> nd = {q * (-0.20 * r) - s * (0.030 * r), q * (0.86 * r) - s * (0.009 * r), q * (0.86 * r) + s * (0.009 * r), q * (-0.20 * r) + s * (0.030 * r)};
    plate(nm, c, nd, 0.0042, 0.0054, 0.0003, 1, T.red, T.red);
    if (what[0]) moving(p, own, std::string("Interior_Needle_") + what, PK_NEEDLE, c(0, 0, 0), c(0, 0, 1) - c(0, 0, 0), -1.5 * PI);
    lathe(m, c, {{0.13 * r, 0.0036}, {0.13 * r, 0.0072}, {0.10 * r, 0.0084}, {0, 0.0086}}, p.n(18, 6), {T.gloss});
}

// Picture of the centre display: status line, map with a route, dock of icons. w x h: lit area.
static void screenMap(const CabinPlan& p, Msh& m, const Chart& c, double w, double h, double z) {
    const auto& T = p.m;
    auto tile = [&](double x, double y, double tw, double th, double r, double hh, int mt) { auto o = rrect(tw, th, r, p.n(4, 1), {x, y}); int b = int(m.P.size()), n = int(o.size()); for (auto& q : o) m.v(c(q.x, q.y, hh)); int g = m.v(c(x, y, hh)); for (int i = 0; i < n; ++i) m.tri(b + i, b + (i + 1) % n, g, mt); };
    const double mx = -0.5 * w + 0.60 * w * 0.5 + 0.004, mw = 0.60 * w, mh = 0.70 * h, my = 0.02 * h;
    tile(mx, my, mw, mh, 0.004, z, T.dim);
    tile(0.30 * w, 0.20 * h, 0.33 * w, 0.34 * h, 0.004, z, T.dim);
    tile(0.30 * w, -0.16 * h, 0.33 * w, 0.34 * h, 0.004, z, T.dim);
    if (p.f >= 2) return;
    auto M = [&](double u, double v) { return P2{mx + (u - 0.5) * mw, my + (v - 0.5) * mh}; };
    if (p.fine) {
        for (auto& r : std::vector<std::vector<P2>>{{M(0.02, 0.30), M(0.35, 0.36), M(0.98, 0.22)}, {M(0.04, 0.72), M(0.5, 0.66), M(0.97, 0.78)}, {M(0.22, 0.03), M(0.30, 0.5), M(0.24, 0.97)}, {M(0.74, 0.03), M(0.70, 0.5), M(0.80, 0.97)}, {M(0.02, 0.52), M(0.30, 0.50)}, {M(0.50, 0.04), M(0.50, 0.66)}})
            line(m, c, r, 0.0011, z + 0.001, T.lens);
    }
    line(m, c, {M(0.50, 0.08), M(0.505, 0.34), M(0.52, 0.645), M(0.705, 0.70), M(0.78, 0.94)}, 0.0030, z + 0.002, T.accent);
    plate(m, shifted(c, M(0.5, 0.10).x, M(0.5, 0.10).y), std::vector<P2>{{0.005, -0.005}, {0, 0.007}, {-0.005, -0.005}}, z + 0.0021, z + 0.0032, 0.0003, 1, T.white, T.white);
    if (!p.fine) return;
    text(m, c, "10:24", -0.38 * w, 0.445 * h, 0.050 * h, z, T.white);
    text(m, c, "21C", 0.41 * w, 0.445 * h, 0.050 * h, z, T.white);
    text(m, c, "2.4", 0.22 * w, 0.24 * h, 0.105 * h, z + 0.001, T.white);
    line(m, c, {{0.36 * w, 0.17 * h}, {0.36 * w, 0.26 * h}, {0.42 * w, 0.26 * h}}, 0.0022, z + 0.001, T.accent);
    line(m, c, {{0.16 * w, 0.10 * h}, {0.44 * w, 0.10 * h}}, 0.0014, z + 0.001, T.lens);
    for (int k = 0; k < 11; ++k) { double x = mix(0.17, 0.43, k / 10.0) * w, a = 0.035 * h * (1 + 1.4 * std::fabs(std::sin(k * 1.9))); line(m, c, {{x, -0.10 * h - a}, {x, -0.10 * h + a}}, 0.0016, z + 0.001, k < 6 ? T.accent : T.lens); }
    line(m, c, {{0.17 * w, -0.27 * h}, {0.30 * w, -0.27 * h}}, 0.0018, z + 0.001, T.white);
    for (int k = 0; k < 6; ++k) { double x = (k - 2.5) * 0.155 * w; line(m, c, k % 2 ? circle(0.026 * h, 14, {x, -0.42 * h}) : rrect(0.055 * h, 0.048 * h, 0.002, 2, {x, -0.42 * h}), 0.0011, z, k == 1 ? T.accent : T.white, true); }
}

// ------------------------------------------------------------------ dashboard
// One closed skin swept from door to door. Its section at every x is a polyline with rounded corners:
//   0 windscreen base, 1 brow, 2 lip, 3 / 4 decor strip between two steps, 5 lower panel, 6 knee, 7 bottom edge, 8 underneath
struct DashSec { P3 v[9]; };   // x = z, y = y
struct Dash {
    const CabinPlan& p; double x1, B; int th;
    double xTyre;
    explicit Dash(const CabinPlan& q) : p(q), B(q.yDashB), th(q.theme) { x1 = p.side(p.zDash + 0.06, p.yDash - 0.06); xTyre = std::min(x1, p.b.X(p.d.zF, p.d.rf) - p.d.tuck_f - p.d.twf - 0.07); }
    // the ends lie against the door cards; around the wheel houses and ahead of the doors the dash narrows
    V place(double x, P2 q) const {
        double L = std::min(x1, p.side(q.x, q.y)), R = p.d.Raf + 0.05;
        L = std::min(L, mix(xTyre, x1, ramp(R, R + 0.07, std::hypot(q.x - p.d.zF, q.y - p.d.rf))));
        double xx = x * L / x1;
        double top = p.top(xx, q.x);
        if (q.x > p.zDashF) top = std::min({top, p.top(xx, q.x + 0.055), p.top(std::fabs(xx) + 0.030, q.x + 0.055)});   // a steep nose falls away right behind the glass
        return V{xx, std::min(q.y, top - 0.022), q.x};
    }
    DashSec at(double x) const {
        const double Z = p.zDash, T = p.yDash, ax = std::fabs(x), bow = (th == TH_CLASSIC ? 0.045 : th == TH_UPRIGHT ? 0.03 : 0.10) * ax * ax, z = Z + bow;
        const double Tz = std::min(p.zDashF + 0.065, std::max(p.zDashF + 0.03, p.d.z_fc - 0.05)), drop = 0.010 * ax * ax;
        switch (p.look) {
        case LK_RETRO: return {{{Tz, T + 0.055, 0}, {z + 0.034, T - drop, 0.028}, {z + 0.004, T - 0.028, 0.012}, {z + 0.012, T - 0.034, 0.003}, {z + 0.018, T - 0.178, 0.003}, {z + 0.012, T - 0.185, 0.006}, {z + 0.028, B + 0.022, 0.012}, {z + 0.080, B, 0.03}, {z + 0.30, B + 0.03, 0}}};
        case LK_HYPER: return {{{Tz, T + 0.055, 0}, {z + 0.070, T - drop, 0.050}, {z + 0.012, T - 0.060, 0.018}, {z + 0.036, T - 0.070, 0.003}, {z + 0.066, T - 0.128, 0.003}, {z + 0.052, T - 0.138, 0.012}, {z + 0.100, B + 0.055, 0.05}, {z + 0.170, B, 0.04}, {z + 0.30, B + 0.03, 0}}};
        case LK_PANORAMA: return {{{Tz, T + 0.055, 0}, {z + 0.030, T - 0.022 - drop, 0.028}, {z + 0.000, T - 0.062, 0.020}, {z + 0.020, T - 0.069, 0.003}, {z + 0.022, T - 0.090, 0.003}, {z + 0.000, T - 0.097, 0.014}, {z + 0.034, B + 0.12, 0.09}, {z + 0.125, B + 0.005, 0.04}, {z + 0.30, B + 0.03, 0}}};
        case LK_COCKPIT: {      // the centre swings round to the driver, the passenger's side falls away
            const double w = z - 0.050 * ramp(0.10, 0.34, std::fabs(x - p.xDrv)) * ramp(-0.22, -0.04, x) + 0.055 * ramp(0.02, -0.26, x) - (z - Z) * 0.5;
            const double lo = 0.018 * ramp(-0.02, -0.28, x);
            return {{{Tz, T + 0.055, 0}, {std::min(w + 0.045, Tz - 0.05), T - drop - lo, 0.045}, {w + 0.002, T - 0.070 - lo, 0.022}, {w + 0.020, T - 0.080 - lo, 0.003}, {w + 0.030, T - 0.150 - lo, 0.003}, {w + 0.004, T - 0.160 - lo, 0.014}, {w + 0.022, B + 0.12, 0.07}, {w + 0.095, B, 0.04}, {Z + 0.30, B + 0.03, 0}}};
        }
        case LK_FIELD: return {{{Tz, T + 0.055, 0}, {z + 0.036, T - drop, 0.016}, {z + 0.020, T - 0.030, 0.008}, {z + 0.110, T - 0.036, 0.003}, {z + 0.116, T - 0.128, 0.003}, {z + 0.010, T - 0.136, 0.008}, {z + 0.014, B + 0.050, 0.02}, {z + 0.060, B, 0.03}, {z + 0.30, B + 0.03, 0}}};      // an open shelf over a flat panel
        default: break;
        }
        switch (th) {
        case TH_CLASSIC: return {{{Tz, T + 0.055, 0}, {z + 0.030, T - drop, 0.035}, {z + 0.002, T - 0.060, 0.012}, {z + 0.022, T - 0.068, 0.003}, {z + 0.030, T - 0.150, 0.003}, {z + 0.004, T - 0.158, 0.010}, {z + 0.012, B + 0.115, 0.05}, {z + 0.075, B, 0.04}, {z + 0.30, B + 0.03, 0}}};
        case TH_SPORT: return {{{Tz, T + 0.055, 0}, {z + 0.050, T - drop, 0.045}, {z + 0.004, T - 0.070, 0.020}, {z + 0.026, T - 0.080, 0.003}, {z + 0.040, T - 0.150, 0.003}, {z + 0.022, T - 0.160, 0.010}, {z + 0.045, B + 0.10, 0.07}, {z + 0.14, B + 0.01, 0.04}, {z + 0.30, B + 0.03, 0}}};
        case TH_UPRIGHT: return {{{Tz, T + 0.055, 0}, {z + 0.040, T - drop, 0.040}, {z + 0.006, T - 0.055, 0.015}, {z + 0.022, T - 0.063, 0.003}, {z + 0.018, T - 0.165, 0.003}, {z + 0.002, T - 0.175, 0.010}, {z + 0.006, B + 0.10, 0.05}, {z + 0.060, B, 0.04}, {z + 0.30, B + 0.03, 0}}};
        default: return {{{Tz, T + 0.055, 0}, {z + 0.036, T - drop, 0.034}, {z + 0.004, T - 0.050, 0.014}, {z + 0.030, T - 0.058, 0.003}, {z + 0.034, T - 0.112, 0.003}, {z + 0.008, T - 0.121, 0.012}, {z + 0.022, B + 0.13, 0.08}, {z + 0.115, B + 0.005, 0.04}, {z + 0.30, B + 0.03, 0}}};
        }
    }
    // chart on segment k (between corners k and k + 1): a to the driver's right, b up from its lower edge
    Chart on(int k, double x0) const {
        return [this, k, x0](double a, double b, double c) {   // `this` outlives its charts
            DashSec s = at(x0 - a); P2 A{s.v[k + 1].x, s.v[k + 1].y}, U{s.v[k].x - A.x, s.v[k].y - A.y}; U = U * (1 / len(U));
            P2 q = A + U * b + P2{-U.y, U.x} * c;
            return place(x0 - a, q);
        };
    }
    double seg(int k, double x) const { DashSec s = at(x); return std::hypot(s.v[k].x - s.v[k + 1].x, s.v[k].y - s.v[k + 1].y); }
    // vents cut into the decor strip: half open x ranges and the share of its height
    double t0() const { return th == TH_CLASSIC || th == TH_UPRIGHT ? 0.10 : 0.12; }
    double t1() const { return th == TH_CLASSIC || th == TH_UPRIGHT ? 0.90 : 0.88; }
    std::vector<P2> holes() const {
        if (th == TH_SPORT || p.look == LK_RETRO || p.look == LK_PANORAMA || p.look == LK_FIELD) return {};
        std::vector<P2> h; const double w = th == TH_MODERN ? 0.135 : 0.115, e = x1 - 0.022;
        for (int s : {1, -1}) { double a = e - w, b = e; h.push_back(s > 0 ? P2{a, b} : P2{-b, -a}); }
        if (th == TH_MODERN || th == TH_UPRIGHT) { h.push_back({0.006, 0.128}); h.push_back({-0.128, -0.006}); }
        std::sort(h.begin(), h.end(), [](P2 a, P2 b) { return a.x < b.x; });
        return h;
    }
};

static void dashBody(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; Dash D(p); const double f = p.f;
    auto holes = D.holes();
    std::vector<double> xs; const int nx = p.n(2 * D.x1 / 0.045, 10);
    for (int i = 0; i <= nx; ++i) xs.push_back(-D.x1 + 2 * D.x1 * i / nx);
    if (f < 3) for (auto& h : holes) for (double x : {h.x, h.y}) { xs.erase(std::remove_if(xs.begin(), xs.end(), [&](double q) { return std::fabs(q - x) < 0.012 && std::fabs(q) < D.x1 - 1e-6; }), xs.end()); xs.push_back(x); }
    std::sort(xs.begin(), xs.end());
    const int fn = p.n(4, 1);
    // rows of the section: the rounded corners plus two rows for the vent edges and one along each long face
    auto rows = [&](double x, std::vector<P2>& o, std::vector<int>* seg) {
        DashSec s = D.at(x); std::vector<P2> q; std::vector<int> src; fillet(s.v, 9, fn, false, q, &src);
        o.clear(); if (seg) seg->clear();
        for (size_t i = 0; i < q.size(); ++i) {
            o.push_back(q[i]);
            bool last = i + 1 == q.size() || src[i + 1] != src[i]; int k = src[i];
            bool firstHalf = false; if (!last) { size_t a = i; while (a > 0 && src[a - 1] == k) --a; firstHalf = int(i - a) * 2 < fn; }
            int sg = last ? k : firstHalf ? k - 1 : k;
            if (seg) seg->push_back(sg);
            if (last && k == 3) { P2 a{s.v[3].x, s.v[3].y}, b{s.v[4].x, s.v[4].y}; for (double t : {1 - D.t1(), 1 - D.t0()}) { o.push_back(mix(a, b, t)); if (seg) seg->push_back(t < 0.5 ? 100 : 3); } }
            if (last && k == 0) { o.push_back(mix(q[i], q[i + 1], 0.12)); if (seg) seg->push_back(0); }
            if (last && (k == 0 || k == 5 || k == 6)) { o.push_back(mix(q[i], q[i + 1], k == 0 ? 0.35 : 0.5)); if (seg) seg->push_back(sg); }
        }
    };
    std::vector<int> seg; std::vector<P2> r0; rows(0, r0, &seg);
    const int R = int(r0.size()), N = int(xs.size());
    std::vector<V> pts(size_t(N) * size_t(R));
    std::vector<P2> r;
    for (int i = 0; i < N; ++i) { rows(xs[size_t(i)], r, nullptr); for (int j = 0; j < R; ++j) pts[size_t(i) * size_t(R) + size_t(j)] = D.place(xs[size_t(i)], r[size_t(j)]); }
    const int lip = p.theme == TH_MODERN || p.theme == TH_SPORT ? T.leather2 : T.soft, low = p.theme == TH_CLASSIC ? T.soft : p.theme == TH_UPRIGHT ? T.plastic : T.leather2;
    size_t f0 = m.F.size(); int base = int(m.P.size());
    sheet(m, N, R, [&](int i, int j) { return pts[size_t(i) * size_t(R) + size_t(j)]; }, [&](int i, int j) {
        int s = seg[size_t(j)];
        if (s == 100) { s = 3; double x = 0.5 * (xs[size_t(i)] + xs[size_t(i + 1)]); if (f < 3) for (auto& h : holes) if (x > h.x && x < h.y) return -1; }
        return s <= 0 ? T.soft : s == 1 ? lip : s == 2 || s == 4 ? T.gloss : s == 3 ? T.trim : s <= 6 ? low : T.plastic; });
    m.towards(f0, {0, 0.5, -1});
    for (int e : {0, 1}) {   // end faces: a strip between the upper and the lower half of the rim, always across the shorter gap
        const int b = base + (e ? (N - 1) * R : 0); int a = 0, c = R - 1; size_t g0 = m.F.size();
        while (c - a > 1) {
            double da = len(m.P[size_t(b + a + 1)] - m.P[size_t(b + c)]), dc = len(m.P[size_t(b + a)] - m.P[size_t(b + c - 1)]);
            if (da < dc) { m.tri(b + a, b + a + 1, b + c, T.plastic); ++a; } else { m.tri(b + a, b + c - 1, b + c, T.plastic); --c; }
        }
        m.towards(g0, {e ? 1.0 : -1.0, 0, 0});
    }
    // Where the dash narrows ahead of the door, its top runs on to the side of the car and a cheek closes the space below:
    // without them the driver looked past its end at the jamb and into the footwell.
    if (const auto& R0 = p.door[0]; f < 3 && R0.ok) {
        const DashSec s = D.at(D.x1); const double zb = std::max(s.v[1].x + 0.022, R0.z1 + 0.016), ze = s.v[0].x - 0.004, rw = p.d.Raf + 0.05;
        auto rim = [&](double z) {      // the upper edge of the dash's end, as it was built
            V q{D.x1, s.v[1].y, z}; bool any = false; const V* c = &pts[size_t(N - 1) * size_t(R)];
            for (int j = 0; j + 1 < R; ++j) if ((c[j].z - z) * (c[j + 1].z - z) <= 0 && std::fabs(c[j].z - c[j + 1].z) > 1e-9) { const V w = c[j] + (c[j + 1] - c[j]) * ((z - c[j].z) / (c[j + 1].z - c[j].z)); if (!any || w.y > q.y) q = w, any = true; }
            return q; };
        auto yTop = [&](double z) { return rim(z).y - 0.0025; };
        auto outer = [&](double z, double y) {
            const double x = p.b.X(z, std::min(y, p.b.y_e(z) - 0.03)) - 0.030;
            return std::hypot(z - p.d.zF, y - p.d.rf) < rw ? std::min(x, D.xTyre) : x;
        };
        auto edge = [&](double z, double y) { return std::min(rim(z).x, D.place(D.x1, {z, y}).x) - 0.005; };
        if (ze - zb > 0.03 && outer(zb, yTop(zb)) - edge(zb, yTop(zb)) > 0.020) for (int e : {1, -1}) {
            const int n = p.n(8, 3), k = 4; size_t g0 = m.F.size();
            sheet(m, n + 1, k + 1, [&](int i, int j) {
                const double z = mix(zb, ze, double(i) / n), y0 = yTop(z), xi = edge(z, y0), x = mix(xi, std::max(xi, outer(z, y0)), double(j) / k);
                const double y = std::min({y0 - 0.010 * j / k, p.top(x, z) - 0.028, p.top(x + 0.030, z + 0.055) - 0.022});
                return V{e * x, y, z}; }, [&](int, int) { return T.soft; });
            m.towards(g0, {0, 1, 0}); g0 = m.F.size();
            const double y1 = yTop(zb), yl = std::max(p.yDashB + 0.02, y1 - 0.30);
            sheet(m, n + 1, k + 1, [&](int i, int j) {
                const double y = mix(y1 - 0.010 * j / k, yl, double(i) / n), xi = edge(zb, y), x = mix(xi, std::max(xi, outer(zb, y)), double(j) / k);
                return V{e * x, std::min({y, p.top(x, zb) - 0.028, p.top(x + 0.030, zb + 0.055) - 0.022}), zb + 0.02 * i / n}; }, [&](int, int) { return T.plastic; });
            m.towards(g0, {0, 0, -1});
        }
    }
}

static const char* const kSpd[] = {"0", "20", "40", "60", "80", "100", "120", "140", "160", "180", "200", "220", "240"};
static const char* const kRpm[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8"};
static const char* const kFew[] = {"", "", "", "", ""};
static const char* const kSmall[] = {"Fuel", "Heat_50_130", "Oil_0_8", "Volt_8_16"};      // what the unmarked gauges show, in turn
// a pull knob: chrome stem and a domed head
static void pullKnob(const CabinPlan& p, Msh& m, const Chart& c, double r) {
    const auto& T = p.m;
    lathe(m, c, {{r * 1.25, -0.001}, {r * 1.25, 0.0020}, {r * 0.60, 0.0034}, {r * 0.45, 0.010}, {r * 0.80, 0.013}, {r, 0.017}, {r * 0.92, 0.0225}, {r * 0.5, 0.0250}, {0, 0.0255}}, p.n(20, 6), {T.chrome, T.chrome, T.chrome, T.chrome, T.gloss, T.gloss, T.gloss, T.gloss});
}
static void toggle(const CabinPlan& p, Msh& m, const Chart& c, double tip, int mat) {
    const auto& T = p.m;
    lathe(m, c, {{0.0085, -0.001}, {0.0085, 0.0022}, {0.0062, 0.0036}, {0.0040, 0.0044}, {0, 0.0050}}, p.n(12, 6), {T.metal, T.metal, T.metal, T.gloss});
    tube(m, {c(0, 0, 0.003), c(0, tip * 0.45, 0.016), c(0, tip, 0.026)}, 0.0028, p.n(8, 4), mat, false, p.f < 2 ? 2 : 1);
}
static void retroFace(const CabinPlan& p, Msh& m, const Dash& D) {
    const auto& T = p.m; const int cn = p.n(5, 1); const double L = D.seg(3, 0), xp = -p.xDrv;
    // instruments: two large ones in front of the driver, three small ones towards the middle
    auto at = [&](double x, double y) { return shifted(D.on(3, x), 0, y * L); };
    const double R = std::min(0.058, 0.40 * L), dx = std::min(0.066, D.x1 - 0.030 - R - p.xDrv);
    dial(p, m, at(p.xDrv + dx, 0.52), R, 12, 2, kSpd, 0.0, T.chrome, "KM/H", "Speed_240");
    dial(p, m, at(p.xDrv + dx - 0.132, 0.52), R, 8, 4, kRpm, 0.0, T.chrome, "X1000", "Rev_8000");
    for (int i = 0; i < 3; ++i) { const double x = p.xDrv + dx - 0.132 - R - 0.040 - 0.060 * i; if (x > 0.105) dial(p, m, at(x, 0.66), 0.0245, 4, 2, kFew, 0.3 + 0.2 * i, T.chrome, "", kSmall[i]); }
    for (int i = 0; i < 4; ++i) { const double x = p.xDrv + dx - 0.132 - R - 0.026 - 0.042 * i; if (x > 0.095) pullKnob(p, m, at(x, 0.21), 0.0095); }
    // radio with two knobs and a chrome surround; heater levers under it
    {
        Chart r = at(0.0, 0.64);
        plate(m, r, rrect(0.158, 0.056, 0.005, cn), -0.001, 0.0050, 0.0018, p.n(2, 1), T.chrome, T.chrome);
        plate(m, shifted(r, 0, 0, 0.0050), rrect(0.148, 0.046, 0.003, cn), -0.001, 0.0010, 0.0004, 1, T.gloss, T.gloss);
        plate(m, shifted(r, 0, 0.0105, 0.0060), rrect(0.084, 0.015, 0.002, 1), 0, 0.0008, 0.0003, 1, T.lens, T.lens);
        if (p.fine) { for (int i = 0; i < 9; ++i) line(m, r, {{-0.036 + 0.009 * i, 0.0065}, {-0.036 + 0.009 * i, 0.0120}}, 0.0007, 0.0074, T.rubber); line(m, r, {{0.012, 0.004}, {0.012, 0.017}}, 0.0012, 0.0076, T.red); }
        for (int s : {1, -1}) pullKnob(p, m, shifted(r, s * 0.061, 0.002, 0.005), 0.0100);
        for (int i = 0; i < 5; ++i) plate(m, shifted(r, (i - 2) * 0.0170, -0.0125, 0.0058), rrect(0.0145, 0.0085, 0.001, 1), 0, 0.0045, 0.0010, 1, T.lens, T.lens);
        Chart h = at(0.0, 0.20);
        plate(m, h, rrect(0.158, 0.034, 0.005, cn), -0.001, 0.0030, 0.0012, 1, T.chrome, T.gloss);
        for (int i = 0; i < 2; ++i) { const double y = 0.0068 - 0.0136 * i; line(m, h, {{-0.062, y}, {0.062, y}}, 0.0022, 0.0034, T.rubber); plate(m, shifted(h, i ? 0.026 : -0.034, y), rrect(0.011, 0.009, 0.002, 1), 0.003, 0.0125, 0.0014, 1, T.chrome, T.chrome); }
    }
    // glovebox lid in the wood, its lock and a lettering of chrome above
    {
        const double w = std::min(0.40, 2 * (D.x1 - 0.045 + xp)), h = L * 0.80; Chart c = at(xp, 0.50);
        line(m, c, rrect(w + 0.005, h + 0.005, 0.012, cn), 0.0026, 0.0008, T.rubber, true);
        lathe(m, shifted(c, 0, 0.30 * h), {{0.0130, -0.001}, {0.0130, 0.0030}, {0.0100, 0.0060}, {0.0050, 0.0068}, {0, 0.0060}}, p.n(20, 6), {T.chrome, T.chrome, T.chrome, T.gloss});
        line(m, c, {{-0.40 * w, -0.28 * h}, {0.40 * w, -0.28 * h}}, 0.0030, 0.0016, T.chrome);
    }
    // bright edges above and below the wood, all the way across
    for (int e = 0; e < 2; ++e) { std::vector<V> q; const int n = p.n(40, 10); for (int i = 0; i <= n; ++i) { const double x = mix(-1, 1, double(i) / n) * (D.x1 - 0.012); q.push_back(D.on(3, x)(0, e ? 0.004 : D.seg(3, x) - 0.004, 0.0004)); } tube(m, q, 0.0024, p.n(6, 4), T.chrome); }
}
static void fieldFace(const CabinPlan& p, Msh& m, const Dash& D) {
    const auto& T = p.m; const double L = D.seg(5, 0);
    // a bar along the front of the shelf for the passenger, screwed on
    std::vector<V> q; const double a = -D.x1 + 0.05, b = p.xDrv - 0.24; const int n = p.n(12, 4);
    auto lip = [&](double x, double out) { return D.on(1, x)(0, 0.4 * D.seg(1, x), out); };
    q.push_back(lip(a, -0.004)); for (int i = 0; i <= n; ++i) q.push_back(lip(mix(a + 0.012, b - 0.012, double(i) / n), 0.036)); q.push_back(lip(b, -0.004));
    tube(m, q, 0.0115, p.n(12, 5), T.soft);
    lathe(m, plane(lip(0.5 * (a + b), 0.0), {-1, 0, 0}, {0, 1, 0}), {{0.012, -0.002}, {0.009, 0.030}}, p.n(12, 5), {T.plastic}, false);
    // screws of the flat panel, a row of toggles, heater knobs, 12 V sockets
    if (p.f < 2) for (int i = 0; i < 7; ++i) { const double x = mix(-1, 1, i / 6.0) * (D.x1 - 0.03); for (double y : {0.014, L - 0.012}) lathe(m, shifted(D.on(5, x), 0, y), {{0.0055, -0.001}, {0.0055, 0.0012}, {0.0040, 0.0024}, {0, 0.0026}}, p.n(10, 5), {T.metal}); }
    if (L < 0.12) return;
    Chart c = shifted(D.on(5, 0.0), 0, L - 0.112);
    plate(m, c, rrect(0.190, 0.036, 0.005, p.n(4, 1)), -0.001, 0.0024, 0.0010, 1, T.plastic, T.plastic);
    for (int i = 0; i < 6; ++i) toggle(p, m, shifted(c, (i - 2.5) * 0.029, 0, 0.0024), i % 3 == 1 ? -0.012 : 0.012, T.chrome);
    if (L > 0.175) {
        for (int i = -1; i <= 1; ++i) knob(p, m, shifted(c, i * 0.060, -0.048), 0.0165, 0.018);
        for (int s : {1, -1}) lathe(m, shifted(c, s * 0.118, -0.048), {{0.0150, -0.001}, {0.0150, 0.0040}, {0.0125, 0.0050}, {0.0110, 0.0020}, {0, 0.0026}}, p.n(20, 6), {T.metal, T.metal, T.rubber, T.rubber});
    }
}
static void dashDetail(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; Dash D(p); const double f = p.f; const int cn = p.n(4, 1);
    if (f > 3) return;
    for (auto& h : D.holes()) {
        double x = 0.5 * (h.x + h.y), L = D.seg(3, x);
        vent(p, m, shifted(D.on(3, x), 0, 0.5 * L), h.y - h.x, L * (D.t1() - D.t0()), std::max(3, int(L * 0.8 / 0.0125)), p.theme == TH_MODERN ? T.metal : T.gloss);
    }
    if (p.theme == TH_SPORT) for (int s : {1, -1}) nozzle(p, m, shifted(D.on(3, s * (D.x1 - 0.075)), 0, 0.5 * D.seg(3, 0.5)), p.look == LK_HYPER ? 0.030 : 0.037);
    if (p.look == LK_FIELD) for (double x : {D.x1 - 0.075, 0.06, -0.06, -D.x1 + 0.075}) nozzle(p, m, shifted(D.on(5, x), 0, D.seg(5, x) - 0.050), 0.032);
    if (p.look == LK_PANORAMA) {   // the outlet is one dark line, with a line of light under it
        Chart c = D.on(3, 0), e = D.on(4, 0); std::vector<V> q, l; const int n = p.n(36, 10);
        for (int i = 0; i <= n; ++i) { const double x = mix(-1, 1, double(i) / n) * (D.x1 - 0.020); q.push_back(c(-x, 0.55 * D.seg(3, x), 0.0004)); l.push_back(D.on(5, x)(0, D.seg(5, x) - 0.010, 0.0006)); }
        sweep(m, q, unit(c(0, 0.01, 0) - c(0, 0, 0)), {{0.0016, -0.0055}, {0.0024, 0}, {0.0016, 0.0055}, {-0.0016, 0.0055}, {-0.0016, -0.0055}}, [](int) { return 1.0; }, T.gloss);
        tube(m, l, 0.0016, p.n(6, 4), T.accent);
    }
    if (p.theme == TH_MODERN && p.look != LK_PANORAMA) {   // metal blade along the decor strip between the vents
        for (int s : {1, -1}) {
            Chart c = D.on(3, 0); double a = 0.140, b = D.x1 - 0.022 - 0.135 - 0.006; std::vector<V> q; const int n = p.n(14, 4);
            for (int i = 0; i <= n; ++i) q.push_back(c(-s * mix(a, b, double(i) / n), 0.0065, 0.0005));
            sweep(m, q, unit(c(0, 0.01, 0) - c(0, 0, 0)), {{0.0022, 0}, {0.0014, 0.0016}, {-0.0014, 0.0016}, {-0.0022, 0}, {-0.0014, -0.0016}, {0.0014, -0.0016}}, [](int) { return 1.0; }, T.metal);
        }
    }
    if (f < 2) {   // seam and stitches along the lip
        Chart c = D.on(1, 0); std::vector<V> a; const int n = p.n(48, 12); double L = D.seg(1, 0);
        for (int i = 0; i <= n; ++i) a.push_back(c(mix(-1, 1, double(i) / n) * (D.x1 - 0.012), L * 0.42, 0.0009));
        if (p.fine) stitches(m, a, {0, 0.3, -1}, 0.0095, 0.0009, T.thread);
        for (auto& q : a) q.y -= 0.0055;
        tube(m, a, 0.0011, 4, T.rubber);
    }
    const double xp = -p.xDrv;
    const bool old = p.look == LK_RETRO || p.look == LK_FIELD;
    {   // airbag outline on the passenger's side of the pad
        Chart c = shifted(D.on(0, xp), 0, 0);
        if (!old) line(m, c, rrect(0.34, 0.17, 0.02, p.n(5, 2), {0, 0.20}), 0.0016, 0.0011, T.rubber, true);
        if (p.fine && !old) text(m, D.on(1, xp), "SRS AIRBAG", 0.10, D.seg(1, xp) * 0.72, 0.0052, 0.0011, T.thread, 0.12);
        // demister slots behind the windscreen and the light sensor
        for (int s : {1, -1}) bezel(m, shifted(D.on(0, s * 0.30), 0, 0.33), rrect(0.36, 0.020, 0.009, cn), rrect(0.348, 0.010, 0.0045, cn), -0.002, 0.0022, 0.0004, 0.0008, T.plastic, T.rubber);
        if (!old) lathe(m, shifted(D.on(0, 0), 0, 0.36), {{0.013, -0.001}, {0.013, 0.003}, {0.010, 0.0065}, {0, 0.008}}, p.n(16, 6), {T.gloss});
    }
    if (p.look == LK_RETRO) {   // lid let into the wood, chrome knobs in a row, radio in the middle
        retroFace(p, m, D);
        return;
    }
    if (p.look == LK_FIELD) { fieldFace(p, m, D); return; }
    if (p.look != LK_HYPER) {   // glovebox: lid with a gap all round, handle and lock
        double L = D.seg(5, xp), h = std::max(0.05, L - 0.024), w = 0.38;
        Chart c = shifted(D.on(5, xp), 0.0, 0.5 * L);
        int mt = p.theme == TH_CLASSIC ? T.soft : p.theme == TH_UPRIGHT ? T.plastic : T.leather2;
        line(m, c, rrect(w + 0.008, h + 0.008, 0.018, cn), 0.0040, 0.0011, T.rubber, true);
        plate(m, c, rrect(w, h, 0.016, cn), 0.0, 0.0050, 0.0030, p.n(3, 1), mt, mt, 0.0015, 2);
        bezel(m, shifted(c, -0.02, 0.5 * h - 0.022), rrect(0.080, 0.022, 0.006, cn), rrect(0.074, 0.016, 0.005, cn), 0.004, 0.0072, 0.0060, 0.0008, T.metal, T.rubber);
        lathe(m, shifted(c, 0.055, 0.5 * h - 0.022), {{0.0062, 0.004}, {0.0062, 0.0072}, {0.005, 0.0080}, {0, 0.0080}}, p.n(14, 6), {T.metal});
    }
    {   // light switch by the door, bonnet release, start button
        double x = D.x1 - 0.085, L = D.seg(5, x);
        Chart c = shifted(D.on(5, x), 0, 0.62 * L);
        if (L > 0.085 && p.look != LK_HYPER) {
            bezel(m, c, rrect(0.070, 0.062, 0.012, cn), rrect(0.064, 0.056, 0.010, cn), -0.002, 0.0035, 0.0012, 0.001, T.gloss, T.gloss);
            knob(p, m, shifted(c, 0, 0, 0.0014), 0.0165, 0.013);
        }
        Chart k = shifted(D.on(5, p.xDrv - 0.155), 0, 0.60 * L);
        if (p.look != LK_HYPER && p.look != LK_COCKPIT)
        lathe(m, k, {{0.0185, -0.002}, {0.0185, 0.003}, {0.0170, 0.0042}, {0.0150, 0.0042}, {0.0145, 0.0028}, {0, 0.0036}}, p.n(28, 8), {T.metal, T.metal, T.metal, T.rubber, p.sport ? T.red : T.gloss});
        if (p.fine && !p.sport && p.look != LK_COCKPIT) text(m, k, "START", 0, 0, 0.0042, 0.0046, T.white);
    }
    if (p.van || p.theme == TH_UPRIGHT) {   // grab bar in front of the passenger
        Chart c = D.on(3, xp); double L = D.seg(3, xp) * 0.52; std::vector<V> q;
        for (P2 k : std::vector<P2>{{-0.13, 0.0}, {-0.126, 0.026}, {-0.10, 0.036}, {0.10, 0.036}, {0.126, 0.026}, {0.13, 0.0}}) q.push_back(c(k.x, L, k.y));
        sweep(m, spline(q, p.n(4, 1)), {0, 1, 0}, rrect(0.016, 0.026, 0.007, 2), [](int) { return 1.0; }, T.soft);
    }
}

// Hooded instrument housing above the wheel with dials (classic, upright), a rev counter between two screens (sport) or
// one wide display (modern).
static void hyperDisplay(const CabinPlan& p, Msh& m) {      // one slim glass on a carbon arm: a bar of revs, the gear, the speed
    const auto& T = p.m; const int cn = p.n(5, 1); const double w = 0.270, h = 0.098;
    Chart c = plane({p.xDrv, p.yDash + 0.012, p.zDash - 0.045}, {-1, 0, 0}, {0, 1, 0.14});
    const std::vector<P2> o = rpoly({{0.5 * w, 0.5 * h, 0.012}, {-0.5 * w, 0.5 * h, 0.012}, {-0.43 * w, -0.5 * h, 0.012}, {0.43 * w, -0.5 * h, 0.012}}, cn), in = rpoly({{0.485 * w, 0.44 * h, 0.009}, {-0.485 * w, 0.44 * h, 0.009}, {-0.418 * w, -0.44 * h, 0.009}, {0.418 * w, -0.44 * h, 0.009}}, cn);
    plate(m, c, o, -0.014, 0, 0.0030, p.n(2, 1), T.trim, T.trim, 0, 0, true);
    plate(m, c, in, -0.001, 0.0012, 0.0006, 1, T.gloss, T.gloss);
    sweep(m, {c(0, -0.02, -0.010), c(0, -0.045, -0.085)}, {0, 1, 0}, rrect(0.10, 0.030, 0.010, 3), [](int) { return 1.0; }, T.plastic, false, 1);
    lit(p, "Cluster", c, 0.90 * w, 0.84 * h);
    if (p.f >= 3) return;
    const double z = 0.0024; const int n = 24;
    for (int i = 0; i < n; ++i) { const double t = double(i) / (n - 1), x = mix(-0.44, 0.44, t) * w, y0 = 0.018 + 0.004 * std::fabs(2 * t - 1), hh = 0.0145; if (p.f < 2 || i % 3 == 0) line(m, c, {{x, y0}, {x, y0 + hh}}, 0.0078, z, i > 19 ? T.red : i < 9 ? T.white : T.dim); }
    if (!p.fine) return;
    text(m, c, "3", 0, -0.012, 0.034, z, T.white); text(m, c, "118", -0.075, -0.012, 0.019, z, T.white); text(m, c, "KM/H", -0.075, -0.030, 0.0052, z, T.accent);
    for (int k = 0; k < 3; ++k) { const double y = -0.004 - 0.012 * k; line(m, c, {{0.050, y}, {0.100, y}}, 0.0032, z, T.dim); line(m, c, {{0.050, y}, {0.050 + 0.014 * (1 + (k * 5) % 3), y}}, 0.0032, z + 0.001, k == 1 ? T.red : T.accent); }
}
// One sheet of glass across the dash, bent round the driver: instruments, map, and music for the passenger.
static void panorama(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; Dash D(p); const double xl = std::min(p.xDrv + 0.175, D.x1 - 0.06), xr = -std::min(p.xDrv + 0.10, D.x1 - 0.08), h = 0.122, yc = p.yDash + 0.030;
    Chart c = [=](double a, double b, double q) { const double x = -a; return V{x, yc + b, p.zDash - 0.024 + 0.075 * x * x + 0.12 * b - q}; };      // a to the right, as everywhere
    std::vector<V> pa; const int n = p.n(26, 8); for (int i = 0; i <= n; ++i) pa.push_back(c(-mix(xl, xr, double(i) / n), 0, -0.006));
    sweep(m, pa, {0, 1, 0.12}, rrect(0.012, h, 0.0055, p.n(3, 1)), [](int) { return 1.0; }, T.gloss, false, 1);
    for (double x : {0.62 * xl, 0.55 * xr}) sweep(m, {c(-x, -0.02, -0.010), c(-x, -0.075, -0.060)}, {0, 1, 0}, rrect(0.13, 0.030, 0.010, 3), [](int) { return 1.0; }, T.plastic, false, 1);
    lit(p, "Cluster", shifted(c, -p.xDrv, 0), 0.270, h - 0.014); lit(p, "Centre", shifted(c, -0.02, 0), 0.330, h - 0.014);
    if (p.f >= 3) return;
    const double z = 0.0026;
    screenMap(p, m, shifted(c, -0.02, 0), 0.330, h - 0.016, z);
    if (p.f >= 2) return;
    Chart d = shifted(c, -p.xDrv, 0);
    for (int s : {1, -1}) {
        std::vector<P2> bg, fg; const double r = 0.035, val = s > 0 ? 0.58 : 0.30; const int k = p.n(26, 8);
        for (int i = 0; i <= k; ++i) { const double t = double(i) / k, a = PI * (1.2 - 1.4 * t); P2 q{-s * 0.098 + r * std::cos(a), r * std::sin(a)}; bg.push_back(q); if (t <= val) fg.push_back(q); }
        line(m, d, bg, 0.0040, z, T.dim); line(m, d, fg, 0.0040, z + 0.001, s > 0 ? T.accent : T.white);
        if (p.fine) { text(m, d, s > 0 ? "72" : "81", -s * 0.098, 0.002, 0.020, z, T.white); text(m, d, s > 0 ? "KM/H" : "KW", -s * 0.098, -0.018, 0.0046, z, T.white); }
    }
    if (!p.fine) return;
    for (double q : {-1.0, 1.0}) line(m, d, {{q * 0.034, -0.046}, {q * 0.008, 0.022}}, 0.0018, z, T.white);
    text(m, d, "D", 0, 0.038, 0.011, z, T.accent);
    Chart e = shifted(c, p.xDrv - 0.045, 0);      // passenger: cover picture, title, controls
    plate(m, shifted(e, -0.070, 0.004), rrect(0.072, 0.072, 0.006, 3), z - 0.001, z, 0.0003, 1, T.dim, T.dim);
    line(m, shifted(e, -0.070, 0.004), circle(0.020, 20), 0.0030, z + 0.001, T.accent, true);
    text(m, e, "VALTORRE", 0.040, 0.022, 0.0095, z, T.white); line(m, e, {{-0.010, -0.004}, {0.090, -0.004}}, 0.0016, z, T.dim); line(m, e, {{-0.010, -0.004}, {0.036, -0.004}}, 0.0016, z + 0.001, T.accent);
    plate(m, shifted(e, 0.040, -0.026), std::vector<P2>{{-0.005, -0.007}, {0.007, 0}, {-0.005, 0.007}}, z, z + 0.0008, 0.0002, 1, T.white, T.white);
    for (int s : {1, -1}) line(m, e, {{0.040 + s * 0.026, -0.032}, {0.040 + s * 0.026, -0.020}}, 0.0016, z, T.white);
}
static void binnacle(const CabinPlan& p, Msh& m) {
    if (p.look == LK_RETRO) return;                 // its instruments sit in the wood
    if (p.look == LK_HYPER) { hyperDisplay(p, m); return; }
    if (p.look == LK_PANORAMA) { panorama(p, m); return; }
    const auto& T = p.m; const double f = p.f; Dash D(p);
    const bool wide = p.theme == TH_MODERN, cock = p.look == LK_COCKPIT, field = p.look == LK_FIELD;
    const double w = wide ? 0.305 : cock ? 0.395 : field ? 0.300 : 0.340, h = wide ? 0.128 : cock ? 0.150 : field ? 0.125 : 0.145, yc = p.yDash - (wide ? 0.018 : 0.028), zf = p.zDash - 0.012;
    const int cn = p.n(6, 2);
    // outline: flat below, arched above
    auto outl = [&](double k) {
        double a = 0.5 * w - k, b = 0.5 * h - k;
        if (field) return rpoly({{a, -b, 0.012}, {a, b, 0.016}, {-a, b, 0.016}, {-a, -b, 0.012}}, cn);
        if (cock) return rpoly({{0.92 * a, -b, 0.030}, {a, -0.1 * b, 0.05}, {0.80 * a, 0.72 * b, 0.07}, {0.30 * a, b, 0.10}, {-0.30 * a, b, 0.10}, {-0.80 * a, 0.72 * b, 0.07}, {-a, -0.1 * b, 0.05}, {-0.92 * a, -b, 0.030}}, cn);
        return rpoly({{a, -b, 0.022}, {a, 0.25 * b, 0.05}, {0.62 * a, b, 0.05}, {-0.62 * a, b, 0.05}, {-a, 0.25 * b, 0.05}, {-a, -b, 0.022}}, cn);
    };
    // depth rows: from inside the dash back to the lip, round it and in again to the dial plate; the visor reaches farther at the top
    auto vis = [&](double b) { return 0.036 + 0.040 * ramp(-0.5 * h, 0.5 * h, b); };
    struct Row { double k, z; int mode; };
    std::vector<Row> rw = {{0.030, 0.155, 0}, {0.010, 0.100, 0}, {0.0, 0.045, 0}, {0.0, 0.0, 0}, {0.0, 0, 1}, {0.0018, 0.0038, 2}, {0.0050, 0.0050, 2}, {0.0082, 0.0038, 2}, {0.0100, 0, 1}, {0.0120, -0.001, 0}};
    auto o0 = outl(0); const int n = int(o0.size());
    std::vector<std::vector<P2>> rs; for (auto& r : rw) rs.push_back(outl(r.k));
    size_t f0 = m.F.size();
    sheet(m, int(rw.size()), n, [&](int i, int j) {
        P2 q = rs[size_t(i)][size_t(j)]; const Row& r = rw[size_t(i)];
        double back = r.mode == 0 ? -r.z : vis(o0[size_t(j)].y) + (r.mode == 2 ? r.z : 0);
        double y = yc + q.y; if (r.mode == 0 && r.z > 0.05) y -= 0.35 * (r.z - 0.045);   // sinks into the pad at the front
        return V{p.xDrv - q.x, y, zf - back};
    }, [&](int i, int) { return i < 7 ? T.soft : T.plastic; }, false, true);
    m.towards(f0, {0, 0, -1});
    // which way is out: the outer skin at the crown must look up
    {
        double s = 0; int base = int(m.P.size()) - int(rw.size()) * n;
        for (size_t i = f0; i < m.F.size(); ++i) { if (m.F[i][0] >= base + 4 * n || m.F[i][1] >= base + 4 * n || m.F[i][2] >= base + 4 * n) continue; V a = m.P[size_t(m.F[i][0])], g = cross(m.P[size_t(m.F[i][1])] - a, m.P[size_t(m.F[i][2])] - a); s += g.x * (a.x - p.xDrv) + g.y * (a.y - yc); }
        if (s < 0) m.flip(f0);
    }
    if (p.fine) {   // stitched seam over the hood
        std::vector<V> a; for (int j = 0; j < n; ++j) { P2 q = o0[size_t(j)]; if (q.y > -0.2 * h) a.push_back({p.xDrv - q.x * 1.0, yc + q.y + 0.0008, zf - vis(q.y) + 0.010}); }
        std::sort(a.begin(), a.end(), [](V u, V v) { return u.x < v.x; });
        stitches(m, a, {0, 1, 0}, 0.0090, 0.0009, T.thread);
    }
    Chart c = plane({p.xDrv, yc, zf + 0.0}, {-1, 0, 0}, {0, 1, 0.10});
    plate(m, c, outl(0.011), -0.006, 0, 0.0005, 1, T.gloss, T.gloss);
    static const char* const spd[] = {"0", "20", "40", "60", "80", "100", "120", "140", "160", "180", "200", "220", "240"};
    static const char* const rpm[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8"};
    static const char* const few[] = {"", "", "", "", ""};
    if (wide) {
        const double z = 0.0012; lit(p, "Cluster", c, w - 0.050, h - 0.034);
        if (f < 2) for (int s : {1, -1}) {   // two arcs with a number inside
            std::vector<P2> bg, fg; const double r = 0.036; double val = s > 0 ? 0.62 : 0.34;
            for (int k = 0; k <= p.n(26, 8); ++k) { double t = double(k) / p.n(26, 8), a = PI * (1.2 - 1.4 * t); P2 q{-s * 0.090 + r * std::cos(a), -0.002 + r * std::sin(a)}; bg.push_back(q); if (t <= val) fg.push_back(q); }
            line(m, c, bg, 0.0042, z, T.dim); line(m, c, fg, 0.0042, z + 0.001, s > 0 ? T.accent : T.white);
            if (p.fine) { text(m, c, s > 0 ? "72" : "3", -s * 0.090, 0.002, s > 0 ? 0.021 : 0.017, z, T.white); text(m, c, s > 0 ? "KM/H" : "X1000", -s * 0.090, -0.020, 0.0046, z, T.white);
                for (int k = 0; k <= 12; ++k) { double a = PI * (1.2 - 1.4 * k / 12.0); P2 u{std::cos(a), std::sin(a)}; line(m, c, {P2{-s * 0.090, -0.002} + u * 0.0395, P2{-s * 0.090, -0.002} + u * 0.043}, 0.0009, z, T.lens); } }
        }
        if (p.fine) {
            text(m, c, "D", 0, 0.036, 0.012, z, T.accent);
            for (double q : {-1.0, 1.0}) line(m, c, {{q * 0.030, -0.040}, {q * 0.008, 0.018}}, 0.0018, z, T.white);
            plate(m, shifted(c, 0, -0.018), rrect(0.016, 0.011, 0.003, 2), z, z + 0.0018, 0.0005, 1, T.lens, T.lens);
            line(m, c, {{0, 0.002}, {0, 0.014}}, 0.0014, z, T.accent);
            line(m, c, {{-0.030, -0.049}, {0.030, -0.049}}, 0.0010, z, T.dim);
        }
    } else if (cock) {        // the rev counter in the middle, everything else around it, each in a deep tube
        struct G { double x, y, r; int ma, mi; const char* const* n; double v; const char* u; const char* what = ""; };
        for (const G& g : {G{0, 0.002, 0.056, 8, 5, kRpm, 0.12, "X1000", "Rev_8000"}, G{0.105, -0.004, 0.044, 12, 2, kSpd, 0.0, "KM/H", "Speed_240"}, G{-0.092, -0.022, 0.026, 4, 2, kFew, 0.55, "", "Fuel"}, G{-0.150, -0.022, 0.026, 4, 2, kFew, 0.35, "", "Heat_50_130"}, G{-0.121, 0.028, 0.0225, 4, 2, kFew, 0.7, ""}}) {
            dial(p, m, shifted(c, g.x, g.y, 0.002), g.r, g.ma, g.mi, g.n, g.v, T.plastic, g.u, g.what);
            if (f < 3) lathe(m, shifted(c, g.x, g.y, 0.002), {{g.r * 1.10, -0.002}, {g.r * 1.10, 0.0160}, {g.r * 1.075, 0.0172}, {g.r * 1.045, 0.0160}, {g.r * 1.00, 0.0055}}, p.n(40, 10), {T.plastic, T.metal, T.metal, T.plastic}, false);
        }
    } else if (field) {
        dial(p, m, shifted(c, 0.062, 0.002, 0.002), 0.048, 12, 2, kSpd, 0.0, T.metal, "KM/H", "Speed_240");
        for (int i = 0; i < 4; ++i) dial(p, m, shifted(c, -0.030 - 0.058 * (i % 2), i < 2 ? 0.027 : -0.025, 0.002), 0.0225, 4, 2, kFew, 0.25 + 0.15 * i, T.metal, "", kSmall[i]);
    } else if (p.theme == TH_SPORT) {
        dial(p, m, shifted(c, 0, 0.004, 0.002), 0.054, 8, 5, rpm, 0.21, T.metal, "X1000", "Rev_8000");
        for (int s : {1, -1}) {
            Chart q = shifted(c, s * 0.105, 0.0);
            plate(m, q, rrect(0.066, 0.068, 0.010, cn), 0.0, 0.0016, 0.0006, 1, T.metal, T.dim);
            if (!p.fine) continue;
            const double z = 0.0028;
            if (s < 0) { text(m, q, "118", 0, 0.008, 0.017, z, T.white); text(m, q, "KM/H", 0, -0.012, 0.0055, z, T.accent); line(m, q, {{-0.022, -0.024}, {0.022, -0.024}}, 0.0022, z, T.accent); }
            else for (int k = 0; k < 4; ++k) { double y = 0.021 - 0.014 * k; line(m, q, {{-0.024, y}, {0.024, y}}, 0.0030, z, T.plastic); line(m, q, {{-0.024, y}, {-0.024 + 0.012 * (1 + (k * 7) % 4), y}}, 0.0030, z + 0.001, k == 2 ? T.red : T.white); }
        }
    } else {
        const double r = 0.0455;
        dial(p, m, shifted(c, -0.058, -0.004, 0.002), r, 12, 2, spd, 0.0, T.chrome, "KM/H", "Speed_240");
        dial(p, m, shifted(c, 0.058, -0.004, 0.002), r, 8, 4, rpm, 0.11, T.chrome, "X1000", "Rev_8000");
        for (int s : {1, -1}) dial(p, m, shifted(c, s * 0.131, -0.012, 0.002), 0.0215, 4, 2, few, s > 0 ? 0.5 : 0.72, T.chrome, "", s > 0 ? "Fuel" : "Heat_50_130");
        if (p.fine) { plate(m, shifted(c, 0, -0.050, 0.001), rrect(0.050, 0.011, 0.002, 1), 0, 0.001, 0.0002, 1, T.dim, T.dim); text(m, shifted(c, 0, -0.050, 0.0032), "128 450", 0, 0, 0.0062, 0, T.accent);
            for (int k = 0; k < 6; ++k) line(m, c, circle(0.0024, 8, {(k - 2.5) * 0.0105, 0.0460}), 0.0010, 0.0012, k % 3 == 1 ? T.red : k % 3 ? T.accent : T.white, true); }
    }
}

// ------------------------------------------------------------------ centre stack and console: one shell from the dash to the armrest
struct Console {
    const CabinPlan& p; Curve c; double sBend, w, yaw, zEnd; bool stack;
    static Curve path(const CabinPlan& p) {
        const double Z = p.zDash, T = p.yDash, y = p.yCon, ze = p.rear ? p.zHpF - 0.20 : p.zHpF - 0.12;
        if (p.look == LK_RETRO || p.look == LK_FIELD)      // nothing but the tunnel, coming out from under the dash
            return Curve({{Z + 0.16, y + 0.060, 0}, {Z + 0.05, y + 0.030, 0.10}, {Z - 0.10, y + 0.004, 0.20}, {p.zHpF + 0.10, y, 0.4}, {ze, y - 0.004, 0.03}, {ze + 0.012, p.yFloor + 0.02, 0}}, 10);
        if (p.look == LK_PANORAMA)      // a low bridge, open under the dash
            return Curve({{Z + 0.05, y + 0.052, 0}, {Z + 0.012, y + 0.052, 0.018}, {Z - 0.05, y + 0.026, 0.12}, {p.zHpF + 0.20, y, 0.4}, {ze, y - 0.004, 0.03}, {ze + 0.012, p.yFloor + 0.02, 0}}, 10);
        if (p.look == LK_HYPER)         // a spine that rises in one slope from the seats to the dash
            return Curve({{Z + 0.07, T - 0.085, 0}, {Z + 0.030, T - 0.085, 0.015}, {p.zHpF + 0.250, y + 0.012, 0.16}, {p.zHpF + 0.10, y, 0.3}, {ze, y - 0.004, 0.03}, {ze + 0.012, p.yFloor + 0.02, 0}}, 10);
        const double top = p.theme == TH_CLASSIC ? T - 0.055 : p.theme == TH_MODERN ? T - 0.122 : p.theme == TH_UPRIGHT ? T - 0.176 : T - 0.155;
        const double rb = p.sport ? 0.24 : 0.11, up = p.sport ? 0.075 : 0.03;   // sporty tunnels rise towards the dash
        const double z0 = p.theme == TH_CLASSIC ? Z - 0.022 : Z - 0.012;
        return Curve({{z0 + 0.05, top + 0.004, 0}, {z0, top, 0.012}, {z0 + (p.sport ? -0.02 : 0.004), y + up + 0.012, rb}, {p.zHpF + 0.20, y, 0.4}, {ze, y - 0.004, 0.03}, {ze + 0.012, p.yFloor + 0.02, 0}}, 10);
    }
    explicit Console(const CabinPlan& q) : p(q), c(path(q)), w(q.wCon), yaw(q.look == LK_COCKPIT ? 0.26 : q.theme == TH_CLASSIC && q.look != LK_RETRO ? 0.10 : 0), zEnd(q.rear ? q.zHpF - 0.20 : q.zHpF - 0.12) {
        double s = 0.10; while (s < c.L() && c.nrm(s).y < 0.5) s += 0.005; sBend = s;
    }
    double width(double s) const { return s < sBend ? mix(std::max(w, 0.118), w, ramp(sBend - 0.12, sBend, s)) : w; }
    V xf(V q, double s) const {   // older stacks look at the driver
        double a = yaw * (1 - ramp(sBend - 0.16, sBend + 0.10, s)); if (a == 0) return q;
        double z0 = p.zDash + 0.02, z = q.z - z0; return {q.x * std::cos(a) + z * std::sin(a), q.y, z0 + z * std::cos(a) - q.x * std::sin(a)};
    }
    Chart at(double s0) const {   // b runs up the stack / forward on the console
        return [this, s0](double a, double b, double h) { double s = s0 - b; P2 q = c.at(s) + c.nrm(s) * h; return xf({-a, q.y, q.x}, s); };
    }
    double sOfZ(double z) const { double s = sBend; while (s < c.L() - 0.05 && c.at(s).x > z) s += 0.002; return s; }
};

struct ConsoleLayout { double cup0, cup1, lev, arm0, arm1; double vent0, vent1; };   // arc lengths of the cup opening, the lever, the armrest
static ConsoleLayout conLayout(const CabinPlan& p, const Console& C) {
    ConsoleLayout L{};
    L.arm0 = C.sOfZ(p.zHpF + 0.095); L.arm1 = C.sOfZ(C.zEnd + 0.02);
    if (p.theme == TH_CLASSIC) { L.cup1 = L.arm0 - 0.008; L.cup0 = L.cup1 - 0.088; L.lev = C.sOfZ(p.zHpF + 0.33); }
    else { L.lev = C.sOfZ(p.zHpF + 0.315); L.cup1 = L.arm0 - 0.010; L.cup0 = L.cup1 - 0.090; }
    if (p.sport) { L.vent0 = 0; }
    if (p.look == LK_RETRO) { L.lev = C.sOfZ(p.zHpF + 0.36); L.cup0 = L.cup1 = 0; }
    if (p.look == LK_FIELD) { L.lev = C.sOfZ(p.zHpF + 0.38); L.cup0 = L.cup1 = 0; }
    if (p.look == LK_HYPER) L.cup0 = L.cup1 = 0;
    if (p.theme == TH_CLASSIC && p.look != LK_RETRO) { L.vent0 = 0.066; L.vent1 = 0.118; }
    return L;
}

static void consoleBody(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; const double f = p.f; Console C(p); ConsoleLayout L = conLayout(p, C);
    auto ss = C.c.stations(0.045 * f, 0.22 * f);
    auto cutAt = [&](double s) { ss.erase(std::remove_if(ss.begin(), ss.end(), [&](double q) { return std::fabs(q - s) < 0.012 && q > 1e-6; }), ss.end()); ss.push_back(s); };
    const bool open = f < 3;
    const bool cups = L.cup1 > L.cup0, bare = p.look == LK_RETRO || p.look == LK_FIELD;
    if (open) { if (cups) { cutAt(L.cup0); cutAt(L.cup1); } if (L.vent1 > 0) { cutAt(L.vent0); cutAt(L.vent1); } }
    std::sort(ss.begin(), ss.end());
    std::vector<Sta> st;
    for (double s : ss) {
        P2 a = C.c.at(s), n = C.c.nrm(s); double hr = clamp01(n.y);
        double dep = mix(0.13, std::max(0.05, a.y - p.yFloor - 0.012), ramp(0.1, 0.9, hr));
        P2 b = a - n * dep; b.y = std::max(b.y, p.yFloor + 0.01);
        if (s > C.c.L() - 0.10 && n.y < 0.5) b = {a.x + 0.10, a.y};   // rear face
        st.push_back({a, n, b, C.width(s) / C.w, 1, 0, 0});
    }
    const double w = C.w, hw = 0.092;
    std::vector<Lat> lat = {{0, 0, 0.0015, 0}, {0.045, 0, 0.001, 0}, {std::min(hw, w - 0.012), 0, 0, 0}};
    const int nr = p.n(4, 1);
    for (int k = 1; k <= nr; ++k) { double a = 0.5 * PI * k / nr; lat.push_back({w - 0.010 + 0.010 * std::sin(a), 0, -0.010 + 0.010 * std::cos(a), 1}); }
    shell(m, st, lat, p.n(3, 1), 0.004, [&](int i, int z, int k, bool) {
        double s = 0.5 * (ss[size_t(i)] + ss[size_t(std::min(i + 1, int(ss.size()) - 1))]);
        if (open && k < 2 && z != Z_SIDE && ((cups && s > L.cup0 && s < L.cup1) || (L.vent1 > 0 && s > L.vent0 && s < L.vent1))) return -1;
        if (bare) return p.look == LK_RETRO ? T.carpet : T.rubber;
        if (p.look == LK_HYPER) return z == Z_SIDE ? T.leather2 : T.trim;
        if (z == Z_SIDE) return s < C.sBend ? T.plastic : p.theme == TH_CLASSIC || p.theme == TH_UPRIGHT ? T.plastic : T.leather2;
        return s > C.sBend - 0.02 && s < L.arm0 ? (z == 0 ? T.trim : T.plastic) : T.plastic; },
        [&](V q, int i) { return C.xf(q, ss[size_t(i)]); });
}

// levers that come straight out of the tunnel
static void floorLevers(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; const double f = p.f; Console C(p); ConsoleLayout L = conLayout(p, C); const int cn = p.n(4, 1);
    auto boot = [&](const Chart& g, double a, double b, double h, int ring) {      // folded gaiter in a frame
        bezel(m, g, rrect(a + 0.020, b + 0.020, 0.020, cn), rrect(a + 0.004, b + 0.004, 0.016, cn), 0, 0.0060, 0.001, 0.002, ring, T.rubber);
        const double B[][2] = {{1, 0.003}, {0.96, 0.16}, {0.74, 0.30}, {0.78, 0.38}, {0.56, 0.52}, {0.60, 0.60}, {0.38, 0.76}, {0.26, 1.0}};
        std::vector<std::vector<V>> r; for (auto& k : B) { std::vector<V> o; for (auto& q : rrect(a * k[0], b * k[0], 0.42 * std::min(a, b) * k[0], cn)) o.push_back(g(q.x, q.y - 0.06 * k[1] * h, k[1] * h)); r.push_back(o); }
        size_t f0 = m.F.size(); sheet(m, int(r.size()), int(r[0].size()), [&](int i, int j) { return r[size_t(i)][size_t(j)]; }, [&](int, int) { return p.look == LK_RETRO ? T.leather2 : T.rubber; }, false, true); m.outward(f0);
    };
    Chart g = C.at(L.lev);
    if (p.look == LK_RETRO) {      // a cranked chrome lever with a wooden ball, a long handbrake, an ashtray
        boot(g, 0.086, 0.104, 0.060, T.chrome);
        std::vector<V> s = spline({g(0, -0.004, 0.050), g(0, 0.004, 0.105), g(0, -0.018, 0.165), g(0, -0.050, 0.225)}, p.n(5, 2)); tube(m, s, 0.0058, p.n(12, 5), T.chrome);
        const V e = s.back(), d = unit(e - s[s.size() - 2]); Chart k = plane(e, {-1, 0, 0}, unit(cross(d, V{-1, 0, 0})));
        const double r = 0.0225; std::vector<P2> ball; for (int i = 0; i <= p.n(10, 4); ++i) { const double a = PI * (0.12 + 0.88 * i / p.n(10, 4)); ball.push_back({std::max(0.0, r * std::sin(a)), r - r * std::cos(a) - 0.004}); }
        size_t f0 = m.F.size(); lathe(m, k, ball, p.n(24, 8), std::vector<int>(ball.size() - 1, T.trim)); m.outward(f0);
        Chart b = shifted(C.at(L.lev + 0.150), 0.040, 0);
        std::vector<V> q = spline({b(0, 0.065, 0.006), b(0, 0.0, 0.026), b(0, -0.085, 0.048), b(0, -0.145, 0.060)}, p.n(4, 1)); const int nq = int(q.size());
        sweep(m, q, {0, 1, 0}, rrect(0.018, 0.022, 0.008, p.n(4, 1)), [=](int i) { return 0.70 + 0.30 * ramp(0.4, 0.7, double(i) / (nq - 1)); }, T.chrome);
        if (f < 3) { Chart a = shifted(C.at(L.lev + 0.140), -0.036, 0); plate(m, a, rrect(0.060, 0.090, 0.008, cn), -0.001, 0.0080, 0.0030, p.n(2, 1), T.chrome, T.chrome); plate(m, a, rrect(0.044, 0.070, 0.006, cn), 0.0075, 0.0090, 0.0006, 1, T.gloss, T.gloss); }
        return;
    }
    boot(g, 0.110, 0.110, 0.085, T.metal);         // a long lever with a plain knob, beside it the short one for the transfer box
    std::vector<V> s = spline({g(0, 0, 0.075), g(0, 0.010, 0.170), g(0, -0.020, 0.260), g(0, -0.050, 0.330)}, p.n(5, 2)); tube(m, s, 0.0072, p.n(12, 5), T.plastic);
    auto head = [&](const std::vector<V>& w, double r, int mt) { const V e = w.back(), d = unit(e - w[w.size() - 2]); Chart k = plane(e, {-1, 0, 0}, unit(cross(d, V{-1, 0, 0}))); size_t f0 = m.F.size(); lathe(m, k, {{0.5 * r, -0.010}, {0.86 * r, 0.002}, {r, 0.016}, {0.90 * r, 0.030}, {0.55 * r, 0.038}, {0, 0.040}}, p.n(20, 7), {mt, mt, mt, mt, mt}); m.outward(f0); };
    head(s, 0.0235, T.gloss);
    Chart t = shifted(C.at(L.lev + 0.125), -0.030, 0); boot(t, 0.056, 0.056, 0.045, T.metal);
    std::vector<V> u = spline({t(0, 0, 0.035), t(0, 0.004, 0.090), t(0, -0.012, 0.150)}, p.n(4, 2)); tube(m, u, 0.0060, p.n(10, 4), T.plastic); head(u, 0.0170, T.red);
    Chart b = shifted(C.at(L.lev + 0.150), 0.044, 0);
    std::vector<V> q = spline({b(0, 0.060, 0.006), b(0, 0.0, 0.030), b(0, -0.080, 0.056), b(0, -0.135, 0.070)}, p.n(4, 1));
    sweep(m, q, {0, 1, 0}, rrect(0.022, 0.024, 0.009, p.n(4, 1)), [](int) { return 1.0; }, T.rubber);
}
// the spine of the hyper car: an upright screen in the slope, guarded switches, a start button under a red flap, three gear keys
static void hyperSpine(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; Console C(p); const int cn = p.n(5, 1); const double w = 2 * C.w;
    const double s0 = 0.045, s1 = std::max(s0 + 0.12, std::min(s0 + 0.215, C.sOfZ(p.zHpF + 0.33) - 0.01)), h = s1 - s0;
    Chart c = shifted(C.at(0.5 * (s0 + s1)), 0, 0, 0.0065);
    plate(m, c, rrect(w - 0.030, h, 0.010, cn), -0.010, 0, 0.0024, p.n(2, 1), T.metal, T.gloss);
    if (p.f < 3) {
        const double iw = w - 0.046, z = 0.0014; auto tile = [&](double y, double th, int mt) { plate(m, shifted(c, 0, y), rrect(iw, th, 0.004, p.n(3, 1)), 0, z, 0.0003, 1, mt, mt); };
        tile(0.24 * h, 0.40 * h, T.dim); tile(-0.14 * h, 0.26 * h, T.dim); tile(-0.38 * h, 0.14 * h, T.dim);
        if (p.fine) {
            std::vector<P2> tr; for (int i = 0; i < 40; ++i) { const double a = 2 * PI * i / 40, r = 1 + 0.28 * std::sin(2 * a + 0.7) + 0.16 * std::cos(3 * a); tr.push_back({0.23 * iw * r * std::cos(a), 0.24 * h + 0.115 * h * r * std::sin(a)}); }
            line(m, c, tr, 0.0024, z + 0.001, T.white, true); line(m, c, {tr[4], tr[5], tr[6], tr[7], tr[8], tr[9], tr[10]}, 0.0030, z + 0.002, T.red);
            text(m, c, "1:24.6", 0, -0.10 * h, 0.017, z + 0.001, T.white); text(m, c, "PIST", 0, -0.20 * h, 0.0075, z + 0.001, T.accent);
            for (int i = 0; i < 4; ++i) line(m, c, circle(0.0065, 12, {(i - 1.5) * 0.22 * iw, -0.38 * h}), 0.0012, z + 0.001, i ? T.white : T.accent, true);
        }
    }
    double s = s1 + 0.026; Chart t = C.at(s);
    plate(m, t, rrect(w - 0.030, 0.034, 0.004, cn), -0.001, 0.0030, 0.0012, 1, T.metal, T.gloss);
    const int n = std::max(3, int((w - 0.040) / 0.030));
    for (int i = 0; i < n; ++i) { const double x = (i - 0.5 * (n - 1)) * 0.029; toggle(p, m, shifted(t, x, 0, 0.0030), i % 2 ? -0.011 : 0.011, T.metal);
        if (p.f < 2) for (int e : {1, -1}) { std::vector<V> q = {t(x + e * 0.0115, -0.013, 0.003), t(x + e * 0.0115, -0.012, 0.020), t(x + e * 0.0115, 0.0, 0.025), t(x + e * 0.0115, 0.012, 0.020), t(x + e * 0.0115, 0.013, 0.003)}; tube(m, spline(q, 2), 0.0014, 5, T.metal, false, 1); } }
    s += 0.052; Chart b = C.at(s);
    lathe(m, b, {{0.0270, -0.001}, {0.0270, 0.0060}, {0.0250, 0.0080}, {0.0215, 0.0080}, {0.0205, 0.0050}, {0, 0.0062}}, p.n(32, 8), {T.metal, T.metal, T.metal, T.gloss, T.red});
    if (p.fine) text(m, b, "START", 0, 0, 0.0062, 0.0074, T.white);
    s += 0.050; Chart g = C.at(s); static const char* const K[] = {"R", "N", "D"};
    for (int i = 0; i < 3; ++i) { Chart k = shifted(g, (i - 1) * 0.046, 0); plate(m, k, rrect(0.040, 0.030, 0.005, cn), -0.001, 0.0065, 0.0020, p.n(2, 1), T.metal, T.gloss); if (p.fine) text(m, k, K[i], 0, 0, 0.0110, 0.0078, i == 2 ? T.accent : T.white); }
    // a pad for the arm behind them
    const double za = C.c.at(s + 0.030).x, zb = C.zEnd + 0.03; if (za - zb > 0.10) plate(m, plane({0, p.yCon - 0.004, 0.5 * (za + zb)}, {-1, 0, 0}, {0, 0, 1}), rrect(w - 0.020, za - zb, 0.022, cn), 0, 0.030, 0.011, p.n(4, 2), T.leather2, T.leather2, 0.004, p.n(2, 1), true);
}
static void consoleDetail(const CabinPlan& p, Msh& m) {
    if (p.look == LK_RETRO || p.look == LK_FIELD) { floorLevers(p, m); return; }
    if (p.look == LK_HYPER) { hyperSpine(p, m); return; }
    const auto& T = p.m; const double f = p.f; Console C(p); ConsoleLayout L = conLayout(p, C); const int cn = p.n(4, 1);
    // ---- cup holders: a plate with two real wells
    if (f < 3) {
        const double len2 = L.cup1 - L.cup0, r = 0.0365, dx = 0.0455, hw = std::min(0.092, C.w - 0.012); const int n = 4 * p.n(8, 2);
        Chart c = C.at(0.5 * (L.cup0 + L.cup1));
        for (int s : {1, -1}) {
            std::vector<P2> in = circle(r, n, {s * dx, 0}), out;
            for (int i = 0; i < n; ++i) { double a = 2 * PI * i / n, ca = std::cos(a), sa = std::sin(a), x0 = s > 0 ? 0 : -hw, x1 = s > 0 ? hw : 0;
                double tx = ca > 1e-9 ? (x1 - s * dx) / ca : ca < -1e-9 ? (x0 - s * dx) / ca : 1e9, ty = std::fabs(sa) > 1e-9 ? 0.5 * len2 / std::fabs(sa) : 1e9, t = std::min(tx, ty); out.push_back({s * dx + ca * t, sa * t}); }
            int b = int(m.P.size()); for (auto& q : out) m.v(c(q.x, q.y, 0.0002)); for (auto& q : in) m.v(c(q.x, q.y, 0.0002));
            for (int i = 0; i < n; ++i) { int j = (i + 1) % n; m.quad(b + i, b + j, b + n + j, b + n + i, T.gloss); }
            Chart q = shifted(c, s * dx, 0);
            lathe(m, q, {{r + 0.0045, 0.0}, {r + 0.0040, 0.0022}, {r + 0.0012, 0.0026}, {r - 0.0005, 0.0012}, {r - 0.001, -0.004}, {r - 0.0025, -0.046}, {r - 0.006, -0.050}, {0.012, -0.050}, {0.010, -0.0488}, {0, -0.0488}}, n, {T.metal, T.metal, T.metal, T.plastic, T.plastic, T.rubber, T.rubber, T.rubber, T.rubber}, false);
        }
    }
    // ---- armrest box with a padded lid
    {
        double za = C.c.at(L.arm0).x, zb = C.c.at(L.arm1).x, y = p.yCon, h = p.theme == TH_CLASSIC ? 0.085 : p.sport ? 0.045 : 0.075, w = 2 * C.w - 0.012, zc = 0.5 * (za + zb), l = za - zb;
        Chart c = plane({0, y - 0.004, zc}, {-1, 0, 0}, {0, 0, 1});
        plate(m, c, rrect(w - 0.012, l - 0.008, 0.018, cn), 0, h - 0.030, 0.003, 1, T.plastic, T.plastic);
        plate(m, c, rrect(w, l, 0.026, p.n(5, 2)), h - 0.028, h, 0.013, p.n(4, 2), T.leather2, T.leather2, 0.004, p.n(2, 1), true);
        if (p.fine) { auto o = rrect(w - 0.030, l - 0.030, 0.018, 6); std::vector<V> q; for (auto& k : o) q.push_back(c(k.x, k.y, h + 0.0014)); stitches(m, q, {0, 1, 0}, 0.0085, 0.0009, T.thread, true); }
        plate(m, shifted(plane({0, y + h - 0.030, za - 0.004}, {1, 0, 0}, {0, 1, 0}), 0, 0), rrect(0.034, 0.012, 0.004, cn), 0, 0.007, 0.002, 1, T.plastic, T.plastic);
        if (p.rear && f < 3) {   // air outlets for the rear seats
            V o{0, p.yCon - 0.055, C.c.at(C.c.L() - 0.5 * (p.yCon - p.yFloor)).x - 0.0025};
            Chart r = plane(o, {1, 0, 0}, {0, 1, 0});
            for (int s : {1, -1}) { bezel(m, shifted(r, s * 0.041, 0), rrect(0.074, 0.044, 0.008, cn), rrect(0.064, 0.034, 0.005, cn), -0.004, 0.013, 0.0015, 0.0015, T.gloss, T.rubber);
                for (int k = 0; k < 4; ++k) sweep(m, {r(s * 0.041 - 0.032, -0.0125 + 0.0083 * k, 0.007), r(s * 0.041 + 0.032, -0.0125 + 0.0083 * k, 0.007)}, {0, 1, -0.4}, {{0.0045, 0}, {0, 0.0010}, {-0.0045, 0}, {0, -0.0010}}, [](int) { return 1.0; }, T.plastic, false, 0); }
        }
    }
    // ---- metal rails along the upper edges
    if (f < 3) for (int s : {1, -1}) {
        std::vector<V> a; for (double q = C.sBend - 0.03; q < L.arm0 - 0.004; q += 0.028) a.push_back(C.at(q)(s * (C.width(q) - 0.0085), 0, 0.0010));
        sweep(m, a, {0, 1, 0}, {{0.0045, -0.001}, {0.0035, 0.0018}, {0, 0.0026}, {-0.0035, 0.0018}, {-0.0045, -0.001}}, [](int) { return 1.0; }, T.metal);
    }
    if (p.look == LK_PANORAMA) {      // no lever: a turning ring of metal and glass, a charging tray, all else is on the screen
        Chart k = C.at(L.lev + 0.030);
        lathe(m, k, {{0.0330, -0.001}, {0.0330, 0.0020}, {0.0290, 0.0030}, {0.0280, 0.0170}, {0.0262, 0.0190}, {0.0225, 0.0190}, {0.0215, 0.0170}, {0, 0.0178}}, p.n(40, 10), {T.gloss, T.gloss, T.metal, T.metal, T.metal, T.metal, T.gloss});
        if (p.fine) { text(m, k, "D", 0, 0, 0.0130, 0.0192, T.accent); for (int i = 0; i < 36; ++i) { const double a = 2 * PI * i / 36; line(m, k, {{0.0236 * std::cos(a), 0.0236 * std::sin(a)}, {0.0252 * std::cos(a), 0.0252 * std::sin(a)}}, 0.0006, 0.0194, T.rubber); } }
        for (int s : {1, -1}) for (int i = 0; i < 2; ++i) if (f < 3) button(p, m, shifted(k, s * 0.058, 0.014 - 0.026 * i), 0.030, 0.021, T.gloss, T.white, 2 + i + (s > 0));
        const double a = 0.075, b = L.lev - 0.020; if (b - a > 0.09 && f < 3) {
            Chart t = C.at(0.5 * (a + b)); const double l = b - a, wt = 2 * C.w - 0.030;
            bezel(m, t, rrect(wt, l, 0.020, cn), rrect(wt - 0.010, l - 0.010, 0.016, cn), -0.001, 0.0070, 0.0014, 0.0020, T.metal, T.leather2);
            for (int s : {1, -1}) plate(m, shifted(t, s * 0.25 * (wt - 0.018), 0), rrect(0.46 * (wt - 0.018), l - 0.022, 0.012, cn), 0.001, 0.0046, 0.0018, 1, T.rubber, T.rubber);
        }
        return;
    }
    // ---- gear lever
    Chart g = C.at(L.lev);
    if (p.theme == TH_CLASSIC) {
        auto sq = [&](double a, double b, double r, double h, double tw) { std::vector<V> o; for (auto& q : rrect(a, b, r, p.n(4, 1))) o.push_back(g(q.x, q.y + tw, h)); return o; };
        bezel(m, g, rrect(0.108, 0.128, 0.020, cn), rrect(0.096, 0.116, 0.016, cn), 0, 0.005, 0.001, 0.002, T.metal, T.leather2);
        const double B[][3] = {{0.096, 0.116, 0.002}, {0.090, 0.108, 0.012}, {0.070, 0.082, 0.026}, {0.060, 0.070, 0.031}, {0.046, 0.052, 0.046}, {0.038, 0.042, 0.052}, {0.026, 0.028, 0.070}, {0.018, 0.018, 0.088}};
        std::vector<std::vector<V>> rr; for (auto& b : B) rr.push_back(sq(b[0], b[1], 0.42 * std::min(b[0], b[1]), b[2], -0.10 * b[2]));
        size_t f0 = m.F.size(); sheet(m, int(rr.size()), int(rr[0].size()), [&](int i, int j) { return rr[size_t(i)][size_t(j)]; }, [&](int, int) { return T.leather2; }, false, true); m.towards(f0, {0, 0, 0}); m.outward(f0);
        tube(m, {g(0, -0.008, 0.08), g(0, -0.014, 0.135)}, 0.0055, p.n(10, 4), T.metal);
        Chart k = shifted(g, 0, -0.015, 0.128);
        lathe(m, k, {{0.0095, -0.006}, {0.012, 0.0}, {0.0155, 0.012}, {0.0215, 0.028}, {0.0235, 0.039}, {0.0215, 0.049}, {0.0165, 0.0545}, {0.0155, 0.0540}, {0, 0.0556}}, p.n(24, 8), {T.metal, T.leather2, T.leather2, T.leather2, T.leather2, T.leather2, T.metal, T.gloss});
        if (p.fine) { line(m, k, {{-0.007, -0.006}, {-0.007, 0.006}}, 0.0010, 0.0572, T.white); line(m, k, {{0, -0.006}, {0, 0.006}}, 0.0010, 0.0572, T.white); line(m, k, {{0.007, -0.006}, {0.007, 0.006}}, 0.0010, 0.0572, T.white); line(m, k, {{-0.007, 0}, {0.007, 0}}, 0.0010, 0.0572, T.white); }
    } else {
        const bool gate = p.sport;
        bezel(m, g, rrect(gate ? 0.094 : 0.086, 0.150, 0.018, cn), rrect(gate ? 0.088 : 0.080, 0.144, 0.015, cn), 0, 0.0040, 0.0014, 0.0014, T.metal, T.gloss);
        Chart k = shifted(g, 0, 0.012, 0);
        const double tall = p.theme == TH_UPRIGHT ? 0.045 : 0;
        if (tall > 0) lathe(m, shifted(k, 0, -0.004), {{0.036, 0.0014}, {0.032, 0.010}, {0.024, 0.018}, {0.021, 0.028}, {0.013, 0.036}, {0.011, 0.052}}, p.n(20, 6), {T.leather2}, false);
        else lathe(m, k, {{0.029, 0.0014}, {0.029, 0.004}, {0.024, 0.007}, {0.015, 0.009}, {0.012, 0.030}}, p.n(24, 6), {T.gloss, T.metal, T.gloss, T.metal}, false);
        // the grip: a leaning wedge with a metal cap and the lock button
        sweep(m, spline({k(0, 0.002, 0.024 + tall), k(0, -0.002, 0.050 + tall), k(0, -0.010, 0.074 + tall), k(0, -0.022, 0.088 + tall)}, p.n(4, 1)), {0, 0.2, 1}, rrect(0.042, 0.030, 0.012, p.n(4, 1)), [&](int i) { double t = i / (3.0 * p.n(4, 1)); return 0.62 + 0.42 * ramp(0, 0.75, t) - 0.10 * ramp(0.8, 1, t); }, T.leather2);
        plate(m, plane(k(0, -0.016, 0.1005 + tall), {-1, 0, 0}, {0, 0.38, 1}), rrect(0.024, 0.026, 0.008, cn), -0.004, 0.0024, 0.0012, 1, T.metal, T.gloss);
        if (p.fine) { static const char* const G[] = {"P", "R", "N", "D"}; for (int i = 0; i < 4; ++i) text(m, g, G[i], -0.033, 0.052 - 0.021 * i, 0.0078, 0.0026, i == 0 ? T.accent : T.white); }
        for (int s : {1, -1}) if (f < 2) for (int i = 0; i < 2; ++i) button(p, m, shifted(g, s * 0.031, -0.048 - 0.019 * i * 1.0, 0.0014), 0.017, 0.013, T.plastic, T.white, 2 + i);
    }
    // ---- parking brake: a lever beside the box in older cars, a small switch otherwise
    if (p.theme == TH_CLASSIC) {
        double s0 = L.cup0 - 0.06; Chart c = shifted(C.at(s0), -0.070 + 0.0, 0);
        std::vector<V> q = spline({c(0.012, 0.045, 0.004), c(0.012, -0.01, 0.020), c(0.012, -0.075, 0.036), c(0.012, -0.135, 0.050)}, p.n(4, 1)); int nq = int(q.size());
        sweep(m, q, {0, 1, 0}, rrect(0.022, 0.026, 0.009, p.n(4, 1)), [=](int i) { return 0.72 + 0.28 * ramp(0.3, 0.6, double(i) / (nq - 1)); }, T.leather2);
        V d = unit(q[size_t(nq - 1)] - q[size_t(nq - 2)]); tube(m, {q.back(), q.back() + d * 0.014}, 0.0058, p.n(10, 4), T.chrome);
    } else if (f < 3) {
        Chart c = shifted(g, 0, -0.050, 0.0014);
        plate(m, c, rrect(0.024, 0.030, 0.004, cn), 0, 0.0060, 0.0018, p.n(2, 1), T.metal, T.gloss);
        if (p.fine) { line(m, c, circle(0.0052, 14), 0.0011, 0.0072, T.red, true); text(m, c, "P", 0, 0, 0.0058, 0.0072, T.red); }
    }
    // ---- what the stack carries, from the top
    const double w = C.width(0.1);
    if (f >= 3.0) return;
    if (p.theme == TH_CLASSIC) {
        const double sv = 0.5 * (L.vent0 + L.vent1), hv = L.vent1 - L.vent0; const double half = std::min(0.092, C.w - 0.012) * C.width(sv) / C.w;
        for (int s : {1, -1}) vent(p, m, shifted(C.at(sv), s * 0.5 * half, 0), half - 0.002, hv, 4, T.gloss);
        double s = L.vent1 + 0.012;
        Chart r = C.at(s + 0.030);   // radio with a display, two knobs and station keys
        plate(m, r, rrect(2 * w - 0.030, 0.056, 0.004, cn), -0.001, 0.0045, 0.0012, 1, T.gloss, T.plastic);
        plate(m, shifted(r, 0, 0.010, 0.004), rrect(0.112, 0.022, 0.002, 1), 0, 0.0014, 0.0004, 1, T.gloss, T.dim);
        if (p.fine) { text(m, shifted(r, 0, 0.010, 0.0066), "FM 98.4", 0, 0, 0.0100, 0, T.accent); }
        for (int q : {1, -1}) knob(p, m, shifted(r, q * 0.079, 0.004, 0.005), 0.0105, 0.012, false);
        for (int i = 0; i < 6; ++i) button(p, m, shifted(r, (i - 2.5) * 0.0185, -0.013, 0.0045), 0.0165, 0.0085, T.plastic, T.white, 0);
        s += 0.068; Chart b = C.at(s + 0.008);   // row of switches with the hazard key in the middle
        for (int i = 0; i < 5; ++i) button(p, m, shifted(b, (i - 2) * 0.0375, 0), 0.0355, 0.0165, T.plastic, i == 2 ? T.red : T.white, i == 2 ? 1 : 2 + i % 3);
        s += 0.026; Chart k = C.at(s + 0.024);
        plate(m, k, rrect(2 * w - 0.030, 0.054, 0.006, cn), -0.001, 0.0022, 0.0010, 1, T.plastic, T.plastic);
        for (int i = -1; i <= 1; ++i) knob(p, m, shifted(k, i * 0.064, 0, 0.0022), 0.0160, 0.015);
    } else {
        double s = p.theme == TH_UPRIGHT ? 0.075 : 0.068;
        if (p.theme == TH_SPORT) { for (int q : {1, -1}) nozzle(p, m, shifted(C.at(s + 0.030), q * 0.050, 0), 0.034); s += 0.082; }
        Chart k = C.at(s + 0.018);   // climate: a dark strip, two turning rings and flat keys between them
        plate(m, k, rrect(2 * w - 0.026, 0.040, 0.008, cn), -0.001, 0.0026, 0.0012, 1, T.metal, T.gloss);
        for (int q : {1, -1}) knob(p, m, shifted(k, q * 0.080, 0, 0.0026), 0.0135, 0.013);
        if (p.fine) for (int q : {1, -1}) text(m, k, "21.5", q * 0.046, 0.007, 0.0080, 0.0040, T.white);
        for (int i = 0; i < 4; ++i) button(p, m, shifted(k, (i - 1.5) * 0.0195, -0.0085, 0.0026), 0.0180, 0.0100, T.gloss, i == 1 ? T.accent : T.white, 2 + i % 4);
        s += 0.056; Chart b = C.at(s + 0.006);
        for (int i = 0; i < 6; ++i) button(p, m, shifted(b, (i - 2.5) * 0.0290, 0), 0.0275, 0.0145, i == 2 || i == 3 ? T.gloss : T.plastic, i == 2 ? T.red : T.white, i == 2 ? 1 : i + 2 > 5 ? 0 : 2 + i % 4);
        s += 0.022;
        double e = L.lev - 0.084; s = std::max(s + 0.004, e - 0.175);   // tray in front of the lever: a dark hollow with a ribbed floor, and two sockets
        if (e - s > 0.07) {
            Chart t = C.at(0.5 * (s + e)); double l = e - s, wt = 2 * C.w - 0.034;
            bezel(m, t, rrect(wt, l, 0.014, cn), rrect(wt - 0.012, l - 0.012, 0.010, cn), -0.001, 0.0065, 0.0016, 0.0018, p.sport ? T.metal : T.gloss, T.rubber);
            if (f < 2) for (int k = 0, n = int((wt - 0.04) / 0.011); k < n; ++k) { double x = (k - 0.5 * (n - 1)) * 0.011; std::vector<V> q; for (int i = 0; i <= 4; ++i) q.push_back(t(x, (0.5 * l - 0.014) * (0.5 * i - 1), 0.0021)); tube(m, q, 0.0016, 4, T.rubber, false, 1); }
        }
    }
}

// free standing centre display (all but the classic theme, which has a radio)
static void centreDisplay(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; if (p.theme == TH_CLASSIC || p.look == LK_HYPER || p.look == LK_PANORAMA || p.look == LK_FIELD) return;
    const bool tall = p.sport; const double w = tall ? 0.215 : p.theme == TH_UPRIGHT ? 0.225 : 0.285, h = tall ? 0.125 : p.theme == TH_UPRIGHT ? 0.135 : 0.150;
    double y = p.theme == TH_MODERN ? p.yDash + 0.022 : p.theme == TH_UPRIGHT ? p.yDash + 0.018 : p.yDash + 0.004;
    Chart c = plane({0, y, p.zDash - 0.030}, {-1, 0, 0.055}, {0, 1, 0.13});
    const int cn = p.n(5, 1);
    plate(m, c, rrect(w, h, 0.012, cn), -0.010, 0, 0.0025, p.n(2, 1), T.metal, T.gloss, 0, 0, true);
    screenMap(p, m, c, w - 0.018, h - 0.018, 0.0011); lit(p, "Centre", c, w - 0.018, h - 0.018);
    if (p.f < 3) sweep(m, {c(0, -0.02, -0.008), c(0, -0.03, -0.060)}, {0, 1, 0}, rrect(0.12, 0.05, 0.012, 3), [](int) { return 1.0; }, T.plastic, false, 1);   // stalk into the pad
}

// ------------------------------------------------------------------ steering wheel and column
static void steering(const CabinPlan& p, Msh& m) {
    const bool retro = p.look == LK_RETRO, hyper = p.look == LK_HYPER, pano = p.look == LK_PANORAMA, field = p.look == LK_FIELD, cock = p.look == LK_COCKPIT, thin = retro || field;
    const auto& T = p.m; const double f = p.f, cs = std::cos(p.tilt), sn = std::sin(p.tilt), R = retro ? 0.193 : field ? 0.196 : hyper ? 0.170 : p.sport ? 0.176 : p.theme == TH_UPRIGHT ? 0.192 : 0.184;
    const bool flat = p.sport;
    Chart c = plane(p.wheel, {-1, 0, 0}, {0, cs, sn});   // c: towards the driver
    // ---- rim
    const int nu = p.n(72, 18), nv = p.n(14, 6);
    auto rim = [&](double a, double r) {
        double x = r * std::cos(a), y = r * std::sin(a);
        if (pano || hyper) {      // squared off: a little for the one, a lot for the other
            const double e = pano ? 0.80 : 0.72, X = r * std::copysign(std::pow(std::fabs(std::cos(a)), e), std::cos(a)), Y = r * (pano ? 0.92 : 0.80) * std::copysign(std::pow(std::fabs(std::sin(a)), e), std::sin(a)); return P2{X, Y};
        }
        if (flat) { double lim = -0.86 * r; if (y < lim + 0.03) { double t = (lim + 0.03 - y); y = lim + 0.03 - 0.03 * (1 - std::exp(-t / 0.03)); } }
        return P2{x, y};
    };
    auto grip = [&](double a) { double q = std::fabs(std::fabs(a > PI ? a - 2 * PI : a) - 0.5 * PI); q = 0.5 * PI - q; double g = std::exp(-std::pow((q - 0.42) / 0.20, 2)); return 1 + (a < PI && !thin ? 0.16 * g : 0.0); };
    size_t f0 = m.F.size();
    const double bar = retro ? 0.0108 : field ? 0.0118 : cock ? 0.0152 : p.theme == TH_CLASSIC ? 0.0138 : 0.0158;
    std::vector<P2> pc(static_cast<size_t>(nu)), po(static_cast<size_t>(nu));
    for (int i = 0; i < nu; ++i) { double a = 2 * PI * i / nu; pc[size_t(i)] = rim(a, R); P2 q = rim(a + 0.01, R) - rim(a - 0.01, R); po[size_t(i)] = P2{q.y, -q.x} * (1 / len(q)); }
    sheet(m, nu, nv, [&](int i, int j) {
        double b = 2 * PI * j / nv, g = grip(2 * PI * i / nu), k = std::cos(b);
        P2 q = pc[size_t(i)] + po[size_t(i)] * (bar * 0.93 * g * k); return c(q.x, q.y, 0.030 + bar * 1.08 * g * std::sin(b)); },
        [&](int i, int) { double a = std::fmod(2 * PI * (i + 0.5) / nu, PI); bool side = a < 0.62 || a > PI - 0.62; if (retro) return T.trim; if (field) return T.rubber; return p.sport && !side && f < 3 ? T.soft : T.leather2; }, true, true);
    m.outward(f0);
    if (p.fine && !thin) {   // stitching round the inside
        std::vector<V> q; for (int i = 0; i < nu; ++i) { P2 k = pc[size_t(i)] - po[size_t(i)] * (bar * 0.93 * grip(2 * PI * i / nu) + 0.0002); q.push_back(c(k.x, k.y, 0.030)); }
        stitches(m, q, c(0, 0, 1) - c(0, 0, 0), 0.0072, 0.0010, T.thread, true);
        if (p.sport && !hyper) { std::vector<V> b; for (int j = 0; j < 14; ++j) { double t = 2 * PI * j / 14; b.push_back(c(0, R + (bar + 0.0006) * std::cos(t) * 0.94, 0.030 + (bar + 0.0006) * 1.08 * std::sin(t))); } tube(m, b, 0.0018, 5, T.red, true); }
    }
    // ---- spokes: plates that sink from the rim to the boss
    auto dish = [&](const Chart& k) { return Chart([=](double x, double y, double z) { double r = std::hypot(x, y) / R; return k(x, y, z + 0.022 * r * r + 0.002); }); };
    Chart d = dish(c); const int cn = p.n(5, 1), rg = p.n(3, 1);
    if (thin) {      // flat metal spokes: drilled ones in the retro wheel, plain rods in the field one
        const std::vector<double> an = retro ? std::vector<double>{0.0, PI, 1.5 * PI} : std::vector<double>{0.10, PI - 0.10, 1.30 * PI, 1.70 * PI};
        for (double a : an) {
            const double ca = std::cos(a), sa = std::sin(a); Chart k = [=](double x, double y, double z) { return d(x * ca - y * sa, x * sa + y * ca, z); };
            const double w0 = retro ? 0.0170 : 0.0105, w1 = retro ? 0.0125 : 0.0085;
            plate(m, k, rpoly({{0.030, -w0, 0.004}, {R - 0.001, -w1, 0.003}, {R - 0.001, w1, 0.003}, {0.030, w0, 0.004}}, cn), 0.000, retro ? 0.0032 : 0.0065, 0.0010, 1, retro ? T.chrome : T.plastic, retro ? T.chrome : T.plastic, 0, rg, true);
            if (retro && f < 3) for (int i = 0; i < 4; ++i) lathe(m, shifted(k, 0.068 + 0.027 * i, 0, 0.0032), {{0.0078 - 0.0007 * i, -0.0002}, {0.0074 - 0.0007 * i, 0.0008}, {0.0064 - 0.0007 * i, 0.0002}, {0, 0.0003}}, p.n(16, 6), {T.metal, T.metal, T.rubber});
        }
        if (retro) lathe(m, shifted(c, 0, 0, 0.006), {{0.0480, -0.006}, {0.0480, 0.006}, {0.0440, 0.0105}, {0.0345, 0.0120}, {0.0330, 0.0105}, {0.0325, 0.0150}, {0.0280, 0.0195}, {0.0150, 0.0218}, {0, 0.0222}}, p.n(40, 10), {T.chrome, T.chrome, T.chrome, T.chrome, T.gloss, T.gloss, T.gloss, T.gloss});
        else pillow(m, shifted(c, 0, 0, 0.004), 0.052, 0.052, 0.026, 0.9, 0.6, p.n(28, 9), p.n(10, 4), T.plastic);
        if (p.fine) { Chart q = shifted(c, 0, 0, retro ? 0.0282 : 0.030); plate(m, q, std::vector<P2>{{0.0075, 0.0060}, {-0.0075, 0.0060}, {0, -0.0085}}, -0.001, 0.0008, 0.0004, 1, T.chrome, T.chrome); }
        moving(p, m, "Interior_Steering", PK_STEER, p.wheel, c(0, 0, 1) - c(0, 0, 0), 7.85);
        // a slender column with one stalk
        V back = c(0, 0, -0.004) - c(0, 0, 0), o = p.wheel + back, e{p.xDrv, std::min(p.yDash - 0.10, p.wheel.y - 0.055), p.zDash + 0.05};
        const int np = p.n(6, 2); std::vector<V> pa; for (int i = 0; i <= np; ++i) pa.push_back(o + (e - o) * (double(i) / np));
        tube(m, pa, retro ? 0.021 : 0.026, p.n(20, 7), retro ? T.metal : T.plastic, false, 1);
        if (f < 3) { Chart k = shifted(c, 0, 0, -0.050); std::vector<V> st = spline({k(-0.015, 0.006, 0), k(-0.085, 0.014, 0.002), k(-0.150, 0.024, 0.010)}, p.n(4, 1)); tube(m, st, 0.0034, p.n(8, 4), T.chrome); V d2 = unit(st.back() - st[st.size() - 2]); tube(m, {st.back(), st.back() + d2 * 0.018}, 0.0070, p.n(12, 5), retro ? T.lens : T.rubber); }
        return;
    }
    const double Rs = hyper ? 0.985 * R : R;
    for (int s : {1, -1}) {
        std::vector<P3> o = {{0.040, -0.034, 0.01}, {Rs - 0.030, -0.020, 0.02}, {Rs - 0.004, -0.040, 0.004}, {Rs - 0.002, 0.030, 0.004}, {Rs - 0.035, 0.014, 0.02}, {0.040, 0.026, 0.01}};
        if (s < 0) { for (auto& q : o) q.x = -q.x; std::reverse(o.begin(), o.end()); }
        plate(m, d, rpoly(o, cn), -0.010, 0.004, 0.003, p.n(2, 1), T.plastic, T.plastic, 0, rg, true);
        if (f < 3) {   // key pads
            Chart k = shifted(d, s * 0.097, -0.002, 0.004);
            plate(m, k, rrect(0.058, 0.034, 0.010, cn), -0.001, 0.0024, 0.0009, 1, T.metal, T.gloss);
            for (int i = 0; i < 2; ++i) button(p, m, shifted(k, s * (0.0125 - 0.025 * i), 0.0075, 0.0024), 0.0200, 0.0125, T.plastic, T.white, i ? 5 : 0);
            if (p.theme == TH_CLASSIC || p.look == LK_UPRIGHT) button(p, m, shifted(k, 0, -0.0085, 0.0024), 0.044, 0.0110, T.plastic, T.white, 0);
            else { Chart q = shifted(k, 0, -0.0080, 0.0024); std::vector<P2> pr{{0.0058, 0}, {0.0058, 0.003}, {0.0045, 0.0045}, {0, 0.0048}}; lathe(m, q, pr, p.n(14, 6), {T.metal}); for (int i : {1, -1}) button(p, m, shifted(q, i * 0.0165, 0), 0.0165, 0.0105, T.plastic, T.white, 3); }
        }
    }
    if (pano) {        // two spokes only: a line of light in the boss instead
        line(m, shifted(c, 0, 0, 0), {{-0.030, -0.040}, {0.030, -0.040}}, 0.0016, 0.0300, T.accent);
    } else if (hyper) {   // two turning switches and a red key below the boss
        const double lo = -0.80 * R + 0.004;
        plate(m, d, rpoly({{0.050, -0.030, 0.006}, {-0.050, -0.030, 0.006}, {-0.062, lo, 0.008}, {0.062, lo, 0.008}}, cn), -0.010, 0.004, 0.003, p.n(2, 1), T.trim, T.trim, 0, rg, true);
        if (f < 3) for (int s : {1, -1}) { knob(p, m, shifted(d, s * 0.036, 0.5 * (lo - 0.035), 0.004), 0.0130, 0.015); button(p, m, shifted(d, s * 0.062, 0.036, 0.004), 0.018, 0.013, s > 0 ? T.red : T.accent, T.white, 0); }
    } else if (cock) {      // one broad lower spoke
        plate(m, d, rpoly({{0.044, -0.030, 0.006}, {-0.044, -0.030, 0.006}, {-0.030, -R + 0.040, 0.02}, {-0.046, -R + 0.004, 0.004}, {0.046, -R + 0.004, 0.004}, {0.030, -R + 0.040, 0.02}}, cn), -0.010, 0.003, 0.003, p.n(2, 1), T.soft, T.soft, 0, rg, true);
    } else if (p.theme == TH_CLASSIC || p.theme == TH_UPRIGHT) {   // two lower spokes
        for (int s : {1, -1}) { std::vector<P3> o = {{s * 0.006, -0.030, 0.004}, {s * 0.020, -R + 0.03, 0.02}, {s * 0.014, -R + 0.004, 0.003}, {s * 0.062, -R * 0.94 + 0.004, 0.003}, {s * 0.046, -R + 0.05, 0.02}, {s * 0.042, -0.030, 0.004}}; if (s < 0) std::reverse(o.begin(), o.end()); plate(m, d, rpoly(o, cn), -0.010, 0.003, 0.003, p.n(2, 1), T.plastic, T.plastic, 0, 1, true); }
    } else {   // one split lower spoke with a metal surround
        double lo = flat ? -0.86 * R + 0.012 : -R + 0.006;
        std::vector<P3> o = {{0.028, -0.03, 0.004}, {-0.028, -0.03, 0.004}, {-0.020, lo + 0.035, 0.02}, {-0.034, lo, 0.004}, {0.034, lo, 0.004}, {0.020, lo + 0.035, 0.02}};
        plate(m, d, rpoly(o, cn), -0.010, 0.003, 0.003, p.n(2, 1), T.metal, T.metal, 0, rg, true);
        if (f < 3) plate(m, d, rrect(0.016, 0.048, 0.006, cn, {0, 0.5 * (lo - 0.05) + 0.004}), 0.001, 0.0044, 0.0008, 1, T.gloss, T.gloss);
    }
    // ---- boss with the airbag lid and a neutral badge
    const double bw = p.theme == TH_CLASSIC || p.theme == TH_UPRIGHT ? 0.066 : 0.056, bh = p.theme == TH_CLASSIC ? 0.056 : 0.051;
    pillow(m, shifted(c, 0, -0.003, 0.006), bw, bh, 0.030, p.sport ? 0.95 : 0.62, 0.42, p.n(36, 10), p.n(14, 5), T.soft);
    lathe(m, shifted(c, 0, 0.000, 0.0345), {{0.0170, -0.002}, {0.0170, 0.0022}, {0.0156, 0.0034}, {0.0142, 0.0030}, {0.0138, 0.0016}, {0, 0.0026}}, p.n(32, 8), {T.chrome, T.chrome, T.chrome, T.gloss, T.gloss});
    if (p.fine) { plate(m, shifted(c, 0, 0, 0.0345), std::vector<P2>{{0.0075, 0.0060}, {-0.0075, 0.0060}, {0, -0.0085}}, 0.0024, 0.0042, 0.0006, 1, T.metal, T.metal);
        if (p.theme != TH_CLASSIC) for (int s : {1, -1}) line(m, shifted(c, 0, 0, 0.0), {{s * 0.020, 0.040}, {s * 0.045, 0.004}, {s * 0.030, -0.038}}, 0.0012, 0.0372, T.rubber); }
    // ---- paddles
    if (p.theme != TH_CLASSIC && p.theme != TH_UPRIGHT && !pano && f < 3) for (int s : {1, -1}) {
        std::vector<P3> o = {{0.092, -0.020, 0.006}, {0.128, -0.030, 0.012}, {0.146, 0.010, 0.02}, {0.138, 0.058, 0.010}, {0.116, 0.052, 0.012}, {0.096, 0.018, 0.012}};
        if (s < 0) { for (auto& q : o) q.x = -q.x; std::reverse(o.begin(), o.end()); }
        plate(m, shifted(c, 0, 0, -0.012), rpoly(o, cn), 0, 0.0045, 0.0014, 1, T.metal, T.metal, 0, 0, true);
    }
    moving(p, m, "Interior_Steering", PK_STEER, p.wheel, c(0, 0, 1) - c(0, 0, 0), 7.85);
    // ---- column: shroud, stalks, ignition lock
    V back = c(0, 0, -0.012) - c(0, 0, 0), o = p.wheel + back, e{p.xDrv, std::min(p.yDash - 0.10, p.wheel.y - 0.055), p.zDash + 0.05};
    std::vector<P2> sh = rpoly({{0.056, -0.044, 0.024}, {0.056, 0.020, 0.028}, {0.030, 0.036, 0.03}, {-0.030, 0.036, 0.03}, {-0.056, 0.020, 0.028}, {-0.056, -0.044, 0.024}}, p.n(5, 1));
    std::vector<V> pa; const int np = p.n(6, 2); for (int i = 0; i <= np; ++i) pa.push_back(o + (e - o) * (double(i) / np));
    sweep(m, pa, {0, 1, 0}, sh, [=](int i) { double t = double(i) / np; return 0.80 + 0.24 * ramp(0, 0.35, t) + 0.10 * t; }, T.plastic, false, 1);
    if (f < 3) {
        for (int s : {1, -1}) {   // stalks: a stem, a flat grip and a turning end
            double y = 0.012; Chart k = shifted(c, 0, 0, -0.045);
            std::vector<V> st = spline({k(s * 0.048, y, 0), k(s * 0.085, y + 0.004, 0.003), k(s * 0.150, y + 0.012, 0.012)}, p.n(4, 1)); int ns = int(st.size());
            sweep(m, st, unit(c(0, 0, 1) - c(0, 0, 0)), rrect(0.019, 0.011, 0.005, p.n(3, 1)), [=](int i) { return 0.55 + 0.45 * ramp(0.25, 0.6, double(i) / (ns - 1)); }, T.plastic);
            V d2 = unit(st[size_t(ns - 1)] - st[size_t(ns - 2)]); tube(m, {st.back() + d2 * 0.006, st.back() + d2 * 0.022}, 0.0085, p.n(12, 5), T.rubber, false, 1);
        }
    }
}

static void pedals(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; const double f = p.f; const bool three = p.theme == TH_CLASSIC;
    const double z = p.zToe - 0.045, y = p.yFloor + 0.135;
    struct Pd { double x, w, h, dy, dz; bool hang; };
    std::vector<Pd> v = {{-0.115, 0.052, 0.170, -0.045, 0.012, false}, {three ? -0.012 : 0.010, three ? 0.066 : 0.115, 0.066, 0.030, -0.012, true}};
    if (three) v.push_back({0.095, 0.066, 0.066, 0.030, -0.012, true});
    v.push_back({three ? 0.185 : 0.165, 0.062, 0.200, -0.045, 0.026, false});   // foot rest
    const double lim = p.side(p.zToe - 0.05, p.yFloor + 0.12) - 0.045;
    for (size_t i = 0; i < v.size(); ++i) {
        const Pd& q = v[i]; double x = std::min(p.xDrv + q.x, lim - 0.5 * q.w);
        Chart c = plane({x, y + q.dy, z + q.dz}, {-1, 0, 0}, {0, 0.86, 0.50});
        plate(m, c, rrect(q.w, q.h, 0.009, p.n(4, 1)), -0.007, 0.0, 0.0022, p.n(2, 1), T.metal, p.sport ? T.metal : T.rubber, 0, 0, true);
        if (f < 3) { int n = std::max(2, int(q.h / 0.017)); for (int k = 0; k < n; ++k) { double b = q.h * ((k + 0.5) / n - 0.5); plate(m, shifted(c, 0, b), rrect(q.w - 0.014, 0.0070, 0.003, p.n(2, 1)), -0.0005, 0.0030, 0.001, 1, T.rubber, T.rubber); } }
        if (q.hang) tube(m, spline({c(0, 0, -0.006), c(0, 0.03, -0.022), {x, y + 0.13, p.zToe + 0.005}, {x, y + 0.24, p.zToe + 0.05}}, p.n(3, 1)), 0.0075, p.n(8, 4), T.plastic, false, 0);
        else if (i == 0) tube(m, {c(0, 0.04, -0.006), {x, y + 0.10, p.zToe + 0.03}}, 0.006, p.n(8, 4), T.plastic, false, 0);
        if (i + 1 < v.size()) {      // the foot rest stays
            const double h = q.hang ? 0.24 : 0.145; moving(p, m, i == 0 ? "Interior_Pedal_Throttle" : i == 1 ? "Interior_Pedal_Brake" : "Interior_Pedal_Clutch", PK_PEDAL, {x, y + (q.hang ? h : -h), p.zToe + (q.hang ? 0.05 : -0.02)}, {q.hang ? -1.0 : 1.0, 0, 0}, (i == 0 ? 0.050 : i == 1 ? 0.065 : 0.120) / h);
        }
    }
}

// ------------------------------------------------------------------ floor
static void floorPan(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; const double f = p.f;
    // carpet from the boot to the toe board, narrower between the wheels
    std::vector<double> zs = {p.zFloorR, p.zToe};
    for (int ax = 0; ax < 2; ++ax) { auto t = p.tub(ax); for (double z : {t.zh - t.R, t.zh + t.R}) if (p.zFloorR < z && z < p.zToe) zs.push_back(z); }
    for (double z : np_linspace(p.zFloorR, p.zToe, size_t(p.n(40, 12)))) zs.push_back(z);
    std::sort(zs.begin(), zs.end());
    std::vector<double> zk; for (double z : zs) if (zk.empty() || z - zk.back() > 1e-4) zk.push_back(z);
    auto yf = [&](double z) { return std::max(p.yFloor, auxTrayY(p.b, z) + 0.055); };
    auto quad = [&](V a, V b, V c, V d) { m.quad(m.v(a), m.v(b), m.v(c), m.v(d), T.carpet); };
    std::vector<P2> e;   // half width at both ends of every strip
    for (size_t i = 0; i + 1 < zk.size(); ++i) {
        double w = p.xFloor;
        for (int ax = 0; ax < 2; ++ax) { auto t = p.tub(ax); if (std::fabs(0.5 * (zk[i] + zk[i + 1]) - t.zh) < t.R) w = std::min(w, t.xl); }
        e.push_back({w, zk[i]}); e.push_back({w, zk[i + 1]});
    }
    for (size_t i = 0; i < e.size(); i += 2) {
        double w = e[i].x, a = e[i].y, c = e[i + 1].y, ya = yf(a), yc = yf(c);
        quad({w, ya, a}, {-w, ya, a}, {-w, yc, c}, {w, yc, c});
        quad({w, yc - 0.03, c}, {-w, yc - 0.03, c}, {-w, ya - 0.03, a}, {w, ya - 0.03, a});
        for (int s : {1, -1}) { V q[4] = {{s * w, ya - 0.03, a}, {s * w, ya, a}, {s * w, yc, c}, {s * w, yc - 0.03, c}}; if (s > 0) quad(q[0], q[1], q[2], q[3]); else quad(q[3], q[2], q[1], q[0]); }
        for (int k = 0; k < 2; ++k) {   // steps between strips of different width
            double o = k ? (i ? e[i - 1].x : 0) : (i + 2 < e.size() ? e[i + 2].x : 0), y = k ? ya : yc, z = k ? a : c;
            if (w > o + 1e-6) for (int s : {1, -1}) { V q[4] = {{s * o, y - 0.03, z}, {s * w, y - 0.03, z}, {s * w, y, z}, {s * o, y, z}}; if ((s > 0) != (k == 1)) quad(q[0], q[1], q[2], q[3]); else quad(q[3], q[2], q[1], q[0]); }
        }
    }
    // tunnel
    {
        double za = p.rear ? p.zHpR + 0.30 : p.zHpF - 0.10, zb = p.zToe + 0.06, h = p.van ? 0.05 : std::min(0.13, p.hp * 0.6), w = p.van ? 0.10 : 0.125; const int n = p.n(12, 5);
        size_t f0 = m.F.size();
        sheet(m, n + 1, 2, [&](int i, int j) { double t = PI * i / n, c = std::cos(t), s = std::sin(t); return V{w * std::copysign(std::pow(std::fabs(c), 0.6), c), p.yFloor - 0.004 + h * std::pow(s, 0.7), j ? zb : za}; }, [&](int, int) { return T.carpet; });
        m.towards(f0, {0, 1, 0});
        plate(m, plane({0, p.yFloor + 0.5 * h - 0.01, za}, {1, 0, 0}, {0, 1, 0}), rrect(2 * w - 0.004, h, 0.04, 3), -0.01, 0.0, 0.004, 1, T.carpet, T.carpet);
    }
    // toe board rising behind the pedals up to the dash
    const double xTyre = p.b.X(p.d.zF, p.d.rf) - p.d.tuck_f - p.d.twf - 0.07, xt = p.zDashF < p.d.zF - p.d.Raf - 0.05 ? p.xFloor : std::min(p.xFloor, xTyre);
    {
        size_t f0 = m.F.size(); Curve c({{p.zToe - 0.02, p.yFloor + 0.003, 0}, {p.zToe + 0.015, p.yFloor + 0.003, 0.05}, {p.zDashF - 0.03, p.yDashB + 0.06, 0.05}, {p.zDashF, p.yDash - 0.10, 0}}, 6); const int n = p.n(12, 5), k = p.n(16, 5);
        sheet(m, n + 1, k + 1, [&](int i, int j) { P2 q = c.at(c.L() * i / n); double w = std::min(xt, p.side(q.x, q.y) + 0.02); return V{w * (2.0 * j / k - 1), q.y, q.x}; }, [&](int, int) { return T.carpet; });
        m.towards(f0, {0, 0.4, -1});
    }
    // where the toe board has to keep clear of the wheel and the floor is wider, a kick panel closes the corner beside it
    if (const double zk1 = std::min(p.zToe + 0.012, p.d.zF - p.d.Raf - 0.02); zk1 > p.zToe - 0.10 && xt < p.side(zk1, p.yFloor + 0.05) + 0.02) {
        const int n = p.n(8, 3);
        for (int s : {1, -1}) {
            const size_t f0 = m.F.size();
            sheet(m, n + 1, 3, [&](int i, int j) { const double y = mix(p.yFloor - 0.028, p.yDashB + 0.10, double(i) / n), x1 = std::max(xt, p.side(zk1, y) + 0.02); return V{s * mix(xt - 0.03, x1, 0.5 * j), y, zk1}; }, [&](int, int) { return T.carpet; });
            m.towards(f0, {0, 0, -1});
        }
    }
    // ---- mats with a raised, stitched edge
    auto mat = [&](double x0, double x1, double z0, double z1, bool toe) {
        const double r = 0.05; auto o = rrect(x1 - x0, z1 - z0, r, p.n(5, 2));
        Chart c = [=](double a, double b, double h) { double z = 0.5 * (z0 + z1) + b, y = p.yFloor + 0.004 + h, over = toe ? z - (p.zToe - 0.055) : -1; if (over > 0) { y += 0.62 * over; z -= 0.22 * over; } return V{0.5 * (x0 + x1) - a, y, z}; };
        plate(m, c, o, -0.003, 0.008, 0.004, p.n(2, 1), T.rubber, T.rubber, 0, 0);
        plate(m, c, inset(o, 0.011), 0.004, 0.0092, 0.002, 1, T.mat, T.mat, 0, p.n(3, 1));
        if (p.fine) { std::vector<V> q; for (auto& k : inset(o, 0.0125)) q.push_back(c(k.x, k.y, 0.0100)); stitches(m, q, {0, 1, 0}, 0.011, 0.0011, T.thread, true); }
    };
    if (f < 3) {
        double x0 = 0.150, x1 = std::min(p.xFloor - 0.055, xt - 0.02), z0 = p.zHpF + 0.44, z1 = p.zToe + 0.03;
        if (z1 - z0 > 0.18) { mat(x0, x1, z0, z1, true); mat(-x1, -x0, z0, z1, true); }
        if (p.rear) { double a = p.zHpR + 0.42, b = p.zHpF - 0.14; if (b - a > 0.10) { mat(x0, x1, a, b, false); mat(-x1, -x0, a, b, false); } }
    }
}

// Sills with a scuff plate, along every door.
static void sills(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; if (p.f > 3) return;
    for (int k = 0; k < 2; ++k) {
        const auto& R = p.door[k]; if (!R.ok) continue;
        double z0 = R.z0 + 0.03, z1 = R.z1 - 0.03; auto tb = p.tub(1); if (k == 1 || !p.four) z0 = std::max(z0, tb.zh + tb.R + 0.02);
        auto tf = p.tub(0); if (tf.zh - tf.R < z1) z1 = tf.zh - tf.R - 0.02;
        if (z1 - z0 < 0.25) continue;
        const double lowest = *std::min_element(R.yb.begin(), R.yb.end()); double y = std::max(p.yFloor + 0.012, lowest + 0.018);
        const bool step = y > lowest + 0.035; if (step) y = lowest + 0.018;   // the floor lies above the door's edge: a step leads up to it
        const int n = p.n(10, 3); size_t f0 = m.F.size();
        auto X = [&](double z) { return p.b.X(z, y) - 0.0165; };
        const P2 pr[5] = {{-0.115, -0.02}, {-0.108, -0.004}, {-0.096, 0.0}, {-0.002, 0.0}, {0.0, -0.03}};
        sheet(m, n + 1, 5, [&](int i, int j) { double z = mix(z0, z1, double(i) / n); if (step && j < 2) return V{p.xFloor + (j ? 0.004 : -0.012), j ? y + 0.004 : p.yFloor + 0.002, z}; return V{X(z) + pr[j].x, step ? y + pr[j].y : std::max(y + pr[j].y, p.yFloor - 0.01), z}; }, [&](int, int) { return T.plastic; });
        m.towards(f0, {0, 1, 0});
        if (p.f < 2) { double zc = 0.5 * (z0 + z1), L = std::min(0.62, z1 - z0 - 0.10); Chart c = [=](double a, double b, double h) { return V{X(zc + a) - 0.050 + b, y + h, zc + a}; };
            plate(m, c, rrect(L, 0.055, 0.006, 2), 0, 0.0022, 0.0008, 1, T.metal, T.metal, 0, 1); }
    }
    // left side made; the caller mirrors
}

// ------------------------------------------------------------------ trims that follow the skin
// Every bit of the shell seen from inside (pillars, roof rails, quarters) gets a panel set off from the sheet: thin at
// glass and door edges, 2 cm thick inside, so edges read as rounded and no bare metal shows.
static void lining(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; const HalfMesh& h = p.hm; const Design& D = p.d;
    const size_t nv = h.P.size(), nt = h.T.size();
    // A pickup's box has its own painted lining. Extending cabin trim into
    // the load bed would fold it through the floor over the rear wheels.
    double zr = D.open_bed ? D.z_split : D.is_hatch ? D.z_tail + (p.van ? 0.16 : 0.24) : std::min(p.zFloorR, D.z_blb - 0.22);
    if (D.style == "supercar" || D.style == "rear_engine")      // the engine bay is not lined
        for (size_t t = 0; t < nt; ++t) if (h.L[t] == LB_TRUNK) for (int q : h.T[t]) zr = std::max(zr, h.P[size_t(q)].z + 0.010);
    std::vector<char> use(nt, 0); std::vector<unsigned char> edge(nv, 0);   // 1 glass, 2 shut line
    for (size_t t = 0; t < nt; ++t) {
        const auto& q = h.T[t]; int l = h.L[t];
        if (l == LB_BODY) {
            V c = (h.P[size_t(q[0])] + h.P[size_t(q[1])] + h.P[size_t(q[2])]) * (1.0 / 3);
            if (c.z < zr || c.z > p.zCowl + 0.06 || c.y < (p.van ? D.y_sill + 0.02 : p.yFloor - 0.06)) continue;
            if (c.z < p.zFloorR - 0.04 && c.z < D.z_tail + 0.32 && c.y < p.yFloor + 0.16) continue;      // low by the tail it would only meet the rear bumper's pockets
            bool up = c.y > p.b.y_e(c.z) - 0.01;
            if (c.z > p.zCowl + (up ? 0.02 : 0.10) && (!up || c.y < D.y_cowl + 0.03)) continue;
            if (up && c.x < 0.42 && c.z < D.z_hdr - 0.05 && c.z > D.z_rhdr + 0.05) continue;                 // behind the headliner
            if (c.y < D.y_cowl + 0.02 && c.x < 0.45 && c.z > p.zCowl - 0.12) continue;                       // scuttle
            use[t] = 1;
        } else { unsigned char k = l == LB_GAP || l == LB_DOOR_F || l == LB_DOOR_R || l == LB_TRUNK || l == LB_HOOD ? 2 : labelIsGlassOrFrit(l) ? 1 : 0; if (k) for (int c : q) edge[size_t(c)] |= k; }
    }
    // distance to the nearest edge over the mesh, up to 4 cm
    std::vector<double> d(nv, 1);
    for (size_t i = 0; i < nv; ++i) if (edge[i]) d[i] = 0;
    for (int it = 0; it < 5; ++it) for (size_t t = 0; t < nt; ++t) if (use[t]) for (int k = 0; k < 3; ++k) {
        size_t a = size_t(h.T[t][size_t(k)]), b = size_t(h.T[t][size_t((k + 1) % 3)]); double l = len(h.P[a] - h.P[b]);
        d[a] = std::min(d[a], d[b] + l); d[b] = std::min(d[b], d[a] + l);
    }
    // away from the rims the panel needs far fewer points than the bodywork: they merge within cells of a grid
    using Tri = std::array<int, 3>; std::vector<Tri> tr; std::vector<int> rim(nv, 0);
    for (size_t t = 0; t < nt; ++t) if (use[t]) { tr.push_back(h.T[t]); for (int k = 0; k < 3; ++k) { int a = h.T[t][size_t(k)], c = h.T[t][size_t((k + 1) % 3)]; rim[size_t(a)] += c + 1; rim[size_t(c)] -= a + 1; } }
    {
        const double g = 0.030 * p.f, gr = p.f < 1.5 ? 0 : 0.012 * p.f; std::map<std::array<int, 3>, int> cell; std::vector<int> to(nv, -1);
        for (auto& q : tr) for (int v : q) {
            size_t i = size_t(v); if (to[i] < 0) {
                to[i] = v; bool r = rim[i] != 0 || edge[i] || h.P[i].x < 1e-6 || std::fabs(h.P[i].y - p.b.y_e(h.P[i].z)) < 0.016; double c = r ? gr : std::min(g, 0.010 * p.f + 0.5 * d[i]);
                if (c > 0) { c = c > 0.8 * g ? g : c > 0.4 * g ? 0.5 * g : r ? gr : 0.25 * g; V q2 = h.P[i] * (1 / c); to[i] = cell.insert({{int(std::floor(q2.x)) * 8 + (r ? 4 : 0) + (c == g ? 0 : c > 0.4 * g ? 1 : 2), int(std::floor(q2.y)), int(std::floor(q2.z))}, v}).first->second; }
            }
        }
        // a cell that folds a triangle over is taken apart again: its points stay where the bodywork has them
        std::vector<char> open(nv, 0);
        for (int round = 0; round < 8; ++round) {
            bool any = false;
            for (auto& q : tr) {
                size_t a = size_t(to[size_t(q[0])]), b = size_t(to[size_t(q[1])]), c = size_t(to[size_t(q[2])]); if (a == b || b == c || a == c) continue;
                V n = cross(h.P[b] - h.P[a], h.P[c] - h.P[a]), w = cross(h.P[size_t(q[1])] - h.P[size_t(q[0])], h.P[size_t(q[2])] - h.P[size_t(q[0])]);
                if (dot(n, w) > 0.25 * len(n) * len(w) && dot(n, h.N[a] + h.N[b] + h.N[c]) > 0.3 * len(n)) continue;
                for (size_t k : {a, b, c}) if (!open[k]) open[k] = 1, any = true;
            }
            if (!any) break;
            for (size_t i = 0; i < nv; ++i) if (to[i] >= 0 && open[size_t(to[i])]) to[i] = int(i);
        }
        for (auto& q : tr) for (int& v : q) v = to[size_t(v)];
        tr.erase(std::remove_if(tr.begin(), tr.end(), [](const Tri& q) { return q[0] == q[1] || q[1] == q[2] || q[0] == q[2]; }), tr.end());
        std::fill(rim.begin(), rim.end(), 0);
        for (auto& q : tr) for (int k = 0; k < 3; ++k) { int a = q[size_t(k)], c = q[size_t((k + 1) % 3)]; rim[size_t(a)] += c + 1; rim[size_t(c)] -= a + 1; }
    }
    // set off, then relaxed like a stretched skin that may not come closer to the sheet: it spans the tight bends (shoulder, rails) instead of folding there
    std::vector<int> id(nv, -1); std::vector<size_t> vs; std::vector<V>& Q = m.P; std::vector<V> sum; std::vector<int> cnt;
    for (auto& tq : tr) for (int q : tq) { size_t i = size_t(q); if (id[i] < 0) { id[i] = int(vs.size()); vs.push_back(i); double lo = (edge[i] & 1) ? 0.0115 : 0.0150, e = clamp01(d[i] / 0.030); Q.push_back(h.P[i] - h.N[i] * mix(lo, 0.0230, std::sqrt(e * (2 - e)))); } }
    const std::vector<V> Q0 = Q;
    for (int it = 0; it < 12; ++it) {
        sum.assign(vs.size(), V{0, 0, 0}); cnt.assign(vs.size(), 0);
        for (auto& tq : tr) for (int k = 0; k < 3; ++k) { size_t a = size_t(id[size_t(tq[size_t(k)])]), c = size_t(id[size_t(tq[size_t((k + 1) % 3)])]); sum[a] = sum[a] + Q[c]; sum[c] = sum[c] + Q[a]; cnt[a]++; cnt[c]++; }
        for (size_t i = 0; i < vs.size(); ++i) if (!rim[vs[i]] && !edge[vs[i]]) { V a = Q[i] * 0.4 + sum[i] * (0.6 / cnt[i]), n = h.N[vs[i]] * -1.0; double dn = dot(a - h.P[vs[i]], n); Q[i] = a + n * (std::clamp(dn, 0.0140, 0.0320) - dn); }
    }
    // where the skin still folds: first back to the plain set-off, then closer and closer to the sheet, which does not fold
    for (int it = 0; it < 8; ++it) {
        std::vector<char> bad(vs.size(), 0); bool any = false;
        for (auto& tq : tr) {
            size_t v[3]; for (int k = 0; k < 3; ++k) v[k] = size_t(id[size_t(tq[size_t(k)])]);
            V n = cross(Q[v[1]] - Q[v[0]], Q[v[2]] - Q[v[0]]), w = cross(h.P[size_t(tq[1])] - h.P[size_t(tq[0])], h.P[size_t(tq[2])] - h.P[size_t(tq[0])]);
            if (dot(n, w) <= 0.1 * len(n) * len(w)) for (size_t k : v) bad[k] = 1, any = true;
        }
        if (!any) break;
        if (it == 0) { for (size_t i = 0; i < vs.size(); ++i) if (bad[i]) Q[i] = Q0[i]; continue; }
        // the directions in which the points were set off are evened out among neighbours: a fan that crossed itself opens. Only then
        // closer to the sheet, and never so close that the sheet's own turned edges come through the panel
        sum.assign(vs.size(), V{0, 0, 0});
        for (auto& tq : tr) for (int k = 0; k < 3; ++k) { const size_t a = size_t(id[size_t(tq[size_t(k)])]), c = size_t(id[size_t(tq[size_t((k + 1) % 3)])]); sum[a] = sum[a] + (Q[c] - h.P[vs[c]]); sum[c] = sum[c] + (Q[a] - h.P[vs[a]]); }
        for (size_t i = 0; i < vs.size(); ++i) if (bad[i]) {
            const V own = Q[i] - h.P[vs[i]]; const double l = len(own); const V dir = unit(own * (1 / std::max(1e-6, l)) + unit(sum[i]));
            Q[i] = h.P[vs[i]] + dir * std::max(0.0085, l * 0.94);
        }
    }
    for (size_t i = 0; i < vs.size(); ++i) if (h.P[vs[i]].x < 1e-6) Q[i].x = 0;
    // One material meets the next along a clean line: the triangles are cut there. Handed out whole they left teeth.
    std::vector<V> at, way; for (size_t i : vs) at.push_back(h.P[i]), way.push_back(h.N[i] * -1.0);      // the point on the sheet
    for (auto& tq : tr) for (int& q : tq) q = id[size_t(q)];
    auto cut = [&](auto value, auto wanted) {
        std::vector<double> f(at.size()); for (size_t i = 0; i < f.size(); ++i) { f[i] = value(i); if (std::fabs(f[i]) < 0.0012) f[i] = 0; }
        std::map<std::pair<int, int>, int> mid; std::vector<Tri> out; out.reserve(tr.size() + 64);
        auto cross0 = [&](int a, int b) {
            if (a > b) std::swap(a, b);
            auto [it, isNew] = mid.insert({{a, b}, int(at.size())});
            if (isNew) {
                const double t = f[size_t(a)] / (f[size_t(a)] - f[size_t(b)]);
                V q = Q[size_t(a)] + (Q[size_t(b)] - Q[size_t(a)]) * t, s = at[size_t(a)] + (at[size_t(b)] - at[size_t(a)]) * t;
                const V w = unit(way[size_t(a)] + (way[size_t(b)] - way[size_t(a)]) * t); Q.push_back(q); at.push_back(s); way.push_back(w);
            }
            return it->second;
        };
        for (auto& tq : tr) {
            double s[3]; for (int k = 0; k < 3; ++k) s[k] = f[size_t(tq[size_t(k)])];
            if (std::min({s[0], s[1], s[2]}) >= 0 || std::max({s[0], s[1], s[2]}) <= 0 || !wanted(tq)) { out.push_back(tq); continue; }
            int k = 0; while (k < 3 && !(s[k] * s[(k + 1) % 3] <= 0 && s[k] * s[(k + 2) % 3] < 0)) ++k;      // the corner alone on its side
            if (k == 3) { k = 0; while (k < 3 && !(s[(k + 1) % 3] * s[(k + 2) % 3] < 0 && s[k] == 0)) ++k; if (k == 3) { out.push_back(tq); continue; }
                const int a = tq[size_t(k)], b = tq[size_t((k + 1) % 3)], c = tq[size_t((k + 2) % 3)], n = cross0(b, c); out.push_back({a, b, n}); out.push_back({a, n, c}); continue; }
            const int a = tq[size_t(k)], b = tq[size_t((k + 1) % 3)], c = tq[size_t((k + 2) % 3)];
            if (s[(k + 1) % 3] == 0) { const int n = cross0(a, c); out.push_back({a, b, n}); out.push_back({n, b, c}); continue; }
            const int n1 = cross0(a, b), n2 = cross0(a, c);
            out.push_back({a, n1, n2}); out.push_back({n1, b, c}); out.push_back({n1, c, n2});
        }
        tr.swap(out);
    };
    auto mean = [&](const Tri& q) { return (Q[size_t(q[0])] + Q[size_t(q[1])] + Q[size_t(q[2])]) * (1.0 / 3); };      // by the panel's own height: that is the line one sees
    if (p.f < 3) {
        auto all = [](const Tri&) { return true; };
        cut([&](size_t i) { return Q[i].y - p.b.y_e(Q[i].z) + 0.012; }, all);
        cut([&](size_t i) { return Q[i].y - p.yFloor - 0.16; }, all);
        cut([&](size_t i) { return Q[i].z - p.zCowl + 0.20; }, [&](const Tri& q) { return mean(q).y < D.y_cowl + 0.10; });
        cut([&](size_t i) { return Q[i].y - D.y_cowl - 0.05; }, [&](const Tri& q) { return mean(q).z > p.zCowl - 0.21; });
        if (!D.is_hatch) {
            cut([&](size_t i) { return Q[i].z - D.z_blb - 0.08; }, [&](const Tri& q) { return mean(q).y < D.y_belt_r + 0.11; });
            cut([&](size_t i) { return Q[i].y - D.y_belt_r - 0.06; }, [&](const Tri& q) { return mean(q).z < D.z_blb + 0.09; });
        }
    }
    const double zKick = 0.5 * (p.door[0].z0 + p.door[0].z1);      // ahead of the front door: the sides of the footwell are carpeted like the board they meet
    for (auto& tq : tr) {
        const V c = mean(tq); const double ye = p.b.y_e(c.z);
        const bool foot = (c.z > p.zCowl - 0.20 && c.y < D.y_cowl + 0.05) || (!D.is_hatch && c.z < D.z_blb + 0.08 && c.y < D.y_belt_r + 0.06);   // dark around the feet of the screens
        const int mt = c.y > ye - 0.012 ? (foot ? T.plastic : T.head) : c.y > p.yFloor + 0.16 && c.z < zKick ? T.leather2 : T.carpet;
        m.tri(tq[0], tq[2], tq[1], mt);
    }
    if (p.f < 3) {   // the panel's rim turns back to the sheet in black rubber: between the two one saw a line of body paint
        std::map<std::pair<int, int>, int> side; for (auto& tq : tr) for (int k = 0; k < 3; ++k) { const int a = tq[size_t(k)], b = tq[size_t((k + 1) % 3)]; side[{std::min(a, b), std::max(a, b)}] += a < b ? 1 : 2; }
        // its foot lies a little under the panel, clear of the wall of the seam
        std::map<int, V> in; for (auto& tq : tr) for (int k = 0; k < 3; ++k) { const int a = tq[size_t(k)]; V& t = in[a]; t = t + (at[size_t(tq[size_t((k + 1) % 3)])] - at[size_t(a)]) + (at[size_t(tq[size_t((k + 2) % 3)])] - at[size_t(a)]); }
        std::map<int, int> back; Msh r;
        auto foot = [&](int i) { auto [it, isNew] = back.insert({i, 0}); if (isNew) { it->second = r.v(Q[size_t(i)]); const V t = in[i]; const double l = len(t); r.v(at[size_t(i)] + (Q[size_t(i)] - at[size_t(i)]) * 0.04 + t * (l > 1e-9 ? 0.0025 / l : 0)); } return it->second; };
        std::vector<std::array<int, 2>> rims; for (auto& [e, n] : side) if (n == 1) rims.push_back({e.first, e.second}); else if (n == 2) rims.push_back({e.second, e.first});
        for (auto& e : rims) { const int a = e[0], b = e[1]; if (at[size_t(a)].x < 1e-6 && at[size_t(b)].x < 1e-6) continue; const int i = foot(a), k = foot(b); r.tri(i, k, k + 1, T.rubber); r.tri(i, k + 1, i + 1, T.rubber); }
        std::map<std::array<double, 3>, V> facing; for (size_t i = 0; i < way.size(); ++i) facing[{Q[i].x, Q[i].y, Q[i].z}] = way[i];
        m.shade(100);
        // a wrinkle no wider than a fingernail may stay at a corner, but it has to be lit like the cloth round it: a facet that faced the sky shone white
        for (size_t i = 0; i < m.P.size(); ++i) { const auto it = facing.find({m.P[i].x, m.P[i].y, m.P[i].z}); if (it != facing.end() && dot(m.N[i], it->second) < 0.5) m.N[i] = it->second; }
        r.shade(60); m.add(r); return;
    }
    m.shade(70);   // smooth all over; only an edge that turns right back keeps its two sides apart
}

// Cloth under the roof, falling to the side trims at its edges.
static void headliner(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; const Design& D = p.d; const Body& b = p.b;
    double z0 = D.z_rhdr - 0.02, z1 = D.z_hdr + 0.02; const int nz = p.n(40, 10), nx = p.n(16, 4);
    std::vector<double> zst(size_t(2 * nx + 1), z0);
    std::vector<double> wz = np_linspace(z0, z1, 13), wx; for (double z : wz) { auto s = b.section(z); wx.push_back(np_interp(s->uR, s->u, s->x) - 0.03); }
    auto width = [&](double z) { return np_interp(z, wz, wx); };
    {   // a header that bows forwards at its ends: the cloth ends where the roof does
        double xr = width(z0);
        for (int j = -nx; j <= nx; ++j) { double x = std::fabs(xr * j / nx), &z = zst[size_t(j + nx)]; while (z < z0 + 0.45 && p.top(x, z) < p.top(x, z + 0.12) - (D.soft && D.is_hatch ? 0.020 : 0.055)) z += 0.005; }
    }
    size_t f0 = m.F.size();
    std::vector<double> xr(size_t(nz + 1)); for (int i = 0; i <= nz; ++i) xr[size_t(i)] = width(z0 + (z1 - z0) * i / nz);
    sheet(m, nz + 1, 2 * nx + 1, [&](int i, int j) {
        double z = z0 + (z1 - z0) * i / nz, t = std::sin(0.5 * PI * double(j - nx) / nx), x = xr[size_t(i)] * t, zj = std::max(z, zst[size_t(j)] + 1e-4 * i);
        double e = std::min({(1 - std::fabs(t)) * xr[size_t(i)], z1 - zj + 0.004, zj - z0 + 0.004});   // distance to the rim
        return V{x, p.top(x, zj) - mix(0.0255, 0.040, ramp(0, 0.10, e)), zj}; }, [&](int, int) { return T.head; });
    m.towards(f0, {0, -1, 0});
}

static void roofFittings(const CabinPlan& p, Msh& m) {   // console, visors, mirror (both sides), grab handles
    const auto& T = p.m; const Design& D = p.d; const double f = p.f; if (f > 3) return; const int cn = p.n(5, 1);
    // chart under the cloth: a to the right, b forwards, c downwards
    auto under = [&](double x0, double z0) { return Chart([&p, x0, z0](double a, double b, double c) { double x = x0 + a, z = z0 + b; double y = p.top(x, z); return V{x, y - 0.0405 - c, z}; }); };
    const double zh = D.z_hdr;
    {   // roof console with two lamps
        Chart c = under(0, zh - 0.115);
        plate(m, c, rrect(0.190, 0.165, 0.030, cn), -0.006, 0.020, 0.009, p.n(3, 1), T.plastic, T.plastic, 0.002, p.n(2, 1));
        for (int s : {1, -1}) { plate(m, shifted(c, s * 0.052, 0.018, 0.0205), rrect(0.060, 0.050, 0.012, cn), 0, 0.0040, 0.0016, p.n(2, 1), T.metal, T.lens); button(p, m, shifted(c, s * 0.052, -0.030, 0.0215), 0.030, 0.014, T.gloss); }
        button(p, m, shifted(c, 0, -0.030, 0.0215), 0.040, 0.016, T.gloss, T.white, 5);
        lathe(m, shifted(c, 0, 0.020, 0.0215), {{0.011, 0}, {0.011, 0.0025}, {0.009, 0.0035}, {0, 0.003}}, p.n(16, 6), {T.gloss});
    }
    for (int s : {1, -1}) {   // visors: padded flaps on a rod, folded up against the cloth; where the roof falls away to its side they stay on its flat part
        const double hv = p.top(p.xDrv, zh) - (p.yCush + kEyeOverCushion) < 0.23 ? 0.098 : 0.150, zv = zh - 0.037 - 0.5 * hv, xi = 0.105, drop = 0.014;
        double xo = xi + 0.36; auto low = [&](double x) { return std::min(p.top(x, zv - 0.5 * hv), p.top(x, zv + 0.5 * hv)); };
        while (xo > xi + 0.20 && low(xi) - low(xo) > drop + 0.10 * (xo - xi)) xo -= 0.01;
        const double wv = xo - xi;
        // the plane through three points under the cloth, lowered until no point of the flap touches it
        const V A{xi, p.top(xi, zv), zv}, B{xo, p.top(xo, zv), zv}; const double gz = (p.top(xi, zv + 0.5 * hv) - p.top(xi, zv - 0.5 * hv)) / hv, gx = (B.y - A.y) / (xo - xi);
        double y0 = 1e9; for (int i = 0; i <= 6; ++i) for (int k = 0; k <= 4; ++k) { const double x = xi + (xo - xi) * i / 6, z = zv + hv * (k / 4.0 - 0.5); y0 = std::min(y0, p.top(x, z) - gx * (x - 0.5 * (xi + xo)) - gz * (z - zv)); }
        const V o{s * 0.5 * (xi + xo), y0 - 0.0405, zv}, ax = unit(V{1, s * gx, 0}), az = unit(V{0, gz, 1}); const V dn = unit(cross(ax, az)) * (cross(ax, az).y > 0 ? -1.0 : 1.0);
        Chart c([=](double a, double b, double h) { return o + ax * a + az * b + dn * h; });
        plate(m, c, rrect(wv, hv, 0.028, cn), 0.0030, 0.0210, 0.008, p.n(3, 1), T.head, T.head, 0.0010, p.n(2, 1), true);
        if (p.fine) { auto o = rrect(wv - 0.020, hv - 0.020, 0.020, 5); line(m, c, o, 0.0016, 0.0222, T.plastic, true); }
        std::vector<V> r; for (double a : {-0.5, 0.0, 0.5}) r.push_back(c(a * (wv + 0.024), 0.5 * hv - 0.012, 0.011)); tube(m, r, 0.0048, p.n(8, 4), T.plastic);
        for (double e : {-1.0, 1.0}) plate(m, shifted(c, e * (0.5 * wv + 0.017), 0.5 * hv - 0.012), rrect(0.020, 0.030, 0.007, cn), -0.002, 0.0175, 0.004, 1, T.plastic, T.plastic);
    }
    {   // inner mirror on the windscreen
        double z = zh + 0.095, yb = p.top(0, z) - 0.012; V o{0, yb - 0.085, z - 0.055};
        tube(m, spline({{0, yb, z}, {0, yb - 0.035, z - 0.012}, o + V{0, 0.0, 0.012}}, p.n(4, 1)), 0.0085, p.n(10, 4), T.plastic, false, 1);
        plate(m, plane({0, yb + 0.001, z}, {-1, 0, 0}, {0, 0.55, 0.83}), rrect(0.050, 0.060, 0.014, cn), -0.004, 0.012, 0.005, 1, T.plastic, T.plastic, 0, 0, true);
        // turned so that the driver sees the road behind in it: its face looks half way between the eyes and straight back
        const V eye{p.xDrv, p.yCush + kEyeOverCushion, p.zHpF - 0.02}, nm = unit(unit(eye - o) + unit(V{0, 0.022, -1})), sx = unit(cross(V{0, 1, 0}, nm));
        Chart c = plane(o, sx, unit(cross(nm, sx)));
        auto ol = rpoly({{0.112, -0.026, 0.026}, {0.118, 0.022, 0.022}, {0.0, 0.034, 0.25}, {-0.118, 0.022, 0.022}, {-0.112, -0.026, 0.026}, {0.0, -0.031, 0.25}}, p.n(6, 2));
        plate(m, c, ol, -0.012, 0.0100, 0.006, p.n(3, 1), T.plastic, T.gloss, 0, 0);
        pillow(m, plane(c(0, 0, -0.012), c(-1, 0, 0) - c(0, 0, 0), c(0, 1, 0) - c(0, 0, 0)), 0.112, 0.027, 0.017, 0.35, 0.6, p.n(20, 8), p.n(8, 4), T.plastic, 0);   // half sizes: twice as large it swallowed the mirror
        plate(m, c, inset(ol, 0.0065), 0.009, 0.0112, 0.0004, 1, T.mirror, T.mirror);
    }
    // ---- grab handles over the doors
    std::vector<P2> hs; hs.push_back({-1, p.zHpF + 0.18}); if (p.rear && p.four) { hs.push_back({1, p.zHpR + 0.16}); hs.push_back({-1, p.zHpR + 0.16}); }
    for (auto& q : hs) {
        double z = q.y; if (z > zh - 0.16 || z < D.z_rhdr + 0.16) continue;
        auto s = p.b.section(z); double xr = np_interp(s->uR, s->u, s->x) - 0.055;
        auto at = [&](double dz, double drop) { return V{q.x * (xr - 0.55 * drop), p.top(xr, z + dz) - 0.036 - drop, z + dz}; };
        std::vector<V> pt = spline({at(-0.110, 0.000), at(-0.104, 0.024), at(-0.080, 0.038), at(0, 0.042), at(0.080, 0.038), at(0.104, 0.024), at(0.110, 0.000)}, p.n(3, 1));
        sweep(m, pt, {0, 1, 0}, rrect(0.012, 0.020, 0.0055, p.n(3, 1)), [](int) { return 1.0; }, T.head);
        for (double e : {-0.110, 0.110}) { V o = at(e, -0.004); plate(m, plane(o, {0, 0, q.x}, unit({q.x * -0.75, 0.66, 0})), rrect(0.034, 0.024, 0.008, cn), -0.006, 0.010, 0.004, 1, T.head, T.head); }
    }
}

// Post between the doors with the belt: a real one where the glass runs through, the quarter trim otherwise.
static void pillarAndBelt(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; const double f = p.f;
    double zp = p.four ? p.zB : p.door[0].z0 - 0.075;
    const Design& D = p.d;
    const double y0 = p.yFloor + 0.01, yTop = [&] { auto s = p.b.section(zp); double x = np_interp(s->uR, s->u, s->x) - 0.035; return p.top(x, zp) - 0.030; }();
    if (p.four) {
        const int n = p.n(26, 8);
        std::vector<P2> pr = {{0.5, 0.0}, {0.5, 0.35}, {0.40, 0.80}, {0.22, 1.0}, {-0.22, 1.0}, {-0.40, 0.80}, {-0.5, 0.35}, {-0.5, 0.0}};
        size_t f0 = m.F.size();
        std::vector<double> ys; for (int i = 0; i <= n; ++i) ys.push_back(mix(y0, yTop, double(i) / n));
        sheet(m, n + 1, int(pr.size()), [&](int i, int j) {
            double y = ys[size_t(i)], ye = p.b.y_e(zp), up = ramp(ye - 0.10, ye + 0.04, y), w = mix(0.090, 0.074, up), dep = mix(0.055, 0.026, up);
            const double z = D.postZ(zp, y);
            double x = p.skin(z, y) - mix(0.020, 0.014, up);
            if (y > ye - 0.16) x = std::min(x, mix(x, p.doorAt(p.door[0], p.door[0].xg, zp) - 0.004, ramp(ye - 0.16, ye - 0.02, y) * (1 - ramp(ye, ye + 0.05, y))));
            double hd = y > yTop - 0.10 ? 0.02 * ramp(yTop - 0.10, yTop, y) : 0;
            return V{x - dep * pr[size_t(j)].y - 0.4 * hd, y, z + (w + 2 * hd) * pr[size_t(j)].x}; },
            [&](int i, int) { return ys[size_t(i)] > p.b.y_e(zp) - 0.02 ? T.head : T.plastic; });
        m.towards(f0, {-1, 0, 0});
        // the outer face between the two doors, seen when they are open: a steel post with a flange on either side, and the latch strikers
        auto post = [&](double u, double y, double out) {
            const double ye = p.b.y_e(zp), up = ramp(ye - 0.10, ye + 0.04, y), w = mix(0.090, 0.074, up), hd = y > yTop - 0.10 ? 0.02 * ramp(yTop - 0.10, yTop, y) : 0;
            const double z = D.postZ(zp, y);
            double x = p.skin(z, y) - mix(0.020, 0.014, up);
            if (y > ye - 0.16) x = std::min(x, mix(x, p.doorAt(p.door[0], p.door[0].xg, zp) - 0.004, ramp(ye - 0.16, ye - 0.02, y) * (1 - ramp(ye, ye + 0.05, y))));
            return V{x - 0.4 * hd + out, y, z + (w + 2 * hd) * u};
        };
        static const double pu[][2] = {{-0.5, 0}, {-0.40, 0.0005}, {-0.34, 0.0050}, {0.34, 0.0050}, {0.40, 0.0005}, {0.5, 0}};
        f0 = m.F.size(); sheet(m, n + 1, 6, [&](int i, int j) { return post(pu[j][0], ys[size_t(i)], pu[j][1]); }, [&](int, int j) { return j == 0 || j == 4 ? T.rubber : T.plastic; }); m.towards(f0, {1, 0, 0});
        if (f < 3) {
            const double y = p.b.y_e(zp) - 0.24; Chart s = plane(post(0.36, y, 0.0030), {0, 0, -1}, {0, 1, 0});      // ahead of the seam, where the front door latches
            plate(m, s, rrect(0.024, 0.062, 0.005, p.n(4, 1)), -0.002, 0.0030, 0.0010, 1, T.metal, T.metal);
            tube(m, spline({s(0.004, 0.018, 0.002), s(0.003, 0.017, 0.0055), s(-0.003, 0.0, 0.0060), s(0.003, -0.017, 0.0055), s(0.004, -0.018, 0.002)}, p.n(3, 1)), 0.0034, p.n(8, 4), T.chrome);
            for (int e : {1, -1}) lathe(m, shifted(s, 0, e * 0.024), {{0.0050, 0.002}, {0.0050, 0.0048}, {0.0036, 0.0058}, {0, 0.0058}}, p.n(10, 5), {T.metal});
        }
    }
    if (!p.four && f < 3) {   // two doors: a padded moulding goes on from the door along the foot of the quarter glass, over the joint of post, wall and lining
        const double z1 = p.door[0].z0 + 0.037, z0 = std::max(z1 - 0.62, p.rear ? p.zHpR - 0.30 : p.zHpF - 0.41);
        if (z1 - z0 > 0.12) {
            const int n = p.n((z1 - z0) / 0.04, 3); std::vector<V> pt; double xLast = 1e9;
            for (int i = 0; i <= n; ++i) {
                const double z = mix(z1, z0, double(i) / n), y = p.b.y_e(z) - 0.003;
                double x = std::min({p.skin(z, y + 0.02), p.skin(z, y - 0.02), p.b.x_e(z)}) - 0.040;
                x = std::min(x, p.doorAt(p.door[0], p.door[0].xg, std::max(z, p.door[0].z0)) - 0.026); x = std::min(x, xLast + 0.004); xLast = x;
                pt.push_back({x, y, z});
            }
            sweep(m, pt, {0, 1, 0}, rrect(0.030, 0.072, 0.012, p.n(4, 1)), [](int) { return 1.0; }, T.leather2, false, 1);
        }
    }
    if (f > 3) return;
    // ---- belt: D-ring, band down to the reel, tongue plate, lower anchor
    double ya = std::min({p.yCush + 0.60, yTop - 0.10, p.b.y_e(zp) + 0.36}); if (ya < p.b.y_e(zp) + 0.05) ya = p.b.y_e(zp) + 0.05;
    double inX = p.four ? 0.050 : 0.036;
    auto P = [&](double y, double off) {
        const double z = p.four ? D.postZ(zp, y) : zp;
        double x = p.skin(z, y);
        if (y < p.b.y_e(zp) + 0.03) x = std::min(x, p.doorAt(p.door[0], p.door[0].xg, zp) + 0.012);
        return V{x - inX - off, y, z};
    };
    V a = P(ya, 0.012), k = P(p.b.y_e(zp) - 0.02, 0.018), e = P(p.yFloor + 0.20, 0.012);
    const std::vector<P2> web = {{0.0235, -0.0008}, {0.0235, 0.0008}, {-0.0235, 0.0008}, {-0.0235, -0.0008}};
    auto band = [&](std::vector<V> c, V up) { sweep(m, spline(c, p.n(6, 2)), up, web, [](int) { return 1.0; }, T.belt, false, 1); };
    band({a + V{0.002, 0.004, 0}, (a + k) * 0.5 + V{-0.003, 0, 0}, k, (k + e) * 0.5, e}, {-1, 0.05, 0});
    band({a + V{-0.004, 0.004, 0.002}, (a + k) * 0.5 + V{-0.011, 0, 0.004}, k + V{-0.008, 0, 0.006}, (k + e) * 0.5 + V{-0.010, 0, 0.006}, e + V{-0.008, -0.06, 0.004}}, {-1, 0.05, 0});
    Chart c = plane(a + V{0.010, 0.030, 0}, {0, 0, 1}, unit(V{a.x - k.x, a.y - k.y, 0}));   // looks inwards
    plate(m, c, rrect(0.050, 0.075, 0.018, p.n(5, 1)), -0.012, 0.0070, 0.005, p.n(3, 1), T.plastic, T.plastic, 0.0015, 1);
    bezel(m, shifted(c, 0, -0.030, 0.004), rrect(0.066, 0.026, 0.010, p.n(4, 1)), rrect(0.052, 0.010, 0.004, p.n(4, 1)), 0, 0.0100, 0.003, 0.003, T.metal, T.rubber);
    V t = k + V{-0.0125, 0.10, 0.004}; if (p.four) t.x = std::min(t.x, P(t.y, 0.018).x - 0.0125);
    plate(m, plane(t, {0, 0, 1}, {0, 1, 0}), rrect(0.056, 0.034, 0.008, p.n(4, 1)), -0.004, 0.0055, 0.0028, 1, T.plastic, T.plastic, 0, 0, true);
    plate(m, plane(t + V{0, -0.028, 0}, {0, 0, 1}, {0, 1, 0}), rrect(0.026, 0.034, 0.004, 1), 0, 0.0025, 0.0006, 1, T.metal, T.metal, 0, 0, true);
    plate(m, plane(e + V{0.006, -0.035, 0}, {0, 0, 1}, {0, 1, 0}), rrect(0.062, 0.110, 0.014, p.n(4, 1)), -0.02, 0.0085, 0.005, 1, T.plastic, T.plastic);
}

// Rear end: a deck that follows the skin back to the foot of the rear glass (parcel shelf, luggage cover or the ledge
// behind a two seater), with the wall below it. It closes the view into the boot, the wheel houses and the engine bay.
static void rearEnd(const CabinPlan& p, Msh& m) {
    const auto& T = p.m; const Design& D = p.d; const Body& b = p.b;
    if (p.van || (D.open_bed && p.rear)) return;
    const bool cover = D.is_hatch && p.rear; const auto tub = p.tub(1);
    double zb = p.rear ? p.zHpR - (cover ? 0.36 : 0.31) : D.open_bed ? std::max(p.zHpF - 0.43, D.z_split + 0.09) : p.zHpF - 0.43;
    double y = p.rear ? std::min(D.y_belt_r - 0.03, p.yCushR + 0.56) : std::min(p.yBelt - 0.03, p.yCush + 0.58);
    y = std::min(y, p.top(0, zb) - 0.09); if (!D.is_hatch) y = std::min(y, p.top(0, D.z_blb + 0.02) - 0.055);
    std::vector<P2> tail;   // the tail curves forwards towards its corners: (x, z) of its points around the deck
    for (double h : np_linspace(0.4, 1, 13)) for (double ph : np_linspace(0, 1, 41)) { Vec3 q = b.rear->points(ph, h); if (q.y > y - 0.07 && q.y < y + 0.05) tail.push_back({q.x, q.z}); }
    auto width = [&](double z, double h) {
        double x = std::min(b.X(z, std::min(h, b.y_e(z) - 0.03)), b.x_e(z)) - 0.030, dz = z - tub.zh;
        if (p.four && p.door[1].ok && z > p.door[1].z0 - 0.02) x = std::min(x, p.doorAt(p.door[1], p.door[1].xg, z) - 0.030);   // the rear door's card
        if (std::fabs(dz) < tub.R && h < D.rr + std::sqrt(tub.R * tub.R - dz * dz) + 0.01) x = std::min(x, tub.xl);
        if (h > y - 0.03) for (P2 q : tail) if (q.y > z - 0.045) x = std::min(x, std::max(0.0, q.x - 0.025));
        while (x > 0.2 && (p.top(x, z) < h + 0.028 || p.top(x, z - 0.035) < h + 0.020)) x -= 0.008;
        return x;
    };
    // it ends where the boot lid begins: what lies under the lid is the boot or the engine
    double zLid = -1e9; if (!D.is_hatch && !D.open_bed) for (size_t t = 0; t < p.hm.T.size(); ++t) if (p.hm.L[t] == LB_TRUNK) for (int q : p.hm.T[t]) zLid = std::max(zLid, p.hm.P[size_t(q)].z);
    double za = zb; while (za > std::max(zLid + 0.012, D.open_bed ? D.z_split + 0.05 : D.z_tail + 0.07) && za > zb - 1.6 && width(za - 0.02, y) > 0.36 && p.top(0, za - 0.02) > y + 0.030) za -= 0.02;
    if (zb - za > 0.05) {
        const int n = p.n((zb - za) / 0.03, 4), k = p.n(12, 4); size_t f0 = m.F.size();
        std::vector<P2> pr; pr.push_back({zb - 0.006, y - 0.022}); for (int i = 0; i <= 3; ++i) { double t = 0.5 * PI * i / 3; pr.push_back({zb - 0.012 + 0.012 * std::cos(t), y - 0.012 + 0.012 * std::sin(t)}); }
        for (int i = 1; i <= n; ++i) pr.push_back({mix(zb - 0.012, za, double(i) / n), y}); pr.push_back({za, y - 0.02});
        std::vector<double> w; for (auto& q : pr) w.push_back(width(q.x, y));
        for (size_t i = 1; i + 1 < w.size(); ++i) w[i] = std::min(w[i], 0.5 * (w[i - 1] + w[i + 1]) + 0.004);
        sheet(m, int(pr.size()), 2 * k + 3, [&](int i, int j) { bool e = j == 0 || j == 2 * k + 2; double t = std::clamp((j - 1.0) / k - 1, -1.0, 1.0); return V{w[size_t(i)] * t, pr[size_t(i)].y - (e ? 0.02 : 0), pr[size_t(i)].x}; }, [&](int i, int) { return i < 4 ? T.leather2 : cover ? T.plastic : T.carpet; });
        m.towards(f0, {0, 1, 0.1});
        const double zm = 0.5 * (za + zb), xs = width(zm, y); Chart c = plane({0, y, zm}, {-1, 0, 0}, {0, 0, 1});
        if (cover && p.f < 3) {   // roller housing and pull tab
            double x = std::min(xs, width(zb + 0.03, y)) - 0.02;
            sweep(m, {{-x, y - 0.012, zb + 0.024}, {x, y - 0.012, zb + 0.024}}, {0, 1, 0}, rrect(0.056, 0.050, 0.018, p.n(4, 1)), [](int) { return 1.0; }, T.plastic, false, 1);
            plate(m, shifted(c, 0, -0.5 * (zb - za) + 0.10, 0), rrect(0.16, 0.024, 0.008, 2), -0.002, 0.006, 0.002, 1, T.plastic, T.plastic);
        }
        if (!D.is_hatch && p.rear && p.f < 3) for (int s : {1, -1}) {   // loudspeakers
            double r = std::min(0.070, 0.36 * (zb - za)); Chart q = shifted(c, s * std::min(0.42, xs - 0.13), 0.02, 0);
            if (r > 0.03) lathe(m, q, {{r, -0.002}, {r, 0.004}, {r * 0.95, 0.006}, {r * 0.90, 0.004}, {r * 0.5, 0.006}, {0, 0.0068}}, p.n(28, 8), {T.plastic, T.plastic, T.plastic, T.rubber, T.rubber});
        }
    }
    {   // wall from the floor up to the deck
        double zw = p.rear ? zb - 0.03 : zb - 0.010, y0 = std::max(p.yFloor, auxTrayY(b, zw) + 0.055) - 0.004; const int n = p.n(12, 4), k = p.n(10, 4); size_t f0 = m.F.size();
        if (y - 0.02 - y0 > 0.05) {
            sheet(m, k + 1, n + 1, [&](int i, int j) { double q = mix(y0, y - 0.016, double(i) / k), z = zw + (p.rear ? 0 : 0.035 * (1 - ramp(y0, y0 + 0.25, q))); return V{width(z, q) * (2.0 * j / n - 1), q, z}; }, [&](int, int) { return T.carpet; });
            m.towards(f0, {0, 0, 1});
        }
    }
}

// ------------------------------------------------------------------ door cards
// The card is a loft along the door: at every z a rounded polyline in (x, y) from the lower edge of the door up to the
// glass, with the armrest swelling out of it and the pocket below. Local frame: a forwards, b up, c into the cabin.
struct DoorCard {
    const CabinPlan& p; const CabinPlan::Door& D; int k; double z0, z1, ya, A0, A1, zp0, zp1;
    DoorCard(const CabinPlan& q, int door) : p(q), D(q.door[door]), k(door) {
        z0 = D.z0 + (p.four && door == 0 ? 0.050 : 0.045); z1 = D.z1 - (p.four && door == 1 ? 0.052 : 0.035);
        while (z1 - z0 > 0.3 && yt(z0) - yb(z0) < 0.20) z0 += 0.01;   // the wheel arch takes the corner of a rear door
        while (z1 - z0 > 0.3 && yt(z1) - yb(z1) < 0.20) z1 -= 0.01;
        ya = std::min(p.yCush + (p.sport ? 0.20 : 0.185) + (door ? 0.02 : 0), yt(0.5 * (z0 + z1)) - 0.165);
        A0 = z0 + 0.06; A1 = std::min(z1 - 0.10, door == 0 ? p.zDash - 0.085 : z1 - 0.12);
        zp0 = z0 + 0.12; zp1 = std::min(z1 - 0.06, door == 0 ? p.zDash - 0.02 : z1 - 0.12);
    }
    double yb(double z) const { return p.doorAt(D, D.yb, z) + 0.036; }
    double yt(double z) const { return p.doorAt(D, D.yt, z) - 0.002; }
    double xg(double z) const { return p.doorAt(D, D.xg, z) - 0.006; }
    double skin(double z, double y) const { double ye = p.b.y_e(z); return (y < ye - 0.03 ? p.b.X(z, y) : std::min(p.b.X(z, ye - 0.03), p.skin(z, y))) - 0.0120; }
    static constexpr int NV = 11;
    void at(double z, P3* v) const {
        const double b = yb(z), t = yt(z), g = xg(z), low = ramp(0.10, 0.30, t - b);
        double xm = g + 0.004, arm = ramp(A0, A0 + 0.10, z) * (1 - ramp(A1 - 0.13, A1, z)), pk = ramp(zp0, zp0 + 0.03, z) * (1 - ramp(zp1 - 0.05, zp1, z));
        double y5 = std::max(ya + 0.022 * ramp(z0, z1, z), b + 0.10), y4 = y5 - 0.044, py = std::min(b + 0.165, y4 - 0.05);
        double xa = xm - 0.058 * arm * low, xl = std::min(xm + 0.012, skin(z, b + 0.05) - 0.018), xp = xl - 0.020 * pk * low;
        double y7 = std::max(y5 + 0.03, t - 0.060);
        v[0] = {skin(z, b), b, 0}; v[1] = {xp + 0.004, b + 0.002, 0.014}; v[2] = {xp, std::max(b + 0.04, py), 0.004};
        v[3] = {xm + 0.008, std::max(b + 0.06, y4 - 0.022), 0.030}; v[4] = {xa + 0.010, y4, 0.012}; v[5] = {xa, y5, 0.013};
        v[6] = {xm + 0.010, y5 + 0.004, 0.012}; v[7] = {xm + 0.006, y7, 0.003}; v[8] = {xm - 0.012, y7 + 0.006, 0.006}; v[9] = {xm - 0.012, t - 0.004, 0.014}; v[10] = {g, t, 0};
    }
    Chart on(int s, double zc) const {   // on segment s, b from its lower corner
        return [this, s, zc](double a, double b, double c) {
            P3 v[NV]; at(zc + a, v); P2 A{v[s].x, v[s].y}, U{v[s + 1].x - A.x, v[s + 1].y - A.y}; U = U * (1 / std::max(1e-9, len(U)));
            P2 q = A + U * b + P2{-U.y, U.x} * c; return V{q.x, q.y, zc + a};
        };
    }
    double seg(int s, double z) const { P3 v[NV]; at(z, v); return std::hypot(v[s + 1].x - v[s].x, v[s + 1].y - v[s].y); }
};

static void doorCardMesh(const CabinPlan& p, int door, Msh& m) {
    if (!p.door[door].ok) return;
    const auto& T = p.m; const double f = p.f; DoorCard D(p, door);
    if (D.z1 - D.z0 < 0.3) return;
    const int fn = p.n(4, 1), cn = p.n(4, 1);
    // ---- panel
    std::vector<double> zs; const int n = p.n((D.z1 - D.z0) / 0.028, 9);
    for (double t : f < 3 ? std::vector<double>{0, 0.001, 0.005, 0.013} : std::vector<double>{0, 0.010}) { zs.push_back(D.z0 + t); zs.push_back(D.z1 - t); }
    for (int i = 1; i < n; ++i) { double z = mix(D.z0, D.z1, double(i) / n); if (z > D.z0 + 0.020 && z < D.z1 - 0.020) zs.push_back(z); }
    std::sort(zs.begin(), zs.end());
    std::vector<int> src; std::vector<P2> tmp; { P3 v[DoorCard::NV]; D.at(0.5 * (D.z0 + D.z1), v); fillet(v, DoorCard::NV, fn, false, tmp, &src); }
    // extra rows on the long faces so shading and the arch cut stay smooth
    auto section = [&](double z, std::vector<P2>& o) {
        P3 v[DoorCard::NV]; D.at(z, v); std::vector<P2> q; fillet(v, DoorCard::NV, fn, false, q); o.clear();
        for (size_t i = 0; i < q.size(); ++i) { o.push_back(q[i]); if (i + 1 < q.size() && src[i] != src[i + 1] && (src[i] == 1 || src[i] == 6)) for (double t : {0.33, 0.67}) o.push_back(mix(q[i], q[i + 1], t)); }
    };
    std::vector<int> seg;
    for (size_t i = 0; i < src.size(); ++i) {
        bool last = i + 1 == src.size() || src[i + 1] != src[i]; int k = src[i]; size_t a = i; while (a > 0 && src[a - 1] == k) --a;
        int sg = last ? k : int(i - a) * 2 < fn ? k - 1 : k; seg.push_back(sg);
        if (last && (k == 1 || k == 6)) { seg.push_back(sg); seg.push_back(sg); }
    }
    std::vector<std::vector<P2>> rows(zs.size());
    for (size_t i = 0; i < zs.size(); ++i) {
        section(zs[i], rows[i]); double e = clamp01(std::min(zs[i] - D.z0, D.z1 - zs[i]) / 0.013), q = std::sqrt(e * (2 - e));   // rounded front and rear edges
        if (q < 1) for (auto& r : rows[i]) { double s = D.skin(zs[i], r.y) - 0.0015; r.x = std::min(s, s - (s - r.x) * q); }
    }
    const int R = int(rows[0].size()); size_t f0 = m.F.size();
    const int top = p.theme == TH_UPRIGHT ? T.plastic : T.soft, low = p.theme == TH_UPRIGHT || p.theme == TH_CLASSIC ? T.plastic : T.leather2;
    sheet(m, int(zs.size()), R, [&](int i, int j) { P2 q = rows[size_t(i)][size_t(j)]; return V{q.x, q.y, zs[size_t(i)]}; }, [&](int, int j) { int s = seg[size_t(std::min(size_t(j), seg.size() - 1))]; return s <= 1 ? low : s == 2 ? T.leather2 : s <= 5 ? T.leather2 : s == 6 ? T.leather : s == 7 ? T.gloss : top; });
    m.towards(f0, {-1, 0, 0});
    if (f > 3) return;
    const double za = mix(D.A0, D.A1, 0.5);
    // ---- decor strip with a metal edge between insert and shoulder
    {
        const double a = D.z0 + 0.03, b = D.z1 - 0.03; const int k = p.n(16, 5); std::vector<V> q; Chart c = D.on(7, 0);
        for (int i = 0; i <= k; ++i) q.push_back(c(mix(a, b, double(i) / k), 0.004, 0.0004));
        sweep(m, q, {0, 1, -0.0}, {{0.0022, -0.0045}, {0.0030, 0}, {0.0022, 0.0045}, {-0.0022, 0.0045}, {-0.0030, 0}, {-0.0022, -0.0045}}, [](int) { return 1.0; }, T.metal);
    }
    if (p.fine) {   // seams: on the shoulder, round the insert, along the armrest
        std::vector<V> q, r, s; Chart c9 = D.on(8, 0), c6 = D.on(6, 0), c5 = D.on(5, 0);
        for (int i = 0; i <= 44; ++i) { double z = mix(D.z0 + 0.022, D.z1 - 0.022, i / 44.0); q.push_back(c9(z, 0.62 * D.seg(8, z), 0.0012)); r.push_back(c6(z, 0.016, 0.0012)); }
        for (int i = 0; i <= 30; ++i) { double z = mix(D.A0 + 0.10, D.A1 - 0.13, i / 30.0); s.push_back(c5(z, 0.012, 0.0012)); }
        stitches(m, q, {-1, 0, 0}, 0.0095, 0.0009, T.thread); stitches(m, r, {-1, 0, 0}, 0.0095, 0.0009, T.thread); stitches(m, s, {0, 1, 0}, 0.0095, 0.0009, T.thread);
    }
    {   // ---- release lever in its shell
        double z = door == 0 ? std::min(D.A1 - 0.015, D.z1 - 0.16) : D.z1 - 0.20, L = D.seg(6, z); Chart c = shifted(D.on(6, z), 0, std::max(0.034, 0.60 * L));
        bezel(m, c, rrect(0.128, 0.046, 0.021, p.n(6, 2)), rrect(0.118, 0.036, 0.017, p.n(6, 2)), -0.002, 0.0060, 0.0014, 0.002, T.metal, T.gloss);
        sweep(m, spline({c(0.046, 0, 0.0045), c(0.020, 0, 0.0095), c(-0.040, 0.001, 0.0125)}, p.n(5, 1)), unit(c(0, 0, 1) - c(0, 0, 0)), rrect(0.024, 0.0062, 0.0028, p.n(3, 1)), [](int i) { return i == 0 ? 0.75 : 1.0; }, T.chrome);
        if (door == 0) button(p, m, shifted(c, -0.088, 0, 0), 0.020, 0.030, T.gloss, T.white, 3);
    }
    {   // ---- grab bar bridging armrest and insert
        double z = za + (door == 0 ? 0.055 : 0.03), L = D.seg(6, z); Chart c = D.on(6, z); std::vector<V> q; double hgt = std::min(0.062, 0.62 * L);
        for (P3 k : std::vector<P3>{{-0.105, 0.000, 0.012}, {-0.098, 0.35 * hgt, 0.034}, {-0.060, 0.55 * hgt, 0.044}, {0.040, 0.80 * hgt, 0.043}, {0.082, 0.95 * hgt, 0.034}, {0.092, hgt, 0.004}}) q.push_back(c(k.x, k.y, k.r));
        sweep(m, spline(q, p.n(5, 1)), {0, 1, 0}, rrect(0.019, 0.026, 0.009, p.n(4, 1)), [](int) { return 1.0; }, p.theme == TH_MODERN ? T.metal : T.soft);
    }
    if (p.look == LK_RETRO || p.look == LK_FIELD) {   // ---- a crank winds the window
        const double z = za + 0.10, L = D.seg(6, z); Chart c = shifted(D.on(6, z), 0, 0.42 * L);
        lathe(m, c, {{0.0230, -0.001}, {0.0230, 0.0040}, {0.0170, 0.0090}, {0.0110, 0.0130}, {0, 0.0150}}, p.n(24, 7), {T.chrome, T.chrome, T.chrome, T.chrome});
        sweep(m, spline({c(0, 0, 0.012), c(-0.040, -0.012, 0.017), c(-0.082, -0.026, 0.017)}, p.n(3, 1)), {1, 0, 0}, rrect(0.0075, 0.0130, 0.003, 2), [](int) { return 1.0; }, T.chrome);
        lathe(m, shifted(c, -0.080, -0.0255, 0.018), {{0.0060, 0}, {0.0100, 0.006}, {0.0115, 0.018}, {0.0090, 0.027}, {0, 0.029}}, p.n(16, 6), {T.gloss, T.gloss, T.gloss, T.gloss});
    } else {   // ---- window switches on the front of the armrest
        double z = std::min(D.A1 - 0.150, za + 0.19), w = door == 0 ? 0.118 : 0.066, L = D.seg(5, z); Chart c = shifted(D.on(5, z), 0, 0.50 * L);
        // armrest top: b runs outwards, so turn the plate with it
        plate(m, c, rrect(w, 0.044, 0.008, cn), -0.003, 0.0028, 0.0012, 1, T.metal, T.gloss);
        const int nk = door == 0 ? 2 : 1;
        for (int i = 0; i < nk; ++i) for (int j = 0; j < (door == 0 ? 2 : 1); ++j) {
            double a = (i - 0.5 * (nk - 1)) * 0.030 - (door == 0 ? 0.016 : 0), b = door == 0 ? (j - 0.5) * 0.019 : 0;
            sweep(m, {c(a - 0.012, b, 0.0040), c(a, b, 0.0052), c(a + 0.012, b, 0.0082)}, unit(c(0, 0, 1) - c(0, 0, 0)), rrect(0.0155, 0.0060, 0.002, 1), [](int) { return 1.0; }, T.plastic, false, 1);
        }
        if (door == 0) knob(p, m, shifted(c, 0.042, 0, 0.0028), 0.0080, 0.009, false);
    }
    {   // ---- loudspeaker: ring, rings of holes
        double r = 0.074, z = door == 0 ? std::min(D.z1 - 0.115, p.zDash - 0.015 + 0.10) : D.z1 - 0.13, yb = D.yb(z);
        double room = D.ya - 0.05 - yb; r = std::min(r, 0.45 * room);
        if (r > 0.035) {
            Chart c = shifted(D.on(1, z), 0, std::max(r + 0.018, 0.5 * D.seg(1, z)), 0.0);
            const int nn = p.n(36, 10);
            lathe(m, c, {{r * 1.07, -0.012}, {r * 1.07, 0.0040}, {r * 1.03, 0.0065}, {r * 0.985, 0.0060}, {r * 0.96, 0.0036}, {r * 0.6, 0.0052}, {0, 0.0062}}, nn, {T.plastic, T.metal, T.metal, T.metal, T.plastic, T.plastic}, false);
            if (f < 2) for (int k = 1; k <= 6; ++k) { double q = r * 0.148 * k, h = mix(0.0062, 0.0036, clamp01((q / r - 0.55) / 0.41)) + 0.0014; const int hn = 6 * k;
                if (p.fine) for (int i = 0; i < hn; ++i) { double a = 2 * PI * (i + 0.5 * (k & 1)) / hn; int b = int(m.P.size()); for (int j = 0; j < 6; ++j) m.v(c(q * std::cos(a) + 0.0030 * std::cos(PI * j / 3), q * std::sin(a) + 0.0030 * std::sin(PI * j / 3), h)); for (int j = 1; j < 5; ++j) m.tri(b, b + j, b + j + 1, T.rubber); } }
        }
    }
    {   // ---- pocket: a lip that stands off the lower panel, dark inside
        const double a = D.zp0 + 0.035, b = std::min(D.zp1 - 0.06, (door == 0 ? std::min(D.z1 - 0.115, p.zDash + 0.085) : D.z1 - 0.13) - 0.095);
        if (b - a > 0.16) {
            const int k = p.n(14, 4); size_t g0 = m.F.size(); Chart c = D.on(1, 0);
            const P2 pr[8] = {{0.008, 0.0012}, {0.014, 0.018}, {0.090, 0.030}, {0.098, 0.0305}, {0.101, 0.0275}, {0.098, 0.0245}, {0.090, 0.0240}, {0.030, 0.0020}};
            sheet(m, k + 1, 8, [&](int i, int j) { double t = double(i) / k, z = mix(a, b, t), e = std::min(t, 1 - t) * (b - a), q = ramp(-0.004, 0.030, e), h = D.seg(1, z) / 0.115; return c(z, pr[j].x * std::min(1.1, h), std::max(0.0010 + 0.0002 * (7 - j) * (j > 4), pr[j].y * q)); },
                  [&](int, int j) { return j < 5 ? low : T.rubber; });
            m.towards(g0, {-1, 0.2, 0});
        }
    }
}

CabinMesh buildDoorCard(const CabinPlan& p, int door, int side) {
    Msh m; doorCardMesh(p, door, m); m.shade();
    if (side < 0) m.mirror();
    return {std::move(m.P), std::move(m.N), std::move(m.F), std::move(m.M)};
}

// ------------------------------------------------------------------ assembly
Part buildCabin(const CabinPlan& p, std::vector<Part>* moves, std::vector<Screen>* screens) {
    using Job = std::function<void(Msh&)>;
    auto both = [](Msh& m) { Msh o = m; o.mirror(); m.add(o); };
    const std::vector<Job> jobs = {
        [&](Msh& m) { frontSeat(p, m); m.shade(58); both(m); },
        [&](Msh& m) { if (p.rear) bench(p, m, p.zHpR, p.yCushR); m.shade(); },
        [&](Msh& m) { if (p.third) bench(p, m, p.zHpR - 0.90, p.yCushR + 0.06); m.shade(); },
        [&](Msh& m) { dashBody(p, m); m.shade(34); },
        [&](Msh& m) { dashDetail(p, m); m.shade(); },
        [&](Msh& m) { binnacle(p, m); m.shade(); },
        [&](Msh& m) { consoleBody(p, m); m.shade(); },
        [&](Msh& m) { consoleDetail(p, m); centreDisplay(p, m); m.shade(); },
        [&](Msh& m) { steering(p, m); Msh f; pedals(p, f); m.add(f); m.shade(); },
        [&](Msh& m) { floorPan(p, m); m.shade(); Msh s; sills(p, s); s.shade(); both(s); m.add(s); },
        [&](Msh& m) { lining(p, m); both(m); },
        [&](Msh& m) { headliner(p, m); m.shade(50); },
        [&](Msh& m) { roofFittings(p, m); m.shade(50); },
        [&](Msh& m) { pillarAndBelt(p, m); m.shade(); both(m); },
        [&](Msh& m) { rearEnd(p, m); m.shade(); }};
    std::vector<Msh> out(jobs.size()); p.moves->part.clear(); p.moves->screen.clear();
    parallelTasks(int(jobs.size()), [&](int i) { jobs[size_t(i)](out[size_t(i)]); });
    std::sort(p.moves->part.begin(), p.moves->part.end(), [](const Part& a, const Part& b) { return a.name < b.name; }); std::sort(p.moves->screen.begin(), p.moves->screen.end(), [](const Screen& a, const Screen& b) { return a.name < b.name; });
    if (moves) *moves = std::move(p.moves->part);
    if (screens) *screens = p.moves->screen;

    Part part; part.name = "Interior"; part.kind = PK_STATIC;
    size_t nv = 0, nf = 0; for (auto& m : out) nv += m.P.size(), nf += m.F.size();
    part.verts.reserve(nv);
    std::vector<int> count(256, 0);
    for (auto& m : out) for (int k : m.M) count[size_t(k & 255)]++;
    std::vector<size_t> at(256, 0); size_t acc = 0;
    for (int k = 0; k < 256; ++k) { at[size_t(k)] = acc; if (count[size_t(k)]) part.submeshes.push_back({k, uint32_t(acc), uint32_t(3 * count[size_t(k)])}); acc += size_t(3 * count[size_t(k)]); }
    part.indices.resize(3 * nf);
    for (auto& m : out) {
        uint32_t base = uint32_t(part.verts.size());
        for (size_t i = 0; i < m.P.size(); ++i) { Vertex v{}; v.pos[0] = float(m.P[i].x); v.pos[1] = float(m.P[i].y); v.pos[2] = float(m.P[i].z); v.nrm[0] = float(m.N[i].x); v.nrm[1] = float(m.N[i].y); v.nrm[2] = float(m.N[i].z); part.verts.push_back(v); }
        for (size_t i = 0; i < m.F.size(); ++i) { size_t& a = at[size_t(m.M[i] & 255)]; for (int c : m.F[i]) part.indices[a++] = base + uint32_t(c); }
    }
    return part;
}

}  // namespace vg::gen
