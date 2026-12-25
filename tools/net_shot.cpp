// net_shot - development pictures of a hand drawn car (vk_net): net_shot kit text prefix views [w h] [--env n] [--zebra] [--backs]
#include "../editor/gl_loader.h"
#include "../editor/renderer.h"
#include "../core/vk_net.h"
#include "../core/vk_levriero.h"
#include <chrono>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"
#include "glx_offscreen.h"
#include <fstream>
#include <sstream>
#include <cstring>
using namespace vg; using namespace vg::net;
int main(int argc, char** argv) {
    std::ifstream f(argv[2]); std::stringstream b; b << f.rdbuf(); Draft D; std::string err; if (!readDraft(b.str(), D, &err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
    int W = 1400, H = 700; RenderSettings rs; rs.env = 0; float fov = 13; std::vector<std::string> sets; bool night = false; float doors = 0; bool zebra = false, dev = getenv("NET_BOX"); int a = 5, lod = 0; float cam[6] = {}; if (argc > 6 && argv[5][0] != '-') { W = atoi(argv[5]); H = atoi(argv[6]); a = 7; }
    for (; a < argc; ++a) { std::string o = argv[a]; if (o == "--env") rs.env = atoi(argv[++a]); if (o == "--cam") for (float& q : cam) q = float(atof(argv[++a])); if (o == "--zebra") zebra = true; if (o == "--backs") rs.backs = true; if (o == "--set") sets.push_back(argv[++a]); if (o == "--fov") fov = float(atof(argv[++a])); if (o == "--night") night = true; if (o == "--doors") doors = float(atof(argv[++a])); if (o == "--lod") lod = atoi(argv[++a]); }
    auto kit = loadKitFile(argv[1], &err);      // brings the scanned materials
    Spec sp; handSpec(1, sp); GenOptions go; go.lod = lod; auto t0 = std::chrono::steady_clock::now(); std::string text = b.str(); VehicleMesh m = buildLevriero(sp, go, &text, &err); if (m.parts.empty()) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
    std::printf("build %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    // colours by the recipe: --set id=value as in the editor
    for (auto& kv : sets) { const size_t e = kv.find('='); for (int q = 0; q < P_COUNT; ++q) if (kv.substr(0, e) == paramInfo(q).id) sp.set(q, float(std::atof(kv.c_str() + e + 1))); }
    recolourFor(m.materials, sp);
    Part p; p.name = "Dev"; int dark = 0; for (size_t i = 0; i < m.materials.size(); ++i) { if (m.materials[i].name == "Panel_Gap") dark = int(i); }
    if (const char* h = getenv("NET_HIDE")) for (auto& q : m.parts) if (q.name.find(h) != std::string::npos) { q.indices.clear(); q.submeshes.clear(); }
    if (getenv("NET_PARTS")) for (auto& q : m.parts) std::printf("  %-20s %zu\n", q.name.c_str(), q.indices.size() / 3);
    if (dev) { Skin s; double z[2] = {1.9, -2.0}; s.P = {{-.6, .2, z[0]}, {.6, .2, z[0]}, {.6, .2, z[1]}, {-.6, .2, z[1]}, {-.6, .58, z[0]}, {.6, .58, z[0]}, {.6, .58, z[1]}, {-.6, .58, z[1]}}; s.N.assign(8, {0, -1, 0}); s.F = {{0, 1, 2}, {0, 2, 3}, {4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4}, {2, 3, 7}, {2, 7, 6}}; put(p, s, dark); }
    if (dev) m.parts.push_back(p);
    std::printf("%zu tris\n", m.triangleCount());
    if (!offscreenContext()) return 1; Renderer R; if (!R.init(&err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; } R.setFrames(2); if (zebra) rs.zebra = true; if (night) { rs.env = 2; rs.lightsOn = true; } rs.doors = rs.hood = rs.trunk = doors; R.setVehicle(m);
    for (const char* v = argv[4]; *v; ++v) { Camera c; bool ok = true; c.target[0] = 0; c.target[1] = .55f; c.target[2] = 0; c.fov = fov;
        switch (*v) { case 'f': c.yaw = .72f; c.pitch = .10f; c.dist = 11.4f; break; case 'r': c.yaw = 3.86f; c.pitch = .14f; c.dist = 11.4f; break; case 's': c.yaw = 1.5708f; c.pitch = .01f; c.dist = 12.5f; c.target[1] = .62f; break;
            case 'n': c.yaw = 0; c.pitch = .04f; c.dist = 9.0f; break; case 'b': c.yaw = 3.1416f; c.pitch = .06f; c.dist = 9.0f; break; case 't': c.yaw = 1.5708f; c.pitch = 1.5f; c.dist = 13.f; break; case 'h': c.yaw = .85f; c.pitch = .55f; c.dist = 11.5f; break; case 'g': c.yaw = 1.15f; c.pitch = .05f; c.dist = 11.8f; break; case 'k': c.yaw = .42f; c.pitch = .08f; c.dist = 7.f; c.target[2] = 1.4f; break; case 'q': c.yaw = 4.25f; c.pitch = .22f; c.dist = 11.4f; break; case 'C': c.yaw = cam[0]; c.pitch = cam[1]; c.dist = cam[2]; for (int k = 0; k < 3; ++k) c.target[k] = cam[3 + k]; break; case 'E': { const float d[3] = {std::sin(cam[0]) * std::cos(cam[1]), std::sin(cam[1]), std::cos(cam[0]) * std::cos(cam[1])}; c.dist = 1.2f; c.yaw = cam[0] + 3.14159265f; c.pitch = -cam[1]; c.fov = fov; float e[3] = {.36f, 1.075f, -.6f}; for (auto& k : m.sockets) if (k.name == "SKT_Camera_Driver") std::memcpy(e, k.pos, 12); for (int k = 0; k < 3; ++k) c.target[k] = e[k] + cam[3 + k] + c.dist * d[k]; break; }      // from the driver's eye: turn (+ left), tilt, -, shift
            default: ok = false; }
        if (!ok) continue; std::vector<unsigned char> px; R.renderToPixels(W, H, c, rs, px); std::string o = std::string(argv[3]) + *v + ".jpg"; stbi_write_jpg(o.c_str(), W, H, 4, px.data(), 92); }
}
