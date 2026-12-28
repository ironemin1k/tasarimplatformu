#include "wreck_play.h"
#include <algorithm>
#include <cmath>
#include <cstring>
using namespace vg;

const char* const kCrashTestName[CT_COUNT] = {"Duvar, önden", "Duvar, yarım önden", "Direk, önden", "Direk, yandan", "Araba, yandan", "Duvar, arkadan", "Tavan üstü"};
const char* const kCrashTestKey[CT_COUNT] = {"on", "yarim", "direk", "yandirek", "yan", "arka", "tavan"};

Impact crashTest(const CarFrame& f, int kind, float kmh) {
    Impact h; Obstacle o; const float v = kmh / 3.6f;
    switch (kind) {
    case CT_OFFSET: h.velocity[2] = v; o.kind = OB_BOX; o.pos[0] = f.wide + .15f; o.pos[1] = .5f; o.pos[2] = f.front + .53f; o.half[0] = f.wide + .07f; o.half[1] = 1.2f; o.half[2] = .5f; break;      // 40 % of the width
    case CT_POLE: h.velocity[2] = v; o.kind = OB_POLE; o.half[0] = .15f; o.pos[2] = f.front + .17f; break;
    case CT_SIDE_POLE: h.velocity[0] = v; o.kind = OB_POLE; o.half[0] = .127f; o.pos[0] = f.wide + .15f; o.pos[2] = .5f * (f.roofFront + f.pillarB) + .05f; break;
    case CT_SIDE_CAR: o.kind = OB_BOX; o.mass = 1500; o.velocity[0] = -v; o.pos[0] = f.wide + .92f; o.pos[1] = .50f; o.pos[2] = .5f * (f.firewall + f.pillarB); o.half[0] = .90f; o.half[1] = .24f; o.half[2] = .80f; break;
    case CT_REAR: h.velocity[2] = -v; o.pos[2] = f.rear - .02f; break;
    case CT_ROOF: { h.velocity[1] = v; h.ground = false; o.pos[1] = f.roofY + .06f; const float a = .30f; o.axis[2][0] = -std::sin(a); o.axis[2][1] = -std::cos(a); o.axis[2][2] = 0; o.axis[0][0] = std::cos(a); o.axis[0][1] = -std::sin(a); o.axis[1][0] = 0; o.axis[1][1] = 0; o.axis[1][2] = 1; o.pos[0] = f.roofX; break; }
    default: h.velocity[2] = v; o.pos[2] = f.front + .02f; o.axis[2][2] = -1; o.axis[0][0] = -1; break;
    }
    h.obstacles.push_back(o); return h;
}

namespace {
void turn(const float q[4], const float p[3], float o[3]) {      // q = w x y z
    const float t[3] = {2 * (q[2] * p[2] - q[3] * p[1]), 2 * (q[3] * p[0] - q[1] * p[2]), 2 * (q[1] * p[1] - q[2] * p[0])};
    o[0] = p[0] + q[0] * t[0] + q[2] * t[2] - q[3] * t[1]; o[1] = p[1] + q[0] * t[1] + q[3] * t[0] - q[1] * t[2]; o[2] = p[2] + q[0] * t[2] + q[1] * t[1] - q[2] * t[0];
}
}  // namespace

