// vk_damage_glsl.h - the shader side of a wreck, as text. The studio puts it into its own shaders; a game prepends the same text to its
// vertex and fragment shaders (GLSL 330 and up, Vulkan GLSL included: no uniforms, only functions) or copies the lines it needs.
#pragma once
namespace vg {
// vertex shader. vgFlatTyre: a burst tyre, after the wheel's own rotation, about the hub (sink = CrashMesh::flat); the same lines as flatTyre().
// vgSway: what hangs loose and swings, see Sway in vk_crash.h.
// vgBend: the first rough bend of the intact mesh from CrushField::texture, while the finished mesh is still being worked out.
inline const char* damageVertexGLSL() { return R"(
vec3 vgFlatTyre(vec3 p, inout vec3 n, vec3 hub, float radius, float sink) {
    if (radius <= 0.0 || sink <= 0.0) return p;
    vec3 q = p - hub; float s = sink, k = clamp((q.y + radius) / (3.2 * s), 0.0, 1.0); if (k >= 1.0) return p;
    float lie = s - radius, bulge = 0.55 * s * sin(3.1416 * sqrt(k)); q.y = max(lie, lie + 2.2 * s * k * k * (1.5 - 0.5 * k)); q.x += q.x > 0.0 ? bulge : -bulge;
    if (k < 0.12) n = normalize(vec3(0.3 * n.x, -1.0, 0.3 * n.z));
    return q + hub;
}
vec3 vgSway(vec3 p, inout vec3 n, float hold, mat4 swing) {      // a hanging piece, before the car's own matrix. hold: DamagePaint::hold; swing: Sway::pose as a matrix
    n = normalize(mix(mat3(swing) * n, n, hold)); return mix((swing * vec4(p, 1.0)).xyz, p, hold);
}
vec3 vgBend(sampler3D bend, vec3 origin, float cell, vec3 p, inout vec3 n) {      // origin, cell: from texture(); linear filter, clamp to edge
    vec3 size = vec3(textureSize(bend, 0)), at = ((p - origin) / cell + 0.5) / size, e = 0.5 / size;
    vec3 d = textureLod(bend, at, 0.0).xyz;
    vec3 dx = (textureLod(bend, at + vec3(e.x, 0, 0), 0.0).xyz - textureLod(bend, at - vec3(e.x, 0, 0), 0.0).xyz) / cell;
    vec3 dy = (textureLod(bend, at + vec3(0, e.y, 0), 0.0).xyz - textureLod(bend, at - vec3(0, e.y, 0), 0.0).xyz) / cell;
    vec3 dz = (textureLod(bend, at + vec3(0, 0, e.z), 0.0).xyz - textureLod(bend, at - vec3(0, 0, e.z), 0.0).xyz) / cell;
    vec3 a = vec3(1, 0, 0) + dx, b = vec3(0, 1, 0) + dy, c = vec3(0, 0, 1) + dz;      // columns of the gradient; normals go with its cofactors
    vec3 m = cross(b, c) * n.x + cross(c, a) * n.y + cross(a, b) * n.z; if (dot(m, m) > 1e-8) n = normalize(m);
    return p + d;
}
)"; }
// fragment shader. vgWear: varnish scuffed dull, primer where a fold chipped, bare steel in the deep scratches, dust over it.
// d: DamagePaint as four normalised bytes; p, n: position and normal in the car's own space (from the vertex shader, before the car's matrix);
// paint: lacquered sheet, otherwise plastic, rubber or bare metal. base, metal, rough, the clear coat and its roughness, metal flakes: changed in place.
inline const char* damageFragmentGLSL() { return R"(
float vgHash(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float vgGrit(vec3 p) { vec3 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    vec4 a = vec4(vgHash(i), vgHash(i + vec3(1, 0, 0)), vgHash(i + vec3(0, 1, 0)), vgHash(i + vec3(1, 1, 0))), b = vec4(vgHash(i + vec3(0, 0, 1)), vgHash(i + vec3(1, 0, 1)), vgHash(i + vec3(0, 1, 1)), vgHash(i + vec3(1, 1, 1)));
    vec4 c = mix(a, b, f.z); return mix(mix(c.x, c.y, f.x), mix(c.z, c.w, f.x), f.y); }
void vgWear(vec4 d, vec3 p, vec3 n, bool paint, inout vec3 base, inout float metal, inout float rough, inout float coat, inout float coatRough, inout float flake) {
    n = abs(normalize(n)); float px = max(length(dFdx(p)), length(dFdy(p))), top = smoothstep(0.62, 0.80, n.y);
    // long scratches in the direction things slid past, broken by a slow pattern: level along the sides, lengthwise on top
    float u = n.x > n.z ? p.z : p.x, near = smoothstep(0.002, 0.006, px), fine = smoothstep(0.0008, 0.0025, px), slow = vgGrit(p * 7.0) * 0.6 + vgGrit(p * 23.0) * 0.4;
    float side = top < 1.0 ? mix(vgGrit(vec3(u * 5.0, p.y * 260.0 + u * 9.0, 7.0)), 0.5, near) * 0.6 + mix(vgGrit(vec3(u * 11.0, p.y * 640.0 - u * 14.0, 3.0)), 0.5, fine) * 0.4 : 0.0;
    float flat_ = top > 0.0 ? mix(vgGrit(vec3(p.z * 5.0, p.x * 260.0 + p.z * 11.0, 1.0)), 0.5, near) * 0.6 + mix(vgGrit(vec3(p.z * 11.0, p.x * 640.0 - p.z * 17.0, 5.0)), 0.5, fine) * 0.4 : 0.0, line = mix(side, flat_, top);
    float s = clamp(d.x, 0.0, 1.0), rub = clamp(s * smoothstep(0.30, 0.75, slow + 0.25 * s) * 1.1, 0.0, 1.0), scuff = smoothstep(0.66 - 0.42 * rub, 0.84 - 0.34 * rub, line) * smoothstep(0.02, 0.15, rub), deep = smoothstep(0.90 - 0.32 * rub, 0.97 - 0.28 * rub, line) * smoothstep(0.25, 0.60, rub);
    // flakes that jumped off along the sharp line of a fold
    float chip = mix(vgGrit(p * 210.0), 0.5, smoothstep(0.003, 0.008, px)) * 0.5 + vgGrit(p * 85.0) * 0.5, c = d.y, off = smoothstep(0.0, 0.05, 0.54 * c * smoothstep(0.38, 0.68, slow) - chip) * step(0.05, c);
    if (paint) {
        float prime = clamp(max(off, 0.9 * deep), 0.0, 1.0), bare = clamp(max(deep * smoothstep(0.35, 0.7, rub), off * smoothstep(0.10, 0.22, 0.54 * c * smoothstep(0.38, 0.68, slow) - chip)), 0.0, 1.0);
        base = mix(base, base * 0.75 + 0.10, 0.55 * scuff); coat *= 1.0 - 0.75 * scuff; coatRough = mix(coatRough, 0.45, scuff * 0.8); rough = mix(rough, 0.55, 0.6 * scuff);
        base = mix(base, vec3(0.23, 0.23, 0.225), prime); metal *= 1.0 - prime; rough = mix(rough, 0.72, prime); coat *= 1.0 - prime; flake *= 1.0 - prime;
        base = mix(base, vec3(0.42, 0.41, 0.40), bare); metal = mix(metal, 1.0, bare); rough = mix(rough, 0.42 + 0.2 * slow, bare);
    } else { base = mix(base, base * 0.6 + 0.11, (metal > 0.5 ? 0.25 : 0.5) * scuff); rough = mix(rough, 0.75, 0.6 * scuff); }
    float g = d.w * smoothstep(0.25, 0.95, 0.35 * slow + 0.35 * vgGrit(p * 55.0) + 0.30 * vgGrit(p * 170.0) + 0.35 * d.w) * 0.6;
    base = mix(base, vec3(0.150, 0.136, 0.118), 0.34 * g); metal *= 1.0 - 0.3 * g; rough = mix(rough, 0.80, 0.45 * g); coat *= 1.0 - 0.45 * g; flake *= 1.0 - g;
}
)"; }
}  // namespace vg
