// vk_crush.cpp - the structure of a car as a lattice of plastic beams, one impact through it, and the damage as a smooth map.
#include "vk_crush.h"
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#define VK_SSE
#endif
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>

namespace vg {
namespace {
bool starts(const std::string& s, const char* p) { return s.compare(0, std::strlen(p), p) == 0; }
struct F3 { float x, y, z; };
F3 operator+(F3 a, F3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
F3 operator-(F3 a, F3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
F3 operator*(F3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(F3 a, F3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
F3 cross(F3 a, F3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float len(F3 a) { return std::sqrt(dot(a, a)); }
F3 unit(F3 a) { const float l = len(a); return l > 1e-12f ? a * (1 / l) : F3{0, 1, 0}; }
F3 v3(const float* p) { return {p[0], p[1], p[2]}; }
float smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
const float kFold = .17f;      // length of a fold in the flat sheet (m)
float noise(uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return float(n & 0xffffff) / 16777215.f; }

// Eigenvalues (ascending) and vectors of a symmetric 3x3 matrix, by Jacobi turns.
void eigen(double a[3][3], double w[3], double v[3][3]) {
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) v[i][j] = i == j;
    for (int sweep = 0; sweep < 12; ++sweep) {
        const double off = a[0][1] * a[0][1] + a[0][2] * a[0][2] + a[1][2] * a[1][2];
        if (off < 1e-18) break;
        for (int p = 0; p < 2; ++p) for (int q = p + 1; q < 3; ++q) {
            if (std::fabs(a[p][q]) < 1e-15) continue;
            const double th = (a[q][q] - a[p][p]) / (2 * a[p][q]), t = (th >= 0 ? 1 : -1) / (std::fabs(th) + std::sqrt(th * th + 1)), c = 1 / std::sqrt(t * t + 1), s = t * c;
            for (int k = 0; k < 3; ++k) { const double x = a[k][p], y = a[k][q]; a[k][p] = c * x - s * y; a[k][q] = s * x + c * y; }
            for (int k = 0; k < 3; ++k) { const double x = a[p][k], y = a[q][k]; a[p][k] = c * x - s * y; a[q][k] = s * x + c * y; }
            for (int k = 0; k < 3; ++k) { const double x = v[k][p], y = v[k][q]; v[k][p] = c * x - s * y; v[k][q] = s * x + c * y; }
        }
    }
    for (int i = 0; i < 3; ++i) w[i] = a[i][i];
    for (int i = 0; i < 2; ++i) for (int j = 0; j < 2 - i; ++j) if (w[j] > w[j + 1]) { std::swap(w[j], w[j + 1]); for (int k = 0; k < 3; ++k) std::swap(v[k][j], v[k][j + 1]); }
}
// the turn closest to a covariance matrix A (sum of w q p^T): R p ~ q. Horn's quaternion, by power iteration.
void turnOf(const double A[3][3], double R[3][3]) {
    double N[4][4] = {{A[0][0] + A[1][1] + A[2][2], A[2][1] - A[1][2], A[0][2] - A[2][0], A[1][0] - A[0][1]}, {0, A[0][0] - A[1][1] - A[2][2], A[0][1] + A[1][0], A[0][2] + A[2][0]},
                      {0, 0, -A[0][0] + A[1][1] - A[2][2], A[1][2] + A[2][1]}, {0, 0, 0, -A[0][0] - A[1][1] + A[2][2]}};
    double big = 0; for (int i = 0; i < 4; ++i) for (int j = 0; j < i; ++j) N[i][j] = N[j][i];
    for (auto& r : N) { double s = 0; for (double x : r) s += std::fabs(x); big = std::max(big, s); }
    double q[4] = {1, 0, 0, 0};
    if (big > 1e-12) for (int it = 0; it < 200; ++it) { double p[4], l = 0; for (int i = 0; i < 4; ++i) { p[i] = big * q[i]; for (int j = 0; j < 4; ++j) p[i] += N[i][j] * q[j]; l += p[i] * p[i]; } l = 1 / std::sqrt(l); double e = 0; for (int i = 0; i < 4; ++i) { e += std::fabs(p[i] * l - q[i]); q[i] = p[i] * l; } if (e < 1e-10) break; }
    const double w = q[0], x = q[1], y = q[2], z = q[3];
    const double M[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)}, {2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)}, {2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)}};
    std::memcpy(R, M, sizeof(M));
}
}  // namespace

// ---------------------------------------------------------------- the frame of a car, read off its parts
CarFrame readFrame(const VehicleMesh& m) {
    CarFrame f; float lo[3] = {9, 9, 9}, hi[3] = {-9, -9, -9};
    auto grow = [](const Part& p, float* a, float* b) { for (auto& v : p.verts) for (int k = 0; k < 3; ++k) { a[k] = std::min(a[k], v.pos[k]); b[k] = std::max(b[k], v.pos[k]); } };
    for (auto& p : m.parts) if (p.name == "Body" || starts(p.name, "Bumper_Cover") || starts(p.name, "Fender_") || starts(p.name, "Quarter") || p.name == "Bed") grow(p, lo, hi);
    f.front = hi[2]; f.rear = lo[2]; f.roofY = hi[1]; f.wide = hi[0];
    const Part *df = nullptr, *dr = nullptr, *en = nullptr;
    for (auto& p : m.parts) { if (p.name == "Door_F_L") df = &p; if (p.name == "Door_R_L") dr = &p; if (p.name == "Engine") en = &p; if (p.name == "Bed") f.bed = true; }
    f.closed = false; for (auto& p : m.parts) for (auto& s : p.submeshes) if (s.indexCount && starts(m.materials[size_t(s.material)].name, "Headliner")) f.closed = true;
    if (df) {
        float a[3] = {9, 9, 9}, b[3] = {-9, -9, -9}; grow(*df, a, b);
        f.firewall = b[2] + .08f; f.pillarB = a[2]; f.pillarC = a[2]; f.sillY = std::max(.18f, a[1] - .02f); f.beltY = 0; float low = 9;
        for (auto& v : df->verts) if (v.pos[1] < a[1] + .10f) low = std::min(low, -v.pos[0]);
        f.sillX = std::max(.55f, -low - .08f);
        for (auto& s : df->submeshes) if (m.materials[size_t(s.material)].role == R_GLASS) { float g = 9; for (uint32_t i = 0; i < s.indexCount; ++i) g = std::min(g, df->verts[df->indices[s.firstIndex + i]].pos[1]); f.beltY = g; }
        if (f.beltY < .5f || f.beltY > 1.4f) f.beltY = a[1] + .62f * (b[1] - a[1]);
        if (dr) { float c[3] = {9, 9, 9}, d[3] = {-9, -9, -9}; grow(*dr, c, d); f.pillarC = c[2]; }
    }
    float rx = 0, z1 = -9, z0 = 9;
    for (auto& p : m.parts) if (p.name == "Body") for (auto& v : p.verts) if (v.pos[1] > f.roofY - .09f) { rx = std::max(rx, v.pos[0]); z1 = std::max(z1, v.pos[2]); z0 = std::min(z0, v.pos[2]); }
    f.roofX = rx > .3f ? rx : .55f; f.roofFront = z1 > z0 ? z1 : .1f; f.roofRear = z1 > z0 ? z0 : -.8f;
    for (int k = 0; k < 4; ++k) {
        for (int c = 0; c < 3; ++c) f.hub[k][c] = m.wheels[k].pos[c];
        f.tyreR[k] = m.wheels[k].front ? m.wheelRadius : m.wheelRadiusRear; float a = 9, b = -9;
        for (auto& p : (m.wheels[k].front || m.wheelRear.empty() ? m.wheel : m.wheelRear)) if (p.kind == PK_WHEEL_ROT) for (auto& v : p.verts) { a = std::min(a, v.pos[0]); b = std::max(b, v.pos[0]); }
        f.tyreW[k] = b > a ? b - a : .24f;
    }
    const float axR = std::min(f.hub[2][2], f.hub[3][2]), axF = std::max(f.hub[0][2], f.hub[1][2]);
    f.bulkhead = std::max(f.rear + .35f, std::min(f.pillarC - .05f, axR + f.tyreR[2] + .02f)); if (f.bulkhead < axR - .1f) f.bulkhead = axR - .1f;
    if (f.bed) f.bulkhead = std::min(f.pillarC, f.pillarB) - .12f;
    // bumper beams sit at the height the makers agree on, moved along with taller cars
    const float lift = std::clamp(.5f * (f.hub[0][1] + f.hub[2][1]) - .33f, 0.f, .12f);
    f.beamF = .48f + lift; f.beamR = .50f + lift;
    if (en) { double c = 0, w = 0; for (auto& v : en->verts) { c += v.pos[2]; ++w; } f.rearEngine = w > 0 && c / w < 0; }
    const float mid = f.rearEngine ? .5f * (std::max(f.rear + .3f, axR - .45f) + f.bulkhead) : .5f * (f.firewall + .06f + std::min(axF + .25f, f.front - .45f)), half = f.rearEngine ? .32f : std::clamp(.5f * (std::min(axF + .25f, f.front - .45f) - f.firewall - .06f), .16f, .40f);
    const float e0[3] = {-.26f, .24f, mid - half}, e1[3] = {.26f, std::min(.74f, f.beltY - .06f), mid + half};
    for (int c = 0; c < 3; ++c) { f.engineLo[c] = e0[c]; f.engineHi[c] = e1[c]; }
    return f;
}

// ---------------------------------------------------------------- the lattice
void CrushModel::weights(const float x[3], int node[27], float w[27]) const {
    int c[3]; float t[3], W[3][3];
    for (int a = 0; a < 3; ++a) {
        const float q = (x[a] - origin[a]) / cell; c[a] = std::clamp(int(std::floor(q + .5f)), 1, dim[a] - 2); t[a] = std::clamp(q - float(c[a]), -.5f, .5f);
        W[a][0] = .5f * (.5f - t[a]) * (.5f - t[a]); W[a][1] = .75f - t[a] * t[a]; W[a][2] = .5f * (.5f + t[a]) * (.5f + t[a]);
    }
    int n = 0, any = -1; bool gap = false;
    for (int k = 0; k < 3; ++k) for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i, ++n) {
        node[n] = nodeAt[size_t((c[0] + i - 1) + dim[0] * ((c[1] + j - 1) + dim[1] * (c[2] + k - 1)))]; w[n] = W[0][i] * W[1][j] * W[2][k];
        if (node[n] < 0) gap = true; else if (any < 0 || n == 13) any = node[n];
    }
    if (!gap) return;
    if (any < 0) {      // far from everything: the closest node there is
        float best = 1e9f; for (size_t i = 0; i < nodes.size(); ++i) { const float d = len(v3(nodes[i].rest) - v3(x)); if (d < best) { best = d; any = int(i); } }
    }
    for (n = 0; n < 27; ++n) if (node[n] < 0) node[n] = any;
}

