// crash_shot - pictures of a wrecked car:
//   crash_shot kit car.vveh prefix test[:kmh[:angle[:place]]][,...] "yaw pitch dist x y z[ fov];..." [w h] [--env n] [--turn t] [--lod n] [--seed n] [--no-debris] [--time s] [--film frames] [--strength k] [--hide part[:material]]
// tests: see kCrashTestKey (on yarim direk yandirek yan arka tavan), or "saglam" for the car before the impact. Prints what the impact did and what it cost.
#include "../editor/gl_loader.h"
#include "../editor/renderer.h"
#include "../editor/wreck_play.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"
#include "glx_offscreen.h"
#include <chrono>
#include <cstring>
#include <sstream>
using namespace vg;
static double now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
int main(int argc, char** argv) {
    if (argc < 6) return 2; int W = 1280, H = 720, a = 6, lod = 0, seed = 1, film = 0; float play = 4, strength = 1; bool debris = true; std::string hide; RenderSettings rs; rs.env = 4;
    if (argc > 7 && argv[6][0] != '-') { W = atoi(argv[6]); H = atoi(argv[7]); a = 8; }
    for (; a < argc; ++a) { const std::string o = argv[a]; if (o == "--env") rs.env = atoi(argv[++a]); if (o == "--turn") rs.roadTurn = float(atof(argv[++a])); if (o == "--lod") lod = atoi(argv[++a]); if (o == "--seed") seed = atoi(argv[++a]); if (o == "--no-debris") debris = false; if (o == "--time") play = float(atof(argv[++a])); if (o == "--film") film = atoi(argv[++a]); if (o == "--strength") strength = float(atof(argv[++a])); if (o == "--hide") hide = argv[++a]; }
    std::string err; auto kit = loadKitFile(argv[1], &err); Spec s; if (!kit || !loadSpecFile(argv[2], s, &err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
    GenOptions g; g.runtimeBody = true; g.lod = lod; const VehicleMesh m = assemble(*kit, s, g); g.lod = 1; const VehicleMesh base = lod == 1 ? m : assemble(*kit, s, g); CrushOptions co; co.strength = strength; double t0 = now(); auto model = CrashModel::build(base, co); std::printf("%s: model %.0f ms, %.0f kg, %zu nodes, %zu beams, %zu pieces\n", argv[2], now() - t0, model->crush->mass, model->crush->solid, model->crush->beams.size(), model->pieces.size());
    CrashCar car(model); car.seed = uint32_t(seed); std::vector<CrashEvent> all; Impact last; std::stringstream ts(argv[4]); std::string one; static const char* const kind[] = {"joint", "loose", "OFF", "cracked", "broken", "lamp", "tyre", "radiator", "engine", "split", "lens", "torn", "airbag", "oil", "fuel"};
    while (std::getline(ts, one, ',')) {
        const size_t c = one.find(':'); float kmh = 50, angle = 0, place = 0; if (c != std::string::npos) std::sscanf(one.c_str() + c + 1, "%f:%f:%f", &kmh, &angle, &place); int k = -1; for (int i = 0; i < CT_COUNT; ++i) if (one.substr(0, c) == kCrashTestKey[i]) k = i; if (k < 0) continue;
        last = crashTest(*model->crush, k, kmh, angle, place); auto ev = car.hit(last); std::printf("%s %.0f km/h: crush %.0f ms, %d steps, dent %.2f m, peak %.0f g, %.0f kJ\n ", one.substr(0, c).c_str(), kmh, car.last.ms, car.last.steps, car.last.depth, car.last.peakG, car.last.energy * .001f);
        for (auto& e : ev) if (e.kind != CrashEventKind::JointBroken) std::printf(" %s:%s", kind[int(e.kind)], e.pane >= 0 ? (model->panes[size_t(e.pane)].part + "/" + std::to_string(e.pane)).c_str() : e.piece >= 0 ? model->pieces[size_t(e.piece)].name.c_str() : "-"); std::printf("\n "); static const char* const how[] = {"", "cracked", "smashed", "pushed in", "crooked", "on its wires", "corner out", "leaning", "dragging", "split", "ajar", "flung open", "hinge torn", "peeled", "dangling", "folded back", "gone"}; for (size_t p = 1; p < car.pieces.size(); ++p) if (int(car.pieces[p].harm) && car.pieces[p].harm != Harm::Gone) std::printf(" [%s: %s]", model->pieces[p].name.c_str(), how[int(car.pieces[p].harm)]); std::printf("\n"); all.insert(all.end(), ev.begin(), ev.end());
    }
    WreckOptions wo; wo.debris = debris; const CrashMesh w = wreckMesh(car, m, lod, wo); size_t off = 0; for (auto& q : w.off) for (auto& p : q.parts) off += p.indices.size() / 3;
    std::printf("mesh LOD%d %.0f ms: %zu -> %zu triangles, %zu in %zu pieces beside it; power %.2f cooling %.2f pull %.3f drag %.3f\n", lod, w.ms, m.triangleCount(), w.car.triangleCount(), off, w.off.size(), car.drive.power, car.drive.cooling, car.drive.pull, car.drive.drag);
    if (!offscreenContext()) return 1; Renderer R; if (!R.init(&err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; } R.setFrames(2);
    CrashMesh shown = w; if (!hide.empty()) { const size_t c = hide.find(':'); for (auto& p : shown.car.parts) if (p.name.find(hide.substr(0, c)) == 0) for (auto& q : p.submeshes) if (c == std::string::npos || shown.car.materials[size_t(q.material)].name == hide.substr(c + 1)) q.indexCount = 0; }
    WreckPlay P; if (car.crush.hits == 0) R.setVehicle(m); else { P.start(w, car, all, last); if (!film) for (float t = 0; t < play && P.step(1 / 60.f); t += 1 / 60.f) {} R.setWreck(shown); R.poseWreck(P.body, P.off, P.sway.pose); R.moveLitter(P.litter); }
    std::stringstream cs(argv[5]); int i = 0; while (std::getline(cs, one, ';')) { Camera c; c.fov = 22; std::stringstream q(one); q >> c.yaw >> c.pitch >> c.dist >> c.target[0] >> c.target[1] >> c.target[2]; float f; if (q >> f) c.fov = f; std::vector<unsigned char> px; if (film && car.crush.hits) { char n[32]; for (int f = 0; f < film; ++f) { R.renderToPixels(W, H, c, rs, px); std::snprintf(n, sizeof(n), "%03d.jpg", f); stbi_write_jpg((std::string(argv[3]) + n).c_str(), W, H, 4, px.data(), 91); if (f == film / 2) P.shake(); for (int q = 0; q < 4; ++q) P.step(1 / 60.f); R.poseWreck(P.body, P.off, P.sway.pose); R.moveLitter(P.litter); } break; }      // 15 pictures a second of the first view, a push halfway
        R.renderToPixels(W, H, c, rs, px); stbi_write_jpg((std::string(argv[3]) + std::to_string(i++) + ".jpg").c_str(), W, H, 4, px.data(), 91); }
}
