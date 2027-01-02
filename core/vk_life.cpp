// vk_life.cpp - where a driven car gets dirty and worn (see vk_life.h)
#include "vk_life.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace vg {
namespace {
struct F3 { float x = 0, y = 0, z = 0; };
F3 operator+(F3 a, F3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } F3 operator-(F3 a, F3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } F3 operator*(F3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(F3 a, F3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; } F3 cross(F3 a, F3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; } F3 unit(F3 a) { const float l = std::sqrt(dot(a, a)); return l > 0 ? a * (1 / l) : a; }
float ramp(float a, float b, float x) { const float t = std::max(0.f, std::min(1.f, (x - a) / (b - a))); return t * t * (3 - 2 * t); }
bool has(const std::string& s, const char* k) { return s.find(k) != std::string::npos; }
bool starts(const std::string& s, const char* k) { return s.rfind(k, 0) == 0; }
uint8_t B(float x) { return uint8_t(std::lround(255 * std::max(0.f, std::min(1.f, x)))); }
F3 v3(const float* p) { return {p[0], p[1], p[2]}; }

// the ground a blade sweeps, read off its rubber: its two ends seen from the pin
bool wipeOf(const VehicleMesh& m, const Part& p, F3 o, F3 n, float open, float part, Wipe& w) {
    std::vector<F3> r; for (const Submesh& s : p.submeshes) if (s.material < int(m.materials.size()) && has(m.materials[size_t(s.material)].name, "Rubber")) for (uint32_t i = 0; i < s.indexCount; ++i) r.push_back(v3(p.verts[p.indices[s.firstIndex + i]].pos)); if (r.size() < 6) for (auto& v : p.verts) r.push_back(v3(v.pos)); if (r.size() < 6) return false;
    F3 mid; for (auto& q : r) mid = mid + q * (1.f / float(r.size())); F3 a = r[0], b = r[0]; float far = 0; for (auto& q : r) if (dot(q - mid, q - mid) > far) { far = dot(q - mid, q - mid); a = q; } far = 0; for (auto& q : r) if (dot(q - a, q - a) > far) { far = dot(q - a, q - a); b = q; }
    n = unit(n); const auto flat = [&](F3 q) { q = q - o; return q - n * dot(q, n); }; F3 A = flat(a), C = flat(b); if (dot(A, A) > dot(C, C)) std::swap(A, C); const F3 rx = unit(C), ry = cross(n, rx); const float ra = std::sqrt(dot(A, A)), rb = std::sqrt(dot(C, C)); if (rb < .05f) return false;
    std::memset(&w, 0, sizeof w); w.pivot[0] = o.x; w.pivot[1] = o.y; w.pivot[2] = o.z; w.open = open; w.axis[0] = n.x; w.axis[1] = n.y; w.axis[2] = n.z; w.r0 = ra; w.ref[0] = rx.x; w.ref[1] = rx.y; w.ref[2] = rx.z; w.r1 = rb; w.a0 = std::atan2(dot(A, ry), dot(A, rx)); w.a1 = 0; w.part = part; return true;
}
}  // namespace

LifeAmount livedIn(float k) { k = std::max(0.f, std::min(1.f, k)); LifeAmount a; a.dust = std::pow(k, .9f); a.road = std::pow(k, 1.35f); a.swirl = std::min(1.f, 1.4f * k); a.chip = std::min(1.f, 1.2f * k); return a; }

CarLife carLife(const VehicleMesh& m) {
    CarLife o; const float front = m.bmax[2], back = m.bmin[2], tall = m.bmax[1]; float ax[2] = {1.4f, -1.4f}, R = .33f; for (auto& w : m.wheels) { ax[w.front ? 0 : 1] = w.pos[2]; R = w.pos[1]; }
    for (const Part& p : m.parts) {
        std::vector<uint8_t> a(p.verts.size() * 4, 0); const std::string& n = p.name; const bool cabin = starts(n, "Interior") || starts(n, "Seat"), engine = starts(n, "Engine") && !starts(n, "Engine_Cover"), under = starts(n, "Under") || has(n, "Exhaust") || has(n, "Suspension") || has(n, "Wheelhouse") || starts(n, "Link") || starts(n, "Spring");
        std::vector<char> in(p.verts.size(), 0), mud(p.verts.size(), 0); for (const Submesh& s : p.submeshes) { const std::string& q = m.materials[size_t(s.material)].name; const bool lined = has(q, "Leather") || has(q, "Carpet") || has(q, "Seat_") || has(q, "Headliner") || starts(q, "Dash") || starts(q, "Dial"); if (q == "Mud") for (uint32_t i = 0; i < s.indexCount; ++i) mud[p.indices[s.firstIndex + i]] = 1; if (lined) for (uint32_t i = 0; i < s.indexCount; ++i) in[p.indices[s.firstIndex + i]] = 1; }
        for (size_t i = 0; i < p.verts.size(); ++i) {
            if (mud[i]) { a[i * 4] = B(.16f + .22f * std::max(0.f, p.verts[i].nrm[1]) + .20f * p.verts[i].uv[0]); continue; }      // a crust that stands on the car (vk_mud) is dirt already: its high places dry first
            const F3 q = v3(p.verts[i].pos), k = unit(v3(p.verts[i].nrm)); const float up = std::max(0.f, k.y), low = 1 - ramp(.16f, .74f, q.y), flank = ramp(.30f, .70f, std::fabs(k.x)); float dust, road = 0, swirl = 0, chip = 0;
            if (cabin || in[i]) { dust = .10f + .34f * ramp(.55f, .95f, up); a[i * 4] = B(dust); continue; }
            if (engine) { a[i * 4] = B(.42f + .34f * up); a[i * 4 + 1] = B(.22f + .30f * (1 - ramp(.35f, .75f, q.y))); continue; }
            // dust: lies on what looks up, hangs in the dead air behind the car
            const float tail = ramp(.35f, .85f, -k.z) * ramp(back + .75f, back + .15f, q.z); dust = .30f + .34f * ramp(.35f, 1.f, up) + .55f * tail * (1 - .35f * ramp(.6f * tall, tall, q.y));
            // road: a skirt all round, a plume behind every wheel, the lower half of the tail
            const auto plume = [&](float z) { const float d = (z - .30f) - q.z; return std::exp(-(d * d) / (d > 0 ? .30f : .035f)); }; road = .62f * low * low + .10f * low + .80f * std::max(plume(ax[0]), .9f * plume(ax[1])) * (1 - ramp(.22f, .86f, q.y)) * (.25f + .75f * flank) + .62f * tail * (1 - ramp(.35f, 1.02f, q.y)); if (under) { road = .95f; dust = .8f; }
            // fine scratches where hands and brushes go; chips where the wind is met
            swirl = .55f + .45f * ramp(.5f, .95f, up); const float wind = ramp(.18f, .75f, k.z) * ramp(-.2f, .9f, q.z); chip = std::max(wind * (1 - .55f * ramp(.95f, 1.35f, q.y)), .85f * std::exp(-std::pow((ax[0] - R - .16f - q.z) / .20f, 2.f)) * (1 - ramp(.20f, .52f, q.y)) * flank); chip = std::max(chip, .55f * ramp(front - .75f, front - .10f, q.z) * ramp(.3f, .9f, up)); if (has(n, "Mirror")) chip = std::max(chip, .8f * ramp(.2f, .7f, k.z)); if (q.z < ax[1] + .2f && q.z > ax[1] - R) chip = std::max(chip, .0f);
            a[i * 4] = B(dust); a[i * 4 + 1] = B(road); a[i * 4 + 2] = B(swirl); a[i * 4 + 3] = B(chip);
        }
        o.parts.push_back(std::move(a));
        Wipe w; if (p.kind == PK_WIPER && wipeOf(m, p, v3(p.pivot), v3(p.axis), p.openAngle, 0, w)) o.wipes.push_back(w);
        if (n == "Trunk_Wiper") for (auto& s : m.sockets) if (s.name == "SKT_Wiper_Rear") { F3 mid; for (auto& v : p.verts) mid = mid + v3(v.nrm); // its pin stands square on the glass: the glass looks back and up
            float z = -1, y = .35f; for (auto& t : m.sockets) if (t.name == "SKT_Wiper_Rear_Axis") { y = t.pos[1] - s.pos[1]; z = t.pos[2] - s.pos[2]; } if (wipeOf(m, p, v3(s.pos), {0, y, z}, 1.95f, 1, w)) { // it lies at the foot of the glass and rises
                const F3 rx{w.ref[0], w.ref[1], w.ref[2]}, up = cross({w.axis[0], w.axis[1], w.axis[2]}, rx); if (up.y < 0) w.open = -w.open; o.wipes.push_back(w); } }
    }
    const auto wheel = [&](const std::vector<Part>& ps, float brake) { std::vector<std::vector<uint8_t>> r; float rim = 0; for (auto& p : ps) for (const Submesh& s : p.submeshes) if (starts(m.materials[size_t(s.material)].name, "Rim")) for (uint32_t i = 0; i < s.indexCount; ++i) { const float* q = p.verts[p.indices[s.firstIndex + i]].pos; rim = std::max(rim, std::hypot(q[1], q[2])); } if (rim <= 0) rim = .22f;
        for (auto& p : ps) { std::vector<uint8_t> a(p.verts.size() * 4, 0); std::vector<char> tyre(p.verts.size(), 0), mud(p.verts.size(), 0); for (const Submesh& s : p.submeshes) if (m.materials[size_t(s.material)].name == "Mud") for (uint32_t i = 0; i < s.indexCount; ++i) mud[p.indices[s.firstIndex + i]] = 1; for (const Submesh& s : p.submeshes) if (starts(m.materials[size_t(s.material)].name, "Tyre")) for (uint32_t i = 0; i < s.indexCount; ++i) tyre[p.indices[s.firstIndex + i]] = 1; for (size_t i = 0; i < p.verts.size(); ++i) { const float* q = p.verts[i].pos; const float d = std::hypot(q[1], q[2]) / rim; if (mud[i]) a[i * 4] = B(.22f + .20f * p.verts[i].uv[0]); else if (tyre[i]) { a[i * 4] = B(.50f); a[i * 4 + 1] = B(.46f * ramp(1.02f, 1.40f, d) + .10f); } else { a[i * 4] = B(.30f); a[i * 4 + 1] = B(brake * (.88f - .26f * ramp(.55f, 1.f, d))); a[i * 4 + 2] = 90; a[i * 4 + 3] = B(.25f * ramp(.85f, 1.f, d)); } } r.push_back(std::move(a)); } return r; };
    o.wheel = wheel(m.wheel, 1.f); o.wheelRear = wheel(m.wheelRear, .72f); return o;
}

const char* lifeFragmentGLSL() { return R"(
float vgLifeHash(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float vgLifeGrit(vec3 p) { vec3 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    vec4 a = vec4(vgLifeHash(i), vgLifeHash(i + vec3(1, 0, 0)), vgLifeHash(i + vec3(0, 1, 0)), vgLifeHash(i + vec3(1, 1, 0))), b = vec4(vgLifeHash(i + vec3(0, 0, 1)), vgLifeHash(i + vec3(1, 0, 1)), vgLifeHash(i + vec3(0, 1, 1)), vgLifeHash(i + vec3(1, 1, 1)));
    vec4 c = mix(a, b, f.z); return mix(mix(c.x, c.y, f.x), mix(c.z, c.w, f.x), f.y); }
float vgLifeSpeck(vec3 p, float dense, float small) { vec3 i = floor(p), f = p - i; if (vgLifeHash(i + vec3(3.1, 9.7, 1.3)) >= dense) return 0.0; vec3 c = 0.3 + 0.4 * vec3(vgLifeHash(i), vgLifeHash(i + vec3(7.7, 0, 0)), vgLifeHash(i + vec3(0, 5.9, 0)));
    float r = small * (0.35 + 0.65 * vgLifeHash(i + vec3(0, 0, 11.3))); return 1.0 - smoothstep(r * 0.55, r, length(f - c)); }
// u: the four bytes (0..1) times the amounts; p, n: place and normal in the part's own space, before any matrix; skin: lacquered; wheel: a part of a wheel.
// What is finer than a pixel fades into its mean, so nothing crawls in the distance.
void vgLife(vec4 u, vec3 p, vec3 n, bool skin, bool wheel, inout vec3 base, inout float metal, inout float rough, inout float coat, inout float coatRough, inout float flake) {
    n = normalize(n); float px = max(length(dFdx(p)), length(dFdy(p))), side = 1.0 - smoothstep(0.45, 0.85, abs(n.y)), far = smoothstep(0.002, 0.008, px);
    float cloud = 0.22 * vgLifeGrit(p * 3.1) + 0.38 * vgLifeGrit(p * 11.0) + 0.40 * vgLifeGrit(p * 37.0), run = wheel ? 0.5 : 0.6 * mix(vgLifeGrit(p * vec3(31.0, 1.7, 31.0)), 0.5, smoothstep(0.01, 0.03, px)) + 0.4 * mix(vgLifeGrit(p * vec3(83.0, 3.1, 83.0)), 0.5, smoothstep(0.004, 0.012, px)), fine = mix(vgLifeGrit(p * 190.0), 0.5, far);
    if (u.w > 0.0 && skin) { float c = max(vgLifeSpeck(p * 62.0, 0.16 * u.w, 0.10), vgLifeSpeck(p * 145.0, 0.12 * u.w, 0.15)) * (1.0 - smoothstep(0.0012, 0.004, px)); float g = dot(base, vec3(0.3, 0.59, 0.11)) > 0.02 ? 0.30 : 0.16; base = mix(base, vec3(g, g, g * 0.98), c); metal *= 1.0 - c; rough = mix(rough, 0.75, c); coat *= 1.0 - c; flake *= 1.0 - c; }
    float film = 0.46 * u.x * (0.22 + 0.78 * smoothstep(-0.05, 1.15, 0.5 + 0.62 * (cloud - 0.5) + 0.34 * u.x + 0.22 * side * (run - 0.5) + 0.12 * (fine - 0.5)));
    float road = 0.82 * u.y * (0.10 + 0.90 * smoothstep(0.12, 0.98, 0.17 + 0.32 * cloud + 0.42 * u.y + 0.30 * side * (run - 0.32) + 0.20 * fine)), drop = u.y > 0.02 ? 0.75 * mix(max(vgLifeSpeck(p * 41.0, 0.50 * u.y, 0.20), vgLifeSpeck(p * 97.0, 0.55 * u.y, 0.24)), 0.03 * u.y, far) * smoothstep(0.05, 0.5, u.y) : 0.0;
    float a = 1.0 - (1.0 - film) * (1.0 - road) * (1.0 - drop), w = film / max(1e-4, film + road + drop), e = min(1.0, 2.2 * a); vec3 wet = vec3(0.150, 0.122, 0.092); if (wheel) wet = mix(wet, vec3(0.060, 0.048, 0.040), 0.6);
    base = mix(base, mix(wet, vec3(0.285, 0.250, 0.200), w) * (0.82 + 0.36 * fine), a); metal *= 1.0 - a; rough = mix(rough, 0.92, a); coat *= 1.0 - 0.92 * min(1.0, 1.5 * a); coatRough = mix(coatRough, 0.32, 0.55 * e); flake *= 1.0 - e;
    coatRough = mix(coatRough, max(coatRough, 0.085), 0.55 * u.z * min(1.0, coat));      // hairlines are finer than any pixel of a game: the mirror gets a soft skirt
}
// how much of a pane is covered with dust at p (car space): lay that much of vec3(0.30, 0.27, 0.22) as a dull surface over the glass. wipe: Wipe of vk_life.h as mat4 (its columns are its four rows of numbers)
float vgLifeGlass(float dust, vec3 p, bool rear, mat4 wipe[4], int wipes) {
    float clean = 0.0, rim = 0.0; for (int i = 0; i < wipes; ++i) { mat4 w = wipe[i]; if ((w[3].z > 0.5) != rear) continue; vec3 q = p - w[0].xyz, ry = cross(w[1].xyz, w[2].xyz); float X = dot(q, w[2].xyz), Y = dot(q, ry), r = length(vec2(X, Y)), t = clamp((r - w[1].w) / max(1e-4, w[2].w - w[1].w), 0.0, 1.0), d = (atan(Y, X) - mix(w[3].x, w[3].y, t)) * (w[0].w < 0.0 ? -1.0 : 1.0); if (d > 3.14159) d -= 6.28318; if (d < -0.4) d += 6.28318;
        float open = abs(w[0].w), inside = min(min(r - w[1].w, w[2].w - r), min(d * r, (open - d) * r)); clean = max(clean, smoothstep(-0.0015, 0.0025, inside)); rim = max(rim, exp(-abs(inside + 0.004) / 0.0045) * (d > -0.05 && d < open + 0.05 ? 1.0 : 0.0)); }
    float cloud = 0.5 * vgLifeGrit(p * 5.0) + 0.3 * vgLifeGrit(p * 19.0) + 0.2 * vgLifeGrit(p * 140.0), full = 0.13 * dust * (0.45 + 1.1 * cloud) + 0.5 * vgLifeSpeck(p * 80.0, 0.10 * dust, 0.16), wiped = 0.010 * dust * (0.3 + 1.4 * vgLifeGrit(p * vec3(7.0, 90.0, 7.0)));
    return clamp(full * (1.0 - clean) + wiped * clean + 0.16 * dust * rim * (1.0 - clean), 0.0, 1.0); }
)"; }
}  // namespace vg
