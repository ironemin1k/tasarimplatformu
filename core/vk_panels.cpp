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
struct Side {
    const Part& src; const std::vector<double>& f; double sign; const Field& field; const PanelMats& M;
    Builder B;
    std::vector<int> map;
    std::unordered_map<uint64_t, uint32_t> cut;
    std::vector<double> g;
    Side(const Part& s, const std::vector<double>& f_, double sg, const Field& fl, const PanelMats& m) : src(s), f(f_), sign(sg), field(fl), M(m), map(s.verts.size(), -1), g(s.verts.size()) {
        for (size_t i = 0; i < g.size(); ++i) { g[i] = sign * f[i] - kGap / 2; if (std::fabs(g[i]) < 8e-5) g[i] = 0; }   // a point next to the line lies on it: no slivers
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
            for (int r = 0; r < rows; ++r) {
                D3 q = p - n * depth[r];
                if (r == rows - 1) {            // the lower edge follows the seam surface, as the inner skin does
                    const double e = 5e-4; D3 G{(field(q + D3{e, 0, 0}) - field(q - D3{e, 0, 0})) / (2 * e), (field(q + D3{0, e, 0}) - field(q - D3{0, e, 0})) / (2 * e), (field(q + D3{0, 0, e}) - field(q - D3{0, 0, e})) / (2 * e)};
                    G = G - n * dot(G, n); double g2 = dot(G, G), df = sign * kGap / 2 - field(q);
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
void strip(const Part& src, const std::vector<double>& f, const PanelMats& M, Builder& B) {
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
            if (n < 3) continue;
            uint32_t base = uint32_t(B.v.size());
            for (int k = 0; k < n; ++k) { D3 u = unit(q[size_t(k)].n); B.v.push_back(vert(q[size_t(k)].p - u * kStrip, u)); }
            for (int k = 1; k + 1 < n; ++k) B.tri(M.frame, base, base + uint32_t(k), base + uint32_t(k) + 1);
        }
    }
}

// splits p into the panel (f > 0) and what stays; false when the seam does not touch the part
bool split(Part& p, const Field& field, const PanelMats& M, Part& panel) {
    std::vector<double> f(p.verts.size());
    bool pos = false;
    for (size_t i = 0; i < f.size(); ++i) { f[i] = field(posOf(p.verts[i])); pos |= f[i] > kGap; }
    if (!pos) return false;
    int nm = 0; for (auto& s : p.submeshes) nm = std::max(nm, s.material);
    std::vector<char> clip(size_t(nm) + 1, 0);
    for (int m : {M.paint, M.paint2, M.jamb, M.gap}) if (m >= 0 && m <= nm) clip[size_t(m)] = 1;
    Side a(p, f, 1, field, M), b(p, f, -1, field, M);
    a.run(clip); b.run(clip);
    strip(p, f, M, b.B);
    a.B.finish(panel);
    Part rest; rest.name = p.name; rest.kind = p.kind; b.B.finish(rest);
    p = std::move(rest);
    return true;
}
}  // namespace

SeamPlan planSeams(const PanelSeams& s, const std::vector<std::vector<std::array<float, 3>>>& lamp, float yLow, bool band) {
    SeamPlan P; P.s = s; P.ok = s.ok; P.band = band;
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
    P.y3 = std::max(yc, P.y2 + 0.02f); P.z3 = std::max(P.z2 - (P.y3 - P.y2) * 1.6f, std::min(P.z2 + (P.y3 - P.y2) * 1.6f, zc));
    P.yBand = std::min(yLow - 0.030f, s.yChin + 0.62f * (s.yNose - s.yChin));
    if (P.yBand < s.yChin + 0.15f) P.band = false;      // no room below the grille for a bar of its own
    // ---- rear: from the arch up to just below the lamps and the boot opening, then straight across the tail
    P.ry1 = std::min(s.yTail - 0.022f, s.yTrunk - 0.030f);
    P.ry0 = std::min(s.rR + 0.40f * s.archR, P.ry1);
    P.rz0 = s.zR - std::sqrt(std::max(0.f, s.archR * s.archR - (P.ry0 - s.rR) * (P.ry0 - s.rR)));
    P.rz1 = std::min(s.zTailCorner, P.rz0 - 0.06f);
    return P;
}

void splitPanels(Part& body, Part* bed, const SeamPlan& P, const PanelMats& M, Part out[PN_COUNT]) {
    for (int i = 0; i < PN_COUNT; ++i) { out[i] = Part(); out[i].name = kPanelNames[i]; out[i].kind = PK_STATIC; }
    if (!P.ok || M.paint < 0 || M.jamb < 0 || M.frame < 0) return;
    const PanelSeams& s = P.s;
    // ahead of the line lamp - bonnet
    auto ahead = [&P](D3 p) {
        double z, k;
        if (p.y < P.y2) { k = (P.z2 - P.z1) / std::max(0.01f, P.y2 - P.y1); z = P.z1 + k * (std::max(p.y, double(P.y1) - 0.02) - P.y1); }
        else { k = (P.z3 - P.z2) / std::max(0.01f, P.y3 - P.y2); z = P.z2 + k * (std::min(p.y, double(P.y3) + 0.02) - P.y2); }
        return (p.z - z) / std::sqrt(1 + k * k);
    };
    Field front;
    if (P.band) front = [&P, &s](D3 p) { return std::min(double(P.yBand) - p.y, p.z - double(s.zF)); };
    else front = [&P, &s, ahead](D3 p) { return std::min(std::max(right(P.z0, P.y0, P.z1, P.y1, p.z, p.y), ahead(p)), p.z - double(s.zF)); };
    split(body, front, M, out[PN_BUMPER_F]);
    Field rear = [&P, &s](D3 p) {
        double low = smin(right(-P.rz0, P.ry0, -P.rz1, P.ry1, -p.z, p.y), double(P.ry1) - p.y, 0.05);
        return std::min(low, double(s.zR) - p.z);
    };
    split(bed ? *bed : body, rear, M, out[PN_BUMPER_R]);
    // the fender: door gap - bumper seam, up to the bonnet; behind the bonnet's corner the pillar's foot stays on the shell
    double hx = s.hoodRear[0], hz = s.hoodRear[2], zd = s.zDoor, xs = std::max(double(s.xShoulder), hx + 0.04);
    bool foot = hz > zd + 0.012;
    const double hk = (hx - 0.08 - 0.30) / 0.90;      // a line under the bonnet: the cowl behind it is not fender
    Field fender = [=, &P](D3 p) {
        double x = std::fabs(p.x), f = std::min(p.z - zd, -front(p));
        if (foot) f = std::min(f, -right(hx, hz + 0.004, xs, zd, x, p.z));
        if (P.band) f = std::min(f, -ahead(p));
        return std::min(f, x - std::max(0.25, hx - 0.08 - hk * (p.z - hz)));
    };
    Part both;
    if (!split(body, fender, M, both)) return;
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

}  // namespace vg
