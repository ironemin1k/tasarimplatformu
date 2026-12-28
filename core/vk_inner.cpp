// vk_inner.cpp - the structure behind the bumpers, built to fit the skin of the car at hand.
#include "vk_inner.h"
#include "vk_parts.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace vg {
using namespace shop;
namespace {
bool begins(const std::string& s, const char* p) { return s.compare(0, std::strlen(p), p) == 0; }

// How far out something may stand at (x, y) without touching what is in front of it: the inner face of cover, grille and lamps,
// kept in 25 mm squares. dir +1 looks at the nose, -1 at the tail; z is measured outwards.
struct Room {
    static constexpr double g = .025; static constexpr int NX = 44, NY = 60; double dir; std::vector<double> z;
    explicit Room(double d) : dir(d), z(size_t(NX * NY), 9) {}
    static int ix(double x) { return std::clamp(int(std::fabs(x) / g), 0, NX - 1); }
    static int iy(double y) { return std::clamp(int(y / g), 0, NY - 1); }
    void hit(V p) { if (dir * p.z < .4) return; double& q = z[size_t(ix(p.x) + NX * iy(p.y))]; q = std::min(q, dir * p.z); }
    void take(const Part& p, uint32_t from, uint32_t n) {
        for (uint32_t t = from; t + 2 < from + n; t += 3) { V a[3]; for (int k = 0; k < 3; ++k) { const float* q = p.verts[p.indices[t + uint32_t(k)]].pos; a[k] = {q[0], q[1], q[2]}; }
            const int s = std::min(30, 1 + int(std::max({len(a[1] - a[0]), len(a[2] - a[0]), len(a[2] - a[1])}) / (.8 * g))); for (int i = 0; i <= s; ++i) for (int j = 0; j <= s - i; ++j) hit(a[0] + (a[1] - a[0]) * (double(i) / s) + (a[2] - a[0]) * (double(j) / s)); }
    }
    double at(double x0, double x1, double y0, double y1) const { double b = 9; for (int j = iy(y0); j <= iy(y1); ++j) for (int i = ix(x0); i <= ix(x1); ++i) b = std::min(b, z[size_t(i + NX * j)]); return b; }
};

struct Paints { int steel, coat, alu, black, rubber, fin, wire, tank, jamb, copper; };

// a pressed channel along a line: outline (across, up) swept along x; ends closed
void pressed(Msh& m, const std::vector<V>& at, const std::vector<P2>& pr, V up, int mat) { const size_t f0 = m.F.size(); sweep(m, at, up, pr, [](double) { return 1.0; }, mat, false, 1); m.outward(f0); }
void box(Msh& m, V o, V half, double r, int mat, int seg = 1) { const Chart c = plane(o - V{0, 0, half.z}, {1, 0, 0}, {0, 1, 0}); const size_t f0 = m.F.size(); plate(m, c, rrect(2 * half.x, 2 * half.y, std::min(r, .9 * std::min(half.x, half.y)), seg), 0, 2 * half.z, std::min(r, .5 * half.z), 1, mat, mat, 0, 0, true); m.outward(f0); }

struct Rig {
    const VehicleMesh& m; const CarFrame& f; int lod; Paints k; double s; Room room, roof;      // s: +1 front, -1 rear; roof: room under the sheet around the lamps as well
    V w(double x, double y, double z) const { return {x, y, s * z}; }                     // z counted outwards
    int seg(int full, int low) const { return lod == 0 ? full : lod == 1 ? std::max(low, full * 3 / 5) : low; }

