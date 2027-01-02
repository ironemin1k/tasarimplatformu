// renderer.cpp - preview renderer (see renderer.h)
#include "gl_loader.h"
#include "renderer.h"
#include "../core/vk_damage_glsl.h"
#include "../core/vk_light_glsl.h"
#include "vk_detail.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <unordered_map>

using namespace vg;

// ------------------------------------------------------------------ mat4 helpers (column major)
namespace {
struct M4 { float m[16]; };
M4 ident() { M4 r{}; r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1; return r; }
M4 mul(const M4& a, const M4& b) {
    M4 r{};
    for (int c = 0; c < 4; ++c)
        for (int rr = 0; rr < 4; ++rr) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + rr] * b.m[c * 4 + k];
            r.m[c * 4 + rr] = s;
        }
    return r;
}
M4 persp(float fovy, float asp, float n, float f) {
    M4 r{}; float t = 1.f / std::tan(fovy * 0.5f);
    r.m[0] = t / asp; r.m[5] = t; r.m[10] = (f + n) / (n - f); r.m[11] = -1; r.m[14] = 2 * f * n / (n - f);
    return r;
}
M4 ortho(float l, float rr, float b, float t, float n, float f) {
    M4 r = ident();
    r.m[0] = 2 / (rr - l); r.m[5] = 2 / (t - b); r.m[10] = -2 / (f - n);
    r.m[12] = -(rr + l) / (rr - l); r.m[13] = -(t + b) / (t - b); r.m[14] = -(f + n) / (f - n);
    return r;
}
void v3n(float* v) { float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) + 1e-12f; v[0] /= l; v[1] /= l; v[2] /= l; }
M4 lookAt(const float* e, const float* c, const float* up) {
    float f[3] = {c[0] - e[0], c[1] - e[1], c[2] - e[2]}; v3n(f);
    float s[3] = {f[1] * up[2] - f[2] * up[1], f[2] * up[0] - f[0] * up[2], f[0] * up[1] - f[1] * up[0]}; v3n(s);
    float u[3] = {s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0]};
    M4 r = ident();
    r.m[0] = s[0]; r.m[4] = s[1]; r.m[8] = s[2];
    r.m[1] = u[0]; r.m[5] = u[1]; r.m[9] = u[2];
    r.m[2] = -f[0]; r.m[6] = -f[1]; r.m[10] = -f[2];
    r.m[12] = -(s[0] * e[0] + s[1] * e[1] + s[2] * e[2]);
    r.m[13] = -(u[0] * e[0] + u[1] * e[1] + u[2] * e[2]);
    r.m[14] = (f[0] * e[0] + f[1] * e[1] + f[2] * e[2]);
    return r;
}
M4 trans(float x, float y, float z) { M4 r = ident(); r.m[12] = x; r.m[13] = y; r.m[14] = z; return r; }
M4 scl(float x, float y, float z) { M4 r = ident(); r.m[0] = x; r.m[5] = y; r.m[10] = z; return r; }
M4 rot(const float* axis, float a) {
    float x = axis[0], y = axis[1], z = axis[2]; float l = std::sqrt(x * x + y * y + z * z) + 1e-12f; x /= l; y /= l; z /= l;
    float c = std::cos(a), s = std::sin(a), t = 1 - c;
    M4 r = ident();
    r.m[0] = t * x * x + c; r.m[1] = t * x * y + s * z; r.m[2] = t * x * z - s * y;
    r.m[4] = t * x * y - s * z; r.m[5] = t * y * y + c; r.m[6] = t * y * z + s * x;
    r.m[8] = t * x * z + s * y; r.m[9] = t * y * z - s * x; r.m[10] = t * z * z + c;
    return r;
}

// ------------------------------------------------------------------ shaders
// The studio is a room: every light is a shape on its walls or ceiling. The cubemap is baked from
// kRoomC and looked up through the same box (envAt), so a highlight slides along the body as it
// would under real softboxes, and a flat door does not mirror one single texel.
const char* kEnvGLSL = R"(
uniform int uEnv;
const vec3 kRoomMin = vec3(-6.0, 0.0, -9.0), kRoomMax = vec3(6.0, 5.2, 9.0), kRoomC = vec3(0.0, 1.0, 0.0);
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) { float s = 0.0, a = 0.5; for (int i = 0; i < 5; ++i) { s += a * vnoise(p); p = p * 2.03 + 17.1; a *= 0.5; } return s; }
float band(float x, float a, float b, float s) { return smoothstep(a - s, a + s, x) * smoothstep(b + s, b - s, x); }

vec3 envStudio(vec3 d) {
    vec3 t = (mix(kRoomMin, kRoomMax, step(0.0, d)) - kRoomC) / (d + vec3(equal(d, vec3(0.0))) * 1e-5);
    float k = min(t.x, min(t.y, t.z)); vec3 p = kRoomC + d * k;
    if (k == t.y && d.y < 0.0) return vec3(0.05) / (1.0 + dot(p.xz, p.xz) / 16.0);
    if (k == t.y) {   // overhead softbox: brighter towards its long edges, so hood and roof get a gradient
        float ax = abs(p.x), az = abs(p.z);
        float m = smoothstep(1.95, 1.35, ax) * smoothstep(4.8, 3.2, az);
        float tube = smoothstep(0.16, 0.05, abs(ax - 1.15)) * smoothstep(4.6, 4.0, az);   // two light tubes: the thin lines on hood and roof
        vec3 c = vec3(1.0, 0.985, 0.965) * (m * mix(0.60, 0.90, smoothstep(0.0, 1.4, ax)) + 5.0 * tube);
        return c + vec3(0.10, 0.10, 0.105) * exp(-max(ax - 1.6, 0.0) * 0.9) + 0.015;
    }
    // Side walls: dark at the floor, a wash that grows with height and ends in a long bright strip with a
    // crisp upper edge. A door shows the gradient, the shoulder above it one clean unbroken line.
    float y = p.y, side = k == t.x ? smoothstep(8.6, 5.0, abs(p.z)) : smoothstep(3.9, 1.7, abs(p.x));
    float wash = smoothstep(0.15, 1.9, y); wash *= wash;
    float strip = smoothstep(1.55, 2.15, y) * smoothstep(2.50, 2.34, y), above = smoothstep(2.3, 2.5, y) * smoothstep(5.2, 2.4, y);
    vec3 tint = k == t.x ? vec3(0.95, 0.975, 1.0) : (p.z > 0.0 ? vec3(1.0, 0.965, 0.92) : vec3(0.88, 0.94, 1.0));
    float amp = k == t.x ? 1.0 : 0.30;   // no light strip on the end walls: a bonnet seen from the front mirrors them at a flat angle and turned white
    // a wide low box on each end wall, below what a bonnet mirrors: it draws the nose and the tail, also in dark paint
    float low = k == t.x ? 0.0 : smoothstep(0.10, 0.85, y) * smoothstep(1.95, 1.45, y) * smoothstep(5.2, 2.6, abs(p.x));
    return 0.022 + tint * (amp * side * (0.70 * wash * (1.0 - above) + (k == t.x ? 7.5 : 0.0) * strip + 0.16 * above) + 0.95 * low);
}
// what the camera sees behind the car: a dark cove with a glow that stays behind the subject
vec3 studioBackdrop(vec3 d, vec3 view) {
    vec2 h = normalize(d.xz + 1e-5), v = normalize(view.xz + 1e-5);
    float az = acos(clamp(dot(h, v), -1.0, 1.0)), y = max(d.y, 0.0);
    float glow = exp(-az * az * 5.5) * exp(-pow(y * 4.2, 1.4));
    return vec3(0.026, 0.028, 0.032) + vec3(0.205, 0.215, 0.238) * glow;
}

const vec3 kSunDir = vec3(0.5919, 0.4520, 0.6673);
vec3 envOutdoor(vec3 d) {
    float y = d.y, az = atan(d.z, d.x);
    float c = max(dot(d, kSunDir), 0.0);
    // sky: blue overhead, pale and warm at the horizon, warmer towards the sun
    vec3 sky = mix(vec3(0.88, 0.87, 0.85), vec3(0.36, 0.54, 0.84), smoothstep(0.0, 0.30, y));
    sky = mix(sky, vec3(0.075, 0.18, 0.46), smoothstep(0.16, 0.90, y));
    sky += vec3(1.0, 0.80, 0.55) * (0.30 * pow(c, 6.0) + 0.8 * pow(c, 60.0)) + vec3(1.0, 0.93, 0.80) * 6.0 * pow(c, 900.0);
    if (y > 0.0) {   // thin high clouds
        vec2 q = d.xz / (y + 0.14);
        float cl = smoothstep(0.46, 0.80, fbm(q * vec2(0.75, 1.5) + 3.7 + 0.6 * fbm(q * 2.1)));
        sky = mix(sky, vec3(1.25, 1.20, 1.14) + vec3(0.5, 0.36, 0.2) * pow(c, 5.0), cl * 0.80 * smoothstep(0.02, 0.22, y));
    }
    vec3 col = sky;
    // two ridges of hills in the haze
    for (int i = 0; i < 2; ++i) {
        float fi = float(i), u = az * (2.2 + 1.3 * fi) + 11.0 * fi;
        // the noise is not periodic: fade the seam at az = +-pi, which lies behind a cypress-free saddle
        float seam = smoothstep(3.14159, 2.6, abs(az));
        float h = (0.085 - 0.021 * fi) * (0.35 + 0.65 * seam * (0.75 * vnoise(vec2(u, 3.0 + fi)) + 0.25 * vnoise(vec2(u * 3.7, 9.0 + fi))) );
        vec3 near = mix(vec3(0.17, 0.19, 0.075), vec3(0.36, 0.29, 0.14), smoothstep(0.35, 0.7, vnoise(vec2(az * 26.0 + 7.0 * fi, y * 160.0))));
        vec3 hc = mix(near, vec3(0.60, 0.66, 0.74), 0.80 - 0.25 * fi) * (0.85 + 0.35 * max(0.0, cos(az - 0.845)));
        col = mix(col, hc, smoothstep(h + 0.0015, h - 0.0015, y));
    }
    // the edge of a wood round the test ground: the dark band that draws the shoulder and the sides of a car in its paint
    for (int i = 0; i < 2; ++i) {
        float fi = float(i), u = az * (7.0 + 5.0 * fi) + 31.0 * fi, seam = smoothstep(3.14159, 2.9, abs(az));
        float crown = 1.0 - abs(2.0 * fract(az * (34.0 + 17.0 * fi) + 2.0 * vnoise(vec2(u * 3.0, 4.0))) - 1.0);
        float h = (0.078 - 0.026 * fi) * (0.40 + 0.60 * seam * vnoise(vec2(u, 1.0 + fi))) + 0.013 * seam * sqrt(crown) * (0.4 + 0.6 * vnoise(vec2(u * 5.0, 7.0))) + 0.004 * seam * vnoise(vec2(az * 260.0, 3.0));
        float leaf = vnoise(vec2(az * 190.0, y * 260.0)) * 0.6 + 0.4 * vnoise(vec2(az * 60.0, y * 90.0));
        vec3 tree = mix(vec3(0.016, 0.026, 0.012), vec3(0.085, 0.105, 0.036), leaf * smoothstep(-0.03, 0.03, y - h + 0.035)) * (0.75 + 0.45 * max(0.0, -cos(az - 0.845)));
        col = mix(col, mix(tree, vec3(0.52, 0.60, 0.70), 0.20 - 0.14 * fi), smoothstep(h + 0.0022, h - 0.0022, y));
    }
    col = mix(col, vec3(0.13, 0.145, 0.055), smoothstep(0.012, 0.008, y));   // grass verge
    return mix(col, vec3(0.135, 0.13, 0.122), smoothstep(0.004, -0.004, y));
}
vec3 envNight(vec3 d) {
    float y = d.y, az = atan(d.z, d.x);
    vec3 col = mix(vec3(0.030, 0.026, 0.034), vec3(0.006, 0.010, 0.026), smoothstep(0.0, 0.55, y));
    col += vec3(0.42, 0.20, 0.085) * 0.30 * exp(-max(y, 0.0) * 9.0);   // glow of the city
    // the street runs along z: fronts of houses on both sides, open at its ends
    vec2 h = abs(normalize(d.xz + 1e-5)); float side = smoothstep(0.10, 0.45, h.x);
    float s = d.z / max(abs(d.x), 0.02), v = y / max(abs(d.x), 0.02);   // position on the front, unit: street half width
    float hs = d.x > 0.0 ? 0.0 : 31.0, lot = floor(s * 1.1 + hs);
    float top = 0.62 + 0.55 * hash12(vec2(lot, 5.0));
    float wall = side * smoothstep(top + 0.02, top - 0.02, v) * step(0.0, y) * smoothstep(9.0, 4.0, abs(s));
    vec3 front = vec3(0.020, 0.018, 0.021) * (0.6 + hash12(vec2(lot, 8.0)));
    vec2 wq = vec2(s * 5.5, v * 8.0), wi = floor(wq), wf = fract(wq); float wr = hash12(wi + hs);
    float win = band(wf.x, 0.24, 0.76, 0.06) * band(wf.y, 0.22, 0.80, 0.06) * step(0.26, v) * step(0.66, wr);
    front += mix(vec3(1.0, 0.60, 0.26), vec3(0.65, 0.80, 1.0), step(0.90, wr)) * win * (0.35 + 1.1 * fract(wr * 53.0));
    // lit shop windows at street level: the long broad lights that model the body sides
    float sl = s * 1.9 + hs, sr = hash12(vec2(floor(sl), 2.0)), sx = fract(sl), sy = (v - 0.03) / 0.185;
    float shop = band(sx, 0.07, 0.93, 0.02) * band(sy, 0.0, 1.0, 0.04) * step(0.30, sr);
    float goods = smoothstep(0.02, -0.02, sy - 0.22 - 0.38 * vnoise(vec2(sl * 13.0, 1.0)));   // what stands in the window
    vec3 sc = sr > 0.86 ? vec3(1.0, 0.36, 0.42) : (sr > 0.66 ? vec3(0.42, 0.72, 1.0) : vec3(1.0, 0.70, 0.40));
    front += sc * shop * (0.35 + 1.1 * fract(sr * 91.0)) * (0.35 + 0.95 * sy * sy) * (1.0 - 0.75 * goods) * (0.55 + 0.45 * step(0.03, abs(sx - 0.5)));
    col = mix(col, front, wall);
    // street lamps over both kerbs and over the car
    for (int i = -4; i <= 4; ++i) for (int k = -1; k <= 1; ++k) {
        vec3 l = normalize(vec3(k == 0 ? 0.0 : float(k) * 0.72, k == 0 ? 0.95 : 0.80, float(i) * 0.95 + (k == 0 ? 0.45 : 0.0)));
        float r = 1.0 - dot(d, l), w = k == 0 ? 0.0032 : 0.0011;
        col += (k == 0 ? vec3(0.80, 0.90, 1.0) * 4.0 : vec3(1.0, 0.70, 0.38) * 14.0) * (exp(-r / w) + 0.0035 * exp(-r / (w * 20.0)));
    }
    return mix(col, vec3(0.018, 0.016, 0.017), smoothstep(0.004, -0.004, y));
}

