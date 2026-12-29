// vk_drivesim.cpp - see vk_drivesim.h
#include "vk_drivesim.h"
#include <algorithm>
#include <cmath>

namespace vg {
namespace {
constexpr double PI = 3.14159265358979323846, G = 9.81, DT = .001, AIR = 1.2;
double clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
double mix(double a, double b, double t) { return a + (b - a) * t; }
double ramp(double a, double b, double v) { const double t = clamp((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
double sign(double v) { return v < 0 ? -1 : 1; }
struct V { double x = 0, y = 0, z = 0; };
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator*(V a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V unit(V a) { const double l = std::sqrt(dot(a, a)); return l > 1e-12 ? a * (1 / l) : V{0, 1, 0}; }
struct Turn { V x, y, z; V out(V b) const { return x * b.x + y * b.y + z * b.z; } V in(V w) const { return {dot(x, w), dot(y, w), dot(z, w)}; } };      // the car's axes in the world
Turn axes(const double q[4]) {
    const double w = q[0], x = q[1], y = q[2], z = q[3];
    return {{1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)}, {2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)}, {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)}};
}
V v3(const double* p) { return {p[0], p[1], p[2]}; }
void to(double* p, V a) { p[0] = a.x; p[1] = a.y; p[2] = a.z; }
// share of the best grip at r times the slip where it is best; `slide` is left when it slides altogether
double grab(double r, double slide) { const double c = 2 - 2 / PI * std::asin(clamp(slide, .3, .999)), b = std::tan(PI / (2 * c)); return std::sin(c * std::atan(b * r)); }
}  // namespace

DriveSim::DriveSim(DriveSpec s) : spec(std::move(s)) {
    const float* l = spec.bodyLo; const float* h = spec.bodyHi; const float mx = .5f * (h[0] - l[0]), y0 = l[1], y1 = h[1], belt = y0 + .52f * (y1 - y0);
    for (int sx = -1; sx <= 1; sx += 2) { const float x = float(sx) * mx;
        for (float z : {l[2] + .12f, h[2] - .12f}) for (float y : {y0 + .10f, belt}) { touch.push_back(.80f * x); touch.push_back(y); touch.push_back(z); }
        for (float z : {spec.axle[1].z + .55f, spec.axle[0].z - .55f}) { touch.push_back(.88f * x); touch.push_back(y0 + .02f); touch.push_back(z); touch.push_back(x); touch.push_back(belt); touch.push_back(z); }
        for (float z : {-.28f, .10f}) { touch.push_back(.58f * x); touch.push_back(y1 - .02f); touch.push_back(z * (h[2] - l[2]) + .5f * (h[2] + l[2])); } }
    whole = touch; intact(); fuel = 1; masses(); place(0, 0, 0, 0);
}
void DriveSim::skin(const std::vector<float>& p) { if (p.size() >= 12) touch = p; }
void DriveSim::load(const float w[][4], int n) { weights.clear(); for (int i = 0; i < n; ++i) weights.push_back({w[i][0], w[i][1], w[i][2], w[i][3]}); const V o = v3(com); masses(); const Turn t = axes(rot); to(pos, v3(pos) + t.out(v3(com) - o)); }
void DriveSim::masses() {
    const double tank = spec.engine.type == EngineType::Electric ? 0 : spec.fuel * .75; double m = base[0]; V c = v3(base + 1) * m;
    std::vector<std::array<double, 4>> all = weights; all.push_back({tank * (fuel - 1), spec.fuelAt[0], spec.fuelAt[1], spec.fuelAt[2]});
    for (auto& w : all) { m += w[0]; c = c + V{w[1], w[2], w[3]} * w[0]; } c = c * (1 / m); mass = m; to(com, c);
    double I[3] = {base[4], base[5], base[6]}; auto far = [&](double w, V p) { const V d = p - c; I[0] += w * (d.y * d.y + d.z * d.z); I[1] += w * (d.x * d.x + d.z * d.z); I[2] += w * (d.x * d.x + d.y * d.y); };
    far(base[0], v3(base + 1)); for (auto& w : all) far(w[0], {w[1], w[2], w[3]}); for (int k = 0; k < 3; ++k) inertia[k] = I[k];
}
void DriveSim::place(double x, double y, double z, double heading, double speed, const RoadAt& road) {
    rot[0] = std::cos(.5 * heading); rot[1] = rot[3] = 0; rot[2] = std::sin(.5 * heading); Turn t = axes(rot);
    if (road) {      // on a slope it stands as the four wheels find the ground
        V p[4]; for (int i = 0; i < 4; ++i) { const auto& a = spec.axle[i / 2]; p[i] = V{x, 0, z} + t.out({(i % 2 ? -1 : 1) * double(a.half), 0, a.z}); p[i].y = road(p[i].x, p[i].z).height; }
        const V f = unit((p[0] + p[1]) * .5 - (p[2] + p[3]) * .5), l0 = (p[0] + p[2]) * .5 - (p[1] + p[3]) * .5, n = unit(cross(f, l0)), l = cross(n, f); const double wf = -spec.axle[1].z / spec.wheelbase(); y = ((p[0] + p[1]) * (.5 * wf) + (p[2] + p[3]) * (.5 * (1 - wf))).y;
        const double m[3][3] = {{l.x, n.x, f.x}, {l.y, n.y, f.y}, {l.z, n.z, f.z}}, w = .5 * std::sqrt(std::max(1e-9, 1 + m[0][0] + m[1][1] + m[2][2]));
        if (w > .05) { rot[0] = w; rot[1] = (m[2][1] - m[1][2]) / (4 * w); rot[2] = (m[0][2] - m[2][0]) / (4 * w); rot[3] = (m[1][0] - m[0][1]) / (4 * w); } else { const V c = l.x > f.z ? V{l.x + 1, l.y, l.z} : V{f.x, f.y, f.z + 1}; const V e = unit(c); rot[0] = 0; rot[1] = l.x > f.z ? e.x : 0; rot[2] = 0; rot[3] = l.x > f.z ? 0 : e.z; if (l.x <= f.z && f.z < 0) { rot[2] = 1; rot[3] = 0; } }
        t = axes(rot);
    } to(pos, V{x, y, z} + t.out(v3(com))); to(vel, t.z * speed); spin[0] = spin[1] = spin[2] = 0; rest = 0; steer = 0; shifting = 0; reverse = false; boost = 0; limiter = 0; wait = 0; time = 0; travelled = 0;
    for (int i = 0; i < 4; ++i) { auto& w = wheel[i]; const bool b = w.burst, l = w.lost; w = Wheel(); w.burst = b; w.lost = l; w.spin = speed / spec.tyre[i / 2].radius; }
    gear = 1; const auto& g = spec.gearbox; if (!g.ratio.empty()) while (gear < int(g.ratio.size()) && std::fabs(speed) / spec.tyre[1].radius * g.ratio[size_t(gear - 1)] * g.final * 30 / PI > .62 * spec.engine.redline) ++gear;
    rpm = std::max(double(spec.engine.idle), g.ratio.empty() ? 0 : std::fabs(speed) / spec.tyre[1].radius * g.ratio[size_t(gear - 1)] * g.final * 30 / PI);
}
void DriveSim::hurt(const DriveDamage& d) {
    damage = d; for (int i = 0; i < 4; ++i) { wheel[i].burst = d.burst[i]; wheel[i].lost = d.lost[i]; }
    if (d.power <= 0) running = false;
    leakWater = d.cooling < .98 ? .0004 + .03 * std::pow(1 - d.cooling, 2) : 0;
}
void DriveSim::intact() { base[0] = spec.mass; for (int k = 0; k < 3; ++k) { base[1 + k] = spec.com[k]; base[4 + k] = spec.inertia[k]; } }
void DriveSim::wreck(const CrashCar& c) {
    hurt(c.drive); if (!c.model) return; leakOil = c.drive.oil / 5.5; leakFuel = std::max(leakFuel, double(c.drive.fuel) / std::max(20.f, spec.fuel)); const WreckBody b = wreckBody(c); const CrushModel& M = *c.model->crush; if (b.mass <= 0) return;
    base[0] = spec.mass * b.mass / M.mass; for (int k = 0; k < 3; ++k) { base[1 + k] = spec.com[k] + b.com[k] - M.com[k]; base[4 + k] = spec.inertia[k] * b.inertia[k] / std::max(1.f, M.inertia[k]); }
    const V o = v3(com); masses(); to(pos, v3(pos) + axes(rot).out(v3(com) - o));
    // what of it can touch the road: the outermost point in each of 26 directions, and the lowest ones along the car
    std::vector<float> p; for (int x = -1; x <= 1; ++x) for (int y = -1; y <= 1; ++y) for (int z = -1; z <= 1; ++z) { if (!x && !y && !z) continue; const float* best = nullptr; float far = -1e9f; for (auto& h : b.hulls) for (size_t i = 0; i + 2 < h.points.size(); i += 3) { const float* q = &h.points[i]; const float d = float(x) * q[0] + float(y) * q[1] + .4f * float(z) * q[2]; if (d > far) { far = d; best = q; } } if (best) p.insert(p.end(), best, best + 3); }
    skin(p);
}
void DriveSim::repair() { damage = DriveDamage(); touch = whole; intact(); masses(); oil = 1; leakOil = 0; for (auto& w : wheel) { w.burst = w.lost = false; w.brakeHeat = 25; w.heat = 60; } running = true; coolant = 90; water = 1; leakWater = leakFuel = 0; }
void DriveSim::push(const double p[3], const double j[3]) { const Turn t = axes(rot); const V J = v3(j); to(vel, v3(vel) + J * (1 / mass)); const V m = t.in(cross(v3(p) - v3(pos), J)); spin[0] += m.x / inertia[0]; spin[1] += m.y / inertia[1]; spin[2] += m.z / inertia[2]; }
void DriveSim::matrix(float m[12]) const { const Turn t = axes(rot); const V o = v3(pos) - t.out(v3(com)); const V r[3] = {{t.x.x, t.y.x, t.z.x}, {t.x.y, t.y.y, t.z.y}, {t.x.z, t.y.z, t.z.z}}; for (int i = 0; i < 3; ++i) { m[3 * i] = float(r[i].x); m[3 * i + 1] = float(r[i].y); m[3 * i + 2] = float(r[i].z); } m[9] = float(o.x); m[10] = float(o.y); m[11] = float(o.z); }
double DriveSim::speed() const { return dot(v3(vel), axes(rot).z); }
MotionState DriveSim::motion() const {
    MotionState m; for (int i = 0; i < 4; ++i) { m.travel[i] = float(wheel[i].travel); m.steer[i] = float(wheel[i].steer); m.roll[i] = float(wheel[i].turned); m.camber[i] = float(wheel[i].lean); }
    m.steeringWheel = float(steer * spec.steering.ratio); m.speed = float(std::fabs(speed()) * 3.6); m.rpm = float(rpm); m.throttle = float(pressed); m.brake = float(back); m.clutch = float(clutchNow); m.fuel = float(fuel); m.heat = float(coolant); m.gear = reverse ? -1 : gear; return m;
}
void DriveSim::step(double s, const Controls& c, const RoadAt& road) { rest += s; int n = 0; while (rest >= DT - 1e-9 && n++ < 250) { tick(c, road); rest -= DT; } if (rest > DT) rest = 0; }

void DriveSim::tick(const Controls& c, const RoadAt& road) {
    const Turn T = axes(rot); const V P = v3(pos), W = v3(spin); const auto& E = spec.engine; const auto& X = spec.gearbox; const bool electric = E.type == EngineType::Electric;
    const double wb = spec.wheelbase(), unspr = 2 * (spec.unsprung[0] + spec.unsprung[1]), sprung = std::max(200.0, mass - unspr); const V v = v3(vel); const double ahead = dot(v, T.z), pace = std::sqrt(dot(v, v));
    // ---- steering: the driver's hands are not infinitely quick
    { const double quick = 15.0 / spec.steering.ratio, want = clamp(c.steer, -1, 1) * spec.steering.lock * .93; steer += clamp(want - steer, -quick * DT, quick * DT); }
    back = clamp(c.brake, 0, 1); const double hand = clamp(c.hand, 0, 1);

    // ---- wheels on the road
    struct At { V hub, foot, lon, lat, n; double re = .3, lean = 0, tyre = 0, fx = 0, fy = 0, vx = 0, vy = 0, mu = 1; } at[4]; double fs[4], jack[4];
    const double lean0 = steer == 0 ? 0 : std::tan(steer) / wb; double align = 0;
    for (int i = 0; i < 4; ++i) {
        auto& w = wheel[i]; const int a = i / 2; const auto& x = spec.axle[a]; const auto& t = spec.tyre[a]; auto& q = at[i]; const double side = i % 2 ? -1 : 1, stat = .5 * spec.mass * G * (a ? 1 - spec.frontShare() : spec.frontShare());
        // the inner wheel turns more than the outer one
        double st = 0; if (a == 0 && steer != 0) { const double full = std::atan(std::tan(steer) / (1 - side * lean0 * x.half)); st = mix(steer, full, spec.steering.ackermann); }
        w.steer = st + side * -x.toe + damage.toe[i]; w.lean = x.camberGain * w.travel * side * -1 * (1 - .4 * std::fabs(st)) - st * std::sin(x.caster) * .5; const double cam = side * -x.camber + w.lean + damage.camber[i];
        const V hub{side * x.half + damage.shift[i][0], t.radius + damage.shift[i][1] + w.travel, x.z + damage.shift[i][2]}; const V r = hub - v3(com); q.hub = P + T.out(r);
        const double cs = std::cos(w.steer), sn = std::sin(w.steer), cc = std::cos(cam), sc = std::sin(cam); const V axle = T.out({cs * cc, sc, -sn * cc});      // of the wheel, to the left
        Road g; if (road) g = road(q.hub.x, q.hub.z); q.n = unit({g.normal[0], g.normal[1], g.normal[2]}); q.lon = unit(cross(axle, q.n)); q.lat = cross(q.n, q.lon); q.lean = std::asin(clamp(dot(axle, q.n), -1, 1));
        const double radius = w.burst ? t.rim + .035 : t.radius + stat / t.stiffness, high = dot(q.hub - V{q.hub.x, g.height, q.hub.z}, q.n), sink = radius - high; const V up = T.y; const V vh = v + T.out(cross(W, r)) + up * w.rate;
        q.re = w.burst ? radius : std::max(.6 * t.radius, t.radius - .35 * std::max(0.0, sink - stat / t.stiffness)); q.foot = q.hub - q.n * high; to(w.contact, q.foot);
        w.load = w.lost || sink <= 0 ? 0 : std::max(0.0, sink * t.stiffness * (w.burst ? 1.6 : 1) - dot(vh, q.n) * t.damping); if (sink > .5 * t.radius) w.load = std::min(w.load, 60.0 * stat / G * 9); w.onRoad = w.load > 0;
        // slip: the contact patch lags behind by the length the tyre needs to roll
        const V vf = v + T.out(cross(W, T.in(q.foot - P))); q.vx = dot(vf, q.lon); q.vy = dot(vf, q.lat); const double sx = q.vx - w.spin * q.re, sy = q.vy, vr = std::fabs(q.vx), lx = t.relax[0], ly = t.relax[1];
        const double load = w.load / t.load, wide = 1 + .12 * (clamp(load, .2, 3) - 1), kx = t.slip[0] * wide * (g.loose > 0 ? 1 + 1.6 * g.loose : 1), ky = t.slip[1] * wide * (g.loose > 0 ? 1 + 1.2 * g.loose : 1);
        w.u += DT * (-sx - vr / lx * w.u); w.w += DT * (-sy - vr / ly * w.w); if (!w.onRoad) w.u = w.w = 0;
        { const double rx = w.u / lx / kx, ry = w.w / ly / ky, r2 = std::sqrt(rx * rx + ry * ry); if (r2 > 5) { w.u *= 5 / r2; w.w *= 5 / r2; } }
        double sX = w.u / lx, sY = w.w / ly + (w.burst ? 0 : t.camberThrust * .042 * -q.lean); if (vr < 3) { const double k = .5 * (1 + std::cos(PI * vr / 3)) * .050; sX -= k * clamp(sx, -3, 3); sY -= k * clamp(sy, -3, 3); }
        const double rx = sX / kx, ry = sY / ky, rr = std::sqrt(rx * rx + ry * ry); w.slip = sX; w.angle = sY; w.use = rr;
        const double warm = 1 - .07 * (1 - ramp(15, 70, w.heat)) - .16 * ramp(115, 190, w.heat), ground = g.grip * mix(1, t.wet, clamp(g.wet, 0, 1)) * mix(1, t.dirt, clamp(g.loose, 0, 1)) * warm * (w.burst ? .42 : 1);
        q.mu = clamp(1 - t.loadLoss * (load - 1), .55, 1.25) * ground; const double lean = 1 - 1.1 * std::fabs(q.lean) * std::fabs(q.lean);
        if (rr > 1e-9) { q.fx = t.grip[0] * q.mu * w.load * grab(rr, mix(t.slide[0], .95, g.loose)) * rx / rr; q.fy = t.grip[1] * q.mu * lean * w.load * grab(rr, mix(t.slide[1], .97, g.loose)) * ry / rr; }
        w.along = q.fx; w.across = q.fy; if (a == 0) align -= q.fy * (x.trail + .16 * t.radius * std::max(0.0, 1 - .8 * std::fabs(ry))) ;
        const double rub = std::fabs(q.fx * sx) + std::fabs(q.fy * sy); w.heat += DT * (.55 * rub + .02 * w.load * std::fabs(w.spin) * q.re - (18 + 2.2 * pace) * (w.heat - 25)) / 9000;
        // springs
        const double other = wheel[i ^ 1].travel, held = stat - spec.unsprung[a] * G; double f = std::max(0.0, held + x.spring * w.travel) + x.bar * (w.travel - other);
        const double rate = w.rate, slow = clamp(rate, -x.knee, x.knee); f += (rate > 0 ? x.bump : x.rebound) * (slow + x.fast * (rate - slow));
        const double top = a ? x.up : mix(x.up, x.upTurned, clamp(std::fabs(steer) / spec.steering.lock, 0, 1)); if (w.travel > top - .012) { const double d = w.travel - top + .012; f += x.stop * d * (1 + d / .012) + std::max(0.0, rate) * 2500; } if (w.travel < -x.down) f += 2.0 * x.stop * (w.travel + x.down) + std::min(0.0, rate) * 1500;
        fs[i] = w.lost ? 0 : f;
        const double lever = side * x.half; const double tilt = x.anti * com[1] / (wb * .65); jack[i] = w.lost ? 0 : -q.fy * x.rollCentre / lever + (a ? 1 : -1) * q.fx * tilt;
    }
    steerTorque = align / spec.steering.ratio * (1 - spec.steering.assist);

    // ---- engine and drive line
    const int gears = int(X.ratio.size()); const bool single = X.type == GearboxType::Single || electric; if (c.gear < 0 && std::fabs(ahead) < 2) reverse = true; else if (c.gear >= 0 && reverse && ahead > -1) { reverse = false; gear = 1; }
    const double p = spec.frontDrive, Jf = 2 * spec.tyre[0].inertia, Jr = 2 * spec.tyre[1].inertia, mf = .5 * (wheel[0].spin + wheel[1].spin), mr = .5 * (wheel[2].spin + wheel[3].spin), out = p * mf + (1 - p) * mr;
    const double ratio = c.neutral ? 0 : (reverse ? -X.reverse : X.ratio[size_t(clamp(gear, 1, gears) - 1)]) * X.final; const double in = out * ratio, inRpm = in * 30 / PI;
    double want = clamp(c.throttle, 0, 1); pressed = want;
    // which gear
    shifting = std::max(0.0, shifting - DT); wait = std::max(0.0, wait - DT);
    if (!single && !reverse && !c.neutral) {
        int g = gear; if (c.gear > 0) g = std::min(c.gear, gears);
        else if (shifting <= 0 && wait <= 0) {
            const double up = mix(std::max(1.55 * X.down, .36 * X.up), X.up, ramp(.12, .92, want)), down = mix(X.down, .60 * X.up, ramp(.35, .95, want)), next = gear < gears ? X.ratio[size_t(gear)] / X.ratio[size_t(gear - 1)] : 1, prev = gear > 1 ? X.ratio[size_t(gear - 2)] / X.ratio[size_t(gear - 1)] : 1;
            double sliding = 0; for (int i = 0; i < 4; ++i) if ((i < 2 ? p : 1 - p) > 0) sliding = std::max(sliding, wheel[i].use);
            if (gear < gears && inRpm > up && inRpm * next > X.down * .95 && (sliding < 2.2 || inRpm > .995 * X.up)) { g = gear + 1; }
            else if (gear > 1 && inRpm < down * (inRpm * prev < .93 * X.up ? 1 : 0) && inRpm * prev < .93 * X.up) { g = gear - 1; if (back > .3) g = gear - 1; }
        }
        if (g != gear) { shifting = X.shift; wait = X.shift + .35; gear = g; }
    }
    // aids: the engine gives no more than the driven tyres can pass on at their best slip
    double most = 1e9; if (spec.traction && ratio != 0) { double sum = 0; for (int i = 0; i < 4; ++i) if ((i < 2 ? p : 1 - p) > 0 && !wheel[i].lost) { const auto& w = wheel[i]; const double k = spec.tyre[i / 2].slip[0], way = reverse ? -1 : 1; sum += at[i].re * (way * w.along + w.load * 2.2 * clamp(1.02 - way * w.slip / k, -1.5, 1)); } most = std::max(0.0, sum) / std::fabs(ratio) / X.efficiency + E.inertia * std::fabs(ratio) * std::max(0.0, push2[2]) / spec.tyre[p > .5 ? 0 : 1].radius; }
    double go = want; if (std::fabs(ahead) * 3.6 > spec.topSpeed - 2) go *= clamp((spec.topSpeed + 1 - std::fabs(ahead) * 3.6) / 3, 0, 1);
    // stability: a brake on one wheel turns the car back to where the steering points
    double esp[4] = {0, 0, 0, 0}; if (spec.stability && ahead > 6 && !damage.lost[0] && !damage.lost[1]) { const double most = .95 * G * spec.tyre[0].grip[1] / ahead, ask = clamp(ahead * std::tan(steer) / (wb * (1 + ahead * ahead / 1100)), -most, most), e = W.y - ask, dead = .10 + 1.0 / ahead; if (std::fabs(e) > dead) { const double f = clamp((std::fabs(e) - dead) * 6, 0, 1); const bool over = std::fabs(W.y) > std::fabs(ask) && W.y * ask >= 0 ? true : W.y * ask < 0; const int k = over ? (W.y > 0 ? 1 : 0) : (ask > 0 ? 2 : 3); esp[k] = f; go *= 1 - .8 * f; } }
    double te = 0; double we = rpm * PI / 30; const double heatCut = 1 - .7 * ramp(122, 140, coolant), strong = damage.power * heatCut * (fuel > 0 ? 1 : 0) * (.35 + .65 * ramp(.03, .22, oil));
    if (coolant > 150 || fuel <= 0 || oil < .02) running = false;      // boiled, dry, or seized
    double tc = 0, dead = 0;      // torque at the gearbox entry; time without drive
    const double inv = ratio * ratio * (p * p / Jf + (1 - p) * (1 - p) / Jr);
    double free = 0; { double f[2] = {0, 0}; for (int i = 0; i < 4; ++i) f[i / 2] -= at[i].fx * at[i].re; free = ratio * (p * f[0] / Jf + (1 - p) * f[1] / Jr); }
    if (electric) {
        const double r = std::fabs(inRpm), full = E.torque(float(r)); te = running ? full * go * strong - (want < .02 ? E.regenNm * ramp(150, 900, r) * (1 - .0) : 0) * strong : 0; te -= (E.drag[0] + E.drag[1] * r) * clamp(r / 60, 0, 1); tc = std::min(te, most); if (E.limiter && r > E.limiter) tc = std::min(tc, 0.0); rpm = r; clutchNow = 0;
        // the rotor turns with the wheels
        const double j = E.inertia; tc = (tc - j * free) / (1 + j * inv);
    } else {
        const double lag = std::max(.02, double(E.lag)), pressure = go * ramp(.10 * E.redline, .34 * E.redline, rpm); boost += DT * (pressure - boost) / (pressure > boost ? lag : .5 * lag);
        const double drag = E.drag[0] + E.drag[1] * rpm; if (rpm > E.limiter) limiter = .035; limiter = std::max(0.0, limiter - DT); double burn = limiter > 0 || !running ? 0 : go;
        if (shifting > 0 && X.type != GearboxType::Converter) burn *= X.type == GearboxType::DualClutch ? .55 : 0;
        if (running) { const double hold = clamp((E.idle - rpm) / 400, -.05, .28) + drag / std::max(60.0, double(E.torque(float(std::max(rpm, double(E.idle)))))); burn = std::max(burn, clamp(hold, 0, 1) * (rpm < 1.4 * E.idle ? 1 : 0)); }
        te = E.torque(float(std::max(rpm, .6 * E.idle))) * (E.offBoost + (1 - E.offBoost) * boost) * burn * strong - drag * (1 - .7 * burn); if (te > most) te = std::max(most, -drag); throttle = burn; if (!running) te = rpm > 5 ? -drag * 1.5 : 0; if (c.start && !running && damage.power > 0 && fuel > 0 && coolant < 130) { te += 90; if (rpm > .5 * E.idle) running = true; }
        const double J = E.inertia + X.inertia; auto lock = [&](double cap) { const double d = (we - in) / DT + te / J - free; return clamp(d / (1 / J + inv), -cap, cap); };
        double open = 0; if (c.clutch >= 0) open = clamp(c.clutch, 0, 1); const double wake = X.type == GearboxType::Converter ? 0 : 1;
        if (ratio == 0 || (shifting > .3 * X.shift && X.type == GearboxType::Manual)) { tc = 0; dead = 1; }
        else if (c.clutch >= 0) tc = lock(X.clutchNm * (1 - open));
        else if (wake > 0) {      // the car lets the clutch in by itself: it holds the engine where it pulls until the wheels have caught up
            const double go2 = std::max(want, 0.0), launch = std::max(double(E.idle) * 1.15, mix(E.idle * 1.2, std::min(.55 * E.redline, std::max(.30 * double(E.redline), double(X.down) * 1.25)), go2)); const double slipping = inRpm < launch * .98 && inRpm < rpm;
            if (go2 < .03 && inRpm < E.idle * 1.05) { tc = 0; dead = 1; } else if (slipping > 0) tc = clamp((te + (rpm - launch) * (.25 + .0012 * X.clutchNm)) * ramp(0, .20, time + 1), 0, X.clutchNm); else tc = lock(X.clutchNm * (wait > 0 && want < .1 ? .12 : shifting > 0 && X.type == GearboxType::DualClutch ? .8 : 1));
            if (damage.power <= 0) tc = 0;
        } else {      // converter
            const double nu = we > 1 ? clamp(in / we, -1, 1.2) : 1, stallRpm = clamp(X.down * 1.25, 1700, .5 * E.redline) * PI / 30, cap = 1.15 * E.torque(float(stallRpm * 30 / PI)) / (stallRpm * stallRpm); const bool shut = (gear > 1 || inRpm > 1.7 * X.down) && inRpm > 1.15 * E.idle && nu > .80;
            if (shut) tc = lock(X.clutchNm * (wait > 0 && want < .1 ? .12 : shifting > 0 ? .45 : 1)); else { const double pump = cap * we * we * clamp(3.2 * (1 - nu), -.6, 1), mult = nu < .88 ? mix(X.stall, 1, clamp(nu / .88, 0, 1)) : 1; tc = pump; free = 0; dead = -(mult - 1) * pump; }
        }
        we += DT * (te - tc) / J; rpm = std::max(0.0, we * 30 / PI); if (rpm < .35 * E.idle && c.clutch >= 0 && running) running = false; clutchNow = tc == 0 ? 1 : clamp(1 - std::fabs(tc) / X.clutchNm, 0, 1) * (std::fabs(rpm - std::fabs(inRpm)) > 80 ? 1 : 0); if (dead < 0) tc -= dead;
    }
    const double wheelT = tc * ratio * (tc * ratio * out > 0 ? X.efficiency : 1); double drive[4]; for (int i = 0; i < 4; ++i) drive[i] = .5 * wheelT * (i < 2 ? p : 1 - p);
    auto next = [&](int i) { return wheel[i].spin + DT * (drive[i] - at[i].fx * at[i].re) / spec.tyre[i / 2].inertia; };
    if (p > 0 && p < 1) { const auto& d = spec.centre; const double a = .5 * (next(0) + next(1)), b = .5 * (next(2) + next(3)), eq = (a - b) / (DT * (1 / Jf + 1 / Jr)), cap = d.preload + (wheelT > 0 ? d.power : d.coast) * std::fabs(wheelT), l = clamp(eq, -cap, cap); drive[0] -= .5 * l; drive[1] -= .5 * l; drive[2] += .5 * l; drive[3] += .5 * l; }
    for (int a = 0; a < 2; ++a) { const double s = a ? 1 - p : p; if (s <= 0) continue; const auto& d = spec.diff[a]; const int i = 2 * a; const double eq = .5 * spec.tyre[a].inertia * (next(i) - next(i + 1)) / DT, cap = d.preload + (wheelT > 0 ? d.power : d.coast) * std::fabs(wheelT) * s, l = clamp(eq, -cap, cap); drive[i] -= l; drive[i + 1] += l; }
    // ---- brakes, and what is left turns the wheels
    for (int i = 0; i < 4; ++i) {
        auto& w = wheel[i]; const int a = i / 2; const auto& B = spec.brakes; const auto& t = spec.tyre[a]; if (w.lost) { w.spin = 0; continue; }
        const double weak = 1 - .5 * ramp(B.fade, B.fade + 280, w.brakeHeat); double tb = B.torque[a] * back; const double vr = std::fabs(at[i].vx);
        if (B.abs && vr > 1.5 && back > 0) { const double way = sign(at[i].vx), r = -w.slip * way / t.slip[0], can = at[i].re * std::max(0.0, -way * w.along + w.load * 1.6 * clamp(1.08 - r, -1, 1)) / B.torque[a]; w.hold = clamp(w.hold + clamp(can - w.hold, -30 * DT, 12 * DT), .03, 1); tb = std::min(tb, B.torque[a] * w.hold); } else w.hold = 1;
        if (esp[i] > 0) tb = std::max(tb, esp[i] * .55 * B.torque[a]);
        tb = tb * weak + (a ? B.hand * hand : 0);
        const double roll = t.roll * (1 + pace * pace / 4500) * (w.burst ? 9 : 1) * w.load * at[i].re + damage.drag * .25 * mass * G * at[i].re; double s = next(i); const double stop = DT * (tb + roll * std::min(1.0, std::fabs(w.spin) * 2 + (tb > 0 ? 1 : 0))) / t.inertia; const double was = s; s = std::fabs(s) <= stop ? 0 : s - sign(s) * stop;
        w.brakeHeat += DT * (tb * std::fabs(w.spin) - B.cool[a] * (.35 + pace / 28) * (w.brakeHeat - 25)) / B.heat[a]; (void)was; w.spin = s; w.turned = std::remainder(w.turned + DT * s, 2 * PI);
    }

    // ---- all forces on the body, in its own axes about its centre of mass
    V F, M; auto force = [&](V world, V point) { const V f = T.in(world); F = F + f; M = M + cross(T.in(point - P), f); };
    double lift[4];
    for (int i = 0; i < 4; ++i) { const auto& q = at[i]; if (wheel[i].lost) { lift[i] = 0; continue; } force(q.lon * q.fx + q.lat * q.fy + (q.n - T.y * dot(q.n, T.y)) * wheel[i].load, q.foot); lift[i] = fs[i] + jack[i]; const V r = T.in(q.hub - P); const V f{0, lift[i], 0}; F = F + f; M = M + cross(r, f); }
    // the part of the road force that points along the car's own vertical goes through the springs, not straight into the body
    { const auto& A = spec.air; const V wind = T.in(v); const double qd = .5 * AIR * A.area; const double sp = std::sqrt(dot(wind, wind)); const V f{-qd * A.side / A.area * 1.0 * std::fabs(wind.x) * wind.x, 0, -qd * A.drag * sp * wind.z}; F = F + f; M = M + cross(V{0, A.height, 0} - v3(com) + V{0, 0, com[2]}, f); for (int a = 0; a < 2; ++a) { const V l{0, qd * A.lift[a] * wind.z * wind.z, 0}; F = F + l; M = M + cross(V{0, 0, spec.axle[a].z - com[2]}, l); } }
    // the body itself on the road
    bool drags = false; for (size_t k = 0; k + 2 < touch.size() + 12; k += 3) {
        V b; if (k + 2 < touch.size()) b = {touch[k], touch[k + 1], touch[k + 2]}; else { const int i = int((k - touch.size()) / 3); if (i < 0 || i > 3 || !wheel[i].lost) continue; b = {(i % 2 ? -1 : 1) * (spec.axle[i / 2].half - .10), .12, spec.axle[i / 2].z}; }
        const V r = b - v3(com), w = P + T.out(r); if (!road && w.y > .02) continue; Road g; if (road) { if (w.y > pos[1] + .3 && T.y.y > .6) continue; g = road(w.x, w.z); } const V n = unit({g.normal[0], g.normal[1], g.normal[2]}); const double in2 = (g.height - w.y) * n.y; if (in2 <= 0) continue;
        const V vp = v + T.out(cross(W, r)); const double vn = dot(vp, n), fn = std::max(0.0, 260000 * in2 * (1 + in2 * 12) - 9000 * vn * std::min(1.0, in2 / .01)); const V slide = vp - n * vn; const double sl = std::sqrt(dot(slide, slide)), mu = .45; force(n * fn + slide * (-mu * fn / std::max(sl, .15)), w); drags = true;
    }
    (void)drags;
    // ---- move. Along the car's vertical only the sprung mass answers to the springs
    const V down = T.in({0, -G, 0}); V acc{F.x / mass, F.y / sprung, F.z / mass}; push2[0] = acc.x; push2[1] = acc.y; push2[2] = acc.z;
    const V turn{(M.x - (inertia[2] - inertia[1]) * W.y * W.z) / inertia[0], (M.y - (inertia[0] - inertia[2]) * W.z * W.x) / inertia[1], (M.z - (inertia[1] - inertia[0]) * W.x * W.y) / inertia[2]};
    for (int i = 0; i < 4; ++i) {
        auto& w = wheel[i]; if (w.lost) { w.travel = w.rate = 0; continue; } const int a = i / 2; const V r = T.in(at[i].hub - P), here = cross(turn, r); const double mu = spec.unsprung[a];
        const double push = w.load * dot(at[i].n, T.y) - lift[i]; w.rate += DT * (push / mu + down.y - (acc.y + down.y + here.y)); w.travel += DT * w.rate;
        const double far = spec.axle[a].up + .05; if (w.travel > far) { w.travel = far; w.rate = std::min(w.rate, 0.0); } if (w.travel < -spec.axle[a].down - .06) { w.travel = -spec.axle[a].down - .06; w.rate = std::max(w.rate, 0.0); }
    }
    // what the road pushes beyond the end of the travel goes straight into the body
    const V a = T.out(acc) + V{0, -G, 0}; to(vel, v + a * DT); spin[0] += DT * turn.x; spin[1] += DT * turn.y; spin[2] += DT * turn.z; to(pos, P + v3(vel) * DT);
    { const double x = spin[0] * DT, y = spin[1] * DT, z = spin[2] * DT, w = rot[0], qx = rot[1], qy = rot[2], qz = rot[3]; rot[0] = w - .5 * (x * qx + y * qy + z * qz); rot[1] = qx + .5 * (x * w + z * qy - y * qz); rot[2] = qy + .5 * (y * w - z * qx + x * qz); rot[3] = qz + .5 * (z * w + y * qx - x * qy); const double l = 1 / std::sqrt(rot[0] * rot[0] + rot[1] * rot[1] + rot[2] * rot[2] + rot[3] * rot[3]); for (double& q : rot) q *= l; }
    // ---- fuel, water, heat
    { const double made = std::max(0.0, te) * std::max(rpm, double(E.idle)) * PI / 30; double burnt = 0;      // W out of the tank
      if (electric) { burnt = (made / .92 + 500 + (te < 0 ? te * rpm * PI / 30 * .7 : 0)); fuel = clamp(fuel - DT * burnt / (spec.fuel * 3.6e6), 0, 1); }
      else if (running) { const double idle = (E.drag[0] + E.drag[1] * rpm) * rpm * PI / 30; burnt = (made + idle) / (3600 / (E.gramsPerKWh / 1000 * 43.0) ) ; burnt = (made + idle * .9) * E.gramsPerKWh / 1000 * 43.0 / 3.6; fuel = clamp(fuel - DT * (burnt / 32.5e6 / spec.fuel + leakFuel), 0, 1); }
      oil = clamp(oil - DT * leakOil * (running ? 1 : .3), 0, 1); water = clamp(water - DT * leakWater * (coolant > 80 ? 1 : .4), 0, 1); const double wet = ramp(.05, .55, water) * clamp(damage.cooling, 0, 1), open = ramp(82, 96, coolant), take = (spec.cooling[0] + spec.cooling[1] * std::max(0.0, ahead)) * wet * open + 12 + pace; coolant += DT * (burnt * E.heat * .95 - take * (coolant - 25)) / (24000 + 14000 * E.litres + 30000 * water); }
    travelled += pace * DT; time += DT;
}

// ------------------------------------------------------------------ the robot at the wheel
namespace { double sideways(const DriveSim& c) { return c.push2[0] / G; } }
DriveReport driveReport(const DriveSpec& s, bool swerve) {
    DriveReport r; const float man[1][4] = {{s.driver[0], s.driver[1], s.driver[2], s.driver[3]}}; auto straight = [](DriveSim& c, Controls& k) { const Turn t = axes(c.rot); k.steer = float(clamp(-1.2 * std::atan2(t.z.x, t.z.z) - .02 * c.pos[0] - .15 * c.spin[1], -.4, .4)); };
    // ---- standing start, then flat out
    { DriveSpec q = s; q.traction = true; DriveSim c(q); c.load(man, 1); Controls k; k.brake = 1; k.hand = 1; for (int i = 0; i < 60; ++i) c.step(.01, k); k.brake = k.hand = 0; c.time = 0; const V from = v3(c.pos); double t = 0, best = 0, since = 0; const double flat = std::asin(clamp(axes(c.rot).z.y, -1, 1));
      while (t < 150) { k.throttle = 1; straight(c, k); c.step(.01, k); t += .01; const double v = c.speed() * 3.6, d = std::sqrt(dot(v3(c.pos) - from, v3(c.pos) - from));
        if (t < 4) r.squat = std::max(r.squat, float((std::asin(clamp(axes(c.rot).z.y, -1, 1)) - flat) * 180 / PI));
        if (!r.to100 && v >= 100) r.to100 = float(t);
        if (!r.to200 && v >= 200) r.to200 = float(t);
        if (!r.quarter && d >= 402.3) { r.quarter = float(t); r.quarterSpeed = float(v); }
        if (v > best + .05) { best = v; since = t; }
        if (t - since > 6 && r.quarter) break;
      }
      r.top = float(best); }
    // ---- full braking from 100
    { DriveSpec q = s; q.brakes.abs = true; DriveSim c(q); c.load(man, 1); c.place(0, 0, 0, 0, 101 / 3.6); Controls k; for (int i = 0; i < 50; ++i) { k.throttle = float(clamp((101 / 3.6 - c.speed()) * .5, 0, 1)); c.step(.01, k); } while (c.speed() > 100 / 3.6) { k.throttle = 0; c.step(.002, k); } const V from = v3(c.pos); double t = 0, lo = std::asin(clamp(axes(c.rot).z.y, -1, 1)); const double flat = lo;
      while (c.speed() > .05 && t < 12) { k.throttle = 0; k.brake = 1; straight(c, k); c.step(.002, k); t += .002; if (t > .25) lo = std::min(lo, std::asin(clamp(axes(c.rot).z.y, -1, 1))); } r.stop = float(std::sqrt(dot(v3(c.pos) - from, v3(c.pos) - from))); r.dive = float((flat - lo) * 180 / PI); }
    // ---- steady cornering: 80 km/h, the wheel turned slowly further
    { DriveSpec q = s; q.stability = false; DriveSim c(q); c.load(man, 1); const double v = 80 / 3.6; c.place(0, 0, 0, 0, v); Controls k; double t = 0, st = 0, hold = 0, d1 = 0, d5 = 0, g1 = 0, g5 = 0, best = 0, smooth = 0, roll = 0; const double geo = s.wheelbase() / (v * v) * G;
      while (t < 45) { st += .01 * .011; k.steer = float(st / (s.steering.lock * .93)); hold = clamp(hold + (v - c.speed()) * .004, 0, 1); k.throttle = float(clamp(hold + (v - c.speed()) * .25, 0, 1)); c.step(.01, k); t += .01; smooth += .03 * (std::fabs(sideways(c)) - smooth); roll += .03 * (std::fabs(std::asin(clamp(axes(c.rot).x.y, -1, 1))) - roll);
        if (!g1 && smooth >= .15) { g1 = smooth; d1 = st; } if (!g5 && smooth >= .5) { g5 = smooth; d5 = st; r.lean = float(roll * 180 / PI); r.leanPerG = float(roll * 180 / PI / smooth); } best = std::max(best, smooth); if (st > .30 || c.speed() < .72 * v || axes(c.rot).y.y < .5) break; }
      r.corner = float(best); if (g5 > g1) r.understeer = float(((d5 - d1) - geo * (g5 - g1)) / (g5 - g1) * 180 / PI); }
    // ---- a hard swerve and back at 100
    if (swerve) { DriveSim c(s); c.load(man, 1); const double v = 100 / 3.6; c.place(0, 0, 0, 0, v); Controls k; double t = 0; const double hard = s.stability ? .13 : s.wheelbase() * G * s.tyre[0].grip[1] * 1.15 / (v * v); while (t < 6) { const double a = t < .5 ? 0 : t < 1.1 ? 1 : t < 1.9 ? -1 : t < 2.5 ? .7 : 0; const Turn q = axes(c.rot); k.steer = float(a * hard / (s.steering.lock * .93)); if (t > 2.5) k.steer = float(clamp(-1.6 * std::atan2(q.z.x, q.z.z) - .35 * c.spin[1], -.5, .5)); k.throttle = t < .5 ? .25f : 0; c.step(.01, k); t += .01; } const Turn q = axes(c.rot); r.steady = q.y.y > .9 && std::fabs(std::atan2(q.z.x, q.z.z)) < .6; }
    // ---- what it drinks at a steady 100
    { DriveSim c(s); c.load(man, 1); const double v = 100 / 3.6; c.place(0, 0, 0, 0, v); Controls k; double hold = .1, t = 0, f0 = 0, d0 = 0; while (t < 26) { hold = clamp(hold + (v - c.speed()) * .002, 0, 1); k.throttle = float(clamp(hold + (v - c.speed()) * .2, 0, 1)); straight(c, k); if (t < 16.0 + .005) { f0 = c.fuel; d0 = c.travelled; } c.step(.01, k); t += .01; } r.litres = float((f0 - c.fuel) * s.fuel / std::max(1.0, c.travelled - d0) * 1e5); }
    return r;
}

}  // namespace vg
