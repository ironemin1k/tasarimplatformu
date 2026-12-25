// vk_extras.cpp - see vk_extras.h. The words of `add` lines (X across, Y up, Z along the car from the front axle to the
// rear, all in metres; FACE is front, rear, side or top; MAT a material below):
//   pod X Y R OUT [chrome black paint] [yellow] [cover]     auxiliary lamp before the nose, OUT from the skin; with `roof`: X Z R UP
//   bezel W H MAT                                           ring round the headlamps
//   trace FACE MAT W H TAPER u,v u,v ... [mid] [closed]     bead along a line; front and rear: X,Y - side: Z,Y - top: X,Z
//   patch FACE MAT H u,v ... [mid]                          panel laid on the skin
//   louvres FACE MAT N H u,v u,v u,v u,v                    slats between the first and the last side of a four-cornered field
//   scoop X Z W L H MAT [mid]                               air scoop on bonnet or roof, open to the front
//   wing Y Z SPAN CHORD RAKE STRUT PLATE MAT                rear wing on two struts, PLATE: height of its end plates
//   flaps W DROP MAT [front] [rear]                         mud flaps
//   guard W Y0 Y1 OUT R MAT                                 bar before the nose
//   exhaust X Y R OUT [black]                               tailpipe
//   fin Z0 Z1 H T MAT                                       upright fin along the spine
//   canard X Y L W RAKE MAT                                 dive plane at the corner of the nose
//   strakes N W Y L H MAT                                   upright blades under the tail
//   skirt OUT DROP MAT                                      flat blade under the sills
//   load WHAT X Z UP YAW                                    suitcase crate board tyre can basket rope on the roof
#include "vk_extras.h"
#include "vk_trim.h"
#include "vk_cabin_mesh.h"
#include <map>
#include <memory>

namespace vg {
using namespace gen::cab;
namespace {
using VP = gen::cab::P2;
enum XM { X_CHROME, X_BLACK, X_GLOSS, X_RUBBER, X_PAINT, X_PAINT2, X_CARBON, X_ALU, X_STEEL, X_SOOT, X_BOWL, X_GLASS, X_YELLOW, X_BULB, X_LIGHT, X_RED, X_REDLIGHT, X_AMBER, X_LEATHER, X_CANVAS, X_WOOD, X_ROPE, X_WHITE, X_ORANGE, X_TYRE, X_BRONZE, X_COUNT };
const std::map<std::string, int> kMat = {{"chrome", X_CHROME}, {"black", X_BLACK}, {"gloss", X_GLOSS}, {"rubber", X_RUBBER}, {"paint", X_PAINT}, {"second", X_PAINT2}, {"carbon", X_CARBON}, {"alu", X_ALU}, {"steel", X_STEEL}, {"soot", X_SOOT},
    {"light", X_LIGHT}, {"red", X_RED}, {"redlight", X_REDLIGHT}, {"amber", X_AMBER}, {"leather", X_LEATHER}, {"canvas", X_CANVAS}, {"wood", X_WOOD}, {"rope", X_ROPE}, {"white", X_WHITE}, {"orange", X_ORANGE}, {"bronze", X_BRONZE}, {"yellow", X_YELLOW}};

std::vector<Material> materials() {
    std::vector<Material> M(X_COUNT);
    auto mk = [&](int i, const char* n, float r, float g, float b, float met, float rough, float cc, uint32_t fl = 0, int role = R_NONE, float op = 1) {
        Material& m = M[size_t(i)]; m = Material{}; m.name = n; m.base[0] = r; m.base[1] = g; m.base[2] = b; m.metallic = met; m.roughness = rough; m.clearcoat = cc; m.clearcoatRoughness = 0.03f; m.opacity = op; m.flags = fl; m.role = role;
    };
    auto glow = [&](int i, float r, float g, float b, float s) { Material& m = M[size_t(i)]; m.flags |= MF_EMISSIVE; m.emissive[0] = r; m.emissive[1] = g; m.emissive[2] = b; m.emissiveStrength = s; };
    mk(X_CHROME, "Extra_Chrome", 0.80f, 0.80f, 0.81f, 1, 0.08f, 0, 0, R_BRIGHT);
    mk(X_BLACK, "Extra_Satin", 0.016f, 0.016f, 0.017f, 0, 0.48f, 0);
    mk(X_GLOSS, "Extra_Gloss", 0.006f, 0.006f, 0.007f, 0, 0.09f, 1);
    mk(X_RUBBER, "Extra_Rubber", 0.020f, 0.020f, 0.021f, 0, 0.82f, 0);
    mk(X_PAINT, "Extra_Paint", 0.4f, 0.4f, 0.4f, 0.4f, 0.3f, 1, MF_PAINT, R_PAINT);
    mk(X_PAINT2, "Extra_Paint_2", 0.4f, 0.4f, 0.4f, 0.4f, 0.3f, 1, MF_PAINT, R_PAINT2);
    mk(X_CARBON, "Carbon_Extra", 0.030f, 0.031f, 0.034f, 0.25f, 0.30f, 1);
    mk(X_ALU, "Extra_Alu", 0.62f, 0.63f, 0.65f, 1, 0.34f, 0);
    mk(X_STEEL, "Exhaust_Steel_X", 0.62f, 0.60f, 0.57f, 1, 0.16f, 0);
    mk(X_SOOT, "Exhaust_Soot_X", 0.007f, 0.007f, 0.007f, 0, 0.75f, 0);
    mk(X_BOWL, "Pod_Bowl", 0.86f, 0.86f, 0.88f, 1, 0.12f, 0);
    mk(X_GLASS, "Pod_Glass", 0.92f, 0.94f, 0.96f, 0, 0.03f, 1, MF_TRANSPARENT, R_NONE, 0.16f);
    mk(X_YELLOW, "Pod_Glass_Yellow", 0.90f, 0.62f, 0.06f, 0, 0.03f, 1, MF_TRANSPARENT, R_NONE, 0.42f);
    mk(X_BULB, "Pod_Bulb", 0.90f, 0.88f, 0.82f, 0, 0.12f, 1, MF_LIGHT_HEAD); glow(X_BULB, 1, 0.92f, 0.78f, 6);
    mk(X_LIGHT, "Extra_Light", 0.85f, 0.87f, 0.90f, 0, 0.2f, 0.6f, MF_LIGHT_DRL); glow(X_LIGHT, 0.88f, 0.94f, 1.0f, 1.6f);
    mk(X_RED, "Extra_Reflector", 0.42f, 0.006f, 0.008f, 0, 0.12f, 1);
    mk(X_REDLIGHT, "Extra_Tail_Light", 0.85f, 0.035f, 0.022f, 0, 0.25f, 0.5f, MF_LIGHT_TAIL); glow(X_REDLIGHT, 1, 0.02f, 0.01f, 1);
    mk(X_AMBER, "Extra_Turn", 0.80f, 0.26f, 0.010f, 0.2f, 0.20f, 0.8f, MF_LIGHT_INDICATOR); glow(X_AMBER, 1, 0.42f, 0.04f, 1);
    mk(X_LEATHER, "Extra_Suitcase", 0.200f, 0.085f, 0.034f, 0, 0.46f, 0.1f);
    mk(X_CANVAS, "Extra_Canvas", 0.420f, 0.350f, 0.220f, 0, 0.88f, 0);
    mk(X_WOOD, "Extra_Wood", 0.330f, 0.200f, 0.095f, 0, 0.60f, 0.1f);
    mk(X_ROPE, "Extra_Rope", 0.440f, 0.360f, 0.230f, 0, 0.90f, 0);
    mk(X_WHITE, "Extra_White", 0.74f, 0.73f, 0.69f, 0, 0.38f, 0.5f);
    mk(X_ORANGE, "Extra_Orange", 0.66f, 0.150f, 0.016f, 0, 0.40f, 0.4f);
    mk(X_TYRE, "Tyre_Extra", 0.020f, 0.020f, 0.021f, 0, 0.86f, 0);
    mk(X_BRONZE, "Extra_Bronze", 0.42f, 0.27f, 0.12f, 1, 0.30f, 0.3f);
    return M;
}

// ---- the finished skin seen from one side as a height field: u, v across it, w towards the viewer
struct Face {
    int dir = 0; SkinGrid g; bool ok = false;
    static int named(const std::string& n) { return n == "front" ? 0 : n == "rear" ? 1 : n == "side" ? 2 : n == "top" ? 3 : -1; }
    static V in(int dir, const float* p) { return dir == 0 ? V{p[0], p[1], p[2]} : dir == 1 ? V{-p[0], p[1], -p[2]} : dir == 2 ? V{-p[2], p[1], p[0]} : V{p[0], -p[2], p[1]}; }
    static V out(int dir, V q) { return dir == 0 ? q : dir == 1 ? V{-q.x, q.y, -q.z} : dir == 2 ? V{q.z, q.y, -q.x} : V{q.x, q.z, -q.y}; }
    V at(double u, double v, double h = 0) const {
        float a, b; const float w = g.skin(float(u), float(v), &a, &b);
        const V n = unit(V{-double(a), -double(b), 1});
        return out(dir, V{u, v, w} + n * h);
    }
    V normal(double u, double v) const { return unit(at(u, v, 0.01) - at(u, v, 0)); }
};
bool painted(const std::string& n) {
    for (const char* p : {"Body", "Door_", "Hood", "Trunk", "Tailgate", "Bumper_Cover", "Fender", "Engine_Cover", "Bed"}) if (n.rfind(p, 0) == 0) return true;
    return false;
}

struct Works {
    const Drawing& d; VehicleMesh& car; const LampMount* lamp; double f; int base; double zF, zR;
    Msh still, hood, lid;
    Works(const Drawing& d_, VehicleMesh& c, const LampMount* l, double f_) : d(d_), car(c), lamp(l), f(f_), base(int(c.materials.size())), zF(c.wheels[0].pos[2]), zR(c.wheels[2].pos[2]) {}
    int n(double k, int lo) const { return std::max(lo, int(std::lround(k / f))); }
    // the drawing's Z runs from the front axle to the rear, the car's from the tail to the nose
    double z(double s) const { return zF - s; }

