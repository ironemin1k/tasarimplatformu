// hand_shot - pictures of a car drawn on a page (vk_hand), for work on the design:
//   hand_shot kit page.txt|number prefix views [w h] [--env n] [--turn t] [--cam yaw pitch dist x y z] [--fov f] [--lod n] [--doors a] [--night] [--clay] [--zebra] [--backs] [--set id=value]
// views: f r s n b t h g k q (outside), D P A (driver, passenger, back seat), C (--cam), E (--cam from the driver's eye); --many "yaw pitch dist x y z;..." takes a row of --cam pictures; --eyes "left up x up forward fov;..." a row of looks from the seats
#include "../editor/gl_loader.h"
#include "../editor/renderer.h"
#include "../core/vk_hand.h"
#include <chrono>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"
#include "glx_offscreen.h"
#include <cstring>
#include <fstream>
#include <sstream>
using namespace vg;
int main(int argc, char** argv) {
    if (argc < 5) return 2; std::string err, text; const int page = std::atoi(argv[2]); if (page > 0) text = handPageText(page); else { std::ifstream f(argv[2]); std::stringstream b; b << f.rdbuf(); text = b.str(); }
    int W = 1400, H = 700, a = 5, lod = 0; RenderSettings rs; rs.env = 0; float fov = 13, doors = 0, cam[6] = {}; bool night = false, clay = false; std::vector<std::string> sets; std::string eyes, many; if (argc > 6 && argv[5][0] != '-') { W = atoi(argv[5]); H = atoi(argv[6]); a = 7; }
    for (; a < argc; ++a) { std::string o = argv[a]; if (o == "--env") rs.env = atoi(argv[++a]); if (o == "--turn") rs.roadTurn = float(atof(argv[++a])); if (o == "--cam") for (float& q : cam) q = float(atof(argv[++a])); if (o == "--zebra") rs.zebra = true; if (o == "--backs") rs.backs = true; if (o == "--clay") clay = true; if (o == "--set") sets.push_back(argv[++a]); if (o == "--fov") fov = float(atof(argv[++a])); if (o == "--night") night = true; if (o == "--doors") doors = float(atof(argv[++a])); if (o == "--lod") lod = atoi(argv[++a]); if (o == "--many") many = argv[++a]; if (o == "--eyes") eyes = argv[++a]; }
    auto kit = loadKitFile(argv[1], &err); Spec sp; if (!(page > 0 && handSpec(1 + page, sp))) handPaint(text, sp); for (auto& kv : sets) { const size_t e = kv.find('='); for (int q = 0; q < P_COUNT; ++q) if (kv.substr(0, e) == paramInfo(q).id) sp.set(q, float(std::atof(kv.c_str() + e + 1))); }
    GenOptions go; go.lod = lod; auto t0 = std::chrono::steady_clock::now(); err.clear(); VehicleMesh m = buildHand(sp, go, text, &err); if (!err.empty()) std::fprintf(stderr, "%s", err.c_str()); if (m.parts.empty()) return 1;
    std::printf("build %.0f ms, %zu tris, %.3f x %.3f x %.3f m\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), m.triangleCount(), m.bmax[2] - m.bmin[2], m.bmax[0] - m.bmin[0], m.bmax[1]);
    recolourFor(m.materials, sp); if (clay) for (auto& q : m.materials) if (q.role == R_PAINT) { q.base[0] = q.base[1] = q.base[2] = .30f; q.metallic = 0; q.roughness = .45f; q.clearcoat = .35f; q.flags &= ~uint32_t(MF_FLAKES); }
    if (const char* h = getenv("NET_HIDE")) for (auto& q : m.parts) if (q.name.find(h) != std::string::npos) { q.indices.clear(); q.submeshes.clear(); }
    if (getenv("NET_PARTS")) { for (auto* l : {&m.parts, &m.wheel}) for (auto& q : *l) std::printf("  %-20s %zu\n", q.name.c_str(), q.indices.size() / 3); }
    if (!offscreenContext()) return 1; Renderer R; if (!R.init(&err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; } R.setFrames(2); if (night) { rs.env = 2; rs.lightsOn = true; } rs.doors = rs.hood = rs.trunk = doors; R.setVehicle(m); if (!getenv("NO_OPENNESS")) { t0 = std::chrono::steady_clock::now(); TracePose wide; wide.doors = wide.hood = wide.trunk = 1; const CarOpenness a = carOpenness(m), b = doors > 0 ? carOpenness(m, wide) : CarOpenness(); R.setOpenness(a, doors > 0 ? &b : nullptr); std::printf("openness %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); }
    float eye[3] = {.36f, 1.1f, -.4f}; for (auto& k : m.sockets) if (k.name == "SKT_Camera_Driver") std::memcpy(eye, k.pos, 12); const float zm = .5f * (m.bmin[2] + m.bmax[2]), size = (m.bmax[2] - m.bmin[2]) / 4.7f;
    auto shoot = [&](const Camera& c, const std::string& n) { std::vector<unsigned char> px; R.renderToPixels(W, H, c, rs, px); const std::string o = std::string(argv[3]) + n + ".jpg"; stbi_write_jpg(o.c_str(), W, H, 4, px.data(), 90); };
    for (const char* v = argv[4]; *v; ++v) { Camera c; bool ok = true; c.target[0] = 0; c.target[1] = .46f * m.bmax[1]; c.target[2] = zm; c.fov = fov;
        auto look = [&](float dx, float yaw, float tilt, float f2, float dz, float dy) { const float e[3] = {dx * eye[0], eye[1] + dy, eye[2] + dz}, d[3] = {std::sin(yaw) * std::cos(tilt), std::sin(tilt), std::cos(yaw) * std::cos(tilt)}; c.dist = 1.2f; c.yaw = yaw + 3.14159265f; c.pitch = -tilt; c.fov = f2; for (int k = 0; k < 3; ++k) c.target[k] = e[k] + c.dist * d[k]; };
        switch (*v) { case 'f': c.yaw = .72f; c.pitch = .10f; c.dist = 11.4f; break; case 'r': c.yaw = 3.86f; c.pitch = .14f; c.dist = 11.4f; break; case 's': c.yaw = 1.5708f; c.pitch = .01f; c.dist = 12.5f; break;
            case 'n': c.yaw = 0; c.pitch = .04f; c.dist = 9.0f; break; case 'b': c.yaw = 3.1416f; c.pitch = .06f; c.dist = 9.0f; break; case 't': c.yaw = 1.5708f; c.pitch = 1.5f; c.dist = 13.f; break; case 'h': c.yaw = .85f; c.pitch = .55f; c.dist = 11.5f; break; case 'g': c.yaw = 1.15f; c.pitch = .05f; c.dist = 11.8f; break;
            case 'k': c.yaw = .42f; c.pitch = .08f; c.dist = 7.f; c.target[2] = zm + 1.4f; break; case 'q': c.yaw = 4.25f; c.pitch = .22f; c.dist = 11.4f; break; case 'j': c.yaw = 2.75f; c.pitch = .08f; c.dist = 7.f; c.target[2] = zm - 1.4f; break;
            case 'D': look(1, -.10f, -.22f, 68, 0, 0); break; case 'P': look(-1, .35f, -.25f, 70, 0, 0); break; case 'A': look(0, 0, -.25f, 72, -.45f, .02f); break; case 'S': look(-.8f, .9f, -.45f, 66, .30f, .05f); break;
            case 'C': c.yaw = cam[0]; c.pitch = cam[1]; c.dist = cam[2]; for (int k = 0; k < 3; ++k) c.target[k] = cam[3 + k]; break; case 'E': look(1, cam[0], cam[1], fov, cam[5], cam[4]); break; default: ok = false; }
        if (std::strchr("frsnbthgq", *v)) c.dist *= std::max(1.f, size); if (ok) shoot(c, std::string(1, *v)); }
    if (!many.empty()) { std::stringstream s(many); std::string one; int i = 0; while (std::getline(s, one, ';')) { Camera c; c.fov = fov; std::stringstream q(one); q >> c.yaw >> c.pitch >> c.dist >> c.target[0] >> c.target[1] >> c.target[2]; shoot(c, "_" + std::to_string(i++)); } }
    // looks from the seats: degrees left (+) and up (+) of straight ahead, x as a share of the driver's own place, metres up and forward, field of view
    if (!eyes.empty()) { std::stringstream s(eyes); std::string one; int i = 0; while (std::getline(s, one, ';')) { float y = 0, t = 0, x = 1, u = 0, z = 0, f = 60; std::stringstream q(one); q >> y >> t >> x >> u >> z >> f; Camera c; y *= .0174533f; t *= .0174533f; const float e[3] = {x * eye[0], eye[1] + u, eye[2] + z}, d[3] = {std::sin(y) * std::cos(t), std::sin(t), std::cos(y) * std::cos(t)}; c.dist = 1.2f; c.yaw = y + 3.14159265f; c.pitch = -t; c.fov = f; for (int k = 0; k < 3; ++k) c.target[k] = e[k] + c.dist * d[k]; shoot(c, "e" + std::to_string(i++)); } }
}
