// renderer.cpp - preview renderer (see renderer.h)
#include "gl_loader.h"
#include "renderer.h"
#include "vk_detail.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <algorithm>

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
const char* kEnvGLSL = R"(
uniform int uEnv;
vec3 rectLight(vec3 d, vec3 n, float dist, vec2 hs, vec3 u, vec3 v, float soft) {
    float dn = dot(d, n);
    if (dn <= 0.0) return vec3(0.0);
    vec3 p = d * (dist / dn);
    float a = dot(p, u), b = dot(p, v);
    float m = smoothstep(hs.x + soft, hs.x - soft, abs(a)) * smoothstep(hs.y + soft, hs.y - soft, abs(b));
    return vec3(m);
}
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float vnoise(float x) { float i = floor(x), f = fract(x); float a = hash12(vec2(i, 1.7)), b = hash12(vec2(i + 1.0, 1.7)); return mix(a, b, f * f * (3.0 - 2.0 * f)); }
vec3 envStudio(vec3 d) {
    float y = d.y;
    vec3 col = mix(vec3(0.012), vec3(0.20, 0.205, 0.215), smoothstep(-0.20, 0.06, y));
    col = mix(col, vec3(0.035, 0.036, 0.040), smoothstep(0.08, 0.75, y));
    // big overhead softbox + two long side strips + front/rear soft cards
    col += vec3(1.0, 0.985, 0.96) * 5.0 * rectLight(d, vec3(0, 1, 0), 5.0, vec2(1.7, 3.6), vec3(1, 0, 0), vec3(0, 0, 1), 0.35);
    col += vec3(0.95, 0.97, 1.0) * 3.2 * rectLight(d, vec3(1, 0, 0), 6.0, vec2(4.5, 0.32), vec3(0, 0, 1), vec3(0, 1, 0), 0.10) * smoothstep(0.0, 0.05, y - 0.04);
    col += vec3(0.95, 0.97, 1.0) * 3.2 * rectLight(d, vec3(-1, 0, 0), 6.0, vec2(4.5, 0.32), vec3(0, 0, 1), vec3(0, 1, 0), 0.10) * smoothstep(0.0, 0.05, y - 0.04);
    col += vec3(1.0, 0.95, 0.9) * 1.4 * rectLight(d, vec3(0, 0, -1), 7.0, vec2(2.5, 1.2), vec3(1, 0, 0), vec3(0, 1, 0), 0.8);
    col += vec3(0.8, 0.88, 1.0) * 0.9 * rectLight(d, vec3(0, 0, 1), 7.0, vec2(2.5, 1.0), vec3(1, 0, 0), vec3(0, 1, 0), 0.8);
    return col;
}
vec3 sunDirOutdoor() { return normalize(vec3(0.55, 0.42, 0.62)); }
vec3 envOutdoor(vec3 d) {
    float y = d.y;
    vec3 zen = vec3(0.16, 0.30, 0.62), hor = vec3(0.70, 0.76, 0.82);
    float t = pow(clamp(y, 0.0, 1.0), 0.45);
    vec3 sky = mix(hor, zen, t) * 1.6;
    vec3 s = sunDirOutdoor();
    float c = max(dot(d, s), 0.0);
    sky += vec3(1.0, 0.85, 0.65) * (pow(c, 8.0) * 0.6 + pow(c, 64.0) * 1.2);
    sky += vec3(1.0, 0.95, 0.85) * smoothstep(0.99985, 0.99995, c) * 900.0;
    // distant Tuscan hills
    float az = atan(d.z, d.x);
    float h = 0.025 + 0.035 * vnoise(az * 3.0) + 0.02 * vnoise(az * 9.0 + 4.0);
    vec3 hill = mix(vec3(0.20, 0.24, 0.22), hor * 0.95, 0.55);
    vec3 ground = mix(vec3(0.20, 0.17, 0.12), vec3(0.32, 0.29, 0.24), smoothstep(-1.0, -0.02, y)) * 0.9;
    vec3 col = (y < h && y > -0.005) ? hill : sky;
    if (y <= -0.005) col = ground;
    return col;
}
vec3 envNight(vec3 d) {
    float y = d.y;
    vec3 col = mix(vec3(0.02, 0.018, 0.016), vec3(0.008, 0.012, 0.03), smoothstep(-0.05, 0.6, y));
    col += vec3(1.0, 0.55, 0.25) * 0.25 * exp(-abs(y - 0.02) * 30.0);  // city glow
    float az = atan(d.z, d.x);
    for (int i = 0; i < 7; ++i) {  // street lamps
        float a = -3.0 + float(i) * 0.95;
        vec2 q = vec2((az - a) * 9.0, (y - 0.12) * 9.0);
        col += vec3(1.0, 0.72, 0.42) * 30.0 * exp(-dot(q, q) * 18.0);
    }
    return col;
}
vec3 envColor(vec3 d) {
    if (uEnv == 1) return envOutdoor(d);
    if (uEnv == 2) return envNight(d);
    return envStudio(d);
}
)";

const char* kQuadVS = R"(#version 330 core
out vec2 vUV;
void main() { vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); vUV = p; gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); }
)";

const char* kEnvBakeFS = R"(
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
void main() { frag = vec4(envColor(faceDir(uFace, vUV)), 1.0); }
)";