    Face face(int dir, double u0, double u1, double v0, double v1, double step = 0.008) const {
        Face F; F.dir = dir; Part all;
        for (auto& p : car.parts) {
            if (!painted(p.name)) continue;
            const uint32_t b = uint32_t(all.verts.size());
            for (auto& q : p.verts) { Vertex w = q; const V r = Face::in(dir, q.pos); w.pos[0] = float(r.x); w.pos[1] = float(r.y); w.pos[2] = float(r.z); all.verts.push_back(w); }
            for (uint32_t i : p.indices) all.indices.push_back(i + b);
        }
        F.ok = F.g.measure(all, float(u0), float(u1), float(v0), float(v1), float(step));
        return F;
    }
    // u, v of a drawing's point on a face
    VP uv(int dir, const Point2& p) const { return dir == 2 ? VP{-z(p[0]), p[1]} : dir == 3 ? VP{p[0], -z(p[1])} : VP{p[0], p[1]}; }
    static void box(const std::vector<VP>& p, double pad, double b[4]) { b[0] = b[2] = 1e9; b[1] = b[3] = -1e9; for (auto& q : p) { b[0] = std::min(b[0], q.x - pad); b[1] = std::max(b[1], q.x + pad); b[2] = std::min(b[2], q.y - pad); b[3] = std::max(b[3], q.y + pad); } }
    Msh& home(const DrawnExtra& e) { return e.has("hood") ? hood : e.has("lid") ? lid : still; }
    void put(Msh& to, Msh& m, bool both) { to.add(m); if (both) { m.mirror(); to.add(m); } }
    int mat(const DrawnExtra& e, int other = X_BLACK) const { for (auto& w : e.words) if (auto it = kMat.find(w); it != kMat.end()) return it->second; return other; }