    // the beam follows the cover from inside; returns how far out its face stands at x
    std::vector<double> face; double X = .6, yb = .5, hb = .055;
    double faceAt(double x) const { const double t = clamp01(std::fabs(x) / X) * double(face.size() - 1); const size_t i = std::min(size_t(t), face.size() - 2); return mix(face[i], face[i + 1], t - double(i)); }
    bool layBeam() {
        const int n = 13; face.assign(size_t(n), 0); double least = 9;
        for (int i = 0; i < n; ++i) { const double x = X * i / (n - 1); face[size_t(i)] = room.at(x - .03, x + .03, yb - hb - .01, yb + hb + .01) - .022; least = std::min(least, face[size_t(i)]); }
        if (least > 8) return false;
        // no dents and no sharp turns: a drawn bar is a flat arch
        double a = 0; for (double q : face) if (q < 8) a = std::max(a, q); for (double& q : face) q = std::min(q, a);
        for (int i = 1; i < n; ++i) face[size_t(i)] = std::min(face[size_t(i)], face[size_t(i - 1)]);
        for (int r = 0; r < 40; ++r) for (int i = 0; i < n; ++i) { const double l = face[size_t(std::abs(i - 1))], u = face[size_t(std::min(n - 1, i + 1))]; face[size_t(i)] = std::min(face[size_t(i)], .5 * (l + u) + .0015); }
        return true;
    }
    void beam(Msh& M) {
        std::vector<V> at; const int n = seg(28, 8); for (int i = 0; i <= n; ++i) { const double x = X * (2.0 * i / n - 1); at.push_back(w(x, yb, faceAt(x) - .024)); }
        // rolled section: two ribs in the face, open lips behind; profile x points outwards
        const double h = hb, d = .024; std::vector<P2> pr = lod < 2 ? std::vector<P2>{{d, -h + .008}, {d, -h + .022}, {d - .010, -h + .030}, {d - .010, -.012}, {d, -.004}, {d, .004}, {d - .010, .012}, {d - .010, h - .030}, {d, h - .022}, {d, h - .008}, {d - .008, h}, {-d, h}, {-d, -h}, {d - .008, -h}} : std::vector<P2>{{d, -h}, {d, h}, {-d, h}, {-d, -h}};
        for (auto& q : pr) q.x *= s; pressed(M, at, pr, {0, 1, 0}, k.steel);
        for (int e = -1; e <= 1; e += 2) {      // crush boxes with their beads, the flange, the rail behind it
            const double x = e * std::min(.46, X - .10), z = faceAt(x) - .046, len_ = .150, zf = z - len_;
            box(M, w(x, yb, z - .5 * len_), {.040, .050, .5 * len_}, .010, k.steel, seg(3, 1));
            if (lod < 2) for (int b = 0; b < 3; ++b) box(M, w(x, yb, z - .030 - .040 * b), {.044, .054, .006}, .005, k.steel, 2);
            box(M, w(x, yb, zf - .004), {.066, .074, .004}, .010, k.steel, seg(3, 1));
            if (lod < 2) for (int a = 0; a < 4; ++a) { const V o = w(x + (a & 1 ? .053 : -.053), yb + (a & 2 ? .061 : -.061), zf); lathe(M, plane(o, w(1, 0, 0), {0, 1, 0}), {{.009, -.002}, {.009, .003}, {.0062, .003}, {.0062, .009}, {0, .009}}, 6 * (lod ? 1 : 2), {k.alu, k.alu, k.alu, k.alu}); M.outward(M.F.size() - 1); }
            box(M, w(x, yb - .004, zf - .19), {.040, .056, .18}, .008, k.coat, 1);
        }
    }
    // a loom clipped along the beam, with branches that hang where a lamp or sensor was plugged in
    void loom(Msh& M, double y, const std::vector<V>& plugs) {
        if (lod > 1) return; std::vector<V> at; for (int i = 0; i <= 10; ++i) { const double x = X * (.2 * i - 1) * .96; at.push_back(w(x, y + .006 * std::sin(9 * x), faceAt(x) - .058)); }
        tube(M, spline(at, seg(6, 3)), .0065, seg(8, 6), k.rubber);
        for (auto& p : plugs) for (int e = -1; e <= 1; e += 2) { const double x = e * p.x; V a = w(.94 * x, y, faceAt(.94 * x) - .058), b{x, p.y, p.z}; const V mid = (a + b) * .5 + w(0, -.05, -.02); tube(M, spline({a, mid, b}, seg(8, 4)), .0042, 6, k.wire); box(M, b, {.011, .008, .014}, .003, k.black, 1); }
    }
};
}  // namespace

