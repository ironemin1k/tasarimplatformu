// vk_sculpt.cpp - pressed shapes in the sheet (see vk_sculpt.h)
#include "vk_sculpt.h"
#include "vk_bodymesh.h"
#include <algorithm>
#include <cmath>

namespace vg {
namespace {
struct Zone {
    const Pressing* p; float lo[2], hi[2];
    struct Run { size_t i0, i1; float lo[2], hi[2]; };      // a stretch of the outline and the box around it
    std::vector<Run> runs; float turn = 1;                  // +1: the outline runs anticlockwise
    explicit Zone(const Pressing& q) : p(&q) {
        lo[0] = lo[1] = 1e9f; hi[0] = hi[1] = -1e9f;
        for (auto& c : q.line) for (int k = 0; k < 2; ++k) { lo[k] = std::min(lo[k], c[size_t(k)]); hi[k] = std::max(hi[k], c[size_t(k)]); }
        const size_t n = q.line.size(); float area = 0;
        for (size_t i = 0, j = n - 1; i < n; j = i++) area += q.line[j][0] * q.line[i][1] - q.line[i][0] * q.line[j][1];
        turn = area < 0 ? -1.f : 1.f;
        for (size_t i = 0; i < n; i += 8) {
            Run r{i, std::min(n, i + 8), {1e9f, 1e9f}, {-1e9f, -1e9f}};
            for (size_t j = i; j <= r.i1; ++j) for (int k = 0; k < 2; ++k) { const float c = q.line[(j + n - 1) % n][size_t(k)]; r.lo[k] = std::min(r.lo[k], c); r.hi[k] = std::max(r.hi[k], c); }
            runs.push_back(r);
        }
    }
    // signed distance to the outline, positive outside; `far` when it is further away than that. g: the way it grows
    float dist(float x, float y, float far, float* g = nullptr) const {
        if (g) g[0] = g[1] = 0;
        if (x < lo[0] - far || x > hi[0] + far || y < lo[1] - far || y > hi[1] + far) return far;
        const auto& L = p->line; const size_t n = L.size();
        float m = 1e9f, bx = 0, by = 0, tx = 0, ty = 0; bool in = false;
        for (const Run& r : runs) {
            const float qx = std::max({0.f, r.lo[0] - x, x - r.hi[0]}), qy = std::max({0.f, r.lo[1] - y, y - r.hi[1]});
            const bool near_ = qx * qx + qy * qy < m, row = y >= r.lo[1] && y <= r.hi[1] && x <= r.hi[0];
            if (!near_ && !row) continue;
            for (size_t i = r.i0, j = (i + n - 1) % n; i < r.i1; j = i++) {
                const float ax = L[j][0], ay = L[j][1], ux = L[i][0] - ax, uy = L[i][1] - ay, px = x - ax, py = y - ay;
                const float t = std::max(0.f, std::min(1.f, (px * ux + py * uy) / (ux * ux + uy * uy + 1e-14f))), dx = px - t * ux, dy = py - t * uy, d2 = dx * dx + dy * dy;
                if (d2 < m) { m = d2; bx = dx; by = dy; tx = ux; ty = uy; }
                if ((ay > y) != (L[i][1] > y) && x < ax + ux * (y - ay) / (L[i][1] - ay)) in = !in;
            }
        }
        m = std::sqrt(m);
        if (g && m < 0.00005f) { const float l = turn / (std::sqrt(tx * tx + ty * ty) + 1e-12f); g[0] = ty * l; g[1] = -tx * l; }      // on the outline itself: square to it
        else if (g) { const float k = (in ? -1.f : 1.f) / m; g[0] = bx * k; g[1] = by * k; }
        return std::min(far, in ? -m : m);
    }
    float lip() const { return std::min(p->edge, 0.45f * p->wall); }
    float foot() const { return std::min(p->base > 0 ? p->base : p->edge, 0.45f * p->wall); }
    // 0 outside .. 1 on the floor, straight wall with rounded ends; der: its slope
    float ramp(float s, float* der = nullptr) const {
        const float w = p->wall, e0 = lip(), e1 = foot();
        auto soft = [](float t, float e) { return t <= -e ? 0.f : t >= e ? t : (t + e) * (t + e) / (4 * e); };      // max(t, 0) with a round corner
        auto slope = [](float t, float e) { return t <= -e ? 0.f : t >= e ? 1.f : (t + e) / (2 * e); };
        if (der) *der = (slope(-s - w, e1) - slope(-s, e0)) / w;
        return (soft(-s, e0) - soft(-s - w, e1)) / w;
    }
    float fade(float x, float y, float* g = nullptr) const {
        float r = 1; if (g) g[0] = g[1] = 0;
        for (auto& f : p->fade) {
            const float t = std::max(0.f, std::min(1.f, (f[0] * x + f[1] * y - f[2]) / f[3])), k = t * t * (3 - 2 * t);
            if (g) { const float d = r * 6 * t * (1 - t) / f[3]; g[0] = g[0] * k + d * f[0]; g[1] = g[1] * k + d * f[1]; }
            r *= k;
        }
        for (auto& c : p->calm) {
            const float dx = x - c[0], dy = y - c[1], l = std::sqrt(dx * dx + dy * dy) + 1e-6f, t = std::max(0.f, std::min(1.f, (l - c[2]) / c[3])), k = c[4] + (1 - c[4]) * t * t * (3 - 2 * t);
            if (g) { const float d = r * (1 - c[4]) * 6 * t * (1 - t) / (c[3] * l); g[0] = g[0] * k + d * dx; g[1] = g[1] * k + d * dy; }
            r *= k;
        }
        return r;
    }
    float depthAt(float s, float x, float y) const { return s > lip() ? 0 : p->depth * ramp(s) * fade(x, y); }
};
struct Tri { int m; uint32_t v[3]; };
uint64_t ek(uint32_t a, uint32_t b) { if (a > b) std::swap(a, b); return (uint64_t(a) << 32) | b; }
// edge -> corner, in one flat table: this is asked for every edge of the sheet
struct Edges {
    std::vector<uint64_t> k; std::vector<uint32_t> v; size_t n = 0, mask;
    explicit Edges(size_t want) { size_t c = 64; while (c < want * 2) c *= 2; k.assign(c, ~0ull); v.resize(c); mask = c - 1; }
    static size_t hash(uint64_t q) { q *= 0x9E3779B97F4A7C15ull; return size_t(q >> 20); }
    size_t slot(uint64_t q) const { size_t i = hash(q) & mask; while (k[i] != ~0ull && k[i] != q) i = (i + 1) & mask; return i; }
    const uint32_t* find(uint64_t q) const { const size_t i = slot(q); return k[i] == q ? &v[i] : nullptr; }
    void put(uint64_t q, uint32_t x) {
        if (n * 2 > mask) { Edges b((mask + 1)); for (size_t i = 0; i <= mask; ++i) if (k[i] != ~0ull) b.put(k[i], v[i]); std::swap(*this, b); }
        const size_t i = slot(q); if (k[i] != q) { k[i] = q; ++n; } v[i] = x;
    }
};
std::vector<Tri> load(const Part& p) {
    std::vector<Tri> T; T.reserve(p.indices.size() / 3 * 2);
    for (auto& sm : p.submeshes) for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) T.push_back({sm.material, {p.indices[i], p.indices[i + 1], p.indices[i + 2]}});
    return T;
}
void store(Part& p, const std::vector<Tri>& T) {
    int nm = 0; for (auto& t : T) nm = std::max(nm, t.m);
    std::vector<std::vector<uint32_t>> by(size_t(nm) + 1);
    for (auto& t : T) by[size_t(t.m)].insert(by[size_t(t.m)].end(), t.v, t.v + 3);
    p.indices.clear(); p.submeshes.clear();
    for (size_t m = 0; m < by.size(); ++m) if (!by[m].empty()) { p.submeshes.push_back({int(m), uint32_t(p.indices.size()), uint32_t(by[m].size())}); p.indices.insert(p.indices.end(), by[m].begin(), by[m].end()); }
}
}  // namespace

