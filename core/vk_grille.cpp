// vk_grille.cpp - grilles: a real opening in the nose with a pocket, a frame and a pattern inside
//
// Every design is a set of convex outlines (polygons with rounded corners) and a pattern. All rings of one
// outline (cut line, pocket, frame) are true offsets with the same number of points, so they never cross;
// patterns are clipped to the inside of the frame. Built at final size, then laid on the skin like the lamps.
#include "vk_openings.h"
#include "vk_drawing.h"
#include <algorithm>
#include <map>
#include <cmath>
#include <cstring>
#include <functional>

#include <string>
namespace vg {
using namespace op;
namespace {

using Outline = GrilleOutline; using Design = GrilleDesign;

const std::vector<Design>& designs() {
    static const std::vector<Design> D = {
        {"Yatay Prestij Çıtalar", 0.86f, 0.62f, 0.80f, {{trap(1.0f, 0.90f), 0.22f}}, PT_HORIZ, FR_BRIGHT, 0.013f, 0.026f, 0.0075f, true, 0.055f},
        {"Spor Petek", 0.92f, 0.70f, 0.70f, {{hexa(0.88f, 0.70f, 0.30f), 0.12f}}, PT_HEX, FR_GLOSS, 0.011f, 0.030f, 0.0045f, false, 0.060f},
        {"Dikey Şelale", 0.86f, 0.62f, 0.80f, {{trap(1.0f, 0.93f), 0.14f}}, PT_VERT, FR_BRIGHT, 0.017f, 0.034f, 0.0085f, true, 0.060f},
        {"Gömülü Muscle", 1.00f, 0.50f, 0.78f, {{trap(1.0f, 0.95f), 0.16f}}, PT_CROSS, FR_GLOSS, 0.009f, 0.040f, 0.0055f, true, 0.075f},
        {"Üst-Alt Bölmeli", 0.84f, 0.66f, 0.74f, {{{{-0.86f, -1}, {0.86f, -1}, {0.97f, -0.62f}, {0.96f, -0.10f}, {-0.96f, -0.10f}, {-0.97f, -0.62f}}, 0.12f}, {{{-1.0f, 0.10f}, {1.0f, 0.10f}, {1.0f, 0.80f}, {0.92f, 1}, {-0.92f, 1}, {-1.0f, 0.80f}}, 0.12f}},
         PT_VERT, FR_BRIGHT, 0.012f, 0.026f, 0.0065f, false, 0.055f},
        {"Arazi Koruması", 0.96f, 0.72f, 0.75f, {{trap(1.0f, 1.0f), 0.10f}}, PT_WINGS, FR_SATIN, 0.018f, 0.060f, 0.022f, false, 0.065f},
        {"İnce Aero Yarık (EV)", 0.94f, 0.20f, 0.92f, {{trap(1.0f, 0.97f), 0.48f}}, PT_HORIZ, FR_LIGHT, 0.006f, 0.016f, 0.0045f, false, 0.045f},
        {"Büyük Altıgen", 0.78f, 1.00f, 0.60f, {{hexa(0.90f, 0.62f, 0.25f), 0.08f}}, PT_HORIZ, FR_BRIGHT, 0.010f, 0.030f, 0.0060f, false, 0.065f},
        {"Geniş Arma", 0.94f, 0.72f, 0.62f, {{{{-0.58f, -1}, {0.58f, -1}, {0.97f, -0.22f}, {1.0f, 1}, {-1.0f, 1}, {-0.97f, -0.22f}}, 0.18f}}, PT_DIAMOND, FR_BRIGHT, 0.012f, 0.030f, 0.0040f, false, 0.060f},
        {"Klasik Oval", 0.62f, 0.72f, 0.75f, {{oval(20), 3.0f}}, PT_DIAMOND, FR_BRIGHT, 0.014f, 0.024f, 0.0032f, true, 0.055f},
        {"Baklava Örgü", 0.88f, 0.66f, 0.72f, {{trap(0.90f, 1.0f), 0.18f}}, PT_DIAMOND, FR_GLOSS, 0.010f, 0.040f, 0.0050f, true, 0.060f},
        {"Üç Yatay Yarık", 0.84f, 0.74f, 0.75f, {{box(-0.92f, 0.92f, -1.0f, -0.52f), 0.20f}, {box(-0.96f, 0.96f, -0.24f, 0.24f), 0.20f}, {box(-1.0f, 1.0f, 0.52f, 1.0f), 0.20f}},
         PT_NONE, FR_GLOSS, 0.007f, 0.030f, 0.006f, false, 0.060f},
        {"Geniş Ağız", 1.00f, 0.82f, 0.35f, {{{{-1.0f, -0.80f}, {-0.93f, -1}, {0.93f, -1}, {1.0f, -0.80f}, {0.76f, 1}, {-0.76f, 1}}, 0.12f}}, PT_HEX, FR_GLOSS, 0.009f, 0.036f, 0.0050f, false, 0.070f},
        {"Tam Genişlik Şerit", 1.00f, 0.34f, 0.88f, {{trap(1.0f, 0.94f), 0.36f}}, PT_VERT, FR_SATIN, 0.007f, 0.018f, 0.0050f, false, 0.055f},
        {"Nokta Desen", 0.80f, 0.60f, 0.76f, {{trap(1.0f, 0.86f), 0.26f}}, PT_DOTS, FR_SATIN, 0.012f, 0.022f, 0.0060f, false, 0.050f},
        {"Işıklı Çerçeve", 0.84f, 0.80f, 0.68f, {{hexa(0.92f, 0.74f, 0.10f), 0.16f}}, PT_DOTS, FR_LIGHT, 0.007f, 0.026f, 0.0055f, false, 0.055f},
        {"Çift Kanat", 0.92f, 0.66f, 0.72f, {{trap(0.96f, 1.0f), 0.22f}}, PT_WINGS, FR_GLOSS, 0.008f, 0.070f, 0.014f, true, 0.070f},
        {"V Çıtalar", 0.80f, 0.78f, 0.72f, {{hexa(1.0f, 0.78f, 0.45f), 0.14f}}, PT_VBARS, FR_BRIGHT, 0.011f, 0.032f, 0.0080f, true, 0.060f},
        {"İnce Klasik Yarık", 0.96f, 0.26f, 0.88f, {{box(-1.0f, 1.0f, -1.0f, 1.0f), 0.18f}}, PT_HORIZ, FR_SATIN, 0.005f, 0.018f, 0.0055f, false, 0.050f},
        {"Kapalı Burun", 1.0f, 0.3f, 0.8f, {}, PT_NONE, FR_GLOSS, 0.005f, 0.02f, 0.005f, false, 0.05f},
        {"Boydan Kara, gizli farlı", 1.00f, 0.72f, 0.62f, {{trap(1.0f, 0.985f), 0.12f}}, PT_VERT, FR_BRIGHT, 0.008f, 0.017f, 0.0042f, false, 0.075f},
        {"Alçak Oval Ağız", 0.52f, 0.40f, 0.16f, {{oval(20), 3.0f}}, PT_CROSS, FR_BRIGHT, 0.006f, 0.040f, 0.0055f, true, 0.090f},
        {"Kasa Izgara", 0.90f, 0.40f, 0.86f, {{box(-1.0f, 1.0f, -1.0f, 1.0f), 0.08f}}, PT_GRID, FR_BRIGHT, 0.010f, 0.026f, 0.0040f, false, 0.060f},
        {"Oval, Yatay Çıtalı", 0.70f, 0.58f, 0.40f, {{oval(20), 3.0f}}, PT_HORIZ, FR_BRIGHT, 0.007f, 0.040f, 0.0060f, false, 0.085f},
        {"Kademeli Yarıklar", 0.82f, 0.68f, 0.66f, {{box(-1.0f, 1.0f, 0.56f, 1.0f), 0.24f}, {box(-0.92f, 0.92f, 0.06f, 0.44f), 0.24f}, {box(-0.82f, 0.82f, -0.44f, -0.06f), 0.24f}, {box(-0.70f, 0.70f, -1.0f, -0.56f), 0.24f}},
                                              PT_NONE, FR_GLOSS, 0.003f, 0.030f, 0.006f, false, 0.060f},
        {"Geniş GT Ağzı", 1.00f, 0.60f, 0.30f, {{{{-0.80f, -1}, {0.80f, -1}, {1.0f, 0.15f}, {0.94f, 1}, {-0.94f, 1}, {-1.0f, 0.15f}}, 0.22f}}, PT_HEX, FR_BRIGHT, 0.005f, 0.024f, 0.0040f, false, 0.085f},
    };
    return D;
}

}  // namespace

namespace op {
// surface swept around an outline. side = +1: normals point away from the outline's middle on walls whose depth grows
void sweepRing(Mesher& M, const Ring& R, const std::vector<Prof>& pr, float side) {
    size_t m = pr.size();
    std::vector<P2> n2(m - 1);
    for (size_t i = 0; i + 1 < m; ++i) {     // strip normal in the (outward, toward viewer) plane
        double dd = pr[i + 1].d - pr[i].d, dz = pr[i + 1].z - pr[i].z, l = std::hypot(dd, dz);
        n2[i] = {float(side * dz / l), float(-side * dd / l)};
    }
    std::vector<P2> pa, pb, out;
    for (size_t i = 0; i + 1 < m; ++i) {
        auto soft = [&](size_t a, size_t b) { return n2[a][0] * n2[b][0] + n2[a][1] * n2[b][1] > 0.5f; };
        P2 na = n2[i], nb = n2[i];
        if (i > 0 && soft(i, i - 1)) na = {na[0] + n2[i - 1][0], na[1] + n2[i - 1][1]};
        if (i + 2 < m && soft(i, i + 1)) nb = {nb[0] + n2[i + 1][0], nb[1] + n2[i + 1][1]};
        R.at(pr[i].d, pa, &out); R.at(pr[i + 1].d, pb);
        uint32_t base = uint32_t(M.p.verts.size()); size_t n = pa.size();
        for (size_t k = 0; k < n; ++k) M.v(pa[k][0], pa[k][1], float(pr[i].z), out[k][0] * na[0], out[k][1] * na[0], na[1]);
        for (size_t k = 0; k < n; ++k) M.v(pb[k][0], pb[k][1], float(pr[i + 1].z), out[k][0] * nb[0], out[k][1] * nb[0], nb[1]);
        for (size_t k = 0; k < n; ++k) {
            uint32_t a = base + uint32_t(k), b = base + uint32_t((k + 1) % n), c = a + uint32_t(n), d = b + uint32_t(n);
            M.tri(pr[i].mat, a, b, d); M.tri(pr[i].mat, a, d, c);
        }
    }
}

// part of a line x = p + t dir that stays inside the convex loop
bool clipLine(const std::vector<P2>& L, float px, float py, float dx, float dy, float& t0, float& t1) {
    t0 = -1e9f; t1 = 1e9f;
    for (size_t i = 0; i < L.size(); ++i) {
        const P2 &a = L[i], &b = L[(i + 1) % L.size()];
        float ex = b[0] - a[0], ey = b[1] - a[1];
        float s = ex * (py - a[1]) - ey * (px - a[0]), g = ex * dy - ey * dx;    // inside: s + t g >= 0
        if (std::fabs(g) < 1e-12f) { if (s < 0) return false; continue; }
        float t = -s / g;
        if (g > 0) t0 = std::max(t0, t); else t1 = std::min(t1, t);
    }
    return t1 > t0;
}
std::vector<P2> clipPoly(std::vector<P2> q, const std::vector<P2>& L) {        // Sutherland-Hodgman, convex L (CCW)
    for (size_t i = 0; i < L.size() && !q.empty(); ++i) {
        const P2 &a = L[i], &b = L[(i + 1) % L.size()];
        auto s = [&](const P2& p) { return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]); };
        std::vector<P2> o;
        for (size_t k = 0; k < q.size(); ++k) {
            const P2 &u = q[k], &v = q[(k + 1) % q.size()]; float su = s(u), sv = s(v);
            if (su >= 0) o.push_back(u);
            if ((su > 0 && sv < 0) || (su < 0 && sv > 0)) { float t = su / (su - sv); o.push_back({u[0] + t * (v[0] - u[0]), u[1] + t * (v[1] - u[1])}); }
        }
        q.swap(o);
    }
    std::vector<P2> o;
    for (auto& p : q) if (o.empty() || std::hypot(p[0] - o.back()[0], p[1] - o.back()[1]) > 1e-5f) o.push_back(p);
    while (o.size() > 1 && std::hypot(o[0][0] - o.back()[0], o[0][1] - o.back()[1]) <= 1e-5f) o.pop_back();
    if (o.size() < 3) o.clear();
    return o;
}
float polyArea(const std::vector<P2>& L) {
    float s = 0; for (size_t i = 0; i < L.size(); ++i) { const P2 &a = L[i], &b = L[(i + 1) % L.size()]; s += a[0] * b[1] - b[0] * a[1]; } return 0.5f * s;
}

