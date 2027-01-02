// fartest <kit> <araba.vveh> [lod]: does anything of a lamp stand out of the car?
// skintest looks at the sheet; a lamp's own insides it lets pass. Here every corner of what belongs behind a lens (bowl, bulb, ring, tray)
// looks forwards and sideways (backwards at the tail). Behind its lens or under the sheet each look ends on glass or paint. One that gets
// away means the corner is in the open; how far it stands from the nearest glass or paint is what counts. A bezel lies on the skin within a
// finger's breadth, a bowl that runs on where the nose bends away does not. Pods and rings of trim or paint are bodywork: not looked at, and what lies inside of one is covered by it.
#include "vehgen.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
using namespace vg;
typedef std::array<double, 3> P3;
static P3 operator-(const P3& a, const P3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
static P3 along(const P3& a, const P3& d, double t) { return {a[0] + t * d[0], a[1] + t * d[1], a[2] + t * d[2]}; }
static double dot(const P3& a, const P3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static P3 cross(const P3& a, const P3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
struct Tri { P3 a, b, c; double lo[3], hi[3]; P3 n; };
// how far p is from a triangle
static double away(const P3& p, const Tri& t) {
    const P3 ab = t.b - t.a, ac = t.c - t.a, ap = p - t.a; const double d1 = dot(ab, ap), d2 = dot(ac, ap); auto len = [&](const P3& q) { const P3 d = p - q; return std::sqrt(dot(d, d)); }; if (d1 <= 0 && d2 <= 0) return len(t.a);
    const P3 bp = p - t.b; const double d3 = dot(ab, bp), d4 = dot(ac, bp); if (d3 >= 0 && d4 <= d3) return len(t.b); const double vc = d1 * d4 - d3 * d2; if (vc <= 0 && d1 >= 0 && d3 <= 0) return len(along(t.a, ab, d1 / (d1 - d3)));
    const P3 cp = p - t.c; const double d5 = dot(ab, cp), d6 = dot(ac, cp); if (d6 >= 0 && d5 <= d6) return len(t.c); const double vb = d5 * d2 - d1 * d6; if (vb <= 0 && d2 >= 0 && d6 <= 0) return len(along(t.a, ac, d2 / (d2 - d6)));
    const double va = d3 * d6 - d5 * d4; if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) return len(along(t.b, t.c - t.b, (d4 - d3) / ((d4 - d3) + (d5 - d6)))); const double k = 1 / (va + vb + vc); return len(along(along(t.a, ab, vb * k), ac, vc * k));
}

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("fartest <kit> <araba.vveh> [lod]\n"); return 2; }
    std::string err; auto kit = loadKitFile(argv[1], &err); Spec s; if (!kit || !loadSpecFile(argv[2], s, &err)) { std::printf("%s\n", err.c_str()); return 2; }
    GenOptions o; o.runtimeBody = true; o.lod = argc > 3 ? std::atoi(argv[3]) : 0; const VehicleMesh m = assemble(*kit, s, o); const double limit = .015;
    auto at = [](const Vertex& v) { return P3{v.pos[0], v.pos[1], v.pos[2]}; }; auto has = [](const std::string& a, const char* b) { return a.find(b) != std::string::npos; };
    // 1 front, -1 rear, 0 no lamp. Lit things carry the name of their light, not of their lamp
    auto end = [&](const Part& p) { const std::string& n = p.name; if (has(n, "Mirror") || has(n, "Vent") || has(n, "Mesh") || has(n, "Panel") || has(n, "High_Brake") || has(n, "Repeater")) return 0; if (has(n, "Headlamp") || n.find("Lamp_") == 0) return 1; if (has(n, "Taillamp") || has(n, "Tail_")) return -1; return 0; };
    auto clear = [&](const std::string& mat) { return has(mat, "Glass") || has(mat, "Lens") || has(mat, "Frit"); };
    std::vector<Tri> skin[2]; for (auto& p : m.parts) for (auto& sm : p.submeshes) { const std::string& mat = m.materials[sm.material].name; const int e = end(p); if (e ? !clear(mat) && !has(p.name, "_Lens") && !(has(mat, "Paint_") || has(mat, "Trim_")) : !(has(mat, "Paint") || has(mat, "Plastic") || has(mat, "Glass") || has(mat, "Trim") || has(mat, "Chrome") || has(mat, "Carbon"))) continue;
        for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) { Tri t{at(p.verts[p.indices[i]]), at(p.verts[p.indices[i + 1]]), at(p.verts[p.indices[i + 2]]), {}, {}, {}}; t.n = cross(t.b - t.a, t.c - t.a); { const float* n = p.verts[p.indices[i]].nrm; if (dot(t.n, P3{n[0], n[1], n[2]}) < 0) for (double& w : t.n) w = -w; } for (size_t k = 0; k < 3; ++k) { t.lo[k] = std::min({t.a[k], t.b[k], t.c[k]}); t.hi[k] = std::max({t.a[k], t.b[k], t.c[k]}); } if (std::fabs(t.a[2]) > .9) skin[t.a[2] < 0].push_back(t); } }
    // for every look the skin is sorted into squares across it, so that a ray meets only what lies in its own square
    struct Look { P3 d, u, v; std::map<std::pair<int, int>, std::vector<int>> at; }; const double cell = .02; std::vector<Look> looks[2];
    for (int e = 0; e < 2; ++e) for (P3 d : {P3{.02, .01, 1}, P3{.5, .02, .87}, P3{.87, .02, .5}, P3{.35, .35, .87}, P3{1, .03, .02}}) { if (e) d[2] = -d[2]; const double l = std::sqrt(dot(d, d)); for (double& q : d) q /= l; Look k; k.d = d; k.u = cross(d, P3{0, 1, 0}); const double w = std::sqrt(dot(k.u, k.u)); for (double& q : k.u) q /= w; k.v = cross(k.u, d);
        for (int i = 0; i < int(skin[e].size()); ++i) { const Tri& t = skin[e][size_t(i)]; const double x[3] = {dot(t.a, k.u), dot(t.b, k.u), dot(t.c, k.u)}, y[3] = {dot(t.a, k.v), dot(t.b, k.v), dot(t.c, k.v)}; const auto [x0, x1] = std::minmax_element(x, x + 3); const auto [y0, y1] = std::minmax_element(y, y + 3); for (int a = int(std::floor((*x0 - 1e-5) / cell)); a <= int(std::floor((*x1 + 1e-5) / cell)); ++a) for (int b = int(std::floor((*y0 - 1e-5) / cell)); b <= int(std::floor((*y1 + 1e-5) / cell)); ++b) k.at[{a, b}].push_back(i); } looks[e].push_back(std::move(k)); }
    auto free = [&](int e, const Look& k, const P3& q) { const auto f = k.at.find({int(std::floor(dot(q, k.u) / cell)), int(std::floor(dot(q, k.v) / cell))}); if (f == k.at.end()) return true; for (int i : f->second) { const Tri& t = skin[e][size_t(i)]; const P3 e1 = t.b - t.a, e2 = t.c - t.a, h = cross(k.d, e2); const double D = dot(e1, h); if (std::fabs(D) < 1e-14) continue; const P3 r = q - t.a; const double u = dot(r, h) / D; if (u < -1e-6 || u > 1.000001) continue; const P3 g = cross(r, e1); const double v = dot(k.d, g) / D; if (v < -1e-6 || u + v > 1.000001) continue; if (dot(e2, g) / D > -1e-5) return false; } return true; };
    struct Found { int n = 0; double most = 0; P3 p{}; int look = 0; }; std::map<std::string, Found> bad;
    for (auto& p : m.parts) { const int e = end(p); if (!e) continue; for (auto& sm : p.submeshes) { const std::string& mat = m.materials[sm.material].name; if (clear(mat) || has(p.name, "_Lens") || (mat.find("Lamp_") != 0 && mat.find("Tail_") != 0)) continue; std::vector<uint32_t> ids(p.indices.begin() + sm.firstIndex, p.indices.begin() + sm.firstIndex + sm.indexCount); std::sort(ids.begin(), ids.end()); ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
        std::map<std::array<int, 3>, bool> done; for (uint32_t i : ids) { const P3 q = at(p.verts[i]); if (q[0] < -.02) continue; const std::array<int, 3> c{int(std::floor(q[0] / .004)), int(std::floor(q[1] / .004)), int(std::floor(q[2] / .004))}; if (done.count(c)) continue; done[c] = true; const auto& T = skin[e < 0]; 
            int open = 0; for (auto& k : looks[e < 0]) open += free(e < 0, k, q); if (open < 5) continue;      // one look can slip out through a shut line, and a lamp in a pocket of the bumper sees the pocket's walls
            double best = 1; const Tri* on = nullptr; for (auto& t : T) { bool far = false; for (size_t k = 0; k < 3 && !far; ++k) far = q[k] < t.lo[k] - best || q[k] > t.hi[k] + best; if (far) continue; const double w = away(q, t); if (w < best) { best = w; on = &t; } } if (!on || dot(q - on->a, on->n) < 0) continue;      if (best < (argc > 4 ? std::atof(argv[4]) : limit)) continue; Found& f = bad[p.name + " / " + mat]; ++f.n; if (best > f.most) { f.most = best; f.p = q; f.look = open; } } } }
    std::printf("%s LOD%d: %s\n", s.name, o.lod, bad.empty() ? "lambadan taşan parça yok" : "lambadan taşan parça var"); for (auto& f : bad) std::printf("  %-44s %5d yer, en çok %.1f mm  (%.3f %.3f %.3f) %d/5 bakış açıkta\n", f.first.c_str(), f.second.n, 1000 * f.second.most, f.second.p[0], f.second.p[1], f.second.p[2], f.second.look);
    return bad.empty() ? 0 : 1;
}
