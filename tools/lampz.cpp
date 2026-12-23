// lampz - looks for flicker (z-fighting) in and around the lamps of finished cars: two opaque surfaces of different
// materials closer than `gap` along the view, seen from 40 directions round each lamp at 0.4 mm a pixel. A lamp seen
// from outside must never show two layers fighting: frame against tray, chrome against frame, lamp against the paint.
//   lampz [kit] [lod] [cars] [gap mm]       cars: the designs first, then random ones
// Prints the flagged area per material pair (mm2, summed over views and cars) and the worst cars. LZ_CAR=n: only car n.
#include "../core/vehgen.h"
#include "isect.h"
#include <algorithm>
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
using isect::P3;

struct T3 { P3 v[3]; int mat; bool lamp; };

int main(int argc, char** argv) {
    const char* kitPath = argc > 1 ? argv[1] : "valtorre.vkit";
    const int lod = argc > 2 ? std::atoi(argv[2]) : 0;
    const int cars = argc > 3 ? std::atoi(argv[3]) : 40;
    const float gap = (argc > 4 ? float(std::atof(argv[4])) : 0.3f) * 0.001f;
    auto kit = loadKitFile(kitPath);
    if (!kit) { std::fprintf(stderr, "kit yok: %s\n", kitPath); return 2; }
    std::mutex mx; std::map<std::string, double> byPair; std::vector<std::pair<double, std::string>> worst;
    std::atomic<int> next{0}; double total = 0; int lampsSeen = 0;
    const int only = std::getenv("LZ_CAR") ? std::atoi(std::getenv("LZ_CAR")) : -1;
    auto work = [&] {
        for (;;) {
            const int c = next++; if (c >= cars) return;
            if (only >= 0 && c != only) continue;
            Spec s = c < designCount() ? designSpec(*kit, c) : randomSpec(*kit, uint32_t(9000 + c));
            GenOptions o; o.runtimeBody = true; o.lod = lod;
            VehicleMesh m = assemble(*kit, s, o);
            std::vector<T3> tris; std::vector<std::string> mname;
            for (auto& mt : m.materials) mname.push_back(mt.name);
            struct Box { float lo[3], hi[3]; std::string name; };
            std::vector<Box> boxes;
            for (auto& p : m.parts) {
                if (p.kind == PK_WHEEL_ROT || p.kind == PK_WHEEL_FIXED) continue;
                const bool lamp = p.name.rfind("Headlamp", 0) == 0 || p.name.rfind("Taillamp", 0) == 0;
                Box b{{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}, p.name};
                for (auto& sm : p.submeshes) {
                    const Material& mt = m.materials[size_t(sm.material)];
                    if (mt.flags & MF_TRANSPARENT) continue;
                    for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) {
                        T3 t; t.mat = sm.material; t.lamp = lamp;
                        for (int k = 0; k < 3; ++k) { const float* q = p.verts[p.indices[i + k]].pos; t.v[k] = {q[0], q[1], q[2]};
                            if (lamp) for (int a = 0; a < 3; ++a) { b.lo[a] = std::min(b.lo[a], q[a]); b.hi[a] = std::max(b.hi[a], q[a]); } }
                        tris.push_back(t);
                    }
                }
                if (lamp && p.name.back() == 'L' && b.lo[0] < b.hi[0]) boxes.push_back(b);
            }
            if (std::getenv("LZ_DIST")) {      // how far the tail tray stands off the paint: signed, along the paint's normal
                std::vector<const T3*> paint; for (auto& t : tris) if (mname[size_t(t.mat)] == "Paint_Body" && t.v[0].z < 0) paint.push_back(&t);
                int hist[12] = {0}; int cnt = 0;
                const std::string trayName = std::getenv("LZ_MAT") ? std::getenv("LZ_MAT") : "Tail_Tray";
                for (auto& t : tris) if (mname[size_t(t.mat)] == trayName && t.v[0].x > 0) for (auto& v : t.v) {
                    if (++cnt % 7) continue;
                    double best = 1e9, sgn = 0;
                    for (const T3* pp : paint) {
                        const P3 a = pp->v[0], b = pp->v[1], c3 = pp->v[2];
                        P3 n = isect::crs(isect::sub(b, a), isect::sub(c3, a)); const float nl = std::sqrt(isect::dt(n, n)); if (nl < 1e-12f) continue; n = {n.x / nl, n.y / nl, n.z / nl};
                        const float dpl = isect::dt(n, isect::sub(v, a)); const P3 q{v.x - n.x * dpl, v.y - n.y * dpl, v.z - n.z * dpl};
                        bool in = true; for (int k = 0; k < 3; ++k) { const P3 e0 = pp->v[k], e1 = pp->v[(k + 1) % 3]; if (isect::dt(isect::crs(isect::sub(e1, e0), isect::sub(q, e0)), n) < 0) in = false; }
                        if (in && std::fabs(dpl) < best) { best = std::fabs(dpl); sgn = dpl; }
                    }
                    if (best > 0.05) continue;
                    // the paint's normal points out of the car at the tail (z < 0): out is -z
                    const double h = sgn * 1000.0;     // mm, sign by triangle winding
                    const int b = std::max(0, std::min(11, int(std::floor(std::fabs(h) * 2))));
                    if (std::fabs(h) < 0.5 && std::getenv("LZ_WHERE")) std::printf("   yakın %.4f %.4f %.4f (%.2f mm)\n", v.x, v.y, v.z, h);
                    hist[b]++;
                }
                std::lock_guard<std::mutex> g(mx); std::printf("araç %d tepsi-boya mesafesi (0.5 mm kutular):", c); for (int b = 0; b < 12; ++b) std::printf(" %d", hist[b]); std::printf("\n");
            }
            double carArea = 0; std::map<std::string, double> carPair;
            for (auto& b : boxes) {
                for (int a = 0; a < 3; ++a) { b.lo[a] -= 0.02f; b.hi[a] += 0.02f; }
                const P3 ctr{(b.lo[0] + b.hi[0]) / 2, (b.lo[1] + b.hi[1]) / 2, (b.lo[2] + b.hi[2]) / 2};
                const float rad = 0.5f * std::sqrt((b.hi[0] - b.lo[0]) * (b.hi[0] - b.lo[0]) + (b.hi[1] - b.lo[1]) * (b.hi[1] - b.lo[1]) + (b.hi[2] - b.lo[2]) * (b.hi[2] - b.lo[2]));
                const float px = 0.0004f; const int res = std::min(2400, int(2 * rad / px) + 1);
                const double pixA = (2.0 * rad / res) * (2.0 * rad / res) * 1e6;     // mm2
                // outward from the car at the lamp: the views look at the lamp from in front of it
                std::vector<const T3*> near;
                for (auto& t : tris) { bool in = false; for (auto& v : t.v) in = in || (v.x > ctr.x - rad && v.x < ctr.x + rad && v.y > ctr.y - rad && v.y < ctr.y + rad && v.z > ctr.z - rad && v.z < ctr.z + rad); if (in) near.push_back(&t); }
                const bool front = ctr.z > 0;
                std::vector<float> z1(size_t(res) * res), z2(size_t(res) * res); std::vector<int> m1(size_t(res) * res), m2(size_t(res) * res); std::vector<char> l1(size_t(res) * res), l2(size_t(res) * res);
                for (int vi = 0; vi < 40; ++vi) {
                    // directions in the half space in front of the lamp (towards the outside of the car), not from below
                    const float yy = 1 - 2 * (vi + 0.5f) / 40, rr = std::sqrt(std::max(0.f, 1 - yy * yy)), ph = vi * 2.39996323f;
                    P3 d{rr * std::cos(ph), yy * 0.6f, rr * std::sin(ph)};
                    if (front ? d.z > -0.15f : d.z < 0.15f) d.z = -d.z;      // d is the viewing direction: into the lamp
                    if (d.x > 0.4f) d.x = -d.x;                                  // left lamps: seen from the left side and behind/front
                    { const float l = std::sqrt(isect::dt(d, d)); d = {d.x / l, d.y / l, d.z / l}; }
                    if (d.y > 0.5f) continue;
                    const P3 up = std::fabs(d.y) > 0.9f ? P3{1, 0, 0} : P3{0, 1, 0};
                    P3 ax = isect::crs(up, d); { float l = std::sqrt(isect::dt(ax, ax)); ax = {ax.x / l, ax.y / l, ax.z / l}; }
                    const P3 ay = isect::crs(d, ax);
                    std::fill(z1.begin(), z1.end(), 1e9f); std::fill(z2.begin(), z2.end(), 1e9f); std::fill(m1.begin(), m1.end(), -1); std::fill(m2.begin(), m2.end(), -1);
                    for (const T3* tp : near) {
                        const T3& t = *tp; float u[3], v[3], z[3];
                        for (int k = 0; k < 3; ++k) { const P3 q = isect::sub(t.v[k], ctr); u[k] = (isect::dt(q, ax) / rad * 0.5f + 0.5f) * res; v[k] = (isect::dt(q, ay) / rad * 0.5f + 0.5f) * res; z[k] = isect::dt(q, d); }
                        const int x0 = std::max(0, int(std::floor(std::min({u[0], u[1], u[2]})))), x1 = std::min(res - 1, int(std::ceil(std::max({u[0], u[1], u[2]}))));
                        const int y0 = std::max(0, int(std::floor(std::min({v[0], v[1], v[2]})))), y1 = std::min(res - 1, int(std::ceil(std::max({v[0], v[1], v[2]}))));
                        const float area = (u[1] - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (v[1] - v[0]);
                        if (std::fabs(area) < 1e-9f) continue;
                        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
                            const float qx = x + 0.5f, qy = y + 0.5f;
                            const float w0 = ((u[1] - qx) * (v[2] - qy) - (u[2] - qx) * (v[1] - qy)) / area, w1 = ((u[2] - qx) * (v[0] - qy) - (u[0] - qx) * (v[2] - qy)) / area, w2 = 1 - w0 - w1;
                            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                            const float zz = w0 * z[0] + w1 * z[1] + w2 * z[2]; const size_t i = size_t(y) * res + x;
                            if (zz < z1[i]) { if (t.mat != m1[i]) { z2[i] = z1[i]; m2[i] = m1[i]; l2[i] = l1[i]; } z1[i] = zz; m1[i] = t.mat; l1[i] = t.lamp; }
                            else if (t.mat != m1[i] && zz < z2[i]) { z2[i] = zz; m2[i] = t.mat; l2[i] = t.lamp; }
                        }
                    }
                    // a flagged pixel counts only inside a flagged patch (all 8 neighbours flagged with the same pair): where
                    // two surfaces meet at an edge or cross, the layers are close along a line one pixel wide; that is no flicker
                    auto flag = [&](size_t i) -> long long { if (m1[i] < 0 || m2[i] < 0 || z2[i] - z1[i] >= gap || !(l1[i] || l2[i])) return -1; return (long long)std::min(m1[i], m2[i]) * 100000 + std::max(m1[i], m2[i]); };
                    for (int y = 1; y + 1 < res; ++y) for (int x = 1; x + 1 < res; ++x) {
                        const size_t i = size_t(y) * res + x; const long long f = flag(i); if (f < 0) continue;
                        bool patch = true; for (int dy = -1; dy <= 1 && patch; ++dy) for (int dx = -1; dx <= 1 && patch; ++dx) patch = flag(size_t(y + dy) * res + x + dx) == f;
                        if (!patch) continue;
                        const std::string a = mname[size_t(m1[i])], c2 = mname[size_t(m2[i])];
                        const std::string key = a < c2 ? a + " x " + c2 : c2 + " x " + a;
                        carPair[key] += pixA; carArea += pixA;
                    }
                }
            }
            std::lock_guard<std::mutex> g(mx);
            lampsSeen += int(boxes.size());
            total += carArea; for (auto& kv : carPair) byPair[kv.first] += kv.second;
            std::string w; double best = 0; for (auto& kv : carPair) if (kv.second > best) { best = kv.second; w = kv.first; }
            worst.push_back({carArea, "araç " + std::to_string(c) + ": " + w});
        }
    };
    std::vector<std::thread> th; const unsigned nt = std::max(1u, std::thread::hardware_concurrency());
    for (unsigned i = 0; i < nt; ++i) th.emplace_back(work);
    for (auto& t : th) t.join();
    std::vector<std::pair<double, std::string>> pairs; for (auto& kv : byPair) pairs.push_back({kv.second, kv.first});
    std::sort(pairs.rbegin(), pairs.rend()); std::sort(worst.rbegin(), worst.rend());
    for (size_t i = 0; i < pairs.size() && i < 25; ++i) std::printf("%10.1f mm2  %s\n", pairs[i].first, pairs[i].second.c_str());
    std::printf("--\n"); for (size_t i = 0; i < worst.size() && i < 10; ++i) if (worst[i].first > 0) std::printf("%10.1f mm2  %s\n", worst[i].first, worst[i].second.c_str());
    std::printf("toplam: %d araç, %d far/stop parçası, titreşen alan %.1f mm2 (görüş başına ort. %.2f mm2), boşluk < %.2f mm, LOD%d\n", only >= 0 ? 1 : cars, lampsSeen, total, lampsSeen ? total / (lampsSeen * 40.0) : 0, gap * 1000, lod);
    return 0;
}