const char* kPrefilterFS = R"(#version 330 core
in vec2 vUV; out vec4 frag;
uniform int uFace; uniform float uRough; uniform samplerCube uEnvMap; uniform float uBaseRes;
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
vec3 ggx(vec2 xi, vec3 N, float r) {
    float a = r * r; float phi = 6.2831853 * xi.x; float ct = sqrt((1.0 - xi.y) / (1.0 + (a * a - 1.0) * xi.y)); float st = sqrt(1.0 - ct * ct);
    vec3 H = vec3(cos(phi) * st, sin(phi) * st, ct);
    vec3 up = abs(N.z) < 0.999 ? vec3(0, 0, 1) : vec3(1, 0, 0); vec3 T = normalize(cross(up, N)); vec3 B = cross(N, T);
    return normalize(T * H.x + B * H.y + N * H.z);
}
void main() {
    vec3 N = faceDir(uFace, vUV);
    if (uRough < 0.01) { frag = vec4(textureLod(uEnvMap, N, 0.0).rgb, 1.0); return; }
    vec3 acc = vec3(0.0); float w = 0.0;
    const uint SC = 96u;
    for (uint i = 0u; i < SC; ++i) {
        vec2 xi = vec2(float(i) / float(SC), radInv(i));
        vec3 H = ggx(xi, N, uRough); vec3 L = normalize(2.0 * dot(N, H) * H - N);
        float nl = dot(N, L);
        if (nl > 0.0) {
            float nh = max(dot(N, H), 0.0); float a = uRough * uRough; float d = (nh * nh * (a * a - 1.0) + 1.0); float D = a * a / (3.14159 * d * d);
            float pdf = D * 0.25 + 1e-4; float sa = 1.0 / (float(SC) * pdf); float sx = 4.0 * 3.14159 / (6.0 * uBaseRes * uBaseRes);
            float lod = 0.5 * log2(sa / sx) + 1.0;
            acc += textureLod(uEnvMap, L, max(lod, 0.0)).rgb * nl; w += nl;
        }
    }
    frag = vec4(acc / max(w, 1e-4), 1.0);
}
)";