// a slat along a path, t thick, front at depth z0, back at z1
void slat(Mesher& M, int mat, const std::vector<P2>& path, float t, float z0, float z1) {
    float h = t / 2, c = std::min(0.35f * t, 0.0025f);
    const float sec[6][2] = {{-h, z1}, {-h, z0 + c}, {-h + c, z0}, {h - c, z0}, {h, z0 + c}, {h, z1}};
    std::vector<P2> nrm(path.size());
    for (size_t i = 0; i < path.size(); ++i) {
        const P2 &a = path[i ? i - 1 : 0], &b = path[std::min(i + 1, path.size() - 1)];
        float dx = b[0] - a[0], dy = b[1] - a[1], l = std::hypot(dx, dy) + 1e-12f; nrm[i] = {-dy / l, dx / l};
        if (i && i + 1 < path.size()) {       // mitre
            float ux = path[i + 1][0] - path[i][0], uy = path[i + 1][1] - path[i][1], ul = std::hypot(ux, uy) + 1e-12f;
            float k = nrm[i][0] * -uy / ul + nrm[i][1] * ux / ul; if (k > 0.3f) { nrm[i][0] /= k; nrm[i][1] /= k; }
        }
    }
    for (int s = 0; s < 5; ++s) {
        float a = sec[s + 1][0] - sec[s][0], b = sec[s + 1][1] - sec[s][1], l = std::hypot(a, b);
        float nl = b / l * (s < 2 ? 1.f : 1.f), nz = a / l;     // across, toward viewer
        uint32_t base = uint32_t(M.p.verts.size());
        for (size_t i = 0; i < path.size(); ++i)
            for (int e = 0; e < 2; ++e) M.v(path[i][0] + nrm[i][0] * sec[s + e][0], path[i][1] + nrm[i][1] * sec[s + e][0], sec[s + e][1], nrm[i][0] * nl, nrm[i][1] * nl, nz);
        for (uint32_t i = 0; i + 1 < path.size(); ++i) { uint32_t q = base + 2 * i; M.tri(mat, q, q + 1, q + 3); M.tri(mat, q, q + 3, q + 2); }
    }
    for (int end = 0; end < 2; ++end) {
        size_t i = end ? path.size() - 1 : 0; float d = end ? 1.f : -1.f; uint32_t base = uint32_t(M.p.verts.size());
        for (auto& q : sec) M.v(path[i][0] + nrm[i][0] * q[0], path[i][1] + nrm[i][1] * q[0], q[1], d * nrm[i][1], -d * nrm[i][0], 0);
        for (uint32_t k = 1; k + 1 < 6; ++k) M.tri(mat, base, base + k, base + k + 1);
    }
}

}  // namespace op