std::shared_ptr<const CrushModel> CrushModel::build(const VehicleMesh& m, const CrushOptions& o) {
    auto out = std::make_shared<CrushModel>(); CrushModel& M = *out; M.frame = readFrame(m); const CarFrame& f = M.frame;
    M.cell = std::clamp(o.cell, .07f, .25f); const float h = M.cell;
    float lo[3] = {9, 9, 9}, hi[3] = {-9, -9, -9};
    for (auto& p : m.parts) for (auto& v : p.verts) for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], v.pos[k]); hi[k] = std::max(hi[k], v.pos[k]); }
    // the lattice is the same on both sides: a plane of nodes runs down the middle
    const float half = std::max(-lo[0], hi[0]); const int nx = int(std::ceil(half / h + .5f)) + 2;
    M.dim[0] = 2 * nx + 1; M.origin[0] = -float(nx) * h;
    for (int a = 1; a < 3; ++a) { M.dim[a] = int(std::ceil((hi[a] - lo[a]) / h + 1.f)) + 4; M.origin[a] = .5f * (lo[a] + hi[a]) - .5f * float(M.dim[a] - 1) * h; }
    const int X = M.dim[0], Y = M.dim[1], Z = M.dim[2]; const size_t total = size_t(X) * size_t(Y) * size_t(Z);
    auto at = [&](int i, int j, int k) { return size_t(i + X * (j + Y * k)); };
    auto cellOf = [&](const float* p, int a) { return std::clamp(int(std::floor((p[a] - M.origin[a]) / h + .5f)), 1, M.dim[a] - 2); };
    // 1 = metal, 2 = enclosed air
    std::vector<uint8_t> is(total, 0), skin(total, 0);
    for (auto& p : m.parts) {
        if (axlePart(p)) continue;
        const bool inner = cabinPart(p.name) || p.name == "Engine" || p.name == "Underbody";
        for (size_t t = 0; t + 2 < p.indices.size(); t += 3) {
            const F3 a = v3(p.verts[p.indices[t]].pos), b = v3(p.verts[p.indices[t + 1]].pos), c = v3(p.verts[p.indices[t + 2]].pos);
            const int n = std::min(40, 1 + int(std::max({len(b - a), len(c - a), len(c - b)}) / (.6f * h)));
            for (int i = 0; i <= n; ++i) for (int j = 0; j <= n - i; ++j) { const F3 q = a + (b - a) * (float(i) / n) + (c - a) * (float(j) / n); const float r[3] = {q.x, q.y, q.z}; const size_t s = at(cellOf(r, 0), cellOf(r, 1), cellOf(r, 2)); is[s] = 1; if (!inner) skin[s] = 1; }
        }
    }
    {
        std::vector<int> todo; std::vector<uint8_t> free(total, 0);
        auto push = [&](int i, int j, int k) { if (i < 0 || j < 0 || k < 0 || i >= X || j >= Y || k >= Z) return; const size_t s = at(i, j, k); if (free[s] || is[s]) return; free[s] = 1; todo.push_back(int(s)); };
        push(0, 0, 0);
        while (!todo.empty()) { const int s = todo.back(); todo.pop_back(); const int i = s % X, j = (s / X) % Y, k = s / (X * Y); push(i - 1, j, k); push(i + 1, j, k); push(i, j - 1, k); push(i, j + 1, k); push(i, j, k - 1); push(i, j, k + 1); }
        for (size_t s = 0; s < total; ++s) if (!is[s] && !free[s]) is[s] = 2;
    }
    // how deep inside: the filled car, blurred
    std::vector<float> deep(total), tmp(total); for (size_t s = 0; s < total; ++s) deep[s] = is[s] ? 1.f : 0.f;
    for (int r = 0; r < 3; ++r) {
        const int step[3] = {1, X, X * Y};
        for (int a = 0; a < 3; ++a) { for (int k = 0; k < Z; ++k) for (int j = 0; j < Y; ++j) for (int i = 0; i < X; ++i) { const int c[3] = {i, j, k}; const size_t s = at(i, j, k); const float l = c[a] ? deep[s - size_t(step[a])] : 0, u = c[a] + 1 < M.dim[a] ? deep[s + size_t(step[a])] : 0; tmp[s] = .25f * l + .5f * deep[s] + .25f * u; } deep.swap(tmp); }
    }
    M.nodeAt.assign(total, -1);
    const float front = 8000, back = f.bed ? 17000.f : 6500.f, cage = 16000;      // a load bed is only a box on two strong rails
    auto addNode = [&](int i, int j, int k) {
        Node n{}; n.i = short(i); n.j = short(j); n.k = short(k); n.rest[0] = M.origin[0] + h * float(i); n.rest[1] = M.origin[1] + h * float(j); n.rest[2] = M.origin[2] + h * float(k);
        const size_t s = at(i, j, k); n.inside = deep[s];
        auto D = [&](int a, int b, int c) { return deep[at(std::clamp(i + a, 0, X - 1), std::clamp(j + b, 0, Y - 1), std::clamp(k + c, 0, Z - 1))]; };
        const F3 g = unit(F3{D(-1, 0, 0) - D(1, 0, 0), D(0, -1, 0) - D(0, 1, 0), D(0, 0, -1) - D(0, 0, 1)}); n.out[0] = g.x; n.out[1] = g.y; n.out[2] = g.z;
        // The load carrying metal is thinner than the lattice, so what stands in the way is smeared: newtons per beam, by place.
        const float x = std::fabs(n.rest[0]), y = n.rest[1], z = n.rest[2], low = smooth(f.sillY - .12f, f.sillY + .04f, y) * (1 - smooth(f.beltY - .20f, f.beltY - .02f, y)), mid = 1 - smooth(f.wide - .30f, f.wide - .16f, x);
        const bool metal = is[s] == 1;
        if (z >= f.firewall) { const float t = std::clamp((f.front - z) / std::max(.3f, f.front - f.firewall), 0.f, 1.f); n.strength = (metal ? 900.f : 300.f) + front * low * mid * (.35f + 1.35f * t); }
        else if (z <= f.bulkhead) { const float t = std::clamp((z - f.rear) / std::max(.3f, f.bulkhead - f.rear), 0.f, 1.f); n.strength = (metal ? (f.bed ? 9000.f : 900.f) : 300.f) + back * low * mid * (.40f + 1.1f * t); }
        else n.strength = (metal ? (skin[s] ? 1000.f : 600.f) : 260.f) + cage * (1 - smooth(f.sillY, f.sillY + .12f, y));
        n.mass = is[s] == 1 ? 1.f : .12f;
        M.nodeAt[s] = int(M.nodes.size()); M.nodes.push_back(n);
    };
    for (int k = 1; k + 1 < Z; ++k) for (int j = 1; j + 1 < Y; ++j) for (int i = 1; i + 1 < X; ++i) if (is[at(i, j, k)]) addNode(i, j, k);
    M.solid = M.nodes.size();
    for (int k = 0; k < Z; ++k) for (int j = 0; j < Y; ++j) for (int i = 0; i < X; ++i) if (!is[at(i, j, k)]) {      // the rim: whatever a spline around a solid node reaches
        std::vector<std::pair<float, int>> by;
        for (int c = -1; c <= 1; ++c) for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a) if (i + a >= 0 && j + b >= 0 && k + c >= 0 && i + a < X && j + b < Y && k + c < Z && is[at(i + a, j + b, k + c)]) by.push_back({float(a * a + b * b + c * c), M.nodeAt[at(i + a, j + b, k + c)]});
        if (by.empty()) continue;
        std::sort(by.begin(), by.end()); addNode(i, j, k); M.nodes.back().mass = 0; M.nodes.back().strength = 0; Rim r{}; float sum = 0;
        for (size_t q = 0; q < 6; ++q) { r.from[q] = by[std::min(q, by.size() - 1)].second; r.share[q] = q < by.size() && by[q].first <= by[0].first + 1.01f ? 1 / by[q].first : 0; sum += r.share[q]; }
        for (float& q : r.share) q /= sum;
        M.rim.push_back(r);
    }
    // ---- members: a line of given strength (N) spreads it over the nodes around it, so a cut across it always finds that much
    auto member = [&](F3 a, F3 b, float s0, float s1, bool mirror = true) {
        const int n = std::max(1, int(std::lround(len(b - a) / h)));
        for (int side = 0; side < (mirror ? 2 : 1); ++side) for (int i = 0; i <= n; ++i) {
            const float t = float(i) / n; F3 p = a + (b - a) * t; if (side) p.x = -p.x; const float q[3] = {p.x, p.y, p.z}; int c[3]; float r[3];
            for (int k = 0; k < 3; ++k) { const float g = (q[k] - M.origin[k]) / h; c[k] = std::clamp(int(std::floor(g)), 0, M.dim[k] - 2); r[k] = std::clamp(g - float(c[k]), 0.f, 1.f); }
            for (int e = 0; e < 8; ++e) { const int d[3] = {e & 1, (e >> 1) & 1, e >> 2}; const int id = M.nodeAt[at(c[0] + d[0], c[1] + d[1], c[2] + d[2])]; float w = 1; for (int k = 0; k < 3; ++k) w *= d[k] ? r[k] : 1 - r[k]; if (id >= 0 && size_t(id) < M.solid && w > 0) { M.nodes[size_t(id)].strength += w * (s0 + (s1 - s0) * t); M.nodes[size_t(id)].mass += w * (s0 + (s1 - s0) * t) / 30000.f; } }
        }
    };
    const float K = 3000, Q = 1500, W = 1500, fw = f.firewall, bh = f.bulkhead, sx = f.sillX - .05f, sy = f.sillY + .04f, by = f.beltY - .04f, rz = f.roofRear, fz = f.roofFront, ry = f.roofY - .05f, rx = f.roofX - .02f, side = f.wide - .12f, fr = f.front - .12f, re = f.rear + .12f;
    member({.46f, f.beamF, fr - .06f}, {.45f, f.beamF - .02f, fw}, 48 * Q, 95 * Q); member({.45f, f.beamF - .02f, fw}, {.42f, sy, fw - .38f}, 100 * Q, 110 * Q); member({.42f, sy, fw - .38f}, {.42f, sy, bh}, 60 * Q, 60 * Q);
    member({side - .08f, f.beltY - .12f, fr - .30f}, {side - .02f, by, fw}, 14 * Q, 30 * Q); member({0, f.beamF, fr}, {.62f, f.beamF, fr - .05f}, 40 * Q, 30 * Q); member({0, .22f, fr - .22f}, {.46f, .22f, fr - .22f}, 14 * Q, 14 * Q); member({.46f, f.beamF, fr - .22f}, {.46f, .22f, fr - .22f}, 10 * Q, 10 * Q);
    for (float y : {.32f, .52f, by}) member({0, y, fw}, {side - .05f, y, fw}, 45 * K, 45 * K);
    member({sx, sy, fw}, {sx, sy, bh}, 150 * K, 150 * K); member({0, .28f, fw}, {0, .28f, bh}, 80 * K, 80 * K, false);
    for (float z : {f.pillarB + .55f, f.pillarB + .05f, bh}) member({0, sy, z}, {sx, sy, z}, 60 * K, 60 * K);
    member({side, sy, fw}, {side, by, fw}, 60 * K, 60 * K); member({sx, sy, f.pillarB}, {side, by, f.pillarB}, 75 * K, 60 * K);
    if (f.closed) { member({side, by, fw - .02f}, {rx, ry, fz}, 45 * K, 40 * K); member({side, by, f.pillarB}, {rx, ry, std::clamp(f.pillarB, rz, fz)}, 50 * K, 40 * K); member({rx, ry, fz}, {rx, ry, rz}, 55 * K, 45 * K); member({side - .04f, by, std::min(bh, f.pillarC)}, {rx, ry, rz}, 40 * K, 35 * K); for (float z : {fz, .5f * (fz + rz), rz}) member({0, ry, z}, {rx, ry, z}, 18 * K, 18 * K); }
    member({side + .02f, .52f, fw}, {side + .02f, .55f, bh}, 20 * K, 20 * K); member({side - .02f, by, fw}, {side - .02f, by, bh}, 22 * K, 22 * K);
    member({.46f, sy + .06f, bh}, {.47f, f.beamR - .02f, bh - .30f}, 80 * W, 70 * W); member({.47f, f.beamR - .02f, bh - .30f}, {.47f, f.beamR, re + .06f}, 70 * W, 38 * W); member({0, f.beamR, re}, {.62f, f.beamR, re + .05f}, 32 * W, 26 * W); member({side - .06f, by - .06f, bh}, {side - .10f, by - .08f, re + .2f}, 24 * W, 10 * W);
    member({0, by - .04f, bh}, {side - .06f, by - .04f, bh}, 30 * K, 30 * K); member({0, sy + .05f, bh}, {sx, sy + .05f, bh}, 50 * K, 50 * K);
    if (f.bed) {
        member({.42f, .38f, fr - .1f}, {.45f, .42f, re}, 130 * K, 90 * K);
        // walls, floor and gate of a load bed are drawn thick or thin: however much metal a cut finds there, the tail gives first and the cab last
        std::vector<float> cut(size_t(M.dim[2]), 0.f); for (size_t i = 0; i < M.solid; ++i) cut[size_t(M.nodes[i].k)] += M.nodes[i].strength;
        for (size_t i = 0; i < M.solid; ++i) if (M.nodes[i].rest[2] < bh) { const float t = std::max(0.f, M.nodes[i].rest[2] - f.rear), most = 900000 + 3500000 * t * t, have = cut[size_t(M.nodes[i].k)]; if (have > most) M.nodes[i].strength *= most / have; }
    }
    // ---- hard lumps: the engine and the wheels are carried, not crushed
    const float target = o.massKg > 0 ? o.massKg : m.curbMassKg > 0 ? m.curbMassKg : 1400;
    auto lump = [&](const std::function<bool(const float*)>& in, float kg, float s) { std::vector<int> l; for (size_t i = 0; i < M.solid; ++i) if (in(M.nodes[i].rest)) l.push_back(int(i)); for (int i : l) { M.nodes[size_t(i)].strength = std::max(M.nodes[size_t(i)].strength, s); M.nodes[size_t(i)].mass = -kg / float(l.size()); } };
    { const float g = .35f * h; lump([&](const float* p) { return p[0] > f.engineLo[0] - g && p[0] < f.engineHi[0] + g && p[1] > f.engineLo[1] - g && p[1] < f.engineHi[1] + g && p[2] > f.engineLo[2] - g && p[2] < f.engineHi[2] + g; }, .125f * target, 160 * K);
      for (int k = 0; k < 4; ++k) lump([&](const float* p) { return std::fabs(p[0] - f.hub[k][0]) < .5f * f.tyreW[k] + g && std::hypot(p[1] - f.hub[k][1], p[2] - f.hub[k][2]) < f.tyreR[k] - .2f * h; }, .025f * target, 60 * K); }
    double held = 0; for (auto& n : M.nodes) if (n.mass < 0) held -= n.mass;
    float scale = 0; for (int round = 0; round < 6; ++round) { double fixed = 0, loose = 0; for (size_t i = 0; i < M.solid; ++i) if (const float w = M.nodes[i].mass; w >= 0) { if (w * scale > .2f || !round) loose += w; else fixed += .2; } scale = float(std::max(.2 * target, target - held - fixed) / std::max(1e-6, loose)); }
    for (size_t i = 0; i < M.solid; ++i) { float& w = M.nodes[i].mass; w = w < 0 ? -w : std::max(.20f, w * scale); }
    for (auto& n : M.nodes) { M.mass += n.mass; for (int a = 0; a < 3; ++a) M.com[a] += n.mass * n.rest[a]; }
    for (float& c : M.com) c /= M.mass;
    for (auto& n : M.nodes) for (int a = 0; a < 3; ++a) { const float b = n.rest[(a + 1) % 3] - M.com[(a + 1) % 3], c = n.rest[(a + 2) % 3] - M.com[(a + 2) % 3]; M.inertia[a] += n.mass * (b * b + c * c); }
    // ---- beams: three axes and the six diagonals of the faces
    const int dir[9][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 0}, {1, -1, 0}, {1, 0, 1}, {1, 0, -1}, {0, 1, 1}, {0, 1, -1}};
    std::vector<std::vector<CrushModel::Beam>> sets(18);
    for (size_t i = 0; i < M.solid; ++i) for (int d = 0; d < 9; ++d) {
        const Node& a = M.nodes[i]; const int c[3] = {a.i + dir[d][0], a.j + dir[d][1], a.k + dir[d][2]}; if (c[0] < 0 || c[1] < 0 || c[2] < 0 || c[0] >= X || c[1] >= Y || c[2] >= Z) continue;
        const int b = M.nodeAt[at(c[0], c[1], c[2])]; if (b < 0 || size_t(b) >= M.solid) continue; const Node& q = M.nodes[size_t(b)];
        // no two cars fold alike: the strength of every place wanders by a few percent, the same way each time
        const float wander = .86f + .28f * noise(uint32_t(i * 9 + size_t(d)));
        sets[size_t(2 * d + ((dir[d][0] ? a.i : dir[d][1] ? a.j : a.k) & 1))].push_back({int(i), b, len(v3(a.rest) - v3(q.rest)), o.strength * wander * (d < 3 ? .60f : .30f) * (.25f * std::min(a.strength, q.strength) + 1.5f * a.strength * q.strength / (a.strength + q.strength))});      // a strong place next to a weak one gives like the weak one
    }
    for (auto& q : sets) { M.group.push_back(uint32_t(M.beams.size())); M.beams.insert(M.beams.end(), q.begin(), q.end()); } M.group.push_back(uint32_t(M.beams.size()));
    // ---- feelers: points of the skin, some 5 cm apart, the outermost of each place
    {
        const float g = .075f; std::vector<std::pair<uint64_t, std::pair<float, F3>>> all;
        auto add = [&](F3 p) { const float r[3] = {p.x, p.y, p.z}; const float in = deep[at(cellOf(r, 0), cellOf(r, 1), cellOf(r, 2))]; if (in > .72f) return; const uint64_t key = (uint64_t(std::floor((p.x + 8) / g)) << 40) | (uint64_t(std::floor((p.y + 8) / g)) << 20) | uint64_t(std::floor((p.z + 8) / g)); const float away = -(p.x * p.x + (p.y - .6f) * (p.y - .6f) + .6f * p.z * p.z); all.push_back({key, {away, p}}); };
        for (auto& p : m.parts) if (!axlePart(p) && !cabinPart(p.name) && p.name != "Engine" && !starts(p.name, "Mirror_") && !starts(p.name, "Lamp_")) for (size_t t = 0; t + 2 < p.indices.size(); t += 3) {
            const F3 a = v3(p.verts[p.indices[t]].pos), b = v3(p.verts[p.indices[t + 1]].pos), c = v3(p.verts[p.indices[t + 2]].pos); const int n = std::min(60, 1 + int(std::max({len(b - a), len(c - a), len(c - b)}) / g));
            for (int i = 0; i <= n; ++i) for (int j = 0; j <= n - i; ++j) if (n > 1 || i + j == 0) add(a + (b - a) * (float(i) / n) + (c - a) * (float(j) / n));
        }
        for (int k = 0; k < 4; ++k) for (int s = -1; s <= 1; ++s) for (int i = 0; i < 28; ++i) { const float a = 6.2831853f * i / 28; add({f.hub[k][0] + .5f * s * f.tyreW[k], f.hub[k][1] + f.tyreR[k] * std::sin(a), f.hub[k][2] + f.tyreR[k] * std::cos(a)}); }
        std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.first != b.first ? a.first < b.first : a.second.first < b.second.first; });
        for (size_t i = 0; i < all.size(); ++i) if (!i || all[i].first != all[i - 1].first) { Probe p; const F3 q = all[i].second.second; p.pos[0] = q.x; p.pos[1] = q.y; p.pos[2] = q.z;
            int id[27]; float w[27]; M.weights(p.pos, id, w); std::vector<std::pair<int, float>> sum;
            auto give = [&](int n, float g) { if (g <= 0) return; for (auto& e : sum) if (e.first == n) { e.second += g; return; } sum.push_back({n, g}); };
            for (int k = 0; k < 27; ++k) if (size_t(id[k]) < M.solid) give(id[k], w[k]); else { const Rim& r = M.rim[size_t(id[k]) - M.solid]; for (int e = 0; e < 6; ++e) give(r.from[e], w[k] * r.share[e]); }
            std::sort(sum.begin(), sum.end(), [](auto& a, auto& b) { return a.second != b.second ? a.second > b.second : a.first < b.first; }); p.count = int(std::min<size_t>(16, sum.size())); float all = 0;
            for (int k = 0; k < p.count; ++k) all += sum[size_t(k)].second;
            for (int k = 0; k < p.count; ++k) { p.node[k] = sum[size_t(k)].first; p.w[k] = sum[size_t(k)].second / all; }
            M.probes.push_back(p); }
    }
    return out;
}