const char* kLUTFS = R"(#version 330 core
in vec2 vUV; out vec4 frag;
float radInv(uint b) { b = (b << 16u) | (b >> 16u); b = ((b & 0x55555555u) << 1u) | ((b & 0xAAAAAAAAu) >> 1u); b = ((b & 0x33333333u) << 2u) | ((b & 0xCCCCCCCCu) >> 2u); b = ((b & 0x0F0F0F0Fu) << 4u) | ((b & 0xF0F0F0F0u) >> 4u); b = ((b & 0x00FF00FFu) << 8u) | ((b & 0xFF00FF00u) >> 8u); return float(b) * 2.3283064365386963e-10; }
void main() {
    float nv = max(vUV.x, 1e-3), r = vUV.y;
    vec3 V = vec3(sqrt(1.0 - nv * nv), 0, nv); float A = 0.0, B = 0.0; float a = r * r;
    for (uint i = 0u; i < 256u; ++i) {
        vec2 xi = vec2(float(i) / 256.0, radInv(i));
        float phi = 6.2831853 * xi.x; float ct = sqrt((1.0 - xi.y) / (1.0 + (a * a - 1.0) * xi.y)); float st = sqrt(1.0 - ct * ct);
        vec3 H = vec3(cos(phi) * st, sin(phi) * st, ct); vec3 L = normalize(2.0 * dot(V, H) * H - V);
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

const char* kPBRVS = R"(#version 330 core
layout(location=0) in vec3 aP; layout(location=1) in vec3 aN; layout(location=2) in vec2 aUV;
uniform mat4 uModel, uVP, uLightVP; uniform int uMirrorY;
out vec3 vP; out vec3 vN; out vec2 vUV; out vec4 vLS; out vec3 vO; out vec3 vON;
void main() {
    vO = aP; vON = aN;
    vec4 w = uModel * vec4(aP, 1.0);
    vec3 n = mat3(uModel) * aN;
    if (uMirrorY == 1) { w.y = -w.y; n.y = -n.y; }
    vP = w.xyz; vN = n; vUV = aUV; vLS = uLightVP * vec4(w.xyz, 1.0);
    gl_Position = uVP * w;
}
)";

const char* kPBRFS = R"(
in vec3 vP; in vec3 vN; in vec2 vUV; in vec4 vLS; in vec3 vO; in vec3 vON; out vec4 frag;
uniform mat4 uModel; uniform sampler2D uDetail; uniform int uDetailKind; uniform float uDetailTile, uDetailTurns; uniform vec4 uSection;
// the same coordinates as applyDetailUVs (core/vk_detail.cpp), per pixel; T and B: directions of growing u and v
vec4 detailAt(out vec3 T, out vec3 B) {
    vec3 n = abs(normalize(vON)); vec2 uv, texel;
    float px = max(length(dFdx(vO)), length(dFdy(vO)));
    if (uDetailTurns < 0.5) {
        if (n.x >= n.y && n.x >= n.z) { uv = vO.zy; T = vec3(0, 0, 1); B = vec3(0, 1, 0); }
        else if (n.y >= n.z) { uv = vO.xz; T = vec3(1, 0, 0); B = vec3(0, 0, 1); }
        else { uv = vO.xy; T = vec3(1, 0, 0); B = vec3(0, 1, 0); }
        uv /= uDetailTile; texel = vec2(512.0 / uDetailTile);
    } else {
        float r = max(length(vO.yz), 1e-4); vec2 d = vO.yz / r;
        T = vec3(0.0, -d.y, d.x); B = vec3(0.0, d);
        float v = (r - uSection.x) / max(uSection.y - uSection.x, 1e-4), span = uSection.y - uSection.x;
        if (uDetailKind == 5) {
            if (v > 0.85 && n.x < 0.75) { v = 0.5 + 0.5 * clamp((vO.x - uSection.z) / (uSection.w - uSection.z), 0.001, 0.999); B = vec3(1, 0, 0); span = 2.0 * (uSection.w - uSection.z); }
            else { v = 0.5 * min(v, 0.999); span *= 2.0; }
        }
        uv = vec2(atan(vO.z, vO.y) / 6.2831853 * uDetailTurns, v);
        texel = vec2(512.0 * uDetailTurns / (6.2831853 * r), 512.0 / span);
    }
    return textureLod(uDetail, uv, max(0.0, log2(px * max(texel.x, texel.y)) - 0.5));
}
uniform vec3 uCam, uBase, uEmis; uniform float uMetal, uRough, uCC, uCCR, uFlake, uOpacity, uEmisK;
uniform samplerCube uSpec; uniform sampler2D uLUT; uniform sampler2DShadow uShadow;
uniform vec3 uSunDir, uSunCol; uniform float uMaxLod; uniform int uMirrorY; uniform int uTransparent; uniform int uMatKind;
uniform float uHighlight;
float hash13(vec3 p) { p = fract(p * 0.1031); p += dot(p, p.zyx + 31.32); return fract((p.x + p.y) * p.z); }
vec3 hash33(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.xxy + p.yxx) * p.zyx); }
float shadowAt(vec4 ls, float spread) {
    vec3 p = ls.xyz / ls.w * 0.5 + 0.5;
    if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0 || p.z > 1.0) return 1.0;
    float s = 0.0; vec2 ts = vec2(spread / 2048.0);
    for (int i = -2; i <= 2; ++i) for (int j = -2; j <= 2; ++j) s += texture(uShadow, vec3(p.xy + vec2(i, j) * ts, p.z - 0.0015));
    return s / 25.0;
}
vec3 fresnelR(float c, vec3 f0, float r) { return f0 + (max(vec3(1.0 - r), f0) - f0) * pow(1.0 - c, 5.0); }
float D_GGX(float nh, float a) { float a2 = a * a; float d = nh * nh * (a2 - 1.0) + 1.0; return a2 / (3.14159 * d * d); }
void main() {
    vec3 N = normalize(vN);
    vec3 V = normalize(uCam - vP);
    float dRough = 1.0, dOcc = 1.0;
    if (uDetailKind > 0) {
        vec3 T, B; vec4 d = detailAt(T, B);
        vec2 s = d.xy * 2.0 - 1.0;
        mat3 M = mat3(uModel); T = M * T; B = M * B;
        if (uMirrorY == 1) { T.y = -T.y; B.y = -B.y; }
        N = normalize(N * sqrt(max(0.05, 1.0 - dot(s, s))) + T * s.x + B * s.y);
        dRough = d.z; dOcc = d.w;
    }
    // double sided: turn the smooth normal towards the viewer. Going by the triangle's winding
    // instead flipped single triangles whose winding disagrees with their neighbours, which
    // showed as teeth in the reflections on glass and trim.
    if (dot(N, V) < 0.0) N = -N;
    float nv = max(dot(N, V), 1e-3);
    float rough = clamp(uRough * dRough, 0.03, 1.0);
    vec3 base = uBase * mix(1.0, dOcc, 0.6);
    // tyre: subtle sidewall sheen variation; rubber is darker in the grooves
    if (uMatKind == 1) { rough = 0.78 * dRough; }
    float occ = (uMatKind == 2 ? 0.32 : 1.0) * dOcc;
    vec3 f0 = mix(vec3(0.04), base, uMetal);
    vec3 R = reflect(-V, N);
    vec2 brdf = texture(uLUT, vec2(nv, rough)).rg;
    vec3 F = fresnelR(nv, f0, rough);
    vec3 spec = textureLod(uSpec, R, rough * uMaxLod).rgb * (F * brdf.x + brdf.y);
    vec3 irr = textureLod(uSpec, N, uMaxLod).rgb;
    vec3 kd = (1.0 - F) * (1.0 - uMetal);
    vec3 col = (kd * base * irr + spec) * occ;
    // direct sun / key light
    float sh = shadowAt(vLS, uMirrorY == 1 ? 1.0 : 2.0);
    vec3 L = normalize(uSunDir); vec3 H = normalize(L + V);
    float nl = max(dot(N, L), 0.0), nh = max(dot(N, H), 0.0);
    float a = rough * rough;
    float k = (rough + 1.0) * (rough + 1.0) / 8.0;
    float G = (nl / (nl * (1.0 - k) + k)) * (nv / (nv * (1.0 - k) + k));
    vec3 Fd = f0 + (1.0 - f0) * pow(1.0 - max(dot(H, V), 0.0), 5.0);
    vec3 dspec = D_GGX(nh, a) * G * Fd / max(4.0 * nl * nv, 1e-3);
    col += (kd * base / 3.14159 + dspec) * uSunCol * nl * sh;
    // metallic flakes: sparkle under the clear coat
    if (uFlake > 0.0) {
        vec3 cell = floor(vP * 1100.0);
        vec3 h3 = hash33(cell) - 0.5;
        float fade = clamp(1.0 - length(fwidth(vP)) * 700.0, 0.0, 1.0);
        vec3 Nf = normalize(N + h3 * 0.9);
        float sp = pow(max(dot(Nf, H), 0.0), 220.0) * step(0.55, hash13(cell + 7.0));
        col += base * uSunCol * sp * uFlake * 6.0 * sh * fade;
        vec3 Rf = reflect(-V, Nf);
        col += base * textureLod(uSpec, Rf, 2.0).rgb * uFlake * 0.18 * step(0.75, hash13(cell + 3.0)) * fade;
    }
    // clear coat
    if (uCC > 0.0) {
        float ccr = clamp(uCCR, 0.02, 1.0);
        float Fc = (0.04 + 0.96 * pow(1.0 - nv, 5.0)) * uCC;
        vec2 b2 = texture(uLUT, vec2(nv, ccr)).rg;
        vec3 ccSpec = textureLod(uSpec, R, ccr * uMaxLod).rgb * (0.04 * b2.x + b2.y) * uCC;
        float dcc = D_GGX(nh, ccr * ccr) * 0.25 * (0.04 + 0.96 * pow(1.0 - max(dot(H, V), 0.0), 5.0)) / max(nl * nv, 1e-3) * nl;
        col = col * (1.0 - Fc) + ccSpec + dcc * uSunCol * sh * uCC * G;
    }
    col += uEmis * uEmisK;
    float alpha = 1.0;
    if (uTransparent == 1) {
        // premultiplied: diffuse tinted by opacity, reflections added in full
        float fr = 0.04 + 0.96 * pow(1.0 - nv, 5.0);
        alpha = clamp(mix(uOpacity, 1.0, fr), 0.0, 1.0);
        col = base * irr * uOpacity * 0.35 + textureLod(uSpec, R, 0.0).rgb * max(fr, 0.06) * 1.3 + uEmis * uEmisK + dspec * uSunCol * nl * 0.25;
    }
    // picked region: a warm tint and a soft rim, so the area the sliders move is easy to see
    float hw = smoothstep(0.15, 0.85, vUV.x) * uHighlight;
    if (hw > 0.0 && uMirrorY == 0) {
        vec3 acc = vec3(1.0, 0.42, 0.16);
        float rim = pow(1.0 - nv, 2.0);
        col = mix(col, acc * (0.35 + 0.65 * irr), 0.22 * hw) + acc * rim * 0.9 * hw;
        alpha = max(alpha, 0.35 * hw);
    }
    if (uMirrorY == 1) { float f = exp(vP.y * 3.0) * 0.32; col *= f; }
    // a bad normal must not turn into a black block through bloom
    if (any(isnan(col)) || any(isinf(col))) col = vec3(0.0);
    col = min(col, vec3(64.0));
    frag = vec4(col, alpha);
}
)";

