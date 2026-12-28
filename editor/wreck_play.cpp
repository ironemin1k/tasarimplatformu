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

Impact crashTest(const CrushModel& m, int kind, float kmh, float angle, float place) {
    const CarFrame& f = m.frame; Impact h = crashTest(f, kind, kmh); if (kind == CT_ROOF || (std::fabs(angle) < .05f && std::fabs(place) < .005f)) return h;
    Obstacle& o = h.obstacles[0]; const float a = angle * .0174533f, c = std::cos(a), s = std::sin(a); auto turn = [&](float* v) { const float x = v[0], z = v[2]; v[0] = c * x + s * z; v[2] = c * z - s * x; };
    const bool side = kind == CT_SIDE_POLE || kind == CT_SIDE_CAR, plane = o.kind == OB_WALL; if (side) o.pos[2] += place * .42f * (f.front - f.rear); else if (!plane) o.pos[0] += place * (kind == CT_POLE ? .80f : .45f) * f.wide;
    for (auto& ax : o.axis) turn(ax);
    if (kind == CT_POLE || kind == CT_SIDE_POLE) turn(h.velocity); if (kind == CT_SIDE_CAR) turn(o.velocity);
    // back until it just does not touch
    const float* v = kind == CT_SIDE_CAR ? o.velocity : h.velocity; const float n = std::max(.01f, std::sqrt(v[0] * v[0] + v[2] * v[2])), sign = kind == CT_SIDE_CAR ? -1.f : 1.f, d[2] = {sign * v[0] / n, sign * v[2] / n}; float need = -9;
    for (auto& q : m.probes) {      // how far along the way it must stand to clear this point of the skin
        const float x = q.pos[0] - o.pos[0], y = q.pos[1] - o.pos[1], z = q.pos[2] - o.pos[2], along = x * d[0] + z * d[1];
        if (plane) { const float in = x * o.axis[2][0] + z * o.axis[2][2], k = -(d[0] * o.axis[2][0] + d[1] * o.axis[2][2]); if (k > .05f) need = std::max(need, -in / k); }
        else if (o.kind == OB_POLE) { const float off = x * d[1] - z * d[0], r = o.half[0]; if (std::fabs(off) < r) need = std::max(need, along + std::sqrt(r * r - off * off)); }
        else { if (std::fabs(y) > o.half[1]) continue; const float e[2] = {x * o.axis[0][0] + z * o.axis[0][2], x * o.axis[2][0] + z * o.axis[2][2]}, g[2] = {d[0] * o.axis[0][0] + d[1] * o.axis[0][2], d[0] * o.axis[2][0] + d[1] * o.axis[2][2]}, half[2] = {o.half[0], o.half[2]}; float t = 9; bool hit = true;      // moving the box by t: |e - g t| < half on both axes
            float lo = -9, hi = 9; for (int i = 0; i < 2 && hit; ++i) { if (std::fabs(g[i]) < 1e-4f) { hit = std::fabs(e[i]) < half[i]; continue; } float u = (e[i] - half[i]) / g[i], w = (e[i] + half[i]) / g[i]; if (u > w) std::swap(u, w); lo = std::max(lo, u); hi = std::min(hi, w); } t = hi; if (hit && lo < hi) need = std::max(need, t); }
    }
    if (need > -8) { o.pos[0] += d[0] * (need + .02f); o.pos[2] += d[1] * (need + .02f); } return h;
}

namespace {
void turn(const float q[4], const float p[3], float o[3]) {      // q = w x y z
    const float t[3] = {2 * (q[2] * p[2] - q[3] * p[1]), 2 * (q[3] * p[0] - q[1] * p[2]), 2 * (q[1] * p[1] - q[2] * p[0])};
    o[0] = p[0] + q[0] * t[0] + q[2] * t[2] - q[3] * t[1]; o[1] = p[1] + q[0] * t[1] + q[3] * t[0] - q[1] * t[2]; o[2] = p[2] + q[0] * t[2] + q[1] * t[1] - q[2] * t[0];
}
}  // namespace