    static std::vector<VP> smooth(const std::vector<VP>& c, bool closed, double r, double step) {
        std::vector<P3> k; for (auto& p : c) k.push_back({p.x, p.y, r});
        std::vector<VP> o; fillet(k.data(), int(k.size()), 6, closed, o);
        std::vector<VP> q; const size_t n = o.size();
        for (size_t i = 0; i + (closed ? 0 : 1) < n; ++i) { const VP a = o[i], b = o[(i + 1) % n]; const int s = std::max(1, int(std::ceil(len(b - a) / step))); for (int t = 0; t < s; ++t) q.push_back(gen::cab::mix(a, b, double(t) / s)); }
        if (!closed) q.push_back(o.back());
        return q;
    }
    // a line that runs softly through its points; a point given twice is a corner
    static std::vector<VP> flowing(const std::vector<VP>& c, double step) {
        std::vector<VP> o; const int k = int(c.size());
        for (int i = 0; i + 1 < k; ++i) {
            const VP p1 = c[size_t(i)], p2 = c[size_t(i + 1)]; const double l = len(p2 - p1); if (l < 1e-6) continue;
            const bool a = i == 0 || len(c[size_t(i - 1)] - p1) < 1e-6, b = i + 2 >= k || len(c[size_t(i + 2)] - p2) < 1e-6; const VP p0 = a ? p1 : c[size_t(i - 1)], p3 = b ? p2 : c[size_t(i + 2)];
            const VP m1 = a ? (p2 - p1) * 1.0 : (p2 - p0) * (l / std::max(1e-6, len(p1 - p0) + l)), m2 = b ? (p2 - p1) * 1.0 : (p3 - p1) * (l / std::max(1e-6, len(p3 - p2) + l)); const int n = std::max(1, int(std::ceil(l / step)));
            for (int q = 0; q < n; ++q) { const double t = double(q) / n, t2 = t * t, t3 = t2 * t; o.push_back(p1 * (2 * t3 - 3 * t2 + 1) + m1 * (t3 - 2 * t2 + t) + p2 * (-2 * t3 + 3 * t2) + m2 * (t3 - t2)); }
        }
        o.push_back(c.back()); return o;
    }
    // a rounded bead of width w and height h along a line on the skin
    void bead(Msh& m, const Face& F, const std::vector<VP>& line, bool closed, double w, double h, double taper, int mt, double lift = 0) {
        const int N = int(line.size()), K = f < 2 ? 8 : 5; if (N < 2) return;
        std::vector<double> s{0}; for (int i = 1; i < N; ++i) s.push_back(s.back() + len(line[size_t(i)] - line[size_t(i - 1)]));
        std::vector<VP> nr(line.size());
        for (int i = 0; i < N; ++i) { const VP t = closed ? line[size_t((i + 1) % N)] - line[size_t((i + N - 1) % N)] : line[size_t(std::min(N - 1, i + 1))] - line[size_t(std::max(0, i - 1))]; const double l = std::max(1e-9, len(t)); nr[size_t(i)] = {-t.y / l, t.x / l}; }
        const size_t f0 = m.F.size();
        sheet(m, N, K + 3, [&](int i, int j) {
            double k = 1; if (!closed && taper > 0) k = std::min(1.0, std::min(s[size_t(i)], s.back() - s[size_t(i)]) / taper); k = 0.12 + 0.88 * std::sin(0.5 * PI * k);
            const double a = PI * (j - 1) / K; const bool foot = j == 0 || j == K + 2;
            const double x = foot ? (j ? 0.5 : -0.5) : -0.5 * std::cos(a), y = foot ? -0.35 : std::pow(std::sin(a), 0.7);
            const VP q = line[size_t(i)] + nr[size_t(i)] * (w * k * x);
            return F.at(q.x, q.y, lift + h * (0.3 + 0.7 * k) * y); }, [&](int, int) { return mt; }, closed, false);
        m.towards(f0, F.normal(line[size_t(N / 2)].x, line[size_t(N / 2)].y));
        if (!closed) for (int e = 0; e < 2; ++e) {      // ends
            const int row = int(m.P.size()) - N * (K + 3) + (e ? (N - 1) * (K + 3) : 0); const size_t c0 = m.F.size();
            for (int j = 1; j + 1 < K + 3; ++j) m.tri(row, row + j, row + j + 1, mt);
            const VP t = e ? line[size_t(N - 1)] - line[size_t(N - 2)] : line[0] - line[1]; m.towards(c0, F.at(line[size_t(e ? N - 1 : 0)].x + t.x, line[size_t(e ? N - 1 : 0)].y + t.y) - F.at(line[size_t(e ? N - 1 : 0)].x, line[size_t(e ? N - 1 : 0)].y));
        }
    }
    void patch(Msh& m, const Face& F, const std::vector<VP>& outline, double h, int mt) {
        std::vector<vg::P2> P; for (auto& p : outline) P.push_back({float(p.x), float(p.y)});
        double a = 0; for (size_t i = 0; i < P.size(); ++i) { const auto &p = P[i], &q = P[(i + 1) % P.size()]; a += p[0] * q[1] - q[0] * p[1]; } if (a < 0) std::reverse(P.begin(), P.end());
        const int N = int(P.size()); std::vector<int> oi; for (int i = 0; i < N; ++i) oi.push_back(i);
        std::vector<std::array<int, 3>> T; if (!triangulateLoops(P, oi, {}, T)) return;
        const std::vector<vg::P2> rim = P; splitLongEdges(P, T, float(0.030 * std::min(2.0, f)));
        size_t f0 = m.F.size(); int b = int(m.P.size());
        for (auto& p : P) m.v(F.at(p[0], p[1], h)); for (auto& t : T) m.tri(b + t[0], b + t[1], b + t[2], mt);
        m.towards(f0, F.normal(outline[0].x, outline[0].y));
        f0 = m.F.size(); b = int(m.P.size()); for (auto& p : rim) { m.v(F.at(p[0], p[1], h)); m.v(F.at(p[0], p[1], -0.002)); }
        for (int i = 0; i < N; ++i) { const int j = (i + 1) % N; m.quad(b + 2 * i, b + 2 * i + 1, b + 2 * j + 1, b + 2 * j, mt); }
    }
    Chart ahead(V c, double tilt = 0) const { return plane(c, {1, 0, 0}, {0, std::cos(tilt), -std::sin(tilt)}); }      // looks forward

    void lampPod(Msh& m, V c, double r, int shell, bool yellow, bool cover, bool stay, V foot) {
        const int N = n(40, 14); const Chart q = ahead(c);
        lathe(m, q, {{0, -0.62 * r}, {0.38 * r, -0.58 * r}, {0.72 * r, -0.42 * r}, {0.94 * r, -0.16 * r}, {r, 0.02 * r}, {r, 0.10 * r}}, N, {shell});
        lathe(m, q, {{0.985 * r, 0.04 * r}, {1.06 * r, 0.05 * r}, {1.09 * r, 0.12 * r}, {1.04 * r, 0.19 * r}, {0.95 * r, 0.18 * r}, {0.93 * r, 0.10 * r}}, N, {shell == X_PAINT ? X_CHROME : shell}, false);
        const size_t f0 = m.F.size();
        if (cover) { lathe(m, q, {{0.96 * r, 0.12 * r}, {0.80 * r, 0.21 * r}, {0.45 * r, 0.27 * r}, {0, 0.29 * r}}, N, {X_WHITE}, false); m.towards(f0, {0, 0, 1}); }
        else {
            lathe(m, q, {{0.94 * r, 0.10 * r}, {0.80 * r, -0.10 * r}, {0.52 * r, -0.30 * r}, {0.22 * r, -0.39 * r}, {0, -0.40 * r}}, N, {X_BOWL}, false); m.towards(f0, {0, 0, 1});
            pillow(m, shifted(q, 0, 0, -0.18 * r), 0.17 * r, 0.17 * r, 0.17 * r, 1, 1, n(12, 6), n(8, 4), X_BULB);
            const size_t g0 = m.F.size(); lathe(m, q, {{0.95 * r, 0.12 * r}, {0.78 * r, 0.19 * r}, {0.42 * r, 0.24 * r}, {0, 0.26 * r}}, N, {yellow ? X_YELLOW : X_GLASS}, false); m.towards(g0, {0, 0, 1});
            if (f < 2) for (int k = -1; k <= 1; ++k) sweep(m, {q(0.36 * k * r, -0.84 * r * (k ? 0.90 : 1), 0.205 * r), q(0.36 * k * r, 0, (k ? 0.255 : 0.275) * r), q(0.36 * k * r, 0.84 * r * (k ? 0.90 : 1), 0.205 * r)}, {0, 0, 1}, rrect(0.004, 0.003, 0.001, 1), [](int) { return 1.0; }, X_CHROME);
        }
        if (stay) sweep(m, spline({q(0, -0.98 * r, -0.10 * r), q(0, -1.16 * r, -0.12 * r), foot}, 4), {0, 0, 1}, rrect(0.034, 0.007, 0.002, 1), [](int) { return 1.0; }, X_BLACK);
    }