namespace {
// one tile of a pierced plate: the tile and its hole, both clipped by the frame
void tile(Mesher& M, int mat, const std::vector<P2>& cell, const std::vector<P2>& hole, const std::vector<P2>& L, const std::vector<P2>& Lh, float z0, float z1, bool walls) {
    std::vector<P2> o = clipPoly(cell, L), h = clipPoly(hole, Lh);
    if (o.empty() || polyArea(o) < 1e-7f) return;
    if (!h.empty() && polyArea(h) < 4e-6f) h.clear();
    std::vector<P2> P = o; P.insert(P.end(), h.begin(), h.end());
    std::vector<int> oi, hi; for (size_t i = 0; i < o.size(); ++i) oi.push_back(int(i)); for (size_t i = h.size(); i-- > 0;) hi.push_back(int(o.size() + i));
    std::vector<std::array<int, 3>> T; std::vector<std::vector<int>> hs; if (!hi.empty()) hs.push_back(hi);
    if (!triangulateLoops(P, oi, hs, T)) return;
    uint32_t base = uint32_t(M.p.verts.size());
    for (auto& q : P) M.v(q[0], q[1], z0, 0, 0, 1);
    for (auto& t : T) M.tri(mat, base + t[0], base + t[1], base + t[2]);
    if (!walls || h.empty()) return;
    for (size_t i = 0; i < h.size(); ++i) {
        const P2 &a = h[i], &b = h[(i + 1) % h.size()]; float nx = -(b[1] - a[1]), ny = b[0] - a[0];
        uint32_t q = M.v(a[0], a[1], z0, nx, ny, 0); M.v(b[0], b[1], z0, nx, ny, 0); M.v(b[0], b[1], z1, nx, ny, 0); M.v(a[0], a[1], z1, nx, ny, 0);
        M.tri(mat, q, q + 1, q + 2); M.tri(mat, q, q + 2, q + 3);
    }
}

void pattern(Mesher& M, const Opening& d, const Ring& R, int lod) {
    float in = GAP + d.frameW + (d.pattern == PT_FINS ? 0.0004f : d.pattern == PT_BLADES ? 0.0013f : 0.0010f);
    std::vector<P2> L, Lh; R.at(in, L); R.at(in + 0.004f, Lh);
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (auto& q : L) { x0 = std::min(x0, q[0]); x1 = std::max(x1, q[0]); y0 = std::min(y0, q[1]); y1 = std::max(y1, q[1]); }
    float cx = 0.5f * (x0 + x1), cy = 0.5f * (y0 + y1), w = x1 - x0, h = y1 - y0;
    int mat = d.patBright ? G_PATTERN : G_BLACK;
    float seg = lod >= 2 ? 0.05f : 0.018f, z0 = 0.010f, z1 = z0 + 0.018f;
    // straight slat through (px, py) along dir, clipped so that both of its edges stay inside
    auto bar = [&](float px, float py, float dx, float dy, float t, float a, float b) {
        float lo = -1e9f, hi = 1e9f;
        for (float s : {-0.5f, 0.0f, 0.5f}) {
            float t0, t1; if (!clipLine(L, px - dy * t * s, py + dx * t * s, dx, dy, t0, t1)) return;
            lo = std::max(lo, t0); hi = std::min(hi, t1);
        }
        if (hi - lo < 0.012f) return;
        int n = std::max(1, int(std::ceil((hi - lo) / seg)));
        std::vector<P2> path; for (int i = 0; i <= n; ++i) { float q = lo + (hi - lo) * i / n; path.push_back({px + dx * q, py + dy * q}); }
        slat(M, mat, path, t, a, b);
    };
    auto rows = [&](float len, float pitch) { return std::max(1, int(std::floor(len / pitch))); };
    switch (d.pattern) {
    case PT_HORIZ: { int n = rows(h, d.pitch); for (int i = 0; i < n; ++i) bar(cx, y0 + h * (i + 0.5f) / n, 1, 0, d.bar, z0, z1); break; }
    case PT_VERT: { int n = rows(w, d.pitch) | 1; for (int i = 0; i < n; ++i) bar(x0 + w * (i + 0.5f) / n, cy, 0, 1, d.bar, z0, z1); break; }
    case PT_GRID: { int n = rows(w, d.pitch) | 1; for (int i = 0; i < n; ++i) bar(x0 + w * (i + 0.5f) / n, cy, 0, 1, d.bar, z0 + 0.004f, z1 + 0.004f); n = rows(h, d.pitch); for (int i = 0; i < n; ++i) bar(cx, y0 + h * (i + 0.5f) / n, 1, 0, d.bar, z0, z1); break; }
    case PT_WINGS: { int n = std::max(2, rows(h, d.pitch)); for (int i = 0; i < n; ++i) bar(cx, y0 + h * (i + 0.5f) / n, 1, 0, d.bar, 0.006f, 0.030f); break; }
    case PT_CROSS: {      // a spear across the middle in front of a fine mesh of slats
        int n = rows(h, 0.016f); for (int i = 0; i < n; ++i) { int keep = mat; mat = G_BLACK; bar(cx, y0 + h * (i + 0.5f) / n, 1, 0, 0.0035f, 0.034f, 0.046f); mat = keep; }
        bar(cx, cy + 0.02f * h, 1, 0, 0.013f, 0.004f, 0.024f);
        break;
    }
    case PT_VBARS: {      // chevrons, mitred in the middle
        int n = rows(h * 1.25f, d.pitch); const float sl = 0.16f, len = std::hypot(1.f, sl);
        for (int i = 0; i < n; ++i) {
            float yc = y0 - 0.02f * h + (h * 1.05f) * (i + 0.25f) / n, hi = 1e9f;
            float lo2 = -1e9f; bool ok = true;
            for (float s : {-0.5f, 0.0f, 0.5f}) { float t0, t1; if (!clipLine(L, cx, yc + d.bar * s * len, 1 / len, sl / len, t0, t1)) { ok = false; break; } lo2 = std::max(lo2, t0); hi = std::min(hi, t1); }
            if (!ok || lo2 > 0 || hi < 0.30f * w) continue;      // no short leftovers under the top edge
            int k = std::max(1, int(std::ceil(hi / seg))); std::vector<P2> path;
            for (int j = -k; j <= k; ++j) { float q = hi * std::abs(j) / k / len; path.push_back({cx + (j < 0 ? -q : q), yc + sl * q}); }
            slat(M, mat, path, d.bar, z0, z1);
        }
        break;
    }
    case PT_HEX: case PT_DOTS: case PT_DIAMOND: {
        float p = d.pitch * (lod >= 2 ? 1.5f : 1.f);
        std::vector<P2> cell, hole; float ax, ay;
        if (d.pattern == PT_DIAMOND) {
            float a = 0.5f * p, b = 0.32f * p, s = 1 - d.bar / (2 * a * b / std::hypot(a, b));
            cell = {{0, -b}, {a, 0}, {0, b}, {-a, 0}}; for (auto& q : cell) hole.push_back({q[0] * s, q[1] * s});
            ax = p; ay = b;
        } else {
            float R2 = p / std::sqrt(3.f), s = 1 - d.bar / p;
            for (int i = 0; i < 6; ++i) { float g = 3.14159265f * (i / 3.f + 1 / 6.f); cell.push_back({R2 * std::cos(g), R2 * std::sin(g)}); }
            if (d.pattern == PT_HEX) for (auto& q : cell) hole.push_back({q[0] * s, q[1] * s});
            else { int k = lod >= 1 ? 8 : 14; for (int i = 0; i < k; ++i) { float g = 6.2831853f * i / k; hole.push_back({0.5f * p * s * std::cos(g), 0.5f * p * s * std::sin(g)}); } }
            ax = p; ay = 1.5f * R2;
        }
        int nx = int(w / ax) / 2 + 2, ny = int(h / ay) / 2 + 2;
        for (int j = -ny; j <= ny; ++j) for (int i = -nx; i <= nx; ++i) {
            float ox = cx + (i + ((j & 1) ? 0.5f : 0.f)) * ax, oy = cy + j * ay;
            auto mv = [&](std::vector<P2> q) { for (auto& v : q) { v[0] += ox; v[1] += oy; } return q; };
            tile(M, mat, mv(cell), mv(hole), L, Lh, 0.014f, 0.026f, lod < 2);
        }
        break;
    }
    case PT_BLADES: { int n = std::max(1, rows(h, d.pitch) - 1); for (int i = 1; i <= n; ++i) bar(cx, y0 + h * i / (n + 1.f), 1, 0, d.bar, 0.004f, 0.034f); break; }
    case PT_FINS: { int n = std::max(1, rows(w, d.pitch) - 1); for (int i = 1; i <= n; ++i) bar(x0 + w * i / (n + 1.f), cy, 0, 1, d.bar, 0.004f, 0.050f); break; }
    case PT_REFLECTOR: {     // a flush red lens
        std::vector<P2> c; R.at(GAP + d.frameW + 0.0005, c); std::vector<int> oi; for (size_t i = 0; i < c.size(); ++i) oi.push_back(int(i));
        std::vector<std::array<int, 3>> T; if (!triangulateLoops(c, oi, {}, T)) break;
        uint32_t base = uint32_t(M.p.verts.size()); for (auto& q : c) M.v(q[0], q[1], 0.0015f, 0, 0, 1);
        for (auto& t : T) M.tri(G_RED, base + t[0], base + t[1], base + t[2]);
        break;
    }
    case PT_FOG: {           // bowl, lamp in the middle and a clear cover
        double rin = 0.5 * std::min(w, h), k0 = GAP + d.frameW + (lod >= 2 ? 0.0020 : 0.0012);      // clear of the frame's wall, by more where both are drawn with coarser steps
        std::vector<Prof> bowl; for (int i = 0; i <= 6; ++i) { double t = i / 6.0; bowl.push_back({k0 + t * 0.62 * rin, 0.004 + 0.030 * std::sin(1.5707963 * t), G_CHROME}); }
        sweepRing(M, R, bowl, -1);
        sweepRing(M, R, {{k0 + 0.62 * rin, 0.034, G_FOG}, {k0 + 0.66 * rin, 0.024, G_FOG}, {k0 + 0.90 * rin, 0.021, G_FOG}}, -1);
        std::vector<P2> c; for (double off : {k0 + 0.90 * rin, k0}) {
            R.at(off, c); std::vector<int> oi; for (size_t i = 0; i < c.size(); ++i) oi.push_back(int(i));
            std::vector<std::array<int, 3>> T; if (!triangulateLoops(c, oi, {}, T)) continue;
            splitLongEdges(c, T, 0.012f);      // glass and reflector bend alike where the skin steps
            uint32_t base = uint32_t(M.p.verts.size()); bool lens = off == k0; for (auto& q : c) M.v(q[0], q[1], lens ? 0.0015f : 0.021f, 0, 0, 1);
            for (auto& t : T) M.tri(lens ? G_LENS : G_FOG, base + t[0], base + t[1], base + t[2]);
        }
        break;
    }
    default: break;
    }
}
}  // namespace