// A mountain road in the late morning: a retaining wall with a wood and a timber house above it on one side, a guard rail and
// the valley on the other. Every part stands at a true distance, so it moves as it should when the camera does; the paint of the
// car mirrors the same scene. Light: E(sun) = 10, sky about 1.2.
const vec3 kRoadSun = vec3(0.4060, 0.5300, 0.7446);
const float kWallX = -6.4, kRailX = 5.3;
vec3 roadSky(vec3 d) {
    float y = max(d.y, 0.0), c = max(dot(d, kRoadSun), 0.0);
    vec3 sky = mix(vec3(0.60, 0.72, 0.86), vec3(0.23, 0.42, 0.76), smoothstep(0.0, 0.22, y)); sky = mix(sky, vec3(0.075, 0.18, 0.47), smoothstep(0.15, 0.85, y));
    sky += vec3(1.0, 0.90, 0.72) * (0.10 * pow(c, 8.0) + 0.45 * pow(c, 90.0)) + vec3(1.0, 0.95, 0.86) * 60.0 * smoothstep(0.99985, 0.99992, c);
    vec2 q = d.xz / (y + 0.16); float w = fbm(q * 0.8 + 5.3), n = fbm(q * vec2(1.5, 1.9) + 1.4 * w + 2.0), cl = smoothstep(0.50, 0.68, n) * smoothstep(0.02, 0.16, y);
    float body = smoothstep(0.52, 0.90, n);      // thick middles are greyer than the lit edges
    return mix(sky, mix(vec3(1.28, 1.26, 1.22), vec3(0.62, 0.67, 0.76), 0.75 * body), 0.88 * cl);
}
vec3 haze(vec3 c, float t) { return mix(c, vec3(0.50, 0.62, 0.78), 1.0 - exp(-t * 0.0032)); }
// one row of trees standing in the plane x = X; a: how much of it covers the ray
vec4 treeRow(vec3 o, vec3 d, float X, float base, float tall, float seed) {
    float t = (X - o.x) / d.x; if (t <= 0.0) return vec4(0.0);
    vec3 p = o + d * t; float u = p.z; if (p.y > base + tall * 1.35 || p.y < base - 6.0) return vec4(0.0);
    float near = clamp(16.0 / t, 0.0, 1.0);
    float crown = 1.0 - pow(abs(2.0 * fract(u / (0.62 * tall) + 0.7 * vnoise(vec2(u * 0.11, seed))) - 1.0), 2.2);
    float h = base + tall * (0.42 + 0.34 * vnoise(vec2(u * 0.21 + seed, 1.3)) + 0.34 * crown * (0.5 + 0.5 * vnoise(vec2(floor(u / (0.62 * tall)), seed))));
    float k0 = 3.1 / sqrt(tall), w1 = clamp(26.0 / t, 0.0, 1.0), w2 = clamp(11.0 / t, 0.0, 1.0);
    // boughs, sprays, leaves: each only while it is larger than a pixel
    float clump = fbm(vec2(u, p.y * 1.15) * k0 + seed), spray = mix(0.5, vnoise(vec2(u * 1.1 + 0.6 * p.y, p.y * 1.7) * 7.0 + seed), w1), leaf = mix(0.5, vnoise(vec2(u + 0.4 * p.y, p.y * 1.3) * 21.0 + seed), w1), fine = mix(0.5, vnoise(vec2(u - 0.5 * p.y, p.y) * 58.0 + seed), w2);
    float edge = h - p.y + (clump - 0.5) * 0.46 * tall + (spray - 0.5) * 0.85 + (leaf - 0.5) * 0.45 + (fine - 0.5) * 0.24;
    float a = smoothstep(-0.03 - 0.005 * t, 0.05 + 0.005 * t, edge) * smoothstep(0.13, 0.17, clump * 0.8 + 0.16 * leaf + 0.10 * fine + clamp(edge, 0.0, 1.0) * 0.30);
    // light comes from above and in front: the upper side of every bough catches it, what lies between boughs is nearly black
    float up = clump - fbm(vec2(u - 0.10 * tall * 0.25, p.y * 1.15 + 0.16 * sqrt(tall)) * k0 + seed);
    float lit = clamp(0.40 + 2.6 * up + 1.15 * (spray - 0.5) + 0.75 * (leaf - 0.5) + 0.55 * (fine - 0.5) + 0.9 * (clump - 0.5), 0.0, 1.0); lit *= lit;
    vec3 hue = mix(vec3(0.092, 0.118, 0.034), vec3(0.046, 0.078, 0.027), smoothstep(0.3, 0.7, vnoise(vec2(u * 0.16 + seed, 7.0))));
    vec3 c = mix(hue * 0.10, hue * 3.0, lit); c = mix(c, vec3(dot(c, vec3(0.33))), 0.12); c *= 0.40 + 0.60 * smoothstep(-0.5, 2.2, p.y - base + 0.4 * tall * (clump - 0.4));
    return vec4(haze(c, t), a);
}
vec3 roadScene(vec3 o, vec3 d) {
    vec3 col = roadSky(d); float az = atan(d.z, d.x), el = d.y;
    for (int i = 0; i < 3; ++i) {   // ridges, the farthest first
        float f = float(i), h = 0.150 - 0.047 * f, r = h * (0.35 + 0.65 * (0.72 * vnoise(vec2(cos(az), sin(az)) * (2.6 + 1.6 * f) + 9.0 * f + 20.0) + 0.28 * vnoise(vec2(cos(az), sin(az)) * (11.0 + 5.0 * f) + 3.0 * f + 40.0)));
        float wood = vnoise(vec2(az * (90.0 + 60.0 * f), el * 420.0)); vec3 c = mix(vec3(0.045, 0.075, 0.025), vec3(0.17, 0.20, 0.070), wood);
        col = mix(col, haze(c, 900.0 - 370.0 * f), smoothstep(r + 0.0016, r - 0.0016, el));
    }
    vec4 k;
    if (d.x < -1e-4) {
        for (int i = 0; i < 3; ++i) { float f = float(i); k = treeRow(o, d, -30.0 + 9.5 * f, 5.4 - 1.6 * f, 11.0 - 2.6 * f, 13.0 * f + 3.0); col = mix(col, k.rgb, k.a); }
        {   // the house: weathered boards under a low tiled roof
            float t = (-8.9 - o.x) / d.x; vec3 p = o + d * t; float z0 = -15.5, z1 = -7.2;
            float roof = 5.05 + 0.02 * sin(p.z * 21.0);
            float tr = (-8.1 - o.x) / d.x; vec3 r = o + d * tr;   // the eaves stand out, the tiles climb behind them
            if (r.z > z0 - 0.7 && r.z < z1 + 0.7 && r.y > 4.95 && r.y < 6.75) {
                float row = fract((r.y - 5.05) * 5.2), cx = abs(fract(r.z * 3.6) - 0.5); vec3 c = vec3(0.095, 0.092, 0.090) * (0.80 + 0.35 * smoothstep(0.05, 0.40, cx)) * (0.75 + 0.35 * smoothstep(0.0, 0.25, row)) * (0.8 + 0.4 * vnoise(r.zy * 3.0));
                if (r.y < 5.08) c = vec3(0.060, 0.045, 0.035);
                col = haze(c * 2.4, tr);
            } else if (p.z > z0 && p.z < z1 && p.y > 1.6 && p.y < roof) {
                float b = p.z / 0.155, id = floor(b), e = smoothstep(0.03, 0.10, min(fract(b), 1.0 - fract(b)));
                vec3 c = mix(vec3(0.070, 0.050, 0.036), vec3(0.125, 0.095, 0.070), hash12(vec2(id, 3.0))) * (0.72 + 0.5 * vnoise(vec2(b * 3.0, p.y * 0.8))) * mix(0.35, 1.0, e);
                c *= 1.0 - 0.70 * smoothstep(4.0, 4.95, p.y);      // shade of the eaves
                vec2 w = vec2((p.z + 11.6) / 1.5, (p.y - 3.05) / 0.95);
                if (abs(w.x) < 1.0 && abs(w.y) < 1.0) { vec2 g = abs(fract(vec2(w.x * 2.0, w.y)) - 0.5); c = max(g.x, g.y) > 0.455 || max(abs(w.x), abs(w.y)) > 0.94 ? vec3(0.34, 0.33, 0.30) : vec3(0.10, 0.13, 0.16) + 0.12 * vnoise(p.zy * 2.0); }
                col = haze(c * 2.0, t);
            }
        }
        k = treeRow(o, d, -7.6, 2.05, 1.9, 61.0); col = mix(col, k.rgb, k.a);
        float t = (kWallX - o.x) / d.x; vec3 p = o + d * t;
        if (p.y < 2.28) {   // the wall: courses of cast blocks, streaked and mossy, a coping on top, weeds at its foot
            float near = clamp(18.0 / t, 0.0, 1.0); vec2 b = vec2(p.z / 0.92, p.y / 0.42); float row = floor(b.y); b.x += 0.5 * mod(row, 2.0) + 0.0; vec2 f = fract(b), id = vec2(floor(b.x), row);
            float m = min(min(f.x, 1.0 - f.x) * 0.92, min(f.y, 1.0 - f.y) * 0.42), joint = smoothstep(0.004, 0.022, m), face = smoothstep(0.02, 0.10, m);
            float grain = mix(0.5, vnoise(p.zy * 24.0), near), blot = fbm(p.zy * vec2(0.55, 0.9) + 4.0), run = fbm(vec2(p.z * 2.6, p.y * 0.30) + 9.0);
            vec3 c = vec3(0.36, 0.345, 0.315) * (0.74 + 0.36 * hash12(id)) * (0.78 + 0.34 * grain) * mix(0.86, 1.06, face); c *= mix(1.0, 0.52, smoothstep(0.48, 0.74, run) * smoothstep(0.1, 1.9, p.y));
            c = mix(c, vec3(0.085, 0.105, 0.040), 0.62 * smoothstep(0.52, 0.80, blot + 0.16 * smoothstep(0.7, 0.0, p.y) + 0.34 * (grain - 0.5) + 0.22 * (vnoise(p.zy * 7.0) - 0.5)));
            c = mix(vec3(0.050, 0.050, 0.044), c, mix(1.0, joint, near));
            if (p.y > 2.12) c = vec3(0.42, 0.405, 0.37) * (0.75 + 0.35 * grain) * mix(0.7, 1.0, smoothstep(0.45, 0.65, vnoise(p.zy * vec2(1.7, 3.0)))); else c *= mix(0.45, 1.0, smoothstep(2.12, 1.98, p.y));
            c *= 1.72 * (0.62 + 0.38 * smoothstep(0.0, 0.55, p.y));
            float weed = 0.08 + 0.30 * vnoise(vec2(p.z * 1.4, 2.0)) * vnoise(vec2(p.z * 11.0, 5.0)) + 0.10 * vnoise(vec2(p.z * 43.0, 1.0));
            c = mix(c, mix(vec3(0.05, 0.075, 0.020), vec3(0.24, 0.28, 0.085), vnoise(p.zy * vec2(31.0, 9.0))), smoothstep(0.03, -0.03, p.y - weed));
            col = haze(c, t);
        }
    } else if (d.x > 1e-4) {
        k = treeRow(o, d, 46.0, -9.0, 12.0, 27.0); col = mix(col, k.rgb, k.a);
        k = treeRow(o, d, 21.0, -5.5, 6.6, 41.0); col = mix(col, k.rgb, k.a);
        k = treeRow(o, d, 7.4, -1.1, 1.6, 77.0); col = mix(col, k.rgb, k.a);
        float t = (kRailX - o.x) / d.x; vec3 p = o + d * t; float post = abs(fract(p.z / 2.0) - 0.5) * 2.0;
        if (p.y < 0.66 && post < 0.055) col = haze(vec3(0.55, 0.56, 0.57), t);
        if (p.y > 0.47 && p.y < 0.80) { float v = (p.y - 0.47) / 0.33, wave = 0.55 + 0.45 * cos(v * 12.566); col = haze(vec3(0.62, 0.64, 0.66) * mix(0.42, 1.35, wave) * (0.9 + 0.2 * vnoise(vec2(p.z * 0.9, 1.0))), t); }
    }
    for (int i = 0; i < 4; ++i) {   // concrete poles with their wires
        vec2 q = vec2(-5.75, i == 0 ? -4.4 : i == 1 ? -31.0 : i == 2 ? 24.0 : 52.0) - o.xz; float a = dot(q, d.xz) / dot(d.xz, d.xz); if (a <= 0.0) continue;
        vec2 m = q - d.xz * a; float r = length(m), y = o.y + d.y * a, w = 0.125 - 0.006 * y;
        if (y < 9.4) { float s = clamp((q.x * d.z - q.y * d.x) / length(d.xz) / w, -1.0, 1.0); col = mix(col, haze(vec3(0.40, 0.385, 0.355) * (0.42 + 1.15 * max(0.0, 0.55 - 0.6 * s)), a), smoothstep(w + 0.004, w - 0.004, r)); }
        if (abs(y - 8.7) < 0.06 && r < 0.75) col = haze(vec3(0.20, 0.19, 0.18), a);
    }
    if (d.x < -1e-4) for (int i = 0; i < 3; ++i) {
        float t = (-5.75 - 0.5 * float(i - 1) - o.x) / d.x; vec3 p = o + d * t; float s = fract((p.z + 4.4) / 26.6), y = 8.75 - 2.2 * s * (1.0 - s) * 1.3, w = 0.014 + 0.0007 * t;
        if (t < 90.0) col = mix(col, vec3(0.03), 0.8 * smoothstep(w, 0.3 * w, abs(p.y - y)));
    }
    if (d.y < 0.0) {   // the ground, for what mirrors it; the floor itself is drawn finer
        float t = -o.y / d.y; vec3 p = o + d * t; if (p.x > kWallX && p.x < kRailX) col = haze(vec3(0.27, 0.262, 0.25) * (abs(p.x + 2.75) < 0.07 ? 3.0 : 1.0), t);
    }
    return col;
}
// A scanned road (Poly Haven, CC0): a panorama laid on the ground and on a dome round it, so that it moves as it should when the
// camera does, and the paint mirrors the very trees that stand behind the car. Its own sun is taken out: the sun of the scene shines instead.
uniform sampler2D uPano;
uniform vec4 uPanoAt;            // height of the camera that saw it, radius of the dome, turn, width in texels (negative: mirrored)
uniform vec3 uSkyPart, uSunPart; // what sky and sun give to the light on open ground
float panoLod(vec3 D) { return max(0.0, log2(max(length(dFdx(D)), length(dFdy(D))) * abs(uPanoAt.w) / 6.2831853)); }
vec3 panoLook(vec3 D, float lod) {
    vec2 uv = vec2(uPanoAt.z + sign(-uPanoAt.w) * atan(D.x, D.z) / 6.2831853, acos(clamp(D.y, -1.0, 1.0)) / 3.14159265);
    vec3 c = textureLod(uPano, uv, lod).rgb; c *= c; return c / (1.004 - c);
}
// where the ray meets the ground or the dome, seen from where the panorama was taken; hit.w: 1 on the ground
vec3 panoDir(vec3 o, vec3 d, out vec4 hit) {
    float R = uPanoAt.y; o.y = max(o.y, 0.0);
    if (d.y < -1e-4) { vec3 p = o - d * (o.y / d.y); if (dot(p.xz, p.xz) < R * R) { hit = vec4(p, 1.0); return normalize(p - vec3(0.0, uPanoAt.x, 0.0)); } }
    float b = dot(o, d); vec3 p = o + d * (sqrt(max(b * b - dot(o, o) + R * R, 0.0)) - b); hit = vec4(p, 0.0);
    return normalize(p - vec3(0.0, uPanoAt.x, 0.0));
}
vec3 envColor(vec3 d) {
    if (uEnv == 4) { vec4 h; return panoLook(panoDir(kRoomC, d, h), 2.0) * vec3(1.12, 1.0, 0.76); }      // the eye takes most of the sky's blue away
    return uEnv == 3 ? roadScene(kRoomC, d) : uEnv == 1 ? envOutdoor(d) : (uEnv == 2 ? envNight(d) : envStudio(d));
}
)";

const char* kQuadVS = R"(#version 330 core
out vec2 vUV;
void main() { vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); vUV = p; gl_Position = vec4(p * 2.0 - 1.0, 1.0, 1.0); }
)";

const char* kFaceGLSL = R"(
in vec2 vUV; out vec4 frag;
uniform int uFace;
vec3 faceDir(int f, vec2 uv) {
    vec2 p = uv * 2.0 - 1.0;
    if (f == 0) return normalize(vec3(1, -p.y, -p.x));
    if (f == 1) return normalize(vec3(-1, -p.y, p.x));
    if (f == 2) return normalize(vec3(p.x, 1, p.y));
    if (f == 3) return normalize(vec3(p.x, -1, -p.y));
    if (f == 4) return normalize(vec3(p.x, -p.y, 1));
    return normalize(vec3(-p.x, -p.y, -1));
}
float radInv(uint b) { b = (b << 16u) | (b >> 16u); b = ((b & 0x55555555u) << 1u) | ((b & 0xAAAAAAAAu) >> 1u); b = ((b & 0x33333333u) << 2u) | ((b & 0xCCCCCCCCu) >> 2u); b = ((b & 0x0F0F0F0Fu) << 4u) | ((b & 0xF0F0F0F0u) >> 4u); b = ((b & 0x00FF00FFu) << 8u) | ((b & 0xFF00FF00u) >> 8u); return float(b) * 2.3283064365386963e-10; }
vec3 ggx(vec2 xi, float r) {
    float a = r * r, phi = 6.2831853 * xi.x, ct = sqrt((1.0 - xi.y) / (1.0 + (a * a - 1.0) * xi.y)), st = sqrt(1.0 - ct * ct);
    return vec3(cos(phi) * st, sin(phi) * st, ct);
}
)";
const char* kEnvBakeFS = R"(
void main() {   // 2 x 2 per texel: the thin lines of the environments must not alias into the reflections
    vec2 o = fwidth(vUV) * 0.25; vec3 c = vec3(0.0);
    for (int i = 0; i < 4; ++i) c += envColor(faceDir(uFace, vUV + o * vec2((i & 1) * 2 - 1, (i & 2) - 1)));
    frag = vec4(c * 0.25, 1.0);
}
)";
const char* kPrefilterFS = R"(
uniform float uRough; uniform samplerCube uEnvMap; uniform float uBaseRes; uniform int uCount;
void main() {
    vec3 N = faceDir(uFace, vUV);
    if (uRough < 0.01) { frag = vec4(textureLod(uEnvMap, N, 0.0).rgb, 1.0); return; }
    vec3 up = abs(N.z) < 0.999 ? vec3(0, 0, 1) : vec3(1, 0, 0), T = normalize(cross(up, N)), B = cross(N, T);
    vec3 acc = vec3(0.0); float w = 0.0;
    for (int i = 0; i < uCount; ++i) {
        vec3 h = ggx(vec2((float(i) + 0.5) / float(uCount), radInv(uint(i))), uRough);
        vec3 H = T * h.x + B * h.y + N * h.z, L = 2.0 * h.z * H - N;
        float nl = dot(N, L);
        if (nl > 0.0) {
            float a = uRough * uRough, d = h.z * h.z * (a * a - 1.0) + 1.0;
            float pdf = a * a / (3.14159 * d * d) * 0.25 + 1e-4, sa = 1.0 / (float(uCount) * pdf), sx = 4.0 * 3.14159 / (6.0 * uBaseRes * uBaseRes);
            acc += textureLod(uEnvMap, L, max(0.5 * log2(sa / sx) + 1.0, 0.0)).rgb * nl; w += nl;
        }
    }
    frag = vec4(acc / max(w, 1e-4), 1.0);
}
)";

const char* kLUTFS = R"(
void main() {
    float nv = max(vUV.x, 1e-3), r = vUV.y;
    vec3 V = vec3(sqrt(1.0 - nv * nv), 0, nv); float A = 0.0, B = 0.0; float a = r * r;
    for (uint i = 0u; i < 256u; ++i) {
        vec3 H = ggx(vec2(float(i) / 256.0, radInv(i)), r), L = normalize(2.0 * dot(V, H) * H - V);
        float nl = max(L.z, 0.0), nh = max(H.z, 0.0), vh = max(dot(V, H), 0.0);
        if (nl > 0.0) {
            float k = a / 2.0; float gv = nv / (nv * (1.0 - k) + k), gl = nl / (nl * (1.0 - k) + k);
            float G = gv * gl; float Gv = G * vh / (nh * nv); float Fc = pow(1.0 - vh, 5.0);
            A += (1.0 - Fc) * Gv; B += Fc * Gv;
        }
    }
    frag = vec4(A / 256.0, B / 256.0, 0, 1);
}
)";

// Light arriving at the floor and the light the floor sends back up. Shared by the floor itself and
// by the car, whose lower half mirrors the floor next to it.
const char* kFloorGLSL = R"(
uniform samplerCube uSpec; uniform float uMaxLod; uniform int uFrame;
uniform sampler2DShadow uShadow; uniform mat4 uLightVP; uniform float uShSpread; // filter radius, texels
uniform vec3 uSunDir, uSunCol;
uniform sampler2D uContact; uniform vec4 uCBox;      // floor openness under and around the car; min xz, 1 / size
uniform vec3 uFloorBase; uniform float uPool;        // albedo, radius of the pool of light (0: endless)
uniform vec4 uHead; uniform vec2 uTail;              // half spacing, z, height, strength; z, strength
float shadowTap(vec3 p, float spread, int n) {
    if (any(greaterThan(abs(p - 0.5), vec3(0.5)))) return 1.0;
    float s = 0.0, rot = float(uFrame) * 2.399963;   // turned every frame: the accumulated picture has no steps
    for (int i = 0; i < n; ++i) {
        float a = float(i) * 2.399963 + rot, r = sqrt((float(i) + 0.5) / float(n)) * spread / 2048.0;
        s += texture(uShadow, vec3(p.xy + r * vec2(cos(a), sin(a)), p.z - 0.0012 - spread * 2.5e-5));
    }
    return s / float(n);
}
float shadowAt(vec3 wp, float spread, int n) { return shadowTap((uLightVP * vec4(wp, 1.0)).xyz * 0.5 + 0.5, spread, n); }
float openAt(vec2 p) { return texture(uContact, (p - uCBox.xy) * uCBox.zw).r; }
float poolAt(vec2 p) { if (uPool <= 0.0) return 1.0; float q = 1.0 + dot(p, p) / (uPool * uPool); return 1.0 / (q * q); }
vec3 beamAt(vec2 p) {   // head lamps on the road ahead, tail lamps behind
    vec3 c = vec3(0.0);
    if (uHead.w > 0.0) for (int i = -1; i <= 1; i += 2) {
        vec2 q = p - vec2(float(i) * uHead.x, uHead.y); float r2 = dot(q, q) + uHead.z * uHead.z, a = atan(q.x, max(q.y, 1e-3));
        c += vec3(1.0, 0.95, 0.86) * uHead.w * exp(-a * a * 7.0) * smoothstep(0.1, 2.2, q.y) / pow(r2, 0.75);
    }
    if (uTail.y > 0.0) { vec2 q = p - vec2(0.0, uTail.x); q.x = max(abs(q.x) - uHead.x, 0.0); c += vec3(1.0, 0.03, 0.015) * uTail.y * smoothstep(0.12, -1.7, q.y) / (1.0 + 2.5 * dot(q, q)); }
    return c;
}
// diffuse light leaving the floor; up: sky light on an open floor
vec3 floorLight(vec2 p, vec3 up, float sun) {
    return uFloorBase * (up * openAt(p) * poolAt(p) + uSunCol * uSunDir.y * sun / 3.14159 + beamAt(p));
}
// the scanned ground holds its own light: the car only takes from it
vec3 groundShade(vec2 p, float sun) { return uSkyPart * openAt(p) + uSunPart * sun; }
)";