    void loadOn(Msh& m, const std::string& what, V o, double yaw) {
        const V a{std::cos(yaw), 0, std::sin(yaw)}, b{-std::sin(yaw), 0, std::cos(yaw)};      // across and along
        auto at = [&](double u, double w, double h) { return o + a * u + b * w + V{0, h, 0}; };
        auto brick = [&](double w, double l, double h0, double h1, double r, int mt, double u = 0, double v = 0, double bev = 0.012) {
            plate(m, [&](double x, double y, double h) { return at(x + u, y + v, h); }, rrect(w, l, r, n(5, 2)), h0, h1, std::min(bev, 0.45 * (h1 - h0)), n(3, 1), mt, mt, 0, 0, true); };
        auto strap = [&](double v, double w, double h, int mt, double half) { std::vector<V> c; for (auto& q : std::vector<VP>{{-half - 0.003, 0.002}, {-half - 0.003, h - 0.014}, {-half + 0.012, h + 0.002}, {half - 0.012, h + 0.002}, {half + 0.003, h - 0.014}, {half + 0.003, 0.002}}) c.push_back(at(q.x, v, q.y)); sweep(m, c, b, rrect(0.005, w, 0.002, 1), [](int) { return 1.0; }, mt); };
        if (what == "suitcase") {
            brick(0.62, 0.40, 0, 0.17, 0.035, X_LEATHER); brick(0.628, 0.408, 0.080, 0.088, 0.036, X_WOOD, 0, 0, 0.002);
            for (double s : {-0.19, 0.19}) sweep(m, {at(s, 0.196, 0.004), at(s, 0.206, 0.012), at(s, 0.206, 0.160), at(s, 0.190, 0.175), at(s, -0.190, 0.175), at(s, -0.206, 0.160), at(s, -0.206, 0.012), at(s, -0.196, 0.004)}, a, rrect(0.005, 0.030, 0.002, 1), [](int) { return 1.0; }, X_WOOD);
            for (double u : {-0.30, 0.30}) for (double v : {-0.19, 0.19}) brick(0.055, 0.055, 0.004, 0.174, 0.018, X_BRONZE, u, v, 0.006);
            tube(m, spline({at(-0.07, 0.205, 0.090), at(-0.06, 0.240, 0.090), at(0.06, 0.240, 0.090), at(0.07, 0.205, 0.090)}, 5), 0.009, n(8, 4), X_WOOD);
        } else if (what == "bag") {
            pillow(m, [&](double x, double y, double h) { return at(x, y, h + 0.105); }, 0.30, 0.16, 0.105, 0.55, 0.62, n(26, 12), n(16, 8), X_CANVAS); strap(0.07, 0.022, 0.205, X_LEATHER, 0.27); strap(-0.07, 0.022, 0.205, X_LEATHER, 0.27);
        } else if (what == "crate") {      // a crate of slats
            for (int k = 0; k < 3; ++k) for (double s : {-1.0, 1.0}) { brick(0.52, 0.014, 0.010 + 0.075 * k, 0.070 + 0.075 * k, 0.004, X_WOOD, 0, s * 0.17, 0.003); brick(0.014, 0.35, 0.010 + 0.075 * k, 0.070 + 0.075 * k, 0.004, X_WOOD, s * 0.255, 0, 0.003); }
            for (double u : {-0.24, 0.24}) for (double v : {-0.155, 0.155}) brick(0.030, 0.030, 0, 0.228, 0.004, X_WOOD, u, v, 0.003);
            brick(0.50, 0.33, 0.010, 0.020, 0.004, X_WOOD);
            for (int k = 0; k < 11; ++k) { const double g = k * 2.399; pillow(m, [&, g, k](double x, double y, double h) { return at(x + 0.055 * std::sqrt(k) * std::cos(g) * 1.3, y + 0.038 * std::sqrt(k) * std::sin(g), h + 0.200); }, 0.040, 0.040, 0.037, 1, 1, n(12, 6), n(8, 4), k % 4 == 3 ? X_YELLOW + 0 * X_ORANGE : X_ORANGE); }
        } else if (what == "board") {      // a small wooden boat paddle board, lying along the car
            const int N = n(36, 12); std::vector<VP> o; for (int i = 0; i < N; ++i) { const double t = 2 * PI * i / N, y = std::sin(t); o.push_back({0.27 * std::cos(t) * (1 - 0.22 * y * y), 1.02 * y}); }
            plate(m, [&](double x, double y, double h) { return at(x, y, h + 0.10 * std::pow(std::fabs(y) / 1.02, 3) * (y > 0 ? 1 : 0.4)); }, o, 0, 0.052, 0.020, 3, X_WHITE, X_WHITE, 0.004, 3, true);
            for (double u : {-0.085, 0.0, 0.085}) sweep(m, {at(u, -0.90, 0.062 + 0.10 * 0.4 * std::pow(0.90 / 1.02, 3)), at(u, -0.5, 0.061 + 0.0047), at(u, 0, 0.0585), at(u, 0.5, 0.0705), at(u, 0.88, 0.062 + 0.10 * std::pow(0.88 / 1.02, 3))}, {0, 1, 0}, rrect(u == 0 ? 0.030 : 0.012, 0.004, 0.001, 1), [](int) { return 1.0; }, u == 0 ? X_ORANGE : X_BLACK);
        } else if (what == "tyre") {
            const Chart q = [&](double x, double y, double h) { return at(x, y, h + 0.075); };
            lathe(m, q, {{0.175, -0.060}, {0.215, -0.074}, {0.268, -0.066}, {0.284, -0.045}, {0.286, 0}, {0.284, 0.045}, {0.268, 0.066}, {0.215, 0.074}, {0.175, 0.060}, {0.170, 0}, {0.175, -0.060}}, n(44, 16), {X_TYRE});
            lathe(m, q, {{0.176, 0.040}, {0.160, 0.010}, {0.120, -0.004}, {0.060, 0.012}, {0, 0.014}}, n(36, 14), {X_ALU}, false);
        } else if (what == "can") {
            brick(0.17, 0.35, 0, 0.46, 0.045, X_ORANGE); brick(0.176, 0.030, 0.03, 0.44, 0.010, X_ORANGE); tube(m, {at(0, -0.10, 0.46), at(0, -0.10, 0.505), at(0, 0.06, 0.505), at(0, 0.06, 0.46)}, 0.009, n(8, 4), X_BLACK);
        } else if (what == "tent") {
            const int N = n(22, 10); std::vector<V> c; for (int i = 0; i <= 8; ++i) c.push_back(at(-0.55 + 1.10 * i / 8, 0, 0.115)); sweep(m, c, {0, 1, 0}, circle(0.112, N), [](int) { return 1.0; }, X_CANVAS); for (double u : {-0.32, 0.32}) { std::vector<V> k; for (int i = 0; i < N; ++i) k.push_back(at(u, 0.115 * std::cos(2 * PI * i / N), 0.115 + 0.115 * std::sin(2 * PI * i / N))); sweep(m, k, a, rrect(0.004, 0.024, 0.001, 1), [](int) { return 1.0; }, X_LEATHER, true); }
        }
    }

