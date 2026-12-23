// audit40 - checks a run of random cars, one line each: the lights every car must have (head, brake, tail, turn,
// reverse on both sides), broken meshes, inner parts that stand out of the skin, and the outside parts that pass through
// each other (modules against the body and against one another). The same seeds as `AracStudyosu --gen --seed N`.
//   audit40 [kit] [first seed = 1001] [cars = 40] [lod = 1]
#include "../core/vk_lampfit.h"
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

static int pokesOut(const VehicleMesh& m) {       // as in gensweep: inner vertices above all the skin around them
    const float c = 0.025f;
    const int NX = int((m.bmax[0] - m.bmin[0]) / c) + 3, NZ = int((m.bmax[2] - m.bmin[2]) / c) + 3;
    std::vector<float> top(size_t(NX) * size_t(NZ), -1e9f);
    auto inner = [](const Part& p) { return p.name == "Interior" || p.name == "Underbody" || p.name == "Engine"; };
    for (auto& p : m.parts) {
        if (inner(p)) continue;
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            const float *A = p.verts[p.indices[i]].pos, *B = p.verts[p.indices[i + 1]].pos, *C = p.verts[p.indices[i + 2]].pos;
            const float e = std::max({std::hypot(A[0] - B[0], A[2] - B[2]), std::hypot(A[0] - C[0], A[2] - C[2]), std::hypot(B[0] - C[0], B[2] - C[2])});
            const int n = std::max(1, int(std::ceil(e / (0.7f * c))));
            for (int a = 0; a <= n; ++a) for (int b = 0; a + b <= n; ++b) {
                const float u = float(a) / n, v = float(b) / n, w = 1 - u - v;
                const int x = int((w * A[0] + u * B[0] + v * C[0] - m.bmin[0]) / c) + 1, z = int((w * A[2] + u * B[2] + v * C[2] - m.bmin[2]) / c) + 1;
                if (x < 0 || z < 0 || x >= NX || z >= NZ) continue;
                float& t = top[size_t(z) * size_t(NX) + size_t(x)]; t = std::max(t, w * A[1] + u * B[1] + v * C[1]);
            }
        }
    }
    int bad = 0;
    for (auto& p : m.parts) {
        if (!inner(p)) continue;
        for (auto& v : p.verts) {
            const int x = int((v.pos[0] - m.bmin[0]) / c) + 1, z = int((v.pos[2] - m.bmin[2]) / c) + 1;
            bool above = x > 0 && z > 0 && x + 1 < NX && z + 1 < NZ;
            for (int dx = -1; dx <= 1 && above; ++dx) for (int dz = -1; dz <= 1 && above; ++dz) above = top[size_t(z + dz) * size_t(NX) + size_t(x + dx)] < v.pos[1] - 0.012f;
            bad += above;
        }
    }
    return bad;
}

