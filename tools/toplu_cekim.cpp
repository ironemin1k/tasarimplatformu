// toplu_cekim - many cars, many cameras, one process (Linux: X11 + GLX, also under Xvfb; no GLFW, no window).
//   toplu_cekim <kit.vkit> <output prefix> <first seed> <count> <views> [w h] [--lod n] [--env n] [--design n] [--lights]
//               [--step n] [--set id=value] [--doors t] [--png] [--fov deg] [--spec] [--frames n]
// Every car is what the studio's "Rastgele araç üret" button makes for that seed. Files: <prefix><seed>_<view>.jpg
// Views from outside: the letters of the editor's --views (f r s n b t h l q H L). From the driver's eye point:
//   1 ahead, 2 left (door, mirror), 3 right, 4 down at instruments and pedals, 5 up at header and visor, 6 back,
//   K k lamp close-ups, T tail lamp, G the face, C the camera of --cam yaw pitch dist x y z.
//   --page file: a drawing (vk_drawing.h) instead of a random car; --class n: the class recipe it starts from.
//   7 passenger's foot well and glove box, 8 rear seat looking ahead, 9 between the front seats looking ahead.
#include "../editor/gl_loader.h"
#include "../editor/renderer.h"
#include "vk_drawing.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <dlfcn.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
using namespace vg;

using Proc = void (*)();
using GetProc = Proc (*)(const unsigned char*);
static GetProc gGet;
static void* getProc(const char* n) { return reinterpret_cast<void*>(gGet(reinterpret_cast<const unsigned char*>(n))); }