    void one(const DrawnExtra& e) {
        auto need = [&](size_t k) { return e.v.size() >= k; };
        const auto& v = e.v; Msh m;
        switch (e.kind) {
        case DrawnExtra::Pod: {
            if (!need(4)) return;
            const int shell = e.has("paint") ? X_PAINT : e.has("chrome") ? X_CHROME : X_GLOSS; const double r = v[2];
            if (e.has("roof")) {
                const Face F = face(3, std::fabs(v[0]) - 0.03, std::fabs(v[0]) + 0.03, -z(v[1]) - 0.05, -z(v[1]) + 0.05); if (!F.ok) return;
                const V foot = F.at(v[0], -z(v[1])); lampPod(m, foot + V{0, double(v[3]) + r, 0}, r, shell, e.has("yellow"), e.has("cover"), true, foot);
            } else {
                const double x = std::fabs(v[0]); const Face F = face(0, x - r - 0.02, x + r + 0.02, v[1] - 1.5 * r - 0.03, v[1] + r + 0.02); if (!F.ok) return;
                double zs = -1e9; for (int i = 0; i < 16; ++i) { const double t = 2 * PI * i / 16; zs = std::max(zs, F.at(x + 0.6 * r * std::cos(t), v[1] + 0.6 * r * std::sin(t)).z); }
                lampPod(m, {x, v[1], zs + v[3]}, r, shell, e.has("yellow"), e.has("cover"), e.has("stay"), F.at(x, v[1] - 1.42 * r));
            }
            put(e.has("hood") ? hood : still, m, v[0] > 0.01f); return;
        }
        case DrawnExtra::Bezel: {
            if (!need(2) || !lamp || !lamp->ok) return;
            const double w = v[0], h = v[1], cs = 0.30;
            for (int side = 0; side < 2; ++side) for (auto& L : lamp->cut) {
                const int N = int(L.size()); double a = 0; for (int i = 0; i < N; ++i) { const auto &p = L[size_t(i)], &q = L[size_t((i + 1) % N)]; a += p[0] * q[1] - q[0] * p[1]; }
                const double sg = a > 0 ? 1 : -1; const int K = f < 2 ? 8 : 5; Msh r; const int mt = mat(e, X_CHROME);
                auto P = [&](double x, double y, double up) { float gx, gy; const float zs = lamp->skin(float(x), float(y), &gx, &gy); const V nn = unit(V{-double(gx), -double(gy), 1}); return V{x, y, double(zs) + lamp->dz[side]} + nn * up; };
                sheet(r, N, K + 1, [&](int i, int j) {
                    const auto &p = L[size_t((i + N - 1) % N)], &q = L[size_t((i + 1) % N)], &c = L[size_t(i)]; double tx = q[0] - p[0], ty = q[1] - p[1]; const double l = std::max(1e-9, std::hypot(tx, ty)); tx /= l; ty /= l;
                    const double g = PI * j / K, off = w * (0.5 - cs - 0.5 * std::cos(g)); return P(c[0] + sg * ty * off, c[1] - sg * tx * off, -0.0015 + h * std::pow(std::sin(g), 0.75)); }, [&](int, int) { return mt; }, true, false);
                r.towards(0, {0, 0, 1}); if (side) r.mirror(); still.add(r);
            }
            return;
        }
        case DrawnExtra::Trace: case DrawnExtra::Patch: case DrawnExtra::Louvres: {
            const int dir = e.words.empty() ? -1 : Face::named(e.words[0]); if (dir < 0 || e.p.size() < 2) return;
            std::vector<VP> c; for (auto& p : e.p) c.push_back(uv(dir, p));
            double b[4]; box(c, 0.05, b); const Face F = face(dir, b[0], b[1], b[2], b[3], 0.007); if (!F.ok) return;
            if (e.kind == DrawnExtra::Trace) { if (!need(3)) return; bead(m, F, e.has("closed") ? smooth(c, true, 0.030, 0.010 * f) : flowing(c, 0.010 * f), e.has("closed"), v[0], v[1], v[2], mat(e, X_CHROME)); }
            else if (e.kind == DrawnExtra::Patch) { if (!need(1)) return; patch(m, F, smooth(c, true, need(2) ? v[1] : 0.012, 0.012 * f), v[0], mat(e)); }
            else { if (!need(2) || c.size() < 4) return;
                const int N = std::max(1, int(v[0])), mt = mat(e); const double pitch = 1.0 / N;
                for (int k = 0; k < N; ++k) {
                    const VP a0 = mix(c[0], c[3], (k + 0.10) * pitch), b0 = mix(c[1], c[2], (k + 0.10) * pitch), a1 = mix(c[0], c[3], (k + 0.86) * pitch), b1 = mix(c[1], c[2], (k + 0.86) * pitch); const int M = std::max(2, int(len(b0 - a0) / (0.030 * f)));
                    const size_t f0 = m.F.size(); const double h = v[1];
                    sheet(m, M + 1, 5, [&](int i, int j) { const double t = double(i) / M, s = j == 0 ? 0 : j == 1 ? 0.55 : 1, e2 = std::min(1.0, 8 * std::min(t, 1 - t) + 0.25), up = j == 0 ? -0.001 : j == 1 ? 0.62 * h : j == 2 ? h : j == 3 ? h - 0.0025 : -0.002; const VP q = mix(mix(a0, b0, t), mix(a1, b1, t), s - (j == 4 ? 0.10 : 0)); return F.at(q.x, q.y, up * e2); }, [&](int, int j) { return j == 3 ? int(X_SOOT) : mt; });
                    m.towards(f0, F.normal(a0.x, a0.y));
                } }
            put(home(e), m, !e.has("mid")); return;
        }
        case DrawnExtra::Scoop: {
            if (!need(5)) return;
            const double w = v[2], L = v[3], H = v[4], vz = -z(v[1]); const Face F = face(3, v[0] - w, v[0] + w, vz - 0.05, vz + L + 0.05); if (!F.ok) return;
            const int A = n(18, 6), C = n(16, 8), mt = mat(e, X_PAINT);
            auto P = [&](double t, double s, double in) {      // t 0 mouth .. 1 end, s 0..1 across
                const double g = PI * s, hh = (H - in) * std::pow(std::cos(0.5 * PI * std::pow(t, 1.35)), 0.8), ww = (0.5 * w - in) * (1 - 0.35 * t * t); const double cx = -std::copysign(std::pow(std::fabs(std::cos(g)), 0.62), std::cos(g)), sy = std::pow(std::sin(g), 0.55);
                return F.at(v[0] + ww * cx, vz + t * L + in * 0.4, std::max(-0.002, hh * sy)); };
            size_t f0 = m.F.size(); sheet(m, A + 1, C + 1, [&](int i, int j) { return P(double(i) / A, double(j) / C, 0); }, [&](int, int) { return mt; }); m.towards(f0, {0, 1, 0});
            f0 = m.F.size(); sheet(m, 2, C + 1, [&](int i, int j) { return P(0, double(j) / C, i ? 0.010 : 0); }, [&](int, int) { return mt; }); m.towards(f0, {0, 0, 1});
            f0 = m.F.size(); sheet(m, 5, C + 1, [&](int i, int j) { return P(0.55 * i / 4, double(j) / C, 0.010 + 0.004 * i); }, [&](int, int) { return int(X_SOOT); }); m.towards(f0, {0, -1, 0});
            f0 = m.F.size(); { const int c = m.v(F.at(v[0], vz + 0.5 * L, 0.3 * H)), r0 = int(m.P.size()); for (int j = 0; j <= C; ++j) m.v(P(0.5, double(j) / C, 0.026)); for (int j = 0; j < C; ++j) m.tri(c, r0 + j, r0 + j + 1, X_SOOT); } m.towards(f0, {0, 0, 1});
            put(home(e), m, v[0] > 0.01f); return;
        }
        case DrawnExtra::Wing: {
            if (!need(7)) return;
            const double Y = v[0], zc = z(v[1]), span = v[2], c = v[3], rk = v[4] * PI / 180, sx = v[5], ph = v[6]; const int mt = mat(e, X_CARBON), N = n(14, 6), M = n(20, 6);
            auto foil = [&](double t, double& y, double& u) {      // t 0..1 round the section from the trailing edge over the top
                const double a = 2 * PI * t; u = 0.5 + 0.5 * std::cos(a); const double th = 0.58 * (0.2969 * std::sqrt(std::max(0.0, u)) - 0.126 * u - 0.3516 * u * u + 0.2843 * u * u * u - 0.1036 * u * u * u * u); y = (a < PI ? 1 : -1) * th - 0.16 * u * (1 - u) * 1.6; };
            auto P = [&](double x, double t) { double y, u; foil(t, y, u); const double k = 1 - 0.10 * std::pow(std::fabs(2 * x / span), 4), dip = 0.018 * std::cos(PI * x / span); const double az = (0.35 - u) * c * k, ay = y * c * k; return V{x, Y - dip + ay * std::cos(rk) - az * std::sin(rk), zc + az * std::cos(rk) + ay * std::sin(rk)}; };
            size_t f0 = m.F.size(); sheet(m, M + 1, 2 * N, [&](int i, int j) { return P(span * (double(i) / M - 0.5), double(j) / (2 * N)); }, [&](int, int) { return mt; }, false, true); m.outward(f0);
            for (double s : {-1.0, 1.0}) {
                const double x = s * (0.5 * span + 0.004); plate(m, [&](double a, double b, double h) { return V{x + s * h, Y + b, zc - a}; }, rpoly({{-0.70 * c, -0.45 * ph, 0.02}, {0.42 * c, -0.60 * ph, 0.03}, {0.46 * c, 0.30 * ph, 0.03}, {-0.66 * c, 0.52 * ph, 0.02}}, n(4, 1)), -0.004, 0.004, 0.0015, 1, mt, mt, 0, 0, true);
            }
            { const Face F = face(3, sx - 0.05, sx + 0.05, -zc - 0.25, -zc + 0.15); if (F.ok) for (double s : {-1.0, 1.0}) { const V q = F.at(sx, -zc - 0.03), top{sx, Y - 0.020, zc + 0.02}; sweep(m, spline({V{s * q.x, q.y - 0.004, q.z + 0.05}, V{s * sx, gen::cab::mix(q.y, top.y, 0.55), q.z + 0.045}, V{s * top.x, top.y, top.z}}, n(6, 2)), {0, 0, 1}, rrect(0.010, 0.085, 0.004, 1), [](int) { return 1.0; }, mt == X_PAINT ? int(X_GLOSS) : mt); } }
            put(home(e), m, false); return;
        }
        case DrawnExtra::Flaps: {
            if (!need(2)) return;
            for (int k = 0; k < 4; ++k) {
                const auto& w = car.wheels[k]; if ((w.front && e.has("rear")) || (!w.front && e.has("front"))) continue;
                const double r = w.front ? car.wheelRadius : car.wheelRadiusRear, zc = w.pos[2] - r * 1.02 - 0.035, y1 = 0.86 * r, y0 = std::max(0.045, y1 - v[1]), cx = w.pos[0];
                plate(m, plane({cx, 0, zc}, {1, 0, 0}, {0, 1, -0.10}), rrect(v[0], y1 - y0, 0.012, n(3, 1), {0, 0.5 * (y0 + y1)}), -0.003, 0.003, 0.0012, 1, mat(e, X_RUBBER), mat(e, X_RUBBER), 0, 2, true);
            }
            put(still, m, false); return;
        }
        case DrawnExtra::Guard: {
            if (!need(5)) return;
            const double w = 0.5 * v[0], y0 = v[1], y1 = v[2], r = v[4]; const Face F = face(0, -w - 0.05, w + 0.05, y0 - 0.02, y1 + 0.02, 0.02); if (!F.ok) return;
            double zs = -1e9; for (int i = 0; i <= 10; ++i) for (int j = 0; j <= 6; ++j) zs = std::max(zs, F.at(-w + 0.2 * w * i, gen::cab::mix(y0, y1, j / 6.0)).z); zs += v[3]; const int mt = mat(e, X_CHROME), N = n(12, 6);
            tube(m, spline({{-w, y0, zs - 0.10}, {-w, y0 + 0.02, zs}, {-w * 0.96, y1 - 0.05, zs}, {-w * 0.80, y1, zs}, {w * 0.80, y1, zs}, {w * 0.96, y1 - 0.05, zs}, {w, y0 + 0.02, zs}, {w, y0, zs - 0.10}}, n(6, 3)), r, N, mt);
            tube(m, {{-w, gen::cab::mix(y0, y1, 0.45), zs}, {w, gen::cab::mix(y0, y1, 0.45), zs}}, 0.85 * r, N, mt); for (double s : {-0.38, 0.38}) tube(m, {{s * w, y0, zs - 0.05}, {s * w, y1, zs}}, 0.85 * r, N, mt);
            put(still, m, false); return;
        }
        case DrawnExtra::Exhaust: {
            if (!need(4)) return;
            const double r = v[2]; double zs = 1e9;      // the rearmost sheet above the pipe
            for (double up = 0.05; zs > 1e8 && up < 0.5; up += 0.05) for (auto& p : car.parts) if (painted(p.name)) for (auto& q : p.verts) if (q.pos[2] < zR && std::fabs(q.pos[0] - v[0]) < 0.09 && q.pos[1] > v[1] - 0.05 && q.pos[1] < v[1] + r + up) zs = std::min(zs, double(q.pos[2]));
            if (zs > 1e8) zs = zR - 0.6; const int mt = e.has("black") ? X_GLOSS : X_STEEL;
            lathe(m, plane({v[0], v[1], zs - v[3]}, {-1, 0, 0}, {0, 1, 0}), {{r - 0.006, -0.02}, {r - 0.006, -0.004}, {r - 0.003, 0}, {r, -0.003}, {r, -0.16 - v[3]}, {0, -0.16 - v[3]}}, n(28, 10), {mt});
            { const size_t f0 = m.F.size(); lathe(m, plane({v[0], v[1], zs - v[3]}, {-1, 0, 0}, {0, 1, 0}), {{r - 0.006, -0.01}, {r - 0.007, -0.10}, {0, -0.10}}, n(28, 10), {X_SOOT}, false); m.towards(f0, {0, 0, -1}); }
            put(still, m, v[0] > 0.01f); return;
        }
        case DrawnExtra::Fin: {
            if (!need(4)) return;
            const double z0 = -z(v[0]), z1 = -z(v[1]), H = v[2], t = v[3]; const Face F = face(3, -0.04, 0.04, z0 - 0.03, z1 + 0.03); if (!F.ok) return; const int A = n(26, 8), mt = mat(e, X_PAINT);
            auto rise = [&](double s) { return H * std::pow(s, 0.8) * (s > 0.9 ? 1 - 0.55 * std::pow((s - 0.9) / 0.1, 2) : 1); }; const size_t f0 = m.F.size();
            sheet(m, A + 1, 5, [&](int i, int j) { const double s = double(i) / A; const V q = F.at(0, gen::cab::mix(z0, z1, s)); static const double X[5] = {-1.6, -1, 0, 1, 1.6}, K[5] = {0, 0.55, 1, 0.55, 0}; return V{0.5 * t * X[j] * (j == 0 || j == 4 ? 1.6 : 1), q.y - (j == 0 || j == 4 ? 0.003 : 0) + K[j] * rise(s), q.z}; }, [&](int, int) { return mt; }); m.towards(f0, {0, 1, 0});
            put(home(e), m, false); return;
        }
        case DrawnExtra::Canard: {
            if (!need(5)) return;
            const double x = v[0], y = v[1], L = v[2], W = v[3], rk = v[4] * PI / 180; const Face F = face(2, -zF - 1.2, -zF - 0.2, y - 0.1, y + 0.2); if (!F.ok) return; (void)x; const int mt = mat(e, X_CARBON), N = n(12, 5); const double u0 = -zF - x;
            const size_t f0 = m.F.size(); sheet(m, N + 1, 4, [&](int i, int j) { const double t = double(i) / N, u = u0 + (t - 0.5) * L, yy = y + (t - 0.3) * L * std::tan(rk), w = W * std::sin(PI * std::min(1.0, 0.15 + 0.85 * t) * 0.5); const V q = F.at(u, yy); const bool out = j == 1 || j == 2; return V{q.x - 0.004 + (out ? w : 0), q.y + (j >= 2 ? 0.005 : 0) + (out ? 0.012 * t : 0), q.z}; }, [&](int, int) { return mt; }, false, true); m.outward(f0);
            put(still, m, true); return;
        }
        case DrawnExtra::Strakes: {
            if (!need(5)) return;
            const int N = int(v[0]); const double W = v[1], y = v[2], L = v[3], H = v[4]; double back = 1e9; for (auto& p : car.parts) if (painted(p.name)) for (auto& q : p.verts) if (q.pos[2] < zR && q.pos[1] > y - 0.05 && q.pos[1] < y + 0.45) back = std::min(back, double(q.pos[2])); if (back > 1e8) return; const int mt = mat(e, X_BLACK);
            for (int k = 0; k < N; ++k) { const double x = N > 1 ? W * (double(k) / (N - 1) - 0.5) : 0, zs = back + 0.05 + 0.10 * std::pow(std::fabs(x) / (0.5 * W + 0.01), 2); plate(m, [&](double a, double b, double h) { return V{x + h, y + b, zs + a}; }, rpoly({{0, 0.5 * H, 0.01}, {0, -0.35 * H, 0.02}, {0.55 * L, -0.5 * H, 0.03}, {L, 0.1 * H, 0.02}, {L, 0.6 * H, 0.01}}, n(3, 1)), -0.0035, 0.0035, 0.001, 1, mt, mt, 0, 0, true); }
            // the tray they hang from: high at its rear edge, down to the floor in front
            const double B = 0.5 * W + 0.03, t = 0.007; const int A = n(20, 6);
            for (int s : {0, 1}) { const size_t f0 = m.F.size(); sheet(m, A + 1, 9, [&](int i, int j) { const double x = B * (2.0 * i / A - 1), a = double(j) / 8; return V{x, y + (0.5 - 0.95 * std::pow(a, 0.8)) * H + (s ? t : 0), back + 0.045 + 0.10 * std::pow(x / B, 2) + a * (L + 0.05)}; }, [&](int, int) { return mt; }); m.towards(f0, {0, s ? 1.0 : -1.0, 0}); }
            { const size_t f0 = m.F.size(); sheet(m, A + 1, 2, [&](int i, int j) { const double x = B * (2.0 * i / A - 1); return V{x, y + 0.5 * H + (j ? t : 0), back + 0.045 + 0.10 * std::pow(x / B, 2)}; }, [&](int, int) { return mt; }); m.towards(f0, {0, 0, -1}); }
            put(still, m, false); return;
        }
        case DrawnExtra::Skirt: {
            if (!need(2)) return;
            const double r0 = car.wheelRadius + 0.075, r1 = car.wheelRadiusRear + 0.075, u0 = -(zF - r0), u1 = -(zR + r1); double low = 1e9; for (auto& p : car.parts) if (p.name == "Body" || p.name.rfind("Door_", 0) == 0) for (auto& q : p.verts) if (q.pos[2] < zF - r0 - 0.2 && q.pos[2] > zR + r1 + 0.2) low = std::min(low, double(q.pos[1]));
            const Face F = face(2, u0 - 0.02, u1 + 0.02, low, low + 0.20); if (!F.ok) return; const int A = n(40, 10), mt = mat(e, X_BLACK); const double o = v[0], dr = v[1]; const size_t f0 = m.F.size();
            sheet(m, A + 1, 6, [&](int i, int j) { const double t = double(i) / A, u = gen::cab::mix(u0, u1, t), k = std::min(1.0, 7 * std::min(t, 1 - t) + 0.15); const V q = F.at(u, low + 0.045); static const double X[6] = {-0.03, 1, 1.05, 1, 0.12, -0.03}, Y[6] = {-0.55, -0.55, -0.45, -0.32, 0.50, 0.60}; return V{q.x + (X[j] < 0 ? X[j] : o * k * X[j]), low + dr * (Y[j] + 0.35), q.z}; }, [&](int, int) { return mt; }, false, true); m.outward(f0);
            put(still, m, true); return;
        }
        case DrawnExtra::Load: {
            if (!need(4) || e.words.empty()) return;
            const double x = v[0], u = -z(v[1]); const Face F = face(3, -0.4, 0.4, u - 0.6, u + 0.6, 0.03); if (!F.ok) return;
            loadOn(m, e.words[0], F.at(x, u) * 1.0 + V{0, double(v[2]), 0}, v[3] * PI / 180); put(still, m, false); return;
        }
        case DrawnExtra::Snorkel: {
            if (!need(5)) return;
            const double y0 = v[0], y1 = v[1], z0 = -z(v[2]), z1 = -z(v[3]), R = v[4];
            const Face F = face(2, std::min(z0, z1) - 0.25, std::max(z0, z1) + 0.25, y0 - 0.1, y1 + 0.1);
            if (!F.ok) return;
            const int mt = mat(e, X_BLACK), md = mat(e, X_SOOT);
            const int S = n(16, 8);
            auto addBox = [&](Msh& mm, V a, V b, int matId) {
                plate(mm, [&](double u, double v2, double h) { return V{u, v2, h}; },
                    {{a.x, a.y}, {b.x, a.y}, {b.x, b.y}, {a.x, b.y}}, a.z, b.z, 0.002, 1, matId, matId, 0, 0, true);
            };
            const V p0 = F.at(z0, y0, R * 0.65);
            const V p1 = F.at(gen::cab::mix(z0, z1, 0.38), y0 + 0.16, R * 0.90);
            const V p2 = F.at(gen::cab::mix(z0, z1, 0.72), gen::cab::mix(y0, y1, 0.52), R * 0.85);
            const V p3 = F.at(z1, y1 - 0.06, R * 0.85);
            const V p4 = p3 + V{0, 0.08, 0.01};
            tube(m, {p0, p1, p2, p3, p4}, R, S, mt);
            // ram head oriented forward (+Z)
            const V hc = p4 + V{0, 0.02, 0.035};
            addBox(m, hc - V{R * 1.15, R * 1.10, R * 0.65}, hc + V{R * 1.15, R * 1.10, R * 1.45}, mt);
            addBox(m, hc + V{-R * 0.95, -R * 0.90, R * 1.40}, hc + V{R * 0.95, R * 0.90, R * 1.50}, md);
            // fender base flange & upper pillar bracket
            const V fb = F.at(z0, y0, 0.004);
            addBox(m, fb - V{0.018, R * 1.45, R * 1.85}, fb + V{0.025, R * 1.45, R * 1.85}, mt);
            const V br = F.at(z1, y1 - 0.22, 0.005);
            addBox(m, br - V{0.015, 0.018, 0.025}, br + V{R * 1.25, 0.018, 0.025}, mt);
            put(still, m, false); return;
        }
        case DrawnExtra::Hooks: {
            if (!need(4)) return;
            const bool back = e.has("rear");
            const double x = v[0], y = v[1], out = v[2], R = v[3];
            const Face F = face(back ? 1 : 0, -x - 0.12, x + 0.12, y - 0.12, y + 0.12);
            if (!F.ok) return;
            const int mt = mat(e, X_BRONZE), mb = mat(e, X_BLACK);
            const int S = n(14, 6);
            const double sg = back ? -1.0 : 1.0;
            const V q = F.at(x, y, 0.004);
            // mounting flange plate
            plate(m, [&](double u, double v2, double h) { return V{u, v2, h}; },
                {{q.x - 0.036, q.y - 0.032}, {q.x + 0.036, q.y - 0.032}, {q.x + 0.036, q.y + 0.032}, {q.x - 0.036, q.y + 0.032}},
                q.z - 0.012, q.z + 0.018, 0.002, 1, mb, mb, 0, 0, true);
            // forged D-ring shackle loop projecting outward
            std::vector<V> ring;
            const int K = 12;
            for (int i = 0; i <= K; ++i) {
                const double a = -0.5 * PI + PI * i / K;
                ring.push_back(q + V{std::sin(a) * R * 1.5, -0.008, sg * (0.012 + out * (0.5 + 0.5 * std::cos(a)))});
            }
            tube(m, ring, R * 0.42, S, mt);
            put(still, m, true); return;
        }
        default: return;
        }
    }
    Part made(Msh& m, const char* name, int kind) {
        m.shade(38);
        Part p; p.name = name; p.kind = kind; std::map<int, std::vector<uint32_t>> by;
        for (size_t i = 0; i < m.P.size(); ++i) { Vertex q{}; const V &a = m.P[i], &b = m.N[i]; q.pos[0] = float(a.x); q.pos[1] = float(a.y); q.pos[2] = float(a.z); q.nrm[0] = float(b.x); q.nrm[1] = float(b.y); q.nrm[2] = float(b.z); p.verts.push_back(q); }
        for (size_t i = 0; i < m.F.size(); ++i) for (int c : m.F[i]) by[m.M[i]].push_back(uint32_t(c));
        for (auto& kv : by) { p.submeshes.push_back({base + kv.first, uint32_t(p.indices.size()), uint32_t(kv.second.size())}); p.indices.insert(p.indices.end(), kv.second.begin(), kv.second.end()); }
        if (kind != PK_STATIC) for (auto& q : car.parts) if (q.kind == kind) { std::memcpy(p.pivot, q.pivot, 12); std::memcpy(p.axis, q.axis, 12); p.openAngle = q.openAngle; return p; }
        p.kind = PK_STATIC; return p;
    }
};
}  // namespace

void buildExtras(const Drawing& d, VehicleMesh& car, const LampMount* lamp, double fine) {
    if (d.extras.empty()) return;
    Works w(d, car, lamp, fine);
    for (auto& e : d.extras) w.one(e);
    std::vector<Part> made;
    if (!w.still.F.empty()) made.push_back(w.made(w.still, "Extra_Parts", PK_STATIC));
    if (!w.hood.F.empty()) made.push_back(w.made(w.hood, "Extra_Hood", PK_HOOD));
    if (!w.lid.F.empty()) made.push_back(w.made(w.lid, "Extra_Lid", PK_TRUNK));
    if (made.empty()) return;
    auto M = materials();
    for (auto& m : M) if (m.role == R_PAINT || m.role == R_PAINT2) for (auto& c : car.materials) if (c.role == m.role || (m.role == R_PAINT2 && c.role == R_PAINT)) { const std::string n = m.name; const int role = m.role; m = c; m.name = n; m.role = role; if (c.role == role) break; }
    car.materials.insert(car.materials.end(), M.begin(), M.end());
    for (auto& p : made) car.parts.push_back(std::move(p));
}
}  // namespace vg