const char* kPBRVS = R"(
layout(location=0) in vec3 aP; layout(location=1) in vec3 aN; layout(location=2) in vec2 aUV;
layout(location=3) in vec4 aD;      // damage: DamagePaint (uWreck 0: none)
layout(location=4) in vec4 aOpen; layout(location=5) in vec4 aOpen2;      // openness of vk_light_glsl.h: everything shut; everything open
layout(location=6) in vec4 aLife; uniform int uLived; out vec4 vLife;      // where dust, road film, swirls and chips go (vk_life.h)
uniform mat4 uModel, uVP; uniform mat4 uSway; uniform int uMirrorY, uWreck, uSways; uniform samplerCube uSpec; uniform float uMaxLod; out vec4 vD;
uniform int uOpenOn; uniform float uOpenMix; out vec4 vOpen;
uniform vec4 uFlat; uniform vec2 uFlatR;      // a burst tyre: hub and how far it has sunk; radius (0: whole)
centroid out vec3 vP; centroid out vec3 vN; out vec3 vNs; out vec2 vUV; out vec3 vO; out vec3 vON; flat out vec3 vUp;
void main() {
    vO = aP; vON = aN;
    vec3 p = aP, n = aN; if (uSways == 1) p = vgSway(aP, n, aD.z, uSway);
    vec4 w = uModel * vec4(p, 1.0);
    n = mat3(uModel) * n;
    w.xyz = vgFlatTyre(w.xyz, n, uFlat.xyz, uFlatR.x, uFlat.w); vD = uWreck == 1 ? aD : vec4(0.0); vLife = uLived == 1 ? aLife : vec4(0.0);
    vec4 o = uOpenOn == 0 ? vec4(1.0, 0.5, 0.5, 0.5) : uOpenOn == 2 ? mix(aOpen, aOpen2, uOpenMix) : aOpen; vOpen = vec4(o.x, mat3(uModel) * (o.yzw * 2.0 - 1.0));
    vP = w.xyz; vN = vNs = n; vUV = aUV; vUp = textureLod(uSpec, vec3(0, 1, 0), uMaxLod).rgb;
    if (uMirrorY == 1) w.y = -w.y;
    gl_Position = uVP * w;
}
)";

// MIRROR: the car as the floor sees it. It is shaded from the mirrored camera (uCam), so the picture
// in the floor is the true reflection, not the front of the car turned upside down.
const char* kPBRFS = R"(
centroid in vec3 vP; centroid in vec3 vN; in vec3 vNs; in vec2 vUV; in vec3 vO; in vec3 vON; flat in vec3 vUp; in vec4 vD; in vec4 vOpen; uniform int uOpenOn; uniform vec3 uCarTone;
in vec4 vLife; uniform vec4 uLife; uniform mat4 uWipe[4]; uniform int uWipes, uWheelPart, uRearGlass;
#ifdef MIRROR
layout(location=0) out vec4 frag; layout(location=1) out vec4 fragH;
#else
layout(location=0, index=0) out vec4 frag; layout(location=0, index=1) out vec4 fragT;   // light added, light let through
#endif
uniform mat4 uModel; uniform sampler2D uDetail, uTone; uniform int uDetailKind; uniform float uDetailTile, uDetailTurns, uToneOn, uDetailVar; uniform vec4 uSection;
// the same coordinates as applyDetailUVs (core/vk_detail.cpp), per pixel; T and B: directions of growing u and v
vec4 detailAt(out vec3 T, out vec3 B, out vec3 tone, out float lost) {      // lost: share of the relief that is finer than the picture
    vec3 n = abs(normalize(vON)); vec2 uv, texel;
    float px = max(length(dFdx(vO)), length(dFdy(vO)));
    if (uDetailTurns < 0.5) {
        if (n.x >= n.y && n.x >= n.z) { uv = vO.zy; T = vec3(0, 0, 1); B = vec3(0, 1, 0); }
        else if (n.y >= n.z) { uv = vO.xz; T = vec3(1, 0, 0); B = vec3(0, 0, 1); }
        else { uv = vO.xy; T = vec3(1, 0, 0); B = vec3(0, 1, 0); }
        uv /= uDetailTile; texel = vec2(float(textureSize(uDetail, 0).x) / uDetailTile);
    } else {
        float r = max(length(vO.yz), 1e-4); vec2 d = vO.yz / r;
        T = vec3(0.0, -d.y, d.x); B = vec3(0.0, d);
        float v = (r - uSection.x) / max(uSection.y - uSection.x, 1e-4), span = uSection.y - uSection.x;
        if (uDetailKind == 5 || uDetailKind == 29) {
            if (v > 0.85 && n.x < 0.75) { v = 0.5 + 0.5 * clamp((vO.x - uSection.z) / (uSection.w - uSection.z), 0.001, 0.999); B = vec3(1, 0, 0); span = 2.0 * (uSection.w - uSection.z); }
            else { v = 0.5 * min(v, 0.999); span *= 2.0; }
        }
        uv = vec2(atan(vO.z, vO.y) / 6.2831853 * uDetailTurns, v);
        texel = float(textureSize(uDetail, 0).x) * vec2(uDetailTurns / (6.2831853 * r), 1.0 / span);
    }
    tone = vec3(1.0);
    if (uToneOn > 0.0) { vec3 c = textureLod(uTone, uv, max(0.0, log2(px * max(texel.x, texel.y) * float(textureSize(uTone, 0).x) / float(textureSize(uDetail, 0).x)) - 0.5)).rgb; tone = 2.0 * c * c; }
    float lod = max(0.0, log2(px * max(texel.x, texel.y)) - 0.5); lost = clamp(lod * 0.25, 0.0, 1.0);
    return textureLod(uDetail, uv, lod);
}
uniform vec3 uCam, uBase, uEmis; uniform float uMetal, uRough, uCC, uCCR, uFlake, uPearl, uOpacity, uEmisK;
uniform sampler2D uLUT, uAO; uniform vec4 uAOScale;   // pixel -> AO texel, last AO texel; x = 0: no AO
uniform float uSunSpec, uInside; uniform int uTransparent, uMatKind, uShell;   // uShell: a panel of a wreck, 1 sheet, 2 plastic. uInside: the picture is taken from inside the cabin
uniform float uHighlight, uZebra; uniform int uTurned;
uniform sampler2D uPaneTex; uniform int uPaneN; uniform vec4 uPaneC[3], uPaneR[3], uPaneU[3];   // mirror panes seen from a seat: middle and reach, axes over their half size
vec3 hash33(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.xxy + p.yxx) * p.zyx); }
float fresnel(float c) { float k = 1.0 - c; return k * k * k * k * k; }
float D_GGX(float nh, float a) { float a2 = a * a; float d = nh * nh * (a2 - 1.0) + 1.0; return a2 / (3.14159 * d * d); }
// half resolution AO, picked by depth so a near edge never darkens what is far behind it
float aoAt() {
    if (uAOScale.x == 0.0) return 1.0;
    float z = 1.0 / gl_FragCoord.w; vec2 q = gl_FragCoord.xy * uAOScale.xy - 0.5; ivec2 b = ivec2(floor(q)); vec2 f = q - vec2(b);
    float s = 0.0, w = 0.0;
    for (int i = 0; i < 4; ++i) {
        ivec2 o = ivec2(i & 1, i >> 1); vec2 t = texelFetch(uAO, clamp(b + o, ivec2(0), ivec2(uAOScale.zw)), 0).rg;
        vec2 l = mix(1.0 - f, f, vec2(o)); float k = (l.x * l.y + 0.02) / (0.004 + abs(t.g - z) / z);
        s += t.r * k; w += k;
    }
    return s / w;
}
// environment seen from P along R; below the horizon it is the floor, dark under the car
vec3 envAt(vec3 P, vec3 R, float rough) {
    vec3 D = R;
    if (uEnv == 4) {     // a clear mirror looks into the panorama itself, a dull one into the blurred cube
        vec4 h; D = panoDir(P, R, h); float dull = smoothstep(0.14, 0.30, rough), px = panoLod(D); vec3 c = vec3(0.0);
        if (dull < 1.0) c = panoLook(D, max(px, log2(1.0 + rough * rough * abs(uPanoAt.w) * 0.20))) * vec3(1.05, 1.0, 0.90);
        if (dull > 0.0) c = mix(c, textureLod(uSpec, D, rough * uMaxLod).rgb, dull);
        float e = 0.015 + 0.5 * rough; vec2 g = h.w > 0.5 ? h.xz : P.xz + R.xz * min(max(P.y, 0.0) / max(-R.y, 0.03), 40.0);
        if (R.y < e) c *= mix(vec3(1.0), groundShade(g, shadowAt(vec3(g.x, 0.0, g.y), 8.0, 1)), smoothstep(e, -e, R.y));
        return c;
    }
    if (uEnv == 0) {
        vec3 t = (mix(kRoomMin, kRoomMax, step(0.0, R)) - P) / (R + vec3(equal(R, vec3(0.0))) * 1e-5);
        D = normalize(mix(R, normalize(P + R * max(min(t.x, min(t.y, t.z)), 0.0) - kRoomC), 1.0 - 0.7 * rough));
    } else if (uEnv == 3) {
        float t = ((R.x < 0.0 ? kWallX - 1.0 : 9.0) - P.x) / (abs(R.x) < 1e-4 ? 1e-4 : R.x); D = normalize(P + R * min(t, 60.0) - kRoomC);
    }
    vec3 c = textureLod(uSpec, D, rough * uMaxLod).rgb;
    float e = 0.015 + 0.5 * rough;
    if (R.y < e) {
        vec2 h = P.xz + R.xz * min(max(P.y, 0.0) / max(-R.y, 0.03), 40.0);
        c = mix(c, floorLight(h, vUp, uSunSpec > 0.0 ? shadowAt(vec3(h.x, 0.0, h.y), 8.0, 1) : 1.0), smoothstep(e, -e, R.y));
    }
    return c;
}
// what a surface inside the car mirrors for somebody who sits there: the world only through the windows, else roof lining and trim
uniform vec3 uCabMin, uCabMax;       // the windows' box: sill to roof, screen to screen
vec3 cabinAt(vec3 P, vec3 R, float rough, vec3 fill) {
    vec3 c = clamp(P, vec3(uCabMin.x, uCabMin.y - 0.8, uCabMin.z) + 0.02, uCabMax - 0.02), t = (mix(vec3(uCabMin.x, -9.0, uCabMin.z), uCabMax, step(0.0, R)) - c) / (R + vec3(equal(R, vec3(0.0))) * 1e-5);
    float k = min(t.x, min(t.y, t.z)), w = 0.03 + 0.5 * rough; vec3 h = c + R * k;
    float open = smoothstep(uCabMin.y - w, uCabMin.y + w, h.y) * smoothstep(uCabMax.y + 0.4 * w, uCabMax.y - 0.06 - w, h.y);
    float a = abs(h.z - mix(uCabMin.z, uCabMax.z, 0.47)); open *= mix(1.0, smoothstep(0.02, 0.05 + w, a), step(k, t.x) * step(t.x, k));      // the pillar between the doors
    vec3 trim = fill * mix(0.20, 0.55, smoothstep(-0.1, 0.5, R.y));
    return open > 0.0 ? mix(trim, envAt(P, R, rough), open) : trim;
}
void main() {
    vec3 N = normalize(vN), Ng = N;
    vec3 V = normalize(uCam - vP);
    // Normals that turn within a pixel widen the lobe (specular antialiasing): thin chrome frames
    // give a steady grey-white line instead of single white dots.
    vec3 Ns = normalize(vNs), nx = dFdx(Ns), ny = dFdy(Ns); float wide = min(0.5 * (dot(nx, nx) + dot(ny, ny)), 0.10);
    float dRough = 1.0, dOcc = 1.0; vec3 dTone = vec3(1.0);
#ifndef MIRROR
    if (uDetailKind > 0) {
        vec3 T, B; float lost; vec4 d = detailAt(T, B, dTone, lost); wide = min(wide + uDetailVar * lost, 0.18);
        vec2 s = d.xy * 2.0 - 1.0;
        mat3 M = mat3(uModel); T = M * T; B = M * B;
        N = normalize(N * sqrt(max(0.05, 1.0 - dot(s, s))) + T * s.x + B * s.y);
        dRough = d.z; dOcc = d.w;
    }
#endif
    // double sided: turn the smooth normal towards the viewer. Going by the triangle's winding
    // instead flipped single triangles whose winding disagrees with their neighbours, which
    // showed as teeth in the reflections on glass and trim.
    // The side is the sheet's own, not that of the grain on it: turned by the grain, single pores flashed white where a sheet is
    // seen flat. A pore that leans away from the eye is laid back until it just faces it.
    if (dot(Ng, V) < 0.0) N = -N;
    { float a = dot(N, V), lo = min(0.05, abs(dot(Ng, V))); if (a < lo) N = normalize(N + V * (lo - a)); }
#ifndef MIRROR
    // the pane of a mirror, seen from a seat: what the driver sees in it was drawn beforehand
    if (uMatKind == 7) for (int i = 0; i < uPaneN; ++i) {
        vec3 d = vP - uPaneC[i].xyz;
        if (dot(d, d) > uPaneC[i].w) continue;
        vec2 q = clamp(vec2(dot(d, uPaneR[i].xyz), dot(d, uPaneU[i].xyz)) * 0.5 + 0.5, 0.004, 0.996);
        float rim = smoothstep(0.0, 0.05, min(min(q.x, 1.0 - q.x), min(q.y, 1.0 - q.y)));   // the glass falls away at its ground edge
        frag = vec4(texture(uPaneTex, vec2((q.x + float(i)) / 3.0, q.y)).rgb * vec3(0.80, 0.84, 0.86) * mix(0.72, 1.0, rim), 1.0); fragT = vec4(0.0);
        return;
    }
#endif
    float nv = max(dot(N, V), 1e-3);
    float rough = clamp(uRough * dRough, 0.03, 1.0), spec0 = 0.04, metal = uMetal, cc = uCC, ccR = uCCR, flake = uFlake;
    vec3 base = uBase * dTone * mix(1.0, dOcc, 0.6); int skin = uShell > 0 && uCC > 0.5 && uMatKind == 0 ? uShell : 0;
    if (skin > 0 && vgBehind(Ng, vP, V)) { vgInside(vO, skin, base, metal, rough, cc, flake); skin = 0; }
    if (uTransparent == 0 && dot(vD, vec4(1.0)) > 0.004) vgWear(vD, vO, vON, skin, base, metal, rough, cc, ccR, flake);
    vec4 lived = vLife * uLife; if (uTransparent == 0 && dot(lived, vec4(1.0)) > 0.004) vgLife(lived, vO, vON, uCC > 0.5, uWheelPart == 1, base, metal, rough, cc, ccR, flake);
    if (uMatKind == 1) {   // rubber: matt, brownish where the sidewall is scuffed, hardly any gloss
        float n = hash12(floor(vO.yz * 900.0)); rough = clamp(0.80 * dRough, 0.42, 1.0); spec0 = 0.026; base *= 0.52 + 0.10 * n;
    }
    rough = pow(min(rough * rough * rough * rough + wide, 1.0), 0.25);
    vec3 R = reflect(-V, N);
    // the floor map also knows what lies under the car: wheel insides, sills and floor pan close with depth
    float low = openAt(vP.xz + Ng.xz * sign(dot(Ng, V)) * 0.35);
    float ao = aoAt() * dOcc * mix(low, 1.0, clamp(max(N.y, 0.0) + (vP.y - 0.25) * 1.6, 0.0, 1.0));
    float sh = shadowAt(vP + Ng * 0.01, uShSpread, 12);
    if (uOpenOn > 0) ao = mix(1.0, aoAt() * mix(low, 1.0, clamp(max(N.y, 0.0) + (vP.y - 0.25) * 1.6, 0.0, 1.0)), 0.55) * dOcc * vOpen.x;      // counted once per car, along rays: the screen only adds what is finer than the mesh
    else if (uMatKind == 2) ao *= mix(mix(0.42, 1.0, sh), 1.0, uInside);   // cabin: the roof keeps the overhead light out ...
    ao = mix(ao, 0.30 + 0.70 * sqrt(ao), uInside);      // ... but seen from a seat its own bounced light is what fills the shadows

#ifndef MIRROR
    if (uZebra > 1.5) { frag = vec4((gl_FrontFacing == (uTurned == 0) ? vec3(0.30) : vec3(0.8, 0.0, 0.5)) * (0.35 + 0.65 * nv), 1.0); fragT = vec4(0.0); return; }      // which side of a sheet is seen
    if (uZebra > 0.5) {      // light bars along the car, far overhead: a kink in a stripe is a kink in the skin
        vec3 z = reflect(-V, N); float a = atan(z.x, z.y) * 11.0, w = fwidth(a), k = uCC > 0.5 && uMatKind != 1 ? smoothstep(-0.5 * w - 0.06, 0.5 * w + 0.06, sin(a * 3.14159)) : 0.0;
        frag = vec4(vec3(mix(0.015, 0.75, k) * (0.55 + 0.45 * nv)), 1.0); fragT = vec4(0.0); return;
    }
#endif
    if (uTransparent == 1) {
        // thin pane: two faces reflect, the rest passes tinted. A mild shoulder stands in for the
        // photographer's polariser, so a softbox does not turn the windscreen into a white slab.
        float F = 0.04 + 0.96 * fresnel(nv); F = 2.0 * F / (1.0 + F);
        float clear = 1.0 - uOpacity; vec3 hue = uBase / max(max(uBase.r, max(uBase.g, uBase.b)), 1e-4);
        vec3 T = uMatKind == 4 ? vec3(mix(clear, 1.0, 0.75)) : clear * mix(vec3(0.94, 1.0, 0.97), hue, smoothstep(0.012, 0.03, uBase.r));
        // The rear assembly has clear windows over the amber and reverse
        // cells. Their own materials supply colour behind a lightly tinted cover.
        if (uMatKind == 3) T = mix(vec3(0.99,0.96,0.94),vec3(0.55,0.45,0.42),uOpacity);
        if (uMatKind == 5) T *= vec3(0.91,0.98,1.0);
        // From a seat the eye is used to the tint, and a slanted pane is no thicker than it looks: the road stays clear.
        if (uInside > 0.5 && uMatKind != 4) T = pow(T, vec3(0.22)) * (1.0 - 0.6 * F);
        else T = pow(T, vec3(0.75 + 0.25 / max(nv, 0.25))) * (1.0 - F);
        if (uMatKind == 8) {      // a solid lens: the surroundings stand in it upside down, what lies behind shows through and its lamp fills it with light
            vec3 od; float go = vgLens(N, V, od); vec3 q = envAt(vP, od, 0.10), m = envAt(vP, R, 0.04), own = vgOwn(vUp, uCarTone); q = mix(own, q, 0.35 + 0.65 * vgSeen(vOpen.x, vOpen.yzw, od, 0.35)); m = mix(own, m, vgSeen(vOpen.x, vOpen.yzw, R, 0.2));
            vec3 H = normalize(uSunDir + V); float s2 = 1.0 - pow(max(dot(N, H), 0.0), 2.0), Fr = 0.04 + 0.96 * fresnel(nv); vec3 glass = mix(vec3(1.0), hue, clamp(uOpacity * 1.5, 0.0, 1.0));
            frag = vec4(min(m * Fr + uSunCol * uSunSpec * Fr * 6.0 * exp(-s2 / 0.0004) * sh + q * glass * go * 0.55 + uEmis * uEmisK * (0.35 + 0.65 * nv), vec3(64.0)), 1.0);
#ifndef MIRROR
            fragT = vec4(glass * go * 0.45, 1.0);
#endif
            return;
        }
        vec3 r = envAt(vP, R, sqrt(sqrt(wide))); if (uOpenOn > 0 && uInside < 0.5) r = mix(vgOwn(vUp, uCarTone), r, vgSeen(vOpen.x, vOpen.yzw, R, 0.2)); r = r / (1.0 + (uEnv == 2 ? 1.7 : 0.45) * max(r.r, max(r.g, r.b)));
        vec3 H = normalize(uSunDir + V); float nhg = max(dot(N, H), 0.0), s2 = 1.0 - nhg * nhg;
        // float glass is a mirror: the sun is a small disc in it with a faint veil round it, not the wide lobe of a rough coat
        float g = 6.0 * exp(-s2 / (0.00006 + wide)) + 0.10 * exp(-s2 / (0.0012 + wide));
        if (uInside > 0.5) r *= 0.22;      // what a pane mirrors from inside is the dim cabin, not the sky
        vec3 c = r * F + uSunCol * uSunSpec * g * F * max(dot(N, uSunDir), 0.0) * sh + uBase * vUp * 0.12 * uOpacity + uEmis * uEmisK;
        if (uMatKind == 5) {
            // Weak blue-violet internal return at grazing incidence on a projector.
            vec3 back = envAt(vP, reflect(V, N), 0.085);
            c += vec3(0.10,0.28,0.61) * back / (1.0+back) * (0.18+0.48*fresnel(nv));
        }
        if (dot(lived, vec4(1.0)) > 0.004) { float f = vgLifeGlass(lived.x + 0.7 * lived.y, vO, uRearGlass == 1, uWipe, uWipes); c = mix(c, vec3(0.30, 0.27, 0.22) * (vUp * 0.8 + uSunCol * max(dot(N, uSunDir), 0.0) * sh * 0.318), f); T *= 1.0 - f; }
        float hw = smoothstep(0.15, 0.85, vUV.x) * uHighlight;
        c = mix(c, vec3(1.0, 0.42, 0.16) * 0.45, 0.30 * hw); T *= 1.0 - 0.30 * hw;
        frag = vec4(min(c, vec3(64.0)), 1.0);
#ifndef MIRROR
        fragT = vec4(T, 1.0);
#endif
        return;
    }

    // ---- base layer. Under a clear coat the binder has no surface of its own: only flakes and metal shine there.
    vec3 f0 = mix(vec3(spec0 * (1.0 - cc * 0.9)), base, metal);
    vec3 kdiff = base * (1.0 - metal);
    if (uPearl > 0.0) {   // interference: the hue of the mica turns with the angle, the brightness stays
        vec3 film = 0.5 + 0.5 * cos(6.2831853 * (vec3(0.02, 0.36, 0.68) + 0.95 * nv));
        float l = dot(base, vec3(0.3, 0.6, 0.1));
        f0 = mix(f0, (0.30 * l + 0.05) * (0.35 + 1.5 * film), 0.26 * uPearl);
    }
    vec2 brdf = texture(uLUT, vec2(nv, rough)).rg;
    vec3 F = f0 + (max(vec3(1.0 - rough), f0) - f0) * fresnel(nv);
    // light from below comes from the floor beside the car; ao also closes the rough reflections
    vec3 irr = textureLod(uSpec, N, uMaxLod).rgb;
    irr = mix(irr, 0.5 * irr + 0.42 * vUp + 0.12, 0.75 * uInside);      // light from all windows at once
    irr = mix(irr, floorLight(vP.xz + N.xz * 0.5, vUp, uSunSpec > 0.0 ? 0.5 : 1.0), 0.5 * clamp(0.6 - N.y, 0.0, 1.0));
    float so = clamp(pow(nv + ao, exp2(-10.0 * rough - 1.0)) - 1.0 + ao, 0.0, 1.0); vec3 aoc = vec3(ao);
    bool seen = uOpenOn > 0 && uInside < 0.5; if (uOpenOn > 0) { aoc = max(vec3(ao), vgBounce(ao, clamp(base, 0.0, 0.9))); if (seen) so = mix(1.0, aoAt(), 0.5) * dOcc; }
    bool cabin = uMatKind == 2 && uInside > 0.5; vec3 fill = 0.42 * vUp + 0.12;
    vec3 envB = cabin ? cabinAt(vP, R, rough, fill) : envAt(vP, R, rough);
    if (seen) envB = mix(vgOwn(vUp, uCarTone), envB, vgSeen(vOpen.x, vOpen.yzw, R, rough));
    if (flake > 0.0) envB = mix(envB, textureLod(uSpec, normalize(R + N), 0.72 * uMaxLod).rgb, 0.35);   // flakes are not level: a second, wide lobe
    vec3 col = (1.0 - F) * kdiff * irr * aoc + envB * (F * brdf.x + brdf.y * (uCC > 0.5 && uMetal < 0.1 ? 1.0 - clamp(cc * 2.0 - 1.0, 0.0, 1.0) : 1.0)) * so;
    // ---- sun or key light
    vec3 L = uSunDir, H = normalize(L + V);
    float nl = max(dot(N, L), 0.0), nh = max(dot(N, H), 0.0), fh = fresnel(max(dot(H, V), 0.0));
    float a = max(rough * rough, 0.004), k = (rough + 1.0) * (rough + 1.0) / 8.0;
    float G = 1.0 / ((nl * (1.0 - k) + k) * (nv * (1.0 - k) + k));
    vec3 sun = uSunCol * nl * sh;
    col += (kdiff / 3.14159 + (f0 + (1.0 - f0) * fh) * D_GGX(nh, a) * G * 0.25 * uSunSpec) * sun * mix(1.0, ao, 0.5);
#ifndef MIRROR
    // ---- flakes: small round tilted mirrors of a fixed size. Once they are smaller than a pixel they only
    // add up to the metallic sheen above, so they fade out instead of turning into square noise.
    if (flake > 0.0) {
        float px = max(length(dFdx(vO)), length(dFdy(vO)));
        for (int i = 0; i < 2; ++i) {
            float cs = i == 0 ? 0.0007 : 0.0013, fade = 1.0 - smoothstep(0.22, 0.75, px / cs);
            if (fade <= 0.0) continue;
            vec3 q = vO / cs + 37.0 * float(i), c = floor(q), h = hash33(c), h2 = hash33(c + 71.0);
            float m = smoothstep(0.42, 0.42 - max(0.12, px / cs), length(q - c - 0.5 - 0.16 * (h2 - 0.5)));
            vec3 Nf = normalize(N + (h - 0.5) * 0.60);
            float s = pow(max(dot(Nf, H), 0.0), 350.0) * uSunSpec * 6.0;
            vec3 e = textureLod(uSpec, reflect(-V, Nf), 2.0).rgb;
            vec3 fl = (uSunCol * nl * sh * s + e * (0.40 * step(0.62, h.z) - 0.10)) * m * fade * (i == 0 ? 0.6 : 0.4);
            col = max(col + mix(base, vec3(dot(base, vec3(0.333))) + 0.02, 0.35) * fl * flake * so * 0.6, col * 0.6);
        }
    }
#endif
    // ---- clear coat: a second, smooth surface over everything
    if (cc > 0.0) {
        float ccr = clamp(ccR, 0.02, 1.0); ccr = pow(min(ccr * ccr * ccr * ccr + wide, 1.0), 0.25);
        // what the coat reflects at this angle and lobe width is exactly what the base loses
        // varnish fills the pores: over grain it lies almost as smooth as the sheet itself (it used to follow every pore and glittered)
        vec3 Nk = N, Rk = R; float nvk = nv;
        if (uDetailKind > 0) { Nk = dot(Ng, V) < 0.0 ? -Ng : Ng; Nk = normalize(mix(Nk, N, 0.03)); nvk = max(dot(Nk, V), 1e-3); Rk = reflect(-V, Nk); }
        vec2 b2 = texture(uLUT, vec2(nvk, ccr)).rg; float Fc = (0.05 * b2.x + b2.y) * cc;
        Fc *= 1.0 - (uEnv == 4 ? 0.34 : uEnv == 3 ? 0.18 : 0.42) * smoothstep(0.10, 0.55, Fc);      // as through a polariser: a bonnet seen flat keeps its colour under a bright sky
        vec3 cs = (cabin ? cabinAt(vP, Rk, ccr, fill) : envAt(vP, Rk, ccr)) * Fc;
        if (seen) cs = mix(vgOwn(vUp, uCarTone) * Fc, cs, vgSeen(vOpen.x, vOpen.yzw, Rk, ccr)); else cs *= clamp(0.35 + ao, 0.0, 1.0);
        float ac = max(ccr * ccr, 0.0025);
        cs += uSunCol * uSunSpec * nl * sh * cc * min(D_GGX(nh, ac) * (0.04 + 0.96 * fh) * 0.25 / max(max(nl, nv), 0.1), 80.0);
        col = col * (1.0 - Fc) * (1.0 - Fc) + cs;
    }
    col += uEmis * uEmisK;
#ifndef MIRROR
    // picked region: a warm tint and a soft rim, so the area the sliders move is easy to see
    float hw = smoothstep(0.15, 0.85, vUV.x) * uHighlight;
    if (hw > 0.0) {
        vec3 acc = vec3(1.0, 0.42, 0.16);
        col = mix(col, acc * (0.20 + 0.35 * irr), 0.34 * hw) + acc * pow(1.0 - nv, 2.0) * 0.6 * hw;
    }
#endif
    // a bad normal must not turn into a black block through bloom
    if (any(isnan(col)) || any(isinf(col))) col = vec3(0.0);
    frag = vec4(min(col, vec3(64.0)), 1.0);
#ifdef MIRROR
    fragH = vec4(vP.y, 0.0, 0.0, 1.0);
#else
    fragT = vec4(0.0);
#endif
}
)";

