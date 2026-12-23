// lamptest - builds many headlamps (random, blends, templates) and checks them:
// parts cutting each other or the bay, open and non-manifold edges.
//   lamptest [count] [first_seed] [outdir]      outdir: writes a few .glb and .vfar
#include "../core/vehgen.h"
#include "../core/vk_lamp.h"
#include "isect.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <array>
#include <map>
#include <string>
using namespace vg;

struct Check { size_t tris = 0, cross = 0, open = 0, nonman = 0; std::string worst; };

static Check check(const LampBuild& b) {
    Check c;
    isect::Soup soup;
    for (auto& p : b.mesh.parts) {
        int obj = soup.addObject(p.name);
        std::map<std::tuple<int, int, int>, int> idOf;
        std::vector<int> vid(p.verts.size());
        for (size_t i = 0; i < p.verts.size(); ++i) {
            auto k = std::make_tuple(int(std::lround(p.verts[i].pos[0] * 1e6)), int(std::lround(p.verts[i].pos[1] * 1e6)), int(std::lround(p.verts[i].pos[2] * 1e6)));
            auto it = idOf.find(k); if (it == idOf.end()) { int n = int(idOf.size()); idOf[k] = n; vid[i] = n; } else vid[i] = it->second;
        }
        std::map<std::pair<int, int>, int> edges;
        for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            isect::Tri t; t.obj = obj;
            for (int k = 0; k < 3; ++k) { const float* q = p.verts[p.indices[i + k]].pos; t.v[k] = {q[0], q[1], q[2]}; }
            soup.tris.push_back(t);
            for (int k = 0; k < 3; ++k) { int a = vid[p.indices[i + k]], bb = vid[p.indices[i + (k + 1) % 3]]; if (a > bb) std::swap(a, bb); edges[{a, bb}]++; }
            c.tris++;
        }
        bool openOk = p.name.rfind("Bay_", 0) == 0 || p.name.rfind("Preview_", 0) == 0;
        size_t o0 = c.open, n0 = c.nonman;
        for (auto& e : edges) { if (e.second == 1 && !openOk) c.open++; if (e.second > 2) c.nonman++; }
        if ((c.open > o0 || c.nonman > n0) && std::getenv("LT_PART")) {
            std::printf("   %s: acik %zu manifold %zu\n", p.name.c_str(), c.open - o0, c.nonman - n0);
            std::vector<std::array<float, 3>> pos(idOf.size());
            for (size_t i = 0; i < p.verts.size(); ++i) pos[size_t(vid[i])] = {p.verts[i].pos[0], p.verts[i].pos[1], p.verts[i].pos[2]};
            for (auto& e : edges) if (e.second != 2 && !openOk) std::printf("      kenar x%d (%.5f %.5f %.5f)-(%.5f %.5f %.5f)\n", e.second, pos[size_t(e.first.first)][0], pos[size_t(e.first.first)][1], pos[size_t(e.first.first)][2], pos[size_t(e.first.second)][0], pos[size_t(e.first.second)][1], pos[size_t(e.first.second)][2]);
        }
    }
    auto r = isect::count(soup, 0.03f, 0.0002f, false);
    c.cross = r.crossPairs;
    size_t best = 0;
    for (auto& kv : r.byPair) if (kv.second > best) { best = kv.second; c.worst = soup.names[kv.first.first] + " x " + soup.names[kv.first.second]; }
    if (!r.hits.empty() && std::getenv("LT_HITS")) for (size_t i = 0; i < r.hits.size() && i < 8; ++i) std::printf("   hit %.3f %.3f %.3f\n", r.hits[i].p.x, r.hits[i].p.y, r.hits[i].p.z);
    return c;
}

