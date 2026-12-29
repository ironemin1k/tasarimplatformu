// vk_chassis.cpp - see vk_chassis.h
#include "vk_chassis.h"
#include "vk_under.h"
#include <algorithm>
#include <cmath>

namespace vg {
namespace {
using namespace shop;

struct Colours { int cast, coat, rubber, spring, tube, rod, raw, zinc; };
struct Bay {      // the room around one wheel, on the left side of the car (x counted outwards)
    double hx, hy, hz, R, half, rim, wall, roof; bool front;
    double spin[26], cal[6], calR, calA; bool brake = false;      // how far inwards the turning parts of the wheel reach, per 15 mm of radius; box of the caliper about the hub (y, z, inwards), its nearest radius and its angle
    V at(double in, double y, double z) const { return {hx - in, hy + y, hz + z}; }      // `in` metres inwards of the wheel's middle
    double reach(double r0, double r1) const { double x = -1; for (int i = std::max(0, int(r0 / .015)); i <= int(r1 / .015) && i < 26; ++i) x = std::max(x, spin[i]); return x > -1 ? x : 0; }
    // from where on a joint of this size stands free of disc, rim and caliper
    double free(double y, double z, double r) const { const double q = std::hypot(y, z), g = r + .008; double x = reach(q - g, q + g); if (brake && y + g > cal[0] && y - g < cal[1] && z + g > cal[2] && z - g < cal[3]) x = std::max(x, cal[5]); return x + g; }
    void wheel(const std::vector<Part>& parts) {
        R = half = rim = 0; for (double& q : spin) q = -1; cal[0] = cal[2] = cal[4] = 9; cal[1] = cal[3] = cal[5] = -9; calR = 9; calA = 0;
        for (auto& p : parts) { const bool tyre = p.name.rfind("Tyre", 0) == 0, turns = p.kind != PK_WHEEL_FIXED, grip = p.name.rfind("Caliper", 0) == 0;
            for (auto& v : p.verts) { const double r = std::hypot(v.pos[1], v.pos[2]); if (tyre && p.name != "Tyre_Wall") { R = std::max(R, r); half = std::max(half, std::fabs(double(v.pos[0]))); } if (p.name == "Rim") { rim = std::max(rim, r); half = std::max(half, double(v.pos[0])); }
                if (grip) { brake = true; const double q[3] = {v.pos[1], v.pos[2], v.pos[0]}; for (int k = 0; k < 3; ++k) { cal[2 * k] = std::min(cal[2 * k], q[k]); cal[2 * k + 1] = std::max(cal[2 * k + 1], q[k]); } calR = std::min(calR, r); } }
            if (turns) for (size_t t = 0; t + 2 < p.indices.size(); t += 3) { const float *a = p.verts[p.indices[t]].pos, *b = p.verts[p.indices[t + 1]].pos, *c = p.verts[p.indices[t + 2]].pos; for (int i = 0; i <= 4; ++i) for (int j = 0; i + j <= 4; ++j) { const double u = i / 4., w = j / 4., x = a[0] + u * (b[0] - a[0]) + w * (c[0] - a[0]), y = a[1] + u * (b[1] - a[1]) + w * (c[1] - a[1]), z = a[2] + u * (b[2] - a[2]) + w * (c[2] - a[2]); const int k = int(std::hypot(y, z) / .015); if (k < 26) spin[k] = std::max(spin[k], x); } } }
        if (brake) calA = std::atan2(.5 * (cal[0] + cal[1]), .5 * (cal[2] + cal[3]));
    }
    std::vector<std::array<V, 3>> tri;
    // first thing met from p along d within `far`; far: nothing
    double hit(V p, V d, double far) const {
        double best = far; for (auto& t : tri) { const V e1 = t[1] - t[0], e2 = t[2] - t[0], h = cross(d, e2); const double a = dot(e1, h); if (std::fabs(a) < 1e-12) continue; const double f = 1 / a; const V s = p - t[0]; const double u = f * dot(s, h); if (u < 0 || u > 1) continue; const V q = cross(s, e1); const double v = f * dot(d, q); if (v < 0 || u + v > 1) continue; const double r = f * dot(e2, q); if (r > 1e-6 && r < best) best = r; } return best;
    }
    double inner(double y, double z) const { const double x0 = hx - half - .002, far = .42; const double r = hit({x0, y, z}, {-1, 0, 0}, far); return r < far ? x0 - r : wall; }      // where the liner's wall stands at this height
    double above(double x, double z) const {      // the sheet over a mount of 5 cm radius where it slopes lowest; a wall beside it does not count
        const double far = 1.2 * R + .3, y0 = hy + .05, c = hit({x, y0, z}, {0, 1, 0}, far), mid = c < far ? y0 + c : roof; double y = mid;
        for (int k = 0; k < 6; ++k) { const double a = k * PI / 3, r = hit({x + .052 * std::cos(a), y0, z + .052 * std::sin(a)}, {0, 1, 0}, far); if (r < far && y0 + r > mid - .05) y = std::min(y, y0 + r); }
        return y;
    }
};

struct Maker {
    VehicleMesh& m; const DriveBrief& b; int lod; Colours k; bool alu; double mass;
    int seg(int full, int low = 3) const { static const double f[4] = {1, .6, .34, .2}; return std::max(low, int(std::lround(full * f[lod]))); }
    // one part with its link, for the wheel on the left and mirrored for the one on the right
    void emit(const std::string& what, int axle, const Msh& mesh, V a, V bb, double ka, double kb, bool stretch = false, const V* about = nullptr, double crease = 38) {
        if (mesh.F.empty()) return;
        for (int s = 0; s < 2; ++s) { Part p; const char* const w[4] = {"FL", "FR", "RL", "RR"}; const int wheel = 2 * axle + s; p.name = std::string("Chassis_") + w[wheel] + "_" + what; p.kind = stretch ? PK_SPRING : PK_LINK; put(p, mesh, crease, s == 1, axle ? RG_FENDER_R : RG_FENDER_F);
            Link l; l.part = p.name; l.wheel = wheel; const double g = s ? -1 : 1; const V A{g * a.x, a.y, a.z}, B{g * bb.x, bb.y, bb.z}; const double q[6] = {A.x, A.y, A.z, B.x, B.y, B.z}; for (int i = 0; i < 3; ++i) { l.a[i] = float(q[i]); l.b[i] = float(q[i + 3]); p.pivot[i] = l.a[i]; p.axis[i] = l.b[i] - l.a[i]; }
            l.ka = float(ka); l.kb = float(kb); l.stretch = stretch; l.steers = about != nullptr; if (about) { l.about[0] = float(g * about->x); l.about[1] = float(about->y); l.about[2] = float(about->z); } m.parts.push_back(std::move(p)); m.links.push_back(l); }
    }
    static Chart along(V o, V d) { d = unit(d); V u = std::fabs(d.y) < .9 ? V{0, 1, 0} : V{0, 0, 1}; const V x = unit(cross(u, d)); return plane(o, x, cross(d, x)); }      // third axis along d
    void bush(Msh& s, V o, V d, double r, double len) const {      // a rubber bush in its eye, the bolt through it
        const int n = seg(22, 6); const Chart q = along(o, d); turned(s, q, {{r * .62, -.5 * len}, {r, -.5 * len}, {r, .5 * len}, {r * .62, .5 * len}}, n, {alu ? k.cast : k.coat}, false); for (int e = -1; e <= 1; e += 2) { const Chart c = along(o + unit(d) * (e * .5 * len), d * double(e)); turned(s, c, {{r * .98, -.001}, {r * .80, .0020}, {r * .45, .0010}, {0, .0010}}, n, {k.rubber}, true); if (lod < 2) { under::flangeBolt(s, along(o + unit(d) * (e * (.5 * len + .001)), d * double(e)), .0085, k.zinc, -1, 6); } }
    }
    void ball(Msh& s, V o, V up, double r) const {      // ball joint: housing, dust boot, stud with its nut
        const int n = seg(24, 6); const Chart q = along(o, up); turned(s, q, {{0, -1.15 * r}, {.72 * r, -1.15 * r}, {r, -.75 * r}, {r, .35 * r}, {.8 * r, .55 * r}}, n, {alu ? k.cast : k.coat}, true); turned(s, q, {{.78 * r, .50 * r}, {.98 * r, .80 * r}, {.74 * r, 1.05 * r}, {.80 * r, 1.25 * r}, {.42 * r, 1.65 * r}, {0, 1.65 * r}}, n, {k.rubber}, true); if (lod < 2) under::flangeBolt(s, along(o - unit(up) * (1.15 * r), up * -1.0), .40 * r, k.zinc, -1, 6);
    }
    // a forged or pressed leg: broad and flat at the body, waisted, thick at the ball
    void leg(Msh& s, V from, V to, V up, double w0, double w1, double t) const {
        const int n = seg(16, 4); std::vector<V> p; const V sag = up * (-.010); for (int i = 0; i <= n; ++i) { const double u = double(i) / n; p.push_back(from * (1 - u) + to * u + sag * std::sin(PI * u)); }
        const auto width = [=](int i) { const double u = double(i) / n; return mix(1.0, w1 / w0, u) * (1 - .16 * std::sin(PI * u)); }; const int mat = alu ? k.cast : k.coat;
        if (alu) sweep(s, p, up, rrect(w0, t, .42 * t, lod ? 1 : 3), width, mat); else { sweep(s, p, up, rrect(w0, .42 * t, .2 * t, lod ? 1 : 2), width, mat); for (int e = -1; e <= 1; e += 2) { std::vector<V> r; for (int i = 0; i <= n; ++i) { const V d = unit(to - from), x = unit(cross(up, d)); r.push_back(p[size_t(i)] + x * (e * .46 * w0 * width(i)) - up * (.30 * t)); } sweep(s, r, up, rrect(.0042, .85 * t, .0015, 1), [](int) { return 1.0; }, mat); } }      // pressed: a web between two turned down edges
    }
    void arm(const char* what, int axle, V f, V r, V j, V jointUp, double w, double t, double kb, const V* about) {      // an A of two legs from the bushes f and r to the ball j
        Msh s; const V mid = (f + r) * .5, up = unit(cross(r - f, j - mid)), u = up.y < 0 ? up * -1.0 : up; const V in = unit(j - mid); leg(s, f, j - in * .012, u, w, .78 * w, t); leg(s, r, j - in * .012, u, w, .78 * w, t);
        if (len(r - f) > .16) { const V a = f * .60 + j * .40, c = r * .60 + j * .40; leg(s, a, c, u, .62 * w, .62 * w, .7 * t); }      // the web that ties the legs
        bush(s, f, r - f, .021, .050); bush(s, r, r - f, .021, .050); ball(s, j, jointUp, .0205); emit(what, axle, s, mid, j, 0, kb, false, about);
    }
    void rod(const char* what, int axle, V a, V c, double r, bool boot, const V* about) {      // tie rod or guide: a rod with a joint at each end
        Msh s; const V d = unit(c - a); tube(s, {a, c}, r, seg(14, 5), boot ? k.raw : alu ? k.cast : k.coat, false, 1); if (boot) { const double L = std::min(.13, .45 * len(c - a)); std::vector<P2> pr; const int n = lod == 0 ? 9 : lod == 1 ? 6 : 3; for (int i = 0; i <= n; ++i) { const double q = double(i) / n, R = mix(.030, .015, q); pr.push_back({R, L * q}); if (i < n) pr.push_back({R - .0075, L * (q + .5 / n)}); } turned(s, along(a - d * .010, d), pr, seg(24, 7), {k.rubber}, false); if (lod < 2) turned(s, along(c - d * .050, d), {{r * 1.05, 0}, {r * 1.9, .001}, {r * 1.9, .013}, {r * 1.05, .014}}, 6, {k.zinc}, false); }
        else bush(s, a, {0, 0, 1}, .015, .034);
        ball(s, c, {0, 1, 0}, .0145); emit(what, axle, s, a, c, 0, 1, false, about);
    }
    void shaft(int axle, V a, V c) {      // drive shaft between its two joints, each in a bellows
        Msh s; const V d = unit(c - a); const double L = len(c - a), r = .0125 + b.Nm * 4e-6; tube(s, {a, c}, r, seg(18, 5), k.coat, false, 0);
        for (int e = 0; e < 2; ++e) { const Chart q = along(e ? c : a, e ? d * -1.0 : d); const double R = .044 + b.Nm * 6e-6, W = std::min(.085, .42 * L); turned(s, q, {{R, -.030}, {R, .012}, {R - .004, .015}}, seg(30, 8), {k.raw}, false); std::vector<P2> pr; const int n = lod == 0 ? 6 : lod == 1 ? 4 : 2; for (int i = 0; i <= n; ++i) { const double t = double(i) / n, w = mix(R - .001, r + .004, std::pow(t, .8)); pr.push_back({w, .014 + W * t}); if (i < n) pr.push_back({w - .009, .014 + W * (t + .5 / n)}); } turned(s, q, pr, seg(30, 8), {k.rubber}, false); if (lod < 2) for (double z : {.018, .012 + W}) { const double w = z < .03 ? R + .0004 : r + .0055; turned(s, q, {{w - .003, z - .004}, {w, z - .004}, {w, z + .004}, {w - .003, z + .004}}, seg(30, 8), {k.zinc}, false); } }
        emit("Shaft", axle, s, a, c, 0, 1);
    }
    // damper and spring on one axis: the tube goes with the arm, the rod with the body, the spring gets longer and shorter between its two seats
    // the upright: the cast piece that carries the hub and joins what guides the wheel. It goes with the wheel, up, down and round.
    void upright(int axle, const Bay& B, double h0, double h1, const V* low, const V* top, const V* steer, V pivot) {
        Msh s; const int cm = alu ? k.cast : k.raw, n = seg(34, 8); const V in{-1, 0, 0}; const double fx = B.reach(0, .066) + .007, F = axle ? .0635 : .0540;      // in front the flange needs room to turn inside the disc
        turned(s, along(B.at(fx, 0, 0), in), {{0, .004}, {.028, .004}, {.030, 0}, {F, 0}, {F + .001, .001}, {F + .001, .008}, {F, .009}, {.040, .011}, {.034, .014}, {.034, h0 - fx}}, n, {k.raw}, true); if (lod < 2) for (int i = 0; i < 5; ++i) { const double w = 2 * PI * i / 5 + .3; under::flangeBolt(s, along(B.at(fx, (F - .0155) * std::sin(w), (F - .0155) * std::cos(w)), {1, 0, 0}), .0070, k.zinc, -1, 6); }
        turned(s, along(B.at(h0, 0, 0), in), {{.036, 0}, {.045, .002}, {.048, .006}, {.048, h1 - h0 - .004}, {.044, h1 - h0}, {.030, h1 - h0}, {0, h1 - h0 - .003}}, n, {cm}, true);
        const double far = std::max(low ? std::fabs(low->y - B.hy) : 0., top ? top->y - B.hy : 0.), nk = std::max(B.reach(.030, std::min(far, B.rim - .03) + .02) + (axle ? .022 : .032), .5 * (h0 + h1)), t = .022;
        const auto neck = [&](V j, double sign) { const double y = std::fabs(j.y - B.hy); if (y < .06) return; const double q = B.hx - j.x, z = j.z - B.hz; std::vector<V> p = spline({B.at(nk - .004, sign * .020, 0), B.at(nk, sign * mix(.034, y, .30), .15 * z), B.at(mix(nk, q, .55), sign * mix(.034, y, .68), .6 * z), {j.x, j.y - sign * .012, j.z}}, lod ? 2 : 5); const double N = double(p.size() - 1); const auto w = [=](int i) { return 1 - .52 * std::pow(i / N, .8); };
            sweep(s, p, in, rrect(.074, t, .008, lod ? 1 : 3), w, cm); if (lod < 2) for (int e = -1; e <= 1; e += 2) { std::vector<V> r; for (size_t i = 0; i + 1 < p.size(); ++i) r.push_back(p[i] + V{-.5 * t - .003, 0, e * .031 * w(int(i))}); sweep(s, r, in, rrect(.006, .010, .002, 1), [](int) { return 1.0; }, cm); } };
        if (low) neck(*low, -1); if (top) neck(*top, 1);
        const auto lug = [&](V a, V c, double w0, double w1, double th) { sweep(s, {a, a * .5 + c * .5, c}, in, rrect(w0, th, .3 * th, lod ? 1 : 2), [=](int i) { return i == 0 ? 1.0 : i == 1 ? .5 + .5 * w1 / w0 : w1 / w0; }, cm); };
        if (steer) { const double y = steer->y - B.hy, z = steer->z - B.hz, q = B.hx - steer->x; lug(B.at(std::max(nk, q - .012), .28 * y, .22 * z), {steer->x + .010, steer->y + .004, steer->z}, .046, .026, .016); }
        if (B.brake) for (int e = -1; e <= 1; e += 2) { const double w = B.calA + e * .30, r = B.calR + .014, x = B.reach(.05, B.calR + .03) + .016; lug(B.at(nk, .026 * std::sin(w), .026 * std::cos(w)), B.at(x, r * std::sin(w), r * std::cos(w)), .034, .024, .013); if (lod < 2) under::flangeBolt(s, along(B.at(x + .0065, (r - .010) * std::sin(w), (r - .010) * std::cos(w)), in), .0062, k.zinc, -1, 6); }
        if (B.brake && lod < 2) { const V c = clip(B, h1), y0 = B.at(B.cal[5] + .001, .55 * B.cal[0] + .45 * B.cal[1], .5 * (B.cal[2] + B.cal[3])); lug(B.at(h1 - .010, .030, .4 * (c.z - B.hz)), c + V{.004, 0, 0}, .022, .016, .005); tube(s, spline({c, c + V{.010, .010, .3 * (y0.z - c.z)}, y0 * .7 + c * .3 + V{-.012, .008, 0}, y0 - V{.014, 0, 0}, y0}, lod ? 3 : 6), .0026, seg(9, 4), k.zinc, false, 0); }
        emit("Upright", axle, s, pivot, B.at(0, 0, 0), 1, 1, false, &pivot, 34);
    }
    void track(V st, V pivot) {      // the rod that ties both front wheels of a beam axle together
        Msh s; const V a{-st.x, st.y, st.z}; tube(s, {a, st}, .0135, seg(16, 5), k.coat, false, 1); ball(s, st, {0, 1, 0}, .0165); ball(s, a, {0, 1, 0}, .0165); Part p; p.name = "Chassis_F_Track_Rod"; p.kind = PK_LINK; put(p, s, 38, false, RG_FENDER_F);
        Link l; l.part = p.name; l.wheel = 0; l.wheel2 = 1; l.ka = l.kb = 1; l.steers = true; const double q[9] = {a.x, a.y, a.z, st.x, st.y, st.z, pivot.x, pivot.y, pivot.z}; for (int i = 0; i < 3; ++i) { l.a[i] = float(q[i]); l.b[i] = float(q[i + 3]); l.about[i] = float(q[i + 6]); p.pivot[i] = l.a[i]; p.axis[i] = l.b[i] - l.a[i]; } m.parts.push_back(std::move(p)); m.links.push_back(l);
    }
    // brake hose and the wire of the wheel sensor, in one loose bend from the body to a clip on the upright; the pipe from there to the caliper goes with the upright
    static V clip(const Bay& B, double h1) { return B.at(h1 + .012, .058, (std::cos(B.calA) < 0 ? -1 : 1) * .030); }
    void hose(int axle, const Bay& B, V a, double h1) {
        if (!B.brake) return; Msh s; const V c = clip(B, h1), e{-1, 0, 0}; const int n = lod ? 3 : 7;
        tube(s, spline({a, a - e * .020, a * .62 + c * .38 + V{.004, -.042, .010}, c + e * .026 + V{0, -.012, 0}, c + e * .008, c}, n), .0056, seg(12, 4), k.rubber, false, 1);
        if (lod < 2) { const V o{0, .010, -.012}; tube(s, spline({a + o, a + o - e * .018, a * .60 + c * .40 + V{.006, -.032, -.006}, c + o + e * .016}, n), .0027, seg(8, 4), k.coat, false, 0); }
        for (int q = 0; q < 2; ++q) turned(s, along(q ? c : a, q ? e : e * -1.0), {{.0085, -.004}, {.0085, .010}, {.0070, .013}, {.0062, .020}}, 6, {k.zinc}, true);
        const V hub = B.at(axle ? 0 : .4 * (h1 + .012), 0, 0); emit("Brake_Hose", axle, s, a, c, 0, 1, true, &hub);
    }
    // what sits still in the arch: the brackets of the arms, collars round rods and shafts, the clips that hold the liner
    void still(int axle, const Msh& s) { if (!s.F.empty()) for (int e = 0; e < 2; ++e) { Part p; const char* const w[4] = {"FL", "FR", "RL", "RR"}; p.name = std::string("Chassis_") + w[2 * axle + e] + "_Mounts"; p.kind = PK_STATIC; put(p, s, 36, e == 1, axle ? RG_FENDER_R : RG_FENDER_F); m.parts.push_back(std::move(p)); } }
    void bracket(Msh& s, V o, V ax, double len) const { ax = unit(ax); for (int e = -1; e <= 1; e += 2) { const V c = o + ax * (e * (.5 * len + .0045)); sweep(s, {c + V{.022, 0, 0}, c + V{.004, 0, 0}, c - V{.050, 0, 0}}, ax, rrect(.052, .005, .001, 1), [](int i) { return i ? 1.0 : .62; }, k.coat); } }
    void collar(Msh& s, V o, double r) const { turned(s, along(o, {1, 0, 0}), {{r + .016, -.020}, {r + .016, .001}, {r + .010, .006}, {r + .003, .006}, {r, .002}, {r, -.020}}, seg(32, 8), {k.rubber}, true); }
    void clips(Msh& s, const Bay& B) const {
        if (lod > 1) return; const auto pin = [&](V p, V n) { const Chart q = along(p, n); turned(s, q, {{.0115, -.003}, {.0115, .0012}, {.0095, .0028}, {.0062, .0030}, {.0055, .0018}, {0, .0018}}, seg(20, 6), {k.rubber}, true); };
        for (int e = 0; e < 2; ++e) for (int i = 0; i < 5; ++i) { const double w = .42 + i * .574, x = B.hx - (e ? -.45 : .62) * B.half; const V o{x, B.hy, B.hz}, d{0, std::sin(w), std::cos(w)}; const double r = B.hit(o, d, 1.5 * B.R); if (r < 1.5 * B.R && r > 1.01 * B.R) pin(o + d * r, d * -1.0); }
        for (int i = 0; i < 6; ++i) { const double w = .22 + i * .54, r = .86 * B.R; const double y = B.hy + r * std::sin(w), z = B.hz + r * std::cos(w), x = B.inner(y, z), x2 = B.inner(y + .02, z), x3 = B.inner(y, z + .02); if (x > B.wall + .001 && std::fabs(x2 - x) < .004 && std::fabs(x3 - x) < .004) pin({x, y, z}, {1, 0, 0}); }
    }
    void coil(int axle, V low, V top, double kLow, double rTube, double rSpring, bool strut, const V* about) {
        const V d = unit(top - low); const double L = len(top - low); if (L < .16) return;
        { Msh s; const double T = .56 * L; turned(s, along(low, d), {{0, -.004}, {rTube * .8, -.004}, {rTube, .004}, {rTube, T - .006}, {rTube * .92, T}, {.0085, T + .001}}, seg(26, 7), {k.tube}, true); if (!strut) bush(s, low - d * .012, {0, 0, 1}, .019, .040); if (rSpring > 0) { turned(s, along(low + d * (.20 * L), d), {{rTube, -.012}, {rTube + .004, -.012}, {rSpring + .010, -.003}, {rSpring + .012, .004}, {rSpring + .010, .005}, {rSpring - .012, .000}, {rTube, .000}}, seg(34, 8), {k.coat}, false); } emit("Damper", axle, s, low, top, kLow, 0, false, about); }
        { Msh s; const double rr = strut ? .0105 : .0075; turned(s, along(low + d * (.42 * L), d), {{rr * .8, 0}, {rr, .001}, {rr, .555 * L}, {rr * .7, .56 * L}}, seg(18, 6), {k.rod}, false); { const double z = .74 * L; turned(s, along(low + d * z, d), {{rr, 0}, {.0165, .004}, {.0185, .014}, {.0150, .021}, {.0195, .032}, {.0160, .040}, {.0205, .052}, {.0205, .25 * L}, {rr, .25 * L}}, seg(22, 7), {k.rubber}, false); }      // bump stop
          if (rSpring > 0) turned(s, along(top, d * -1.0), {{rTube, -.004}, {rSpring + .014, -.002}, {rSpring + .014, .008}, {rSpring + .004, .012}, {rr, .012}}, seg(34, 8), {k.rubber}, false); emit("Damper_Rod", axle, s, top, low, 0, kLow, false, about); }
        if (rSpring > 0) { Msh s; const V a = low + d * (.205 * L), e = top - d * .013; const double turns = 5.2, H = len(e - a), wire = std::min(.0074, .0052 + mass * 1.0e-6); const int n = int(turns * seg(26, 9)); const Chart q = along(a, d); std::vector<V> p; for (int i = 0; i <= n; ++i) { const double t = double(i) / n, w = 2 * PI * turns * t, flat = .5 * (1 - std::cos(PI * clamp01(t * 1.0))); const double z = mix(t, flat, .35) * H, r = rSpring * (1 - .06 * std::pow(std::fabs(2 * t - 1), 4)); p.push_back(q(r * std::cos(w), r * std::sin(w), z)); } tube(s, p, wire, lod == 0 ? 9 : lod == 1 ? 6 : 4, k.spring, false, 1); emit("Spring", axle, s, a, e, kLow, 0, true, about); }
    }
    void beam(int axle, const Bay& B, bool driven, double h1) {      // one beam from wheel to wheel, with the final drive in its middle
        Msh s; const V a{B.hx - h1 + .006, B.hy, B.hz}; const double r = .038 + mass * 2e-6, X = driven ? .135 : 0; const int n = seg(28, 7);
        { const Chart q = along({X * .8, B.hy, B.hz}, {1, 0, 0}); const double L = a.x - X * .8; turned(s, q, {{r * 1.25, 0}, {r, .07}, {r, L - .05}, {r * 1.5, L - .035}, {r * 1.5, L}, {0, L}}, n, {k.coat}, true); }
        { Msh t = s; t.mirror(); s.add(t); }      // the other half is its mirror image
        if (driven && !B.front) turned(s, along({0, B.hy, B.hz}, {0, 0, -1}), {{0, -.13}, {.055, -.12}, {.095, -.085}, {.138, -.035}, {.150, -.012}, {.150, .012}, {.1425, .02}, {.129, .055}, {.0825, .085}, {0, .092}}, seg(40, 10), {k.coat}, true);
        if (driven && B.front) { Msh g; const double D = .135; turned(g, along({.16, B.hy, B.hz}, {0, 0, 1}), {{0, -.12}, {.050, -.11}, {.085, -.080}, {D * .92, -.035}, {D, -.012}, {D, .012}, {D * .86, .052}, {D * .55, .080}, {0, .087}}, seg(40, 10), {k.coat}, true); s.add(g); }
        if (driven && lod < 2) for (int i = 0; i < 10; ++i) { const double w = 2 * PI * i / 10, x0 = B.front ? .16 : 0, D = (B.front ? .135 : .150) - .010, z = B.front ? .015 : -.015; under::flangeBolt(s, along({x0 + D * std::cos(w), B.hy + D * std::sin(w), B.hz + z}, {0, 0, B.front ? 1.0 : -1.0}), .0075, k.zinc, -1, 6); }
        Part p; p.name = axle ? "Chassis_R_Axle" : "Chassis_F_Axle"; p.kind = PK_LINK; put(p, s, 40, false, axle ? RG_FENDER_R : RG_FENDER_F); Link l; l.part = p.name; l.wheel = 2 * axle; l.wheel2 = 2 * axle + 1; l.ka = l.kb = 1; const V b2{-B.hx, B.hy, B.hz}, a2{B.hx, B.hy, B.hz}; const double q[6] = {b2.x, b2.y, b2.z, a2.x, a2.y, a2.z}; for (int i = 0; i < 3; ++i) { l.a[i] = float(q[i]); l.b[i] = float(q[i + 3]); p.pivot[i] = l.a[i]; p.axis[i] = l.b[i] - l.a[i]; } m.parts.push_back(std::move(p)); m.links.push_back(l);
    }
};
}  // namespace

void addChassis(VehicleMesh& m, const DriveBrief& b, int lod) {
    if (lod > 2 || m.wheel.empty() || !m.links.empty()) return;
    for (auto* w : {&m.wheel, &m.wheelRear}) w->erase(std::remove_if(w->begin(), w->end(), [](const Part& p) { return p.name == "Upright"; }), w->end());      // the drawn cars bring a plain one, which the real one takes over from
    Maker M{m, b, std::max(0, lod), {}, b.use == CarUse::Super || b.use == CarUse::Sport || (b.use == CarUse::Comfort && b.axle[0] != Suspension::Strut), m.curbMassKg > 0 ? m.curbMassKg : 1500};
    auto add = [&](const char* n, float r, float g, float bl, float met, float ro, float cc = 0) { for (size_t i = 0; i < m.materials.size(); ++i) if (m.materials[i].name == n) return int(i); Material q{}; q.name = n; q.base[0] = r; q.base[1] = g; q.base[2] = bl; q.metallic = met; q.roughness = ro; q.clearcoat = cc; q.clearcoatRoughness = .2f; q.opacity = 1; m.materials.push_back(q); return int(m.materials.size()) - 1; };
    M.k.cast = add("Chassis_Cast", .33f, .335f, .34f, 1, .52f); M.k.coat = add("Chassis_Coat", .018f, .019f, .020f, 0, .42f, .2f); M.k.rubber = add("Chassis_Rubber", .012f, .012f, .013f, 0, .74f); M.k.rod = add("Chassis_Rod", .62f, .63f, .64f, 1, .12f); M.k.raw = add("Chassis_Mill", .30f, .30f, .30f, 1, .46f); M.k.zinc = add("Chassis_Zinc", .50f, .47f, .38f, 1, .38f);
    switch (b.use) { case CarUse::Super: M.k.spring = add("Chassis_Spring", .42f, .030f, .022f, 0, .36f, .5f); break; case CarUse::Sport: M.k.spring = add("Chassis_Spring", .035f, .037f, .042f, 0, .36f, .4f); break; case CarUse::Rally: M.k.spring = add("Chassis_Spring", .50f, .34f, .02f, 0, .38f, .4f); break; case CarUse::OffRoad: M.k.spring = add("Chassis_Spring", .06f, .13f, .30f, 0, .40f, .3f); break; default: M.k.spring = add("Chassis_Spring", .020f, .021f, .022f, 0, .44f, .2f); }
    M.k.tube = b.use == CarUse::Super || b.use == CarUse::Rally ? add("Chassis_Tube", .50f, .38f, .10f, 1, .30f) : add("Chassis_Tube_Coat", .022f, .023f, .025f, 0, .34f, .35f);
    for (int ax = 0; ax < 2; ++ax) {
        const auto& w = m.wheels[2 * ax]; const auto& parts = ax && !m.wheelRear.empty() ? m.wheelRear : m.wheel; Bay B; B.front = ax == 0; B.hx = std::fabs(w.pos[0]); B.hy = w.pos[1]; B.hz = w.pos[2];
        B.wheel(parts);
        if (B.R < .2 || B.half < .05) continue;
        if (B.rim < .1) B.rim = .7 * B.R;
        B.wall = B.hx - B.half - .12; B.roof = B.hy + B.R + .07;
        for (auto& p : m.parts) { if (axlePart(p) || p.kind == PK_DOOR || p.kind == PK_HOOD || p.kind == PK_TRUNK) continue; for (size_t t = 0; t + 2 < p.indices.size(); t += 3) { const float *a = p.verts[p.indices[t]].pos, *c = p.verts[p.indices[t + 1]].pos, *d = p.verts[p.indices[t + 2]].pos; const auto lo = [&](int k) { return std::min({a[k], c[k], d[k]}); }; const auto hi = [&](int k) { return std::max({a[k], c[k], d[k]}); }; if (hi(0) < B.hx - B.half - .45 || lo(0) > B.hx - B.half || hi(1) < B.hy - .3 || lo(1) > B.hy + B.R + .3 || hi(2) < B.hz - .5 || lo(2) > B.hz + .5) continue; B.tri.push_back({V{a[0], a[1], a[2]}, V{c[0], c[1], c[2]}, V{d[0], d[1], d[2]}}); } }
        // ---- where things hold on
        const double rb = B.rim - .045, face = B.hx - B.half, yl = -std::min(.62 * rb, .155), yh = std::min(.66 * rb, .160), low = B.hy + yl, hi = B.hy + yh, base = std::min(.085, .62 * B.half + .012), spread = ax ? .15 : .125; const bool driven = b.driven == Driven::All || (b.driven == Driven::Front) == (ax == 0); const Suspension kind = b.axle[ax];
        const double turnRoom = ax ? 0 : .015, jx = B.hx - std::max(base, B.free(yl, 0, .0205) + turnRoom), h0 = B.reach(0, .066) + .020, h1 = std::max(h0 + .034, B.reach(.045, .15) + .030);      // lower joint; the hub's bearing from h0 to h1 inwards
        const double away = B.brake && std::fabs(std::cos(B.calA)) > .25 ? (std::cos(B.calA) > 0 ? -1.0 : 1.0) : -1.0;      // rods stand on the side the caliper leaves free
        Msh still;
        // nothing that stands still is in the way of the wheel, wherever it is turned to
        const auto aside = [&] { if (!ax) for (auto& q : still.P) for (int k = 0; k < 24; ++k) {
            bool in = false; for (int d = -8; d <= 8 && !in; ++d) { const double t = d * .075, co = std::cos(t), si = std::sin(t), x = q.x - B.hx, z = q.z - B.hz; in = std::fabs(co * x - si * z) < B.half + .008 && std::hypot(q.y - B.hy, si * x + co * z) < B.R + .008; }
            if (!in) { break; } q.x -= .004; } };
        // where a joint sits on the body: behind the liner, and at the front out of the way of the turned wheel in all of its travel
        const auto in = [&](double y, double z, double deep = .014) { double x = std::min(B.inner(y, z) - deep, ax ? face - .034 : B.hx - (B.half + .012 + (std::fabs(z - B.hz) + .034) * .60) / .81);
            if (!ax) for (int k = 0; k < 20; ++k) { bool hits = false; for (int d = -8; d <= 8 && !hits; ++d) { const double t = d * .075, co = std::cos(t), si = std::sin(t), u = x - B.hx, w = z - B.hz + (z > B.hz ? .034 : -.034); hits = std::fabs(co * u - si * w) < B.half + .046 && std::hypot(std::max(0., std::fabs(y - B.hy) - .07), si * u + co * w) < B.R + .004; } if (!hits) break; x -= .005; }
            return x; };      // a steered tyre swings inwards ahead of and behind its axle
        const double wallMid = in(B.hy + .02, B.hz, 0), room = face - wallMid;      // between tyre and liner
        if (kind == Suspension::SolidAxle) {
            M.beam(ax, B, driven, h1);
            { Msh s; const double x = std::min(std::max(wallMid + .030, face - .085), face - .046), y = B.hy - .055; const V a{x, B.hy - .02, B.hz + (ax ? .40 : -.40)}, c{x, y, B.hz}; tube(s, {a, a * .5 + c * .5 + V{0, -.012, 0}, c}, .019, M.seg(18, 5), M.k.coat, false, 1); M.bush(s, a, {1, 0, 0}, .030, .055); M.bush(s, c, {1, 0, 0}, .026, .055); M.emit("Radius", ax, s, a, c, 0, 1); }
            const V st = B.at(std::max(h1 - .01, B.free(-.035, away * .125, .0145)), -.035, away * .125), pivot = B.at(ax ? 0 : .4 * (B.hx - st.x), 0, 0); M.upright(ax, B, h0, h1, nullptr, nullptr, ax ? nullptr : &st, pivot); if (ax == 0) M.track(st, pivot);
            { const double hz = B.hz + .4 * B.R * (std::cos(B.calA) < 0 ? -1 : 1), hy = B.hy + .16; M.hose(ax, B, {in(hy, hz, -.004), hy, hz}, h1); } M.clips(still, B); aside(); M.still(ax, still);
            if (room <= .10 && room > .056) { const double q = wallMid + .030, z = B.hz + (ax ? -.045 : .045); M.coil(ax, {q, B.hy + .040, z}, {q - .004, std::min(B.above(q, z) - .014, B.roof) + .010, z + (ax ? -.03 : .03)}, 1, .019, 0, true, nullptr); }      // beside a leaf spring or one further in: the damper alone
            const double x = std::max(wallMid + .062, face - .115); if (room > .10) { const double top = std::min(B.above(x, B.hz) - .014, B.roof) + .010; M.coil(ax, {x, B.hy + .045, B.hz + (ax ? -.005 : .005)}, {x - .008, top, B.hz}, 1, .020, std::min(.055, .5 * room), true, nullptr); }
            continue;
        }
        // ---- lower arm. The car turns its front wheels about their middles; the joints stand further in, so what a steered wheel moves by there is shared out between arm, joint and upright
        const double yB = low + .012; const V hub = B.at(0, 0, 0), jl{jx, low, B.hz}, pivot = ax ? hub : B.at(.4 * (B.hx - jx), 0, 0), arml = jl + (hub - jl) * .3; const V* const turn = ax ? nullptr : &arml; const bool twist = kind == Suspension::TwistBeam;
        const auto mount = [&](V o, double len) { M.bracket(still, o, {0, 0, 1}, len); };
        if (twist) { Msh s; const V a{in(B.hy + .015, B.hz + .30), B.hy + .015, B.hz + .30}, c = B.at(h1 - .008, -.010, 0); std::vector<V> p = spline({a, {mix(a.x, face - .045, .55), B.hy - .01, B.hz + .19}, {std::min(face - .030, c.x - .012), B.hy - .025, B.hz + .07}, c}, 4); sweep(s, p, {0, 1, 0}, rrect(.050, .062, .016, M.lod ? 1 : 3), [](int) { return 1.0; }, M.k.coat); M.bush(s, a, {1, 0, 0}, .034, .060); M.emit("Trailing", ax, s, a, c, 0, 1); }
        else { const V f{in(yB, B.hz + spread), yB, B.hz + spread}, r{in(yB, B.hz - spread), yB, B.hz - spread}; M.arm("Lower_Arm", ax, f, r, jl, {0, 1, 0}, .034, .016, 1, turn); mount(f, .050); mount(r, .050); }
        // ---- what holds the top: a strut, a second arm, or two guides
        const double drop = driven || twist ? (ax ? -.062 : .062) : 0;      // the damper stands beside the drive shaft
        V jh{}; bool top = false;
        if (kind == Suspension::Strut) { const double r = std::min(.058, .5 * room - .006), tx = std::min(std::max(wallMid + r + .012, face - .150), B.hx - 1.21 * B.half - .68 * r - .012 - r), lx = std::min({std::max(wallMid + .040, face - (r > .03 ? r + .034 : .040)), B.hx - .10, jx - .012}); const double roof = std::min(B.above(tx, B.hz - .015) - .016, B.roof) + .012; M.coil(ax, {lx, B.hy + .055, B.hz}, {tx, roof, B.hz - .018}, 1, .0245, r > .034 ? r : 0, true, ax ? nullptr : &pivot); jh = {lx + .026, B.hy + .118, B.hz}; top = true; }
        else {
            if (kind == Suspension::Wishbone) { const double s2 = spread * .78, y = hi + .006; jh = {B.hx - std::max(base + .012, B.free(yh, -.008, .0205) + turnRoom), hi, B.hz - .008}; const V f{in(y, B.hz + s2), y, B.hz + s2}, r{in(y, B.hz - s2), y, B.hz - s2}, about = jh + (hub - jh) * .3; M.arm("Upper_Arm", ax, f, r, jh, {0, -1, 0}, .026, .013, 1, ax ? nullptr : &about); mount(f, .050); mount(r, .050); top = true; }
            else if (!twist) { jh = {B.hx - std::max(base + .012, B.free(yh, .020, .0145)), hi, B.hz + .020}; const V a{in(hi - .012, B.hz + .085), hi - .012, B.hz + .085}, a2{in(B.hy - .01, B.hz + .24), B.hy - .01, B.hz + .24}; M.rod("Camber_Link", ax, a, jh, .0105, false, nullptr); M.rod("Front_Link", ax, a2, {B.hx - std::max(base, B.free(-.035, .070, .0145)), B.hy - .035, B.hz + .070}, .0115, false, nullptr); mount(a, .034); mount(a2, .034); top = true; }
            const double side = ax ? face - .010 : B.hx - 1.21 * B.half - .010, r = std::min(.052, ax ? .5 * room - .006 : (side - .008 - wallMid) / 2.68), rr = r > .032 ? r : .021, x = std::min(std::max(wallMid + rr + .008, side - rr * (ax ? 1. : 1.68) - .012), side - rr), arm = std::max(.06, jl.x - in(yB, B.hz)), t = clamp01((x - in(yB, B.hz)) / arm); const double roof = std::min(B.above(x - .012, B.hz + drop) - .016, B.roof) + .012;
            M.coil(ax, {x, mix(yB, low, t) + .024, B.hz + drop * .8}, {x - .016, roof, B.hz + drop}, twist ? 1 : t, .0205, r > .032 ? r : 0, false, nullptr);
        }
        // ---- steering or toe link, drive shaft
        const double z = away * (ax ? .125 : .120), y = -.045; const V st = B.at(std::max(base, B.free(y, z, .0145) + turnRoom), y, z), inner{in(B.hy + y, B.hz + z), B.hy + y, B.hz + z};
        if (!twist) { M.rod(ax ? "Toe_Link" : "Tie_Rod", ax, inner, st, ax ? .0100 : .0088, ax == 0, ax ? nullptr : &pivot); if (ax) mount(inner, .034); else M.collar(still, {B.inner(B.hy + y, B.hz + z), B.hy + y, B.hz + z}, .031); }
        if (driven) { const double xi = in(B.hy, B.hz, .020); const V c = B.at(h1 + .029, 0, 0); if (c.x - xi > .10) { M.shaft(ax, {xi, B.hy + .004, B.hz}, c); M.collar(still, {B.inner(B.hy, B.hz), B.hy, B.hz}, .050 + b.Nm * 6e-6); } }
        M.upright(ax, B, h0, h1, twist ? nullptr : &jl, top ? &jh : nullptr, twist ? nullptr : &st, pivot);
        { const double hz = B.hz + (std::cos(B.calA) < 0 ? -.34 : .34) * B.R, hy = B.hy + .15; M.hose(ax, B, {in(hy, hz, -.004), hy, hz}, h1); } M.clips(still, B); aside(); M.still(ax, still);
    }
}

}  // namespace vg