int grilleCount() { return int(designs().size()); }
bool grilleHidesLamps(int i) { return i == 20; }
const char* grilleName(int i) { return designs()[std::max(0, std::min(grilleCount() - 1, i))].name; }

std::vector<Material> grilleMaterials(int design, const Drawing* own) {
    const Design& d = own && own->hasGrille ? own->grille : designs()[std::max(0, std::min(grilleCount() - 1, design))];
    if (own && own->hasGrille) design = -1;
    auto mk = [](const char* n, float c, float met, float rough, float cc, uint32_t flags = 0, int role = R_NONE) {
        Material m{}; m.name = n; m.base[0] = m.base[1] = m.base[2] = c; m.metallic = met; m.roughness = rough; m.clearcoat = cc; m.clearcoatRoughness = 0.03f;
        m.opacity = 1; m.flags = flags; m.role = role; return m;
    };
    std::vector<Material> M(G_GRILLE_COUNT);
    M[G_FRAME] = d.frame == FR_BRIGHT ? mk("Grille_Chrome", 0.80f, 1, 0.10f, 0, 0, R_BRIGHT)
               : d.frame == FR_SATIN ? mk("Grille_Satin", 0.020f, 0, 0.45f, 0) : mk("Grille_Gloss", 0.006f, 0, 0.10f, 1);
    M[G_PATTERN] = mk("Grille_Bright", 0.62f, 1, 0.20f, 0, 0, R_BRIGHT);
    M[G_BLACK] = mk("Grille_Mesh", 0.010f, 0, 0.32f, 0.3f);
    M[G_LINER] = mk("Bay_Liner", 0.006f, 0, 0.85f, 0);
    M[G_PAINT] = mk("Body_Paint", 0.02f, 0.5f, 0.3f, 1, MF_PAINT, R_PAINT);
    M[G_LIGHT] = mk("Grille_Light", 0.85f, 0, 0.2f, 0, MF_EMISSIVE | (grilleHidesLamps(design) ? MF_LIGHT_HEAD : MF_LIGHT_DRL));
    M[G_LIGHT].emissive[0] = 0.86f; M[G_LIGHT].emissive[1] = 0.92f; M[G_LIGHT].emissive[2] = 1.0f; M[G_LIGHT].emissiveStrength = 1;
    return M;
}