CrushState::CrushState(std::shared_ptr<const CrushModel> m) : model(std::move(m)) { reset(); }
void CrushState::reset() {
    pos.clear(); length.clear(); scrape.clear(); energy = 0; hits = 0; if (!model) return;
    for (auto& n : model->nodes) for (float c : n.rest) pos.push_back(c);
    for (auto& b : model->beams) length.push_back(b.len);
    scrape.assign(model->nodes.size(), 0);
}

// ---------------------------------------------------------------- obstacles
void setHull(Obstacle& o, const std::vector<float>& p, const std::vector<uint32_t>& idx) {
    o.kind = OB_HULL; o.planes.clear(); float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}; for (size_t i = 0; i < p.size(); ++i) { lo[i % 3] = std::min(lo[i % 3], p[i]); hi[i % 3] = std::max(hi[i % 3], p[i]); } for (int a = 0; a < 3; ++a) { o.box[a] = .5f * (lo[a] + hi[a]); o.box[3 + a] = .5f * (hi[a] - lo[a]); }
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        const F3 a = v3(&p[3 * idx[i]]), b = v3(&p[3 * idx[i + 1]]), c = v3(&p[3 * idx[i + 2]]); F3 n = cross(b - a, c - a); if (len(n) < 1e-9f) continue; n = unit(n); const float d = dot(n, a);
        bool seen = false; for (size_t k = 0; k < o.planes.size() && !seen; k += 4) seen = dot(n, v3(&o.planes[k])) > .9995f && std::fabs(o.planes[k + 3] - d) < .002f;
        if (!seen) for (float q : {n.x, n.y, n.z, d}) o.planes.push_back(q);
    }
}
namespace {
// how far p is outside (< 0: inside) and which way is out
float outside(const Obstacle& o, F3 at, F3 p, F3* n) {
    const F3 A = v3(o.axis[0]), B = v3(o.axis[1]), C = v3(o.axis[2]), r = p - at;
    if (o.kind == OB_WALL) { *n = C; return dot(r, C); }
    if (o.kind == OB_POLE) { F3 q = r - B * dot(r, B); const float d = len(q); *n = d > 1e-6f ? q * (1 / d) : C; return d - o.half[0]; }
    if (o.kind == OB_BOX) {
        const float l[3] = {dot(r, A), dot(r, B), dot(r, C)}, d[3] = {std::fabs(l[0]) - o.half[0], std::fabs(l[1]) - o.half[1], std::fabs(l[2]) - o.half[2]}; const int k = d[0] > d[1] ? (d[0] > d[2] ? 0 : 2) : (d[1] > d[2] ? 1 : 2);
        *n = (k == 0 ? A : k == 1 ? B : C) * (l[k] < 0 ? -1.f : 1.f); return d[k];
    }
    float best = -1e9f; const F3 q{dot(r, A), dot(r, B), dot(r, C)}; const float s[3] = {q.x - o.box[0], q.y - o.box[1], q.z - o.box[2]}, e[3] = {std::fabs(s[0]) - o.box[3], std::fabs(s[1]) - o.box[4], std::fabs(s[2]) - o.box[5]}; const int a = e[0] > e[1] ? (e[0] > e[2] ? 0 : 2) : (e[1] > e[2] ? 1 : 2);
    if (e[a] > .06f) { *n = (a == 0 ? A : a == 1 ? B : C) * (s[a] < 0 ? -1.f : 1.f); return e[a]; }
    for (size_t k = 0; k + 3 < o.planes.size(); k += 4) { const float d = dot(q, v3(&o.planes[k])) - o.planes[k + 3]; if (d > best) { best = d; const float* f = &o.planes[k]; *n = A * f[0] + B * f[1] + C * f[2]; } }
    return best;
}
}  // namespace

