// skintest <kit> <araba.vveh> [lod]: does anything come up through the skin that should lie under it?
// Every corner of a part that is neither paint nor glass is measured against the sheet nearest to it. If it stands above that sheet and the
// ring of skin around it is unbroken, it pokes through: a strap under the rear deck, a gap strip, a bracket. Badges and what is
// bolted on from outside (mirror feet) are meant to stand there.
#include "vehgen.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <unordered_map>
#include <vector>
using namespace vg;
typedef std::array<double, 3> P3;
static P3 operator-(const P3& a, const P3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
static P3 along(const P3& a, const P3& d, double t) { return {a[0] + t * d[0], a[1] + t * d[1], a[2] + t * d[2]}; }
static double dot(const P3& a, const P3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static P3 cross(const P3& a, const P3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
struct Tri { P3 a, b, c, n; bool skin; bool holds(const P3& p) const { return dot(cross(b - a, p - a), n) >= 0 && dot(cross(c - b, p - b), n) >= 0 && dot(cross(a - c, p - c), n) >= 0; } };

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("skintest <kit> <araba.vveh> [lod]\n"); return 2; }
    std::string err; auto kit = loadKitFile(argv[1], &err); Spec s; if (!kit || !loadSpecFile(argv[2], s, &err)) { std::printf("%s\n", err.c_str()); return 2; }
    GenOptions o; o.runtimeBody = true; o.lod = argc > 3 ? std::atoi(argv[3]) : 0; const VehicleMesh m = assemble(*kit, s, o);
    const double cell = .04; std::unordered_map<long, std::vector<int>> grid; std::vector<Tri> tris;
    auto key = [&](int x, int y, int z) { return (long(x + 500) * 1000 + (y + 500)) * 1000 + (z + 500); }; auto slot = [&](double q) { return int(std::floor(q / cell)); };
    auto at = [](const Vertex& v) { return P3{v.pos[0], v.pos[1], v.pos[2]}; };
    // the second colour and the black frames of the windows are skin too where they are on the outside: a roof, a pillar, a lid
    auto panel = [](const std::string& p) { for (const char* k : {"Body", "Hood", "Door", "Trunk_Lid", "Fender", "Quarter", "Bumper_Cover", "Roof"}) if (p.find(k) == 0) return true; return false; };
    auto isSkin = [&](const std::string& n, const std::string& part) { return n.find("Paint_Body") == 0 || n.find("Glass") != std::string::npos || ((n.find("Paint_Second") == 0 || n.find("Plastic_Black_Gloss") == 0) && panel(part)); };
    auto outside = [](const std::string& p) { return p.find("Mirror") == 0 || p.find("Badge") == 0 || p.find("Wheel") == 0; };
    for (auto& p : m.parts) for (auto& sm : p.submeshes) if (!outside(p.name)) for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) {
        Tri t{at(p.verts[p.indices[i]]), at(p.verts[p.indices[i + 1]]), at(p.verts[p.indices[i + 2]]), {}, isSkin(m.materials[sm.material].name, p.name)}; t.n = cross(t.b - t.a, t.c - t.a); const double l = std::sqrt(dot(t.n, t.n)); if (l < 1e-12) continue; for (double& q : t.n) q /= l;
        int lo[3], hi[3]; for (size_t k = 0; k < 3; ++k) { lo[k] = slot(std::min({t.a[k], t.b[k], t.c[k]})) - 1; hi[k] = slot(std::max({t.a[k], t.b[k], t.c[k]})) + 1; }
        for (int x = lo[0]; x <= hi[0]; ++x) for (int y = lo[1]; y <= hi[1]; ++y) for (int z = lo[2]; z <= hi[2]; ++z) grid[key(x, y, z)].push_back(int(tris.size())); tris.push_back(t);
    }
    auto first = [&](const P3& from, const P3& dir) { const double far = .075; double best = far; int hit = -1; long last = -1;
        for (double u = 0; u < far; u += .01) { const P3 p = along(from, dir, u); const long k = key(slot(p[0]), slot(p[1]), slot(p[2])); if (k == last) continue; last = k; auto it = grid.find(k); if (it == grid.end()) continue;
            for (int id : it->second) { const Tri& t = tris[size_t(id)]; const double d = dot(dir, t.n); if (std::fabs(d) < 1e-9) continue; const double w = dot(t.a - from, t.n) / d; if (w >= 0 && w < best && t.holds(along(from, dir, w))) { best = w; hit = id; } } }
        return hit; };
    // eight looks down at the sheet, 9 mm around the point: all of them must land on skin that runs on the same way
    auto ringed = [&](const P3& p, const P3& n) { P3 a = cross(n, std::fabs(n[1]) < .9 ? P3{0, 1, 0} : P3{1, 0, 0}); const double l = std::sqrt(dot(a, a)); for (double& q : a) q /= l; const P3 b = cross(n, a), down{-n[0], -n[1], -n[2]};
        for (int i = 0; i < 8; ++i) { const double w = i * .78539816; const int id = first(along(along(along(p, n, .035), a, .009 * std::cos(w)), b, .009 * std::sin(w)), down); if (id < 0 || !tris[size_t(id)].skin || dot(tris[size_t(id)].n, n) < .95) return false; } return true; };
    // a lamp in a pod of its own stands well clear of the sheet, and is meant to
    // a gap line drawn round a flush handle lies half a millimetre on the sheet: that is how it shows
    struct Found { int n = 0; double most = 0; P3 p{}; }; std::map<std::string, Found> bad;
    for (auto& p : m.parts) for (auto& sm : p.submeshes) { const std::string& mat = m.materials[sm.material].name; if (outside(p.name) || isSkin(mat, p.name)) continue;
        for (uint32_t i = sm.firstIndex; i < sm.firstIndex + sm.indexCount; ++i) { const P3 q = at(p.verts[p.indices[i]]); auto it = grid.find(key(slot(q[0]), slot(q[1]), slot(q[2]))); if (it == grid.end()) continue; double best = .04; int id = -1;
            for (int k : it->second) { const Tri& t = tris[size_t(k)]; if (!t.skin) continue; const double d = dot(q - t.a, t.n); if (std::fabs(d) < std::fabs(best) && t.holds(along(q, t.n, -d))) { best = d; id = k; } }
            if (id < 0 || best < (mat == "Panel_Gap" ? .0007 : .0002) || (best > .012 && p.name.find("Headlamp") == 0) || !ringed(q, tris[size_t(id)].n)) continue; // another sheet lies over it: nobody sees it. Five looks side by side, for a single one can slip between two triangles
            bool under = false; for (int j = 0; j < 5 && !under; ++j) { const P3 up = tris[size_t(id)].n; P3 side = cross(up, std::fabs(up[1]) < .9 ? P3{0, 1, 0} : P3{1, 0, 0}); if (j > 2) side = cross(up, side); P3 o = along(along(q, up, .0004), side, j == 0 ? 0 : j % 2 ? .0012 : -.0012); for (int k = 0; k < 6 && !under; ++k) { const int hit = first(o, up); if (hit < 0) break; const Tri& t = tris[size_t(hit)]; under = t.skin; o = along(o, up, dot(t.a - o, t.n) / dot(up, t.n) + .0004); } }
            if (under) continue;
            Found& f = bad[p.name + " / " + mat]; ++f.n; if (best > f.most) { f.most = best; f.p = q; } } }
    std::printf("%s LOD%d: %s\n", s.name, o.lod, bad.empty() ? "sacdan taşan parça yok" : "sacdan taşan parça var"); for (auto& f : bad) std::printf("  %-44s %5d köşe, en çok %.1f mm  (%.3f %.3f %.3f)\n", f.first.c_str(), f.second.n, 1000 * f.second.most, f.second.p[0], f.second.p[1], f.second.p[2]);
    return bad.empty() ? 0 : 1;
}
