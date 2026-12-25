// vk_panels.cpp - cuts the bumper covers and front fenders out of the generated shell (see vk_panels.h)
#include "vk_panels.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <unordered_map>

namespace vg {
const char* const kPanelNames[PN_COUNT] = {"Bumper_Cover_F", "Bumper_Cover_R", "Fender_L", "Fender_R"};

namespace {
const double kSlope = 0.30;      // least change of a seam's field along the skin (see split)
const double kGap = 0.0042, kSheet = 0.010, kStrip = 0.0135, kStripHalf = 0.014;
struct D3 { double x, y, z; };
D3 operator+(D3 a, D3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
D3 operator-(D3 a, D3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
D3 operator*(D3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(D3 a, D3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
D3 cross(D3 a, D3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
D3 unit(D3 a) { double l = std::sqrt(dot(a, a)); return l > 1e-15 ? a * (1 / l) : D3{0, 1, 0}; }
D3 posOf(const Vertex& v) { return {v.pos[0], v.pos[1], v.pos[2]}; }
D3 nrmOf(const Vertex& v) { return {v.nrm[0], v.nrm[1], v.nrm[2]}; }
Vertex vert(D3 p, D3 n) { Vertex v{}; n = unit(n); v.pos[0] = float(p.x); v.pos[1] = float(p.y); v.pos[2] = float(p.z); v.nrm[0] = float(n.x); v.nrm[1] = float(n.y); v.nrm[2] = float(n.z); return v; }

double smin(double a, double b, double k) { double h = std::max(k - std::fabs(a - b), 0.0) / k; return std::min(a, b) - h * h * k * 0.25; }
// signed distance to the line a -> b in a plane, positive on its right
double right(double ax, double ay, double bx, double by, double px, double py) {
    double dx = bx - ax, dy = by - ay, l = std::hypot(dx, dy) + 1e-12;
    return ((px - ax) * dy - (py - ay) * dx) / l;
}

using Field = std::function<double(D3)>;

struct Builder {
    std::vector<Vertex> v;
    std::vector<std::vector<uint32_t>> by;
    void tri(int m, uint32_t a, uint32_t b, uint32_t c) { if (int(by.size()) <= m) by.resize(size_t(m) + 1); auto& L = by[size_t(m)]; L.push_back(a); L.push_back(b); L.push_back(c); }
    void finish(Part& p) {
        p.verts.swap(v); p.indices.clear(); p.submeshes.clear();
        for (size_t m = 0; m < by.size(); ++m) if (!by[m].empty()) { p.submeshes.push_back({int(m), uint32_t(p.indices.size()), uint32_t(by[m].size())}); p.indices.insert(p.indices.end(), by[m].begin(), by[m].end()); }
    }
};

// One side of a cut: the triangles of `src` where sign * f >= gap / 2, with a hem along the new edges
// Outlines of the lamp openings, in runs of a few edges with a box around each: most points are far from most of them.
struct Loops {
    struct Edge { float x, y, z, ux, uy, uz, inv; };
    struct Run { float lo[3], hi[3]; std::vector<Edge> e; };
    std::vector<Run> runs;
    explicit Loops(const std::vector<std::vector<std::array<float, 3>>>& L) {
        for (auto& l : L) for (size_t i = 0; i < l.size(); ++i) {
            const auto &a = l[i], &b = l[(i + 1) % l.size()];
            if (i % 12 == 0) { runs.emplace_back(); for (int c = 0; c < 3; ++c) { runs.back().lo[c] = 1e9f; runs.back().hi[c] = -1e9f; } }
            Run& r = runs.back();
            Edge e{std::fabs(a[0]), a[1], a[2], std::fabs(b[0]) - std::fabs(a[0]), b[1] - a[1], b[2] - a[2], 0};
            const float uu = e.ux * e.ux + e.uy * e.uy + e.uz * e.uz; e.inv = uu > 1e-12f ? 1 / uu : 0;
            for (auto* q : {&a, &b}) for (int c = 0; c < 3; ++c) { const float v = c ? (*q)[size_t(c)] : std::fabs((*q)[0]); r.lo[c] = std::min(r.lo[c], v); r.hi[c] = std::max(r.hi[c], v); }
            r.e.push_back(e);
        }
    }
    bool empty() const { return runs.empty(); }
};
float loopDist(const Loops& L, D3 p, float cap) {       // to the outlines of the lamp openings (both sides of the car), no further than cap
    const float q[3] = {float(std::fabs(p.x)), float(p.y), float(p.z)}; float m = cap * cap;
    for (auto& r : L.runs) {
        float far = 0; for (int c = 0; c < 3; ++c) { const float d = std::max(0.f, std::max(r.lo[c] - q[c], q[c] - r.hi[c])); far += d * d; }
        if (far >= m) continue;
        for (auto& e : r.e) {
            const float ax = e.x - q[0], ay = e.y - q[1], az = e.z - q[2], t = std::max(0.f, std::min(1.f, -(ax * e.ux + ay * e.uy + az * e.uz) * e.inv));
            const float x = ax + e.ux * t, y = ay + e.uy * t, z = az + e.uz * t; m = std::min(m, x * x + y * y + z * z);
        }
    }
    return std::sqrt(m);
}
// 1 well away from the lamps, almost 0 at their edge: hem and strip get shallow there, because the lamp's pocket starts behind them
double besideLamp(const Loops& L, D3 p) { return std::max(0.02, std::min(1.0, (loopDist(L, p, 0.034f) - 0.008) / 0.024)); }
struct Side {
    const Part& src; const std::vector<double>& f; double sign; const Field& field; const PanelMats& M; const Loops& lamp;
    Builder B;
    std::vector<int> map;
    std::unordered_map<uint64_t, uint32_t> cut;
    std::vector<double> g;
    Side(const Part& s, const std::vector<double>& f_, const std::vector<double>& w, double sg, const Field& fl, const PanelMats& m, const Loops& l) : src(s), f(f_), sign(sg), field(fl), M(m), lamp(l), map(s.verts.size(), -1), g(s.verts.size()) {
        for (size_t i = 0; i < g.size(); ++i) { g[i] = sign * f[i] - kGap / 2 * w[i]; if (std::fabs(g[i]) < 8e-5) g[i] = 0; }   // a point next to the line lies on it: no slivers
    }
    uint32_t keep(uint32_t i) { if (map[i] < 0) { map[i] = int(B.v.size()); B.v.push_back(src.verts[i]); } return uint32_t(map[i]); }
    uint32_t mid(uint32_t a, uint32_t b) {
        uint64_t k = (uint64_t(std::min(a, b)) << 32) | std::max(a, b);
        auto it = cut.find(k); if (it != cut.end()) return it->second;
        if (a > b) std::swap(a, b);
        // the same point whichever side of the edge asks for it
        D3 p = posOf(src.verts[a]), q = posOf(src.verts[b]), na = nrmOf(src.verts[a]), nb = nrmOf(src.verts[b]);
        double t = g[a] / (g[a] - g[b]);
        Vertex v = vert(p + (q - p) * t, na + (nb - na) * t);
        v.uv[0] = src.verts[a].uv[0]; v.uv[1] = src.verts[a].uv[1];
        uint32_t id = uint32_t(B.v.size()); B.v.push_back(v); cut.emplace(k, id); return id;
    }
    void run(const std::vector<char>& clip) {   // clip[material]: sheet that is cut; everything else stays on the negative side
        std::vector<std::array<uint32_t, 2>> hem;
        for (auto& sm : src.submeshes) {
            int m = sm.material; bool c = clip[size_t(m)] != 0, outer = m == M.paint || m == M.paint2;
            for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) {
                uint32_t t[3] = {src.indices[i], src.indices[i + 1], src.indices[i + 2]};
                if (!c) { if (sign < 0) B.tri(m, keep(t[0]), keep(t[1]), keep(t[2])); continue; }
                int in = 0, out = 0; for (uint32_t k : t) { in += g[k] > 0; out += g[k] < 0; }
                if (!in) continue;
                uint32_t poly[5]; bool on[5]; int n = 0;
                if (!out) for (uint32_t k : t) { on[n] = g[k] == 0; poly[n++] = keep(k); }
                else for (int k = 0; k < 3; ++k) {
                    uint32_t a = t[k], b = t[(k + 1) % 3];
                    if (g[a] >= 0) { on[n] = g[a] == 0; poly[n++] = keep(a); }
                    if ((g[a] > 0 && g[b] < 0) || (g[a] < 0 && g[b] > 0)) { on[n] = true; poly[n++] = mid(a, b); }
                }
                for (int k = 1; k + 1 < n; ++k) B.tri(m, poly[0], poly[k], poly[k + 1]);
                if (outer) for (int k = 0; k < n; ++k) if (on[k] && on[(k + 1) % n]) hem.push_back({poly[k], poly[(k + 1) % n]});
            }
        }
        // the hem: the outer skin turns in over a small round and runs down to the inner skin
        std::unordered_map<uint64_t, uint32_t> weld; std::vector<D3> dir; std::vector<uint32_t> of; std::vector<std::array<uint32_t, 2>> E;
        auto id = [&](uint32_t i) {
            const float* p = B.v[i].pos;
            uint64_t k = uint64_t(uint32_t(std::lround(p[0] * 50000) + (1 << 20))) * 73856093u ^ uint64_t(uint32_t(std::lround(p[1] * 50000) + (1 << 20))) * 0x9E3779B97F4A7C15ull ^ (uint64_t(uint32_t(std::lround(p[2] * 50000) + (1 << 20))) << 32) * 83492791u;
            auto it = weld.emplace(k, uint32_t(of.size())); if (it.second) { of.push_back(i); dir.push_back({0, 0, 0}); } return it.first->second;
        };
        for (auto& h : hem) {
            D3 a = posOf(B.v[h[0]]), b = posOf(B.v[h[1]]), n = nrmOf(B.v[h[0]]), d = cross(b - a, n);
            if (dot(b - a, b - a) < 1e-14) continue;
            std::array<uint32_t, 2> e{id(h[0]), id(h[1])};
            d = unit(d); dir[e[0]] = dir[e[0]] + d; dir[e[1]] = dir[e[1]] + d; E.push_back(e);
        }
        const int rows = 4; const double depth[rows] = {0, 0.0007, 0.0030, kSheet};
        std::vector<uint32_t> first(of.size());
        for (size_t i = 0; i < of.size(); ++i) {
            D3 p = posOf(B.v[of[i]]), n = nrmOf(B.v[of[i]]), w = unit(dir[i]);
            first[i] = uint32_t(B.v.size());
            const double low = besideLamp(lamp, p);
            for (int r = 0; r < rows; ++r) {
                D3 q = p - n * (depth[r] * low);
                if (r == rows - 1 && low == 1.0) {            // the lower edge follows the seam surface, as the inner skin does
                    const double e = 5e-4; D3 G{(field(q + D3{e, 0, 0}) - field(q - D3{e, 0, 0})) / (2 * e), (field(q + D3{0, e, 0}) - field(q - D3{0, e, 0})) / (2 * e), (field(q + D3{0, 0, e}) - field(q - D3{0, 0, e})) / (2 * e)};
                    G = G - n * dot(G, n); double g2 = dot(G, G), df = sign * kGap / 2 * std::max(kSlope, std::sqrt(g2)) - field(q);
                    if (g2 > 0.05 && std::fabs(df) < 0.02) q = q + G * (df / g2);
                }
                B.v.push_back(vert(q, r == 0 ? n + w * 0.35 : r == 1 ? n * 0.6 + w : w));
            }
        }
        for (auto& e : E) for (int r = 0; r + 1 < rows; ++r) {
            uint32_t a = first[e[0]] + uint32_t(r), b = first[e[1]] + uint32_t(r);
            B.tri(M.jamb, b, a, a + 1); B.tri(M.jamb, b, a + 1, b + 1);
        }
    }
};

// the strip behind the gap: the outer skin within a few millimetres of the seam, moved inwards
void strip(const Part& src, const std::vector<double>& f, const PanelMats& M, const Loops& lamp, Builder& B) {
    std::vector<int> map(src.verts.size(), -1);
    for (auto& sm : src.submeshes) {
        if (sm.material != M.paint && sm.material != M.paint2) continue;
        for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) {
            struct Q { D3 p, n; double f; }; std::array<Q, 8> q, o; int n = 0;
            double lo = 1e9, hi = -1e9;
            for (int k = 0; k < 3; ++k) { uint32_t v = src.indices[i + uint32_t(k)]; q[size_t(n++)] = {posOf(src.verts[v]), nrmOf(src.verts[v]), f[v]}; lo = std::min(lo, f[v]); hi = std::max(hi, f[v]); }
            if (lo > kStripHalf || hi < -kStripHalf) continue;
            for (double s : {1.0, -1.0}) {
                int m = 0;
                for (int k = 0; k < n; ++k) {
                    const Q &a = q[size_t(k)], &b = q[size_t((k + 1) % n)]; double ga = kStripHalf - s * a.f, gb = kStripHalf - s * b.f;
                    if (ga >= 0) o[size_t(m++)] = a;
                    if ((ga > 0 && gb < 0) || (ga < 0 && gb > 0)) { double t = ga / (ga - gb); o[size_t(m++)] = {a.p + (b.p - a.p) * t, a.n + (b.n - a.n) * t, a.f + (b.f - a.f) * t}; }
                }
                q = o; n = m;
            }
            const auto emit = [&](const std::array<Q, 8>& c, int m) {
                if (m < 3) return;
                uint32_t base = uint32_t(B.v.size());
                for (int k = 0; k < m; ++k) {
                    D3 u = unit(c[size_t(k)].n);
                    B.v.push_back(vert(c[size_t(k)].p - u * (0.0009 + (kStrip - 0.0009) * besideLamp(lamp, c[size_t(k)].p)), u));
                }
                for (int k = 1; k + 1 < m; ++k) B.tri(M.frame, base, base + uint32_t(k), base + uint32_t(k) + 1);
            };
            if (n < 3) continue;
            double nearest = 1e9, edge = 0;
            if (!lamp.empty()) for (int k = 0; k < n; ++k) {
                nearest = std::min(nearest, double(loopDist(lamp, q[size_t(k)].p, 0.06f)));
                D3 e = q[size_t((k + 1) % n)].p - q[size_t(k)].p; edge = std::max(edge, std::sqrt(dot(e, e)));
            }
            if (nearest > 0.006 + edge) { emit(q, n); continue; }
            // it ends just before a lamp's opening: cut in small pieces there, so that the end follows the outline
            const int N = std::max(1, std::min(8, int(std::ceil(edge / 0.005))));
            const auto mix = [](const Q& a, const Q& b, double t) { return Q{a.p + (b.p - a.p) * t, a.n + (b.n - a.n) * t, a.f + (b.f - a.f) * t}; };
            for (int t = 1; t + 1 < n; ++t) {
                const Q A = q[0], E = q[size_t(t)], F = q[size_t(t) + 1];
                const auto at = [&](int i, int j) { return i == 0 ? A : mix(mix(A, E, double(i) / N), mix(A, F, double(i) / N), double(j) / i); };
                for (int i = 0; i < N; ++i) for (int j = 0; j <= 2 * i; ++j) {
                    const int h = j / 2;
                    std::array<Q, 8> c{}, w{}; int m = 0;
                    if (j % 2 == 0) { c[0] = at(i, h); c[1] = at(i + 1, h); c[2] = at(i + 1, h + 1); }
                    else { c[0] = at(i, h); c[1] = at(i + 1, h + 1); c[2] = at(i, h + 1); }
                    double d[3]; for (int k = 0; k < 3; ++k) d[k] = loopDist(lamp, c[size_t(k)].p, 0.02f) - 0.0050;
                    for (int k = 0; k < 3; ++k) {
                        const double ga = d[k], gb = d[(k + 1) % 3];
                        if (ga >= 0) w[size_t(m++)] = c[size_t(k)];
                        if ((ga > 0 && gb < 0) || (ga < 0 && gb > 0)) w[size_t(m++)] = mix(c[size_t(k)], c[size_t((k + 1) % 3)], ga / (ga - gb));
                    }
                    emit(w, m);
                }
            }
        }
    }
}

// splits p into the panel (f > 0) and what stays; false when the seam does not touch the part
bool split(Part& p, const Field& field, const PanelMats& M, const Loops& lamp, Part& panel) {
    std::vector<double> f(p.verts.size()), w(f.size(), 1.0), along(f.size());      // w: change of the field along the skin
    bool pos = false;
    for (size_t i = 0; i < f.size(); ++i) {
        const D3 q = posOf(p.verts[i]); f[i] = field(q); pos |= f[i] > kGap;
        along[i] = f[i];
        if (std::fabs(f[i]) > 0.06) continue;
        // the seams are drawn in the side or front view; measured along the skin, the gap is equally wide everywhere
        const double e = 5e-4; const D3 n = unit(nrmOf(p.verts[i]));
        D3 G{(field(q + D3{e, 0, 0}) - field(q - D3{e, 0, 0})) / (2 * e), (field(q + D3{0, e, 0}) - field(q - D3{0, e, 0})) / (2 * e), (field(q + D3{0, 0, e}) - field(q - D3{0, 0, e})) / (2 * e)};
        G = G - n * dot(G, n); w[i] = std::max(kSlope, std::sqrt(dot(G, G))); along[i] /= w[i];
        // End the bumper/fender seam at the aperture. Cutting a full
        // 4.2 mm slot through its rim would delete the sheet vertices
        // already matched to the lamp pocket. Keep independent panels.
        if (!lamp.empty() && std::fabs(along[i]) < 0.025) {
            const double t = std::clamp((loopDist(lamp, q, 0.014f) - 0.0001) / 0.012, 0.0, 1.0);
            w[i] *= t*t*(3.0-2.0*t);
        }
    }
    if (!pos) return false;
    int nm = 0; for (auto& s : p.submeshes) nm = std::max(nm, s.material);
    std::vector<char> clip(size_t(nm) + 1, 0);
    for (int m : {M.paint, M.paint2, M.jamb, M.gap}) if (m >= 0 && m <= nm) clip[size_t(m)] = 1;
    Side a(p, f, w, 1, field, M, lamp), b(p, f, w, -1, field, M, lamp);
    a.run(clip); b.run(clip);
    strip(p, along, M, lamp, b.B);
    a.B.finish(panel);
    Part rest; rest.name = p.name; rest.kind = p.kind; b.B.finish(rest);
    p = std::move(rest);
    return true;
}
}  // namespace

float fenderInner(const PanelSeams& s, float z) {
    const float hx = s.hoodRear[0], hk = (hx - 0.08f - 0.30f) / 0.90f, old = std::max(0.25f, hx - 0.08f - hk * (z - s.hoodRear[2]));
    if (!s.wideFace) return old;
    const float t = std::max(0.f, std::min(1.f, (z - s.hoodRear[2]) / std::max(0.10f, s.hoodFront[2] - s.hoodRear[2])));
    return std::max(old, (hx - 0.08f) * (1 - t) + std::min(hx - 0.08f, s.hoodFront[0] - 0.045f) * t);
}

SeamPlan planSeams(const PanelSeams& s, const std::vector<std::vector<std::array<float, 3>>>& lamp, float yLow, bool band, float yFront, float yRear) {
    SeamPlan P; P.s = s; P.ok = s.ok; P.band = band; P.lamp = lamp;
    if (!s.ok) return P;
    // ---- front: from the arch to the lower rear corner of the lamp, through its opening, to the bonnet's corner
    P.y0 = s.rF + 0.40f * s.archF; P.z0 = s.zF + std::sqrt(std::max(0.f, s.archF * s.archF - (P.y0 - s.rF) * (P.y0 - s.rF)));
    float ylo = 1e9f, yhi = -1e9f;
    for (auto& L : lamp) for (auto& q : L) { ylo = std::min(ylo, q[1]); yhi = std::max(yhi, q[1]); }
    float zc = s.hoodFront[2], yc = s.hoodFront[1];
    if (yhi > ylo) {
        auto rear = [&](float y) {      // the opening's rear edge at this height
            float z = 1e9f;
            for (auto& L : lamp) for (size_t i = 0; i < L.size(); ++i) { auto &a = L[i], &b = L[(i + 1) % L.size()]; if ((a[1] > y) != (b[1] > y)) z = std::min(z, a[2] + (b[2] - a[2]) * (y - a[1]) / (b[1] - a[1])); }
            return z + 0.014f;
        };
        float h = yhi - ylo; P.y1 = ylo + 0.22f * h; P.y2 = ylo + 0.78f * h; P.z1 = rear(P.y1); P.z2 = rear(P.y2);
    } else { P.y1 = s.yChin + 0.60f * (s.yNose - s.yChin); P.y2 = s.yChin + 0.85f * (s.yNose - s.yChin); P.z1 = P.z2 = zc; }
    P.y0 = std::min(P.y0, P.y1 - 0.03f);
    if (yhi > ylo) {      // the two runs meet well inside the lamp's opening: a corner at its rim would show as a jag
        auto inside = [&](float z, float y) { bool in = false; for (auto& L : lamp) for (size_t i = 0; i < L.size(); ++i) { auto &a = L[i], &b = L[(i + 1) % L.size()]; if ((a[1] > y) != (b[1] > y) && z < a[2] + (b[2] - a[2]) * (y - a[1]) / (b[1] - a[1])) in = !in; } return in; };
        const float dz = P.z1 - P.z0, dy = P.y1 - P.y0, l = std::hypot(dz, dy) + 1e-6f;
        float go = 0;
        for (float t = 0.004f; t <= 0.060f; t += 0.004f) { const float z = P.z1 + dz / l * t, y = P.y1 + dy / l * t; if (y > P.y2 - 0.012f || !inside(z + 0.008f, y)) break; go = t; }
        P.inZ = dz / l * go; P.inY = dy / l * go; P.xLamp = 1e9f;
        for (auto& L : lamp) for (auto& q : L) P.xLamp = std::min(P.xLamp, std::fabs(q[0]));      // between the lamps it stays: the nose may lean back there
    }
    P.y3 = std::max(yc, P.y2 + 0.02f); P.z3 = std::max(P.z2 - (P.y3 - P.y2) * 1.6f, std::min(P.z2 + (P.y3 - P.y2) * 1.6f, zc));
    // on a flat nose the plane of that line would meet the sheet at a glancing angle under the lamp and gape like a crack
    if (!lamp.empty()) {
        const std::vector<std::array<float, 3>>* outer = nullptr; float x0 = 0, x1 = 0, far = 0;
        for (auto& L : lamp) { float a = 1e9f, b = 0; for (auto& q : L) { a = std::min(a, std::fabs(q[0])); b = std::max(b, std::fabs(q[0])); } if (b > far) { far = b; outer = &L; x0 = a; x1 = b; } }
        float zIn = 0, zOut = 0; int nIn = 0, nOut = 0;
        if (outer) for (auto& q : *outer) { const float t = (std::fabs(q[0]) - x0) / std::max(0.01f, x1 - x0); if (t < 0.25f) { zIn += q[2]; ++nIn; } if (t > 0.75f) { zOut += q[2]; ++nOut; } }
        if (nIn && nOut && std::fabs(zIn / nIn - zOut / nOut) < 0.60f * (x1 - x0)) {
            std::vector<float> xs;      // where the opening really is at the height the two runs meet: a lamp may be L-shaped
            for (size_t i = 0; i < outer->size(); ++i) { auto &a = (*outer)[i], &b = (*outer)[(i + 1) % outer->size()]; if ((a[1] > P.y1) != (b[1] > P.y1)) xs.push_back(std::fabs(a[0] + (b[0] - a[0]) * (P.y1 - a[1]) / (b[1] - a[1]))); }
            std::sort(xs.begin(), xs.end());
            if (xs.size() >= 2 && xs[xs.size() - 1] - xs[xs.size() - 2] > 0.040f) P.xFlat = 0.5f * (xs[xs.size() - 1] + xs[xs.size() - 2]);
        }
    }
    P.yBand = std::min(yLow - 0.030f, s.yChin + 0.62f * (s.yNose - s.yChin));
    if (yFront <= 0 && P.yBand < s.yChin + 0.15f) P.band = false;      // no room below the grille for a bar of its own
    // ---- rear: from the arch up to just below the lamps and the boot opening, then straight across the tail
    if (yFront > 0) {      // a drawn seam may run into the lamp's opening: cover, lamp and fender then meet at the lamp, as on a car of today
        P.band = true; P.yBand = std::max(s.yChin + 0.06f, yFront);
        if (yhi > ylo && P.yBand > ylo - 0.012f) P.yBand = std::min(yhi - 0.30f * (yhi - ylo), std::max(P.yBand, ylo + 0.16f * (yhi - ylo)));
    }
    P.ry1 = yRear > 0 ? std::min(yRear, s.yTail - 0.010f) : std::min(s.yTail - 0.022f, s.yTrunk - 0.030f);
    // Continue the shut line along the quarter panel rather than cutting
    // diagonally through the bumper shelf on a tall van or pickup.
    P.ry0 = std::min(s.rR + 0.80f*s.archR, std::max(P.ry1-0.045f, s.rR+0.40f*s.archR));
    P.ry0 = std::min(P.ry0,P.ry1);
    P.rz0 = s.zR - std::sqrt(std::max(0.f, s.archR * s.archR - (P.ry0 - s.rR) * (P.ry0 - s.rR)));
    P.rz1 = std::min(s.zTailCorner, P.rz0 - 0.06f);
    return P;
}

void splitPanels(Part& body, Part* bed, const SeamPlan& P, const PanelMats& M, Part out[PN_COUNT]) {
    for (int i = 0; i < PN_COUNT; ++i) { out[i] = Part(); out[i].name = kPanelNames[i]; out[i].kind = PK_STATIC; }
    if (!P.ok || M.paint < 0 || M.jamb < 0 || M.frame < 0) return;
    const PanelSeams& s = P.s;
    const Loops rim(P.lamp);
    struct Corner { double z, y; };
    auto corner = [&P](D3 p) { const double t = std::max(0.0, std::min(1.0, (std::fabs(p.x) - P.xLamp + 0.05) / 0.05)), k = t * t * (3 - 2 * t); return Corner{P.z1 + k * P.inZ, P.y1 + k * P.inY}; };
    // ahead of the line lamp - bonnet
    auto ahead = [&P, corner](D3 p) {
        const Corner c = corner(p);
        // two straight runs that meet in a round at y2
        const double ka = (P.z2 - c.z) / std::max(0.01, P.y2 - c.y), kb = (P.z3 - P.z2) / std::max(0.01f, P.y3 - P.y2), w = std::min(0.035, 0.6 * double(P.y3 - P.y2));
        const double t = std::max(c.y - 0.02, std::min(p.y, double(P.y3) + 0.02)) - P.y2, r = std::sqrt(t * t + w * w);
        const double k = ka + (kb - ka) * 0.5 * (1 + t / r), z = P.z2 + ka * t + (kb - ka) * 0.5 * (t + r);
        return (p.z - z) / std::sqrt(1 + k * k);
    };
    Field front;
    if (P.band) front = [&P, &s](D3 p) { return std::min(double(P.yBand) - p.y, p.z - double(s.zF)); };
    else front = [&P, &s, ahead, corner](D3 p) { const Corner c = corner(p); return std::min(std::max(right(P.z0, P.y0, c.z, c.y, p.z, p.y), ahead(p)), p.z - double(s.zF)); };
    split(body, front, M, rim, out[PN_BUMPER_F]);
    Field rear = [&P, &s](D3 p) {
        const double u = std::clamp((P.rz0-p.z)/std::max(0.001f,P.rz0-P.rz1),0.0,1.0);
        double low = P.ry0 + (P.ry1-P.ry0)*u*u*(3-2*u) - p.y;
        return std::min(low, double(s.zR) - p.z);
    };
    split(bed ? *bed : body, rear, M, rim, out[PN_BUMPER_R]);
    // the fender: door gap - bumper seam, up to the bonnet; behind the bonnet's corner the pillar's foot stays on the shell
    double hx = s.hoodRear[0], hz = s.hoodRear[2], zd = s.zDoor, xs = std::max(double(s.xShoulder), hx + 0.04);
    bool foot = hz > zd + 0.012;
    Field fender = [=, &P, &s](D3 p) {
        double x = std::fabs(p.x), f = std::min(p.z - zd, -front(p) + (P.xFlat > 0 && P.band ? 3 * kGap : 0.0));      // the bumper is off already: its edge is not trimmed twice
        if (foot) f = std::min(f, -right(hx, hz + 0.004, xs, zd, x, p.z));
        if (P.band) {
            double a = -ahead(p);
            if (P.xFlat > 0) {      // the two meet inside the lamp's opening; both are held level away from the line, or the turn would open a crack in the wing
                const double t = std::max(0.0, std::min(1.0, (P.y1 + 0.005 - p.y) / 0.010)), far = 0.015;
                a = std::clamp(a, -far, far); a += (std::clamp(x - double(P.xFlat), -far, far) - a) * t;
            }
            f = std::min(f, a);
        }
        return std::min(f, x - double(fenderInner(s, float(p.z))));      // a line under the bonnet: the cowl behind it is not fender
    };
    Part both;
    if (!split(body, fender, M, rim, both)) return;
    for (int side = 0; side < 2; ++side) {
        Part& o = out[side ? PN_FENDER_R : PN_FENDER_L]; Builder B; std::vector<int> map(both.verts.size(), -1);
        for (auto& sm : both.submeshes) for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) {
            if ((both.verts[both.indices[i]].pos[0] > 0) != (side == 0)) continue;
            uint32_t t[3]; for (int k = 0; k < 3; ++k) { uint32_t v = both.indices[i + uint32_t(k)]; if (map[v] < 0) { map[v] = int(B.v.size()); B.v.push_back(both.verts[v]); } t[k] = uint32_t(map[v]); }
            B.tri(sm.material, t[0], t[1], t[2]);
        }
        B.finish(o);
    }
}

void repaint(Part& p, const std::function<double(double, double, double)>& fn, const PanelMats& M, int material) {
    std::vector<double> f(p.verts.size());
    bool any = false;
    for (size_t i = 0; i < f.size(); ++i) { f[i] = fn(p.verts[i].pos[0], p.verts[i].pos[1], p.verts[i].pos[2]); if (std::fabs(f[i]) < 6e-5) f[i] = 0; any |= f[i] > 0; }
    if (!any) return;
    Builder B; B.v = p.verts;
    std::unordered_map<uint64_t, uint32_t> cut;
    auto mid = [&](uint32_t a, uint32_t b) {
        if (a > b) std::swap(a, b);
        uint64_t k = (uint64_t(a) << 32) | b; auto it = cut.find(k); if (it != cut.end()) return it->second;
        double t = f[a] / (f[a] - f[b]); D3 q = posOf(p.verts[a]), r = posOf(p.verts[b]), na = nrmOf(p.verts[a]), nb = nrmOf(p.verts[b]);
        uint32_t id = uint32_t(B.v.size()); B.v.push_back(vert(q + (r - q) * t, na + (nb - na) * t)); cut.emplace(k, id); return id;
    };
    for (auto& sm : p.submeshes) {
        bool paint = sm.material == M.paint || sm.material == M.paint2;
        for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) {
            uint32_t t[3] = {p.indices[i], p.indices[i + 1], p.indices[i + 2]};
            bool pos = false, neg = false; for (uint32_t k : t) { pos |= f[k] > 0; neg |= f[k] < 0; }
            // every layer is split alike, so the edges of skin and hem keep meeting point to point
            for (int side = 1; side >= -1; side -= 2) {
                if (side > 0 ? !pos : !neg && pos) continue;
                uint32_t q[5]; int n = 0;
                for (int k = 0; k < 3; ++k) { uint32_t a = t[k], b = t[(k + 1) % 3]; if (side * f[a] >= 0) q[n++] = a; if ((f[a] > 0 && f[b] < 0) || (f[a] < 0 && f[b] > 0)) q[n++] = mid(a, b); }
                for (int k = 1; k + 1 < n; ++k) B.tri(paint && side > 0 ? material : sm.material, q[0], q[k], q[k + 1]);
            }
        }
    }
    B.finish(p);
}

Part crashStructure(const EndGuide& F, const EndGuide& R, const PanelSeams& s, int alu, int black, int lod, double rearTyreInside) {
    Builder B;
    auto face = [&](int m, D3 a, D3 b, D3 c, D3 d, D3 out) {       // flat quad, wound to look along `out`
        D3 n = unit(cross(b - a, c - a)); if (dot(n, out) < 0) { std::swap(b, d); n = n * -1; }
        uint32_t i = uint32_t(B.v.size()); for (D3 q : {a, b, c, d}) B.v.push_back(vert(q, n)); B.tri(m, i, i + 1, i + 2); B.tri(m, i, i + 2, i + 3);
    };
    auto box = [&](int m, D3 lo, D3 hi) {
        auto P = [&](int x, int y, int z) { return D3{x ? hi.x : lo.x, y ? hi.y : lo.y, z ? hi.z : lo.z}; };
        for (int k = 0; k < 2; ++k) {
            double o = k ? 1 : -1;
            face(m, P(k, 0, 0), P(k, 1, 0), P(k, 1, 1), P(k, 0, 1), {o, 0, 0}); face(m, P(0, k, 0), P(1, k, 0), P(1, k, 1), P(0, k, 1), {0, o, 0}); face(m, P(0, 0, k), P(1, 0, k), P(1, 1, k), P(0, 1, k), {0, 0, o});
        }
    };
    // a hollow-looking beam that follows the skin at a distance; sec: (in, up) corners
    auto beam = [&](const EndGuide& g, double sgn, float phi0, double y, double inset, const std::vector<std::array<double, 2>>& sec, int m) {
        const int half = lod >= 2 ? 6 : 14, n = 2 * half; size_t k = sec.size();
        std::vector<std::vector<D3>> ring; std::vector<D3> mid;
        float a[3], b[3], q[3];
        for (int i = 0; i <= n; ++i) {
            double t = double(i) / half - 1; float phi = float(phi0 + (1 - phi0) * (1 - std::fabs(t)));
            g.at(phi, 0, a, q); g.at(phi, 1, b, q); g.at(phi, float((y - a[1]) / std::max(0.05f, b[1] - a[1])), a, q);
            double l = std::hypot(q[0], q[2]) + 1e-9, nx = q[0] / l, nz = q[2] / l, sx = t > 0 ? -1 : 1;
            if (i == half) { nx = 0; nz = 1; }
            ring.emplace_back(); D3 c{0, 0, 0};
            for (auto& v : sec) { D3 p{sx * (a[0] - nx * (inset + v[0])), y + v[1], sgn * (a[2] - nz * (inset + v[0]))}; ring.back().push_back(p); c = c + p * (1.0 / double(k)); }
            mid.push_back(c);
        }
        for (int i = 0; i < n; ++i) for (size_t j = 0; j < k; ++j) {
            size_t e = (j + 1) % k; D3 c = (ring[size_t(i)][j] + ring[size_t(i)][e] + ring[size_t(i) + 1][j] + ring[size_t(i) + 1][e]) * 0.25;
            face(m, ring[size_t(i)][j], ring[size_t(i)][e], ring[size_t(i) + 1][e], ring[size_t(i) + 1][j], c - (mid[size_t(i)] + mid[size_t(i) + 1]) * 0.5);
        }
        for (int e = 0; e < 2; ++e) for (size_t j = 1; j + 1 < k; ++j) { auto& r = ring[e ? size_t(n) : 0]; face(m, r[0], r[j], r[j + 1], r[0], mid[e ? size_t(n) : 0] - mid[e ? size_t(n) - 1 : 1]); }
    };
    // the beam's outside carries a bead, so the light breaks on it
    const std::vector<std::array<double, 2>> sec = {{0, -0.055}, {0.012, -0.030}, {0.012, -0.012}, {0, 0.006}, {0, 0.030}, {0.012, 0.045}, {0.045, 0.055}, {0.045, -0.055}};
    float a[3], n[3];
    for (int end = 0; end < 2; ++end) {
        const EndGuide& g = end ? R : F; double sgn = end ? -1 : 1, yb = g.P[size_t(g.np - 1)][1], yt = g.P.back()[1];
        double y = end ? yb + 0.42 * (std::min(double(s.yTail), yt) - yb) + 0.05 : yb + 0.40 * (yt - yb);
        beam(g, sgn, end ? 0.34f : 0.40f, y, end ? 0.125 : 0.125, sec, alu);
        g.at(0.62f, float((y - yb) / (yt - yb)), a, n);
        double z0 = a[2] - 0.17, x = std::min(0.46, double(a[0]));
        // On short tails the 62 mm rail flange can land alongside a wide tyre.
        if (end) x = std::min(x, std::max(0.16, rearTyreInside - 0.075));
        for (float phi = 1; phi >= 0; phi -= 0.02f) for (double dy : {-0.065, 0.0, 0.065}) {      // behind the skin at its corners too: noses fall away downwards and outwards
            float c[3], d[3]; g.at(phi, float(std::max(0.0, std::min(1.0, (y + dy - yb) / (yt - yb)))), c, d);
            if (c[0] > x - 0.08 && c[0] < x + 0.08) z0 = std::min(z0, double(c[2]) - 0.060);
        }
        double zAxle = (end ? -s.zR : s.zF) + (end ? s.archR : s.archF) * 0.4;
        for (double sx : {-1.0, 1.0}) {         // crash box, then the rail behind it
            double z1 = z0 - 0.13;
            box(alu, {sx * x - 0.045, y - 0.045, sgn > 0 ? z1 : -z0}, {sx * x + 0.045, y + 0.045, sgn > 0 ? z0 : -z1});
            for (int r = 0; r < 3; ++r) { double zz = z0 - 0.02 - 0.035 * r; box(alu, {sx * x - 0.050, y - 0.050, sgn > 0 ? zz - 0.010 : -zz}, {sx * x + 0.050, y + 0.050, sgn > 0 ? zz : -(zz - 0.010)}); }
            box(black, {sx * x - (sx > 0 ? 0.150 : 0.062), y - 0.062, sgn > 0 ? z1 - 0.010 : -z1}, {sx * x + (sx > 0 ? 0.062 : 0.150), y + 0.062, sgn > 0 ? z1 : -(z1 - 0.010)});
            if (zAxle < z1 - 0.02) box(black, {sx * (x - 0.10) - 0.038, y - 0.050, sgn > 0 ? zAxle : -(z1 - 0.010)}, {sx * (x - 0.10) + 0.038, y + 0.050, sgn > 0 ? z1 - 0.010 : -zAxle});
        }
        if (end) continue;
        // ---- radiator pack behind the beam, held by a frame
        g.at(1, 0.5f, a, n);
        double zr = a[2] - 0.224, y0 = yb + 0.05, y1 = std::min(double(s.hoodFront[1]), yt) - 0.10, xr = std::min(0.335, std::max(0.24, 0.42 * double(F.P[size_t(F.np / 2)][0])));      // clear of a large lamp pushed all the way in
        for (float phi = 1; phi >= 0; phi -= 0.02f) for (double yy : {y0 - 0.01, y0 + 0.03, y1 + 0.01}) {
            float c[3], d[3]; g.at(phi, float(std::max(0.0, std::min(1.0, (yy - yb) / (yt - yb)))), c, d);
            if (c[0] < xr + 0.025) zr = std::min(zr, double(c[2]) - 0.060);
        }
        if (y1 - y0 > 0.15) {
            box(black, {-xr, y0, zr - 0.045}, {xr, y1, zr});
            int fins = lod >= 2 ? 0 : lod == 1 ? 12 : 26;
            for (int i = 0; i < fins; ++i) { double yy = y0 + 0.02 + (y1 - y0 - 0.04) * (i + 0.5) / fins; box(alu, {-xr + 0.045, yy - 0.0022, zr - 0.002}, {xr - 0.045, yy + 0.0022, zr + 0.004}); }
            for (double sx : {-1.0, 1.0}) box(alu, {sx * (xr - 0.022) - 0.020, y0 + 0.004, zr - 0.050}, {sx * (xr - 0.022) + 0.020, y1 - 0.004, zr + 0.010});
        }
        beam(g, 1, 0.80f, y1 + 0.02, 0.150, {{0, -0.016}, {0, 0.012}, {0.050, 0.016}, {0.050, -0.016}}, black);
    }
    Part p; p.name = "Crash_Structure"; p.kind = PK_STATIC; B.finish(p);
    return p;
}

}  // namespace vg
