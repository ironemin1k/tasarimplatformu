// vk_openings.h - real openings in the nose and tail (grilles, air intakes, exhausts): internal to the core
//
// An opening is a convex outline with rounded corners, a pocket behind it, a frame and a pattern inside. All rings of
// one outline (cut line, pocket, frame) are true offsets with the same number of points, so they never cross. The
// openings are built flat at final size and laid on the skin; the sheet is cut along them (vk_lampfit cutSheet).
#pragma once
#include "vk_lampfit.h"
#include <algorithm>
#include <cmath>

namespace vg::op {

enum GMat {
    G_FRAME, G_PATTERN, G_BLACK, G_LINER, G_PAINT, G_LIGHT, G_GRILLE_COUNT,          // a grille uses the first six
    G_TRIM = G_GRILLE_COUNT, G_CHROME, G_STEEL, G_SOOT, G_RED, G_PLATE, G_LENS, G_FOG, G_COUNT   // bumpers use them all
};
enum Pattern { PT_HORIZ, PT_VERT, PT_HEX, PT_DIAMOND, PT_DOTS, PT_VBARS, PT_CROSS, PT_WINGS, PT_NONE, PT_FINS, PT_PIPE, PT_FOG, PT_REFLECTOR, PT_BLADES, PT_GRID };
enum FrameLook { FR_BRIGHT, FR_GLOSS, FR_SATIN, FR_LIGHT, FR_PAINT };

const float GAP = 0.0032f;       // between the sheet and the frame


struct V2 { double x, y; };
// one outline at final size; at(d) gives the ring d metres inside (negative: outside), always the same point count
struct Ring {
    std::vector<V2> c, e;        // corners; unit edge directions (corner i -> i+1)
    std::vector<double> r;       // corner radii
    std::vector<int> ns;         // straight subdivisions per edge
    int arc;
    void init(const Opening& o, float segLen, int arcN) {
        for (auto& p : o.c) c.push_back({double(p[0]), double(p[1])});
        size_t n = c.size(); arc = arcN;
        for (size_t i = 0; i < n; ++i) { V2 d{c[(i + 1) % n].x - c[i].x, c[(i + 1) % n].y - c[i].y}; double l = std::hypot(d.x, d.y); e.push_back({d.x / l, d.y / l}); }
        std::vector<double> t(n), len(n);
        for (size_t i = 0; i < n; ++i) { len[i] = std::hypot(c[(i + 1) % n].x - c[i].x, c[(i + 1) % n].y - c[i].y); t[i] = double(o.r) * tanHalf(i); }
        if (n > 8) for (size_t i = 0; i < n; ++i) t[i] = std::min(t[i], 0.48 * std::min(len[i], len[(i + n - 1) % n]));   // smooth outline
        for (int it = 0; it < 8; ++it)
            for (size_t i = 0; i < n; ++i) { size_t j = (i + 1) % n; double s = t[i] + t[j], m = 0.96 * len[i]; if (s > m) { t[i] *= m / s; t[j] *= m / s; } }
        for (size_t i = 0; i < n; ++i) r.push_back(t[i] / tanHalf(i));
        for (size_t i = 0; i < n; ++i) ns.push_back(std::max(1, int(std::ceil((len[i] - t[i] - t[(i + 1) % n]) / segLen))));
    }
    double tanHalf(size_t i) const {
        const V2 &a = e[(i + e.size() - 1) % e.size()], &b = e[i];
        double turn = std::atan2(a.x * b.y - a.y * b.x, a.x * b.x + a.y * b.y);
        return std::max(1e-3, std::tan(0.5 * turn));
    }
    // points and outward directions
    void at(double d, std::vector<P2>& p, std::vector<P2>* out = nullptr) const {
        size_t n = c.size(); p.clear(); if (out) out->clear();
        std::vector<V2> q(n);
        for (size_t i = 0; i < n; ++i) {     // corner moved along both inward edge normals
            const V2 &a = e[(i + n - 1) % n], &b = e[i];
            double th = tanHalf(i);
            q[i] = {c[i].x - a.y * d - a.x * d * th, c[i].y + a.x * d - a.y * d * th};
            (void)b;
        }
        std::vector<V2> A(n), B(n);
        for (size_t i = 0; i < n; ++i) {
            const V2 &a = e[(i + n - 1) % n], &b = e[i];
            double ri = std::max(0.0012, r[i] - d), t = ri * tanHalf(i);
            A[i] = {q[i].x - a.x * t, q[i].y - a.y * t}; B[i] = {q[i].x + b.x * t, q[i].y + b.y * t};
            V2 ce{A[i].x - a.y * ri, A[i].y + a.x * ri};
            double a0 = std::atan2(A[i].y - ce.y, A[i].x - ce.x), turn = 2 * std::atan(tanHalf(i));
            for (int k = 0; k <= arc; ++k) {
                double g = a0 + turn * k / arc;
                p.push_back({float(ce.x + ri * std::cos(g)), float(ce.y + ri * std::sin(g))});
                if (out) out->push_back({float(std::cos(g)), float(std::sin(g))});
            }
            // straight run to the next corner: filled in below once A[i+1] is known
            size_t j = (i + 1) % n;
            const V2 &a2 = e[i];
            double r2 = std::max(0.0012, r[j] - d), t2 = r2 * tanHalf(j);
            V2 q2{c[j].x - a2.y * d - a2.x * d * tanHalf(j), c[j].y + a2.x * d - a2.y * d * tanHalf(j)};
            V2 A2{q2.x - a2.x * t2, q2.y - a2.y * t2};
            for (int k = 1; k < ns[i]; ++k) {
                double g = double(k) / ns[i];
                p.push_back({float(B[i].x + (A2.x - B[i].x) * g), float(B[i].y + (A2.y - B[i].y) * g)});
                if (out) out->push_back({float(a2.y), float(-a2.x)});
            }
        }
    }
};

struct Mesher {
    Part p; std::vector<std::vector<uint32_t>> by{std::vector<std::vector<uint32_t>>(G_COUNT)};
    uint32_t v(float x, float y, float depth, float nx, float ny, float nz) {
        Vertex a{}; a.pos[0] = x; a.pos[1] = y; a.pos[2] = -depth;
        float l = std::sqrt(nx * nx + ny * ny + nz * nz) + 1e-20f; a.nrm[0] = nx / l; a.nrm[1] = ny / l; a.nrm[2] = nz / l;
        p.verts.push_back(a); return uint32_t(p.verts.size() - 1);
    }
    void tri(int mat, uint32_t a, uint32_t b, uint32_t c) {      // wound to agree with the normals
        const Vertex &A = p.verts[a], &B = p.verts[b], &C = p.verts[c];
        float u[3], w[3], n[3] = {0, 0, 0};
        for (int k = 0; k < 3; ++k) { u[k] = B.pos[k] - A.pos[k]; w[k] = C.pos[k] - A.pos[k]; n[k] = A.nrm[k] + B.nrm[k] + C.nrm[k]; }
        float g[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]};
        if (g[0] * g[0] + g[1] * g[1] + g[2] * g[2] < 1e-22f) return;
        if (g[0] * n[0] + g[1] * n[1] + g[2] * n[2] < 0) std::swap(b, c);
        auto& o = by[mat]; o.push_back(a); o.push_back(b); o.push_back(c);
    }
    Part finish(const char* name) {
        p.name = name; p.kind = PK_STATIC;
        for (int m = 0; m < G_COUNT; ++m) if (!by[m].empty()) {
            p.submeshes.push_back({m, uint32_t(p.indices.size()), uint32_t(by[m].size())});
            p.indices.insert(p.indices.end(), by[m].begin(), by[m].end());
        }
        return std::move(p);
    }
};