std::vector<std::array<float, 2>> roundCorners(const std::vector<std::array<float, 2>>& c, float r) {
    std::vector<std::array<float, 2>> o; const size_t n = c.size();
    for (size_t i = 0; i < n; ++i) {
        const std::array<float, 2> &a = c[(i + n - 1) % n], &p = c[i], &b = c[(i + 1) % n];
        float ux = a[0] - p[0], uy = a[1] - p[1], vx = b[0] - p[0], vy = b[1] - p[1]; const float lu = std::hypot(ux, uy), lv = std::hypot(vx, vy); ux /= lu; uy /= lu; vx /= lv; vy /= lv;
        const float half = 0.5f * std::acos(std::max(-1.f, std::min(1.f, ux * vx + uy * vy))), t = std::min(r / std::max(0.05f, std::tan(half)), 0.46f * std::min(lu, lv)), R = t * std::tan(half);
        float mx = ux + vx, my = uy + vy; const float lm = std::hypot(mx, my);
        if (lm < 1e-4f) { o.push_back(p); continue; }
        mx /= lm; my /= lm; const float k = R / std::sin(half), ox = p[0] + mx * k, oy = p[1] + my * k;
        const float g0 = std::atan2(p[1] + uy * t - oy, p[0] + ux * t - ox); float dg = std::atan2(p[1] + vy * t - oy, p[0] + vx * t - ox) - g0;
        while (dg > 3.14159265f) dg -= 6.2831853f;
        while (dg < -3.14159265f) dg += 6.2831853f;
        for (int k2 = 0; k2 <= 8; ++k2) { const float g = g0 + dg * k2 / 8; o.push_back({ox + R * std::cos(g), oy + R * std::sin(g)}); }
    }
    return o;
}

