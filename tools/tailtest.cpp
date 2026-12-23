// tailtest - builds every tail lamp (the 17 drawn ones and the 224 generated ones) on several finished cars and checks:
// the lens, tray, frame and every light inside cutting each other, a light standing above its lens, and each lamp having
// its tail, brake, turn and reverse light.
//   tailtest [kit] [lod] [design,design,...]
#include "../core/vehgen.h"
#include "../core/vk_taillamp.h"
#include "isect.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
using namespace vg;

int main(int argc, char** argv) {
    const char* kitPath = argc > 1 ? argv[1] : "valtorre.vkit";
    const int lod = argc > 2 ? std::atoi(argv[2]) : 1;
    std::vector<int> designs = {0, 2, 3, 6, 7, 9, 11, 13, 16, 21, 24};
    if (argc > 3) { designs.clear(); std::string s = argv[3]; size_t a = 0; while (a < s.size()) { size_t b = s.find(',', a); if (b == std::string::npos) b = s.size(); designs.push_back(std::atoi(s.substr(a, b - a).c_str())); a = b + 1; } }
    auto kit = loadKitFile(kitPath);
    if (!kit) { std::fprintf(stderr, "kit yok: %s\n", kitPath); return 2; }
    std::vector<int> kinds;
    for (int k = 0; k < tailLampCount(); ++k) kinds.push_back(k);
    for (int k = 0; k < tailLampGenStyles() * tailLampGenPerStyle(); ++k) kinds.push_back(tailLampGenFirst() + k);
    if (const char* k = std::getenv("TT_KIND")) kinds = {std::atoi(k)};
    struct Job { int kind, design; };
    std::vector<Job> jobs; for (int k : kinds) for (int d : designs) jobs.push_back({k, d});
    std::atomic<size_t> next{0}; std::mutex mx;
    size_t bad = 0, cross = 0, self = 0, missing = 0, built = 0, trisMax = 0, trisSum = 0, empty = 0;
    auto work = [&] {
        for (;;) {
            size_t j = next++; if (j >= jobs.size()) return;
            Spec s = designSpec(*kit, jobs[j].design); s.seti(P_TAILLAMP, jobs[j].kind);
            GenOptions o; o.runtimeBody = true; o.lod = lod;
            VehicleMesh m = assemble(*kit, s, o);
            isect::Soup soup; int fl = 0; size_t tris = 0;
            for (auto& p : m.parts) {
                if (p.name.rfind("Taillamp", 0) != 0) continue;
                for (auto& sm : p.submeshes) {
                    const Material& mat = m.materials[size_t(sm.material)];
                    int obj = soup.addObject(p.name + ":" + mat.name);
                    if (p.name.back() == 'L') {
                        if (mat.flags & MF_LIGHT_BRAKE) fl |= 1;
                        if (mat.flags & MF_LIGHT_TAIL) fl |= 2;
                        if (mat.flags & MF_LIGHT_INDICATOR) fl |= 4;
                        if (mat.flags & MF_LIGHT_REVERSE) fl |= 8;
                    }
                    for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) {
                        isect::Tri t; t.obj = obj;
                        for (int k = 0; k < 3; ++k) { const float* q = p.verts[p.indices[i + k]].pos; t.v[k] = {q[0], q[1], q[2]}; }
                        soup.tris.push_back(t); ++tris;
                    }
                }
            }
            auto r = isect::count(soup, 0.02f, 0.0002f, true);
            std::lock_guard<std::mutex> g(mx);
            ++built; trisSum += tris; trisMax = std::max(trisMax, tris);
            if (!tris) { ++empty; std::printf("BOŞ      stop %3d (%s) tasarım %2d\n", jobs[j].kind, tailLampName(jobs[j].kind), jobs[j].design); continue; }
            const bool miss = (fl & 15) != 15;
            if (r.crossPairs || r.selfPairs || miss) {
                ++bad; cross += r.crossPairs; self += r.selfPairs; missing += miss;
                std::string worst; size_t best = 0;
                for (auto& kv : r.byPair) if (kv.second > best) { best = kv.second; worst = soup.names[size_t(kv.first.first)] + " x " + soup.names[size_t(kv.first.second)]; }
                if (worst.empty()) { std::map<int, size_t> so; for (auto& h : r.selfHits) so[soup.tris[h.ta].obj]++; for (auto& kv : so) if (kv.second > best) { best = kv.second; worst = "kendi: " + soup.names[size_t(kv.first)]; } }
                if (std::getenv("TT_HITS")) for (auto* hv : {&r.hits, &r.selfHits}) for (size_t h = 0; h < hv->size() && h < 4; ++h) { std::printf("   %s x %s @ %.4f %.4f %.4f\n", soup.names[size_t((*hv)[h].a)].c_str(), soup.names[size_t((*hv)[h].b)].c_str(), (*hv)[h].p.x, (*hv)[h].p.y, (*hv)[h].p.z);
                    for (uint32_t t : {(*hv)[h].ta, (*hv)[h].tb}) { auto& T = soup.tris[t]; std::printf("      tri %s: (%.4f %.4f %.4f) (%.4f %.4f %.4f) (%.4f %.4f %.4f)\n", soup.names[size_t(T.obj)].c_str(), T.v[0].x, T.v[0].y, T.v[0].z, T.v[1].x, T.v[1].y, T.v[1].z, T.v[2].x, T.v[2].y, T.v[2].z); } }
                std::printf("HATA     stop %3d (%-20s) tasarım %2d: kesişen %zu, kendi içinde %zu, ışıklar %x %s\n", jobs[j].kind, tailLampName(jobs[j].kind), jobs[j].design, r.crossPairs, r.selfPairs, fl, worst.c_str());
            }
        }
    };
    std::vector<std::thread> th; unsigned nt = std::max(1u, std::thread::hardware_concurrency());
    for (unsigned i = 0; i < nt; ++i) th.emplace_back(work);
    for (auto& t : th) t.join();
    std::printf("toplam: %zu stop x araç, %zu hatalı (kesişen çift %zu, kendi içinde %zu, eksik ışık %zu), boş %zu; üçgen ort %zu en çok %zu (iki yan, LOD%d)\n",
                built, bad, cross, self, missing, empty, built ? trisSum / built : 0, trisMax, lod);
    return bad || empty ? 1 : 0;
}