void WreckPlay::start(const CrashMesh& m, const CrashCar&, const std::vector<CrashEvent>& ev, const Impact& hit) {
    standing(m, body); const std::vector<Bit> before = std::move(bits); bits.clear(); off.clear(); walled = false;
    for (int a = 0; a < 3; ++a) { lo[a] = 1e9f; hi[a] = -1e9f; } for (auto& p : m.car.parts) for (size_t i = 0; i < p.verts.size(); i += 7) for (int a = 0; a < 3; ++a) { lo[a] = std::min(lo[a], p.verts[i].pos[a]); hi[a] = std::max(hi[a], p.verts[i].pos[a]); }
    for (auto& o : hit.obstacles) if (o.kind == OB_WALL && std::fabs(o.axis[2][1]) < .5f) { walled = true; float d = 0, reach = 1e9f; for (int a = 0; a < 3; ++a) { wall[a] = o.axis[2][a]; } for (int a = 0; a < 3; a += 2) reach = std::min(reach, (wall[a] > 0 ? lo[a] : -hi[a]) * std::fabs(wall[a]) + (std::fabs(wall[a]) < .5f ? 1e9f : 0)); d = reach - 1.3f; wall[3] = d; }      // the car has bounced back from it
    for (auto& q : m.off) {
        bool fresh = false; for (auto& e : ev) fresh = fresh || (e.kind == CrashEventKind::PieceOff && e.piece == q.piece); const Bit* old = nullptr; for (auto& b : before) if (b.piece == q.piece) old = &b; if (old && !fresh) { bits.push_back(*old); bits.back().still = 0; continue; }
        Bit b{}; b.piece = q.piece; b.mass = std::max(.05f, q.mass); std::memcpy(b.c, q.center, 12); std::memcpy(b.x, q.center, 12); b.q[0] = 1; float l[3] = {1e9f, 1e9f, 1e9f}, u[3] = {-1e9f, -1e9f, -1e9f};
        for (auto& h : q.hulls) for (size_t i = 0; i < h.points.size(); ++i) { const float r = h.points[i] - b.c[i % 3]; b.pts.push_back(r); l[i % 3] = std::min(l[i % 3], r); u[i % 3] = std::max(u[i % 3], r); }
        for (int a = 0; a < 3; ++a) b.half[a] = std::max(.02f, .5f * (u[a] - l[a]));
        for (auto& e : ev) if (e.kind == CrashEventKind::PieceOff && e.piece == q.piece) { std::memcpy(b.v, e.velocity, 12); for (int a = 0; a < 3; ++a) b.w[a] = std::clamp(e.spin[a], -6.f, 6.f); }
        bits.push_back(b);
    }
    write();
}