int main(int argc, char** argv) {
    int n = argc > 1 ? std::atoi(argv[1]) : 50;
    int first = argc > 2 ? std::atoi(argv[2]) : 1;
    std::string out = argc > 3 ? argv[3] : "";
    int bad = 0, total = 0, noMain = 0, fails = 0, totalSkipped = 0; size_t trisMin = 1u << 30, trisMax = 0, trisSum = 0; double msSum = 0, msMax = 0;
    auto run = [&](const LampSpec& s, const std::string& tag, bool save) {
        LampBuild b; std::string err;
        auto t0 = std::chrono::high_resolution_clock::now();
        bool ok = buildLamp(s, b, &err, false, true);
        double ms = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
        ++total;
        if (!ok) { ++fails; std::printf("%-28s KURULAMADI: %s\n", tag.c_str(), err.c_str()); return; }
        Check c = check(b);
        bool hasLow = false; for (auto& p : b.placed) if (p.func == LFN_KISA) hasLow = true;
        if (!hasLow) ++noMain;
        bool isBad = c.cross || c.open || c.nonman || !hasLow;
        if (isBad) ++bad;
        trisMin = std::min(trisMin, c.tris); trisMax = std::max(trisMax, c.tris); trisSum += c.tris; msSum += ms; msMax = std::max(msMax, ms);
        totalSkipped += b.skipped;
        std::printf("%-28s %-9s %6zu ucgen %5.1f ms parca %3zu sigmayan %2d kesisme %zu acik %zu manifold %zu%s %s\n", tag.c_str(), lampFamilyId(s.family), c.tris, ms,
                    b.placed.size(), b.skipped, c.cross, c.open, c.nonman, hasLow ? "" : " KISA FAR YOK", c.worst.c_str());
        if (save && !out.empty()) {
            std::string base = out + "/" + tag;
            writeGLB(b.mesh, (base + ".glb").c_str());
            saveLampFile(s, (base + ".vfar").c_str());
        }
    };
    for (int i = 0; i < lampTemplateCount(); ++i) { char t[64]; std::snprintf(t, sizeof(t), "sablon_%02d", i); run(lampTemplate(i), t, true); }
    for (int sd = first; sd < first + n; ++sd) { char t[64]; std::snprintf(t, sizeof(t), "tohum_%04d", sd); run(randomLamp(uint32_t(sd)), t, sd < first + 6); }
    // lamps designed for random cars: every era and build
    for (int era = 1; era <= 4; ++era) for (int build = 0; build <= 2; ++build) for (int sd = first; sd < first + std::max(1, n / 4); ++sd) {
        char t[64]; std::snprintf(t, sizeof(t), "tasarim_d%d_y%d_%04d", era, build, sd); run(designLamp(uint32_t(sd), era, build), t, false);
    }
    for (int k = 0; k < n / 3; ++k) {
        uint32_t a = uint32_t(9000 + k * 7), bb = uint32_t(9500 + k * 11); float t = float((k * 37) % 100) / 100.f;
        char tg[64]; std::snprintf(tg, sizeof(tg), "karisim_%u_%u_%.2f", a, bb, t);
        run(mixLamps(randomLamp(a), randomLamp(bb), t), tg, false);
    }
    // .vfar round trip
    LampSpec s = randomLamp(77); auto bytes = saveLamp(s); LampSpec back; std::string e;
    bool rt = loadLamp(bytes.data(), bytes.size(), back, &e) && saveLamp(back) == bytes;
    std::printf("\nsigmayan parca toplam %d\n", totalSkipped);
    std::printf("\n%d far, %d hatali, %d kurulamadi, %d kisa farsiz | ucgen %zu..%zu ort %zu | kurulum ort %.1f ms en uzun %.1f ms | .vfar %zu bayt, geri okuma %s\n",
                total, bad, fails, noMain, trisMin, trisMax, total - fails ? trisSum / (total - fails) : 0, total - fails ? msSum / (total - fails) : 0, msMax, bytes.size(), rt ? "tamam" : e.c_str());
    return bad || fails ? 1 : 0;
}