Inner buildInner(const VehicleMesh& m, const CarFrame& f, int lod) {
    Inner out; for (auto& p : m.parts) if (p.name == "Crash_Structure") return out;
    const int base = int(m.materials.size()); Paints k{};
    auto have = [&](const char* n) { for (size_t i = 0; i < m.materials.size(); ++i) if (m.materials[i].name == n) return int(i); return -1; };
    auto add = [&](const char* n, float r, float g, float b, float met, float ro, float cc = 0) { Material q{}; q.name = n; q.base[0] = r; q.base[1] = g; q.base[2] = b; q.metallic = met; q.roughness = ro; q.clearcoat = cc; q.clearcoatRoughness = .2f; q.opacity = 1; out.materials.push_back(q); return base + int(out.materials.size()) - 1; };
    k.steel = add("Crash_Steel", .34f, .345f, .35f, 1, .43f); k.coat = add("Crash_Ecoat", .030f, .032f, .036f, .1f, .50f); k.fin = add("Crash_Fin", .16f, .165f, .17f, .9f, .48f); k.wire = add("Crash_Wire", .20f, .050f, .012f, 0, .55f);
    k.alu = add("Crash_Zinc", .52f, .50f, .44f, 1, .36f); k.tank = add("Crash_Tank", .42f, .42f, .39f, 0, .42f); k.black = add("Crash_Plastic", .020f, .021f, .023f, 0, .55f); k.rubber = add("Crash_Rubber", .012f, .012f, .013f, 0, .80f); k.jamb = have("Door_Jamb_Paint"); if (k.jamb < 0) k.jamb = k.coat;
    auto regionOf = [](const Part& p) { return p.verts.empty() ? 0.f : p.verts[0].uv[1]; };
    for (int end = 0; end < 2; ++end) {
        Rig E{m, f, lod, k, end ? -1.0 : 1.0, Room(end ? -1.0 : 1.0), Room(end ? -1.0 : 1.0), {}}; Room sheetOnly(-1.0); const double tip = end ? -f.rear : f.front; float region = 0;
        for (auto& p : m.parts) {
            const bool cover = begins(p.name, end ? "Bumper_Cover_R" : "Bumper_Cover_F"), lamp = end ? begins(p.name, "Tail") || begins(p.name, "Exhaust") || begins(p.name, "Trunk") : begins(p.name, "Headlamp_") || begins(p.name, "Lamp_"), grille = begins(p.name, end ? "Tail_Vent" : "Grille") || begins(p.name, "Splitter") || begins(p.name, "Bumper_Blade") || begins(p.name, "Plate");
            if (cover) region = regionOf(p); if (begins(p.name, "Hood") || begins(p.name, "Fender_") || begins(p.name, "Quarter") || begins(p.name, "Trunk") || p.name == "Tailgate") for (auto& s : p.submeshes) E.roof.take(p, s.firstIndex, s.indexCount);
            // a tail without a cover: the painted sheet itself stands before the beam
            if (end && (p.name == "Body" || begins(p.name, "Quarter") || begins(p.name, "Tail_Panel"))) for (auto& s : p.submeshes) if (m.materials[size_t(s.material)].role == R_PAINT) for (uint32_t t = s.firstIndex; t + 2 < s.firstIndex + s.indexCount; t += 3) { const float *a = p.verts[p.indices[t]].pos, *b = p.verts[p.indices[t + 1]].pos, *c = p.verts[p.indices[t + 2]].pos; const V n = unit(cross(V{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, V{c[0] - a[0], c[1] - a[1], c[2] - a[2]})); if (std::fabs(n.z) > .45 && -a[2] > tip - .45) { E.room.take(p, t, 3); sheetOnly.take(p, t, 3); } }
            if (!cover && !lamp && !grille) continue;
            for (auto& s : p.submeshes) { const std::string& n = m.materials[size_t(s.material)].name; if (n == "Bay_Liner" || n == "Radiator" || n == "Carpet" || (grille && n == "Panel_Gap")) continue; E.room.take(p, s.firstIndex, s.indexCount); }
        }
        // ---- the dark walls close behind the skin
        for (size_t i = 0; i < m.parts.size(); ++i) {
            const Part& p = m.parts[i]; if (!(p.name == "Body" || p.name == "Engine" || p.name == "Underbody" || begins(p.name, end ? "Tail_" : "Grille"))) continue; Inner::Backing b; b.part = int(i);
            for (auto& s : p.submeshes) { const std::string& n = m.materials[size_t(s.material)].name; if (n != "Bay_Liner" && n != "Panel_Gap" && n != "Radiator" && !(n == "Panel_Frame" && p.name == "Body")) continue;
                for (uint32_t t = s.firstIndex; t + 2 < s.firstIndex + s.indexCount; t += 3) { V a[3]; for (int q = 0; q < 3; ++q) { const float* c = p.verts[p.indices[t + uint32_t(q)]].pos; a[q] = {c[0], c[1], c[2]}; } const V c = (a[0] + a[1] + a[2]) * (1.0 / 3), nn = unit(cross(a[1] - a[0], a[2] - a[0])); if (E.s * c.z < tip - .46 || c.y > f.beltY - .06 || c.y < .16) continue; const bool wall = std::fabs(nn.z) > .55 || begins(p.name, "Grille") || begins(p.name, "Tail_"); if (wall && std::fabs(c.x) < .80) b.tris.push_back(t); } }
            if (!b.tris.empty()) (end ? out.rear : out.front).push_back(std::move(b));
        }
        E.X = std::min(.64, f.wide - .27); E.yb = end ? f.beamR : f.beamF; if (!E.layBeam()) continue;
        Msh M; E.beam(M); std::vector<V> plugs;
        // where the lamps sit: a bucket of pressed sheet with the plug on a loose wire
        {
            V lo{9, 9, 9}, hi{-9, -9, -9}; for (auto& p : m.parts) if (end ? (begins(p.name, "Taillamp_Housing") || begins(p.name, "Taillamp_L")) : begins(p.name, "Headlamp_Housing")) for (auto& v : p.verts) if (v.pos[0] > .02f) { lo = {std::min(lo.x, double(v.pos[0])), std::min(lo.y, double(v.pos[1])), std::min(lo.z, E.s * v.pos[2])}; hi = {std::max(hi.x, double(v.pos[0])), std::max(hi.y, double(v.pos[1])), std::max(hi.z, E.s * v.pos[2])}; }
            if (hi.x > lo.x + .05) for (int e = -1; e <= 1; e += 2) {
                const int nx = E.seg(18, 6), ny = E.seg(8, 3); const double x0 = std::max(.05, lo.x - .02), x1 = hi.x + .01, y0 = lo.y - .025, y1 = hi.y + .02; const size_t f0 = M.F.size();
                std::vector<double> back(size_t((nx + 1) * (ny + 1))); for (int i = 0; i <= nx; ++i) for (int j = 0; j <= ny; ++j) { const double x = mix(x0, x1, double(i) / nx), y = mix(y0, y1, double(j) / ny); back[size_t(i * (ny + 1) + j)] = std::min({hi.z, E.room.at(x - .02, x + .02, y - .02, y + .02), E.roof.at(x - .02, x + .02, y - .005, y + .03)}) - .016; }
                for (int r = 0; r < 6; ++r) { auto c = back; for (int i = 0; i <= nx; ++i) for (int j = 0; j <= ny; ++j) { auto q = [&](int a, int b) { return back[size_t(std::clamp(a, 0, nx) * (ny + 1) + std::clamp(b, 0, ny))]; }; c[size_t(i * (ny + 1) + j)] = std::min(q(i, j), .25 * (q(i - 1, j) + q(i + 1, j) + q(i, j - 1) + q(i, j + 1)) + .002); } back = c; }
                sheet(M, nx + 1, ny + 1, [&](int i, int j) { const double u = double(i) / nx, v = double(j) / ny, x = mix(x0, x1, u), y = mix(y0, y1, v), rim = std::min({u, 1 - u, v, 1 - v}) * 6; return E.w(e * x, y, back[size_t(i * (ny + 1) + j)] - .035 * clamp01(rim)); }, [&](int i, int j) { const double u = (i + .5) / nx, v = (j + .5) / ny; return !end && lod < 2 && std::fabs(u - .62) < .10 && std::fabs(v - .5) < .22 ? k.black : end ? k.jamb : k.coat; });
                M.towards(f0, E.w(0, 0, 1));
                if (e > 0) plugs.push_back({.5 * (x0 + x1), y0 + .02, E.s * (back[size_t((nx / 2) * (ny + 1) + ny / 2)] - .018)});
            }
        }
        E.loom(M, E.yb + E.hb + .020, plugs);
        if (!end) {
            // ---- radiator pack in its frame, upper and lower cross member
            const bool rad = !f.rearEngine || true; double top = 0; for (auto& p : m.parts) if (p.name == "Hood") { float z = -9; for (auto& v : p.verts) z = std::max(z, v.pos[2]); for (auto& v : p.verts) if (v.pos[2] > z - .12f && std::fabs(v.pos[0]) < .3f) top = top == 0 ? v.pos[1] : std::min(top, double(v.pos[1])); }
            if (top < .5) top = f.beltY - .2; const double y0 = std::max(.215, double(f.sillY) - .03), y1 = std::max(y0 + .30, top - .045), xr = std::min(.40, E.X - .14), zr = std::min(E.faceAt(0) - .085, E.room.at(0, xr + .05, y0, y1) - .030);
            {   // tie bar: a hat section that runs out to the lamps
                std::vector<V> at; const int n = E.seg(24, 8); for (int i = 0; i <= n; ++i) { const double x = (E.X + .02) * (2.0 * i / n - 1), t = std::fabs(x) / E.X; at.push_back(E.w(x, y1 - .004 - .012 * t * t, std::min(zr + .012, E.room.at(std::fabs(x) - .03, std::fabs(x) + .03, y1 - .05, y1 + .03) - .030) - .055 * ramp(.62, 1, t))); }
                pressed(M, at, {{.030, -.004}, {.030, .000}, {.016, .003}, {.012, .020}, {-.012, .020}, {-.016, .003}, {-.030, .000}, {-.030, -.004}}, {0, 1, 0}, k.jamb);
                if (lod < 2) { box(M, E.w(0, y1 - .014, zr + .020), {.040, .026, .010}, .006, k.alu, 2); tube(M, {E.w(-.02, y1 - .002, zr + .034), E.w(-.02, y1 - .034, zr + .034)}, .004, 6, k.alu); }
                std::vector<V> low; for (int i = 0; i <= n; ++i) { const double x = (E.X - .04) * (2.0 * i / n - 1); low.push_back(E.w(x, y0 - .022, zr - .010)); } pressed(M, low, {{.030, -.018}, {.030, .018}, {-.030, .018}, {-.030, -.018}}, {0, 1, 0}, k.coat);
                for (int e = -1; e <= 1; e += 2) box(M, E.w(e * (xr + .045), .5 * (y0 + y1) - .01, zr - .020), {.018, .5 * (y1 - y0) - .012, .022}, .006, k.coat, 1);
            }
            if (rad) {
                const double yc = .5 * (y0 + y1) - .01, h = .5 * (y1 - y0) - .025; box(M, E.w(0, yc, zr - .030), {xr - .012, h, .014}, .004, k.fin, 1);
                // the core: flat tubes with the folded fins between them read as fine lines from any distance
                const int rows = lod == 0 ? int(h / .0052) : lod == 1 ? int(h / .0105) : 0; for (int i = 0; i < rows; ++i) { const double y = yc - h + .012 + (2 * h - .024) * (i + .5) / rows; box(M, E.w(0, y, zr - .014), {xr - .030, lod ? .0022 : .0013, .0030}, .0006, i % 2 ? k.fin : k.alu, 1); }
                for (int e = -1; e <= 1; e += 2) { box(M, E.w(e * (xr - .008), yc, zr - .024), {.020, h + .004, .022}, .010, k.black, 2); if (lod < 2) for (int i = 0; i < 7; ++i) box(M, E.w(e * (xr - .008), yc - h + (2 * h) * (i + .5) / 7, zr - .024), {.0215, .0025, .0235}, .002, k.black, 1); }
                if (lod < 2) {   // hoses to the engine, horn, washer bottle, tow eye
                    tube(M, spline({E.w(xr - .02, y1 - .06, zr - .04), E.w(xr - .05, y1 - .05, zr - .12), E.w(.16, y1 - .07, zr - .26)}, E.seg(10, 5)), .019, E.seg(14, 8), k.rubber); tube(M, spline({E.w(-xr + .02, y0 + .06, zr - .04), E.w(-xr + .04, y0 + .05, zr - .14), E.w(-.14, y0 + .10, zr - .28)}, E.seg(10, 5)), .019, E.seg(14, 8), k.rubber);
                    const double zh = E.room.at(xr + .06, xr + .16, E.yb - .20, E.yb - .08) - .05; lathe(M, plane(E.w(-(xr + .11), E.yb - .14, std::min(zh, zr)), E.w(1, 0, 0), {0, 1, 0}), {{.043, -.012}, {.045, 0}, {.040, .006}, {.020, .009}, {.016, .016}, {0, .017}}, E.seg(28, 10), {k.black, k.black, k.fin, k.alu, k.alu}); M.outward(M.F.size() - 1);
                    box(M, E.w(xr + .125, .5 * (y0 + E.yb - .06), std::min(zh, zr) - .05), {.050, std::max(.03, .5 * (E.yb - .08 - y0)), .045}, .022, k.tank, 3);
                }
            }
        } else {
            // ---- the rear wall of the body with its pressed ribs, silencer and hangers
            double z = 9; const double y0 = std::max(.30, double(f.sillY) + .08), y1 = E.yb + E.hb + .16; for (double q : E.face) z = std::min(z, q); z -= .085;
            const int nx = E.seg(48, 10), ny = E.seg(18, 4); const double Xw = E.X + .10; const size_t f0 = M.F.size(); auto lim = [&](double x, double y) { return std::min(z, E.room.at(x - .03, x + .03, y - .03, y + .03) - .020); };
            sheet(M, nx + 1, ny + 1, [&](int i, int j) { const double x = Xw * (2.0 * i / nx - 1), y = mix(y0, y1, double(j) / ny), t = std::fabs(x) / Xw; double d = 0; if (lod < 2) { d = .012 * ramp(.10, .14, std::fabs(std::fmod(std::fabs(x) + .11, .22) - .11)) * ramp(0, .12, double(j) / ny) * ramp(0, .12, 1 - double(j) / ny); } return E.w(x, y, lim(x, y) - d - .06 * t * t); }, [&](int, int) { return k.jamb; }); M.towards(f0, E.w(0, 0, 1));
            { int n = 0; for (int i = 0; i < 12; ++i) n += sheetOnly.at(.045 * i, .045 * i + .03, E.yb - .03, E.yb + .03) < 8; out.wall.behindSheet = n > 5; }
            out.wall.nx = 32; out.wall.ny = 12; out.wall.x = float(Xw); out.wall.y0 = float(y0); out.wall.y1 = float(y1); for (int j = 0; j <= 12; ++j) for (int i = 0; i <= 32; ++i) { const double x = Xw * (i / 16.0 - 1), t = std::fabs(x) / Xw; out.wall.z.push_back(float(lim(x, mix(y0, y1, j / 12.0)) - .012 - .06 * t * t)); }
            const double ys = y0 - .055, zs = z - .10; const int n = E.seg(30, 10); std::vector<V> at; for (int i = 0; i <= 12; ++i) at.push_back(E.w(.27 * (i / 6.0 - 1), ys, zs)); std::vector<P2> pr; for (int i = 0; i < n; ++i) { const double a = 2 * PI * i / n; pr.push_back({.100 * std::cos(a), .058 * std::sin(a)}); }
            if (!f.rearEngine) { const size_t f1 = M.F.size(); sweep(M, at, {0, 1, 0}, pr, [](double t) { const double e = std::min(t, 1 - t) / .09; return e >= 1 ? 1.0 : std::sqrt(std::max(.05, 1 - (1 - e) * (1 - e))); }, k.steel, false, 1); M.outward(f1); if (lod < 2) for (int e = -1; e <= 1; e += 2) { box(M, E.w(e * .20, ys + .075, zs), {.012, .022, .009}, .006, k.rubber, 2); tube(M, spline({E.w(e * .27, ys, zs), E.w(e * .36, ys + .01, zs + .02), E.w(e * .44, ys + .03, zs + .06)}, 6), .026, E.seg(16, 8), k.steel); } }
        }
        Part p; p.name = end ? "Crash_Rear" : "Crash_Front"; p.kind = PK_STATIC; put(p, M, 34, false, region); out.parts.push_back(std::move(p));
    }
    return out;
}

void dropTriangles(VehicleMesh& m, const std::vector<Inner::Backing>& b) {
    for (auto& q : b) { Part& p = m.parts[size_t(q.part)]; for (uint32_t t : q.tris) if (size_t(t) + 2 < p.indices.size()) p.indices[t + 1] = p.indices[t + 2] = p.indices[t]; }
}
void behindWall(VehicleMesh& m, const Inner::Wall& w) {
    if (w.z.empty()) return;
    for (auto& p : m.parts) if (p.name == "Interior") for (auto& v : p.verts) {
        const float over = std::max({0.f, (v.pos[1] - w.y1) / .10f, (std::fabs(v.pos[0]) - w.x) / .06f}); if (over >= 1 || v.pos[2] > -.6f) continue;
        const float a = std::clamp((v.pos[0] / w.x + 1) * .5f, 0.f, 1.f) * float(w.nx), b = std::clamp((v.pos[1] - w.y0) / (w.y1 - w.y0), 0.f, 1.f) * float(w.ny); const int i = std::min(int(a), w.nx - 1), j = std::min(int(b), w.ny - 1); const float u = a - float(i), t = b - float(j); auto Z = [&](int e, int g) { return w.z[size_t((j + g) * (w.nx + 1) + i + e)]; };
        const float limit = (Z(0, 0) * (1 - u) + Z(1, 0) * u) * (1 - t) + (Z(0, 1) * (1 - u) + Z(1, 1) * u) * t - .006f, out = -v.pos[2] - limit; if (out > 0) v.pos[2] += out * (1 - over);
    }
}
}  // namespace vg
