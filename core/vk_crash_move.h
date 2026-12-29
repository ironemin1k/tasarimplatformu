// vk_crash_move.h - inside the module: how the pieces of a wrecked car move. Used by vk_crash.cpp (what breaks) and vk_wreck.cpp (meshes).
#pragma once
#include "vk_crash.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>
#include <unordered_map>

namespace vg {
namespace wreck {
inline bool starts(const std::string& s, const char* p) { return s.compare(0, std::strlen(p), p) == 0; }
struct F3 { float x, y, z; };
inline F3 operator+(F3 a, F3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline F3 operator-(F3 a, F3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline F3 operator*(F3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(F3 a, F3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline F3 cross(F3 a, F3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(F3 a) { return std::sqrt(dot(a, a)); }
inline F3 unit(F3 a) { const float l = len(a); return l > 1e-12f ? a * (1 / l) : F3{0, 1, 0}; }
inline F3 v3(const float* p) { return {p[0], p[1], p[2]}; }
inline void put(float* o, F3 a) { o[0] = a.x; o[1] = a.y; o[2] = a.z; }
inline float smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
inline uint32_t mixed(uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return n; }
struct Dice { uint32_t s; float operator()() { s = mixed(s + 0x9e3779b9u); return float(s & 0xffffff) / 16777216.f; } float operator()(float a, float b) { return a + (b - a) * (*this)(); } };

struct Rigid {      // x' = R x + t
    float R[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; F3 t{0, 0, 0};
    F3 turn(F3 p) const { return {R[0] * p.x + R[1] * p.y + R[2] * p.z, R[3] * p.x + R[4] * p.y + R[5] * p.z, R[6] * p.x + R[7] * p.y + R[8] * p.z}; }
    F3 operator()(F3 p) const { return turn(p) + t; }
};
inline Rigid about(F3 c, F3 axis, float angle, F3 shift = {0, 0, 0}) {
    axis = unit(axis); const float s = std::sin(angle), k = std::cos(angle), o = 1 - k; Rigid r; const float a[9] = {k + axis.x * axis.x * o, axis.x * axis.y * o - axis.z * s, axis.x * axis.z * o + axis.y * s, axis.y * axis.x * o + axis.z * s, k + axis.y * axis.y * o, axis.y * axis.z * o - axis.x * s, axis.z * axis.x * o - axis.y * s, axis.z * axis.y * o + axis.x * s, k + axis.z * axis.z * o};
    std::memcpy(r.R, a, sizeof(a)); r.t = c - r.turn(c) + shift; return r;
}
inline Rigid after(const Rigid& b, const Rigid& a) { Rigid r; for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { r.R[3 * i + j] = 0; for (int k = 0; k < 3; ++k) r.R[3 * i + j] += b.R[3 * i + k] * a.R[3 * k + j]; } r.t = b(a.t); return r; }
// the rigid movement closest to p -> q (polar decomposition by iterated orthonormalisation of the covariance)
inline Rigid fit(const std::vector<F3>& p, const std::vector<F3>& q) {
    Rigid r; if (p.empty()) return r; F3 a{0, 0, 0}, b{0, 0, 0}; for (size_t i = 0; i < p.size(); ++i) { a = a + p[i]; b = b + q[i]; } a = a * (1.f / float(p.size())); b = b * (1.f / float(p.size())); if (p.size() < 3) { r.t = b - a; return r; }
    // turn step by step: the torque the pairs exert shows where the best turn lies
    for (int it = 0; it < 40; ++it) {
        double T[3] = {}, I[3][3] = {}; for (size_t i = 0; i < p.size(); ++i) { const F3 x = r.turn(p[i] - a), y = q[i] - b, c = cross(x, y); T[0] += c.x; T[1] += c.y; T[2] += c.z; const double v[3] = {x.x, x.y, x.z}, d = dot(x, y); for (int k = 0; k < 3; ++k) for (int l = 0; l < 3; ++l) I[k][l] += (k == l ? std::max(1e-9, d) : 0) - .5 * (v[k] * (&y.x)[l] + v[l] * (&y.x)[k]); }
        for (int k = 0; k < 3; ++k) I[k][k] += 1e-6 + 1e-4 * (std::fabs(I[0][0]) + std::fabs(I[1][1]) + std::fabs(I[2][2]));
        const double D = I[0][0] * (I[1][1] * I[2][2] - I[1][2] * I[2][1]) - I[0][1] * (I[1][0] * I[2][2] - I[1][2] * I[2][0]) + I[0][2] * (I[1][0] * I[2][1] - I[1][1] * I[2][0]); if (std::fabs(D) < 1e-30) break;
        double w[3]; for (int c = 0; c < 3; ++c) { double J[3][3]; std::memcpy(J, I, sizeof(J)); for (int k = 0; k < 3; ++k) J[k][c] = T[k]; w[c] = (J[0][0] * (J[1][1] * J[2][2] - J[1][2] * J[2][1]) - J[0][1] * (J[1][0] * J[2][2] - J[1][2] * J[2][0]) + J[0][2] * (J[1][0] * J[2][1] - J[1][1] * J[2][0])) / D; }
        const float l = float(std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2])); if (l < 1e-6f) break; const Rigid s = about({0, 0, 0}, {float(w[0]), float(w[1]), float(w[2])}, std::min(l, .5f)); Rigid n = after(s, r); n.t = {0, 0, 0}; r = n;
    }
    r.t = b - r.turn(a); return r;
}

template <class F> void spread(size_t n, F f) {      // f(from, to) on a few threads
    const size_t k = std::min<size_t>({4, std::max(1u, std::thread::hardware_concurrency()), n / 4000 + 1}); std::vector<std::thread> th; for (size_t a = 1; a < k; ++a) th.emplace_back([&, a] { f(n * a / k, n * (a + 1) / k); }); f(0, n / k); for (auto& t : th) t.join();
}
inline bool isLamp(const std::string& n) { return starts(n, "Lamp_Front_") || starts(n, "Lamp_Rear_") || starts(n, "Headlamp") || starts(n, "Taillamp") || starts(n, "Trunk_Tail"); }
inline bool isLid(const std::string& n) { return n == "Hood" || n == "Trunk_Lid" || n == "Tailgate" || n == "Engine_Cover"; }

// ---------------------------------------------------------------- a lid between hinge and latch
// Pushed together lengthwise it cannot get shorter: it rises into a roof whose ridge lies where the push is spent.
struct Tent {
    static constexpr int NA = 28, NB = 7; F3 o{0, 0, 0}, a{0, 0, 1}, b{1, 0, 0}, n{0, 1, 0}; float L = 1, W = .5f; float r[NA + 1][NB] = {}; bool any = false;
    void lay(const CrushField& f, const DamagePiece& q, const std::vector<float>& feel) {
        std::vector<F3> h; F3 l{0, 0, 0}; int nl = 0; for (auto& j : q.attach) { if (j.kind == AK_HINGE) h.push_back(v3(j.pos)); if (j.kind == AK_LATCH) { l = l + v3(j.pos); ++nl; } } if (h.size() < 2 || !nl) return;
        o = (h[0] + h[1]) * .5f; l = l * (1.f / float(nl)); b = unit(h[1] - h[0]); a = l - o; a = a - b * dot(a, b); L = len(a); if (L < .15f) return; a = a * (1 / L); n = unit(cross(a, b)); W = 0; F3 mid{0, 0, 0}; for (size_t i = 0; i + 2 < feel.size(); i += 3) { const F3 p = v3(&feel[i]) - o; W = std::max(W, std::fabs(dot(p, b))); mid = mid + v3(&feel[i]); } mid = mid * (3.f / std::max<size_t>(3, feel.size())); if (dot(n, mid - F3{0, .45f, .75f * mid.z}) < 0) n = n * -1;
        for (int j = 0; j < NB; ++j) {
            const float w = W * (2.f * float(j) / (NB - 1) - 1) * .96f; F3 at[NA + 1]; float q2[NA], sum = 0; for (int i = 0; i <= NA; ++i) { const F3 p = o + a * (L * float(i) / NA) + b * w; const float x[3] = {p.x, p.y, p.z}; at[i] = v3(f.at(x, 0).pos); }
            const float d0 = L / NA; for (int i = 0; i < NA; ++i) { const F3 d = at[i + 1] - at[i]; const float s = std::min(1.f, std::hypot(dot(d, a), dot(d, b)) / d0), e = std::max(0.f, 1 - s - .012f); q2[i] = .84f * d0 * std::sqrt(std::max(0.f, 1 - (1 - e) * (1 - e))); sum += q2[i]; }
            float c = 0, y = 0; for (int i = 0; i < NA; ++i) { y += c + .5f * q2[i] < .5f * sum ? q2[i] : -q2[i]; c += q2[i]; r[i + 1][j] = y; } const float last = r[NA][j]; for (int i = 0; i <= NA; ++i) r[i][j] = std::max(0.f, r[i][j] - last * float(i) / NA); any |= sum > .012f;
        }
        for (int round = 0; round < 2; ++round) for (int i = 0; i <= NA; ++i) { float t[NB]; for (int j = 0; j < NB; ++j) t[j] = .5f * r[i][j] + .25f * (r[i][std::max(0, j - 1)] + r[i][std::min(NB - 1, j + 1)]); std::memcpy(r[i], t, sizeof(t)); }
    }
    float at(F3 p) const {
        const F3 q = p - o; const float s = std::clamp(dot(q, a) / L, 0.f, 1.f) * NA, t = std::clamp(.5f * (dot(q, b) / (.96f * W) + 1), 0.f, 1.f) * (NB - 1); const int i = std::min(int(s), NA - 1), j = std::min(int(t), NB - 2); const float u = s - float(i), v = t - float(j); auto R = [&](int x, int y) { return r[std::clamp(x, 0, NA)][std::clamp(y, 0, NB - 1)]; };
        auto row = [&](int x) { const float p0 = R(x, j - 1), p1 = R(x, j), p2 = R(x, j + 1), p3 = R(x, j + 2); return p1 + .5f * v * (p2 - p0 + v * (2 * p0 - 5 * p1 + 4 * p2 - p3 + v * (3 * (p1 - p2) + p3 - p0))); };
        const float p0 = row(i - 1), p1 = row(i), p2 = row(i + 1), p3 = row(i + 2); return std::max(0.f, p1 + .5f * u * (p2 - p0 + u * (2 * p0 - 5 * p1 + 4 * p2 - p3 + u * (3 * (p1 - p2) + p3 - p0))));
    }
};

// y: where the point x of the intact piece is before the bend. share: how much of the bend has built up there (1: moves with the free end)
inline float bendShare(const PieceBend& b, F3 x) { if (b.to <= b.from) return 1; const float s = std::clamp((dot(x, v3(b.dir)) - b.from) / (b.to - b.from), 0.f, 1.f); return s * s * (2 - s); }
inline F3 bent(const PieceBend& b, F3 y, F3 x) { const float s = bendShare(b, x); if (s <= 0) return y; return about(v3(b.pivot), v3(b.axis), b.angle * s, v3(b.shift) * s)(y); }

// how one piece of the car moves: with the crushed body, held back by its own stiffness, bent into a roof if it is a lid, and hanging
struct Mover {
    const CrushField* field = nullptr; Tent tent; Rigid own; float stiff = 0, folds = 1; std::vector<PieceBend> bends;
    F3 place(F3 x, CrushPoint* c) const {
        const float p[3] = {x.x, x.y, x.z}; const CrushPoint q = field->at(p, folds); F3 y = v3(q.pos); if (c) *c = q;
        if (stiff > 0) y = y + (own(x) - y) * stiff; if (tent.any) y = y + tent.n * tent.at(x); for (auto& b : bends) y = bent(b, y, x); return y;
    }
    void vertex(Vertex& v, CrushPoint* c) const {
        const F3 x = v3(v.pos), N = unit(v3(v.nrm)), a = unit(std::fabs(N.y) < .8f ? cross(N, F3{0, 1, 0}) : cross(N, F3{1, 0, 0})), b = cross(N, a); const float e = .003f;
        put(v.pos, place(x, c)); const F3 r = cross(place(x + a * e, nullptr) - place(x - a * e, nullptr), place(x + b * e, nullptr) - place(x - b * e, nullptr)); const float l = len(r); if (l > 1e-14f) put(v.nrm, r * (1 / l));
    }
};
inline void stiffness(Mover& mv, const std::string& name, const std::vector<float>& feel, const CrushField& f) {
    std::vector<F3> p, q; for (size_t i = 0; i + 2 < feel.size(); i += 3) { p.push_back(v3(&feel[i])); q.push_back(v3(f.at(&feel[i], 0).pos)); } mv.own = fit(p, q); float worst = 0; for (size_t i = 0; i < p.size(); ++i) worst = std::max(worst, len(mv.own(p[i]) - q[i]));
    const float k = starts(name, "Bumper") ? .34f : starts(name, "Door_") ? .22f : starts(name, "Plate") ? .30f : starts(name, "Mirror") || starts(name, "Badge") || starts(name, "Exhaust") ? .85f : isLamp(name) ? .55f : starts(name, "Fender") ? .08f : 0; mv.stiff = k * smooth(.004f, .03f, worst);
}
inline int rootOff(const std::vector<DamagePiece>& D, const CrashCar& c, int k) { for (; k > 0; k = D[size_t(k)].parent) if (c.pieces[size_t(k)].state == PieceState::Off) return k; return 0; }      // the piece it has left the car with, 0: still there
inline int rootOf(const std::vector<DamagePiece>& D, int k) { while (k > 0 && D[size_t(k)].parent > 0) k = D[size_t(k)].parent; return k; }
}  // namespace wreck
// Links and controls of a wreck (vk_wreck_rig.cpp): bends or turns them, moves their links and pivots along. Answers which parts are done.
std::vector<uint8_t> carryRig(VehicleMesh& m, const CrushField& F, const float hubWas[4][3], const float wheelPose[4][9], const bool wheelOff[4], uint32_t seed);
}  // namespace vg