static void pressPart(Part& sheet, const std::vector<Pressing>& P, int lod, float side, float archEnd = 0);

void press(Part& sheet, const std::vector<Pressing>& P, int lod, float side, float archEnd) {
    if (P.empty() || sheet.indices.empty()) return;
    if (side <= 0 || sheet.indices.size() < 60000) { pressPart(sheet, P, lod, side, archEnd); return; }
    // the two flanks have no corner in common that moves: each is pressed for itself, at the same time
    const size_t n = sheet.verts.size(); const std::vector<Tri> all = load(sheet); std::vector<Tri> out; out.reserve(all.size() * 3 / 2);
    auto flank = [&](const Tri& t) { for (uint32_t v : t.v) if (std::fabs(sheet.verts[v].pos[0]) >= side) return sheet.verts[v].pos[0] > 0 ? 0 : 1; return 2; };
    std::vector<Tri> T[2]; for (auto& t : all) { const int f = flank(t); (f == 2 ? out : T[f]).push_back(t); }
    Part half[2]; std::vector<uint32_t> from[2];
    gen::parallelTasks(2, [&](int h) {
        std::vector<uint32_t> to(n, 0xffffffffu);
        for (auto& t : T[h]) for (uint32_t& v : t.v) { if (to[v] == 0xffffffffu) { to[v] = uint32_t(from[h].size()); from[h].push_back(v); half[h].verts.push_back(sheet.verts[v]); } v = to[v]; }
        if (T[h].empty()) return;
        store(half[h], T[h]); pressPart(half[h], P, lod, side);
    });
    for (int h = 0; h < 2; ++h) {
        const uint32_t own = uint32_t(from[h].size()), base = uint32_t(sheet.verts.size());
        for (uint32_t i = 0; i < own; ++i) sheet.verts[from[h][i]] = half[h].verts[i];
        sheet.verts.insert(sheet.verts.end(), half[h].verts.begin() + own, half[h].verts.end());
        for (Tri t : load(half[h])) { for (uint32_t& v : t.v) v = v < own ? from[h][v] : base + v - own; out.push_back(t); }
    }
    store(sheet, out);
}

