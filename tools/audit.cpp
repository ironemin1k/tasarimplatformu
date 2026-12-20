// audit - lists the defects of every factory body in the kit, the way a viewer outside the car
// would meet them:
//   crossing spots  places where two parts pass through each other and the crossing can be
//                   seen from outside, from above the ground (glass counts as see-through);
//                   hits closer than 4 cm form one spot
//   slivers         triangles thinner than 0.05 mm across (they shade badly and fold first)
//   zero area       triangles with no area at all
// Output: one line per spot (biggest first) and a summary per body. With --strict the exit code
// is 1 when any body has a visible crossing spot of 3 hits or more.
//   audit <kit.vkit> [body] [--lod n] [--csv out.csv] [--strict]
#include "../core/vehgen.h"
#include "isect.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
using namespace vg;

static isect::Soup soupOf(const VehicleMesh& m, std::vector<char>& seeThrough) {
    isect::Soup soup;
    auto add = [&](const Part& p, bool mir, const float* off, const std::string& tag) {
        for (auto& sm : p.submeshes) {
            const Material& mt = m.materials[sm.material];
            int ob = soup.addObject(tag + p.name + "/" + mt.name);
            seeThrough.push_back((mt.flags & MF_TRANSPARENT) != 0 || mt.role == R_GLASS);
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

struct Spot { std::string pair; float c[3] = {0, 0, 0}; int hits = 0; float lo[3], hi[3]; };

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "audit <kit.vkit> [body] [--lod n] [--csv out.csv]\n"); return 2; }
    std::string err;
    auto kit = loadKitFile(argv[1], &err);
    if (!kit) { std::fprintf(stderr, "%s\n", err.c_str()); return 2; }
    int only = -1; GenOptions o; o.lod = 0; FILE* csv = nullptr; bool strict = false;
    for (int i = 2; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--lod") && i + 1 < argc) o.lod = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--csv") && i + 1 < argc) csv = std::fopen(argv[++i], "w");
        else if (!std::strcmp(argv[i], "--strict")) strict = true;
        else only = std::atoi(argv[i]);
    }
    if (csv) std::fprintf(csv, "body,pair,hits,x,y,z,size_cm\n");
    int bad = 0;
    for (int b = 0; b < kitBodyCount(*kit); ++b) {
        if (only >= 0 && b != only) continue;
        VehicleMesh m = assemble(*kit, factorySpec(*kit, b), o);
        // slivers and zero-area triangles
        size_t slivers = 0, zero = 0, tris = 0;
        for (auto& p : m.parts)
            for (size_t i = 0; i + 2 < p.indices.size(); i += 3) {
                const float *a = p.verts[p.indices[i]].pos, *bb = p.verts[p.indices[i + 1]].pos, *c = p.verts[p.indices[i + 2]].pos;
                float e1[3] = {bb[0] - a[0], bb[1] - a[1], bb[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
                float ar = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                float L = 0;
                const float* P[3] = {a, bb, c};
                for (int k = 0; k < 3; ++k) { const float *x = P[k], *y = P[(k + 1) % 3]; L = std::max(L, std::sqrt((x[0] - y[0]) * (x[0] - y[0]) + (x[1] - y[1]) * (x[1] - y[1]) + (x[2] - y[2]) * (x[2] - y[2]))); }
                ++tris;
                if (ar < 1e-12f) ++zero;
                else if (L > 0 && ar / L < 0.00005f) ++slivers;   // height = area*2/L = |n|/L
            }
        // visible crossings, grouped into spots
        std::vector<char> see;
        isect::Soup s = soupOf(m, see);
        auto r = isect::count(s, 0.03f, 0.0005f, false);
        // views from above the ground only (up to 5 degrees below the horizon: the car is seen
        // from a low camera, never from under the floor)
        auto vis = isect::visible(s, r.hits, see, 160, 900, 0.004f, 0.09f);
        std::vector<Spot> spots;
        std::map<std::string, std::vector<int>> byPair;   // pair -> spot ids
        for (size_t i = 0; i < r.hits.size(); ++i) {
            if (!vis[i]) continue;
            auto& h = r.hits[i];
            std::string na = s.names[h.a], nb = s.names[h.b];
            bool wa = na.size() > 3 && na[3] == ':', wb = nb.size() > 3 && nb[3] == ':';
            if (wa && wb && na.substr(0, 4) == nb.substr(0, 4)) continue;   // tyre seated on its rim
            if (na > nb) std::swap(na, nb);
            std::string key = na + " x " + nb;
            int found = -1;
            for (int id : byPair[key]) {
                Spot& sp = spots[id];
                float dx = h.p.x - sp.c[0] / sp.hits, dy = h.p.y - sp.c[1] / sp.hits, dz = h.p.z - sp.c[2] / sp.hits;
                bool near = h.p.x > sp.lo[0] - 0.04f && h.p.x < sp.hi[0] + 0.04f && h.p.y > sp.lo[1] - 0.04f && h.p.y < sp.hi[1] + 0.04f &&
                            h.p.z > sp.lo[2] - 0.04f && h.p.z < sp.hi[2] + 0.04f;
                (void)dx; (void)dy; (void)dz;
                if (near) { found = id; break; }
            }
            if (found < 0) {
                Spot sp; sp.pair = key;
                sp.lo[0] = sp.hi[0] = h.p.x; sp.lo[1] = sp.hi[1] = h.p.y; sp.lo[2] = sp.hi[2] = h.p.z;
                found = int(spots.size()); spots.push_back(sp); byPair[key].push_back(found);
            }
            Spot& sp = spots[found];
            sp.c[0] += h.p.x; sp.c[1] += h.p.y; sp.c[2] += h.p.z; sp.hits++;
            sp.lo[0] = std::min(sp.lo[0], h.p.x); sp.lo[1] = std::min(sp.lo[1], h.p.y); sp.lo[2] = std::min(sp.lo[2], h.p.z);
            sp.hi[0] = std::max(sp.hi[0], h.p.x); sp.hi[1] = std::max(sp.hi[1], h.p.y); sp.hi[2] = std::max(sp.hi[2], h.p.z);
        }
        std::sort(spots.begin(), spots.end(), [](const Spot& a, const Spot& b) { return a.hits > b.hits; });
        int real = 0;
        for (auto& sp : spots) if (sp.hits >= 3) ++real;
        std::printf("%-8s %zu ucgen | disaridan gorunen kesisme noktasi %d (3+ isabet), toplam gorunen isabet %zu | ince ucgen %zu, alansiz %zu\n",
                    kitBodyName(*kit, b), tris, real, size_t(std::count(vis.begin(), vis.end(), 1)), slivers, zero);
        int shown = 0;
        for (auto& sp : spots) {
            if (sp.hits < 3) break;
            float c[3] = {sp.c[0] / sp.hits, sp.c[1] / sp.hits, sp.c[2] / sp.hits};
            float size = std::max({sp.hi[0] - sp.lo[0], sp.hi[1] - sp.lo[1], sp.hi[2] - sp.lo[2]}) * 100;
            if (shown++ < 25) std::printf("   %5d  (%6.3f %6.3f %6.3f) %5.1f cm  %s\n", sp.hits, c[0], c[1], c[2], size, sp.pair.c_str());
            if (csv) std::fprintf(csv, "%s,\"%s\",%d,%.3f,%.3f,%.3f,%.1f\n", kitBodyName(*kit, b), sp.pair.c_str(), sp.hits, c[0], c[1], c[2], size);
        }
        if (real) ++bad;
        std::fflush(stdout);
    }
    if (csv) std::fclose(csv);
    return strict && bad ? 1 : 0;
}
