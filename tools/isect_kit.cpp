// isect_kit - counts parts passing through each other in assembled cars:
// factory look, extreme proportions and every rim design on every body.
//   isect_kit <kit.vkit> [body] [--visible]
//   isect_kit <kit.vkit> <car.vveh> [...]     the generated body of saved cars: every pair that can be seen crossing
#include "../core/vehgen.h"
#include "isect.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <set>
#include <algorithm>
#include <vector>
#include <map>
#include <cstdlib>
using namespace vg;

static isect::Soup soupOf(const VehicleMesh& m) {
    isect::Soup soup;
    auto add = [&](const Part& p, bool mir, const float* off, const std::string& tag) {
        for (auto& sm : p.submeshes) {
            int ob = soup.addObject(tag + p.name + "/" + m.materials[sm.material].name);
            for (uint32_t i = 0; i < sm.indexCount; i += 3) {
                isect::Tri t; t.obj = ob;
                for (int k = 0; k < 3; ++k) {
                    const Vertex& v = p.verts[p.indices[sm.firstIndex + i + k]];
                    t.v[k] = {mir ? -v.pos[0] : v.pos[0], v.pos[1], v.pos[2]};
                    if (off) { t.v[k].x += off[0]; t.v[k].y += off[1]; t.v[k].z += off[2]; }
                }
                soup.tris.push_back(t);
            }
        }
    };
    for (auto& p : m.parts) add(p, false, nullptr, "");
    static const char* wn[4] = {"WFL:", "WFR:", "WRL:", "WRR:"};
    for (int k = 0; k < 4; ++k)
        for (auto& p : (m.wheels[k].front || m.wheelRear.empty()) ? m.wheel : m.wheelRear) add(p, m.wheels[k].leftSide, m.wheels[k].pos, wn[k]);
    return soup;
}