static bool makeContext() {
    void* gl = dlopen("libGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    if (!gl) return false;
    gGet = reinterpret_cast<GetProc>(dlsym(gl, "glXGetProcAddressARB"));
    Display* d = XOpenDisplay(nullptr);
    if (!d || !gGet) return false;
    using Choose = void** (*)(Display*, int, const int*, int*);
    using Create = void* (*)(Display*, void*, void*, int, const int*);
    using PB = XID (*)(Display*, void*, const int*);
    using Cur = int (*)(Display*, XID, XID, void*);
    auto choose = reinterpret_cast<Choose>(getProc("glXChooseFBConfig"));
    auto create = reinterpret_cast<Create>(getProc("glXCreateContextAttribsARB"));
    auto pbuf = reinterpret_cast<PB>(getProc("glXCreatePbuffer"));
    auto cur = reinterpret_cast<Cur>(getProc("glXMakeContextCurrent"));
    const int want[] = {0x8010, 0x0004, 0x8011, 0x0001, 8, 8, 9, 8, 10, 8, 0};   // DRAWABLE_TYPE pbuffer, RENDER_TYPE rgba, r g b 8
    int n = 0; void** fb = choose(d, DefaultScreen(d), want, &n);
    if (!fb || !n) return false;
    const int ctx[] = {0x2091, 3, 0x2092, 3, 0x9126, 1, 0};                      // 3.3 core
    void* c = create(d, fb[0], nullptr, 1, ctx);
    const int sz[] = {0x8041, 16, 0x8040, 16, 0};
    XID p = pbuf(d, fb[0], sz);
    return c && cur(d, p, p, c);
}

struct View { char id; float yaw, pitch, dist, y, z, x; };
static const View kViews[] = {{'f', 0.72f, 0.12f, 7.6f, 0.55f, 0, 0}, {'r', 3.86f, 0.16f, 7.6f, 0.55f, 0, 0}, {'s', 1.5708f, 0.02f, 8.8f, 0.6f, 0, 0},
                              {'n', 0.f, 0.06f, 7.4f, 0.6f, 0, 0}, {'b', 3.1416f, 0.06f, 7.4f, 0.6f, 0, 0}, {'t', 0.9f, 0.75f, 8.6f, 0.4f, 0, 0},
                              {'h', 0.45f, 0.08f, 3.6f, 0.6f, 1.5f, 0}, {'l', 3.6f, 0.10f, 3.6f, 0.7f, -1.5f, 0}, {'q', 1.15f, 0.05f, 7.6f, 0.55f, 0, 0},
                              {'H', 0.38f, 0.05f, 2.3f, 0.66f, 0.92f, 0.40f}, {'L', 2.78f, 0.07f, 1.55f, 0.86f, -0.92f, 0.62f},
                              {'O', 1.5708f, 0.01f, 30.f, 0.75f, 0, 0}};      // O: a side view almost without perspective
// from the driver's eye: turn (degrees, + to the car's left), tilt (+ up), field of view, shift of the eye (left, up, ahead)
struct Seat { char id; float turn, tilt, fov, dx, dy, dz; };
static const Seat kSeats[] = {{'1', 0, -6, 62, 0, 0, 0}, {'2', 68, -10, 66, 0, 0, 0}, {'3', -58, -12, 66, 0, 0, 0}, {'4', 0, -42, 62, 0, 0, 0},
                              {'5', -14, 34, 66, 0, 0, 0}, {'6', -158, -10, 70, 0, 0, 0}, {'7', -52, -42, 60, 0, 0, 0},
                              {'8', 0, -6, 64, 0, 0.02f, -0.80f}, {'9', 0, -10, 66, 1e9f, 0.02f, -0.30f}};

int main(int argc, char** argv) {
    std::vector<std::string> pages; float cam[6]; bool hasCam = false, hasLook = false; float look[2]; int body = -2;
    if (argc < 6) { std::fprintf(stderr, "toplu_cekim kit prefix seed count views [w h]\n"); return 1; }
    const std::string prefix = argv[2], views = argv[5];
    uint32_t seed = uint32_t(std::strtoul(argv[3], nullptr, 10)); const int count = std::atoi(argv[4]);
    int W = 1280, H = 720, a = 6, lod = 0, design = -1, step = 1, frames = 2; bool png = false, text = false; float fov = 0;
    RenderSettings rs; std::vector<std::string> sets;
    if (argc > 7 && argv[6][0] != '-') { W = std::atoi(argv[6]); H = std::atoi(argv[7]); a = 8; }
    for (; a < argc; ++a) {
        const std::string o = argv[a]; auto val = [&] { return a + 1 < argc ? argv[++a] : "0"; };
        if (o == "--lod") lod = std::atoi(val()); else if (o == "--env") rs.env = std::atoi(val()); else if (o == "--design") design = std::atoi(val());
        else if (o == "--step") step = std::atoi(val()); else if (o == "--lights") rs.lightsOn = true; else if (o == "--png") png = true;
        else if (o == "--set") sets.push_back(val()); else if (o == "--doors") rs.doors = float(std::atof(val()));
        else if (o == "--fov") fov = float(std::atof(val())); else if (o == "--spec") text = true; else if (o == "--page") { std::ifstream f(val()); std::stringstream b; b << f.rdbuf(); pages.push_back(b.str()); }
        else if (o == "--cam" && a + 6 < argc) { for (float& c : cam) c = float(std::atof(argv[++a])); hasCam = true; }
        else if (o == "--look" && a + 2 < argc) { for (float& c : look) c = float(std::atof(argv[++a])); hasLook = true; }      // view D: from the driver's eye, turn and tilt in degrees
        else if (o == "--class") body = std::atoi(val());
        else if (o == "--frames") frames = std::atoi(val());
    }
    std::string err; auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::fprintf(stderr, "kit: %s\n", err.c_str()); return 1; }
    if (!makeContext()) { std::fprintf(stderr, "no OpenGL context\n"); return 1; }
    vglLoad(getProc);
    Renderer R; if (!R.init(&err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
    R.setFrames(frames);
    for (int i = 0; i < count; ++i, seed += uint32_t(step)) {
        const int dsg = design >= 0 ? design : -1;
        Spec s = pages.empty() && body < -1 ? randomSpec(*kit, seed, dsg) : body >= 0 ? designSpec(*kit, body) : factorySpec(*kit, 0);
        for (auto& t : pages) if (!readDrawing(t, s, &err)) { std::fprintf(stderr, "page: %s\n", err.c_str()); return 1; }
        for (auto& kv : sets) { auto e = kv.find('='); for (int p = 0; p < P_COUNT; ++p) if (kv.substr(0, e) == paramInfo(p).id) s.set(p, float(std::atof(kv.c_str() + e + 1))); }
        if (text) std::printf("%s\n", specToText(s).c_str());
        GenOptions o; o.lod = lod; o.runtimeBody = true; std::string lampErr; o.lampError = &lampErr;
        auto t0 = std::chrono::steady_clock::now();
        VehicleMesh m = assemble(*kit, s, o);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        R.setVehicle(m);
        float eye[3] = {0.36f, 1.1f, 0}, head[3] = {0.6f, 0.7f, 2}, tail[3] = {0.6f, 0.8f, -2};
        for (auto& k : m.sockets) { if (k.name == "SKT_Light_Headlamp_L") std::memcpy(head, k.pos, 12); if (k.name == "SKT_Light_Taillamp_L") std::memcpy(tail, k.pos, 12); }
        for (auto& k : m.sockets) if (k.name == "SKT_Camera_Driver") std::memcpy(eye, k.pos, 12);
        std::vector<unsigned char> px;
        for (char v : views) {
            Camera c; bool ok = false;
            for (auto& q : kViews) if (q.id == v) {
                c.yaw = q.yaw; c.pitch = q.pitch; c.dist = q.dist; c.target[0] = q.x; c.target[1] = q.y; c.target[2] = q.z; ok = true;
                if (v == 'O') c.fov = 9.5f;
                if (v == 'H' || v == 'L') {
                    float lo = 1e9f, hi = -1e9f;
                    for (auto& p : m.parts) if (p.name == "Body") for (auto& w : p.verts) { lo = std::min(lo, w.pos[2]); hi = std::max(hi, w.pos[2]); }
                    if (hi > lo) c.target[2] = v == 'H' ? hi - 0.42f : lo + 0.42f;
                }
            }
            if (v == 'K' || v == 'k' || v == 'T' || v == 'G') {      // lamp close-ups: K three quarter, k from ahead, T tail lamp; G the whole face
                const float* at = v == 'T' ? tail : head; ok = true;
                c.yaw = v == 'K' ? 0.62f : v == 'k' ? 0.10f : v == 'T' ? 2.65f : 0.30f; c.pitch = v == 'k' ? 0.02f : 0.10f; c.dist = v == 'G' ? 4.4f : 1.45f; c.fov = 30;
                for (int k = 0; k < 3; ++k) c.target[k] = at[k];
                if (v == 'G') { c.target[0] = 0; c.target[1] -= 0.10f; }
            }
            if (v == 'C' && hasCam) { c.yaw = cam[0]; c.pitch = cam[1]; c.dist = cam[2]; for (int k = 0; k < 3; ++k) c.target[k] = cam[3 + k]; ok = true; }
            std::vector<Seat> seats(std::begin(kSeats), std::end(kSeats)); if (hasLook) seats.push_back({'D', look[0], look[1], fov > 0 ? fov : 62.f, 0, 0, 0});
            for (auto& q : seats) if (q.id == v) {
                const float t = q.turn * 3.14159265f / 180, u = q.tilt * 3.14159265f / 180, D = 0.6f;
                c.yaw = 3.14159265f + t; c.pitch = -u; c.dist = D; c.fov = q.fov; ok = true;
                const float d[3] = {std::cos(c.pitch) * std::sin(c.yaw), std::sin(c.pitch), std::cos(c.pitch) * std::cos(c.yaw)};
                const float e[3] = {q.dx > 1e8f ? 0.f : eye[0] + q.dx, eye[1] + q.dy, eye[2] + q.dz};
                for (int k = 0; k < 3; ++k) c.target[k] = e[k] - D * d[k];
            }
            if (!ok) continue;
            if (fov > 0) c.fov = fov;
            R.renderToPixels(W, H, c, rs, px);
            const std::string f = prefix + std::to_string(seed) + "_" + v + (png ? ".png" : ".jpg");
            if (png) stbi_write_png(f.c_str(), W, H, 4, px.data(), W * 4);
            else stbi_write_jpg(f.c_str(), W, H, 4, px.data(), 92);
        }
        std::printf("%u %s form=%d/%d design-style=%d build %.0f ms, %zu tris%s%s\n", seed, s.name, s.geti(P_FORM), s.geti(P_FORM_B), s.geti(P_STYLE), ms, m.triangleCount(),
                    lampErr.empty() ? "" : " LAMP: ", lampErr.c_str());
        std::fflush(stdout);
    }
    return 0;
}