const char* kShadowVS = R"(
layout(location=0) in vec3 aP; layout(location=3) in vec4 aD; uniform mat4 uModel, uVP, uSway; uniform int uSways;
uniform vec4 uFlat; uniform vec2 uFlatR;      // a burst tyre: hub and how far it has sunk; radius (0: whole)
void main() { vec3 n = vec3(0, 1, 0), p = aP; if (uSways == 1) p = vgSway(aP, n, aD.z, uSway); vec4 w = uModel * vec4(p, 1.0); w.xyz = vgFlatTyre(w.xyz, n, uFlat.xyz, uFlatR.x, uFlat.w); gl_Position = uVP * w; }
)";
const char* kShadowFS = R"(#version 330 core
void main() {}
)";

// Contact shadow. The car's underside is a height map h(x, z); a ring r0..r1 around a floor point,
// covered at height h, hides h^2 / (r0^2 + h^2) - h^2 / (r1^2 + h^2) of an even sky (exact form
// factor), so the floor closes to black at the tyres and opens softly beside the car.
const char* kContactFS = R"(#version 330 core
in vec2 vUV; out vec4 frag; uniform sampler2D uHeight; uniform vec4 uCBox; uniform vec2 uRange; uniform int uDirs;
void main() {
    const float r[11] = float[](0.0, 0.03, 0.06, 0.11, 0.18, 0.29, 0.46, 0.72, 1.10, 1.70, 2.60);
    float occ = 0.0;
    for (int j = 0; j < 10; ++j) for (int i = 0; i < uDirs; ++i) {
        float a = 6.2831853 * (float(i) + 0.37 * float(j)) / float(uDirs), m = 0.5 * (r[j] + r[j + 1]);
        float d = texture(uHeight, vUV + m * vec2(cos(a), sin(a)) * uCBox.zw).r;
        if (d >= 1.0) continue;
        float h = max(uRange.x + d * uRange.y, 0.006), h2 = h * h;
        occ += h2 / (r[j] * r[j] + h2) - h2 / (r[j + 1] * r[j + 1] + h2);
    }
    vec2 e = min(vUV, 1.0 - vUV);   // reaches 1 at the border of the map
    frag = vec4(1.0 - occ / float(uDirs) * smoothstep(0.0, 0.10, min(e.x, e.y)));
}
)";

// Screen space obscurance at half resolution: a wide ring of taps for wheel arches and cabin, a tight one
// for gaps and grilles. Taps outside the radius count nothing, so there are no halos around the car.
const char* kAOFS = R"(#version 330 core
in vec2 vUV; out vec4 frag; uniform sampler2D uDepth; uniform vec4 uProj; uniform vec2 uNF, uRes, uRad; uniform int uTaps, uFrame;
float vz(vec2 uv) { float d = textureLod(uDepth, uv, 0.0).r * 2.0 - 1.0; return 2.0 * uNF.x * uNF.y / (uNF.y + uNF.x - d * (uNF.y - uNF.x)); }
vec3 posAt(vec2 uv) { float z = vz(uv); return vec3((uv * 2.0 - 1.0 + uProj.zw) / uProj.xy * z, -z); }
void main() {
    vec3 P = posAt(vUV); float z = -P.z;
    if (z > 60.0) { frag = vec4(1.0, z, 0, 0); return; }
    vec2 t = 1.0 / uRes;
    vec3 r = posAt(vUV + vec2(t.x, 0)) - P, l = P - posAt(vUV - vec2(t.x, 0)), u = posAt(vUV + vec2(0, t.y)) - P, d = P - posAt(vUV - vec2(0, t.y));
    vec3 N = normalize(cross(abs(r.z) < abs(l.z) ? r : l, abs(u.z) < abs(d.z) ? u : d));
    ivec2 px = ivec2(gl_FragCoord.xy); float rot = (float((px.x & 3) * 4 + (px.y & 3)) * 5.0 / 16.0 + float(uFrame) * 0.38) * 6.2831853;
    float open = 1.0;
    for (int k = 0; k < 2; ++k) {
        float R = k == 0 ? uRad.x : uRad.y, sum = 0.0;
        vec2 ext = min(R / z * uProj.xy * 0.5, vec2(0.25));
        if (ext.y * uRes.y < 1.2) continue;
        for (int i = 0; i < uTaps; ++i) {
            float f = (float(i) + 0.5) / float(uTaps), a = f * 6.2831853 * 3.0 + rot;
            vec3 v = posAt(vUV + ext * f * vec2(cos(a), sin(a))) - P;
            float vv = dot(v, v), q = max(1.0 - vv / (R * R), 0.0);
            sum += q * max(dot(v, N) - 0.0015 * z, 0.0) / (sqrt(vv) + 0.02 * R);
        }
        open *= max(1.0 - 2.1 * sum / float(uTaps), 0.0);
    }
    frag = vec4(open, z, 0, 0);
}
)";
const char* kAOBlurFS = R"(#version 330 core
in vec2 vUV; out vec4 frag; uniform sampler2D uTex; uniform vec2 uDir;
void main() {
    vec2 c = texture(uTex, vUV).rg; float s = c.r, w = 1.0;
    for (int i = -3; i <= 3; ++i) if (i != 0) {
        vec2 t = texture(uTex, vUV + uDir * float(i)).rg; float k = exp(-float(i * i) * 0.14) * max(0.0, 1.0 - abs(t.g - c.g) / (0.012 * c.g));
        s += t.r * k; w += k;
    }
    frag = vec4(s / w, c.g, 0, 0);
}
)";

const char* kGroundVS = R"(#version 330 core
layout(location=0) in vec3 aP; uniform mat4 uVP; uniform samplerCube uSpec; uniform float uMaxLod;
out vec3 vP; flat out vec3 vUp;
void main() { vP = aP; vUp = textureLod(uSpec, vec3(0, 1, 0), uMaxLod).rgb; gl_Position = uVP * vec4(aP, 1.0); }
)";
const char* kGroundFS = R"(
in vec3 vP; flat in vec3 vUp; out vec4 frag;
uniform vec3 uCam, uView; uniform float uFloorRough, uMirror; uniform vec2 uRes;
uniform sampler2D uRefl, uReflH;   // the mirrored car and its height above the floor, both with mips
// the car in the floor: sharp where it touches, wider with height, as on a satin floor
vec4 mirrored(vec2 uv, float px) {
    float cov = textureLod(uRefl, uv, 3.0).a, h = textureLod(uReflH, uv, 3.0).r / max(cov, 0.05);
    float blur = clamp(h * uFloorRough * 0.42 * px, 2.0, 60.0);   // radius in reflection texels
    vec2 t = 1.0 / vec2(textureSize(uRefl, 0)); vec4 c = vec4(0.0);
    for (int i = 0; i < 12; ++i) {
        float a = float(i + uFrame) * 2.399963, r = sqrt((float(i) + 0.5) / 12.0) * blur;
        c += textureLod(uRefl, uv + r * vec2(cos(a), 1.7 * sin(a)) * t, log2(blur * 1.2));
    }
    return c / 12.0 * exp(-h * 0.55);
}
void main() {
    vec3 V = normalize(uCam - vP), R = vec3(-V.x, V.y, -V.z), dir = -V; vec2 p = vP.xz;
    float d = length(p), px = max(length(dFdx(p)), length(dFdy(p))), nv = max(V.y, 1e-3);
    // surface: polished concrete, stone slabs, damp asphalt. All detail fades before it gets smaller than a pixel.
    float fine = 1.0 - smoothstep(0.004, 0.03, px), n = fbm(p * 0.55), g = vnoise(p * 60.0) * fine + 0.5 * (1.0 - fine);
    float tone = 0.86 + 0.28 * n, gloss = 1.0; vec3 earth = vec3(1.0);
    if (uEnv == 1 || uEnv >= 3) {
        // asphalt: stones of about 8 mm in binder, worn paler where wheels run, one painted line for scale
        vec2 q = p / 0.008, c = floor(q); float md = 1.0, id = 0.0;
        float stone = 1.0 - smoothstep(0.004, 0.014, px);
        if (stone > 0.0) for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) {
            vec2 k = c + vec2(i, j); float r = hash12(k); vec2 e = q - k - 0.5 - 0.85 * (vec2(r, fract(r * 57.0)) - 0.5);
            float dd = dot(e, e); if (dd < md) { md = dd; id = fract(r * 91.0); }
        }
        float agg = mix(1.0, mix(0.50, 0.72 + 0.75 * id, smoothstep(0.30, 0.10, md)), stone);
        float mid = vnoise(p * 22.0) * (1.0 - smoothstep(0.01, 0.05, px)) + 0.5 * smoothstep(0.01, 0.05, px);
        tone = agg * (0.72 + 0.34 * n + 0.22 * (mid - 0.5) + 0.16 * fbm(p * vec2(1.6, 0.16) + 40.0));
        float line = smoothstep(0.062 + px, 0.056, abs(p.x + 2.75)) * smoothstep(0.30, 0.52, vnoise(p * 34.0) * 0.45 + 0.42);
        tone = mix(tone, 5.2 * (0.85 + 0.25 * mid), 0.80 * line);
        gloss = (0.35 + 0.9 * n) * mix(1.0, 0.7 + 0.5 * id, stone);
        if (uEnv == 3) {   // the middle of the road, its far edge line, then gravel and grass up to the wall and the rail
            float dash = smoothstep(0.066 + px, 0.056, abs(p.x - 2.45)) * smoothstep(2.6, 2.5, abs(mod(p.y, 9.0) - 4.5)) * smoothstep(0.30, 0.50, vnoise(p * 31.0) * 0.45 + 0.42);
            tone = mix(tone, 4.6, 0.8 * dash); gloss *= 0.55;
            float side = max(-4.75 - p.x, p.x - 4.6) + 0.30 * (fbm(p * 1.7) - 0.5), k = smoothstep(-0.06, 0.10, side);
            float peb = mix(0.5, vnoise(p * 55.0), fine), weed = smoothstep(0.42, 0.62, fbm(p * vec2(2.3, 0.9) + 8.0) + 0.55 * clamp(side - 0.35, 0.0, 0.5));
            vec3 g2 = mix(vec3(2.05, 1.86, 1.55) * (0.55 + 0.85 * peb), vec3(0.80, 1.02, 0.34) * (0.45 + 1.1 * mix(0.5, vnoise(p * vec2(60.0, 23.0)), fine)), weed);
            earth = mix(vec3(1.0), g2 / max(tone, 0.05), k); gloss *= 1.0 - k;
        }
    } else if (uEnv == 2) {
        tone = 0.75 + 0.5 * g; gloss = 0.45 + 0.75 * smoothstep(0.30, 0.70, n);
    } else gloss = 0.82 + 0.36 * n;
    float sun = shadowAt(vP, uShSpread, 24), open = openAt(p);
    vec3 col = floorLight(p, vUp, sun) * tone * earth;
    if (uEnv == 4) {
        vec4 h; vec3 D = panoDir(uCam, dir, h);
        col = panoLook(D, panoLod(D)) * (h.w > 0.5 ? groundShade(p, sun) : vec3(1.0)) + uFloorBase * beamAt(p);
        col *= mix(1.0, clamp(tone / 0.86, 0.5, 1.6), 0.70 * (1.0 - smoothstep(5.0, 7.0, abs(p.x))));     // the stones the panorama is too coarse for
    }
    float F = 0.04 + 0.96 * pow(1.0 - nv, 5.0) * (1.0 - 0.6 * uFloorRough);
    // reflected surroundings, then the car on top of them
    float lod = (uEnv == 0 ? 0.40 : uFloorRough) * uMaxLod; vec3 D = R;   // the softboxes only as a soft sheen
    if (uEnv == 0) { vec3 t = (mix(kRoomMin, kRoomMax, step(0.0, R)) - vP) / (R + vec3(equal(R, vec3(0.0))) * 1e-5); D = normalize(vP + R * max(min(t.x, min(t.y, t.z)), 0.0) - kRoomC); }
    vec3 env = uEnv == 4 ? vec3(0.0) : textureLod(uSpec, D, lod).rgb * mix(0.4 + 0.6 * open, 1.0, 0.3) * (uEnv == 0 ? 0.40 * poolAt(p * 0.8) : 1.0);
    if (uMirror > 0.0) {
        vec4 m = mirrored(gl_FragCoord.xy / uRes, 0.25 * uRes.y / max(length(uCam - vP), 0.1) * 1.8);
        if (uEnv == 4) { col *= 1.0 - m.a * F * gloss; m.rgb *= 0.6; }
        if (uEnv >= 3) m.rgb /= 1.0 + 0.8 * dot(m.rgb, vec3(0.3, 0.6, 0.1));      // dry road: the sun's glint in the paint must not lie on it as a bright spot
        env = env * (1.0 - m.a) + m.rgb;
    }
    col += env * F * gloss * uMirror;
    // at night both lamps draw a long streak on the damp road towards whoever stands in front of them; the tail lamps do the same behind
    if (uEnv == 2 && d < 12.0) for (int s = 0; s < 4; ++s) {
        bool head = s < 2; float k = head ? uHead.w : uTail.y; if (k <= 0.0) continue;
        vec3 l = vec3(uHead.x * (float(s & 1) * 2.0 - 1.0), head ? uHead.z : uHead.z + 0.10, head ? uHead.y : uTail.x), D = l - vP; float r2 = dot(D, D); D /= sqrt(r2);
        float ahead = head ? smoothstep(-0.02, 0.45, -D.z) : smoothstep(0.0, 0.25, D.z); vec3 h = normalize(D + V);
        h = normalize(h + vec3(vnoise(p * 9.0) - 0.5, 0.0, vnoise(p * 9.0 + 31.0) - 0.5) * 0.05);      // the road is not quite level
        float a = 0.12, q = h.y * h.y * (a * a - 1.0) + 1.0, sp = a * a / (3.14159 * q * q), fr = 0.04 + 0.96 * pow(1.0 - max(dot(h, V), 0.0), 5.0);
        col += (head ? vec3(1.0, 0.95, 0.86) : vec3(1.0, 0.03, 0.015)) * k * ahead * sp * fr * gloss * D.y * 0.32 / r2 * (1.0 - smoothstep(7.0, 12.0, d));
    }
    // far away the floor is the backdrop: no edge, no band
    if (uEnv == 0) col = mix(col, studioBackdrop(vec3(dir.x, 0.0, dir.z), uView), smoothstep(2.5, 12.0, d));
    else if (uEnv == 4) ;
    else if (uEnv == 3) col = p.x < kWallX || p.x > kRailX + 0.6 ? roadScene(uCam, dir) : haze(col, length(uCam - vP));
    else col = mix(col, textureLod(uSpec, normalize(vec3(dir.x, -0.02, dir.z)), 1.0).rgb, uEnv == 1 ? smoothstep(12.0, 160.0, d) : smoothstep(10.0, 60.0, d));
    frag = vec4(min(col, vec3(64.0)), 1.0);
}
)";

