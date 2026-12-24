// vk_mirror.cpp - see vk_mirror.h
#include "vk_mirror.h"
#include "vk_cabin_mesh.h"
#include <map>

namespace vg {
using namespace gen::cab;
namespace {
struct Shape {
    const char* name; double w, h, d;        // size of the glass side and depth of the shell (m)
    std::vector<P3> o;                       // outline seen from behind: x outwards 0..1, y up 0..1, corner radius (m)
    double full, up, out, arm;               // fullness of the shell; centre above the belt; gap to the door; width of the arm
    bool chrome, lower, turn;                // chrome shell; black lower half; indicator strip
};
const std::vector<Shape>& shapes() {
    static const std::vector<Shape> S = {
        {"Modern", 0.226, 0.142, 0.118, {{0.00, 0.20, 0.030}, {0.10, 0.00, 0.026}, {0.80, 0.06, 0.040}, {1.00, 0.46, 0.045}, {0.92, 0.98, 0.038}, {0.10, 0.94, 0.040}}, 0.62, 0.070, 0.050, 0.052, false, true, true},
        {"Spor, ince kol", 0.220, 0.112, 0.112, {{0.00, 0.30, 0.026}, {0.20, 0.00, 0.026}, {0.86, 0.10, 0.030}, {1.00, 0.62, 0.030}, {0.86, 1.00, 0.034}, {0.08, 0.86, 0.034}}, 0.55, 0.082, 0.072, 0.024, false, true, false},
        {"Klasik krom", 0.150, 0.104, 0.082, {{0.0, 0.0, 0.046}, {1.0, 0.0, 0.046}, {1.0, 1.0, 0.046}, {0.0, 1.0, 0.046}}, 0.55, 0.080, 0.050, 0.018, true, false, false},
        {"Köşeli, 90'lar", 0.196, 0.118, 0.088, {{0.00, 0.04, 0.014}, {0.94, 0.00, 0.020}, {1.00, 0.90, 0.026}, {0.04, 1.00, 0.020}}, 0.36, 0.058, 0.016, 0.082, false, false, false},
        {"Geniş, SUV", 0.236, 0.168, 0.120, {{0.00, 0.12, 0.030}, {0.10, 0.00, 0.028}, {0.88, 0.02, 0.040}, {1.00, 0.40, 0.048}, {0.95, 1.00, 0.040}, {0.06, 0.96, 0.036}}, 0.52, 0.082, 0.046, 0.060, false, true, true},
        {"Dikey, ticari", 0.190, 0.262, 0.108, {{0.00, 0.03, 0.030}, {0.94, 0.00, 0.034}, {1.00, 0.95, 0.038}, {0.05, 1.00, 0.034}}, 0.42, 0.130, 0.050, 0.060, false, false, true},
        {"Yuvarlak krom", 0.122, 0.122, 0.052, {{0.0, 0.0, 0.0609}, {1.0, 0.0, 0.0609}, {1.0, 1.0, 0.0609}, {0.0, 1.0, 0.0609}}, 0.50, 0.086, 0.052, 0.013, true, false, false},
        {"Damla", 0.128, 0.106, 0.150, {{0.0, 0.0, 0.052}, {1.0, 0.0, 0.052}, {1.0, 1.0, 0.052}, {0.0, 1.0, 0.052}}, 0.62, 0.078, 0.046, 0.015, false, false, false},
        {"Bıçak, ince", 0.236, 0.092, 0.150, {{0.00, 0.36, 0.022}, {0.22, 0.00, 0.022}, {0.90, 0.22, 0.026}, {1.00, 0.76, 0.024}, {0.80, 1.00, 0.030}, {0.06, 0.88, 0.030}}, 0.66, 0.100, 0.086, 0.020, false, true, true},
    };
    return S;
}
enum { MM_GLASS, MM_CHROME, MM_TURN, MM_COUNT };
}  // namespace

int mirrorCount() { return int(shapes().size()); }
const char* mirrorName(int i) { return i >= 0 && i < mirrorCount() ? shapes()[size_t(i)].name : ""; }

std::vector<Material> mirrorMaterials() {
    std::vector<Material> M(MM_COUNT);
    auto mk = [&](int i, const char* n, float r, float g, float b, float metal, float rough, float cc) { Material& m = M[size_t(i)]; m = Material{}; m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = b; m.metallic = metal; m.roughness = rough; m.clearcoat = cc; m.clearcoatRoughness = 0.04f; m.opacity = 1; m.role = R_NONE; };
    mk(MM_GLASS, "Mirror_Pane", 0.80f, 0.82f, 0.84f, 1, 0.015f, 0);
    mk(MM_CHROME, "Mirror_Chrome", 0.74f, 0.74f, 0.76f, 1, 0.07f, 0);
    mk(MM_TURN, "Mirror_Turn", 0.72f, 0.24f, 0.012f, 0.1f, 0.18f, 1);
    Material& t = M[MM_TURN]; t.flags = MF_EMISSIVE | MF_LIGHT_INDICATOR; t.emissive[0] = 1; t.emissive[1] = 0.42f; t.emissive[2] = 0.04f; t.emissiveStrength = 1;
    return M;
}

Part buildMirror(int kind, const BayPatch& bay, const MirrorMats& mt, double f) {
    const Shape& s = shapes()[size_t(std::max(0, std::min(mirrorCount() - 1, kind)))];
    auto at = [&](int i, int j) { const float* p = bay.pos[i][j]; return V{p[0], p[1], p[2]}; };
    // the patch covers the door from just under the belt upwards; its lower edge lies on the sheet
    V a = at(0, 0), b = at(kBayGrid - 1, 0), c = at(0, kBayGrid - 1);
    if (std::fabs(b.z - a.z) < 0.02) std::swap(b, c);
    const double zc = 0.5 * (a.z + b.z), xb = 0.5 * (a.x + b.x), yb = std::min(a.y, c.y) + 0.09;      // yb: about the belt
    const int shell = s.chrome ? mt.base + MM_CHROME : mt.paint, low = s.lower ? mt.black : shell;
    Msh m;
    std::vector<P3> k; for (auto& p : s.o) k.push_back({p.x * s.w, p.y * s.h, p.r});
    auto fineOf = [&](std::vector<P2> o) { std::vector<P2> r; const double step = 0.009 * f; for (size_t i = 0; i < o.size(); ++i) { P2 p = o[i], q = o[(i + 1) % o.size()]; int n = std::max(1, int(std::ceil(len(q - p) / step))); for (int j = 0; j < n; ++j) r.push_back(mix(p, q, double(j) / n)); } return r; };
    const std::vector<P2> o = fineOf(rpoly(k, std::max(2, int(7 / f))));
    const int n = int(o.size()), rings = std::max(4, int(13 / f));
    // glass plane: looks back and a little inwards; the shell swells forward of it and leans towards the door
    const V O{xb + s.out, yb + s.up - 0.5 * s.h, zc - 0.012};
    const double yaw = 0.10; const V ex{std::cos(yaw), 0, std::sin(yaw)}, ey{0, 1, 0}, ez{-std::sin(yaw), 0, std::cos(yaw)};
    const P2 focus{0.44 * s.w, 0.50 * s.h};
    auto pt = [&](P2 p, double z) { return O + ex * p.x + ey * p.y + ez * z; };
    {
        const size_t f0 = m.F.size(); const int base = int(m.P.size());
        // from the rim round the glass forward to the nose of the shell
        // The last latitude collapses to one pole. A quad strip there
        // duplicates its tip and generates a zero-area triangle per segment.
        for (int r = 0; r < rings; ++r) {
            const double t = double(r) / rings, z = s.d * std::sin(0.5 * PI * t), w = std::pow(std::max(0.0, std::cos(0.5 * PI * t)), s.full);
            for (auto& p : o) { P2 q = mix(focus, p, w); q.x -= 0.10 * s.w * t * t; m.v(pt(q, z)); }
        }
        const double cut = 0.36 * s.h;
        for (int r = 0; r + 1 < rings; ++r) for (int i = 0; i < n; ++i) {
            const int j = (i + 1) % n; m.quad(base + r * n + i, base + r * n + j, base + (r + 1) * n + j, base + (r + 1) * n + i, shell);
        }
        const int pole = m.v(pt({focus.x - 0.10 * s.w, focus.y}, s.d));
        const int last = base + (rings - 1) * n;
        for (int i=0; i<n; ++i) m.tri(last+i, last+(i+1)%n, pole, shell);
        m.outward(f0);
        if (low != shell) {       // the lower shell is black: the faces are cut along the border
            const std::vector<std::array<int, 3>> F(m.F.begin() + long(f0), m.F.end()); m.F.resize(f0); m.M.resize(f0);
            std::map<std::pair<int, int>, int> on; const double yc = O.y + cut;
            for (auto& t : F) for (int half = 0; half < 2; ++half) {
                std::vector<int> q; auto g = [&](int v) { const double d = m.P[size_t(v)].y - yc; return half ? -d : d; };
                for (int e = 0; e < 3; ++e) {
                    const int v0 = t[size_t(e)], v1 = t[size_t((e + 1) % 3)]; const double a0 = g(v0), a1 = g(v1);
                    if (a0 >= 0) q.push_back(v0);
                    if ((a0 > 0 && a1 < 0) || (a0 < 0 && a1 > 0)) {
                        auto it = on.emplace(std::minmax(v0, v1), 0);
                        if (it.second) { const V A = m.P[size_t(v0)], B = m.P[size_t(v1)]; const int nv = m.v(A + (B - A) * (a0 / (a0 - a1))); it.first->second = nv; }
                        q.push_back(it.first->second);
                    }
                }
                for (size_t e = 1; e + 1 < q.size(); ++e) m.tri(q[0], q[e], q[e + 1], half ? low : shell);
            }
        }
    }
    {   // rim and pane, a little inside
        const size_t f0 = m.F.size();
        const auto i1 = inset(o, 0.0014), i2 = inset(o, 0.0062), i3 = inset(o, 0.0074); const double h[5] = {0, -0.0022, -0.0022, 0.0030, 0.0030};
        const std::vector<P2>* rows[4] = {&o, &i1, &i2, &i3}; const int base = int(m.P.size());
        for (int r = 0; r < 4; ++r) for (auto& p : *rows[r]) m.v(pt(p, h[r]));
        for (int r = 0; r < 3; ++r) for (int i = 0; i < n; ++i) { const int j = (i + 1) % n; m.quad(base + r * n + i, base + r * n + j, base + (r + 1) * n + j, base + (r + 1) * n + i, s.chrome ? shell : mt.black); }
        m.towards(f0, ez * -1.0);
        const size_t f1 = m.F.size(); const int g = int(m.P.size());
        for (auto& p : i3) m.v(pt(p, 0.0030));
        const int mid = m.v(pt(focus, 0.0026)); for (int i = 0; i < n; ++i) m.tri(g + i, g + (i + 1) % n, mid, mt.base + MM_GLASS);
        m.towards(f1, ez * -1.0);
    }
    if (s.turn) {      // a functional signal must survive the switch to the traffic LOD
        const int nu = std::max(6, int(16 / f)); const size_t f0 = m.F.size(); const double y0 = 0.45 * s.h, hh = 0.0042;
        double xOut = 0; for (size_t i = 0; i < o.size(); ++i) { const P2 p = o[i], q = o[(i + 1) % o.size()]; if ((p.y > y0) != (q.y > y0)) xOut = std::max(xOut, p.x + (q.x - p.x) * (y0 - p.y) / (q.y - p.y)); }
        sheet(m, nu + 1, 3, [&](int i, int j) {
            const double t = mix(0.16, 0.74, double(i) / nu), z = s.d * std::sin(0.5 * PI * t), w = std::pow(std::cos(0.5 * PI * t), s.full), taper = std::min(1.0, 4.0 * double(i) / nu + 0.35);
            const double x = focus.x + (xOut - focus.x) * w - 0.10 * s.w * t * t, nx = std::sin(0.5 * PI * (1 - t)), nz = std::cos(0.5 * PI * (1 - t));
            return pt({x + nx * (j == 1 ? 0.0016 : 0.0002), y0 + hh * taper * (j - 1)}, z + nz * (j == 1 ? 0.0016 : 0.0002)); }, [&](int, int) { return mt.base + MM_TURN; });
        m.towards(f0, ex + ez);
    }
    {   // arm: from a foot on the door into the shell
        const double wide = s.arm, thick = s.chrome ? 0.018 : 0.024; const int nu = std::max(5, int(12 / f)), nk = std::max(10, int(22 / f)); const size_t f0 = m.F.size();
        const V foot{xb - 0.012, yb - 0.022, zc + 0.034}, in = pt({0.22 * s.w, 0.16 * s.h}, 0.45 * s.d), mid{mix(foot.x, in.x, 0.42), mix(foot.y, in.y, 0.18), mix(foot.z, in.z, 0.45)};
        sheet(m, nu + 1, nk, [&](int i, int q) {
            const double t = double(i) / nu, u = 1 - t; const V p = foot * (u * u) + mid * (2 * u * t) + in * (t * t); V d = unit((mid - foot) * (2 * u) + (in - mid) * (2 * t));
            const V side = unit(cross(V{0, 1, 0}, d)), up = cross(d, side); const double flare = 1 + 0.55 * u * u * u, an = 2 * PI * q / nk, ca = std::cos(an), sa = std::sin(an);
            return p + side * (0.5 * wide * flare * std::copysign(std::pow(std::fabs(ca), 0.7), ca)) + up * (0.5 * thick * flare * std::copysign(std::pow(std::fabs(sa), 0.7), sa)); }, [&](int, int) { return s.chrome ? shell : mt.black; }, false, true);
        m.outward(f0);
    }
    m.shade(40);
    Part p; p.name = "Mirror"; p.kind = PK_STATIC; p.verts.resize(m.P.size());
    for (size_t i = 0; i < m.P.size(); ++i) { Vertex& v = p.verts[i]; v = Vertex{}; v.pos[0] = float(m.P[i].x); v.pos[1] = float(m.P[i].y); v.pos[2] = float(m.P[i].z); v.nrm[0] = float(m.N[i].x); v.nrm[1] = float(m.N[i].y); v.nrm[2] = float(m.N[i].z); }
    std::vector<int> used(m.M); std::sort(used.begin(), used.end()); used.erase(std::unique(used.begin(), used.end()), used.end());
    for (int q : used) {
        const uint32_t first = uint32_t(p.indices.size());
        for (size_t i = 0; i < m.F.size(); ++i) if (m.M[i] == q) for (int v : m.F[i]) p.indices.push_back(uint32_t(v));
        p.submeshes.push_back({q, first, uint32_t(p.indices.size()) - first});
    }
    return p;
}

}  // namespace vg
