// seamtest.cpp - finds lamps, grilles and bumper inserts that sit across a shut line.
//
// Every part that is fitted onto the skin (headlamps, tail lamps, grille, bumper bays and trims) belongs to what
// it moves with: the body, or one opening panel (a door, the bonnet, the boot lid or tailgate). Where a fitted part
// lies on the skin of a panel that moves differently, a shut line runs under or through it: the lamp is cut by the
// gap, or the panel would swing out through it. For each fitted part the points that lie on the skin (within 9 mm)
// are given to the skin they lie on; the part is reported when more than its share lies on a differently moving skin.
//
//   seamtest valtorre.vkit [first seed] [cars] [lod] [share]
#include "../core/vehgen.h"
#include "../core/vk_taillamp.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
using namespace vg;

namespace {
bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
bool skinPart(const Part& p) {
    return p.name == "Body" || p.name == "Bed" || starts(p.name, "Fender_") || starts(p.name, "Bumper_Cover") || starts(p.name, "Door_") || p.name == "Hood" ||
           p.name == "Trunk_Lid" || p.name == "Tailgate";
}
bool fitted(const Part& p) {
    return starts(p.name, "Headlamp_") || starts(p.name, "Lamp_") || starts(p.name, "Bay_") || starts(p.name, "Taillamp") || starts(p.name, "Grille");
}
// what a part moves with: the body (0) or one opening panel
std::string mover(const Part& p) {
    if (p.kind == PK_STATIC) return "govde";
    if (p.kind == PK_TRUNK) return "bagaj";
    if (p.kind == PK_HOOD) return "kaput";
    return p.name;      // each door on its own
}
struct V3 { double x, y, z; };
V3 sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
// distance from p to triangle abc (Ericson)
double triDist(V3 p, V3 a, V3 b, V3 c) {
    const V3 ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
    const double d1 = dot(ab, ap), d2 = dot(ac, ap);
    auto D = [&](V3 q) { const V3 d = sub(p, q); return std::sqrt(dot(d, d)); };
    if (d1 <= 0 && d2 <= 0) return D(a);
    const V3 bp = sub(p, b); const double d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return D(b);
    const double vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) { const double v = d1 / (d1 - d3); return D({a.x + v * ab.x, a.y + v * ab.y, a.z + v * ab.z}); }
    const V3 cp = sub(p, c); const double d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return D(c);
    const double vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) { const double w = d2 / (d2 - d6); return D({a.x + w * ac.x, a.y + w * ac.y, a.z + w * ac.z}); }
    const double va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) { const double w = (d4 - d3) / ((d4 - d3) + (d5 - d6)); return D({b.x + w * (c.x - b.x), b.y + w * (c.y - b.y), b.z + w * (c.z - b.z)}); }
    const double den = 1 / (va + vb + vc), v = vb * den, w = vc * den;
    return D({a.x + ab.x * v + ac.x * w, a.y + ab.y * v + ac.y * w, a.z + ab.z * v + ac.z * w});
}
}  // namespace