const char* kSkyFS = R"(
in vec2 vUV; out vec4 frag;
uniform vec3 uRayX, uRayY, uRayZ, uView, uEye; uniform samplerCube uSpec; uniform int uFrame;
void main() {
    vec2 p = vUV * 2.0 - 1.0; vec3 d = normalize(uRayX * p.x + uRayY * p.y + uRayZ), c = vec3(0.0);
    if (uEnv == 0) c = studioBackdrop(d, uView);
    else if (uEnv == 4) {     // a touch out of focus, as behind a car in a photograph
        vec3 T = normalize(cross(d, vec3(0, 1, 0))), B = cross(T, d); vec4 h; float lod = panoLod(panoDir(uEye, d, h));
        int n = uFrame == 0 ? 1 : 2;
        for (int i = 0; i < n; ++i) { float a = float(i + uFrame * 2) * 2.399963, r = sqrt(fract(float(i + uFrame * 2) * 0.618034)) * 0.0011; c += panoLook(panoDir(uEye, d + r * (cos(a) * T + sin(a) * B), h), lod) / float(n); }
    } else if (uEnv == 3) {   // drawn from where the camera stands, a touch out of focus
        vec3 T = normalize(cross(d, vec3(0, 1, 0))), B = cross(T, d);
        int n = uFrame == 0 ? 1 : 2;      // one look while the view moves
        for (int i = 0; i < n; ++i) { float a = float(i + uFrame * 2) * 2.399963, r = sqrt(fract(float(i + uFrame * 2) * 0.618034)) * 0.0030; c += roadScene(uEye, d + r * (cos(a) * T + sin(a) * B)) / float(n); }
    } else {   // out of focus, as behind a car in a photograph: a small disc of taps
        vec3 T = normalize(cross(d, vec3(0, 1, 0))), B = cross(T, d); float blur = uEnv == 1 ? 0.0035 : 0.010;
        for (int i = 0; i < 10; ++i) {
            float a = float(i + uFrame) * 2.399963, r = sqrt((float(i) + 0.5) / 10.0) * blur;
            c += textureLod(uSpec, d + r * (cos(a) * T + sin(a) * B), uEnv == 1 ? 0.0 : 1.0).rgb * 0.1;
        }
    }
    frag = vec4(c, 1.0);
}
)";

// Resolve with weights of the tone mapped value: one very bright sample out of four must give the
// quarter-bright edge the eye expects, not a white pixel.
const char* kResolveFS = R"(#version 330 core
out vec4 frag; uniform sampler2DMS uTex; uniform int uSamples; uniform float uExposure;
void main() {
    vec3 c = vec3(0.0); float w = 0.0; ivec2 p = ivec2(gl_FragCoord.xy);
    for (int i = 0; i < uSamples; ++i) { vec3 s = texelFetch(uTex, p, i).rgb; float k = 1.0 / (1.0 + uExposure * max(s.r, max(s.g, s.b))); c += s * k; w += k; }
    frag = vec4(c / w, 1.0);
}
)";
const char* kBrightFS = R"(#version 330 core
in vec2 vUV; out vec4 frag; uniform sampler2D uTex; uniform vec2 uPx; uniform float uExposure;
void main() {   // 4 x 4 pixels, bright single pixels weighted down (no fireflies)
    vec3 c = vec3(0.0); float w = 0.0;
    for (int i = 0; i < 4; ++i) {
        vec3 s = min(texture(uTex, vUV + uPx * vec2((i & 1) * 2 - 1, (i & 2) - 1)).rgb * uExposure, vec3(24.0)); if (any(isnan(s))) s = vec3(0.0);
        float l = max(s.r, max(s.g, s.b)), k = 1.0 / (1.0 + l); c += s * smoothstep(1.0, 3.5, l) * k; w += k;
    }
    frag = vec4(c / w, 1.0);
}
)";
const char* kBlurFS = R"(#version 330 core
in vec2 vUV; out vec4 frag; uniform sampler2D uTex; uniform vec2 uDir;
void main() {
    const float w[5] = float[](0.2270270, 0.1945946, 0.1216216, 0.0540540, 0.0162162);
    vec3 c = texture(uTex, vUV).rgb * w[0];
    for (int i = 1; i < 5; ++i) { c += texture(uTex, vUV + uDir * float(i) * 1.6).rgb * w[i]; c += texture(uTex, vUV - uDir * float(i) * 1.6).rgb * w[i]; }
    frag = vec4(c, 1.0);
}
)";
// Filmic tone curve, still in linear light: frames are averaged after it (see render).
const char* kPostFS = R"(#version 330 core
in vec2 vUV; out vec4 frag; uniform sampler2D uTex, uBloom, uBloom2; uniform float uExposure, uBlend, uVignette;
vec3 film(vec3 x) {   // channels bleed a little before the curve, so bright colours go to white instead of neon
    x = mix(x, vec3(dot(x, vec3(0.30, 0.55, 0.15))), 0.06);
    x = clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
    return max(mix(vec3(dot(x, vec3(0.30, 0.55, 0.15))), x, 1.07), 0.0);
}
void main() {
    vec3 c = texture(uTex, vUV).rgb * uExposure + texture(uBloom, vUV).rgb * 0.10 + texture(uBloom2, vUV).rgb * 0.07;
    vec2 q = vUV - 0.5; c *= 1.0 - dot(q, q) * uVignette;
    frag = vec4(film(c * 0.80), uBlend);
}
)";
const char* kOutFS = R"(#version 330 core
in vec2 vUV; out vec4 frag; uniform sampler2D uTex;
void main() {
    vec3 c = texelFetch(uTex, ivec2(gl_FragCoord.xy), 0).rgb;
    c = mix(12.92 * c, 1.055 * pow(max(c, vec3(1e-5)), vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c));
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    frag = vec4(c + (n - 0.5) / 255.0, 1.0);
}
)";

unsigned compile(unsigned type, const std::string& src, std::string* err) {
    unsigned s = glCreateShader(type);
    const char* p = src.c_str();
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    int ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[4096]; glGetShaderInfoLog(s, 4096, nullptr, log); if (err) *err += log; return 0; }
    return s;
}
unsigned program(const std::string& vs, const std::string& fs, std::string* err) {
    unsigned v = compile(GL_VERTEX_SHADER, vs, err), f = compile(GL_FRAGMENT_SHADER, fs, err);
    if (!v || !f) return 0;
    unsigned p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f); glLinkProgram(p);
    int ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[4096]; glGetProgramInfoLog(p, 4096, nullptr, log); if (err) *err += log; return 0; }
    glDeleteShader(v); glDeleteShader(f);
    // every sampler keeps one texture unit for good
    static const struct { const char* name; int unit; } units[] = {
        {"uSpec", 0}, {"uLUT", 1}, {"uShadow", 2}, {"uDetail", 3}, {"uContact", 4}, {"uAO", 5}, {"uRefl", 6}, {"uReflH", 7}, {"uPaneTex", 8}, {"uTone", 9}, {"uPano", 10},
        {"uTex", 0}, {"uBloom", 1}, {"uBloom2", 2}, {"uDepth", 0}, {"uHeight", 0}, {"uEnvMap", 0}};
    glUseProgram(p);
    for (auto& u : units) { int l = glGetUniformLocation(p, u.name); if (l >= 0) glUniform1i(l, u.unit); }
    return p;
}
// uniform locations, asked once per program and name (names are literals: their address is the key)
int U(unsigned p, const char* n) {
    static std::unordered_map<uint64_t, int> at;
    auto r = at.emplace((uint64_t(p) << 48) ^ uint64_t(uintptr_t(n)), -1);
    if (r.second) r.first->second = glGetUniformLocation(p, n);
    return r.first->second;
}
void tex(int unit, unsigned type, unsigned t) { glActiveTexture(GL_TEXTURE0 + unit); glBindTexture(type, t); }
void texParams(unsigned type, int minf, int magf) {
    glTexParameteri(type, GL_TEXTURE_MIN_FILTER, minf); glTexParameteri(type, GL_TEXTURE_MAG_FILTER, magf);
    for (unsigned w : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R}) glTexParameteri(type, w, GL_CLAMP_TO_EDGE);
}
unsigned mkTex(int fmt, int w, int h, bool linear = true) {
    unsigned t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    bool depth = fmt == GL_DEPTH_COMPONENT24;
    glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, depth ? GL_DEPTH_COMPONENT : GL_RGBA, GL_FLOAT, nullptr);
    texParams(GL_TEXTURE_2D, linear ? GL_LINEAR : GL_NEAREST, linear ? GL_LINEAR : GL_NEAREST);
    return t;
}
unsigned mkFbo(unsigned color, unsigned depth, unsigned color2 = 0, unsigned type = GL_TEXTURE_2D) {
    unsigned f; glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f);
    if (color) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, type, color, 0);
    if (color2) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, type, color2, 0);
    if (depth) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, type, depth, 0);
    unsigned db[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    if (color) glDrawBuffers(color2 ? 2 : 1, db); else { glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE); }
    return f;
}
const float kRoadSunUp = 2.0f, kRoadGain[3] = {1.02f, 1.f, 0.94f};     // the scanned road: a clearer sun than the hazy one of the panorama
const int kEnvMips = 7, kContactW = 128, kContactH = 256;
} // namespace

bool Renderer::init(std::string* err) {
    // software OpenGL (CI): fewer taps and smaller maps, the same picture in kind
    const char* gpu = (const char*)glGetString(GL_RENDERER);
    std::string g = gpu ? gpu : "";
    low_ = g.find("llvmpipe") != std::string::npos || g.find("softpipe") != std::string::npos || g.find("SwiftShader") != std::string::npos ||
           std::getenv("VALTORRE_LOW") != nullptr;
    frames_ = low_ ? 4 : 32; envRes_ = low_ ? 256 : 512; shadowRes_ = low_ ? 1024 : 2048;
    int maxS = 1; glGetIntegerv(GL_MAX_COLOR_TEXTURE_SAMPLES, &maxS); samples_ = std::max(1, std::min(4, maxS));
    glGetIntegerv(GL_MAX_DEPTH_TEXTURE_SAMPLES, &maxS); samples_ = std::max(1, std::min(samples_, maxS));

    const std::string hdr = "#version 330 core\n", env = kEnvGLSL, face = kFaceGLSL, fl = kFloorGLSL, vs = hdr + damageVertexGLSL();
    progPBR_ = program(vs + kPBRVS, hdr + env + fl + damageFragmentGLSL() + lightFragmentGLSL() + lifeFragmentGLSL() + kPBRFS, err);
    progMirror_ = program(vs + kPBRVS, hdr + "#define MIRROR\n" + env + fl + damageFragmentGLSL() + lightFragmentGLSL() + lifeFragmentGLSL() + kPBRFS, err);
    progGround_ = program(kGroundVS, hdr + env + fl + kGroundFS, err);
    progShadow_ = program(vs + kShadowVS, kShadowFS, err);
    progContact_ = program(kQuadVS, kContactFS, err);
    progAO_ = program(kQuadVS, kAOFS, err);
    progAOBlur_ = program(kQuadVS, kAOBlurFS, err);
    progEnvBake_ = program(kQuadVS, hdr + env + face + kEnvBakeFS, err);
    progPrefilter_ = program(kQuadVS, hdr + face + kPrefilterFS, err);
    unsigned progLUT = program(kQuadVS, hdr + face + kLUTFS, err);
    progSky_ = program(kQuadVS, hdr + env + kSkyFS, err);
    progResolve_ = program(kQuadVS, kResolveFS, err);
    progBright_ = program(kQuadVS, kBrightFS, err);
    progBlur_ = program(kQuadVS, kBlurFS, err);
    progPost_ = program(kQuadVS, kPostFS, err);
    progOut_ = program(kQuadVS, kOutFS, err);
    for (unsigned p : {progPBR_, progMirror_, progGround_, progShadow_, progContact_, progAO_, progAOBlur_, progEnvBake_, progPrefilter_, progLUT,
                       progSky_, progResolve_, progBright_, progBlur_, progPost_, progOut_}) if (!p) return false;
    glGenVertexArrays(1, &quadVAO_);
    // ground disc, far enough that its edge is the horizon
    std::vector<float> gv = {0, 0, 0};
    const int seg = 96; const float R = 500.f;
    for (int i = 0; i <= seg; ++i) { float a = -6.2831853f * i / seg; gv.insert(gv.end(), {std::cos(a) * R, 0, std::sin(a) * R}); }
    glGenVertexArrays(1, &groundVAO_); glGenBuffers(1, &groundVBO_);
    glBindVertexArray(groundVAO_); glBindBuffer(GL_ARRAY_BUFFER, groundVBO_);
    glBufferData(GL_ARRAY_BUFFER, gv.size() * 4, gv.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, nullptr);
    // BRDF LUT
    brdfLUT_ = mkTex(GL_RG16F, 128, 128);
    unsigned fbo = mkFbo(brdfLUT_, 0);
    glViewport(0, 0, 128, 128); glDisable(GL_DEPTH_TEST);
    glUseProgram(progLUT); glBindVertexArray(quadVAO_); glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(1, &fbo); glDeleteProgram(progLUT);
    // shadow map, underside height map and contact shadow
    shadowTex_ = mkTex(GL_DEPTH_COMPONENT24, shadowRes_, shadowRes_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    shadowFBO_ = mkFbo(0, shadowTex_);
    heightTex_ = mkTex(GL_DEPTH_COMPONENT24, kContactW, kContactH, false); heightFBO_ = mkFbo(0, heightTex_);
    contactTex_ = mkTex(GL_RGBA8, kContactW, kContactH); contactFBO_ = mkFbo(contactTex_, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    // env cubemaps
    for (unsigned* t : {&envCube_, &envSpec_}) {
        glGenTextures(1, t);
        glBindTexture(GL_TEXTURE_CUBE_MAP, *t);
        for (int m = 0; m < kEnvMips; ++m)
            for (int f = 0; f < 6; ++f)
                glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, m, GL_RGBA16F, envRes_ >> m, envRes_ >> m, 0, GL_RGBA, GL_FLOAT, nullptr);
        texParams(GL_TEXTURE_CUBE_MAP, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_LEVEL, kEnvMips - 1);
    }
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    bakeEnv(0);
    return true;
}

void Renderer::loadRoad() {      // once, when somebody first goes there
    if (panoTex_ || panoGone_) return;
    vg::RoadScan r; GLint most = 0; glGetIntegerv(GL_MAX_TEXTURE_SIZE, &most);
    if (!vg::roadScan(r)) { panoGone_ = true; return; }
    int skip = 1; while (r.w / skip > most) skip *= 2;
    if (skip > 1) {
        const int w = r.w / skip, h = r.h / skip; std::vector<uint8_t> q(size_t(w) * size_t(h) * 3);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) for (int k = 0; k < 3; ++k) q[(size_t(y) * w + x) * 3 + k] = r.px[(size_t(y) * skip * r.w + size_t(x) * skip) * 3 + k];
        r.px.swap(q); r.w = w; r.h = h;
    }
    glGenTextures(1, &panoTex_); tex(10, GL_TEXTURE_2D, panoTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, r.w, r.h, 0, GL_RGB, GL_UNSIGNED_BYTE, r.px.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    texParams(GL_TEXTURE_2D, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glGenerateMipmap(GL_TEXTURE_2D); glActiveTexture(GL_TEXTURE0);
    pano_[0] = r.eye; pano_[1] = 10.f; pano_[2] = r.turn; pano_[3] = r.flip > 0.5f ? -float(r.w) : float(r.w);
    for (int k = 0; k < 3; ++k) {
        const float g = kRoadGain[k], up = kRoadSunUp * r.sunLight[k] * r.sun[1], all = up + r.skyLight[k];
        roadSun_[k] = r.sun[k]; roadLight_[k] = g * kRoadSunUp * r.sunLight[k]; roadSky_[k] = r.skyLight[k] / all; roadLit_[k] = up / all;
    }
}
void Renderer::roadUniforms(unsigned p, const float* eye) {
    if (!panoTex_) return;
    const float far2 = eye ? std::sqrt(eye[0] * eye[0] + eye[1] * eye[1] + eye[2] * eye[2]) + 2.5f : 0.f;
    glUniform4f(U(p, "uPanoAt"), pano_[0], std::max(pano_[1], far2), pano_[2] + (pano_[3] < 0 ? -roadTurn_ : roadTurn_), pano_[3]);
    glUniform3fv(U(p, "uSkyPart"), 1, roadSky_); glUniform3fv(U(p, "uSunPart"), 1, roadLit_);
    tex(10, GL_TEXTURE_2D, panoTex_);
}

void Renderer::setEnv(int env) { if (env != envBaked_ || (env == 4 && roadTurn_ != turnBaked_)) { bakeEnv(env); still_ = 0; } }

void Renderer::bakeEnv(int env) {
    envBaked_ = env; turnBaked_ = roadTurn_;
    unsigned fbo; glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
    glBindVertexArray(quadVAO_);
    auto faces = [&](unsigned prog, unsigned cube, int mip) {
        glViewport(0, 0, envRes_ >> mip, envRes_ >> mip);
        for (int f = 0; f < 6; ++f) {
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, cube, mip);
            glUniform1i(U(prog, "uFace"), f);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
    };
    glUseProgram(progEnvBake_);
    glUniform1i(U(progEnvBake_, "uEnv"), env); roadUniforms(progEnvBake_, nullptr);
    faces(progEnvBake_, envCube_, 0);
    tex(0, GL_TEXTURE_CUBE_MAP, envCube_);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    glUseProgram(progPrefilter_);
    glUniform1f(U(progPrefilter_, "uBaseRes"), float(envRes_));
    glUniform1i(U(progPrefilter_, "uCount"), low_ ? 48 : 128);
    for (int m = 0; m < kEnvMips; ++m) {
        glUniform1f(U(progPrefilter_, "uRough"), float(m) / (kEnvMips - 1));
        faces(progPrefilter_, envSpec_, m);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(1, &fbo);
}

void Renderer::freeParts() {
    for (auto* v : {&parts_, &wheel_, &wheelRear_})
        for (auto& p : *v) { glDeleteVertexArrays(1, &p.vao); glDeleteBuffers(1, &p.vbo); glDeleteBuffers(1, &p.ibo); if (p.dbo) glDeleteBuffers(1, &p.dbo); if (p.obo[0]) glDeleteBuffers(2, p.obo); if (p.lbo) glDeleteBuffers(1, &p.lbo); }
    parts_.clear(); wheel_.clear(); wheelRear_.clear();
}

void Renderer::uploadPart(GPUPart& g, const Part& p) {
    const bool init = !g.vao;
    if (init) {
        glGenVertexArrays(1, &g.vao); glGenBuffers(1, &g.vbo); glGenBuffers(1, &g.ibo);
    }
    glBindVertexArray(g.vao);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, p.verts.size() * sizeof(Vertex), p.verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, p.indices.size() * 4, p.indices.data(), GL_STATIC_DRAW);
    if (init) {
        // The buffer names and vertex layout persist across slider updates.
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 32, (void*)12);
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 32, (void*)24);
    }
    glBindVertexArray(0);
    g.subs = p.submeshes; g.kind = p.kind; g.open = 0; g.lifed = false;
    g.section.assign(4 * p.submeshes.size(), 0.f);
    if (p.kind == PK_WHEEL_ROT) for (size_t i = 0; i < p.submeshes.size(); ++i) detailSection(p, p.submeshes[i], &g.section[4 * i]);
    std::memcpy(g.pivot, p.pivot, 12); std::memcpy(g.axis, p.axis, 12); g.openAngle = p.openAngle;
    g.tyre = p.name.compare(0, 4, "Tyre") == 0; g.plastic = plasticPiece(p.name);
    g.left = p.name.size() > 2 && p.name.substr(p.name.size() - 2) == "_L";
}