const char* kShadowVS = R"(#version 330 core
layout(location=0) in vec3 aP; uniform mat4 uModel, uLightVP;
void main() { gl_Position = uLightVP * (uModel * vec4(aP, 1.0)); }
)";
const char* kShadowFS = R"(#version 330 core
void main() {}
)";

const char* kGroundVS = R"(#version 330 core
layout(location=0) in vec3 aP; uniform mat4 uVP, uLightVP; out vec3 vP; out vec4 vLS;
void main() { vP = aP; vLS = uLightVP * vec4(aP, 1.0); gl_Position = uVP * vec4(aP, 1.0); }
)";
const char* kGroundFS = R"(
in vec3 vP; in vec4 vLS; out vec4 frag;
uniform vec3 uCam; uniform samplerCube uSpec; uniform sampler2DShadow uShadow; uniform float uMaxLod; uniform vec3 uSunCol; uniform vec3 uSunDir;
uniform vec4 uCarBox; // xmin zmin xmax zmax
uniform int uReflect;
float shadowSoft(vec4 ls) {
    vec3 p = ls.xyz / ls.w * 0.5 + 0.5;
    if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) return 1.0;
    float s = 0.0;
    for (int i = -3; i <= 3; ++i) for (int j = -3; j <= 3; ++j) s += texture(uShadow, vec3(p.xy + vec2(i, j) * (3.2 / 2048.0), p.z - 0.002));
    return s / 49.0;
}
void main() {
    vec3 V = normalize(uCam - vP);
    vec3 N = vec3(0, 1, 0);
    float d = length(vP.xz);
    vec3 baseC = uEnv == 1 ? vec3(0.16, 0.15, 0.14) : (uEnv == 2 ? vec3(0.03) : vec3(0.030, 0.030, 0.032));
    vec3 irr = textureLod(uSpec, N, uMaxLod).rgb;
    float sh = shadowSoft(vLS);
    // ambient occlusion under the car (soft rounded box)
    vec2 c = 0.5 * (uCarBox.xy + uCarBox.zw), hs = 0.5 * (uCarBox.zw - uCarBox.xy);
    vec2 q = abs(vP.xz - c) - hs + 0.25; float sd = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.25;
    float ao = mix(0.25, 1.0, smoothstep(-0.25, 0.55, sd));
    vec3 col = baseC * irr * ao + baseC * uSunCol * max(uSunDir.y, 0.0) * sh / 3.14159;
    float fr = 0.04 + 0.96 * pow(1.0 - max(dot(N, V), 0.0), 5.0);
    float rough = uEnv == 1 ? 0.7 : 0.35;
    vec3 R = reflect(-V, N);
    col += textureLod(uSpec, R, rough * uMaxLod).rgb * mix(0.03, 0.25, fr) * ao * (uEnv == 1 ? 0.4 : 1.0);
    float refl = uReflect == 1 ? mix(uEnv == 1 ? 0.10 : 0.35, 0.8, fr) : 0.0;
    // fade the floor into the environment far away
    vec3 dir = normalize(vP - uCam);
    vec3 far = envColor(normalize(vec3(dir.x, max(dir.y, -0.02), dir.z)));
    float fade = smoothstep(9.0, 26.0, d);
    if (uEnv == 0) { col = mix(col, vec3(0.010), fade); }
    else col = mix(col, far * 0.6, fade);
    float alpha = 1.0 - refl * (1.0 - fade);
    frag = vec4(col * alpha, alpha);
}
)";

const char* kSkyFS = R"(
in vec2 vUV; out vec4 frag;
uniform mat4 uInvVP; uniform samplerCube uSpec;
void main() {
    vec4 p = uInvVP * vec4(vUV * 2.0 - 1.0, 1.0, 1.0); vec3 d = normalize(p.xyz / p.w);
    vec4 p0 = uInvVP * vec4(vUV * 2.0 - 1.0, -1.0, 1.0); d = normalize(p.xyz / p.w - p0.xyz / p0.w);
    vec3 c = textureLod(uSpec, d, uEnv == 0 ? 2.5 : 0.6).rgb;
    if (uEnv == 0) c *= 0.55;
    frag = vec4(c, 1.0);
}
)";

const char* kBrightFS = R"(#version 330 core
in vec2 vUV; out vec4 frag; uniform sampler2D uTex;
void main() { vec3 c = texture(uTex, vUV).rgb; if (any(isnan(c))) c = vec3(0.0); float l = max(c.r, max(c.g, c.b)); frag = vec4(c * smoothstep(1.2, 4.0, l), 1.0); }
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
const char* kPostFS = R"(#version 330 core
in vec2 vUV; out vec4 frag; uniform sampler2D uTex, uBloom; uniform float uExposure; uniform vec2 uRes;
vec3 aces(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
    vec3 c = texture(uTex, vUV).rgb + texture(uBloom, vUV).rgb * 0.35;
    c = aces(c * uExposure * 0.9);
    vec2 q = vUV - 0.5; c *= 1.0 - dot(q, q) * 0.55;
    c = pow(c, vec3(1.0 / 2.2));
    float n = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    c += (n - 0.5) / 255.0;
    frag = vec4(c, 1.0);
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
    return p;
}
int U(unsigned p, const char* n) { return glGetUniformLocation(p, n); }
const int kEnvRes = 256, kEnvMips = 7;
} // namespace