namespace {
uint32_t stirred(uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return n; }
float unitOf(uint32_t n) { return float(stirred(n) & 0xffffffu) / 16777216.f; }
// smooth noise between -1 and 1 over cells of `size`, another one for every seed
float drift(const float x[3], float size, uint32_t seed) {
    int c[3]; float f[3]; for (int a = 0; a < 3; ++a) { const float q = x[a] / size + 64.f; c[a] = int(std::floor(q)); f[a] = q - float(c[a]); f[a] = f[a] * f[a] * (3 - 2 * f[a]); }
    float s = 0; for (int k = 0; k < 8; ++k) { const int i = k & 1, j = (k >> 1) & 1, l = k >> 2; s += (i ? f[0] : 1 - f[0]) * (j ? f[1] : 1 - f[1]) * (l ? f[2] : 1 - f[2]) * unitOf(seed + uint32_t(c[0] + i) * 73856093u + uint32_t(c[1] + j) * 19349663u + uint32_t(c[2] + l) * 83492791u); } return 2 * s - 1;
}
}  // namespace

// ---------------------------------------------------------------- one impact
constexpr float kSpring = .02f;      // a beam gives this part of its length before it stays bent
Crushed crush(CrushState& S, const Impact& hit) {
    Crushed out{}; if (!S.model) return out;
    const auto t0 = std::chrono::steady_clock::now(); const CrushModel& M = *S.model; const size_t N = M.solid, B = M.beams.size();
    const float dt = .0005f, idt = 1 / dt, drag = .5f;
    struct P4 { float x, y, z, w; }; std::vector<P4> x(N), v(N), was(N);
    const F3 V0 = v3(hit.velocity), W0 = v3(hit.spin), com = v3(M.com);
    for (size_t i = 0; i < N; ++i) { const F3 p = v3(&S.pos[3 * i]), u = V0 + cross(W0, p - com); x[i] = {p.x, p.y, p.z, 1 / M.nodes[i].mass}; v[i] = {u.x, u.y, u.z, 0}; }
    std::vector<float> made(B), yield(B), give1(B); for (size_t i = 0; i < B; ++i) made[i] = M.beams[i].yield;
    if (S.seed) { std::vector<float> k(N); const float lean = .07f * (2 * unitOf(S.seed + 3u) - 1); for (size_t i = 0; i < N; ++i) { const float* p = M.nodes[i].rest; k[i] = 1 + .17f * drift(p, .42f, S.seed) + .09f * drift(p, .19f, S.seed + 7u) + lean * std::clamp(p[0] * 1.6f, -1.f, 1.f); } for (size_t i = 0; i < B; ++i) made[i] *= .5f * (k[size_t(M.beams[i].a)] + k[size_t(M.beams[i].b)]); }      // spot welds, rust, the last repair: no two cars fold alike
    for (size_t i = 0; i < B; ++i) { yield[i] = made[i]; give1[i] = kSpring * M.beams[i].len / yield[i]; }      // give1: metres per newton before it bends
    std::vector<F3> at, vel, tang; std::vector<size_t> own; for (auto& o : hit.obstacles) { size_t k = at.size(); if (o.body >= 0) for (size_t e = 0; e < at.size(); ++e) if (hit.obstacles[e].body == o.body) { k = e; break; } own.push_back(k); at.push_back(v3(o.pos)); vel.push_back(v3(o.velocity)); }
    // which feelers are near, looked up now and then
    const std::vector<float> lengthWas = S.length; std::vector<int> near, hot; std::vector<float> slip(N, 0.f); std::vector<P4> give(N, P4{0, 0, 0, 0});
    auto place = [&](const CrushModel::Probe& p) { F3 q{0, 0, 0}; for (int k = 0; k < p.count; ++k) { const P4& n = x[size_t(p.node[k])]; q.x += p.w[k] * n.x; q.y += p.w[k] * n.y; q.z += p.w[k] * n.z; } return q; };
    auto rigidOf = [&](F3& c, F3& vc, F3& om) {      // the movement of the whole car: middle, speed, spin
        double m = 0, C[3] = {}, L[3] = {}, I[3][3] = {}, U[3] = {};
        for (size_t i = 0; i < N; ++i) { const double w = M.nodes[i].mass; m += w; C[0] += w * x[i].x; C[1] += w * x[i].y; C[2] += w * x[i].z; U[0] += w * v[i].x; U[1] += w * v[i].y; U[2] += w * v[i].z; }
        for (int a = 0; a < 3; ++a) { C[a] /= m; U[a] /= m; }
        for (size_t i = 0; i < N; ++i) { const double w = M.nodes[i].mass, r[3] = {x[i].x - C[0], x[i].y - C[1], x[i].z - C[2]}, u[3] = {v[i].x - U[0], v[i].y - U[1], v[i].z - U[2]}, r2 = r[0] * r[0] + r[1] * r[1] + r[2] * r[2]; for (int a = 0; a < 3; ++a) { L[a] += w * (r[(a + 1) % 3] * u[(a + 2) % 3] - r[(a + 2) % 3] * u[(a + 1) % 3]); for (int b = 0; b < 3; ++b) I[a][b] += w * ((a == b ? r2 : 0) - r[a] * r[b]); } }
        const double d = I[0][0] * (I[1][1] * I[2][2] - I[1][2] * I[2][1]) - I[0][1] * (I[1][0] * I[2][2] - I[1][2] * I[2][0]) + I[0][2] * (I[1][0] * I[2][1] - I[1][1] * I[2][0]);
        double w[3] = {}; for (int a = 0; a < 3 && std::fabs(d) > 1e-9; ++a) { double J[3][3]; std::memcpy(J, I, sizeof(J)); for (int b = 0; b < 3; ++b) J[b][a] = L[b]; w[a] = (J[0][0] * (J[1][1] * J[2][2] - J[1][2] * J[2][1]) - J[0][1] * (J[1][0] * J[2][2] - J[1][2] * J[2][0]) + J[0][2] * (J[1][0] * J[2][1] - J[1][1] * J[2][0])) / d; }
        c = {float(C[0]), float(C[1]), float(C[2])}; vc = {float(U[0]), float(U[1]), float(U[2])}; om = {float(w[0]), float(w[1]), float(w[2])};
    };
    // where the car itself is: the turn and shift that fit the parts that did not bend
    auto pose = [&](double R[3][3], double T[3]) {
        std::vector<float> w(N); for (size_t i = 0; i < N; ++i) w[i] = M.nodes[i].mass * std::min(1.f, M.nodes[i].strength / 6000.f);
        for (int round = 0; round < 7; ++round) {
            double m = 0, a[3] = {}, b[3] = {}, A[3][3] = {};
            for (size_t i = 0; i < N; ++i) { const double q = w[i]; m += q; const double c[3] = {x[i].x, x[i].y, x[i].z}; for (int k = 0; k < 3; ++k) { a[k] += q * M.nodes[i].rest[k]; b[k] += q * c[k]; } }
            for (int k = 0; k < 3; ++k) { a[k] /= m; b[k] /= m; }
            for (size_t i = 0; i < N; ++i) { const double c[3] = {x[i].x - b[0], x[i].y - b[1], x[i].z - b[2]}; for (int r = 0; r < 3; ++r) for (int k = 0; k < 3; ++k) A[r][k] += w[i] * c[r] * (M.nodes[i].rest[k] - a[k]); }
            turnOf(A, R); for (int k = 0; k < 3; ++k) T[k] = b[k] - (R[k][0] * a[0] + R[k][1] * a[1] + R[k][2] * a[2]);
            for (size_t i = 0; i < N; ++i) { const float* p = M.nodes[i].rest; double e = 0; const double c[3] = {x[i].x, x[i].y, x[i].z}; for (int k = 0; k < 3; ++k) { const double q = R[k][0] * p[0] + R[k][1] * p[1] + R[k][2] * p[2] + T[k] - c[k]; e += q * q; } w[i] = M.nodes[i].mass * std::min(1.f, M.nodes[i].strength / 6000.f) / float(1 + e / (.012 * .012)); }
        }
    };
    // afterwards the car stands on its wheels again, however its nose dived: no skin ends up below the road
    std::vector<float> lowest(M.nodes.size(), -1e9f); if (hit.ground) { constexpr int NZ = 48; const float z0 = M.origin[2] - .1f, dz = (M.cell * float(M.dim[2]) + .2f) / NZ; float ys[NZ]; std::fill(ys, ys + NZ, 9.f); for (auto& p : M.probes) { const int k = std::clamp(int((p.pos[2] - z0) / dz), 0, NZ - 1); for (int e = std::max(0, k - 1); e <= std::min(NZ - 1, k + 1); ++e) ys[e] = std::min(ys[e], p.pos[1]); }
        for (size_t i = 0; i < N; ++i) { const float y = M.nodes[i].rest[1], s = ys[std::clamp(int((M.nodes[i].rest[2] - z0) / dz), 0, NZ - 1)]; if (s < 8 && y < s + .55f) lowest[i] = y - std::max(0.f, s - .024f) - .8f * std::max(0.f, y - s - .20f); } }
    auto keep = [&](std::vector<float>& to, double R[3][3], double T[3]) { to.resize(3 * M.nodes.size()); for (size_t i = 0; i < N; ++i) { const double c[3] = {x[i].x - T[0], x[i].y - T[1], x[i].z - T[2]}; for (int k = 0; k < 3; ++k) to[3 * i + size_t(k)] = float(R[0][k] * c[0] + R[1][k] * c[1] + R[2][k] * c[2]); to[3 * i + 1] = std::max(to[3 * i + 1], lowest[i]); }
        for (size_t i = 0; i < M.rim.size(); ++i) for (size_t k = 0; k < 3; ++k) { float u = 0; for (int e = 0; e < 6; ++e) { const size_t q = size_t(M.rim[i].from[e]); u += M.rim[i].share[e] * (to[3 * q + k] - M.nodes[q].rest[k]); } to[3 * (N + i) + k] = M.nodes[N + i].rest[k] + u; } };
    auto shot = [&](float t) { double R[3][3], T[3]; pose(R, T); out.frames.emplace_back(); keep(out.frames.back(), R, T); out.frameTime.push_back(t); for (auto& r : R) for (double q : r) out.framePose.push_back(float(q)); for (double q : T) out.framePose.push_back(float(q)); };
    float fastest = 1; { const float r = .5f * M.cell * float(M.dim[2]); fastest += 1.6f * (len(V0) + r * len(W0)); for (auto& u : vel) fastest += 1.6f * len(u); }
    std::vector<F3> meetAt(at.size(), F3{0, 0, 0}), meetN = meetAt; std::vector<float> meetW(at.size(), 0.f); std::vector<int> fresh(at.size(), -1);      // where each obstacle was met last, and which way it pushed
    double spent = 0; F3 lastV = V0; float quiet = 0, time = 0; int step = 0, touchedEver = 0, settle = 0; const int total = std::max(1, int(hit.maxTime / dt)), every = hit.snapshots > 0 ? std::max(1, total / hit.snapshots) : 0;
    // Folding starts where the obstacle presses and eats its way in from there. What has no folded neighbour stands far more: in the
    // coarse lattice the weight of the far end would otherwise fold it at some weak place no real car has.
    std::vector<uint8_t> live(N, 0), firm(B, 1); for (size_t i = 0; i < B; ++i) { yield[i] *= 12; give1[i] *= .25f; }
    auto spread = [&] {
        for (size_t i = 0; i < N; ++i) if (slip[i] > .002f) live[i] = 1;
        for (size_t i = 0; i < B; ++i) if (firm[i]) { const auto& b = M.beams[i]; if (live[size_t(b.a)] || live[size_t(b.b)]) { firm[i] = 0; yield[i] = made[i]; give1[i] *= 4; } } else { const auto& b = M.beams[i]; if (live[size_t(b.a)] != live[size_t(b.b)] && std::fabs(S.length[i] - lengthWas[i]) > .05f * b.len) live[size_t(b.a)] = live[size_t(b.b)] = 1; }
    };
    F3 axes[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};      // of the car, turning with it
    std::vector<float> floor(N, -1e9f); for (size_t i = 0; i < N; ++i) if (hit.ground && M.nodes[i].rest[1] < .30f) floor[i] = std::min(.02f, M.nodes[i].rest[1]) - .004f;      // the road
    if (every) shot(0);
    for (step = 0; step < total + 80; ++step) {
        const bool rest = settle > 0;
        for (size_t i = 0; i < N; ++i) { was[i] = x[i]; x[i].x += dt * v[i].x; x[i].y += dt * v[i].y; x[i].z += dt * v[i].z; }
#ifdef VK_SSE
        // the same as beam() below, four at a time
        auto four = [&](size_t i) {
            const auto* b = &M.beams[i]; float *pa[4], *pb[4]; __m128 A[4], C2[4], A0[4], C0[4];
            for (int k = 0; k < 4; ++k) { pa[k] = &x[size_t(b[k].a)].x; pb[k] = &x[size_t(b[k].b)].x; A[k] = _mm_loadu_ps(pa[k]); C2[k] = _mm_loadu_ps(pb[k]); A0[k] = _mm_loadu_ps(&was[size_t(b[k].a)].x); C0[k] = _mm_loadu_ps(&was[size_t(b[k].b)].x); }
            _MM_TRANSPOSE4_PS(A[0], A[1], A[2], A[3]); _MM_TRANSPOSE4_PS(C2[0], C2[1], C2[2], C2[3]); _MM_TRANSPOSE4_PS(A0[0], A0[1], A0[2], A0[3]); _MM_TRANSPOSE4_PS(C0[0], C0[1], C0[2], C0[3]);
            auto V = [](float f) { return _mm_set1_ps(f); }; auto pick = [](__m128 m, __m128 t, __m128 f) { return _mm_or_ps(_mm_and_ps(m, t), _mm_andnot_ps(m, f)); };
            const __m128 dx = _mm_sub_ps(C2[0], A[0]), dy = _mm_sub_ps(C2[1], A[1]), dz = _mm_sub_ps(C2[2], A[2]), l = _mm_add_ps(_mm_sqrt_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(dx, dx), _mm_mul_ps(dy, dy)), _mm_mul_ps(dz, dz))), V(1e-9f));
            const __m128 L = _mm_loadu_ps(&S.length[i]), full = _mm_set_ps(b[3].len, b[2].len, b[1].len, b[0].len), y0 = _mm_loadu_ps(&yield[i]), soft = _mm_loadu_ps(&give1[i]), C = _mm_sub_ps(l, L), ratio = _mm_div_ps(L, full), shut = _mm_cmplt_ps(C, _mm_setzero_ps());
            const __m128 pk = _mm_mul_ps(_mm_max_ps(_mm_sub_ps(V(.46f), ratio), _mm_setzero_ps()), V(9.f)), press = _mm_mul_ps(_mm_mul_ps(y0, pick(_mm_cmpgt_ps(ratio, V(.97f)), V(1), V(.78f))), _mm_add_ps(V(1), _mm_mul_ps(pk, _mm_mul_ps(pk, pk)))), pull = _mm_mul_ps(y0, _mm_add_ps(V(1.15f), _mm_mul_ps(V(2.2f), _mm_max_ps(_mm_sub_ps(ratio, V(1)), _mm_setzero_ps())))), Y = pick(shut, press, pull);
            const __m128 ws = _mm_add_ps(A[3], C2[3]), vx = _mm_sub_ps(dx, _mm_sub_ps(C0[0], A0[0])), vy = _mm_sub_ps(dy, _mm_sub_ps(C0[1], A0[1])), vz = _mm_sub_ps(dz, _mm_sub_ps(C0[2], A0[2])), rate = _mm_div_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(dx, vx), _mm_mul_ps(dy, vy)), _mm_mul_ps(dz, vz)), l);
            __m128 f = _mm_div_ps(_mm_sub_ps(_mm_setzero_ps(), _mm_add_ps(C, _mm_mul_ps(V(drag), rate))), _mm_add_ps(_mm_mul_ps(V(1 + drag), ws), _mm_mul_ps(V(idt * idt), soft))); const __m128 top = _mm_mul_ps(Y, V(dt * dt)), neg = _mm_sub_ps(_mm_setzero_ps(), top);
            const __m128 gives = _mm_and_ps(_mm_or_ps(_mm_cmpgt_ps(f, top), _mm_cmplt_ps(f, neg)), _mm_or_ps(_mm_cmpge_ps(C, _mm_setzero_ps()), _mm_cmpge_ps(ratio, V(.24f)))); f = pick(gives, _mm_min_ps(top, _mm_max_ps(neg, f)), f);
            const __m128 g = _mm_div_ps(f, l), ga = _mm_mul_ps(A[3], g), gb = _mm_mul_ps(C2[3], g);
            A[0] = _mm_sub_ps(A[0], _mm_mul_ps(ga, dx)); A[1] = _mm_sub_ps(A[1], _mm_mul_ps(ga, dy)); A[2] = _mm_sub_ps(A[2], _mm_mul_ps(ga, dz)); C2[0] = _mm_add_ps(C2[0], _mm_mul_ps(gb, dx)); C2[1] = _mm_add_ps(C2[1], _mm_mul_ps(gb, dy)); C2[2] = _mm_add_ps(C2[2], _mm_mul_ps(gb, dz));
            _MM_TRANSPOSE4_PS(A[0], A[1], A[2], A[3]); _MM_TRANSPOSE4_PS(C2[0], C2[1], C2[2], C2[3]); for (int k = 0; k < 4; ++k) { _mm_storeu_ps(pa[k], A[k]); _mm_storeu_ps(pb[k], C2[k]); }
            if (_mm_movemask_ps(gives)) {
                const __m128 set = _mm_add_ps(_mm_add_ps(l, _mm_mul_ps(f, ws)), _mm_mul_ps(pick(shut, Y, _mm_sub_ps(_mm_setzero_ps(), Y)), soft)), stay = _mm_and_ps(gives, pick(shut, _mm_cmplt_ps(set, L), _mm_cmpgt_ps(set, L))), to = _mm_min_ps(_mm_max_ps(set, _mm_mul_ps(V(.23f), full)), _mm_mul_ps(V(2.2f), full)), now = pick(stay, to, L), d = _mm_sub_ps(L, now), w = _mm_mul_ps(Y, _mm_max_ps(d, _mm_sub_ps(_mm_setzero_ps(), d)));
                _mm_storeu_ps(&S.length[i], now); float e[4]; _mm_storeu_ps(e, w); spent += double(e[0]) + e[1] + e[2] + e[3];
            }
        };