// how fine an opening's rings are; the cut in the sheet uses the same steps. A fog lamp needs fine ones, its glass is close to the bowl
static float ringStep(const Opening& o, int lod) { return lod >= 2 && o.pattern != PT_FOG ? 0.04f : 0.012f; }

GrilleMount mountGrille(int design, const BayPatch& bay, float gw, float gh, float gy, float shrink, int lod, float snug, const Drawing* own) {
    GrilleMount m;
    const Design& d = own && own->hasGrille ? own->grille : designs()[std::max(0, std::min(grilleCount() - 1, design))];
    if (own && own->hasGrille) design = -1;
    if (d.o.empty()) return m;               // a closed nose
    float x0, x1, y0, y1;
    if (!m.skinGrid.box(bay, x0, x1, y0, y1)) return m;
    if (snug > 0) {      // only as far up as the face still stands: where it rolls over into the bonnet nothing can be cut into it
        snug *= std::max(0.f, 1.f - (1.f - shrink) * 20.f);      // a cut that failed is tried again further down
        const float full = y1, low = y0 + 0.80f * (y1 - y0);
        for (int j = 16; j >= 0; --j) {
            float nz = 1, y = 1e9f;
            for (int i = 0; i <= 8; ++i) { float S[3], N[3]; bay.eval(-1.f + i / 4.f, -1.f + j / 8.f, S, N); nz = std::min(nz, N[2] / std::max(1e-6f, std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]))); y = std::min(y, S[1]); }
            y1 = std::max(low, std::min(full, y));
            if (nz > 0.62f || y <= low) break;
        }
        y1 = std::min(y1, low + (full - low) * (0.4f + 0.6f * std::min(1.f, snug / 0.5f)));
    }
    float hwBay = std::min(-x0, x1), hBay = y1 - y0;
    // sliders: past the bay's edge there is no room, so the box is the hard limit
    float hw = std::min(hwBay, hwBay * d.w * (1.f + (gw > 0 ? 0.26f : 0.34f) * gw)) * shrink;
    float hh = 0.5f * std::min(hBay, hBay * d.h * (1.f + (gh > 0 ? 0.40f : 0.42f) * gh)) * shrink;
    hh = std::max(hh, d.o.size() > 2 ? 0.036f : 0.018f); hw = std::max(hw, d.o.size() == 2 ? 0.16f : 0.12f);
    float slack = std::max(0.f, hBay - 2 * hh);
    const float place = std::max(0.f, std::min(1.f, d.y + 0.5f * gy));
    m.oy = y0 + hh + slack * (1.f - (1.f - place) * (1.f - 0.85f * snug * std::max(0.f, 1.f + std::min(0.f, gy))));
    if (d.metres) { hw = std::min(hwBay, d.w * (1.f + 0.3f * gw)) * shrink; hh = 0.5f * std::min(hBay, d.h * (1.f + 0.4f * gh)) * shrink; m.oy = std::max(y0 + hh, std::min(y1 - hh, d.y + 0.1f * gy)); }
    m.halfW = hw; m.design = design; m.lod = lod; m.hh = hh;
    m.skinGrid.build(bay, x0, x1, y0, y1, 81, 33);
    for (auto& o : d.o) {
        Opening q; q.r = o.r * 2 * hh; q.pattern = d.pattern; q.frame = d.frame; q.frameW = d.frameW; q.pitch = d.pitch; q.bar = d.bar; q.patBright = d.patBright; q.depth = d.depth; q.frameMat = G_FRAME;
        for (auto& c : o.c) q.c.push_back({c[0] * hw, c[1] * hh});
        m.open.push_back(std::move(q));
    }
    openingCuts(m);
    m.ok = true;
    return m;
}