void Renderer::uploadDamage(GPUPart& g, const std::vector<DamagePaint>& d) {
    g.worn = !d.empty(); if (!g.worn) return;
    glBindVertexArray(g.vao); const bool init = !g.dbo; if (init) glGenBuffers(1, &g.dbo);
    glBindBuffer(GL_ARRAY_BUFFER, g.dbo); glBufferData(GL_ARRAY_BUFFER, d.size() * sizeof(DamagePaint), d.data(), GL_STATIC_DRAW);
    if (init) { glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(DamagePaint), nullptr); }
    glBindVertexArray(0);
}
void Renderer::setOpenness(const CarOpenness& shut, const CarOpenness* open) {
    auto put = [&](std::vector<GPUPart>& g, const std::vector<std::vector<uint8_t>>& a, const std::vector<std::vector<uint8_t>>* b) {
        if (a.size() != g.size()) return;
        for (size_t i = 0; i < g.size(); ++i) { glBindVertexArray(g[i].vao); g[i].open = 1; if (!g[i].obo[0]) glGenBuffers(2, g[i].obo);
            for (int k = 0; k < (b ? 2 : 1); ++k) { const std::vector<uint8_t>& d = k ? (*b)[i] : a[i]; if (d.empty()) { g[i].open = 0; break; } glBindBuffer(GL_ARRAY_BUFFER, g[i].obo[k]); glBufferData(GL_ARRAY_BUFFER, d.size(), d.data(), GL_STATIC_DRAW); glEnableVertexAttribArray(unsigned(4 + k)); glVertexAttribPointer(unsigned(4 + k), 4, GL_UNSIGNED_BYTE, GL_TRUE, 4, nullptr); g[i].open = k + 1; } }
        glBindVertexArray(0);
    };
    kept_ = std::make_shared<CarOpenness>(shut); put(parts_, shut.parts, open && open->parts.size() == shut.parts.size() ? &open->parts : nullptr); put(wheel_, shut.wheel, nullptr); put(wheelRear_, shut.wheelRear, nullptr); geomKey_.clear(); still_ = 0; viewKey_.clear();
}
void Renderer::setLife(const CarLife& l) {
    auto put = [&](std::vector<GPUPart>& g, const std::vector<std::vector<uint8_t>>& a) { if (a.size() != g.size()) return; for (size_t i = 0; i < g.size(); ++i) { g[i].lifed = !a[i].empty(); if (!g[i].lifed) continue; glBindVertexArray(g[i].vao); if (!g[i].lbo) glGenBuffers(1, &g[i].lbo); glBindBuffer(GL_ARRAY_BUFFER, g[i].lbo); glBufferData(GL_ARRAY_BUFFER, a[i].size(), a[i].data(), GL_STATIC_DRAW); glEnableVertexAttribArray(6); glVertexAttribPointer(6, 4, GL_UNSIGNED_BYTE, GL_TRUE, 4, nullptr); } glBindVertexArray(0); };
    put(parts_, l.parts); put(wheel_, l.wheel); put(wheelRear_, l.wheelRear); wipes_ = l.wipes; if (wipes_.size() > 4) wipes_.resize(4); still_ = 0; viewKey_.clear();
}
void Renderer::setWreck(const CrashMesh& w) {
    VehicleMesh all; all.materials = w.car.materials; all.parts = w.car.parts; const size_t own = all.parts.size(); all.wheel = w.car.wheel; all.wheelRear = w.car.wheelRear; std::memcpy(all.wheels, w.car.wheels, sizeof(all.wheels)); std::memcpy(all.bmin, w.car.bmin, 12); std::memcpy(all.bmax, w.car.bmax, 12); for (auto& q : w.off) for (auto& p : q.parts) all.parts.push_back(p); if (!w.litter.indices.empty()) all.parts.push_back(w.litter);
    const std::shared_ptr<CarOpenness> known = kept_; setVehicle(all);
    if (known && known->parts.size() == own) {      // a wreck keeps what its car knew, halfway: folds and lost pieces have let light in where there was none
        CarOpenness o = *known; auto half = [](std::vector<uint8_t>& a, size_t verts) { for (size_t i = 0; i < a.size(); i += 4) a[i] = uint8_t(128 + a[i] / 2); while (a.size() < 4 * verts) a.push_back(a.size() % 4 ? 128 : 220); };
        for (size_t i = 0; i < own; ++i) half(o.parts[i], all.parts[i].verts.size()); o.parts.resize(all.parts.size()); for (size_t i = own; i < all.parts.size(); ++i) half(o.parts[i], all.parts[i].verts.size()); setOpenness(o); kept_ = known;
    }
    for (size_t i = 0; i < own; ++i) uploadDamage(parts_[i], w.paint[i]); size_t n = own; for (size_t q = 0; q < w.off.size(); ++q) for (size_t i = 0; i < w.off[q].parts.size(); ++i, ++n) { uploadDamage(parts_[n], w.off[q].paint[i]); parts_[n].loose = int(q); }
    for (size_t i = 0; i < w.hanging.size(); ++i) for (int q : w.hanging[i].parts) parts_[size_t(q)].sway = int(i); litter_ = -1; if (!w.litter.indices.empty()) { litter_ = int(n); parts_[n].loose = 1 << 30; }
    std::memcpy(wheelPose_, w.wheelPose, sizeof(wheelPose_)); for (int k = 0; k < 4; ++k) { wheelOff_[k] = w.wheelOff[k]; flat_[k] = w.flat[k]; } wheelR_[0] = w.car.wheelRadius; wheelR_[1] = w.car.wheelRadiusRear; wrecked_ = true;
}
void Renderer::moveLitter(const std::vector<Vertex>& v) { if (litter_ < 0) return; glBindBuffer(GL_ARRAY_BUFFER, parts_[size_t(litter_)].vbo); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vertex), v.data(), GL_STREAM_DRAW); }
void Renderer::poseWreck(const float body[12], const std::vector<std::array<float, 12>>& off, const std::vector<std::array<float, 12>>& sway) { std::memcpy(body_, body, 48); offPose_ = off; swayPose_ = sway; geomKey_.clear(); still_ = 0; }

void Renderer::poseCar(const Rig* rig, const float body[12]) {
    geomKey_.clear(); still_ = 0; posed_ = rig && !wrecked_; if (!posed_) { move_.clear(); moves_.clear(); if (!wrecked_) for (int k = 0; k < 12; ++k) body_[k] = k == 0 || k == 4 || k == 8; return; }
    std::memcpy(body_, body, 48); move_ = rig->part; moves_ = rig->moves; for (int k = 0; k < 4; ++k) { wheelM_[k] = rig->wheel[k]; hubM_[k] = rig->hub[k]; }
}

void Renderer::setVehicle(const VehicleMesh& m) {
    kept_.reset();
    geomKey_.clear(); still_ = 0; wrecked_ = posed_ = false; move_.clear(); moves_.clear(); litter_ = -1; offPose_.clear(); swayPose_.clear(); for (int k = 0; k < 12; ++k) body_[k] = k == 0 || k == 4 || k == 8; for (auto* v : {&parts_, &wheel_, &wheelRear_}) for (auto& p : *v) { p.worn = false; p.loose = p.sway = -1; }
    // Keep the GL object names through a drag. BufferData replaces the backing
    // store so a frame in flight can finish reading its previous geometry.
    auto upload = [&](std::vector<GPUPart>& dst,const std::vector<Part>& src) {
        for (size_t i=src.size(); i<dst.size(); ++i) {
            glDeleteVertexArrays(1,&dst[i].vao);
            glDeleteBuffers(1,&dst[i].vbo);
            glDeleteBuffers(1,&dst[i].ibo);
            if (dst[i].dbo) glDeleteBuffers(1,&dst[i].dbo);
            if (dst[i].obo[0]) glDeleteBuffers(2,dst[i].obo);
        }
        dst.resize(src.size());
        for (size_t i=0; i<src.size(); ++i) uploadPart(dst[i],src[i]);
    };
    upload(parts_,m.parts); upload(wheel_,m.wheel); upload(wheelRear_,m.wheelRear);
    std::memcpy(wheels_, m.wheels, sizeof(wheels_));
    setMaterials(m.materials);
    findPanes(m);
    std::memcpy(bmin_, m.bmin, 12); std::memcpy(bmax_, m.bmax, 12);
    // the box of the windows
    float sill = 0, n = 0; for (int k = 0; k < 3; ++k) { cabMin_[k] = 1e9f; cabMax_[k] = -1e9f; }
    for (auto& p : m.parts) for (auto& sm : p.submeshes) {
        const std::string& name = m.materials[size_t(sm.material)].name; const bool side = name == "Glass_Side";
        if (!side && name != "Glass_Windscreen" && name != "Glass_Privacy") continue;
        float low = 1e9f;
        for (uint32_t i = 0; i < sm.indexCount; ++i) {
            const float* q = p.verts[p.indices[sm.firstIndex + i]].pos; low = std::min(low, q[1]);
            for (int k = 0; k < 3; ++k) { cabMin_[k] = std::min(cabMin_[k], q[k]); cabMax_[k] = std::max(cabMax_[k], q[k]); }
        }
        if (side) { sill += low; n += 1; }
    }
    if (n > 0) cabMin_[1] = sill / n;
    if (cabMin_[0] > cabMax_[0]) for (int k = 0; k < 3; ++k) { cabMin_[k] = k == 1 ? 0.6f * bmax_[1] : 0.8f * bmin_[k]; cabMax_[k] = 0.8f * bmax_[k]; }
}
// The glass of the mirrors: middle, normal and part of each, so that a seat can look into them.
void Renderer::findPanes(const VehicleMesh& m) {
    panes_.clear();
    for (size_t pi = 0; pi < m.parts.size(); ++pi) {
        const Part& p = m.parts[pi];
        for (const Submesh& sm : p.submeshes) {
            if (sm.material >= int(matKind_.size()) || matKind_[sm.material] != 7) continue;
            Pane side[2]; double area[2] = {0, 0}, mid[2][3] = {}, nor[2][3] = {};
            auto each = [&](auto&& f) {
                for (uint32_t i = sm.firstIndex; i + 2 < sm.firstIndex + sm.indexCount; i += 3) {
                    const float *a = p.verts[p.indices[i]].pos, *b = p.verts[p.indices[i + 1]].pos, *c = p.verts[p.indices[i + 2]].pos;
                    f(a, b, c, a[0] + b[0] + c[0] < 0 ? 1 : 0);
                }
            };
            const bool in = m.materials[sm.material].name == "Dash_Mirror";
            each([&](const float* a, const float* b, const float* c, int s) {
                if (in) s = 0;
                const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                double n[3] = {double(u[1]) * v[2] - double(u[2]) * v[1], double(u[2]) * v[0] - double(u[0]) * v[2], double(u[0]) * v[1] - double(u[1]) * v[0]};
                const double w = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                if (n[2] > 0) for (double& k : n) k = -k;      // a mirror looks back
                area[s] += w; for (int k = 0; k < 3; ++k) { mid[s][k] += w * (a[k] + b[k] + c[k]) / 3.0; nor[s][k] += n[k]; }
            });
            for (int s = 0; s < 2; ++s) {
                if (area[s] < 1e-5) continue;
                Pane& q = side[s]; q.part = int(pi); q.inner = in;
                for (int k = 0; k < 3; ++k) { q.c[k] = float(mid[s][k] / area[s]); q.n[k] = float(nor[s][k] / area[s]); }
            }
            each([&](const float* a, const float* b, const float* c, int s) {
                if (in) s = 0;
                Pane& q = side[s];
                for (const float* v : {a, b, c}) {
                    q.hw = std::max(q.hw, std::hypot(v[0] - q.c[0], v[2] - q.c[2])); q.hh = std::max(q.hh, std::fabs(v[1] - q.c[1]));
                }
            });
            for (int s = 0; s < 2; ++s) if (area[s] >= 1e-5 && panes_.size() < 3) panes_.push_back(side[s]);
        }
    }
}
void Renderer::setMaterials(const std::vector<Material>& mats) {
    mats_ = mats; still_ = 0;
    matKind_.assign(mats_.size(), 0);
    detail_.assign(mats_.size(), 0);
    for (const Material& q : mats_) if (q.name.rfind("Paint", 0) == 0) { for (int c = 0; c < 3; ++c) carTone_[c] = q.base[c]; break; }
    for (size_t i = 0; i < mats_.size(); ++i) {
        const std::string& n = mats_[i].name;
        int dk = detail_[i] = detailKind(mats_[i]);
        if (dk && !detailTex_[dk]) {
            const DetailTexture& t = detailTexture(dk);
            glGenTextures(1, &detailTex_[dk]); glBindTexture(GL_TEXTURE_2D, detailTex_[dk]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t.size, t.size, 0, GL_RGBA, GL_UNSIGNED_BYTE, t.px.data());
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            if (t.toneSize) {
                glGenTextures(1, &toneTex_[dk]); glBindTexture(GL_TEXTURE_2D, toneTex_[dk]);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t.toneSize, t.toneSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, t.tone.data());
                glGenerateMipmap(GL_TEXTURE_2D);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            }
        }
        if (n.rfind("Tyre", 0) == 0) matKind_[i] = 1;
        else if (n.rfind("Tail_Lens_", 0) == 0) matKind_[i] = 3;
        else if (n.rfind("Glass_Lamp", 0) == 0) matKind_[i] = 4;                                        // clear lamp cover
        else if (n.rfind("Glass_Projector", 0) == 0) matKind_[i] = 5;   // optics behind it
        else if (n.rfind("Glass_Crystal", 0) == 0) matKind_[i] = 6;
        else if (n.rfind("Lens_", 0) == 0) matKind_[i] = 8;      // solid glass
        else if (n == "Mirror_Pane" || n == "Dash_Mirror") matKind_[i] = 7;
        else if (mats_[i].role == R_LEATHER || n.find("Carpet") != std::string::npos || n.find("Alcantara") != std::string::npos ||
                 n.find("Headliner") != std::string::npos || n.find("Dash") != std::string::npos || n.find("Floor_Mat") != std::string::npos)
            matKind_[i] = 2;
    }
}

void Renderer::partMatrix(const GPUPart& p, const RenderSettings& rs, float* out) const {
    float t = 0;
    if (p.kind == PK_DOOR) t = rs.doors; else if (p.kind == PK_HOOD) t = rs.hood; else if (p.kind == PK_TRUNK) t = rs.trunk;
    M4 m = ident();
    if (t > 0 && p.openAngle != 0) {
        float e = t * t * (3 - 2 * t);
        m = mul(trans(p.pivot[0], p.pivot[1], p.pivot[2]), mul(rot(p.axis, p.openAngle * e), trans(-p.pivot[0], -p.pivot[1], -p.pivot[2])));
    }
    std::memcpy(out, m.m, 64);
}