struct Count { std::map<std::string, size_t> visPairs; std::vector<char> visFlags; size_t all = 0, wheel = 0, rimCal = 0, vis = 0, body = 0, wb = 0, wbVis = 0; isect::Result r; isect::Soup s; };
static Count measure(const Kit& kit, const Spec& s, bool vis, bool runtime = false) {
    Count c;
    GenOptions o; o.runtimeBody = runtime;
    VehicleMesh m = assemble(kit, s, o);
    c.s = soupOf(m);
    c.r = isect::count(c.s, 0.03f, 0.0005f, false);
    c.all = c.r.crossPairs;
    for (auto& h : c.r.hits) {
        bool wa = c.s.names[h.a][0] == 'W' && c.s.names[h.a][3] == ':', wb = c.s.names[h.b][0] == 'W' && c.s.names[h.b][3] == ':';
        if (wa && wb && c.s.names[h.a].substr(0, 4) == c.s.names[h.b].substr(0, 4)) {             // inside one wheel
            c.wheel++;
            const std::string &na = c.s.names[h.a], &nb = c.s.names[h.b];
            bool rimA = na.find(":Rim/") != std::string::npos, rimB = nb.find(":Rim/") != std::string::npos;
            bool calA = na.find("Caliper") != std::string::npos, calB = nb.find("Caliper") != std::string::npos;
            if ((rimA && calB) || (rimB && calA)) c.rimCal++;
        }
        else if (wa || wb) c.wb++;                                                                   // wheel vs body / other wheel
        else c.body++;
    }
    if (vis) {
        std::vector<char> see(c.s.names.size(), 0);
        for (size_t i = 0; i < see.size(); ++i) {
            const std::string& n = c.s.names[i];
            see[i] = n.find("/Glass") != std::string::npos || n.find("Lens") != std::string::npos;
        }
        for (auto& mt : m.materials) (void)mt;
        auto v = isect::visible(c.s, c.r.hits, see);
        c.visFlags = v;
        for (size_t i = 0; i < v.size(); ++i) {
            const std::string &na = c.s.names[c.r.hits[i].a], &nb = c.s.names[c.r.hits[i].b];
            bool wa = na[3] == ':', wb2 = nb[3] == ':';
            if (!v[i]) continue;
            if (wa && wb2 && na.substr(0, 4) == nb.substr(0, 4)) continue;   // tyre seated on rim etc.
            if (wa || wb2) c.wbVis++; else { c.vis++; c.visPairs[na < nb ? na + " x " + nb : nb + " x " + na]++; }
        }
    }
    return c;
}

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    std::string err;
    auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::printf("%s\n", err.c_str()); return 1; }
    bool vis = false; int only = -1;
    if (argc > 2 && std::strstr(argv[2], ".vveh")) {
        for (int i = 2; i < argc; ++i) {
            Spec s; std::string e; if (!loadSpecFile(argv[i], s, &e)) { std::printf("%s: %s\n", argv[i], e.c_str()); return 1; }
            Count c = measure(*kit, s, true, true);
            std::printf("%s: visible body-body %zu, wheel-body %zu, rim-caliper %zu\n", argv[i], c.vis, c.wbVis, c.rimCal);
            std::vector<std::pair<size_t, std::string>> v; for (auto& q : c.visPairs) v.push_back({q.second, q.first});
            std::sort(v.rbegin(), v.rend()); for (auto& q : v) std::printf("   %5zu %s\n", q.first, q.second.c_str());
        }
        return 0;
    }
    for (int i = 2; i < argc; ++i) { if (!std::strcmp(argv[i], "--visible")) vis = true; else only = std::atoi(argv[i]); }
    for (int b = 0; b < kitBodyCount(*kit); ++b) {
        if (only >= 0 && b != only) continue;
        Spec f = factorySpec(*kit, b);
        Count base = measure(*kit, f, vis);
        if (getenv("ISECT_VIS_TOP")) {
            std::vector<std::pair<size_t, std::string>> v;
            for (auto& kv : base.visPairs) v.push_back({kv.second, kv.first});
            std::sort(v.rbegin(), v.rend());
            for (size_t i = 0; i < v.size() && i < 20; ++i) std::printf("      visible %5zu %s\n", v[i].first, v[i].second.c_str());
            return 0;
        }
        Spec hi = f, lo = f;
        for (int p : {P_FRONT_OH, P_REAR_OH, P_WHEELBASE, P_WIDTH, P_ROOF, P_RIDE, P_WHEEL_SIZE, P_TRACK}) {
            if (getenv("ISECT_PARAM") && atoi(getenv("ISECT_PARAM")) != p) continue;
            hi.q[p] = 255; lo.q[p] = 0;
        }
        Count H = measure(*kit, hi, vis), Lo = measure(*kit, lo, vis);
        // pairs that the bend created (not present in the factory car), same triangle ids
        // object pairs (part/material) that touch after the bend but did not touch in the factory car
        std::set<std::string> fs;
        auto key = [](const Count& c, const isect::Result::Hit& h) {
            std::string a = c.s.names[h.a], b = c.s.names[h.b];
            if (a > b) std::swap(a, b);
            return a + " x " + b;
        };
        for (auto& h : base.r.hits) fs.insert(key(base, h));
        size_t newVisible = 0;
        auto fresh = [&](const Count& c, size_t& nBody, size_t& nWheel) {
            nBody = nWheel = 0;
            std::set<std::string> seen;
            for (size_t hi2 = 0; hi2 < c.r.hits.size(); ++hi2) {
                auto& h = c.r.hits[hi2];
                std::string k = key(c, h);
                if (!fs.count(k) && hi2 < c.visFlags.size() && c.visFlags[hi2]) newVisible++;
                if (fs.count(k) || seen.count(k)) continue;
                seen.insert(k);
                bool wa = c.s.names[h.a][3] == ':', wb2 = c.s.names[h.b][3] == ':';
                if (wa || wb2) nWheel++; else nBody++;
                if (getenv("ISECT_DETAIL")) std::printf("      new object pair: %s\n", k.c_str());
            }
        };
        size_t hb, hw, lb, lw; fresh(H, hb, hw); fresh(Lo, lb, lw);

        auto pr = [](const char* t, const Count& c) { std::printf("  %s body-body %6zu  wheel-body %4zu  (visible from outside: body-body %zu, wheel-body %zu)", t, c.body, c.wb, c.vis, c.wbVis); };
        std::printf("%-8s", kitBodyName(*kit, b)); pr("factory", base); std::printf("\n        "); pr("max    ", H); std::printf("\n        "); pr("min    ", Lo);
        std::printf("\n         new touching part pairs vs factory: max body %zu wheel %zu | min body %zu wheel %zu | their hits visible from outside: %zu\n", hb, hw, lb, lw, newVisible);
        // every rim on this body (wheel pairs only)
        std::string line;
        for (int w = 0; w < kitWheelCount(*kit); ++w) {
            Spec ws = f; ws.seti(P_WHEEL, w);
            Count c = measure(*kit, ws, false);
            char buf[64]; std::snprintf(buf, sizeof(buf), " %s:%zu/%zu", kitWheelName(*kit, w), c.wb, c.rimCal);
            line += buf;
        }
        std::printf("         rim swap, wheel-body / rim-caliper pairs:%s\n", line.c_str());
        std::fflush(stdout);
    }
}