void op::openingCuts(GrilleMount& m) {
    // the inner sheet opens wider than the outer one, but two openings side by side keep metal between them
    const int lod = m.lod;
    std::vector<std::vector<P2>> all;
    for (auto& o : m.open) { Ring R; R.init(o, 0.012f, 4); all.emplace_back(); R.at(0, all.back()); }
    float gap = 1;
    for (size_t i = 0; i < all.size(); ++i) for (size_t j = i + 1; j < all.size(); ++j)
        for (auto& a : all[i]) for (auto& b : all[j]) gap = std::min(gap, std::hypot(a[0] - b[0], a[1] - b[1]));
    double wide = std::max(0.002, std::min(0.0085, 0.5 * gap - 0.003));
    m.cut.clear(); m.cutInner.clear();
    for (auto& o : m.open) {
        Ring R; R.init(o, ringStep(o, lod), lod >= 2 ? 4 : 10);
        std::vector<P2> c, w; R.at(0, c); R.at(-wide, w);
        for (auto* L : {&c, &w}) for (auto& q : *L) q[1] += m.oy;
        m.cut.push_back(c); m.cutInner.push_back(w);
    }
}

bool cutBodyForGrille(Part& body, GrilleMount& m, std::string* err) {
    if (!m.ok) return false;
    Part work = body;
    float zLow = 1e9f;
    for (auto& L : m.cut) for (auto& q : L) zLow = std::min(zLow, m.skinGrid.skin(q[0], q[1]));
    if (!m.exactGrid) m.skinGrid.correct(work, zLow - 0.16f);
    if (!cutSheet(work, m.cut, +1, zLow - 0.06f, &m.rimZ, err) || !cutSheet(work, m.cutInner, -1, zLow - 0.06f, nullptr, err)) { m.ok = false; return false; }
    body = std::move(work);
    return true;
}