void Renderer::ensureTargets(int w, int h) {
    if (w == tw_ && h == th_ && msFBO_) return;
    if (msFBO_) {
        glDeleteFramebuffers(int(fbos_.size()), fbos_.data()); glDeleteTextures(int(texs_.size()), texs_.data());
        fbos_.clear(); texs_.clear();
    }
    tw_ = w; th_ = h; still_ = 0;
    auto T = [&](int fmt, int ww, int hh, bool linear = true) { texs_.push_back(mkTex(fmt, std::max(1, ww), std::max(1, hh), linear)); return texs_.back(); };
    auto F = [&](unsigned c, unsigned d = 0, unsigned c2 = 0, unsigned type = GL_TEXTURE_2D) { fbos_.push_back(mkFbo(c, d, c2, type)); return fbos_.back(); };
    // multisampled HDR scene
    unsigned ms[2]; glGenTextures(2, ms);
    for (int i = 0; i < 2; ++i) {
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, ms[i]); texs_.push_back(ms[i]);
        glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, samples_, i ? GL_DEPTH_COMPONENT24 : GL_RGBA16F, w, h, GL_TRUE);
    }
    msColor_ = ms[0]; msFBO_ = F(ms[0], ms[1], 0, GL_TEXTURE_2D_MULTISAMPLE);
    resTex_ = T(GL_RGBA16F, w, h); resFBO_ = F(resTex_);
    accTex_ = T(GL_RGBA16F, w, h, false); accFBO_ = F(accTex_);
    // half resolution: depth and AO, mirrored car with its height
    int hw = (w + 1) / 2, hh = (h + 1) / 2;
    aoDepth_ = T(GL_DEPTH_COMPONENT24, hw, hh, false); aoDepthFBO_ = F(0, aoDepth_);
    for (int i = 0; i < 2; ++i) { aoTex_[i] = T(GL_RG16F, hw, hh, false); aoFBO_[i] = F(aoTex_[i]); }
    reflTex_ = T(GL_RGBA16F, hw, hh); reflH_ = T(GL_R16F, hw, hh);
    for (unsigned t : {reflTex_, reflH_}) { glBindTexture(GL_TEXTURE_2D, t); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glGenerateMipmap(GL_TEXTURE_2D); }
    reflFBO_ = F(reflTex_, T(GL_DEPTH_COMPONENT24, hw, hh, false), reflH_);
    // bloom: a tight one at 1/4 and a wide one at 1/16
    for (int i = 0; i < 4; ++i) { bloomTex_[i] = T(GL_RGBA16F, w >> (i < 2 ? 2 : 4), h >> (i < 2 ? 2 : 4)); bloomFBO_[i] = F(bloomTex_[i]); }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::drawParts(unsigned prog, Pass pass, const RenderSettings& rs) {
    const bool shade = pass != P_DEPTH;
    int uModel = U(prog, "uModel");
    if (shade) glUniform1f(U(prog, "uHighlight"), rs.highlight);
    if (shade) { const LifeAmount a = livedIn(rs.life); glUniform4f(U(prog, "uLife"), a.dust, a.road, a.swirl, a.chip); glUniform1i(U(prog, "uWipes"), int(wipes_.size())); if (!wipes_.empty()) glUniformMatrix4fv(U(prog, "uWipe"), int(wipes_.size()), GL_FALSE, wipes_[0].pivot); }
    if (shade) { glUniform1f(U(prog, "uOpenMix"), std::min(1.f, std::max(rs.doors, std::max(rs.hood, rs.trunk)))); glUniform3fv(U(prog, "uCarTone"), 1, carTone_); }
    if (shade) glUniform1f(U(prog, "uZebra"), rs.backs ? 2.f : rs.zebra ? 1.f : 0.f);
    // rotation by rows and shift -> matrix
    auto rigid = [](const float* q) { M4 m = ident(); for (int r = 0; r < 3; ++r) { for (int c = 0; c < 3; ++c) m.m[4 * c + r] = q[3 * r + c]; m.m[12 + r] = q[9 + r]; } return m; };
    glUniform2f(U(prog, "uFlatR"), 0.f, 0.f); const M4 body = rigid(body_);
    auto drawPart = [&](const GPUPart& p, const float* model) {
        glUniformMatrix4fv(uModel, 1, GL_FALSE, model); if (shade) { glUniform1i(U(prog, "uWreck"), p.worn ? 1 : 0); glUniform1i(U(prog, "uOpenOn"), p.open); glUniform1i(U(prog, "uLived"), p.lifed && rs.life > 0 ? 1 : 0); glUniform1i(U(prog, "uWheelPart"), p.kind == PK_WHEEL_ROT || p.kind == PK_WHEEL_FIXED ? 1 : 0); glUniform1i(U(prog, "uRearGlass"), p.kind == PK_TRUNK ? 1 : 0); glUniform1i(U(prog, "uShell"), !wrecked_ ? 0 : p.plastic ? 2 : 1); } const bool sways = p.sway >= 0 && size_t(p.sway) < swayPose_.size(); glUniform1i(U(prog, "uSways"), sways ? 1 : 0); if (sways) { const M4 q = rigid(swayPose_[size_t(p.sway)].data()); glUniformMatrix4fv(U(prog, "uSway"), 1, GL_FALSE, q.m); }
        if (shade) { const float* q = model; glUniform1i(U(prog, "uTurned"), q[0] * (q[5] * q[10] - q[6] * q[9]) - q[4] * (q[1] * q[10] - q[2] * q[9]) + q[8] * (q[1] * q[6] - q[2] * q[5]) < 0 ? 1 : 0); }
        glBindVertexArray(p.vao);
        for (auto& sm : p.subs) {
            const Material& mt = mats_[sm.material];
            int mk = sm.material < int(matKind_.size()) ? matKind_[sm.material] : 0;
            Pass want = !(mt.flags & MF_TRANSPARENT) ? P_OPAQUE : (mk >= 5 ? P_OPTICS : P_GLASS);
            if (want != (pass == P_DEPTH ? P_OPAQUE : pass)) continue;
            if (shade) {
                glUniform3f(U(prog, "uBase"), mt.base[0], mt.base[1], mt.base[2]);
                glUniform1f(U(prog, "uMetal"), mt.metallic); glUniform1f(U(prog, "uRough"), mt.roughness);
                glUniform1f(U(prog, "uCC"), mt.clearcoat); glUniform1f(U(prog, "uCCR"), mt.clearcoatRoughness);
                glUniform1f(U(prog, "uFlake"), mt.flakes); glUniform1f(U(prog, "uOpacity"), mt.opacity);
                glUniform1f(U(prog, "uPearl"), (mt.flags & MF_FLAKES) && mt.flakes > 0.8f ? 1.f : 0.f);
                float k = 0;
                if (mt.flags & MF_LIGHT_DRL) k = 6.f;
                if (mt.flags & MF_LIGHT_HEAD) k = rs.lightsOn ? 14.f : 0.f;
                if (mt.flags & MF_LIGHT_TAIL) k = rs.lightsOn ? 5.f : 0.12f;
                if (mt.flags & MF_LIGHT_BRAKE) k = rs.brake ? 14.f : (rs.lightsOn ? 2.f : 0.f);
                if (mt.flags & MF_LIGHT_INDICATOR) k = rs.hazards ? 9.f : 0.f;
                if (mt.flags & MF_LIGHT_REVERSE) k = rs.reverse ? 7.f : 0.f;
                if (mt.flags & MF_SCREEN) k = 0.45f;
                if ((mt.flags & MF_LIGHT_HEAD) && mt.emissiveStrength > 0) k *= mt.emissiveStrength;      // facets of a bowl that catch little of their bulb
                if (mk == 5 && rs.lightsOn && !(mt.name.size() > 4 && mt.name.compare(mt.name.size() - 4, 4, "_Off") == 0)) { k = 9.f; glUniform3f(U(prog, "uEmis"), 1.f, 0.95f, 0.86f); }   // a lit projector lens is a disc of light
                else glUniform3f(U(prog, "uEmis"), mt.emissive[0], mt.emissive[1], mt.emissive[2]);
                if (rs.env == 2 && ((mt.flags & (MF_LIGHT_HEAD | MF_LIGHT_TAIL | MF_LIGHT_BRAKE | MF_LIGHT_DRL)) || mk == 5)) k *= 2.3f;      // the eye opens at night: lamps glare
                glUniform1f(U(prog, "uEmisK"), k);
                glUniform1i(U(prog, "uTransparent"), want != P_OPAQUE);
                glUniform1i(U(prog, "uMatKind"), mk);
                int dk = sm.material < int(detail_.size()) ? detail_[sm.material] : 0;
                glUniform1i(U(prog, "uDetailKind"), dk);
                if (dk && prog == progPBR_) {
                    glUniform1f(U(prog, "uDetailTile"), detailTile(dk)); glUniform1f(U(prog, "uDetailTurns"), float(detailTurns(dk)));
                    const float* q = &p.section[4 * size_t(&sm - p.subs.data())];
                    glUniform4f(U(prog, "uSection"), q[0], q[1], q[2], q[3]);
                    tex(3, GL_TEXTURE_2D, detailTex_[dk]); glUniform1f(U(prog, "uToneOn"), toneTex_[dk] ? 1.f : 0.f); glUniform1f(U(prog, "uDetailVar"), 0.5f * detailTexture(dk).slope2); if (toneTex_[dk]) tex(9, GL_TEXTURE_2D, toneTex_[dk]);
                }
            }
            glDrawElements(GL_TRIANGLES, sm.indexCount, GL_UNSIGNED_INT, (void*)(size_t(sm.firstIndex) * 4));
        }
    };
    float m[16];
    for (auto& p : parts_) { partMatrix(p, rs, m); if (wrecked_) { M4 q; std::memcpy(q.m, m, 64); q = mul(p.loose >= 0 && size_t(p.loose) < offPose_.size() ? rigid(offPose_[size_t(p.loose)].data()) : p.loose >= 0 ? ident() : body, q); std::memcpy(m, q.m, 64); } if (posed_) { const size_t i = size_t(&p - parts_.data()); M4 q; std::memcpy(q.m, m, 64); if (i < moves_.size() && moves_[i]) q = mul(rigid(move_[i].data()), q); q = mul(body, q); std::memcpy(m, q.m, 64); } drawPart(p, m); }
    for (int k = 0; k < 4; ++k) {
        const WheelInstance& w = wheels_[k]; if (wrecked_ && wheelOff_[k]) continue;
        for (auto& p : (w.front || wheelRear_.empty()) ? wheel_ : wheelRear_) {
            M4 mm = trans(w.pos[0], w.pos[1], w.pos[2]);
            if (wrecked_) {      // bent out of line with the body, perhaps on a burst tyre
                float q[12] = {}; std::memcpy(q, wheelPose_[k], 36); mm = mul(mul(body, mm), rigid(q)); const bool f = flat_[k] > 0 && p.tyre;
                glUniform4f(U(prog, "uFlat"), mm.m[12], mm.m[13], mm.m[14], flat_[k]); glUniform2f(U(prog, "uFlatR"), f ? wheelR_[w.front ? 0 : 1] : 0.f, 0.f);
            }
            if (posed_) { mm = mul(body, rigid((p.kind == PK_WHEEL_ROT ? wheelM_ : hubM_)[k].data())); if (w.leftSide) mm = mul(mm, scl(-1, 1, 1)); drawPart(p, mm.m); continue; }
            if (w.front && rs.wheelSteer != 0) { float ay[3] = {0, 1, 0}; mm = mul(mm, rot(ay, rs.wheelSteer)); }
            if (w.leftSide) mm = mul(mm, scl(-1, 1, 1));
            if (p.kind == PK_WHEEL_ROT && rs.wheelSpin != 0) { float ax[3] = {1, 0, 0}; mm = mul(mm, rot(ax, rs.wheelSpin)); }
            drawPart(p, mm.m);
        }
    }
    if (wrecked_) glUniform2f(U(prog, "uFlatR"), 0.f, 0.f);
}

void cameraRay(const Camera& cam, float w, float h, float px, float py, float origin[3], float dir[3]) {
    float tgt[3] = {cam.target[0], cam.target[1], cam.target[2]};
    float eye[3] = {tgt[0] + cam.dist * std::cos(cam.pitch) * std::sin(cam.yaw), tgt[1] + cam.dist * std::sin(cam.pitch),
                    tgt[2] + cam.dist * std::cos(cam.pitch) * std::cos(cam.yaw)};
    float f[3] = {tgt[0] - eye[0], tgt[1] - eye[1], tgt[2] - eye[2]}; v3n(f);
    float up[3] = {0, 1, 0};
    float sx[3] = {f[1] * up[2] - f[2] * up[1], f[2] * up[0] - f[0] * up[2], f[0] * up[1] - f[1] * up[0]}; v3n(sx);
    float u[3] = {sx[1] * f[2] - sx[2] * f[1], sx[2] * f[0] - sx[0] * f[2], sx[0] * f[1] - sx[1] * f[0]};
    float t = 1.f / std::tan(cam.fov * 3.14159f / 180.f * 0.5f), asp = w / h;
    float nx = px / w * 2.f - 1.f, ny = 1.f - py / h * 2.f;
    // the projection's x row carries the lens shift: ndc.x = (t / asp) x - shift on the z = -1 plane
    float vx = (nx + cam.shiftX) * asp / t, vy = ny / t;
    for (int i = 0; i < 3; ++i) { origin[i] = eye[i]; dir[i] = sx[i] * vx + u[i] * vy + f[i]; }
    v3n(dir);
}

void Renderer::gpuTimer(bool begin) {
    if (!begin) { glEndQuery(GL_TIME_ELAPSED); queryAt_ = (queryAt_ + 1) % 4; return; }
    if (!query_[0]) glGenQueries(4, query_);
    else if (queryDrew_[queryAt_]) {
        int ready = 0; glGetQueryObjectiv(query_[queryAt_], GL_QUERY_RESULT_AVAILABLE, &ready);
        if (ready) { GLuint64 ns = 0; glGetQueryObjectui64v(query_[queryAt_], GL_QUERY_RESULT, &ns); gpuSum_ += double(ns) * 1e-6; ++gpuN_; }
    }
    queryDrew_[queryAt_] = false;
    glBeginQuery(GL_TIME_ELAPSED, query_[queryAt_]);
}

