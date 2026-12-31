// path_view.cpp - see path_view.h
#include "path_view.h"
#include "gl_loader.h"
#include <chrono>
#include <cmath>
#include <cstring>
using namespace vg;

namespace {
double clockNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
bool samePose(const TracePose& a, const TracePose& b) { return a.doors == b.doors && a.hood == b.hood && a.trunk == b.trunk && a.steer == b.steer && a.spin == b.spin && a.lights == b.lights && a.brake == b.brake && a.reverse == b.reverse && a.hazards == b.hazards && a.life.dust == b.life.dust; }
}  // namespace

PathView::Job PathView::jobOf(const Camera& cam, const RenderSettings& rs, int w, int h) {
    Job j; j.w = w; j.h = h; j.env = rs.env; j.turn = rs.roadTurn; j.exposure = rs.exposure;
    j.pose.doors = rs.doors; j.pose.hood = rs.hood; j.pose.trunk = rs.trunk; j.pose.steer = rs.wheelSteer; j.pose.spin = rs.wheelSpin; j.pose.lights = rs.lightsOn; j.pose.brake = rs.brake; j.pose.reverse = rs.reverse; j.pose.hazards = rs.hazards; j.pose.life = livedIn(rs.life);
    const float d[3] = {std::cos(cam.pitch) * std::sin(cam.yaw), std::sin(cam.pitch), std::cos(cam.pitch) * std::cos(cam.yaw)};
    for (int i = 0; i < 3; ++i) { j.view.target[i] = cam.target[i]; j.view.eye[i] = cam.target[i] + cam.dist * d[i]; }
    j.view.eye[1] = std::max(j.view.eye[1], .04f); j.view.fov = cam.fov; j.view.shiftX = cam.shiftX; return j;
}
bool PathView::same(const Job& a, const Job& b) {
    if (a.stamp != b.stamp || a.env != b.env || a.w != b.w || a.h != b.h || a.turn != b.turn || a.exposure != b.exposure || !samePose(a.pose, b.pose) || std::fabs(a.view.fov - b.view.fov) > 1e-3f || std::fabs(a.view.shiftX - b.view.shiftX) > 1e-4f) return false;
    for (int i = 0; i < 3; ++i) if (std::fabs(a.view.eye[i] - b.view.eye[i]) > 4e-4f || std::fabs(a.view.target[i] - b.view.target[i]) > 4e-4f) return false; return true;
}
void PathView::place(const Job& j) {
    if (inTree != j.stamp || !samePose(inPose, j.pose)) { if (j.car) tracer.setCar(*j.car, j.pose); inTree = j.stamp; inPose = j.pose; }
    if (inEnv != j.env || inTurn != j.turn) { TraceSky s; if (j.env == 1 || j.env >= 3) s = roadSky(j.turn); if (!s.w) { s = studioSky(); if (j.env == 2) { for (float& g : s.gain) g *= .06f; s.exposure *= 2.2f; } } tracer.setSky(std::move(s)); inEnv = j.env; inTurn = j.turn; }
}
void PathView::want(const VehicleMesh& car, uint64_t stamp, const Camera& cam, const RenderSettings& rs, int w, int h) {
    if (!on || w < 16 || h < 16 || car.parts.empty()) return; Job j = jobOf(cam, rs, w, h); j.stamp = stamp;
    { std::lock_guard<std::mutex> l(m); if (have && same(j, goal)) return; j.car = have && goal.stamp == stamp ? goal.car : nullptr; }
    if (!j.car) j.car = std::make_shared<VehicleMesh>(car);
    { std::lock_guard<std::mutex> l(m); goal = std::move(j); have = true; fresh = true; ready = false; shown = 0; changed = clockNow(); } cut = true;
    if (!th_.joinable()) { quit = false; th_ = std::thread([this] { run(); }); } cv.notify_all();
}
void PathView::run() {
    for (;;) {
        Job j; { std::unique_lock<std::mutex> l(m); cv.wait(l, [&] { return quit || fresh; }); if (quit) return; const double since = clockNow() - changed; if (since < .12) { cv.wait_for(l, std::chrono::duration<double>(.12 - since)); continue; } j = goal; fresh = false; cut = false; }      // a camera on the move is left to the quick picture
        std::lock_guard<std::mutex> busy(work); place(j); tracer.threads = std::max(1, int(std::thread::hardware_concurrency()) - 1); tracer.begin(j.w, j.h, j.view); int next = 2; std::vector<uint8_t> o;
        while (tracer.samples() < most) { if (!tracer.pass(&cut) || cut) break; const int n = tracer.samples(); if (n < next && n < most) continue; next = n < 16 ? n * 2 : n + 16; tracer.picture(o, j.exposure, true); std::lock_guard<std::mutex> l(m); if (fresh || quit) break; px.swap(o); pw = j.w; ph = j.h; pn = n; ready = true; }
    }
}
bool PathView::show() {
    if (!on) return false; std::lock_guard<std::mutex> l(m);
    if (ready && !px.empty()) { if (!tex) { glGenTextures(1, &tex); } glBindTexture(GL_TEXTURE_2D, tex); glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, pw, ph, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); tw = pw; th = ph; shown = pn; ready = false; }
    return shown > 0 && !fresh;
}
void PathView::still(const VehicleMesh& car, uint64_t stamp, const Camera& cam, const RenderSettings& rs, int w, int h, int passes, std::vector<uint8_t>& rgba) {
    cut = true; std::lock_guard<std::mutex> busy(work); Job j = jobOf(cam, rs, w, h); j.stamp = stamp; j.car = std::shared_ptr<const VehicleMesh>(&car, [](const VehicleMesh*) {}); place(j); tracer.threads = 0; tracer.begin(w, h, j.view); for (int i = 0; i < passes; ++i) tracer.pass(); tracer.picture(rgba, j.exposure, true);
    std::lock_guard<std::mutex> l(m); if (have) { fresh = true; shown = 0; } cv.notify_all();
}
void PathView::stop() { { std::lock_guard<std::mutex> l(m); quit = true; } cut = true; cv.notify_all(); if (th_.joinable()) th_.join(); }
void PathView::drop() { std::lock_guard<std::mutex> l(m); shown = 0; ready = false; }