#endif
        // beams: pushed towards their length with at most the force they stand; what is left over bends them for good
        auto beam = [&](size_t i) {
            const auto& b = M.beams[i]; P4 &p = x[size_t(b.a)], &q = x[size_t(b.b)]; const float dx = q.x - p.x, dy = q.y - p.y, dz = q.z - p.z, l = std::sqrt(dx * dx + dy * dy + dz * dz) + 1e-9f; float& L = S.length[i]; const float C = l - L, ratio = L / b.len;
            // sheet folds at three quarters of its first resistance, then packs solid; pulled, it hardens slowly
            float Y = yield[i]; if (C < 0) { Y *= ratio > .97f ? 1.f : .78f; if (ratio < .46f) { const float s = (.46f - ratio) * 9.f; Y *= 1 + s * s * s; } } else Y *= 1.15f + 2.2f * std::max(0.f, ratio - 1);
            const float soft = give1[i], a = idt * idt * soft, ws = p.w + q.w; const P4 &p0 = was[size_t(b.a)], &q0 = was[size_t(b.b)];
            const float rate = (dx * (dx - q0.x + p0.x) + dy * (dy - q0.y + p0.y) + dz * (dz - q0.z + p0.z)) / l;      // metal also resists the speed of bending: this keeps packed places quiet
            float f = -(C + drag * rate) / ((1 + drag) * ws + a); const float top = Y * dt * dt;
            const bool gives = std::fabs(f) > top && !(C < 0 && ratio < .24f);      // packed solid: nothing gives any more
             if (gives) f = f > 0 ? top : -top;
            const float g = f / l; p.x -= p.w * g * dx; p.y -= p.w * g * dy; p.z -= p.w * g * dz; q.x += q.w * g * dx; q.y += q.w * g * dy; q.z += q.w * g * dz;
            if (gives) { const float now = l + f * ws, set = now + (C < 0 ? Y : -Y) * soft; if (C < 0 ? set < L : set > L) { const float to = std::clamp(set, .23f * b.len, 2.2f * b.len); spent += double(Y) * std::fabs(L - to); L = to; } }
        };
        const int G = int(M.group.size()) - 1;
        for (int g = 0; g < G; ++g) {
            const size_t from = M.group[size_t(step & 1 ? G - 1 - g : g)], to = M.group[size_t(step & 1 ? G - g : g + 1)]; size_t i = from;
#ifdef VK_SSE
            for (; i + 4 <= to; i += 4) four(i);
#endif
            for (; i < to; ++i) beam(i);
        }
        // layers keep their order: metal folds up against metal, it does not pass through it (the first six groups run along the three axes)
        if (!rest) for (int g = 0; g < 6; ++g) { const F3 e = axes[g / 2]; for (size_t i = M.group[size_t(g)]; i < M.group[size_t(g + 1)]; ++i) if (!firm[i]) { const auto& b = M.beams[i]; P4 &p = x[size_t(b.a)], &q = x[size_t(b.b)]; const float d = (q.x - p.x) * e.x + (q.y - p.y) * e.y + (q.z - p.z) * e.z, least = .17f * b.len; if (d >= least) continue; const float c = (least - d) / (p.w + q.w), cp = c * p.w, cq = c * q.w; p.x -= cp * e.x; p.y -= cp * e.y; p.z -= cp * e.z; q.x += cq * e.x; q.y += cq * e.y; q.z += cq * e.z; } }
        if (!rest) {
            if (step % 6 == 0) spread();
            if (step % 8 == 0) {
                near.clear(); const float reach = .03f + 9 * dt * (len(V0) + 3 * len(W0) + 5);
                for (size_t i = 0; i < M.probes.size(); ++i) { const F3 q = place(M.probes[i]); for (size_t k = 0; k < at.size(); ++k) { F3 n; if (outside(hit.obstacles[k], at[k], q, &n) < reach + dt * 9 * len(vel[own[k]])) { near.push_back(int(i)); break; } } }
            }
            int touching = 0;
            // the push of every feeler is shared out over the nodes that hold it and averaged there: a node never overshoots
            for (size_t k = 0; k < at.size(); ++k) at[k] = at[k] + vel[own[k]] * dt;
            for (int pass = 0; pass < 3; ++pass) for (size_t k = 0; k < at.size(); ++k) {
                const Obstacle& o = hit.obstacles[k]; hot.clear();
                for (int id : near) {
                    const auto& p = M.probes[size_t(id)]; const F3 q = place(p); F3 n; const float d = outside(o, at[k], q, &n); if (d >= 0) continue; ++touching; if (fresh[k] != step) { fresh[k] = step; meetAt[k] = meetN[k] = {0, 0, 0}; meetW[k] = 0; } meetAt[k] = meetAt[k] + q * -d; meetN[k] = meetN[k] + n * -d; meetW[k] -= d;
                    F3 old{0, 0, 0}; for (int e = 0; e < p.count; ++e) { const P4& u = was[size_t(p.node[e])]; old.x += p.w[e] * u.x; old.y += p.w[e] * u.y; old.z += p.w[e] * u.z; }
                    F3 fix = n * -d; const F3 go = q - old - vel[own[k]] * dt, slide = go - n * dot(go, n); const float sl = len(slide), grip = std::min(sl, o.friction * -d); if (sl > 1e-9f) fix = fix - slide * (grip / sl);
                    for (int e = 0; e < p.count; ++e) { const size_t i = size_t(p.node[e]); P4& g = give[i]; if (g.w == 0) hot.push_back(int(i)); g.x += p.w[e] * fix.x; g.y += p.w[e] * fix.y; g.z += p.w[e] * fix.z; g.w += p.w[e]; slip[i] += p.w[e] * std::min(.02f, sl + .35f * -d); }
                }
                F3 push{0, 0, 0}; float held = 0; const float oi = o.mass > 0 ? 1 / o.mass : 0; for (int i : hot) held += M.nodes[size_t(i)].mass;
                const float mine = 1 / (1 + oi * held);
                for (int i : hot) { P4 &g = give[size_t(i)], &u = x[size_t(i)]; const float s = mine / (g.w + .12f), w = M.nodes[size_t(i)].mass; u.x += s * g.x; u.y += s * g.y; u.z += s * g.z; push = push - F3{g.x, g.y, g.z} * (s * w); g = {0, 0, 0, 0}; }
                if (o.mass > 0) { vel[own[k]] = vel[own[k]] + push * (oi * idt); for (size_t e = 0; e < at.size(); ++e) if (own[e] == own[k]) at[e] = at[e] + push * oi; }
            }
            if (touching) { ++touchedEver; quiet = 0; out.duration = time + dt; } else if (touchedEver) quiet += dt;
        }
        for (size_t i = 0; i < N; ++i) if (x[i].y < floor[i]) x[i].y = floor[i];
        for (size_t i = 0; i < N; ++i) {
            F3 u{(x[i].x - was[i].x) * idt, (x[i].y - was[i].y) * idt, (x[i].z - was[i].z) * idt}; const float q = dot(u, u);
            if (q > fastest * fastest) u = u * (fastest / std::sqrt(q));      // a light node squeezed out between two heavy ones does not shoot off
            v[i].x = u.x; v[i].y = u.y; v[i].z = u.z;
        }
        time += dt;
        if (every && !rest && (step + 1) % every == 0) shot(time);
        if (step % 10 == 9 || rest) {
            F3 c, vc, om; rigidOf(c, vc, om); for (F3& e : axes) e = unit(e + cross(om, e) * (dt * (rest ? 1.f : 10.f))); if (!rest && step % 10 == 9) { out.peakG = std::max(out.peakG, len(vc - lastV) / (10 * dt * 9.81f)); lastV = vc; }
            // ringing dies out: every node leans towards the movement of the whole car
            const float damp = rest ? .22f : .012f; 
            for (size_t i = 0; i < N; ++i) { const F3 u = vc + cross(om, F3{x[i].x, x[i].y, x[i].z} - c), e{u.x - v[i].x, u.y - v[i].y, u.z - v[i].z}; v[i].x += damp * e.x; v[i].y += damp * e.y; v[i].z += damp * e.z; }
            bool over = touchedEver && quiet > .008f;
            if (over && quiet < .045f) for (size_t k = 0; k < at.size() && over; ++k) if (fresh[k] >= 0 && meetW[k] > 0) { const F3 n = unit(meetN[k]), u = vc + cross(om, meetAt[k] * (1 / meetW[k]) - c); if (dot(u - vel[own[k]], n) < -1.f) over = false; }      // a corner that broke through into a wheel arch touches nothing for a moment and still comes on
            if (touchedEver && !over && quiet <= 0 && step > 20) { over = true; for (size_t k = 0; k < at.size() && over; ++k) { F3 n, u = vc; if (fresh[k] >= 0 && meetW[k] > 0) { n = unit(meetN[k]); u = u + cross(om, meetAt[k] * (1 / meetW[k]) - c); } else outside(hit.obstacles[k], at[k], c, &n); if (dot(u - vel[own[k]], n) < -.35f) over = false; } }      // it stands still or moves away
            if (!rest && (over || step + 1 >= total || (!touchedEver && time > .08f))) {
                settle = 1;
                // whatever did not fold springs back
                for (size_t i = 0; i < B; ++i) if (firm[i]) { S.length[i] = lengthWas[i]; yield[i] *= 10; }
            }
            if (rest && ++settle > 60) { for (int a = 0; a < 3; ++a) { out.velocity[a] = (&vc.x)[a]; out.spin[a] = (&om.x)[a]; } break; }
        }
    }
    // The parts nothing folded in are still what they were: each such part is put back in one piece, the biggest of them is the car's own
    // frame, and the small rest of give and spring that is left over is handed on into the folded metal beside it.
    const std::vector<float> before = S.pos; double R[3][3], T[3]; pose(R, T);
    {
        std::vector<int> up(N); for (size_t i = 0; i < N; ++i) up[i] = int(i); auto top = [&](int a) { while (up[size_t(a)] != a) a = up[size_t(a)] = up[size_t(up[size_t(a)])]; return a; };
        for (size_t i = 0; i < B; ++i) if (firm[i]) { const int a = top(M.beams[i].a), b = top(M.beams[i].b); if (a != b) up[size_t(std::max(a, b))] = std::min(a, b); }
        std::vector<int> count(N, 0); for (size_t i = 0; i < N; ++i) if (!live[i]) ++count[size_t(top(int(i)))]; const int big = int(std::max_element(count.begin(), count.end()) - count.begin());
        auto fitTo = [&](int g, double Q[3][3], double t[3]) {      // before -> now, of one part
            double m = 0, a[3] = {}, b[3] = {}, A[3][3] = {}; for (int pass = 0; pass < 2; ++pass) for (size_t i = 0; i < N; ++i) if (!live[i] && top(int(i)) == g) { const double w = M.nodes[i].mass, c[3] = {x[i].x, x[i].y, x[i].z}; const float* p = &before[3 * i]; if (!pass) { m += w; for (int k = 0; k < 3; ++k) { a[k] += w * p[k]; b[k] += w * c[k]; } } else for (int r = 0; r < 3; ++r) for (int k = 0; k < 3; ++k) A[r][k] += w * (c[r] - b[r] / m) * (p[k] - a[k] / m); }
            turnOf(A, Q); for (int k = 0; k < 3; ++k) t[k] = b[k] / m - (Q[k][0] * a[0] + Q[k][1] * a[1] + Q[k][2] * a[2]) / m;
        };
        if (count[size_t(big)] > int(N / 8)) fitTo(big, R, T);
        keep(S.pos, R, T); std::vector<F3> fix(N, F3{0, 0, 0}), sum(N); std::vector<uint8_t> set(N, 0); std::vector<int> num(N);
        for (size_t g = 0; g < N; ++g) if (count[g] >= 40) {
            double Q[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, t[3] = {0, 0, 0}; if (int(g) != big) { double q[3][3], u[3]; fitTo(int(g), q, u); for (int r = 0; r < 3; ++r) { t[r] = 0; for (int k = 0; k < 3; ++k) { t[r] += R[k][r] * (u[k] - T[k]); Q[r][k] = 0; for (int e = 0; e < 3; ++e) Q[r][k] += R[e][r] * q[e][k]; } } }
            for (size_t i = 0; i < N; ++i) if (!live[i] && top(int(i)) == int(g)) { const float* p = &before[3 * i]; const F3 to{float(Q[0][0] * p[0] + Q[0][1] * p[1] + Q[0][2] * p[2] + t[0]), float(Q[1][0] * p[0] + Q[1][1] * p[1] + Q[1][2] * p[2] + t[1]), float(Q[2][0] * p[0] + Q[2][1] * p[1] + Q[2][2] * p[2] + t[2])}; fix[i] = (int(g) == big ? v3(p) : to) - v3(&S.pos[3 * i]); set[i] = 1; }
        }
        for (int round = 0; round < 9; ++round) { std::fill(sum.begin(), sum.end(), F3{0, 0, 0}); std::fill(num.begin(), num.end(), 0); for (auto& b : M.beams) { const size_t p = size_t(b.a), q = size_t(b.b); if (!set[p]) { sum[p] = sum[p] + fix[q]; ++num[p]; } if (!set[q]) { sum[q] = sum[q] + fix[p]; ++num[q]; } } for (size_t i = 0; i < N; ++i) if (!set[i] && num[i]) fix[i] = sum[i] * (.96f / float(num[i])); }
        for (size_t i = 0; i < N; ++i) { x[i].x = S.pos[3 * i] + fix[i].x; x[i].y = S.pos[3 * i + 1] + fix[i].y; x[i].z = S.pos[3 * i + 2] + fix[i].z; } double I[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, O[3] = {0, 0, 0}; keep(S.pos, I, O);
        if (every) { out.frames.push_back(S.pos); out.frameTime.push_back(time); for (auto& r : R) for (double q : r) out.framePose.push_back(float(q)); for (double q : T) out.framePose.push_back(float(q)); }
    }
    for (size_t i = 0; i < N; ++i) { S.scrape[i] += slip[i]; out.depth = std::max(out.depth, len(v3(&S.pos[3 * i]) - v3(&before[3 * i])) * (M.nodes[i].inside > .35f)); }
    for (size_t i = 0; i < M.rim.size(); ++i) { float u = 0; for (int e = 0; e < 6; ++e) u += M.rim[i].share[e] * S.scrape[size_t(M.rim[i].from[e])]; S.scrape[N + i] = u; }
    // what the car took up is what is missing from the movement; the sum over the beams (spent) also holds what they passed back and forth
    { double k0 = 0, k1 = 0; for (size_t i = 0; i < N; ++i) { const F3 u = V0 + cross(W0, v3(&before[3 * i]) - com), w{v[i].x, v[i].y, v[i].z}; k0 += .5 * M.nodes[i].mass * dot(u, u); k1 += .5 * M.nodes[i].mass * dot(w, w); } for (size_t k = 0; k < vel.size(); ++k) { const auto& o = hit.obstacles[k]; k0 += .5 * o.mass * dot(v3(o.velocity), v3(o.velocity)); k1 += .5 * o.mass * dot(vel[k], vel[k]); } spent = std::min(spent, std::max(0., k0 - k1)); }
    out.energy = float(spent); S.energy += spent; ++S.hits; out.steps = step; out.ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return out;
}

// ---------------------------------------------------------------- the damage as a map
void CrushField::begin(uint32_t seed) { if (seed) { for (uint32_t a = 0; a < 3; ++a) phase[a] = 6.f * unitOf(seed + 17u * a + 5u) - 3.f; phase[3] = .84f + .34f * unitOf(seed + 91u); } }
CrushField::CrushField(const CrushState& s) : keep(s.model), m(s.model.get()) { begin(s.seed); prepare(s.pos); for (size_t i = 0; i < n.size(); ++i) n[i].scrape = s.scrape[i]; }
CrushField::CrushField(const CrushModel& M, const std::vector<float>& pos, const std::vector<float>& scrape, uint32_t seed) : m(&M) { begin(seed); prepare(pos); for (size_t i = 0; i < n.size() && i < scrape.size(); ++i) n[i].scrape = scrape[i]; }
void CrushField::prepare(const std::vector<float>& pos) {
    const auto& M = *m; const size_t N = M.nodes.size(); n.assign(N, Bend{}); moved.assign(N, 0);
    auto id = [&](const CrushModel::Node& a, int i, int j, int k) { const int c[3] = {a.i + i, a.j + j, a.k + k}; for (int e = 0; e < 3; ++e) if (c[e] < 0 || c[e] >= M.dim[e]) return -1; return M.nodeAt[size_t(c[0] + M.dim[0] * (c[1] + M.dim[1] * c[2]))]; };
    std::vector<std::array<int, 6>> by(N); for (size_t q = 0; q < N; ++q) for (int c = 0; c < 3; ++c) for (int d = 0; d < 2; ++d) by[q][size_t(2 * c + d)] = id(M.nodes[q], c == 0 ? 2 * d - 1 : 0, c == 1 ? 2 * d - 1 : 0, c == 2 ? 2 * d - 1 : 0);
    std::vector<F3> u(N), w(N); for (size_t q = 0; q < N; ++q) u[q] = v3(&pos[3 * q]) - v3(M.nodes[q].rest);
    // stretch of the lattice at a node: what was a unit cube is now F
    auto gradient = [&](size_t q, double F[3][3]) {
        for (int c = 0; c < 3; ++c) { int p = by[q][size_t(2 * c + 1)], r = by[q][size_t(2 * c)]; if (p >= int(M.solid)) p = -1; if (r >= int(M.solid)) r = -1; const F3 a = u[size_t(p < 0 ? int(q) : p)], b = u[size_t(r < 0 ? int(q) : r)]; const double d = M.cell * ((p >= 0) + (r >= 0)); const double g[3] = {double(a.x) - b.x, double(a.y) - b.y, double(a.z) - b.z}; for (int e = 0; e < 3; ++e) F[e][c] = (e == c) + (d > 0 ? g[e] / d : 0); }
    };
    std::vector<float> bent(N); const size_t NS = M.solid; auto toRim = [&](std::vector<float>& a) { for (size_t i = 0; i < M.rim.size(); ++i) { float t = 0; for (int e = 0; e < 6; ++e) t += M.rim[i].share[e] * a[size_t(M.rim[i].from[e])]; a[NS + i] = t; } };      // the rim only repeats what the metal beside it does
    auto strain = [&](size_t q, double w3[3], double V[3][3]) { double F[3][3], C[3][3]; gradient(q, F); for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) C[i][j] = F[0][i] * F[0][j] + F[1][i] * F[1][j] + F[2][i] * F[2][j]; eigen(C, w3, V); };
    for (size_t q = 0; q < NS; ++q) { double e[3], V[3][3]; strain(q, e, V); bent[q] = float(std::max(std::fabs(std::sqrt(std::max(0., e[0])) - 1), std::fabs(std::sqrt(e[2]) - 1))); }
    toRim(bent);
    // What only sprang is evened out, so that sheet nobody touched keeps its reflections; what folded stays as it is.
    std::vector<float> hold(N); for (size_t q = 0; q < N; ++q) { float s = bent[q]; for (int p : by[q]) if (p >= 0) s = std::max(s, .8f * bent[size_t(p)]); hold[q] = smooth(.02f, .09f, s); }
    for (int round = 0; round < 24; ++round) {
        for (size_t q = 0; q < N; ++q) { F3 s{0, 0, 0}; float k = 0; for (int p : by[q]) if (p >= 0) { s = s + u[size_t(p)]; k += 1; } const float g = round < 3 ? .55f : .7f * (1 - hold[q]); w[q] = k > 0 ? u[q] * (1 - g) + s * (g / k) : u[q]; }
        u.swap(w);
    }
    // The biggest part of the car that is still in shape is what everything else is measured from: it has not moved at all.
    {
        std::vector<int> group(N, -1), todo; int best = -1; size_t most = 0; for (size_t q = 0; q < N; ++q) if (group[q] < 0 && hold[q] < .35f) { const int g = int(q); size_t count = 0; todo.assign(1, g); group[q] = g; while (!todo.empty()) { const size_t a = size_t(todo.back()); todo.pop_back(); count += M.nodes[a].inside > .5f; for (int p : by[a]) if (p >= 0 && group[size_t(p)] < 0 && hold[size_t(p)] < .35f) { group[size_t(p)] = g; todo.push_back(p); } } if (count > most) { most = count; best = g; } }
        std::vector<int> far(N, 0); std::vector<int> ring; for (size_t q = 0; q < N; ++q) if (group[q] != best || best < 0) { far[q] = 1; ring.push_back(int(q)); } for (int d = 2; d < 6; ++d) { std::vector<int> next; for (int a : ring) for (int p : by[size_t(a)]) if (p >= 0 && !far[size_t(p)]) { far[size_t(p)] = d; next.push_back(p); } ring.swap(next); }
        for (size_t q = 0; q < N; ++q) { const float l = len(u[q]), near = far[q] == 0 ? 0 : 1 - smooth(1, 6, float(far[q])); u[q] = u[q] * (group[q] == best ? near : std::max(hold[q], smooth(.0015f, .008f, l))); }
    }
    std::vector<float> raw(N, 0.f); for (size_t q = 0; q < N; ++q) { n[q].u[0] = u[q].x; n[q].u[1] = u[q].y; n[q].u[2] = u[q].z; }
    for (size_t q = 0; q < NS; ++q) {
        double e[3], V[3][3]; strain(q, e, V); const float s = float(std::sqrt(std::max(.02, e[0]))), sq = std::max(0.f, 1 - s);
        n[q].squeeze = sq; for (int c = 0; c < 3; ++c) n[q].dir[c] = float(V[c][0] * V[c][0]);
        // a sheet that gets shorter keeps its length by standing up in folds; the first percents only make it bulge
        const float t = std::clamp(1 - sq * smooth(.03f, .12f, sq), .3f, 1.f); raw[q] = .25f * kFold * t * std::sqrt(1 / (t * t) - 1);
    }
    toRim(raw); for (size_t i = 0; i < M.rim.size(); ++i) { Bend& b = n[NS + i]; for (int e = 0; e < 6; ++e) { const Bend& a = n[size_t(M.rim[i].from[e])]; const float w = M.rim[i].share[e]; b.squeeze += w * a.squeeze; for (int c = 0; c < 3; ++c) b.dir[c] += w * a.dir[c]; } }
    for (size_t q = 0; q < N; ++q) { float s = 3 * raw[q], k = 3; for (int p : by[q]) if (p >= 0) { s += raw[size_t(p)]; k += 1; } n[q].fold = s / k; }
    for (size_t q = 0; q < N; ++q) moved[q] = n[q].u[0] * n[q].u[0] + n[q].u[1] * n[q].u[1] + n[q].u[2] * n[q].u[2] > 1e-7f || n[q].fold > 2e-4f;
    quiet.assign(M.nodeAt.size(), 1); for (size_t q = 0; q < N; ++q) if (moved[q] || n[q].squeeze > .002f) { const auto& a = M.nodes[q]; for (int k = -1; k <= 1; ++k) for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) { const int x = a.i + i, y = a.j + j, z = a.k + k; if (x >= 0 && y >= 0 && z >= 0 && x < M.dim[0] && y < M.dim[1] && z < M.dim[2]) quiet[size_t(x + M.dim[0] * (y + M.dim[1] * z))] = 0; } }
}