bool WreckPlay::step(float seconds) {
    const int n = std::clamp(int(seconds * 480), 1, 48); const float dt = seconds / float(n); bool busy = false;
    for (auto& b : bits) {
        if (b.still > 90) continue; busy = true;
        for (int s = 0; s < n; ++s) {
            b.v[1] -= 9.81f * dt; const float I[3] = {(b.half[1] * b.half[1] + b.half[2] * b.half[2]) / 3, (b.half[0] * b.half[0] + b.half[2] * b.half[2]) / 3, (b.half[1] * b.half[1] + b.half[0] * b.half[0]) / 3}; const float inv = 3 / (I[0] + I[1] + I[2]);
            // the car is in the way: out through its nearest side
            { const float in[2] = {b.half[0] * .35f, b.half[2] * .35f}; if (b.x[1] < 1.1f && b.x[0] > lo[0] - in[0] && b.x[0] < hi[0] + in[0] && b.x[2] > lo[2] - in[1] && b.x[2] < hi[2] + in[1]) { const float d[4] = {b.x[0] - lo[0] + in[0], hi[0] + in[0] - b.x[0], b.x[2] - lo[2] + in[1], hi[2] + in[1] - b.x[2]}; int k = 0; for (int i = 1; i < 4; ++i) if (d[i] < d[k]) k = i; const float want = 2.4f; float& v = b.v[k < 2 ? 0 : 2]; const float sg = k & 1 ? 1.f : -1.f; if (v * sg < want) v += sg * 22.f * dt; } }
            float P[2][4] = {{0, 1, 0, 0}, {wall[0], wall[1], wall[2], wall[3]}};
            for (int pl = 0; pl < (walled ? 2 : 1); ++pl) {
                const float* N = P[pl]; float deepest = 0;
                for (int pass = 0; pass < 2; ++pass) for (size_t i = 0; i + 2 < b.pts.size(); i += 3) {
                    float r[3]; turn(b.q, &b.pts[i], r); const float d = (b.x[0] + r[0]) * N[0] + (b.x[1] + r[1]) * N[1] + (b.x[2] + r[2]) * N[2] - N[3]; if (d >= 0) continue; deepest = std::min(deepest, d);
                    const float u[3] = {b.v[0] + b.w[1] * r[2] - b.w[2] * r[1], b.v[1] + b.w[2] * r[0] - b.w[0] * r[2], b.v[2] + b.w[0] * r[1] - b.w[1] * r[0]}, vn = u[0] * N[0] + u[1] * N[1] + u[2] * N[2]; if (vn >= 0) continue;
                    const float rn[3] = {r[1] * N[2] - r[2] * N[1], r[2] * N[0] - r[0] * N[2], r[0] * N[1] - r[1] * N[0]}, k = 1 + inv * (rn[0] * rn[0] + rn[1] * rn[1] + rn[2] * rn[2]), j = -(vn < -.8f ? 1.18f : 1.f) * vn / k; float t[3] = {u[0] - vn * N[0], u[1] - vn * N[1], u[2] - vn * N[2]}; const float tl = std::sqrt(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]), g = tl > 1e-6f ? std::min(.55f * j, tl / k) / tl : 0; float J[3]; for (int a = 0; a < 3; ++a) J[a] = j * N[a] - g * t[a];
                    for (int a = 0; a < 3; ++a) b.v[a] += J[a]; b.w[0] += inv * (r[1] * J[2] - r[2] * J[1]); b.w[1] += inv * (r[2] * J[0] - r[0] * J[2]); b.w[2] += inv * (r[0] * J[1] - r[1] * J[0]);
                }
                for (int a = 0; a < 3; ++a) b.x[a] -= std::min(0.f, deepest + .001f) * N[a] * .35f;
            }
            for (int a = 0; a < 3; ++a) { b.v[a] *= 1 - .15f * dt; b.w[a] *= 1 - 1.2f * dt; b.x[a] += b.v[a] * dt; }
            const float *w = b.w, q[4] = {b.q[0], b.q[1], b.q[2], b.q[3]}, h = .5f * dt; b.q[0] += h * (-w[0] * q[1] - w[1] * q[2] - w[2] * q[3]); b.q[1] += h * (w[0] * q[0] + w[1] * q[3] - w[2] * q[2]); b.q[2] += h * (w[1] * q[0] + w[2] * q[1] - w[0] * q[3]); b.q[3] += h * (w[2] * q[0] + w[0] * q[2] - w[1] * q[1]);
            const float l = 1 / std::sqrt(b.q[0] * b.q[0] + b.q[1] * b.q[1] + b.q[2] * b.q[2] + b.q[3] * b.q[3]); for (float& a : b.q) a *= l;
            const float e = b.v[0] * b.v[0] + b.v[1] * b.v[1] + b.v[2] * b.v[2] + .05f * (b.w[0] * b.w[0] + b.w[1] * b.w[1] + b.w[2] * b.w[2]); b.still = e < .006f ? b.still + 1 : 0;
        }
    }
    write(); return busy;
}
void WreckPlay::write() {
    off.resize(bits.size()); for (size_t i = 0; i < bits.size(); ++i) { const Bit& b = bits[i]; float R[9]; for (int c = 0; c < 3; ++c) { float e[3] = {0, 0, 0}, o[3]; e[c] = 1; turn(b.q, e, o); for (int r = 0; r < 3; ++r) R[3 * r + c] = o[r]; } std::memcpy(off[i].data(), R, 36); for (int r = 0; r < 3; ++r) off[i][size_t(9 + r)] = b.x[r] - (R[3 * r] * b.c[0] + R[3 * r + 1] * b.c[1] + R[3 * r + 2] * b.c[2]); }
}