int main(int argc, char** argv) {
    const char* kitPath = argc > 1 ? argv[1] : "valtorre.vkit";
    const unsigned first = argc > 2 ? unsigned(std::atoi(argv[2])) : 1001u;
    const int cars = argc > 3 ? std::atoi(argv[3]) : 40, lod = argc > 4 ? std::atoi(argv[4]) : 1;
    auto kit = loadKitFile(kitPath);
    if (!kit) { std::fprintf(stderr, "kit yok\n"); return 2; }
    std::vector<std::string> lines(static_cast<size_t>(cars)); std::atomic<int> next{0}, badCars{0};
    std::mutex mx; std::map<std::string, int> pairs;
    auto work = [&] {
        for (;;) {
            const int i = next++; if (i >= cars) return;
            const unsigned seed = first + unsigned(i);
            const Spec s = randomSpec(*kit, seed);
            GenOptions o; o.runtimeBody = true; o.lod = lod; std::string err; o.lampError = &err;
            const VehicleMesh m = assemble(*kit, s, o);
            int head = 0, brake = 0, tail = 0, turn = 0, rev = 0, nan = 0;
            isect::Soup soup;
            for (auto& p : m.parts) {
                const int side = p.name.empty() ? 0 : p.name.back() == 'L' ? 1 : p.name.back() == 'R' ? 2 : 0;
                for (auto& v : p.verts) for (int k = 0; k < 3; ++k) nan += !std::isfinite(v.pos[k]);
                for (auto& sm : p.submeshes) {
                    const Material& mt = m.materials[size_t(sm.material)];
                    if (mt.flags & MF_LIGHT_HEAD) head |= side;
                    if (p.name.rfind("Taillamp", 0) == 0) { if (mt.flags & MF_LIGHT_BRAKE) brake |= side; if (mt.flags & MF_LIGHT_TAIL) tail |= side; if (mt.flags & MF_LIGHT_INDICATOR) turn |= side; if (mt.flags & MF_LIGHT_REVERSE) rev |= side; }
                }
                // outside parts only, each part one object (what runs through a part of its own is the part's business)
                if (p.name == "Interior" || p.name == "Underbody" || p.name == "Engine" || p.kind == PK_WHEEL_ROT || p.kind == PK_WHEEL_FIXED) continue;
                const int obj = soup.addObject(p.name);
                for (auto& sm : p.submeshes) {
                    if (m.materials[size_t(sm.material)].flags & MF_TRANSPARENT) continue;
                    for (uint32_t k = sm.firstIndex; k + 2 < sm.firstIndex + sm.indexCount; k += 3) {
                        isect::Tri t; t.obj = obj; for (int c = 0; c < 3; ++c) { const float* q = p.verts[p.indices[k + c]].pos; t.v[c] = {q[0], q[1], q[2]}; }
                        soup.tris.push_back(t);
                    }
                }
            }
            const auto r = isect::count(soup, 0.03f, 0.0008f, false);
            const int poke = pokesOut(m);
            std::string why;
            if (!err.empty()) why += " far:" + err;
            if (nan) why += " NaN";
            if (head != 3) why += " uzun/kisa far eksik";
            if (brake != 3 || tail != 3 || turn != 3 || !rev) why += " stop isigi eksik";
            if (poke) why += " ic parca disarida " + std::to_string(poke);
            std::map<std::string, size_t> mine;
            for (auto& kv : r.byPair) {
                std::string a = soup.names[size_t(kv.first.first)], b = soup.names[size_t(kv.first.second)];
                if (a > b) std::swap(a, b);
                mine[a + " x " + b] += kv.second;
            }
            std::string worst; size_t wn = 0, tot = 0;
            for (auto& kv : mine) { tot += kv.second; if (kv.second > wn) { wn = kv.second; worst = kv.first; } }
            char buf[512];
            std::snprintf(buf, sizeof buf, "tohum %u %-16s govde %d stil %d izgara %-22s: kesisen %zu (en cok %s %zu)%s", seed, s.name, s.geti(P_BODY), s.geti(P_STYLE), grilleName(s.geti(P_GRILLE)), tot, worst.c_str(), wn, why.c_str());
            std::lock_guard<std::mutex> g(mx);
            lines[size_t(i)] = buf; if (!why.empty() || tot) ++badCars;
            for (auto& kv : mine) pairs[kv.first] += int(kv.second);
        }
    };
    std::vector<std::thread> th; const unsigned nt = std::max(1u, std::thread::hardware_concurrency());
    for (unsigned i = 0; i < nt; ++i) th.emplace_back(work);
    for (auto& t : th) t.join();
    for (auto& l : lines) std::printf("%s\n", l.c_str());
    std::vector<std::pair<int, std::string>> ps; for (auto& kv : pairs) ps.push_back({kv.second, kv.first});
    std::sort(ps.rbegin(), ps.rend());
    std::printf("-- parca ciftleri\n"); for (size_t i = 0; i < ps.size() && i < 30; ++i) std::printf("%8d  %s\n", ps[i].first, ps[i].second.c_str());
    std::printf("toplam: %d araç, %d tanesinde bulgu (LOD%d)\n", cars, int(badCars), lod);
    return 0;
}