void grilleParts(const GrilleMount& m, int matBase, std::vector<Part>& out) {
    static const char* const names[3] = {"Bay_Grille", "Grille_Frame", "Grille_Pattern"};
    openingParts(m, matBase, names, out);
}

void op::openingParts(const GrilleMount& m, int matBase, const char* const names[3], std::vector<Part>& out) {
    if (!m.ok) return;
    Mesher bay, frame, pat;
    std::vector<size_t> rimAt;
    struct Deep { size_t from, to; float depth, low; const Opening* o; };      // the back of each pocket
    std::vector<Deep> deeps;
    std::vector<std::pair<size_t, size_t>> slats;      // pattern vertices that are bars, mesh or fins (no lamp, no lens)
    const float floorEdge = m.exactGrid ? 0.020f : (m.lod >= 2 ? 0.09f : 0.05f);      // bumpers have steps in the skin
    for (size_t l = 0; l < m.open.size(); ++l) {
        const Opening& d = m.open[l];
        const int lip = d.dark ? G_TRIM : G_PAINT, base0 = d.frameMat;
        Ring R; R.init(d, ringStep(d, m.lod), m.lod >= 2 ? 4 : 10);
        // pocket: the painted lip turns in, then a dark wall and floor
        rimAt.push_back(bay.p.verts.size());
        sweepRing(bay, R, {{0, 0, lip}, {0.0006, 0.0014, lip}, {0.0008, 0.011, G_LINER}, {0.0004, d.depth, G_LINER}}, -1);
        std::vector<P2> c; R.at(0.0004, c);
        std::vector<int> oi; for (size_t i = 0; i < c.size(); ++i) oi.push_back(int(i));
        std::vector<std::array<int, 3>> T;
        if (triangulateLoops(c, oi, {}, T)) {
            splitLongEdges(c, T, floorEdge);
            uint32_t base = uint32_t(bay.p.verts.size());
            for (auto& q : c) bay.v(q[0], q[1], d.depth, 0, 0, 1);
            for (auto& t : T) bay.tri(G_LINER, base + t[0], base + t[1], base + t[2]);
        }
        float low = 1e9f; for (auto& q : c) low = std::min(low, m.skinGrid.skin(q[0], q[1] + m.oy));
        deeps.push_back({rimAt.back(), bay.p.verts.size(), float(d.depth), low, &d});
        // frame: a rounded bead that stands a little proud of the sheet and runs back into the pocket
        double fw = d.frameW, g = GAP, up = d.frame == FR_LIGHT ? 0.0005 : (d.frame == FR_GLOSS ? 0.0015 : 0.0045);
        int fm = d.frame == FR_LIGHT ? G_LIGHT : (d.frame == FR_PAINT ? G_PAINT : d.frameMat);
        if (d.pattern == PT_PIPE) {   // a tailpipe: rolled edge, steel wall, soot inside
            double lo = 1e9, hi = -1e9; for (auto& q : d.c) { lo = std::min(lo, double(q[1])); hi = std::max(hi, double(q[1])); }
            const double fit = std::min(1.0, std::max(0.3, (std::min(double(d.r), 0.5 * (hi - lo)) - g - 0.001) / 0.0085)), q = 0.004 * fit, w = 0.0045 * fit;      // a slim pipe has a thinner wall, or its corners fold
            sweepRing(frame, R, {{g + q, std::min(0.050, d.depth - 0.003), G_STEEL}, {g + q, -0.014, G_STEEL}, {g + q + 0.3 * w, -0.0165, G_STEEL}, {g + q + 0.7 * w, -0.0165, G_STEEL}, {g + q + w, -0.014, G_STEEL}, {g + q + w, 0.012, G_SOOT}, {g + q + w, d.depth - 0.002, G_SOOT}}, -1);
            continue;
        }
        const double bk = std::min(0.026, d.depth - 0.0035), bk2 = std::min(0.032, d.depth - 0.0025);      // stays in front of the pocket's floor
        if (fw > 0) sweepRing(frame, R, {{g, bk, base0}, {g, 0.0020, fm}, {g + 0.12 * fw, 0.0020 - 0.62 * (up + 0.002), fm}, {g + 0.32 * fw, -up, fm}, {g + 0.62 * fw, -up, fm},
                             {g + 0.86 * fw, 0.0020 - 0.62 * (up + 0.002), fm}, {g + fw, 0.0026, base0}, {g + fw, bk2, base0}}, -1);
        const size_t from = pat.p.verts.size();
        pattern(pat, d, R, m.lod);
        if (d.pattern != PT_FOG && d.pattern != PT_REFLECTOR) slats.push_back({from, pat.p.verts.size()});
        float deep = 0; for (size_t i = from; i < pat.p.verts.size(); ++i) deep = std::max(deep, -pat.p.verts[i].pos[2]);
        if (deep > d.depth - 0.003f) {       // a shallow pocket: the whole pattern gets flatter and stays in front of the floor
            const float k = (d.depth - 0.003f) / deep;
            for (size_t i = from; i < pat.p.verts.size(); ++i) if (pat.p.verts[i].pos[2] < 0) pat.p.verts[i].pos[2] *= k;
        }
    }
    Mesher hidden[2];
    if (names[0] == std::string("Bay_Grille") && grilleHidesLamps(m.design)) for (int side = 0; side < 2; ++side) for (double at : {0.655, 0.865}) {      // round lamps in the dark behind the bars
        Mesher& M = hidden[side]; const double r = std::min(0.80 * m.hh, 0.095 * m.halfW), cx = (side ? -1 : 1) * at * m.halfW, back = m.open[0].depth - 0.006; const int N = m.lod >= 2 ? 16 : 32;
        static const double prof[5][3] = {{1.0, 0.030, 1}, {0.94, 0.034, 1}, {0.80, 0.018, 0}, {0.42, 0.004, 0}, {0.0, 0.0, 0}};      // share of the radius, height over the back; bright rim, then the lit glass
        for (int k = 0; k < 4; ++k) {
            const double dr = (prof[k][0] - prof[k + 1][0]) * r, dz = prof[k][1] - prof[k + 1][1], l = std::hypot(dr, dz); const int mat = k < 1 ? G_PATTERN : G_LIGHT; uint32_t base = uint32_t(M.p.verts.size());
            for (int i = 0; i <= N; ++i) { const double a = 6.283185307 * i / N, c = std::cos(a), q = std::sin(a); for (int e = 0; e < 2; ++e) M.v(float(cx + prof[k + e][0] * r * c), float(prof[k + e][0] * r * q), float(back - prof[k + e][1]), float(-c * dz / l), float(-q * dz / l), float(dr / l)); }
            for (uint32_t i = 0; i < uint32_t(N); ++i) { const uint32_t b = base + 2 * i; M.tri(mat, b, b + 1, b + 2); if (k < 3) M.tri(mat, b + 1, b + 3, b + 2); }
        }
    }
    std::map<std::pair<int, int>, std::vector<float>> floorAt;      // how far forward the pockets' floors come, per 2 cm cell
    for (int k = 0; k < 5; ++k) {
        Mesher& M = k == 0 ? bay : k == 1 ? frame : k == 2 ? pat : hidden[k - 3];
        if (M.p.verts.empty()) continue;
        Part p = M.finish(k < 3 ? names[k] : k == 3 ? "Headlamp_Hidden_L" : "Headlamp_Hidden_R");
        for (auto& sm : p.submeshes) sm.material += matBase;
        // the floor has long edges: over a step in the skin (the recessed corner of a bumper) they would cut through the
        // mesh and the frame in front, so the back of the pocket hangs from the lowest skin within an edge's length
        if (k == 0 && m.exactGrid) for (auto& q : deeps) for (size_t i = q.from; i < q.to; ++i) {
            auto& v = p.verts[i]; if (v.pos[2] > -q.depth + 1e-5f) continue;
            const float X = v.pos[0], Y = v.pos[1] + m.oy, z = m.skinGrid.skin(X, Y), reach = floorEdge;
            float lo = z; for (int a = 0; a < 8; ++a) for (int r = 1; r <= 4; ++r) lo = std::min(lo, m.skinGrid.skin(X + 0.25f * r * reach * std::cos(0.7853982f * a), Y + 0.25f * r * reach * std::sin(0.7853982f * a)));
            float back = -1e9f; for (auto& b : q.o->behind) if (b[1] > X - reach && b[0] < X + reach && b[3] > Y - reach && b[2] < Y + reach) back = std::max(back, b[4] + 0.006f);
            v.pos[2] -= z - std::min(z, std::max({lo, q.low, back + q.depth}));
        }
        for (auto& v : p.verts) {
            float sx, sy, X = v.pos[0], Y = v.pos[1] + m.oy, z = m.skinGrid.skin(X, Y, &sx, &sy);
            float n[3] = {v.nrm[0] - sx * v.nrm[2], v.nrm[1] - sy * v.nrm[2], v.nrm[2]};
            float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) + 1e-20f;
            v.pos[1] = Y; v.pos[2] += z; for (int c = 0; c < 3; ++c) v.nrm[c] = n[c] / l;
        }
        if (k == 0) for (size_t l = 0; l < rimAt.size(); ++l) for (size_t i = 0; i < m.rimZ[l].size(); ++i) p.verts[rimAt[l] + i].pos[2] = m.rimZ[l][i];   // exactly on the cut edge
        if (k == 0 && m.exactGrid) for (auto& q : deeps) for (size_t i = q.from; i < q.to; ++i) if (q.o->pattern != PT_PIPE) {      // the floors, for the pattern below
            const auto& v = p.verts[i]; floorAt[{int(std::floor(v.pos[0] / 0.02f)), int(std::floor(v.pos[1] / 0.02f))}].push_back(v.pos[2]);
        }
        if (k == 2 && !floorAt.empty()) for (auto& r : slats) for (size_t i = r.first; i < r.second; ++i) {      // over a curved corner the floor's straight edges can come up to the slats: they stay in front
            auto& v = p.verts[i]; const int cx = int(std::floor(v.pos[0] / 0.02f)), cy = int(std::floor(v.pos[1] / 0.02f)); float top = -1e9f;
            for (int a = -1; a <= 1; ++a) for (int b = -1; b <= 1; ++b) { auto it = floorAt.find({cx + a, cy + b}); if (it != floorAt.end()) for (float z : it->second) top = std::max(top, z); }
            // ... but never out through the skin: on a corner that falls away steeply the floor of the next cell lies far ahead
            if (top > -1e8f) v.pos[2] = std::max(v.pos[2], std::min(top + 0.003f, m.skinGrid.skin(v.pos[0], v.pos[1]) - 0.0035f));
        }
        out.push_back(std::move(p));
    }
}

}  // namespace vg
