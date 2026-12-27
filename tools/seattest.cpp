// seattest.cpp - sits in the driver's seat of random cars and looks round, without a graphics card.
//
// The car is drawn into the six faces of a cube round the driver's eyes with a depth buffer, and every pixel remembers what
// it shows. What a driver would call broken is then counted:
//   yol     share of the road ahead (20 degrees left to 25 right, 3 down to 8 up) hidden by something solid
//   delik   share of the view below the windows that leaves the car: the ground seen through a gap in the cabin
//   sac     share of the whole view that shows bare painted metal from inside, within arm's reach
//   yakin   distance to the nearest solid thing ahead of the eyes (m)
//   tavan   room between the eyes and the cloth above (m)
//
//   seattest valtorre.vkit [first seed | car.vveh] [cars] [lod]
#include "../core/vehgen.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
using namespace vg;

namespace {
constexpr int N = 200;
struct Px { float z = 1e9f; int part = -1; int mat = -1; };
struct Look { std::vector<Px> face[6]; Look() { for (auto& f : face) f.assign(N * N, {}); } };
// face k: forward axis and the two axes of its picture
const float kF[6][3] = {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
const float kR[6][3] = {{-1, 0, 0}, {1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {-1, 0, 0}, {-1, 0, 0}};
const float kU[6][3] = {{0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}};
struct V { float x, y, z; };
void raster(std::vector<Px>& img, V a, V b, V c, int part, int mat) {      // camera space: x right, y up, z ahead
    V in[4] = {a, b, c, {}}, poly[4]; int n = 0; const float zn = 0.02f;
    for (int i = 0; i < 3; ++i) {
        const V &p = in[i], &q = in[(i + 1) % 3];
        if (p.z >= zn) poly[n++] = p;
        if ((p.z >= zn) != (q.z >= zn)) { const float t = (zn - p.z) / (q.z - p.z); poly[n++] = {p.x + t * (q.x - p.x), p.y + t * (q.y - p.y), zn}; }
    }
    for (int k = 1; k + 1 < n; ++k) {
        const V* T[3] = {&poly[0], &poly[k], &poly[k + 1]}; float X[3], Y[3], W[3];
        for (int i = 0; i < 3; ++i) { W[i] = 1 / T[i]->z; X[i] = (T[i]->x * W[i] + 1) * 0.5f * N; Y[i] = (T[i]->y * W[i] + 1) * 0.5f * N; }
        const float area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]); if (std::fabs(area) < 1e-9f) continue;
        const int x0 = std::max(0, int(std::floor(std::min({X[0], X[1], X[2]})))), x1 = std::min(N - 1, int(std::ceil(std::max({X[0], X[1], X[2]}))));
        const int y0 = std::max(0, int(std::floor(std::min({Y[0], Y[1], Y[2]})))), y1 = std::min(N - 1, int(std::ceil(std::max({Y[0], Y[1], Y[2]}))));
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
            const float px = x + 0.5f, py = y + 0.5f;
            const float w0 = ((X[1] - px) * (Y[2] - py) - (X[2] - px) * (Y[1] - py)) / area, w1 = ((X[2] - px) * (Y[0] - py) - (X[0] - px) * (Y[2] - py)) / area, w2 = 1 - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            const float z = 1 / (w0 * W[0] + w1 * W[1] + w2 * W[2]); Px& p = img[size_t(y * N + x)];
            if (z < p.z) p = {z, part, mat};
        }
    }
}
}  // namespace