void WreckPlay::start(const CrashMesh& m, const CrashCar&, const std::vector<CrashEvent>& ev, const Impact& hit) {
    sway.start(m); shaken = 9; const std::vector<Crumb> old = std::move(crumbs); const float then = clock; clock = 0; crumbs.clear(); rest = m.litter.verts;
    for (auto& b : m.bits) {      // crumbs fly in an arc, slide a little and lie flat
        Crumb q{}; q.key = b.key; q.vertex = b.vertex; q.vertices = b.vertices; std::memcpy(q.c, b.center, 12); std::memcpy(q.v, b.velocity, 12); q.half = b.half; for (auto& o : old) if (o.key == b.key) { q.stop = -1; q.land = then; }
        const auto roll = [&](uint32_t n) { uint32_t h = b.key * 2654435761u + n * 40503u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return float(h & 0xffffu) / 65536.f; }; q.yaw = 6.2831853f * roll(1); for (int a = 0; a < 3; ++a) q.tip[a] = rest[b.vertex].nrm[a]; q.up = roll(2) < .5f ? 1.f : -1.f; const bool lying = q.stop < 0; q.land = (q.v[1] + std::sqrt(std::max(0.f, q.v[1] * q.v[1] + 19.62f * std::max(0.f, q.c[1] - .004f)))) / 9.81f; q.stop = q.land + std::hypot(q.v[0], q.v[2]) / (.6f * 9.81f); if (lying) { q.yaw = -1 - q.yaw; } crumbs.push_back(q);
    }
    standing(m, body); const std::vector<Bit> before = std::move(bits); bits.clear(); off.clear(); walled = false;
    for (int a = 0; a < 3; ++a) { lo[a] = 1e9f; hi[a] = -1e9f; } for (auto& p : m.car.parts) for (size_t i = 0; i < p.verts.size(); i += 7) for (int a = 0; a < 3; ++a) { lo[a] = std::min(lo[a], p.verts[i].pos[a]); hi[a] = std::max(hi[a], p.verts[i].pos[a]); }
    for (auto& o : hit.obstacles) if (o.kind == OB_WALL && std::fabs(o.axis[2][1]) < .5f) { walled = true; float d = 0, reach = 1e9f; for (int a = 0; a < 3; ++a) { wall[a] = o.axis[2][a]; } for (int a = 0; a < 3; a += 2) reach = std::min(reach, (wall[a] > 0 ? lo[a] : -hi[a]) * std::fabs(wall[a]) + (std::fabs(wall[a]) < .5f ? 1e9f : 0)); d = reach - 1.3f; wall[3] = d; }      // the car has bounced back from it
    for (auto& q : m.off) {
        bool fresh = false; for (auto& e : ev) fresh = fresh || ((e.kind == CrashEventKind::PieceOff || e.kind == CrashEventKind::PieceSplit) && e.piece == q.piece && e.fragment == q.fragment); const Bit* old = nullptr; for (auto& b : before) if (b.piece == q.piece && b.fragment == q.fragment) old = &b; if (old && !fresh) { bits.push_back(*old); bits.back().still = 0; continue; }
        Bit b{}; b.piece = q.piece; b.fragment = q.fragment; b.mass = std::max(.05f, q.mass); std::memcpy(b.c, q.center, 12); std::memcpy(b.x, q.center, 12); b.q[0] = 1; float l[3] = {1e9f, 1e9f, 1e9f}, u[3] = {-1e9f, -1e9f, -1e9f};
        for (auto& h : q.hulls) for (size_t i = 0; i < h.points.size(); ++i) { const float r = h.points[i] - b.c[i % 3]; b.pts.push_back(r); l[i % 3] = std::min(l[i % 3], r); u[i % 3] = std::max(u[i % 3], r); }
        for (int a = 0; a < 3; ++a) b.half[a] = std::max(.02f, .5f * (u[a] - l[a]));
        for (auto& e : ev) if ((e.kind == CrashEventKind::PieceOff || e.kind == CrashEventKind::PieceSplit) && e.piece == q.piece && e.fragment == q.fragment) { std::memcpy(b.v, e.velocity, 12); for (int a = 0; a < 3; ++a) b.w[a] = std::clamp(e.spin[a], -6.f, 6.f); }
        bits.push_back(b);
    }
    write(); crumble();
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
    clock += seconds; float last = 0; for (auto& q : crumbs) last = std::max(last, q.stop); busy = busy || (clock < last + .1f && !crumbs.empty()); crumble();
    shaken += seconds; const float k = shaken < .45f ? 3.2f * std::sin(shaken * 14.f) : 0, push[3] = {.7f * k, 0, k}, still[3] = {0, 0, 0}; if (sway.step(seconds, push, still) || shaken < .5f) busy = true;
    write(); return busy;
}
void WreckPlay::crumble() {
    litter = rest; for (auto& q : crumbs) {
        const bool lying = q.yaw < 0; const float yaw = lying ? -1 - q.yaw : q.yaw, t = lying ? q.stop : std::min(clock, q.stop), air = std::min(t, q.land), slide = std::max(0.f, t - q.land), d = std::max(.0f, q.stop - q.land), go = air + slide - (d > 0 ? .5f * slide * slide / d : 0), turned = q.land > 0 ? std::min(1.f, air / q.land) : 1.f; const float x[3] = {q.c[0] + q.v[0] * go, std::max(.004f, q.c[1] + q.v[1] * air - 4.905f * air * air), q.c[2] + q.v[2] * go};
        // from the way it sat in the lamp to flat on the road
        float a[3] = {q.tip[2] * q.up, 0, -q.tip[0] * q.up}; const float l = std::hypot(a[0], a[2]), w = std::atan2(l, q.tip[1] * q.up) * turned; if (l > 1e-5f) { a[0] /= l; a[2] /= l; } else a[0] = 1; const float c = std::cos(w), s = std::sin(w), cy = std::cos(yaw * turned), sy = std::sin(yaw * turned);
        auto turn = [&](const float* p, float* o) { const float k = (1 - c) * (a[0] * p[0] + a[2] * p[2]), r[3] = {p[0] * c - a[2] * p[1] * s + a[0] * k, p[1] * c + (a[2] * p[0] - a[0] * p[2]) * s, p[2] * c + a[0] * p[1] * s + a[2] * k}; o[0] = cy * r[0] + sy * r[2]; o[1] = r[1]; o[2] = -sy * r[0] + cy * r[2]; };
        float low = 9; for (uint32_t i = q.vertex; i < q.vertex + q.vertices; ++i) { const float p[3] = {rest[i].pos[0] - q.c[0], rest[i].pos[1] - q.c[1], rest[i].pos[2] - q.c[2]}; float o[3], n[3]; turn(p, o); turn(rest[i].nrm, n); for (int e = 0; e < 3; ++e) { litter[i].pos[e] = x[e] + o[e]; litter[i].nrm[e] = n[e]; } low = std::min(low, litter[i].pos[1]); }
        if (low < .0012f) for (uint32_t i = q.vertex; i < q.vertex + q.vertices; ++i) litter[i].pos[1] += .0012f - low;
    }
}
void WreckPlay::write() {
    off.resize(bits.size()); for (size_t i = 0; i < bits.size(); ++i) { const Bit& b = bits[i]; float R[9]; for (int c = 0; c < 3; ++c) { float e[3] = {0, 0, 0}, o[3]; e[c] = 1; turn(b.q, e, o); for (int r = 0; r < 3; ++r) R[3 * r + c] = o[r]; } std::memcpy(off[i].data(), R, 36); for (int r = 0; r < 3; ++r) off[i][size_t(9 + r)] = b.x[r] - (R[3 * r] * b.c[0] + R[3 * r + 1] * b.c[1] + R[3 * r + 2] * b.c[2]); }
}