int main(int argc, char** argv) {
    const char* kitPath = argc > 1 ? argv[1] : "valtorre.vkit";
    const unsigned first = argc > 2 ? unsigned(std::atoi(argv[2])) : 1u;
    const int cars = argc > 3 ? std::atoi(argv[3]) : 200, lod = argc > 4 ? std::atoi(argv[4]) : 1;
    const double share = argc > 5 ? std::atof(argv[5]) : 0.12;      // a split lamp's halves reach a few percent over the gap's edge
    auto kit = loadKitFile(kitPath);
    if (!kit) { std::fprintf(stderr, "kit yok\n"); return 2; }
    std::atomic<int> next{0}, badCars{0}, badParts{0};
    std::mutex mx; std::map<std::string, int> kinds; std::vector<std::string> lines;
    auto work = [&] {
        for (;;) {
            const int i = next++; if (i >= cars) return;
            const unsigned seed = first + unsigned(i);
            const Spec s = randomSpec(*kit, seed);
            GenOptions o; o.runtimeBody = true; o.lod = lod;
            const VehicleMesh m = assemble(*kit, s, o);
            // the skin's triangles in a grid of 3 cm cells, each with the mover of its part
            struct T { V3 a, b, c; int g; };
            std::vector<T> tris; std::vector<std::string> groups;
            auto gid = [&](const std::string& g) { for (size_t k = 0; k < groups.size(); ++k) if (groups[k] == g) return int(k); groups.push_back(g); return int(groups.size() - 1); };
            const double C = 0.03;
            std::unordered_map<long long, std::vector<int>> grid;
            auto key = [](int x, int y, int z) { return (static_cast<long long>(x) + 4096) * 67108864LL + (static_cast<long long>(y) + 4096) * 8192LL + (static_cast<long long>(z) + 4096); };
            for (auto& p : m.parts) {
                if (!skinPart(p)) continue;
                const int g = gid(mover(p));
                for (auto& sm : p.submeshes) {
                    if (m.materials[size_t(sm.material)].flags & MF_TRANSPARENT) continue;
                    for (uint32_t k = sm.firstIndex; k + 2 < sm.firstIndex + sm.indexCount; k += 3) {
                        T t; V3* q[3] = {&t.a, &t.b, &t.c};
                        for (int c = 0; c < 3; ++c) { const float* f = p.verts[p.indices[k + c]].pos; *q[c] = {f[0], f[1], f[2]}; }
                        t.g = g; const int id = int(tris.size()); tris.push_back(t);
                        const int x0 = int(std::floor(std::min({t.a.x, t.b.x, t.c.x}) / C)), x1 = int(std::floor(std::max({t.a.x, t.b.x, t.c.x}) / C));
                        const int y0 = int(std::floor(std::min({t.a.y, t.b.y, t.c.y}) / C)), y1 = int(std::floor(std::max({t.a.y, t.b.y, t.c.y}) / C));
                        const int z0 = int(std::floor(std::min({t.a.z, t.b.z, t.c.z}) / C)), z1 = int(std::floor(std::max({t.a.z, t.b.z, t.c.z}) / C));
                        for (int x = x0; x <= x1; ++x) for (int y = y0; y <= y1; ++y) for (int z = z0; z <= z1; ++z) grid[key(x, y, z)].push_back(id);
                    }
                }
            }
            std::string found;
            int nBad = 0;
            for (auto& p : m.parts) {
                if (!fitted(p)) continue;
                const int own = gid(mover(p));
                std::map<int, int> on; int near = 0;
                for (size_t vi = 0; vi < p.verts.size(); vi += 2) {
                    const V3 v{p.verts[vi].pos[0], p.verts[vi].pos[1], p.verts[vi].pos[2]};
                    const int cx = int(std::floor(v.x / C)), cy = int(std::floor(v.y / C)), cz = int(std::floor(v.z / C));
                    double best = 0.009; int bg = -1;
                    for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy) for (int dz = -1; dz <= 1; ++dz) {
                        auto it = grid.find(key(cx + dx, cy + dy, cz + dz)); if (it == grid.end()) continue;
                        for (int id : it->second) { const T& t = tris[size_t(id)]; const double d = triDist(v, t.a, t.b, t.c); if (d < best) { best = d; bg = t.g; } }
                    }
                    if (bg < 0) continue;
                    ++near; ++on[bg];
                }
                if (near < 20) continue;
                int other = 0; std::string where;
                for (auto& kv : on) if (kv.first != own && kv.second > other) { other = kv.second; where = groups[size_t(kv.first)]; }
                if (other > share * near && other >= 8) {
                    ++nBad;
                    char b[160]; std::snprintf(b, sizeof b, " %s(%s) %s ustunde %%%d", p.name.c_str(), groups[size_t(own)].c_str(), where.c_str(), int(100.0 * other / near));
                    found += b;
                    std::lock_guard<std::mutex> g(mx); std::string k = p.name; if (!k.empty() && (k.back() == 'L' || k.back() == 'R')) k.pop_back(); kinds[k + " / " + where]++;
                }
            }
            if (nBad) {
                ++badCars; badParts += nBad;
                char b[200]; std::snprintf(b, sizeof b, "tohum %u %s govde %d stil %d:", seed, s.name, s.geti(P_BODY), s.geti(P_STYLE));
                std::lock_guard<std::mutex> g(mx); lines.push_back(b + found);
            }
        }
    };
    std::vector<std::thread> th; const unsigned nt = std::max(1u, std::thread::hardware_concurrency());
    for (unsigned i = 0; i < nt; ++i) th.emplace_back(work);
    for (auto& t : th) t.join();
    std::sort(lines.begin(), lines.end());
    for (auto& l : lines) std::printf("%s\n", l.c_str());
    std::printf("-- tur\n"); for (auto& kv : kinds) std::printf("%6d  %s\n", kv.second, kv.first.c_str());
    { int cut = 0, moved = 0; tailSeamStats(cut, moved); std::printf("stop: kapak derzi %d stopun bir odasını bölecekti, %d tanesi kaydırıldı, %d tanesi bölünmüş kaldı\n", cut, moved, cut - moved); }
    std::printf("toplam: %d araç, %d tanesinde %d parça derz üstünde (LOD%d, pay > %%%.0f)\n", cars, int(badCars), int(badParts), lod, share * 100);
    return badCars ? 1 : 0;
}