bool Renderer::init(std::string* err) {
    std::string hdr = "#version 330 core\n";
    std::string env = kEnvGLSL;
    progPBR_ = program(kPBRVS, hdr + "uniform int uEnvUnused;\n" + kPBRFS, err);
    progGround_ = program(kGroundVS, hdr + env + kGroundFS, err);
    progShadow_ = program(kShadowVS, kShadowFS, err);
    progEnvBake_ = program(kQuadVS, hdr + env + kEnvBakeFS, err);
    progPrefilter_ = program(kQuadVS, kPrefilterFS, err);
    progLUT_ = program(kQuadVS, kLUTFS, err);
    progPost_ = program(kQuadVS, kPostFS, err);
    progBright_ = program(kQuadVS, kBrightFS, err);
    progBlur_ = program(kQuadVS, kBlurFS, err);
    progSky_ = program(kQuadVS, hdr + env + kSkyFS, err);
    if (!progPBR_ || !progGround_ || !progShadow_ || !progEnvBake_ || !progPrefilter_ || !progLUT_ || !progPost_ || !progBright_ || !progBlur_ || !progSky_) return false;
    glGenVertexArrays(1, &quadVAO_);
    // ground disc
    std::vector<float> gv;
    const int seg = 96; const float R = 40.f;
    gv.insert(gv.end(), {0, 0, 0});
    for (int i = 0; i <= seg; ++i) { float a = -6.2831853f * i / seg; gv.insert(gv.end(), {std::cos(a) * R, 0, std::sin(a) * R}); }
    glGenVertexArrays(1, &groundVAO_); glGenBuffers(1, &groundVBO_);
    glBindVertexArray(groundVAO_); glBindBuffer(GL_ARRAY_BUFFER, groundVBO_);
    glBufferData(GL_ARRAY_BUFFER, gv.size() * 4, gv.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, nullptr);
    glBindVertexArray(0);
    // BRDF LUT
    glGenTextures(1, &brdfLUT_);
    glBindTexture(GL_TEXTURE_2D, brdfLUT_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, 128, 128, 0, GL_RG, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    unsigned fbo; glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, brdfLUT_, 0);
    glViewport(0, 0, 128, 128); glDisable(GL_DEPTH_TEST);
    glUseProgram(progLUT_); glBindVertexArray(quadVAO_); glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(1, &fbo);
    // shadow map
    glGenTextures(1, &shadowTex_);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, 2048, 2048, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(1, &shadowFBO_); glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_, 0);
    glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    // env cubemaps
    for (unsigned* t : {&envCube_, &envSpec_}) {
        glGenTextures(1, t);
        glBindTexture(GL_TEXTURE_CUBE_MAP, *t);
        for (int m = 0; m < kEnvMips; ++m)
            for (int f = 0; f < 6; ++f)
                glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, m, GL_RGBA16F, kEnvRes >> m, kEnvRes >> m, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_LEVEL, kEnvMips - 1);
    }
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    bakeEnv(0);
    return true;
}

void Renderer::setEnv(int env) { if (env != envBaked_) bakeEnv(env); }

void Renderer::bakeEnv(int env) {
    envBaked_ = env;
    unsigned fbo; glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
    glBindVertexArray(quadVAO_);
    glUseProgram(progEnvBake_);
    glUniform1i(U(progEnvBake_, "uEnv"), env);
    for (int f = 0; f < 6; ++f) {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, envCube_, 0);
        glViewport(0, 0, kEnvRes, kEnvRes);
        glUniform1i(U(progEnvBake_, "uFace"), f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glBindTexture(GL_TEXTURE_CUBE_MAP, envCube_);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    glUseProgram(progPrefilter_);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_CUBE_MAP, envCube_);
    glUniform1i(U(progPrefilter_, "uEnvMap"), 0);
    glUniform1f(U(progPrefilter_, "uBaseRes"), float(kEnvRes));
    for (int m = 0; m < kEnvMips; ++m) {
        float r = float(m) / (kEnvMips - 1);
        glUniform1f(U(progPrefilter_, "uRough"), r);
        for (int f = 0; f < 6; ++f) {
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, envSpec_, m);
            glViewport(0, 0, kEnvRes >> m, kEnvRes >> m);
            glUniform1i(U(progPrefilter_, "uFace"), f);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(1, &fbo);
}

void Renderer::freeParts() {
    for (auto* v : {&parts_, &wheel_, &wheelRear_})
        for (auto& p : *v) { glDeleteVertexArrays(1, &p.vao); glDeleteBuffers(1, &p.vbo); glDeleteBuffers(1, &p.ibo); }
    parts_.clear(); wheel_.clear(); wheelRear_.clear();
}

void Renderer::uploadPart(GPUPart& g, const Part& p) {
    glGenVertexArrays(1, &g.vao); glGenBuffers(1, &g.vbo); glGenBuffers(1, &g.ibo);
    glBindVertexArray(g.vao);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, p.verts.size() * sizeof(Vertex), p.verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, p.indices.size() * 4, p.indices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 32, (void*)12);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 32, (void*)24);
    glBindVertexArray(0);
    g.subs = p.submeshes; g.kind = p.kind;
    g.section.assign(4 * p.submeshes.size(), 0.f);
    if (p.kind == PK_WHEEL_ROT) for (size_t i = 0; i < p.submeshes.size(); ++i) detailSection(p, p.submeshes[i], &g.section[4 * i]);
    std::memcpy(g.pivot, p.pivot, 12); std::memcpy(g.axis, p.axis, 12); g.openAngle = p.openAngle;
    g.left = p.name.size() > 2 && p.name.substr(p.name.size() - 2) == "_L";
}

