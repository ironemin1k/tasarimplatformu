// vk_levriero_jewel.cpp - the small things on the Levriero's skin: door mirrors, badges, lettering, wipers
#include "vk_levriero_int.h"
#include <cmath>
#include <functional>

namespace vg::lev {
namespace {
// where a line of sight from outside meets the hull
bool seen(const Net& T, V from, P2 at, double& u, double& v) { const P2v r = T.trace({at}, from); if (r.empty()) return false; u = r[0].x; v = r[0].y; return true; }
// one stroke of the pen lying on a surface: thin, broad, thin
void pen(Msh& m, const std::vector<V>& p, const std::vector<V>& n, const std::function<double(double)>& w, double h, int mat) {
    const int N = int(p.size()), b = int(m.P.size()); const size_t f0 = m.F.size();
    for (int i = 0; i < N; ++i) { const V t = unit(p[size_t(std::min(N - 1, i + 1))] - p[size_t(std::max(0, i - 1))]), o = unit(cross(n[size_t(i)], t)); const double k = .5 * w(double(i) / (N - 1)), e = std::min(.35 * k, .0008); const V q = p[size_t(i)], u = n[size_t(i)];
        m.v(q - o * k - u * .001); m.v(q - o * k + u * (h - e)); m.v(q - o * (k - e) + u * h); m.v(q + u * (h + .12 * k)); m.v(q + o * (k - e) + u * h); m.v(q + o * k + u * (h - e)); m.v(q + o * k - u * .001); }
    for (int i = 0; i + 1 < N; ++i) for (int j = 0; j < 6; ++j) m.quad(b + 7 * i + j, b + 7 * i + j + 1, b + 7 * i + 8 + j, b + 7 * i + 7 + j, mat);
    for (int e = 0; e < 2; ++e) { const int a = b + (e ? 7 * (N - 1) : 0); for (int j = 1; j < 6; ++j) { if (e) m.tri(a, a + j, a + j + 1, mat); else m.tri(a, a + j + 1, a + j, mat); } }
    double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])]; o += dot(cross(m.P[size_t(m.F[i][1])] - a, m.P[size_t(m.F[i][2])] - a), n[size_t(std::min(N - 1, (m.F[i][0] - b) / 7))]); } if (o < 0) m.flip(f0);
}
}  // namespace