namespace {
// Folds of a pressed sheet: two waves crossing at an angle leave the diamonds of a crumpled tin; the edges are sharp, not wavy.
float edge(float p) { return std::asin(.988f * std::sin(p)) * (1 / 1.4157f); }
float wander(const float* x) { return std::sin(5.1f * x[0] + 2.3f * x[1] + 1.7f) + std::sin(3.7f * x[2] - 4.3f * x[1] + .6f) + std::sin(6.3f * x[1] + 2.9f * x[0] - 3.1f * x[2]); }
float folds(const float* at, const float* phase, const float* dir, float* crest) {
    static const float K[3][2][3] = {{{1, .42f, .33f}, {1, -.35f, -.44f}}, {{.40f, 1, .36f}, {-.33f, 1, -.46f}}, {{.36f, .45f, 1}, {-.42f, -.34f, 1}}};
    const float x[3] = {at[0] + phase[0], at[1] + phase[1], at[2] + phase[2]}, s = wander(x), w0 = 6.2831853f / kFold * phase[3]; float h = 0, c = 0;
    for (int a = 0; a < 3; ++a) if (dir[a] > .02f) { float q[2]; for (int k = 0; k < 2; ++k) q[k] = K[a][k][0] * x[0] + K[a][k][1] * x[1] + K[a][k][2] * x[2]; h += dir[a] * (.52f * edge(w0 * q[0] + .9f * s) + .40f * edge(.86f * w0 * q[1] - 1.1f * s + 2.1f) + .17f * edge(2.3f * w0 * q[0] + 1.7f * s)); c += dir[a] * std::max(smooth(.93f, .999f, std::fabs(std::sin(w0 * q[0] + .9f * s))), .9f * smooth(.93f, .999f, std::fabs(std::sin(.86f * w0 * q[1] - 1.1f * s + 2.1f)))); }
    // not every fold is as high as the next one
    const float k = std::clamp(.72f + .50f * std::sin(1.15f * s + 5.f * phase[1] + 2.1f * x[1]), .18f, 1.15f); *crest = c * std::min(1.f, .3f + .8f * k); return h * k;
}
}  // namespace

