#include "drive_bench.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
using namespace vg;

const char* const kDriveTestName[DT_COUNT] = {"Kalkış, tam gaz", "Tam fren, 120'den", "Viraj, sınıra kadar", "Slalom, 70 km/s", "Yaylandır", "Kumandalar"};
const char* const kDriveTestKey[DT_COUNT] = {"kalkis", "fren", "viraj", "slalom", "yay", "kumanda"};

DriveBench::~DriveBench() { join(); }
void DriveBench::join() { if (th.joinable()) th.join(); if (working && done) { sheet = std::move(sheetNew); result = resultNew; of = asked; ready = true; } working = done = false; }
void DriveBench::measure(std::shared_ptr<Kit> kit, const Spec& s) {
    if (working) { bool end; { std::lock_guard<std::mutex> g(m); end = done; } if (end) join(); else return; }
    const std::vector<uint8_t> id = saveSpec(s); if (id == of && ready) return; asked = id; working = true; done = false;
    th = std::thread([this, kit, s] { GenOptions g; g.runtimeBody = true; g.lod = 1; DriveSpec a = driveSpec(s, assemble(*kit, s, g)); const DriveReport b = driveReport(a); std::lock_guard<std::mutex> l(m); sheetNew = std::move(a); resultNew = b; done = true; });
}
void DriveBench::start(const VehicleMesh& shown) {
    if (!ready) return; car.reset(new DriveSim(sheet)); rig = Rig(shown); clock = over = 0; hands = Controls(); on = true; side = along = 0;
    car->place(0, 0, 0, 0, test == DT_BRAKE ? 33.4 : test == DT_CORNER ? 16 : test == DT_SLALOM ? 19.4 : 0); for (int i = 0; i < 60; ++i) { Controls c; if (car->speed() < 1) c.brake = 1; car->step(.01, c); }
    if (test == DT_BOUNCE) { double p[3] = {car->pos[0], car->pos[1], car->pos[2] + .5}, q[3] = {0, -car->weight() * 1.15, 0}; car->push(p, q); }
}
void DriveBench::stop(Renderer& r) { if (on) r.poseCar(nullptr, nullptr); on = false; }

void DriveBench::show(Renderer& r, float seconds, RenderSettings& rs) {
    if (!on) return; const double dt = std::min(.05f, std::max(0.f, seconds)); clock += dt; DriveSim& c = *car; const double v = c.speed(), t = clock; Controls& h = hands; const auto to = [&](float& x, double goal, double rate) { x += float(std::clamp(goal - double(x), -rate * dt, rate * dt)); };
    MotionState s; { const std::time_t now = std::time(nullptr); if (const std::tm* q = std::localtime(&now)) s.clock = float(q->tm_hour + q->tm_min / 60.); } bool end = false; const double hold = std::clamp((19.4 - v) * .4 + .12, 0., 1.);      // keeps 70 km/h
    if (test == DT_START) { if (over > 0) { h.throttle = 0; to(h.brake, .55, 3); end = v < .3 && t > over + .5; } else { h.throttle = 1; if (v > 27.9 || t > 25) over = t; } }
    else if (test == DT_BRAKE) { to(h.brake, t > .5 ? 1 : 0, 9); end = v < .2 && t > 1; }
    else if (test == DT_CORNER) { to(h.steer, .16 + .03 * t, .5); h.throttle = float(std::clamp((9 + 1.1 * t - v) * .35 + .1, 0., .8)); if (t > 11) over = t; end = over > 0; }
    else if (test == DT_SLALOM) { h.steer = float(.20 * std::sin(2 * 3.14159265 * t / 1.7) * std::min(1., t)); h.throttle = float(hold); end = t > 12; }
    else if (test == DT_BOUNCE) { h.brake = 1; end = t > 3; }
    if (test == DT_HANDS) {      // nobody drives: every control through its whole way
        const auto wave = [&](double a, double b) { return t < a || t > b ? 0. : .5 - .5 * std::cos(2 * 3.14159265 * (t - a) / (b - a)); }; const double lock = c.spec.steering.lock;
        s = c.motion(); const double w = t < 6 ? std::sin(2 * 3.14159265 * t / 6) : 0; s.steer[0] = float(lock * w * (w > 0 ? 1 : .86)); s.steer[1] = float(lock * w * (w > 0 ? .86 : 1)); s.steeringWheel = float(w * lock * c.spec.steering.ratio); s.throttle = float(wave(6, 7.5)); s.brake = float(wave(7.5, 9)); s.clutch = float(wave(9, 10.5));
        s.rpm = float(c.spec.engine.idle + (c.spec.engine.redline - c.spec.engine.idle) * wave(6, 9)); s.speed = float(260 * wave(7, 12)); s.wipers = float(t > 2 ? .5 - .5 * std::cos(2 * 3.14159265 * (t - 2) / 1.3) : 0); if (t > 12.4) end = true; h.brake = s.brake;
    } else { c.step(dt, h); s = c.motion(); s.wipers = 0; }
    // on the spot: the road runs away under the car, only its lean and its height stay
    float b[12]; c.matrix(b); const double yaw = std::atan2(double(b[2]), double(b[8])), cy = std::cos(yaw), sy = std::sin(yaw); float q[12]; for (int k = 0; k < 3; ++k) { q[k] = float(cy * b[k] - sy * b[6 + k]); q[3 + k] = b[3 + k]; q[6 + k] = float(sy * b[k] + cy * b[6 + k]); } q[9] = q[11] = 0; q[10] = b[10];
    rs.brake = h.brake > .05f; rs.reverse = false; const float k = float(std::min(1., dt * 6)); side += k * (float(c.push2[0] / 9.81) - side); along += k * (float(c.push2[2] / 9.81) - along);
    rig.pose(s); r.poseCar(&rig, q); if (end) { stop(r); rs.brake = false; }
}
std::string DriveBench::line() const {
    if (!on) return ""; char b[160]; const DriveSim& c = *car; if (test == DT_HANDS) return "Direksiyon, silecek, pedal ve ibreler";
    std::snprintf(b, sizeof b, "%.0f km/s, %d. vites, %.0f d/d, yana %.2f g, boyuna %.2f g", std::fabs(c.speed()) * 3.6, c.gear, c.rpm, std::fabs(side), along); return b;
}