static void pressPart(Part& sheet, const std::vector<Pressing>& P, int lod, float side, float archEnd) {
    const int ax = side > 0 ? 2 : 0, out_ = side > 0 ? 0 : 2;      // across the view, and the way the sheet moves
    auto across = [ax](const Vertex& v) { return ax ? v.pos[2] : std::fabs(v.pos[0]); };
    auto off = [side](const Vertex& v) { return side > 0 && std::fabs(v.pos[0]) < side; };
    if (P.empty() || sheet.indices.empty()) return;
    std::vector<Vertex>& V = sheet.verts;
    std::vector<Tri> all = load(sheet), near_, rest; std::vector<Tri>& T = near_;
    // how far the sheet may stray from the drawn shape, and the longest edge along an outline
    static const float kLine[4] = {0.00040f, 0.0009f, 0.0022f, 0.0060f}, kDepth[4] = {0.0010f, 0.0016f, 0.0030f, 0.0080f}, kLong[4] = {0.030f, 0.040f, 0.060f, 0.090f};
    const int lv = std::max(0, std::min(3, lod));
    std::vector<Zone> Z; for (auto& p : P) if (p.line.size() >= 3 && p.depth != 0) Z.emplace_back(p);
    std::vector<float> s, q;      // of every corner: distance to the outline, depth of the pressing
    std::vector<Tri> out;
    auto between = [&](uint32_t a, uint32_t b, float t) {
        if (a > b) { std::swap(a, b); t = 1 - t; }
        Vertex v = V[a]; const Vertex& w = V[b]; float l = 0;
        for (int k = 0; k < 3; ++k) { v.pos[k] += (w.pos[k] - v.pos[k]) * t; v.nrm[k] += (w.nrm[k] - v.nrm[k]) * t; l += v.nrm[k] * v.nrm[k]; }
        l = 1 / (std::sqrt(l) + 1e-12f); for (int k = 0; k < 3; ++k) v.nrm[k] *= l;
        V.push_back(v); return uint32_t(V.size() - 1);
    };
    for (const Zone& z : Z) {
        const float w = z.p->wall, e = z.lip(), eb = z.foot(), far = std::max(0.06f, w + eb + kLong[lv] + 0.01f);
        auto measure = [&](const Vertex& v) { return off(v) ? far : z.dist(across(v), v.pos[1], far); };
        s.resize(V.size()); for (size_t i = 0; i < V.size(); ++i) s[i] = measure(V[i]);
        near_.clear(); rest.clear();      // only what lies near this outline is looked at again
        for (auto& t : all) (std::min({s[t.v[0]], s[t.v[1]], s[t.v[2]]}) < far ? near_ : rest).push_back(t);
        if (near_.empty()) continue;
        // An edge is halved only where a straight one would miss the shape: along a straight crease the triangles stay long.
        // An edge decides by what it is itself, so neighbours agree.
        auto refine = [&](bool deep, int passes) {
            if (deep) { q.resize(V.size()); for (size_t i = 0; i < V.size(); ++i) q[i] = s[i] >= far ? 0 : z.depthAt(s[i], across(V[i]), V[i].pos[1]); }
            const uint32_t whole = 0xffffffffu; Edges half(T.size() * 2);
            std::vector<Tri> done, next; done.reserve(T.size() * 3 / 2);
            auto mid = [&](uint32_t a, uint32_t b) {
                const uint64_t key = ek(a, b); if (const uint32_t* it = half.find(key)) return *it;
                uint32_t id = whole; const float *A = V[a].pos, *C = V[b].pos, dx = A[ax] - C[ax], dy = A[1] - C[1], dz = A[out_] - C[out_], l = std::sqrt(dx * dx + dy * dy);
                const float hi = std::max(s[a], s[b]), lo = std::min(s[a], s[b]);
                const float bend = V[a].nrm[0] * V[b].nrm[0] + V[a].nrm[1] * V[b].nrm[1] + V[a].nrm[2] * V[b].nrm[2];      // across a fold a straight midpoint leaves the sheet
                if (bend > 0.5f && l > 0.0020f && l * l > 0.09f * (l * l + dz * dz) && !off(V[a]) && !off(V[b]) && lo - 0.5f * l < e && hi + 0.5f * l > -w - eb) {      // reaches the wall
                    const float x = ax ? 0.5f * (A[2] + C[2]) : std::fabs(0.5f * (A[0] + C[0])), y = 0.5f * (A[1] + C[1]), m = z.dist(x, y, far);
                    if (deep ? std::fabs(z.depthAt(m, x, y) - 0.5f * (q[a] + q[b])) > kDepth[lv] : (l > std::max(kLong[lv], 0.34f * w) || std::fabs(m - 0.5f * (s[a] + s[b])) > kLine[lv])) {
                        id = between(a, b, 0.5f); s.push_back(m); if (deep) q.push_back(z.depthAt(m, x, y));
                    }
                }
                half.put(key, id); return id;
            };
            for (int pass = 0; pass < passes; ++pass) {
                next.clear(); std::vector<Tri>& out = next;
                for (auto& t : T) {
                    uint32_t c[3]; int n = 0; for (int k = 0; k < 3; ++k) { c[k] = mid(t.v[k], t.v[(k + 1) % 3]); n += c[k] != whole; }
                    if (!n) { done.push_back(t); continue; }      // its edges have been decided: it stays
                    if (n == 3) {
                        out.push_back({t.m, {t.v[0], c[0], c[2]}}); out.push_back({t.m, {c[0], t.v[1], c[1]}}); out.push_back({t.m, {c[2], c[1], t.v[2]}}); out.push_back({t.m, {c[0], c[1], c[2]}});
                    } else if (n == 1) {
                        const int k = c[0] != whole ? 0 : c[1] != whole ? 1 : 2; const uint32_t A = t.v[k], B = t.v[(k + 1) % 3], C = t.v[(k + 2) % 3];
                        out.push_back({t.m, {A, c[k], C}}); out.push_back({t.m, {c[k], B, C}});
                    } else {
                        const int k = c[0] == whole ? 0 : c[1] == whole ? 1 : 2; const uint32_t A = t.v[k], B = t.v[(k + 1) % 3], C = t.v[(k + 2) % 3], b = c[(k + 1) % 3], a = c[(k + 2) % 3];      // AB stays whole
                        out.push_back({t.m, {a, b, C}}); out.push_back({t.m, {A, B, b}}); out.push_back({t.m, {A, b, a}});
                    }
                }
                T.swap(next);
                if (T.empty()) break;
            }
            T.insert(T.end(), done.begin(), done.end());
        };
        refine(false, 7);
        // ---- split along the ends of both roundings
        // a rounding gets as many strips as its depth asks for; strips keep the light even along the crease
        std::vector<float> cut;
        auto round_ = [&](float at, float r) {
            const float sag = 0.25f * r * std::fabs(z.p->depth) / w; const int n = std::max(1, std::min(8, int(std::ceil(std::sqrt(sag / (0.8f * kDepth[lv]))))));
            for (int i = 0; i <= n; ++i) cut.push_back(at + r - 2 * r * i / n);
        };
        if (lod >= 2 && std::max(e, eb) < 0.006f) { if (std::fabs(z.p->depth) > 0.5f * w) cut = {e, -0.5f * w, -w - eb}; else cut = {e, -w - eb}; }      // a steep step keeps a row in its wall, for the light
        else { round_(0, e); round_(-w, eb); }
        for (const float k : cut) {
            for (float& v : s) if (std::fabs(v - k) < 0.00012f) v = k;
            Edges on(1024);
            auto cross = [&](uint32_t a, uint32_t b) {
                if (const uint32_t* it = on.find(ek(a, b))) return *it;
                float t = (k - s[a]) / (s[b] - s[a]), t0 = 0, t1 = 1, f0 = s[a] - k, f1 = s[b] - k;      // onto the line itself, or the light would wander along the crease
                for (int i = 0; i < 2; ++i) {
                    const float x = std::fabs(V[a].pos[ax] + (V[b].pos[ax] - V[a].pos[ax]) * t), y = V[a].pos[1] + (V[b].pos[1] - V[a].pos[1]) * t;
                    const float f = z.dist(ax ? V[a].pos[2] + (V[b].pos[2] - V[a].pos[2]) * t : x, y, far) - k;
                    if (std::fabs(f) < 0.00002f) break;
                    if ((f > 0) == (f0 > 0)) { t0 = t; f0 = f; } else { t1 = t; f1 = f; }
                    t = t0 + (t1 - t0) * f0 / (f0 - f1);
                }
                const uint32_t id = between(a, b, std::max(0.001f, std::min(0.999f, t))); s.push_back(k); on.put(ek(a, b), id); return id;
            };
            out.clear();
            for (auto& t : T) {
                int hi = 0, lo = 0; for (uint32_t v : t.v) { hi += s[v] > k; lo += s[v] < k; }
                if (!hi || !lo) { out.push_back(t); continue; }
                for (int side = 0; side < 2; ++side) {
                    uint32_t q[4]; int n = 0;
                    for (int i = 0; i < 3; ++i) {
                        const uint32_t a = t.v[i], b = t.v[(i + 1) % 3]; const float fa = side ? k - s[a] : s[a] - k, fb = side ? k - s[b] : s[b] - k;
                        if (fa >= 0) q[n++] = a;
                        if (fa * fb < 0) q[n++] = cross(a, b);
                    }
                    if (n == 4) {      // along the shorter diagonal
                        auto d2 = [&](uint32_t a, uint32_t b) { float r = 0; for (int c2 = 0; c2 < 3; ++c2) { const float d = V[a].pos[c2] - V[b].pos[c2]; r += d * d; } return r; };
                        if (d2(q[0], q[2]) <= d2(q[1], q[3])) { out.push_back({t.m, {q[0], q[1], q[2]}}); out.push_back({t.m, {q[0], q[2], q[3]}}); }
                        else { out.push_back({t.m, {q[1], q[2], q[3]}}); out.push_back({t.m, {q[1], q[3], q[0]}}); }
                    } else if (n == 3) out.push_back({t.m, {q[0], q[1], q[2]}});
                }
            }
            T.swap(out);
        }
        refine(true, 5);
        all.swap(rest); all.insert(all.end(), near_.begin(), near_.end());
    }
    // ---- the move itself; the normals follow from the slope of the depth
    for (auto& v : V) {
        if (off(v)) continue;
        const float x = across(v), y = v.pos[1]; float d = 0, gx = 0, gy = 0;
        for (const Zone& z : Z) {
            float gs[2], gf[2], r1; const float s0 = z.dist(x, y, 0.012f, gs);
            if (s0 >= z.lip()) continue;
            const float r = z.ramp(s0, &r1), f = z.fade(x, y, gf), D = z.p->depth;
            d += D * r * f; gx += D * (r1 * gs[0] * f + r * gf[0]); gy += D * (r1 * gs[1] * f + r * gf[1]);
        }
        if (d == 0 && gx == 0 && gy == 0) continue;
        // A cover wraps back to the tyre. A recess measured in front view
        // must fade before it can push the return into the wheel opening.
        float dz = 0;
        if (side == 0 && archEnd > 0 && v.pos[2] < archEnd + 0.12f) {
            if (v.pos[2] <= archEnd) continue;
            const float t = (v.pos[2] - archEnd) / 0.12f;
            const float w = t*t*(3 - 2*t);
            dz = d * 6*t*(1-t) / 0.12f;
            d *= w; gx *= w; gy *= w;
        }
        // slopes of the depth along the car's own axes; which way is in depends on the side
        const float sx = v.pos[0] < 0 ? -1.f : 1.f, in = side > 0 ? sx : 1.f, ga = side > 0 ? gx * in : gx * sx, gb = gy * in;
        if (side > 0) { const float w = std::min(1.f, (std::fabs(v.pos[0]) - side) / 0.04f); d *= w; }
        v.pos[out_] -= in * d;
        float n[3] = {v.nrm[0], v.nrm[1], v.nrm[2]};
        n[ax] = (1-dz)*n[ax] + v.nrm[out_] * ga;
        n[1] = (1-dz)*n[1] + v.nrm[out_] * gb;
        const float l = 1 / (std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) + 1e-12f);
        for (int k = 0; k < 3; ++k) v.nrm[k] = n[k] * l;
    }
    store(sheet, all);
}

void pressPaint(Part& sheet, const std::vector<Pressing>& P, int paint, int paint2) {
    bool any = false; std::vector<Tri> T = load(sheet);
    std::vector<float> s(sheet.verts.size());
    for (auto& p : P) {
        if (p.mat < 0 || p.line.size() < 3) continue;
        const Zone z(p); const float in = -p.wall - z.foot() + 0.0004f;
        for (size_t i = 0; i < s.size(); ++i) s[i] = z.dist(std::fabs(sheet.verts[i].pos[0]), sheet.verts[i].pos[1], 0.01f);
        for (auto& t : T) if ((t.m == paint || t.m == paint2) && std::max({s[t.v[0]], s[t.v[1]], s[t.v[2]]}) <= in) { t.m = p.mat; any = true; }
    }
    if (any) store(sheet, T);
}

}  // namespace vg