struct Prof { double d, z; int mat; };   // offset inside the outline, depth; mat = material of the strip to the next point

void sweepRing(Mesher& M, const Ring& R, const std::vector<Prof>& pr, float side);
void slat(Mesher& M, int mat, const std::vector<P2>& path, float t, float z0, float z1);     // t thick, front at depth z0, back at z1
bool clipLine(const std::vector<P2>& L, float px, float py, float dx, float dy, float& t0, float& t1);

// outlines, corners counter-clockwise, -1..1
inline std::vector<P2> trap(float wt, float wb) { return {{-wb, -1}, {wb, -1}, {wt, 1}, {-wt, 1}}; }
inline std::vector<P2> box(float x0, float x1, float y0, float y1) { return {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}; }
inline std::vector<P2> hexa(float top, float bot, float mid) { return {{-bot, -1}, {bot, -1}, {1, mid}, {top, 1}, {-top, 1}, {-1, mid}}; }

// slightly squared ellipse, drawn around the curve; the corner arcs meet each other, so no straight piece is left
inline std::vector<P2> oval(int n) {
    std::vector<P2> c;
    for (int i = 0; i < n; ++i) {
        double g = 6.283185307 * (i + 0.5) / n, x = std::cos(g), y = std::sin(g), e = 2.0 / 2.3;
        c.push_back({float(std::copysign(std::pow(std::fabs(x), e), x)), float(std::copysign(std::pow(std::fabs(y), e), y))});
    }
    return c;
}

// cut lines of a set of openings from their outlines
void openingCuts(GrilleMount& m);
// pocket, frame and pattern of every opening, laid on the skin; names[0..2]: part names
void openingParts(const GrilleMount& m, int matBase, const char* const names[3], std::vector<Part>& out);

}  // namespace vg::op