int main(int argc, char** argv) {
    auto kit = loadKitFile(argc > 1 ? argv[1] : "valtorre.vkit");
    if (!kit) { std::fprintf(stderr, "kit yok\n"); return 2; }
    const unsigned first = argc > 2 ? unsigned(std::atoi(argv[2])) : 1u; const int cars = argc > 3 ? std::atoi(argv[3]) : 60, lod = argc > 4 ? std::atoi(argv[4]) : 1;
    Spec own; const bool file = argc > 2 && std::string(argv[2]).find(".vveh") != std::string::npos; if (file && !loadSpecFile(argv[2], own)) { std::fprintf(stderr, "araç okunamadı\n"); return 2; }
    std::atomic<int> next{0}, bad{0}; std::mutex mx; double worst[5] = {0, 0, 0, 9, 9};
    auto work = [&] {
        for (int i; (i = next++) < cars;) {
            const unsigned seed = first + unsigned(i); const Spec s = file ? own : randomSpec(*kit, seed);
            GenOptions o; o.runtimeBody = true; o.lod = lod; const VehicleMesh m = assemble(*kit, s, o);
            float eye[3] = {0.36f, 1.1f, 0}; for (auto& k : m.sockets) if (k.name == "SKT_Camera_Driver") for (int c = 0; c < 3; ++c) eye[c] = k.pos[c];
            Look L, G;      // G: the panes; what lies behind one is outside the car
            for (size_t pi = 0; pi < m.parts.size(); ++pi) {
                const Part& p = m.parts[pi];
                for (auto& sm : p.submeshes) {
                    const Material& mm = m.materials[size_t(sm.material)]; const bool pane = (mm.flags & MF_TRANSPARENT) && mm.name.rfind("Glass", 0) == 0; if ((mm.flags & MF_TRANSPARENT) && !pane) continue;
                    for (uint32_t k = sm.firstIndex; k + 2 < sm.firstIndex + sm.indexCount; k += 3) {
                        float d[3][3]; for (int c = 0; c < 3; ++c) { const float* q = p.verts[p.indices[k + uint32_t(c)]].pos; for (int a = 0; a < 3; ++a) d[c][a] = q[a] - eye[a]; }
                        for (int f = 0; f < 6; ++f) {
                            V v[3]; bool any = false; for (int c = 0; c < 3; ++c) { auto dot = [&](const float* a) { return a[0] * d[c][0] + a[1] * d[c][1] + a[2] * d[c][2]; }; v[c] = {dot(kR[f]), dot(kU[f]), dot(kF[f])}; any |= v[c].z > 0.02f; }
                            if (any) raster((pane ? G : L).face[f], v[0], v[1], v[2], int(pi), int(sm.material));
                        }
                    }
                }
            }
            bool open = true; for (auto& p : m.parts) for (auto& sm : p.submeshes) if (sm.indexCount && m.materials[size_t(sm.material)].name.rfind("Headliner", 0) == 0) open = false;      // no roof lining: an open car, its own deck and wings are in view
            double road = 0, roadHid = 0, low = 0, hole = 0, all = 0, metal = 0, nearest = 9, cloth = 9, hAz = 0, hEl = 0; std::map<std::string, double> who, what; std::map<std::string, std::array<double, 2>> hits;
            for (int f = 0; f < 6; ++f) for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
                const double a = 2 * (x + 0.5) / N - 1, b = 2 * (y + 0.5) / N - 1, len = std::sqrt(1 + a * a + b * b), w = 1 / (len * len * len);
                const double dx = (kF[f][0] + a * kR[f][0] + b * kU[f][0]) / len, dy = (kF[f][1] + a * kR[f][1] + b * kU[f][1]) / len, dz = (kF[f][2] + a * kR[f][2] + b * kU[f][2]) / len;
                const Px& p = L.face[f][size_t(y * N + x)]; const double dist = p.part < 0 ? 1e9 : p.z * len, el = std::asin(dy) * 57.29578, az = std::atan2(dx, dz) * 57.29578;      // az + to the car's left
                all += w;
                if (dz > 0 && el < 35 && dist < nearest) nearest = dist;
                if (dy > 0.985 && dist < cloth) cloth = dist;
                if (az > -25 && az < 20 && el > -3 && el < 8) { road += w; if (dist < 3) { roadHid += w; who[m.parts[size_t(p.part)].name] += w; } }
                if (el < -32) { low += w; if (p.part < 0 && G.face[f][size_t(y * N + x)].part < 0) { hole += w; if (hole <= w * 1.5) { hAz = az; hEl = el; } } }
                if (p.part >= 0 && m.parts[size_t(p.part)].name != "Interior") {
                    const std::string& mt = m.materials[size_t(p.mat)].name;      // inside of the sheet and the liners: nothing of them belongs in a cabin, however far back
                    const std::string& pn = m.parts[size_t(p.part)].name; const bool outside = pn.rfind("Mirror", 0) == 0 || pn == "Hood" || (G.face[f][size_t(y * N + x)].part >= 0 && G.face[f][size_t(y * N + x)].z < p.z);
                    if (!outside && mt.rfind("Dash_", 0) != 0 && ((!open && dist < 1.1 && (m.materials[size_t(p.mat)].flags & MF_PAINT)) || (dist < 3 && std::fabs(az) > 50 && (mt == "Door_Jamb_Paint" || mt == "Wheelhouse_Liner")))) { metal += w; what[m.parts[size_t(p.part)].name + "/" + mt] += w; if (w > 0 && (hits[m.parts[size_t(p.part)].name + "/" + mt])[0] == 0) hits[m.parts[size_t(p.part)].name + "/" + mt] = {az, el}; }
                }
            }
            const double r[5] = {100 * roadHid / road, 100 * hole / low, 100 * metal / all, nearest, cloth};
            if (file && roadHid > 0) { std::printf("  yolu kapatan:"); for (auto& e : who) if (e.second > .005 * road) std::printf(" %s %%%.0f", e.first.c_str(), 100 * e.second / road); std::printf("\n"); }
            const bool wrong = r[0] > 23 || r[1] > 0.02 || r[2] > 0.30 || r[3] < 0.13 || r[4] < 0.07;
            std::lock_guard<std::mutex> g(mx);
            for (int k = 0; k < 3; ++k) worst[k] = std::max(worst[k], r[k]);
            for (int k = 3; k < 5; ++k) worst[k] = std::min(worst[k], r[k]);
            if (wrong) {
                ++bad; auto top = [](const std::map<std::string, double>& t) { std::string n = "-"; double v = 0; for (auto& e : t) if (e.second > v) { v = e.second; n = e.first; } return n; };
                std::printf("%5u %-12s yol %.0f%% (%s) delik %.2f%% (%.0f/%.0f derece) sac %.2f%% (%s, %.0f/%.0f derece) yakin %.2f tavan %.2f\n", seed, s.name, r[0], top(who).c_str(), r[1], hAz, hEl, r[2], top(what).c_str(), hits[top(what)][0], hits[top(what)][1], r[3], r[4]);
            }
        }
    };
    std::vector<std::thread> th; for (unsigned k = 0; k < std::max(1u, std::thread::hardware_concurrency()); ++k) th.emplace_back(work);
    for (auto& t : th) t.join();
    std::printf("%d araç, %d kusurlu; en kötü: yol %.0f%%, delik %.2f%%, sac %.2f%%, yakin %.2f m, tavan %.2f m\n", cars, bad.load(), worst[0], worst[1], worst[2], worst[3], worst[4]);
    return bad ? 1 : 0;
}
