// vg_math.h - tiny vector math used by vehgen (no dependencies)
#pragma once
#include <cmath>
#include <algorithm>

namespace vg {

struct V2 { float x = 0, y = 0; };
struct V3 {
    float x = 0, y = 0, z = 0;
    V3() = default;
    V3(float a, float b, float c) : x(a), y(b), z(c) {}
    V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(float s) const { return {x * s, y * s, z * s}; }
    V3 operator/(float s) const { return {x / s, y / s, z / s}; }
    V3 operator-() const { return {-x, -y, -z}; }
    V3& operator+=(const V3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    V3& operator-=(const V3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    V3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};
inline float dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(const V3& a, const V3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(const V3& a) { return std::sqrt(dot(a, a)); }
inline V3 normalize(const V3& a) { float l = length(a); return l > 1e-12f ? a / l : V3(0, 0, 1); }
inline V3 lerp(const V3& a, const V3& b, float t) { return a + (b - a) * t; }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float smoothstep(float a, float b, float x) { float t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline float sminf(float a, float b, float k) { // polynomial smooth min
    if (k <= 0) return std::min(a, b);
    float h = clamp01(0.5f + 0.5f * (b - a) / k);
    return lerp(b, a, h) - k * h * (1 - h);
}
inline float smaxf(float a, float b, float k) { return -sminf(-a, -b, k); }
inline float sgnpow(float v, float p) { return v < 0 ? -std::pow(-v, p) : std::pow(v, p); }
constexpr float PI = 3.14159265358979f;
inline float deg(float d) { return d * PI / 180.f; }

// rounded box SDF in 2D (centre c, half size h, radius r); positive inside
inline float rboxIn(float px, float py, float cx, float cy, float hx, float hy, float r) {
    float qx = std::fabs(px - cx) - hx + r, qy = std::fabs(py - cy) - hy + r;
    float ox = std::max(qx, 0.f), oy = std::max(qy, 0.f);
    float d = std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.f) - r;
    return -d;
}
// signed distance to infinite line through a->b, positive on left side
inline float lineSide(float px, float py, float ax, float ay, float bx, float by) {
    float dx = bx - ax, dy = by - ay; float l = std::sqrt(dx * dx + dy * dy) + 1e-9f;
    return (dx * (py - ay) - dy * (px - ax)) / l;
}

// small deterministic hash -> [0,1)
inline float hash1(unsigned n) { n = (n << 13U) ^ n; n = n * (n * n * 15731U + 789221U) + 1376312589U; return float(n & 0x7fffffffU) / float(0x7fffffff); }

} // namespace vg