// A picture is refined while nothing moves: every further frame is shaded with the camera shifted by
// a fraction of a pixel and with other sample patterns, and averaged after tone mapping. That is
// supersampling at no cost for the moving picture; after frames_ frames nothing is drawn any more.
void Renderer::render(int w, int h, const Camera& cam, const RenderSettings& asked, unsigned targetFbo) {
    if (w <= 0 || h <= 0) return;
    RenderSettings rs = asked;
    if (rs.env == 4) { loadRoad(); if (!panoTex_) rs.env = 3; }      // a kit without the panorama: the drawn road
    roadTurn_ = rs.roadTurn; setEnv(rs.env);
    ensureTargets(w, h);
    gpuTimer(true);
    const float view_[] = {cam.yaw, cam.pitch, cam.dist, cam.target[0], cam.target[1], cam.target[2], cam.fov * 0.02f, cam.shiftX, rs.doors, rs.hood, rs.trunk,
                           rs.wheelSpin, rs.wheelSteer, rs.exposure, rs.highlight, float(rs.lightsOn), float(rs.brake), float(rs.hazards), float(rs.reverse), float(rs.floorReflection), rs.photo ? 1.f : 0.f, rs.roadTurn};
    const int nk = int(sizeof(view_) / 4);
    bool same = int(viewKey_.size()) == nk;
    for (int i = 0; same && i < nk; ++i) same = std::fabs(view_[i] - viewKey_[i]) < 5e-5f;   // a camera that is easing out counts as still
    if (!same) { viewKey_.assign(view_, view_ + nk); still_ = 0; }
    if (still_ < frames_) { queryDrew_[queryAt_] = true; drawFrame(w, h, cam, rs, still_); ++still_; }
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
    glBindVertexArray(quadVAO_);
    glBindFramebuffer(GL_FRAMEBUFFER, targetFbo); glViewport(0, 0, w, h);
    glUseProgram(progOut_); tex(0, GL_TEXTURE_2D, accTex_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    gpuTimer(false);
}

void Renderer::drawFrame(int w, int h, const Camera& cam, const RenderSettings& rs, int frame) {
    // ---- light of the three places
    struct Place { float dir[3], col[3], spec, spread, pool, floor[3], floorRough, mirror, exposure; };
    Place places[5] = {
        {{0.10f, 0.985f, 0.14f}, {0.35f, 0.345f, 0.335f}, 0.f, 60.f, 7.0f, {0.085f, 0.087f, 0.092f}, 0.16f, 1.0f, 1.26f},     // studio: the softboxes do the work
        {{0.5919f, 0.4520f, 0.6673f}, {5.4f, 4.65f, 3.7f}, 1.f, 4.f, 0.f, {0.125f, 0.121f, 0.115f}, 0.46f, 0.26f, 0.80f},      // Toscana, late afternoon
        {{-0.12f, 0.96f, 0.25f}, {0.55f, 0.62f, 0.75f}, 0.4f, 22.f, 7.0f, {0.035f, 0.035f, 0.038f}, 0.20f, 0.75f, 1.35f},     // night street
        {{0.4060f, 0.5300f, 0.7446f}, {12.2f, 11.1f, 9.6f}, 1.f, 3.f, 0.f, {0.098f, 0.096f, 0.092f}, 0.55f, 0.14f, 0.68f},      // mountain road, a clear morning
        {{0.5f, 0.3f, 0.8f}, {5.f, 4.5f, 3.6f}, 1.f, 3.f, 0.f, {0.088f, 0.086f, 0.086f}, 0.55f, 0.14f, 0.84f}};      // scanned road, late afternoon: the light comes with the scan
    if (rs.env == 4) for (int k = 0; k < 3; ++k) { const float a = roadTurn_ * 6.2831853f; places[4].dir[k] = k == 1 ? roadSun_[1] : k ? roadSun_[2] * std::cos(a) - roadSun_[0] * std::sin(a) : roadSun_[0] * std::cos(a) + roadSun_[2] * std::sin(a); places[4].col[k] = roadLight_[k]; }
    const Place& pl = places[rs.env >= 0 && rs.env < 5 ? rs.env : 0];
    float expo = rs.exposure * pl.exposure;
    float sun[3] = {pl.dir[0], pl.dir[1], pl.dir[2]}; v3n(sun);

    // ---- camera, shifted inside the pixel from the second frame on
    float tgt[3] = {cam.target[0], cam.target[1], cam.target[2]};
    float dir[3] = {std::cos(cam.pitch) * std::sin(cam.yaw), std::sin(cam.pitch), std::cos(cam.pitch) * std::cos(cam.yaw)};
    float eye[3] = {tgt[0] + cam.dist * dir[0], tgt[1] + cam.dist * dir[1], tgt[2] + cam.dist * dir[2]};
    eye[1] = std::max(eye[1], 0.03f);
    float up[3] = {0, 1, 0};
    // seen from a seat: the eye is under the roof, between the bumpers and the sides
    const bool seated = eye[1] > bmin_[1] + 0.75f && eye[1] < bmax_[1] - 0.035f && std::fabs(eye[0]) < 0.40f * (bmax_[0] - bmin_[0]) && eye[2] > bmin_[2] + 0.9f && eye[2] < bmax_[2] - 1.2f;
    const float inside = seated ? 1.f : 0.f; if (seated) expo *= rs.env == 4 ? 1.42f : rs.env == 1 || rs.env == 3 ? 1.28f : 1.45f;
    const float zn = 0.05f, zf = 800.f;
    M4 view = lookAt(eye, tgt, up);
    M4 proj = persp(cam.fov * 3.14159f / 180.f, float(w) / h, zn, zf);
    auto halton = [](int i, int b) { float f = 1, r = 0; for (; i > 0; i /= b) { f /= b; r += f * (i % b); } return r; };
    const float jx = frame ? (halton(frame, 2) - 0.5f) * 2.f / w : 0.f, jy = frame ? (halton(frame, 3) - 0.5f) * 2.f / h : 0.f;
    proj.m[8] += cam.shiftX + 2 * jx; proj.m[9] += 2 * jy;
    const M4 vpHalf = mul(proj, view);   // the mirrored picture has pixels of twice the size
    proj.m[8] -= jx; proj.m[9] -= jy;
    const M4 vp = mul(proj, view);

    // ---- shadow map: only when the car or a panel moved
    float c[3] = {0, 0.6f, 0}, le[3] = {sun[0] * 10, sun[1] * 10, sun[2] * 10};
    float lup[3] = {0, 0, 1}; if (std::fabs(sun[1]) < 0.9f) { lup[1] = 1; lup[2] = 0; }
    float ext = std::max(3.2f, 0.62f * (bmax_[2] - bmin_[2]) + 0.6f);
    M4 lvp = mul(ortho(-ext, ext, -ext, ext, 1.0f, 25.f), lookAt(le, c, lup));
    const float margin = 1.3f, box[4] = {bmin_[0] - margin, bmin_[2] - margin, 1.f / (bmax_[0] - bmin_[0] + 2 * margin), 1.f / (bmax_[2] - bmin_[2] + 2 * margin)};
    const float hMin = -0.1f, hRange = 2.6f;
    std::vector<float> gk = {float(rs.env), rs.doors, rs.hood, rs.trunk, rs.wheelSpin, rs.wheelSteer};
    glDisable(GL_BLEND); glDisable(GL_CULL_FACE);   // authored parts are double sided
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDepthFunc(GL_LESS);
    if (gk != geomKey_) {
        geomKey_ = gk;
        auto depthPass = [&](unsigned fbo, int dw, int dh, const M4& m) {
            glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, dw, dh); glClear(GL_DEPTH_BUFFER_BIT);
            glUseProgram(progShadow_); glUniformMatrix4fv(U(progShadow_, "uVP"), 1, GL_FALSE, m.m);
            drawParts(progShadow_, P_DEPTH, rs);
        };
        glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(2.0f, 4.0f);
        depthPass(shadowFBO_, shadowRes_, shadowRes_, lvp);
        glDisable(GL_POLYGON_OFFSET_FILL);
        M4 below{};   // x, z -> map, height -> depth: the lowest surface wins
        below.m[0] = 2 * box[2]; below.m[12] = -2 * box[0] * box[2] - 1; below.m[9] = 2 * box[3]; below.m[13] = -2 * box[1] * box[3] - 1;
        below.m[6] = 2 / hRange; below.m[14] = -2 * hMin / hRange - 1; below.m[15] = 1;
        depthPass(heightFBO_, kContactW, kContactH, below);
        glBindFramebuffer(GL_FRAMEBUFFER, contactFBO_); glDisable(GL_DEPTH_TEST);
        glUseProgram(progContact_); tex(0, GL_TEXTURE_2D, heightTex_);
        glUniform4f(U(progContact_, "uCBox"), box[0], box[1], box[2], box[3]);
        glUniform2f(U(progContact_, "uRange"), hMin, hRange); glUniform1i(U(progContact_, "uDirs"), low_ ? 12 : 32);
        glBindVertexArray(quadVAO_); glDrawArrays(GL_TRIANGLES, 0, 3);
        glEnable(GL_DEPTH_TEST);
    }

    // ---- AO from a half resolution depth image
    const int hw = (w + 1) / 2, hh = (h + 1) / 2;
    glBindFramebuffer(GL_FRAMEBUFFER, aoDepthFBO_); glViewport(0, 0, hw, hh); glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(progShadow_); glUniformMatrix4fv(U(progShadow_, "uVP"), 1, GL_FALSE, vp.m);
    drawParts(progShadow_, P_DEPTH, rs);
    glDisable(GL_DEPTH_TEST); glBindVertexArray(quadVAO_);
    glBindFramebuffer(GL_FRAMEBUFFER, aoFBO_[0]);
    glUseProgram(progAO_); tex(0, GL_TEXTURE_2D, aoDepth_);
    glUniform4f(U(progAO_, "uProj"), proj.m[0], proj.m[5], proj.m[8], proj.m[9]);
    glUniform2f(U(progAO_, "uNF"), zn, zf); glUniform2f(U(progAO_, "uRes"), float(hw), float(hh));
    glUniform2f(U(progAO_, "uRad"), std::min(0.45f, 0.10f * cam.dist), std::min(0.07f, 0.02f * cam.dist));
    glUniform1i(U(progAO_, "uTaps"), low_ ? 6 : 12); glUniform1i(U(progAO_, "uFrame"), frame);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glUseProgram(progAOBlur_);
    for (int i = 0; i < 2; ++i) {
        glBindFramebuffer(GL_FRAMEBUFFER, aoFBO_[1 - i]); tex(0, GL_TEXTURE_2D, aoTex_[i]);
        glUniform2f(U(progAOBlur_, "uDir"), i ? 0.f : 1.f / hw, i ? 1.f / hh : 0.f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glEnable(GL_DEPTH_TEST);

    // ---- shared by car, mirrored car and floor
    auto setup = [&](unsigned p, const float* from, const M4& through, float within) {
        glUseProgram(p);
        glUniform1i(U(p, "uEnv"), rs.env); glUniform1i(U(p, "uFrame"), frame); roadUniforms(p, from);
        glUniformMatrix4fv(U(p, "uVP"), 1, GL_FALSE, through.m); glUniformMatrix4fv(U(p, "uLightVP"), 1, GL_FALSE, lvp.m);
        glUniform3f(U(p, "uCam"), from[0], from[1], from[2]);
        glUniform3f(U(p, "uSunDir"), sun[0], sun[1], sun[2]); glUniform3f(U(p, "uSunCol"), pl.col[0], pl.col[1], pl.col[2]);
        glUniform1f(U(p, "uInside"), within); glUniform3fv(U(p, "uCabMin"), 1, cabMin_); glUniform3fv(U(p, "uCabMax"), 1, cabMax_);
        glUniform1f(U(p, "uSunSpec"), pl.spec); glUniform1f(U(p, "uShSpread"), pl.spread); glUniform1f(U(p, "uMaxLod"), float(kEnvMips - 1));
        glUniform4f(U(p, "uCBox"), box[0], box[1], box[2], box[3]);
        glUniform3f(U(p, "uFloorBase"), pl.floor[0], pl.floor[1], pl.floor[2]); glUniform1f(U(p, "uPool"), pl.pool);
        float half = 0.36f * (bmax_[0] - bmin_[0]) * 0.9f, on = rs.lightsOn ? 1.f : 0.f;
        glUniform4f(U(p, "uHead"), half, bmax_[2], 0.65f, on * (rs.env == 2 ? 46.0f : 2.0f)); glUniform2f(U(p, "uTail"), bmin_[2], (rs.brake ? 1.6f : 0.5f * on) * (rs.env == 2 ? 6.f : 1.f));
        tex(0, GL_TEXTURE_CUBE_MAP, envSpec_); tex(1, GL_TEXTURE_2D, brdfLUT_); tex(2, GL_TEXTURE_2D, shadowTex_);
        tex(4, GL_TEXTURE_2D, contactTex_); tex(5, GL_TEXTURE_2D, aoTex_[0]); tex(6, GL_TEXTURE_2D, reflTex_); tex(7, GL_TEXTURE_2D, reflH_);
    };
    // ---- the car as the floor mirrors it, half resolution
    glClearColor(0, 0, 0, 0);
    if (rs.floorReflection) {
        glBindFramebuffer(GL_FRAMEBUFFER, reflFBO_); glViewport(0, 0, hw, hh); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        const float under[3] = {eye[0], -eye[1], eye[2]};
        setup(progMirror_, under, vp, inside);
        tex(6, GL_TEXTURE_2D, 0); tex(7, GL_TEXTURE_2D, 0);
        glUniformMatrix4fv(U(progMirror_, "uVP"), 1, GL_FALSE, vpHalf.m);
        glUniform1i(U(progMirror_, "uMirrorY"), 1);
        drawParts(progMirror_, P_OPAQUE, rs);
        for (unsigned t : {reflTex_, reflH_}) { tex(6, GL_TEXTURE_2D, t); glGenerateMipmap(GL_TEXTURE_2D); }
    }

    // floor and backdrop as seen through a camera
    auto around = [&](const float* from, const M4& vw, const M4& pr, const M4& through, const float* look, float mirror, int ww, int hh2) {
        setup(progGround_, from, through, inside);
        glUniform3f(U(progGround_, "uView"), look[0], 0.f, look[2]); glUniform1f(U(progGround_, "uFloorRough"), pl.floorRough);
        glUniform1f(U(progGround_, "uMirror"), mirror); glUniform2f(U(progGround_, "uRes"), float(ww), float(hh2));
        glBindVertexArray(groundVAO_); glDrawArrays(GL_TRIANGLE_FAN, 0, 98);
        // backdrop: rays from the camera axes
        glUseProgram(progSky_); glDepthFunc(GL_LEQUAL);
        float rx[3], ry[3], rz[3];
        for (int i = 0; i < 3; ++i) {
            rx[i] = vw.m[i * 4] / pr.m[0]; ry[i] = vw.m[i * 4 + 1] / pr.m[5];
            rz[i] = -vw.m[i * 4 + 2] + rx[i] * pr.m[8] + ry[i] * pr.m[9];
        }
        glUniform3fv(U(progSky_, "uRayX"), 1, rx); glUniform3fv(U(progSky_, "uRayY"), 1, ry); glUniform3fv(U(progSky_, "uRayZ"), 1, rz);
        glUniform3f(U(progSky_, "uView"), look[0], 0.f, look[2]); glUniform3f(U(progSky_, "uEye"), from[0], from[1], from[2]); glUniform1i(U(progSky_, "uEnv"), rs.env); glUniform1i(U(progSky_, "uFrame"), frame); roadUniforms(progSky_, from);
        tex(0, GL_TEXTURE_CUBE_MAP, envCube_);
        glBindVertexArray(quadVAO_); glDrawArrays(GL_TRIANGLES, 0, 3);
        glDepthFunc(GL_LESS);
    };
    // ---- the mirrors, seen from a seat. The eye behind the pane looks through it as through a window: the near plane lies in the glass.
    // The panes stand as a driver sets them: down the flank with a strip of the car at the edge, or through the rear window.
    int paneN = 0; float paneC[3][4], paneR[3][4], paneU[3][4];
    if (seated && !panes_.empty()) {
        const int tw = low_ ? 320 : 640, th = low_ ? 224 : 448;
        if (!paneFBO_) { paneTex_ = mkTex(GL_RGBA16F, 3 * tw, th); paneFBO_ = mkFbo(paneTex_, mkTex(GL_DEPTH_COMPONENT24, 3 * tw, th, false)); }
        glBindFramebuffer(GL_FRAMEBUFFER, paneFBO_); glEnable(GL_SCISSOR_TEST);
        for (const Pane& q : panes_) {
            float m[16]; partMatrix(parts_[size_t(q.part)], rs, m);
            float at[3]; for (int k = 0; k < 3; ++k) at[k] = m[k] * q.c[0] + m[4 + k] * q.c[1] + m[8 + k] * q.c[2] + m[12 + k];
            float cl[4]; for (int k = 0; k < 4; ++k) cl[k] = vp.m[k] * at[0] + vp.m[4 + k] * at[1] + vp.m[8 + k] * at[2] + vp.m[12 + k];
            if (cl[3] <= 0.05f || std::fabs(cl[0]) > 1.35f * cl[3] || std::fabs(cl[1]) > 1.35f * cl[3]) continue;      // out of the picture
            float back[3] = {q.inner ? -0.35f * at[0] : at[0] > 0 ? 0.095f : -0.095f, q.inner ? -0.050f : -0.030f, -1.f}; v3n(back);
            float in[3] = {at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]}; const float far2 = in[0] * in[0] + in[1] * in[1] + in[2] * in[2], gap = std::sqrt(far2);
            float n[3]; for (int k = 0; k < 3; ++k) n[k] = back[k] - in[k] / gap; v3n(n);
            float behind[3], look[3]; for (int k = 0; k < 3; ++k) { behind[k] = at[k] - gap * back[k]; look[k] = behind[k] + n[k]; }
            const M4 vw = lookAt(behind, look, up);
            const float X[3] = {vw.m[0], vw.m[4], vw.m[8]}, Y[3] = {vw.m[1], vw.m[5], vw.m[9]};
            const float d = std::max(0.05f, (at[0] - behind[0]) * n[0] + (at[1] - behind[1]) * n[1] + (at[2] - behind[2]) * n[2]);
            float cx = 0, cy = 0; for (int k = 0; k < 3; ++k) { cx += (at[k] - behind[k]) * X[k]; cy += (at[k] - behind[k]) * Y[k]; }
            const float hw2 = q.hw * 1.03f, hh2 = q.hh * 1.03f, wide = q.inner ? 1.75f : 1.7f;      // domed panes: they show more
            const float jx2 = frame ? (halton(frame, 2) - 0.5f) * 2.f / tw : 0.f, jy2 = frame ? (halton(frame, 3) - 0.5f) * 2.f / th : 0.f;
            M4 pr{}; const float zf2 = 800.f, zn2 = d + (q.inner ? 0.04f : 0.75f * q.hw);      // past the pane itself and its housing
            pr.m[0] = d / (wide * hw2); pr.m[5] = d / (wide * hh2); pr.m[8] = cx / (wide * hw2) + jx2; pr.m[9] = cy / (wide * hh2) + jy2;
            pr.m[10] = -(zf2 + zn2) / (zf2 - zn2); pr.m[11] = -1; pr.m[14] = -2 * zf2 * zn2 / (zf2 - zn2);
            const M4 through = mul(pr, vw);
            glViewport(paneN * tw, 0, tw, th); glScissor(paneN * tw, 0, tw, th);
            glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            setup(progPBR_, behind, through, q.inner ? 1.f : 0.f);
            glUniform1i(U(progPBR_, "uMirrorY"), 0); glUniform1i(U(progPBR_, "uPaneN"), 0); glUniform4f(U(progPBR_, "uAOScale"), 0.f, 0.f, 0.f, 0.f);
            drawParts(progPBR_, P_OPAQUE, rs);
            around(behind, vw, pr, through, back, 0.f, tw, th);
            for (int k = 0; k < 3; ++k) { paneC[paneN][k] = at[k]; paneR[paneN][k] = X[k] / hw2; paneU[paneN][k] = Y[k] / hh2; }
            paneC[paneN][3] = 1.5f * (q.hw * q.hw + q.hh * q.hh); paneR[paneN][3] = paneU[paneN][3] = 0; ++paneN;
        }
        glDisable(GL_SCISSOR_TEST); glClearColor(0, 0, 0, 0);
    }

    // ---- main HDR pass: car, floor, backdrop, glass
    glBindFramebuffer(GL_FRAMEBUFFER, msFBO_);
    glViewport(0, 0, w, h);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    setup(progPBR_, eye, vp, inside);
    tex(8, GL_TEXTURE_2D, paneTex_); glUniform1i(U(progPBR_, "uPaneN"), paneN);
    if (paneN) { glUniform4fv(U(progPBR_, "uPaneC"), paneN, paneC[0]); glUniform4fv(U(progPBR_, "uPaneR"), paneN, paneR[0]); glUniform4fv(U(progPBR_, "uPaneU"), paneN, paneU[0]); }
    glUniform1i(U(progPBR_, "uMirrorY"), 0);
    glUniform4f(U(progPBR_, "uAOScale"), 0.5f, 0.5f, float(hw - 1), float(hh - 1));
    drawParts(progPBR_, P_OPAQUE, rs);
    const float ahead[3] = {-dir[0], 0.f, -dir[2]};
    around(eye, view, proj, vp, ahead, rs.floorReflection ? pl.mirror : 0.f, w, h);
    // Glass is drawn as its nearest layer only: a depth-only pass first, then colour where the
    // depth matches. Blending every pane in index order made overlapping panes (door glass under
    // a pillar, the two faces of a thick pane) flicker between layers triangle by triangle, which
    // showed as teeth along the pillars. Lamp optics go first, so they are seen through the cover.
    // Each pane adds its reflection and multiplies what lies behind by its own colour (dual source).
    setup(progPBR_, eye, vp, inside);
    glUniform4f(U(progPBR_, "uAOScale"), 0.f, 0.f, 0.f, 0.f);
    for (Pass ps : {P_OPTICS, P_GLASS}) {
        glDepthFunc(GL_LESS); glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        drawParts(progPBR_, ps, rs);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE);
        glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_SRC1_COLOR);
        drawParts(progPBR_, ps, rs);
        glDisable(GL_BLEND); glDepthMask(GL_TRUE);
    }
    glDepthFunc(GL_LESS); glDisable(GL_DEPTH_TEST);

    // ---- resolve, bloom, tone curve
    glBindVertexArray(quadVAO_);
    auto full = [&](unsigned fbo, int ww, int hh2, unsigned prog, unsigned src, unsigned type = GL_TEXTURE_2D) {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, std::max(1, ww), std::max(1, hh2)); glUseProgram(prog); tex(0, type, src);
    };
    full(resFBO_, w, h, progResolve_, msColor_, GL_TEXTURE_2D_MULTISAMPLE);
    glUniform1i(U(progResolve_, "uSamples"), samples_); glUniform1f(U(progResolve_, "uExposure"), expo);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    full(bloomFBO_[0], w >> 2, h >> 2, progBright_, resTex_);
    glUniform2f(U(progBright_, "uPx"), 1.f / w, 1.f / h); glUniform1f(U(progBright_, "uExposure"), expo);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    auto blur = [&](int to, int from, float dx, float dy) {
        int sh = to < 2 ? 2 : 4; full(bloomFBO_[to], w >> sh, h >> sh, progBlur_, bloomTex_[from]);
        glUniform2f(U(progBlur_, "uDir"), dx / std::max(1, w >> sh), dy / std::max(1, h >> sh)); glDrawArrays(GL_TRIANGLES, 0, 3);
    };
    blur(1, 0, 1, 0); blur(0, 1, 0, 1);
    blur(2, 0, 0.5f, 0.5f); blur(3, 2, 1, 0); blur(2, 3, 0, 1); blur(3, 2, 2, 0); blur(2, 3, 0, 2);
    full(accFBO_, w, h, progPost_, resTex_);
    tex(1, GL_TEXTURE_2D, bloomTex_[0]); tex(2, GL_TEXTURE_2D, bloomTex_[2]);
    glUniform1f(U(progPost_, "uExposure"), expo); glUniform1f(U(progPost_, "uBlend"), 1.f / (frame + 1));
    glUniform1f(U(progPost_, "uVignette"), rs.photo ? 0.55f : 0.f);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
}

bool Renderer::renderToPixels(int w, int h, const Camera& cam, const RenderSettings& rs, std::vector<unsigned char>& rgba) {
    unsigned fbo, tex;
    glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    RenderSettings ph = rs; ph.photo = true;
    for (int i = 0, n = frames_; i < n; ++i) render(w, h, cam, ph, fbo);
    rgba.resize(size_t(w) * h * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    // flip to top-down
    for (int y = 0; y < h / 2; ++y)
        for (int x = 0; x < w * 4; ++x) std::swap(rgba[size_t(y) * w * 4 + x], rgba[size_t(h - 1 - y) * w * 4 + x]);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &fbo); glDeleteTextures(1, &tex);
    return true;
}

unsigned Renderer::renderThumbnail(const VehicleMesh& m, int w, int h, const Camera& cam, int env, unsigned char* pixels) {
    setVehicle(m);
    unsigned fbo, tex;
    glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    RenderSettings rs; rs.env = env; rs.floorReflection = true;
    for (int i = 0, n = low_ ? 1 : 8; i < n; ++i) render(w, h, cam, rs, fbo);
    if (pixels) glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &fbo);
    return tex;
}

void Renderer::shutdown() { freeParts(); }
