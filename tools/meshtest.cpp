// meshtest - runtime half body mesher (core/vk_bodymesh) on every archetype: timing, label areas, turned triangles.
//   meshtest <outdir> [lodScale] [slug ...]     writes <outdir>/<slug>.json in the format of tools/blender_gen/mesh_ref.py
#include "../core/vk_bodymesh.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
using namespace vg::gen;
int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: meshtest <outdir> [lodScale] [slug ...]\n"); return 1; }
    std::string out = argv[1];
    double f = argc > 2 ? std::atof(argv[2]) : 1.0;
    int bad = 0;
    for (int a = 0; a < ARCHETYPE_COUNT; ++a) {
        const Archetype& cfg = ARCHETYPES[a];
        bool want = argc <= 3;
        for (int i = 3; i < argc; ++i) if (!std::strcmp(argv[i], cfg.slug)) want = true;
        if (!want) continue;
        auto t0 = std::chrono::high_resolution_clock::now();
        Design d = resolve(cfg);
        Body b(d);
        auto t1 = std::chrono::high_resolution_clock::now();
        HalfMesh m = buildHalf(b, MeshDensity().scaled(f));
        double area[LB_COUNT] = {}; int tris[LB_COUNT] = {};
        for (size_t k = 0; k < m.T.size(); ++k) {
            const Vec3 &p = m.P[size_t(m.T[k][0])], &q = m.P[size_t(m.T[k][1])], &r = m.P[size_t(m.T[k][2])];
            double ux = q.x - p.x, uy = q.y - p.y, uz = q.z - p.z, vx = r.x - p.x, vy = r.y - p.y, vz = r.z - p.z;
            double cx = uy * vz - uz * vy, cy = uz * vx - ux * vz, cz = ux * vy - uy * vx;
            area[m.L[k]] += 0.5 * std::sqrt(cx * cx + cy * cy + cz * cz); tris[m.L[k]]++;
        }
        std::printf("%-8s body %.1f ms, mesh %.1f ms, %zu verts, %zu tris, turned %d\n", cfg.slug,
                    std::chrono::duration<double, std::milli>(t1 - t0).count(), m.ms, m.P.size(), m.T.size(), m.turned);
        if (m.turned) ++bad;
        FILE* fo = std::fopen((out + "/" + cfg.slug + ".json").c_str(), "w");
        if (!fo) continue;
        std::fprintf(fo, "{\"slug\": \"%s\", \"verts\": %zu, \"tris\": %zu, \"turned\": %d, \"ms\": %.1f, \"labels\": {", cfg.slug, m.P.size(), m.T.size(), m.turned, m.ms);
        bool first = true;
        for (int l = 0; l < LB_COUNT; ++l) if (tris[l]) {
            std::fprintf(fo, "%s\"%s\": {\"tris\": %d, \"area\": %.9f}", first ? "" : ", ", labelName(l), tris[l], area[l]);
            first = false;
        }
        std::fprintf(fo, "}}\n");
        std::fclose(fo);
    }
    return bad ? 2 : 0;
}