CrushPoint CrushField::at(const float x[3], float amount) const {
    CrushPoint o{}; int c0[3]; for (int a = 0; a < 3; ++a) c0[a] = std::clamp(int(std::floor((x[a] - m->origin[a]) / m->cell + .5f)), 1, m->dim[a] - 2);
    const size_t here = size_t(c0[0] + m->dim[0] * (c0[1] + m->dim[1] * c0[2])); if (quiet[here] && m->nodeAt[here] >= 0) { std::memcpy(o.pos, x, 12); return o; }
    int id[27]; float w[27]; m->weights(x, id, w); float u[3] = {}, dir[3] = {}, out[3] = {}, in = 0;
    for (int k = 0; k < 27; ++k) { const Bend& b = n[size_t(id[k])]; const auto& a = m->nodes[size_t(id[k])]; for (int c = 0; c < 3; ++c) { u[c] += w[k] * b.u[c]; dir[c] += w[k] * b.dir[c]; out[c] += w[k] * a.out[c]; } o.fold += w[k] * b.fold; o.squeeze += w[k] * b.squeeze; o.scrape += w[k] * b.scrape; in += w[k] * a.inside; }
    float h = 0;
    if (amount > 0 && o.fold > 1e-5f) { h = amount * o.fold * (1 - smooth(.72f, .97f, in)) * (folds(x, phase, dir, &o.crest) + .15f); o.crest *= smooth(.004f, .016f, o.fold); const float l = std::sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]); h /= std::max(l, .5f); }
    for (int c = 0; c < 3; ++c) { o.pos[c] = x[c] + u[c] + h * out[c]; o.out[c] = out[c]; }
    return o;
}
void CrushField::move(const float x[3], const float nr[3], float outPos[3], float outNrm[3], float amount) const {
    // the normal follows two short steps in the surface
    const F3 N = unit(v3(nr)), a = unit(std::fabs(N.y) < .8f ? cross(N, F3{0, 1, 0}) : cross(N, F3{1, 0, 0})), b = cross(N, a); const float e = .003f;
    const CrushPoint p = at(x, amount); std::memcpy(outPos, p.pos, 12); F3 q[4];
    for (int k = 0; k < 4; ++k) { const F3 r = v3(x) + (k < 2 ? a : b) * (k & 1 ? -e : e); const float y[3] = {r.x, r.y, r.z}; q[k] = v3(at(y, amount).pos); }
    F3 r = cross(q[0] - q[1], q[2] - q[3]); const float l = len(r); if (l > 1e-12f) r = r * (1 / l); else r = N; outNrm[0] = r.x; outNrm[1] = r.y; outNrm[2] = r.z;
}
bool CrushField::touched(const float lo[3], const float hi[3]) const {
    int a[3], b[3]; for (int c = 0; c < 3; ++c) { a[c] = std::clamp(int(std::floor((lo[c] - m->origin[c]) / m->cell)) - 1, 0, m->dim[c] - 1); b[c] = std::clamp(int(std::ceil((hi[c] - m->origin[c]) / m->cell)) + 1, 0, m->dim[c] - 1); }
    for (int k = a[2]; k <= b[2]; ++k) for (int j = a[1]; j <= b[1]; ++j) for (int i = a[0]; i <= b[0]; ++i) { const int id = m->nodeAt[size_t(i + m->dim[0] * (j + m->dim[1] * k))]; if (id >= 0 && moved[size_t(id)]) return true; }
    return false;
}
void CrushField::rigid(const float c[3], float radius, float R[9], float t[3]) const {
    double A[3][3] = {}, mid[3] = {}, q[3][3]; F3 p[27], d[27]; int k = 0;
    for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) for (int l = -1; l <= 1; ++l, ++k) { d[k] = F3{float(i), float(j), float(l)} * (.62f * radius); const float x[3] = {c[0] + d[k].x, c[1] + d[k].y, c[2] + d[k].z}; p[k] = v3(at(x, 0).pos); mid[0] += p[k].x / 27.0; mid[1] += p[k].y / 27.0; mid[2] += p[k].z / 27.0; }
    for (k = 0; k < 27; ++k) { const double a[3] = {p[k].x - mid[0], p[k].y - mid[1], p[k].z - mid[2]}, b[3] = {d[k].x, d[k].y, d[k].z}; for (int r = 0; r < 3; ++r) for (int s = 0; s < 3; ++s) A[r][s] += a[r] * b[s]; }
    turnOf(A, q); for (int r = 0; r < 3; ++r) { for (int s = 0; s < 3; ++s) R[3 * r + s] = float(q[r][s]); t[r] = float(mid[r] - c[r]); }
}
void CrushField::texture(std::vector<float>& rgba, int size[3], float origin[3], float* cell) const {
    const size_t total = m->nodeAt.size(); rgba.assign(4 * total, 0); for (int c = 0; c < 3; ++c) { size[c] = m->dim[c]; origin[c] = m->origin[c]; } *cell = m->cell;
    for (size_t i = 0; i < total; ++i) if (m->nodeAt[i] >= 0) { const Bend& b = n[size_t(m->nodeAt[i])]; for (size_t c = 0; c < 3; ++c) rgba[4 * i + c] = b.u[c]; rgba[4 * i + 3] = b.fold; }
}
}  // namespace vg
