// Drives cars of the module with the reference vehicle (vk_drivesim) and checks that they behave like cars of their class.
// Usage: surustest valtorre.vkit [hand | design | random N [first seed] | solver | FILE.vveh] [--json]
#include "../core/vk_drivesim.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <atomic>
#include <mutex>
using namespace vg;

namespace {
std::atomic<int> gBad{0}; std::mutex gSay; bool gJson = false;
struct Band { float to100[2], stop[2], corner[2], leanMost; };
// in the order of CarUse: Comfort, Sport, Super, Classic, OffRoad, Utility, City, Rally. Rear or front drive, 100 to 800 hp
const Band kBand[8] = {{{4.2f, 13}, {33, 44}, {.80f, 1.02f}, 8}, {{3.0f, 9}, {29, 38}, {.92f, 1.15f}, 6}, {{2.4f, 5}, {26, 33}, {1.02f, 1.30f}, 4}, {{5.5f, 15}, {42, 56}, {.70f, .92f}, 10.5f},
    {{5.5f, 16}, {40, 54}, {.68f, .90f}, 13}, {{4.5f, 16}, {36, 48}, {.70f, .95f}, 9}, {{8, 16}, {35, 46}, {.80f, 1.0f}, 8}, {{3.8f, 7}, {31, 41}, {.85f, 1.08f}, 6}};

void one(const char* label, const Spec& s, const Kit& kit) {
    GenOptions g; g.runtimeBody = true; g.lod = 1; const VehicleMesh m = assemble(kit, s, g); const DriveSpec d = driveSpec(s, m); const DriveReport r = driveReport(d); std::string bad; const Band& b = kBand[int(d.use)];
    auto in = [&](const char* what, float v, float lo, float hi) { if (!(v >= lo && v <= hi)) { char t[96]; std::snprintf(t, sizeof t, " %s %.2f (%.2f..%.2f)", what, v, lo, hi); bad += t; } };
    in("0-100", r.to100, b.to100[0], b.to100[1]); in("fren", r.stop, b.stop[0], b.stop[1]); in("viraj", r.corner, b.corner[0], b.corner[1]); in("yatma", r.leanPerG, 1, b.leanMost); in("onden kayma", r.understeer, -1.0f, 3); in("kafa atma", r.dive, .4f, 7);
    in("son hiz", r.top, .80f * d.topSpeed, d.topSpeed + 3); in("yakit", r.litres, d.engine.type == EngineType::Electric ? 10 : 4.5f, d.engine.type == EngineType::Electric ? 27 : 20);
    in("on dingil", d.frontShare(), .36f, .66f); in("on yay yolu", d.axle[0].up, .035f, .14f); in("arka yay yolu", d.axle[1].up, .035f, .14f); in("direksiyon", d.steering.lock, .47f, .66f); in("alin", d.air.area, 1.4f, 3.7f); in("guc", d.engine.power(), .94f * driveBrief(s).kW, 1.03f * driveBrief(s).kW);
    for (size_t i = 1; i < d.gearbox.ratio.size(); ++i) if (!(d.gearbox.ratio[i] < .92f * d.gearbox.ratio[i - 1] && d.gearbox.ratio[i] > .45f * d.gearbox.ratio[i - 1])) { bad += " vites araligi"; break; }
    if (!r.steady) bad += " savruldu";
    std::lock_guard<std::mutex> l(gSay); if (!bad.empty()) ++gBad;
    if (gJson) std::printf("%s", driveText(d).c_str());
    std::printf("%-9s %-10s %4.0f kg %-11s %3.0f kW %-15s 0-100 %5.2f  0-200 %5.1f  402 m %5.2f @ %3.0f  son %3.0f  fren %4.1f m  viraj %.2f g  yatma %.1f  onden %+.1f  %4.1f/100km %s%s\n", label, d.name.c_str(), d.mass, engineTypeName(d.engine.type), d.engine.power(), drivenName(d.driven), r.to100, r.to200, r.quarter, r.quarterSpeed, r.top, r.stop, r.corner, r.leanPerG, r.understeer, r.litres, bad.empty() ? "" : "  HATA:", bad.c_str()); std::fflush(stdout);
}
thread_local std::string gSaid;      // the cars are driven side by side, each tells its story in one piece
void check(bool ok, const char* what) { gSaid += ok ? "  tamam " : "  HATA  "; gSaid += what; gSaid += "\n"; if (!ok) ++gBad; }
double tilt(const DriveSim& c) { return 1 - 2 * (c.rot[1] * c.rot[1] + c.rot[3] * c.rot[3]); }      // 1 upright, -1 on the roof
double heading(const DriveSim& c) { return std::atan2(2 * (c.rot[1] * c.rot[3] + c.rot[0] * c.rot[2]), 1 - 2 * (c.rot[1] * c.rot[1] + c.rot[2] * c.rot[2])); }
bool sound(const DriveSim& c) { for (double v : c.pos) if (!std::isfinite(v)) return false; for (double v : c.vel) if (!std::isfinite(v) || std::fabs(v) > 200) return false; for (double v : c.spin) if (!std::isfinite(v) || std::fabs(v) > 60) return false; return std::isfinite(c.rpm) && c.rpm < 25000; }

void solver(const DriveSpec& d, const VehicleMesh& mesh) {
    gSaid += d.name + "\n"; Controls k;
    { DriveSim c(d); k = Controls(); k.brake = 1; const double y = c.pos[1], z = c.pos[2]; for (int i = 0; i < 1000; ++i) c.step(.01, k); check(std::fabs(c.pos[1] - y) < .006 && std::hypot(c.pos[0], c.pos[2] - z) < .01 && std::fabs(c.speed()) < 1e-3, "on saniye frende: yerinden oynamaz"); }
    { DriveSim c(d); const double a = .20; const RoadAt hill = [a](double, double z) { Road r; r.height = z * std::tan(a); r.normal[1] = float(std::cos(a)); r.normal[2] = float(-std::sin(a)); return r; }; c.place(0, 0, 0, 0, 0, hill); k = Controls(); k.brake = 1; for (int i = 0; i < 200; ++i) c.step(.01, k, hill); const double z = c.pos[2]; for (int i = 0; i < 800; ++i) c.step(.01, k, hill); check(std::fabs(c.pos[2] - z) < .02, "yuzde 20 yokusta frenle durur"); k.brake = 0; k.throttle = .5f; for (int i = 0; i < 700; ++i) { double most = 0; for (auto& w : c.wheel) most = std::max(most, w.slip); k.throttle += (d.traction || most < .10 ? 1.f - k.throttle : .40f - k.throttle) * .05f; c.step(.01, k, hill); } /* without traction control the driver's foot has to do it */ check(c.speed() > 6, "ayni yokusu tirmanir"); }
    { DriveSim a(d), b(d); a.place(0, 0, 0, 0, 20); b.place(0, 0, 0, 0, 20); k = Controls(); double off = 0; for (int i = 0; i < 500; ++i) { k.throttle = .4f; k.steer = float(.12 * std::sin(i * .02)); a.step(.01, k); k.steer = -k.steer; b.step(.01, k); off = std::max(off, std::fabs(a.pos[0] + b.pos[0]) + std::fabs(a.pos[2] - b.pos[2])); } check(off < .02, "sola ne yaparsa saga da onu yapar"); }
    { DriveSim a(d), b(d); k = Controls(); for (int i = 0; i < 600; ++i) { k.throttle = i < 300 ? 1.f : 0.f; k.brake = i > 400 ? .7f : 0.f; k.steer = float(.2 * std::sin(i * .03)); a.step(.0123, k); b.step(.0123, k); } check(!std::memcmp(a.pos, b.pos, sizeof a.pos) && !std::memcmp(a.rot, b.rot, sizeof a.rot) && a.rpm == b.rpm, "ayni komut iki kez bit bit ayni surus"); }
    { DriveSim a(d), b(d); k = Controls(); k.throttle = .6f; for (int i = 0; i < 300; ++i) a.step(1. / 60, k); for (int i = 0; i < 600; ++i) b.step(1. / 120, k); check(std::fabs(a.pos[2] - b.pos[2]) < .02, "60 ve 120 karede ayni yol"); }
    { DriveSim c(d); c.place(0, 0, 0, 0, 25); const RoadAt rough = [](double x, double z) { Road r; const double u = std::fmod(std::fabs(z), 12.0); r.height = u < .6 ? .07 * std::sin(3.14159265 * u / .6) : .006 * std::sin(z * 5 + x * 3); return r; }; k = Controls(); k.throttle = .4f; double low = 9, most = 0; bool ok = true; for (int i = 0; i < 1500; ++i) { c.step(.01, k, rough); low = std::min(low, tilt(c)); for (auto& w : c.wheel) most = std::max(most, w.travel); ok = ok && sound(c); } check(ok && low > .97 && most > .02, "90 km/s ile 7 cm'lik tumseklerden gecer"); }
    { DriveSim c(d); c.place(0, 1.2, 0, 0, 18); k = Controls(); bool ok = true; for (int i = 0; i < 400; ++i) { c.step(.01, k); ok = ok && sound(c); } check(ok && tilt(c) > .97 && c.pos[1] > .2 && c.pos[1] < 1.1, "1,2 metreden tekerlerinin ustune duser"); }
    { DriveSim c(d); c.place(0, .9, 0, 0, 12); c.spin[2] = 7; k = Controls(); k.brake = 1; bool ok = true; double least = 1, floor = 9; for (int i = 0; i < 800; ++i) { c.step(.01, k); ok = ok && sound(c); least = std::min(least, tilt(c)); floor = std::min(floor, c.pos[1]); } check(ok && least < 0 && floor > .12 && std::fabs(c.speed()) < .5, "takla atar, yere gomulmeden durur"); }
    { DriveSim c(d); k = Controls(); k.gear = -1; k.throttle = .5f; for (int i = 0; i < 400; ++i) c.step(.01, k); check(c.speed() < -1.5, "geri gider"); k.gear = 0; k.throttle = 0; k.brake = 1; for (int i = 0; i < 300; ++i) c.step(.01, k); k.brake = 0; k.throttle = .6f; for (int i = 0; i < 400; ++i) c.step(.01, k); check(c.speed() > 3, "durup yeniden ileri gider"); }
    if (d.engine.type != EngineType::Electric) { DriveSim c(d); k = Controls(); k.gear = 1; k.clutch = 0; k.brake = 1; for (int i = 0; i < 200; ++i) c.step(.01, k); const bool stalled = !c.running; k.clutch = 1; k.start = true; for (int i = 0; i < 150; ++i) c.step(.01, k); check(stalled && c.running && c.rpm > .7 * d.engine.idle, "debriyajsiz fren motoru stop ettirir, mars calistirir"); }
    // ---- damage
    { DriveDamage h; h.burst[0] = true; DriveSim c(d); c.hurt(h); c.place(0, 0, 0, 0, 25); k = Controls(); for (int i = 0; i < 300; ++i) c.step(.01, k); check(heading(c) > .03 && sound(c), "sol on lastik patlarsa araba sola ceker"); }
    { DriveDamage h; h.toe[0] = h.toe[1] = -.03f; DriveSim c(d); c.hurt(h); c.place(0, 0, 0, 0, 25); k = Controls(); for (int i = 0; i < 200; ++i) c.step(.01, k); check(heading(c) < -.05, "saga egilen on tekerler saga goturur"); }
    { DriveDamage h; h.lost[1] = true; DriveSim c(d); c.hurt(h); c.place(0, 0, 0, 0, 20); k = Controls(); for (int i = 0; i < 800; ++i) c.step(.01, k); check(sound(c) && c.speed() < 14 && c.pos[1] < d.com[1] - .02, "on tekeri kopan araba kosesinin ustunde surunur"); }
    if (d.engine.type != EngineType::Electric) { DriveDamage h; h.cooling = 0; DriveSim c(d); c.hurt(h); c.place(0, 0, 0, 0, 30); k = Controls(); k.throttle = .5f; double t = 0; while (t < 400 && c.coolant < 125) { c.step(.05, k); t += .05; }  check(t > 15 && t < 300, "radyatoru delinen motor birkac dakikada hararet yapar"); DriveSim n(d); n.place(0, 0, 0, 0, 30); for (int i = 0; i < 2400; ++i) n.step(.05, k); check(n.coolant < 112 && n.coolant > 75, "saglam motor iki dakika sonra normal sicaklikta"); }
    if (d.engine.type != EngineType::Electric) { DriveDamage h; h.oil = .035f; CrashCar none; none.drive = h; DriveSim c(d); c.hurt(h); c.leakOil = h.oil / 5.5; c.place(0, 0, 0, 0, 20); k = Controls(); k.throttle = .3f; double t = 0; while (t < 400 && c.running) { c.step(.05, k); t += .05; } check(t > 60 && t < 260, "karteri delinen motor dakikalar icinde sikisir"); }
    { const auto model = CrashModel::build(mesh); CrashCar w(model); Impact h; Obstacle o; o.pos[2] = model->crush->frame.front + .02f; o.axis[2][2] = -1; o.axis[0][0] = -1; h.obstacles.push_back(o); h.velocity[2] = 17; w.hit(h); DriveSim c(d); const double z = c.centre()[2], m = c.weight(); c.wreck(w); c.place(0, 0, 0, 0, 10); k = Controls(); k.throttle = .5f; for (int i = 0; i < 800; ++i) c.step(.01, k); check(sound(c) && c.centre()[2] < z && c.weight() <= m + .01 && std::fabs(c.pos[1]) < 1.5, "duvara vurmus araba kendi kutlesi ve govdesiyle yolda kalir"); c.repair(); check(std::fabs(c.centre()[2] - z) < .003 && m - c.weight() < 1, "onarinca eskisi gibi, yaktigi yakit disinda"); }
    { DriveDamage h; h.power = 0; DriveSim c(d); c.hurt(h); c.place(0, 0, 0, 0, 10); k = Controls(); k.throttle = 1; for (int i = 0; i < 300; ++i) c.step(.01, k); check(c.speed() < 10, "olu motor itmez"); }
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    std::string err; auto kit = loadKitFile(argv[1], &err); if (!kit) { std::fprintf(stderr, "%s\n", err.c_str()); return 2; }
    const std::string what = argc > 2 ? argv[2] : "solver"; for (int i = 2; i < argc; ++i) if (!std::strcmp(argv[i], "--json")) gJson = true;
    std::vector<std::pair<std::string, Spec>> list; Spec s;
    if (what == "hand") for (int i = 1; i < handCount(); ++i) { s = Spec(); handSpec(i, s); list.push_back({handNames()[i], s}); }
    else if (what == "design") for (int i = 0; i < designCount(); ++i) list.push_back({designName(i), designSpec(*kit, i)});
    else if (what == "random") { const int n = argc > 3 ? std::atoi(argv[3]) : 12, first = argc > 4 ? std::atoi(argv[4]) : 4100; for (int i = 0; i < n; ++i) list.push_back({"#" + std::to_string(first + i), randomSpec(*kit, uint32_t(first + i))}); }
    else if (what == "solver") { std::vector<std::thread> T; std::atomic<int> next{0}; static const int cars[] = {2, 4, 6, 9, 14, 15}; for (int k = 0; k < 4; ++k) T.emplace_back([&] { for (int i; (i = next++) < 6;) { Spec q; handSpec(cars[i], q); GenOptions g; g.runtimeBody = true; g.lod = 1; const VehicleMesh m = assemble(*kit, q, g); gSaid.clear(); solver(driveSpec(q, m), m); std::lock_guard<std::mutex> l(gSay); std::printf("%s", gSaid.c_str()); } }); for (auto& t : T) t.join(); }
    else { if (!loadSpecFile(what.c_str(), s, &err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 2; } list.push_back({s.name, s}); }
    std::atomic<size_t> next{0}; std::vector<std::thread> team; const unsigned n = std::max(1u, std::min(4u, std::thread::hardware_concurrency()));
    for (unsigned t = 0; t < n; ++t) team.emplace_back([&] { for (size_t i; (i = next++) < list.size();) one(list[i].first.c_str(), list[i].second, *kit); });
    for (auto& t : team) t.join();
    std::printf(gBad ? "%d hata\n" : "temiz\n", gBad.load()); return gBad ? 1 : 0;
}