void Renderer::setVehicle(const VehicleMesh& m) {
    freeParts();
    for (auto& p : m.parts) { GPUPart g; uploadPart(g, p); parts_.push_back(g); }
    for (auto& p : m.wheel) { GPUPart g; uploadPart(g, p); wheel_.push_back(g); }
    for (auto& p : m.wheelRear) { GPUPart g; uploadPart(g, p); wheelRear_.push_back(g); }
    std::memcpy(wheels_, m.wheels, sizeof(wheels_));
    setMaterials(m.materials);
    std::memcpy(bmin_, m.bmin, 12); std::memcpy(bmax_, m.bmax, 12);
}
void Renderer::setMaterials(const std::vector<Material>& mats) {
    mats_ = mats;
    matKind_.assign(mats_.size(), 0);
    detail_.assign(mats_.size(), 0);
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
        }
        if (n.rfind("Tyre", 0) == 0) matKind_[i] = 1;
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
        glDeleteFramebuffers(1, &msFBO_); glDeleteRenderbuffers(1, &msColor_); glDeleteRenderbuffers(1, &msDepth_);
        glDeleteFramebuffers(1, &resFBO_); glDeleteTextures(1, &resTex_);
        glDeleteFramebuffers(2, bloomFBO_); glDeleteTextures(2, bloomTex_);
    }
    tw_ = w; th_ = h;
    glGenFramebuffers(1, &msFBO_); glBindFramebuffer(GL_FRAMEBUFFER, msFBO_);
    glGenRenderbuffers(1, &msColor_); glBindRenderbuffer(GL_RENDERBUFFER, msColor_);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_RGBA16F, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msColor_);
    glGenRenderbuffers(1, &msDepth_); glBindRenderbuffer(GL_RENDERBUFFER, msDepth_);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT24, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msDepth_);
    auto mkTex = [](unsigned& t, int ww, int hh) {
        glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, ww, hh, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    mkTex(resTex_, w, h);
    glGenFramebuffers(1, &resFBO_); glBindFramebuffer(GL_FRAMEBUFFER, resFBO_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, resTex_, 0);
    for (int i = 0; i < 2; ++i) {
        mkTex(bloomTex_[i], std::max(1, w / 4), std::max(1, h / 4));
        glGenFramebuffers(1, &bloomFBO_[i]); glBindFramebuffer(GL_FRAMEBUFFER, bloomFBO_[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bloomTex_[i], 0);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::drawParts(unsigned prog, bool transparentPass, const RenderSettings& rs, bool mirrorY, bool shadowPass) {
    int uModel = U(prog, "uModel");
    if (!shadowPass) glUniform1f(U(prog, "uHighlight"), rs.highlight);
    auto drawPart = [&](const GPUPart& p, const float* model, bool flip) {
        glUniformMatrix4fv(uModel, 1, GL_FALSE, model);
        bool ff = flip != mirrorY;
        glFrontFace(ff ? GL_CW : GL_CCW);
        glBindVertexArray(p.vao);
        for (auto& sm : p.subs) {
            const Material& mt = mats_[sm.material];
            bool tr = (mt.flags & MF_TRANSPARENT) != 0;
            if (!shadowPass && tr != transparentPass) continue;
            if (shadowPass && tr) continue;
            if (!shadowPass) {
                glUniform3f(U(prog, "uBase"), mt.base[0], mt.base[1], mt.base[2]);
                glUniform1f(U(prog, "uMetal"), mt.metallic); glUniform1f(U(prog, "uRough"), mt.roughness);
                glUniform1f(U(prog, "uCC"), mt.clearcoat); glUniform1f(U(prog, "uCCR"), mt.clearcoatRoughness);
                glUniform1f(U(prog, "uFlake"), mt.flakes); glUniform1f(U(prog, "uOpacity"), mt.opacity);
                float k = 0;
                if (mt.flags & MF_LIGHT_DRL) k = 6.f;
                if (mt.flags & MF_LIGHT_HEAD) k = rs.lightsOn ? 14.f : 0.f;
                if (mt.flags & MF_LIGHT_TAIL) k = rs.lightsOn ? 5.f : 0.25f;
                if (mt.flags & MF_LIGHT_BRAKE) k = rs.brake ? 14.f : (rs.lightsOn ? 2.f : 0.f);
                if (mt.flags & MF_LIGHT_INDICATOR) k = 0.0f;
                if (mt.flags & MF_LIGHT_REVERSE) k = 0.0f;
                if (mt.flags & MF_SCREEN) k = 0.45f;
                glUniform3f(U(prog, "uEmis"), mt.emissive[0], mt.emissive[1], mt.emissive[2]);
                glUniform1f(U(prog, "uEmisK"), k);
                glUniform1i(U(prog, "uTransparent"), tr ? 1 : 0);
                int mk = sm.material < int(matKind_.size()) ? matKind_[sm.material] : 0;
                glUniform1i(U(prog, "uMatKind"), mk);
                int dk = sm.material < int(detail_.size()) ? detail_[sm.material] : 0;
                glUniform1i(U(prog, "uDetailKind"), dk);
                if (dk) {
                    glUniform1f(U(prog, "uDetailTile"), detailTile(dk)); glUniform1f(U(prog, "uDetailTurns"), float(detailTurns(dk)));
                    const float* q = &p.section[4 * size_t(&sm - p.subs.data())];
                    glUniform4f(U(prog, "uSection"), q[0], q[1], q[2], q[3]);
                    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, detailTex_[dk]); glUniform1i(U(prog, "uDetail"), 3);
                }
            }
            glDrawElements(GL_TRIANGLES, sm.indexCount, GL_UNSIGNED_INT, (void*)(size_t(sm.firstIndex) * 4));
        }
    };
    float m[16];
    for (auto& p : parts_) { partMatrix(p, rs, m); drawPart(p, m, false); }
    for (int k = 0; k < 4; ++k) {
        const WheelInstance& w = wheels_[k];
        for (auto& p : (w.front || wheelRear_.empty()) ? wheel_ : wheelRear_) {
            M4 mm = trans(w.pos[0], w.pos[1], w.pos[2]);
            if (w.front && rs.wheelSteer != 0) { float ay[3] = {0, 1, 0}; mm = mul(mm, rot(ay, rs.wheelSteer)); }
            if (w.leftSide) mm = mul(mm, scl(-1, 1, 1));
            if (p.kind == PK_WHEEL_ROT && rs.wheelSpin != 0) { float ax[3] = {1, 0, 0}; mm = mul(mm, rot(ax, rs.wheelSpin)); }
            drawPart(p, mm.m, w.leftSide);
        }
    }
    glFrontFace(GL_CCW);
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

void Renderer::render(int w, int h, const Camera& cam, const RenderSettings& rs, unsigned targetFbo) {
    if (w <= 0 || h <= 0) return;
    setEnv(rs.env);
    ensureTargets(w, h);
    // camera
    float tgt[3] = {cam.target[0], cam.target[1], cam.target[2]};
    float eye[3] = {tgt[0] + cam.dist * std::cos(cam.pitch) * std::sin(cam.yaw), tgt[1] + cam.dist * std::sin(cam.pitch),
                    tgt[2] + cam.dist * std::cos(cam.pitch) * std::cos(cam.yaw)};
    float up[3] = {0, 1, 0};
    M4 view = lookAt(eye, tgt, up);
    M4 proj = persp(cam.fov * 3.14159f / 180.f, float(w) / h, 0.05f, 200.f);
    proj.m[8] += cam.shiftX;
    M4 vp = mul(proj, view);
    // key light
    float sun[3];
    if (rs.env == 1) { sun[0] = 0.55f; sun[1] = 0.42f; sun[2] = 0.62f; }
    else if (rs.env == 2) { sun[0] = -0.2f; sun[1] = 0.9f; sun[2] = 0.3f; }
    else { sun[0] = 0.12f; sun[1] = 0.97f; sun[2] = 0.20f; }
    v3n(sun);
    float sunCol[3] = {2.2f, 2.1f, 2.0f};
    if (rs.env == 1) { sunCol[0] = 6.5f; sunCol[1] = 5.8f; sunCol[2] = 5.0f; }
    if (rs.env == 2) { sunCol[0] = 0.25f; sunCol[1] = 0.2f; sunCol[2] = 0.17f; }
    float c[3] = {0, 0.6f, 0}; float le[3] = {sun[0] * 10, sun[1] * 10, sun[2] * 10};
    float lup[3] = {0, 0, 1}; if (std::fabs(sun[1]) < 0.9f) { lup[0] = 0; lup[1] = 1; lup[2] = 0; }
    M4 lview = lookAt(le, c, lup);
    float ext = std::max(3.2f, 0.62f * (bmax_[2] - bmin_[2]) + 0.6f);
    M4 lproj = ortho(-ext, ext, -ext, ext, 1.0f, 25.f);
    M4 lvp = mul(lproj, lview);

    // ---- shadow pass
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO_);
    glViewport(0, 0, 2048, 2048);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_CULL_FACE);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(2.0f, 4.0f);
    glUseProgram(progShadow_);
    glUniformMatrix4fv(U(progShadow_, "uLightVP"), 1, GL_FALSE, lvp.m);
    drawParts(progShadow_, false, rs, false, true);
    glDisable(GL_POLYGON_OFFSET_FILL);

    // ---- main HDR pass
    glBindFramebuffer(GL_FRAMEBUFFER, msFBO_);
    glViewport(0, 0, w, h);
    glClearColor(0, 0, 0, 1); glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // sky
    glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
    glUseProgram(progSky_);
    // inverse VP for sky rays
    {
        // invert vp (general 4x4)
        const float* a = vp.m; float inv[16];
        inv[0] = a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] + a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
        inv[4] = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] - a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
        inv[8] = a[4] * a[9] * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] + a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
        inv[12] = -a[4] * a[9] * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] - a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
        inv[1] = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] - a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
        inv[5] = a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] + a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
        inv[9] = -a[0] * a[9] * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] - a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
        inv[13] = a[0] * a[9] * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
        inv[2] = a[1] * a[6] * a[15] - a[1] * a[7] * a[14] - a[5] * a[2] * a[15] + a[5] * a[3] * a[14] + a[13] * a[2] * a[7] - a[13] * a[3] * a[6];
        inv[6] = -a[0] * a[6] * a[15] + a[0] * a[7] * a[14] + a[4] * a[2] * a[15] - a[4] * a[3] * a[14] - a[12] * a[2] * a[7] + a[12] * a[3] * a[6];
        inv[10] = a[0] * a[5] * a[15] - a[0] * a[7] * a[13] - a[4] * a[1] * a[15] + a[4] * a[3] * a[13] + a[12] * a[1] * a[7] - a[12] * a[3] * a[5];
        inv[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4] * a[1] * a[14] - a[4] * a[2] * a[13] - a[12] * a[1] * a[6] + a[12] * a[2] * a[5];
        inv[3] = -a[1] * a[6] * a[11] + a[1] * a[7] * a[10] + a[5] * a[2] * a[11] - a[5] * a[3] * a[10] - a[9] * a[2] * a[7] + a[9] * a[3] * a[6];
        inv[7] = a[0] * a[6] * a[11] - a[0] * a[7] * a[10] - a[4] * a[2] * a[11] + a[4] * a[3] * a[10] + a[8] * a[2] * a[7] - a[8] * a[3] * a[6];
        inv[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9] + a[4] * a[1] * a[11] - a[4] * a[3] * a[9] - a[8] * a[1] * a[7] + a[8] * a[3] * a[5];
        inv[15] = a[0] * a[5] * a[10] - a[0] * a[6] * a[9] - a[4] * a[1] * a[10] + a[4] * a[2] * a[9] + a[8] * a[1] * a[6] - a[8] * a[2] * a[5];
        float det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
        for (float& x : inv) x /= det;
        glUniformMatrix4fv(U(progSky_, "uInvVP"), 1, GL_FALSE, inv);
    }
    glUniform1i(U(progSky_, "uEnv"), rs.env);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_CUBE_MAP, envSpec_);
    glUniform1i(U(progSky_, "uSpec"), 0);
    glBindVertexArray(quadVAO_); glDrawArrays(GL_TRIANGLES, 0, 3);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);

    auto setupPBR = [&]() {
        glUseProgram(progPBR_);
        glUniformMatrix4fv(U(progPBR_, "uVP"), 1, GL_FALSE, vp.m);
        glUniformMatrix4fv(U(progPBR_, "uLightVP"), 1, GL_FALSE, lvp.m);
        glUniform3f(U(progPBR_, "uCam"), eye[0], eye[1], eye[2]);
        glUniform3f(U(progPBR_, "uSunDir"), sun[0], sun[1], sun[2]);
        glUniform3f(U(progPBR_, "uSunCol"), sunCol[0], sunCol[1], sunCol[2]);
        glUniform1f(U(progPBR_, "uMaxLod"), float(kEnvMips - 1));
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_CUBE_MAP, envSpec_); glUniform1i(U(progPBR_, "uSpec"), 0);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, brdfLUT_); glUniform1i(U(progPBR_, "uLUT"), 1);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, shadowTex_); glUniform1i(U(progPBR_, "uShadow"), 2);
    };
    // reflection of the car in the floor
    if (rs.floorReflection) {
        setupPBR();
        glUniform1i(U(progPBR_, "uMirrorY"), 1);
        glDisable(GL_CULL_FACE);   // authored parts are double sided
        drawParts(progPBR_, false, rs, true, false);
        glUniform1i(U(progPBR_, "uMirrorY"), 0);
    }
    // ground
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(progGround_);
    glUniformMatrix4fv(U(progGround_, "uVP"), 1, GL_FALSE, vp.m);
    glUniformMatrix4fv(U(progGround_, "uLightVP"), 1, GL_FALSE, lvp.m);
    glUniform3f(U(progGround_, "uCam"), eye[0], eye[1], eye[2]);
    glUniform3f(U(progGround_, "uSunDir"), sun[0], sun[1], sun[2]);
    glUniform3f(U(progGround_, "uSunCol"), sunCol[0], sunCol[1], sunCol[2]);
    glUniform1f(U(progGround_, "uMaxLod"), float(kEnvMips - 1));
    glUniform1i(U(progGround_, "uEnv"), rs.env);
    glUniform1i(U(progGround_, "uReflect"), rs.floorReflection ? 1 : 0);
    glUniform4f(U(progGround_, "uCarBox"), bmin_[0], bmin_[2], bmax_[0], bmax_[2]);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_CUBE_MAP, envSpec_); glUniform1i(U(progGround_, "uSpec"), 0);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, shadowTex_); glUniform1i(U(progGround_, "uShadow"), 2);
    glBindVertexArray(groundVAO_); glDrawArrays(GL_TRIANGLE_FAN, 0, 98);
    glDisable(GL_BLEND);
    // car
    setupPBR();
    glUniform1i(U(progPBR_, "uMirrorY"), 0);
    glDisable(GL_CULL_FACE);   // authored parts are double sided
    drawParts(progPBR_, false, rs, false, false);
    // transparent
    glDisable(GL_CULL_FACE);
    // Glass is drawn as its nearest layer only: a depth-only pass first, then colour where the
    // depth matches. Blending every pane in index order made overlapping panes (door glass under
    // a pillar, the two faces of a thick pane) flicker between layers triangle by triangle, which
    // showed as teeth along the pillars.
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    drawParts(progPBR_, true, rs, false, false);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    drawParts(progPBR_, true, rs, false, false);
    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    glDepthFunc(GL_LESS);

    // ---- resolve + bloom + post
    glBindFramebuffer(GL_READ_FRAMEBUFFER, msFBO_); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resFBO_);
    glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(quadVAO_);
    int bw = std::max(1, w / 4), bh = std::max(1, h / 4);
    glBindFramebuffer(GL_FRAMEBUFFER, bloomFBO_[0]); glViewport(0, 0, bw, bh);
    glUseProgram(progBright_); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, resTex_); glUniform1i(U(progBright_, "uTex"), 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glUseProgram(progBlur_); glUniform1i(U(progBlur_, "uTex"), 0);
    for (int it = 0; it < 2; ++it) {
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFBO_[1]); glBindTexture(GL_TEXTURE_2D, bloomTex_[0]);
        glUniform2f(U(progBlur_, "uDir"), 1.f / bw, 0); glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFBO_[0]); glBindTexture(GL_TEXTURE_2D, bloomTex_[1]);
        glUniform2f(U(progBlur_, "uDir"), 0, 1.f / bh); glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, targetFbo);
    glViewport(0, 0, w, h);
    glUseProgram(progPost_);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, resTex_); glUniform1i(U(progPost_, "uTex"), 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, bloomTex_[0]); glUniform1i(U(progPost_, "uBloom"), 1);
    glUniform1f(U(progPost_, "uExposure"), rs.exposure);
    glUniform2f(U(progPost_, "uRes"), float(w), float(h));
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(0);
}

bool Renderer::renderToPixels(int w, int h, const Camera& cam, const RenderSettings& rs, std::vector<unsigned char>& rgba) {
    unsigned fbo, tex;
    glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    render(w, h, cam, rs, fbo);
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

unsigned Renderer::renderThumbnail(const VehicleMesh& m, int w, int h, const Camera& cam, int env) {
    setVehicle(m);
    unsigned fbo, tex;
    glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    RenderSettings rs; rs.env = env; rs.floorReflection = true;
    render(w, h, cam, rs, fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &fbo);
    return tex;
}

void Renderer::shutdown() { freeParts(); }