void jewels(Car& c) {
    const Net& T = c.T; const int paint = c.mat("Paint_Body"), black = c.mat("Plastic_Black_Gloss"), satin = c.mat("Plastic_Black_Satin"), bronze = c.mat("Bronze_Satin"), pane = c.mat("Mirror_Pane"), rubber = c.mat("Wiper_Rubber");
    // ---------------------------------------------------------------- door mirrors: an almond on a blade that grows out of the door's shoulder
    {
        const V O{.905, .985, .205}; const double yaw = .16; const V ax{std::cos(yaw), .10, -std::sin(yaw) * .9}, X = unit(ax), Z = unit(cross(X, V{0, 1, 0})), Y = cross(Z, X); const V fw = Z.z > 0 ? Z : Z * -1;      // X outwards, fw forwards
        const double L = .205; auto round = [](double t, double p, double q) { const double e = std::fabs(2 * std::pow(clamp01(t), .875) - 1); return std::pow(std::max(0.0, 1 - std::pow(e, p)), q); }; auto H = [&](double t) { return .0530 * round(t, 2.5, .56) * (1 - .10 * t); }; auto D = [&](double t) { return .086 * round(t, 2.4, .60); };      // both close to nothing at the ends
        auto at = [&](double t, double y, double z) { return O + X * (L * t) + Y * y + fw * z; };
        Msh m; const int n = c.seg(34, 9), k = c.seg(22, 7); const double t0 = .0, t1 = 1.0;
        std::vector<double> ts; for (int i = 0; i <= n; ++i) ts.push_back(mix(t0 + .0006, t1 - .0006, .5 - .5 * std::cos(PI * i / n)));
        const size_t f0 = m.F.size();
        sheet(m, n + 1, k + 1, [&](int i, int j) { const double t = ts[size_t(i)], a = PI * j / k, h = std::max(.0006, H(t)), d = std::max(.0006, D(t)); return at(t, h * std::cos(a), d * std::pow(std::sin(a), .80)); }, [&](int, int j) { return j * 1.0 / k > .72 ? black : paint; });
        for (int e = 0; e < 2; ++e) { const int a = int(m.P.size()) - (n + 1) * (k + 1) + (e ? n * (k + 1) : 0); for (int j = 1; j < k; ++j) { if (e) m.tri(a, a + j + 1, a + j, paint); else m.tri(a, a + j, a + j + 1, paint); } }
        { double o = 0; for (size_t i = f0; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])]; o += dot(cross(m.P[size_t(m.F[i][1])] - a, m.P[size_t(m.F[i][2])] - a), a - at(.5, 0, 0)); } if (o < 0) m.flip(f0); }
        // back: rolled rim, recess, glass turned towards the driver
        std::vector<P2> rim; for (int i = 0; i <= n; ++i) rim.push_back({L * ts[size_t(i)], H(ts[size_t(i)])}); for (int i = n - 1; i > 0; --i) rim.push_back({L * ts[size_t(i)], -H(ts[size_t(i)])}); std::reverse(rim.begin(), rim.end());
        const auto in = inset(rim, .0065), in2 = inset(rim, .0090); const int N = int(rim.size()); const size_t f1 = m.F.size(); const int b = int(m.P.size());
        auto P = [&](P2 q, double z) { return O + X * q.x + Y * q.y + fw * z; }; const std::vector<P2>* rings[5] = {&rim, &rim, &in, &in, &in2}; const double zz[5] = {.0008, -.0040, -.0052, .0010, .0060}; const V tn = unit(V{-.30, .03, -.94}), g0 = P({.5 * L, 0}, .0065);
        for (int r = 0; r < 5; ++r) for (auto& q : *rings[r]) m.v(P(q, zz[r]));
        for (int r = 0; r < 4; ++r) for (int i = 0; i < N; ++i) { const int j = (i + 1) % N; m.quad(b + r * N + i, b + r * N + j, b + (r + 1) * N + j, b + (r + 1) * N + i, r == 0 ? paint : black); }
        { double o = 0; for (size_t i = f1; i < m.F.size(); ++i) { const V a = m.P[size_t(m.F[i][0])]; o += dot(cross(m.P[size_t(m.F[i][1])] - a, m.P[size_t(m.F[i][2])] - a), fw * -1); } if (o < 0) m.flip(f1); }
        both(c, "Mirror", m, 34, PK_DOOR, RG_SIDES);
        { Msh g; const int g1 = int(g.P.size()); for (auto& q : in2) { V p = P(q, .0065); p = p - tn * dot(p - g0, tn) * .55; g.v(p); } const int mid = g.v(g0); for (int i = 0; i < N; ++i) g.tri(g1 + i, g1 + (i + 1) % N, mid, pane); g.towards(0, fw * -1); for (auto& q : g.P) (void)q; Part& L2 = c.part("Mirror_L", PK_DOOR); Part& R2 = c.part("Mirror_R", PK_DOOR); const size_t a0 = L2.verts.size(), a1 = R2.verts.size(); put(L2, g, 90, false, RG_SIDES); put(R2, g, 90, true, RG_SIDES); for (size_t i = a0; i < L2.verts.size(); ++i) { L2.verts[i].nrm[0] = float(tn.x); L2.verts[i].nrm[1] = float(tn.y); L2.verts[i].nrm[2] = float(tn.z); } for (size_t i = a1; i < R2.verts.size(); ++i) { R2.verts[i].nrm[0] = float(-tn.x); R2.verts[i].nrm[1] = float(tn.y); R2.verts[i].nrm[2] = float(tn.z); } }
        // the blade
        // slim from the side: a wing profile with its long axis across the car would show its flat, so it stands edge-on to the wind and narrow,
        // splits into two tines like the wheel's spokes, and grows out of the door on a spread foot
        double u = 0, v = 0; if (seen(T, {0, 1, 0}, {.850, .215}, u, v)) { const V f = T.at(u, v) - V{0, .006, 0}, e = at(.30, -.041, .036); Msh s; const int N = c.lod < 2 ? 22 : 8, A = c.lod == 0 ? 18 : 10; std::vector<P2> o; for (int i = 0; i < A; ++i) { const double a = 2 * PI * i / A, cs = std::cos(a), sn = std::sin(a); o.push_back({.0050 * cs * (1 + .25 * sn), .0125 * sn}); }
            for (int k = -1; k <= 1; k += 2) { if (c.lod > 1 && k > 0) break; std::vector<V> w; for (int i = 0; i <= N; ++i) { const double t = double(i) / N, b = std::sin(PI * t); V p = f * (1 - t) + e * t + V{.030 * b, -.014 * b, 0}; p.z += c.lod > 1 ? 0 : k * (.0075 + .0125 * std::pow(b, 1.4)); w.push_back(p); }
                sweep(s, w, {0, 0, 1}, o, [&](int i) { const double t = double(i) / N; return mix(1.0, .72, ramp(0, .7, t)) + .75 * std::pow(1 - ramp(0, .20, t), 2) + .45 * std::pow(ramp(.82, 1, t), 2); }, black, false, 0); }
            both(c, "Mirror", s, 60, PK_DOOR, RG_SIDES); }
    }
    // the moulded block where bonnet, wing, door and pillar meet
    if (c.lod < 3 && c.baseLine.size() > 3) { Msh s; double u = 0, v = 0; const bool ok = seen(T, {0, 1, 0}, {.7475, .397}, u, v); const V o = ok ? T.at(u, v) + V{0, -.0012, 0} : V{.7475, .8800, .397}, up = unit(V{-.30, 1, .02}), d = unit(V{.020, -.0045, -.10}); pillow(s, plane(o, d, cross(up, d)), .030, .0115, .0068, .8, .7, c.lod ? 14 : 30, c.lod ? 8 : 16, rubber); both(c, "Body", s, 60, PK_STATIC, RG_GREENHOUSE); }
    // ---------------------------------------------------------------- badges
    if (c.lod < 3) {
        Msh m; for (int sd = -1; sd <= 1; sd += 2) { std::vector<V> p, n; for (int i = 0; i <= 14; ++i) { const double t = i / 14.0; double u, v; if (!seen(T, {0, 0, 1}, {.0016 + .0290 * std::pow(t, 1.15), .478 + .046 * t}, u, v)) continue; V q = T.at(u, v), k = T.normal(u, v); q.x *= sd; k.x *= sd; p.push_back(q); n.push_back(k); } if (p.size() > 3) pen(m, p, n, [](double t) { return .0022 + .0062 * std::pow(t, 1.3) * (1 - .15 * t); }, .0024, bronze); }
        put(c.part("Badge_F"), m, 40, false, RG_NOSE);
        Msh r; const char* word = "VALTORRE"; const int N = 8; for (int i = 0; i < N; ++i) { const double x = (3.5 - i) * .058; double u, v; if (!seen(T, {0, 0, -1}, {std::fabs(x), .725}, u, v)) continue; V o = T.at(u, v), k = T.normal(u, v); if (x < 0) { o.x = -o.x; k.x = -k.x; } const V up = unit(V{0, 1, 0} - k * k.y); const char s[2] = {word[i], 0}; script::write(r, plane(o, cross(up, k), up), s, 0, 0, .0225, .0016, bronze, .085, 0, true); }
        put(c.part("Badge_R"), r, 40, false, RG_TAIL);
    }
    // ---------------------------------------------------------------- wipers, parked along the foot of the screen
    {
        const P2v hb = c.D.curve2("kaput_arka", 60); auto edge = [&](double x) { x = std::fabs(x); for (size_t i = 0; i + 1 < hb.size(); ++i) if (hb[i + 1].x >= x) return mix(hb[i].y, hb[i + 1].y, (x - hb[i].x) / std::max(1e-9, hb[i + 1].x - hb[i].x)); return hb.back().y; };
        auto on = [&](double x, double z, double h) { static thread_local double u, v; u = 6; v = .7 * (c.C.nv - 1) * (1 - .5 * std::fabs(x)); c.C.find(2, {std::fabs(x), z}, u, v); V p = c.C.at(u, v) + c.C.normal(u, v) * h; if (x < 0) p.x = -p.x; return p; };
        Msh m; static const double w[2][3] = {{.560, .030, .10}, {.010, -.500, .02}};
        for (auto& q : w) { std::vector<V> b, a, l; const int n = c.seg(26, 7); for (int i = 0; i <= n; ++i) { const double t = double(i) / n, x = mix(q[0], q[1], t), z = edge(x) - .050 - .030 * std::sin(PI * t); b.push_back(on(x, z, .010)); l.push_back(on(x, z, .003)); } for (int i = 0; i <= n; ++i) { const double t = double(i) / n, x = mix(q[0] + .05, mix(q[0], q[1], .52), t), z = edge(x) - mix(-.02, .066, std::pow(t, .7)); a.push_back(on(x, z, mix(.018, .020, t))); }
            sweep(m, b, {0, 1, 0}, rrect(.010, .008, .003, 2), [](int) { return 1.0; }, satin); sweep(m, l, {0, 1, 0}, rrect(.0025, .010, .001, 1), [](int) { return 1.0; }, rubber); sweep(m, a, {0, 1, 0}, rrect(.016, .007, .003, 2), [&](int i) { return mix(1.15, .62, double(i) / n); }, satin); }
        put(c.part("Wiper"), m, 40, false, RG_GREENHOUSE);
    }
}
}  // namespace vg::lev
