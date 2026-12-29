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
// fragment shader. vgWear: varnish scuffed dull, primer where a fold chipped, bare steel or black plastic in the deep scratches, dust over it.
// d: DamagePaint as four normalised bytes; p, n: position and normal in the car's own space (from the vertex shader, before the car's matrix);
// skin: 1 lacquered sheet, 2 lacquered plastic (plasticPiece() in vk_crash.h), 0 anything else (true and false still do for 1 and 0). base, metal, rough, the clear coat and its roughness, metal flakes: changed in place.
inline const char* damageFragmentGLSL() { return R"(
float vgHash(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float vgGrit(vec3 p) { vec3 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    vec4 a = vec4(vgHash(i), vgHash(i + vec3(1, 0, 0)), vgHash(i + vec3(0, 1, 0)), vgHash(i + vec3(1, 1, 0))), b = vec4(vgHash(i + vec3(0, 0, 1)), vgHash(i + vec3(1, 0, 1)), vgHash(i + vec3(0, 1, 1)), vgHash(i + vec3(1, 1, 1)));
    vec4 c = mix(a, b, f.z); return mix(mix(c.x, c.y, f.x), mix(c.z, c.w, f.x), f.y); }
// brittle paint: how far from the nearest crack, and the luck of the flake at hand
vec2 vgFlake(vec3 p) { vec3 i = floor(p), f = fract(p); float a = 9.0, b = 9.0, id = 0.0;
    for (int x = -1; x <= 1; ++x) for (int y = -1; y <= 1; ++y) for (int z = -1; z <= 1; ++z) { vec3 o = vec3(x, y, z), c = i + o; vec3 r = o + 0.12 + 0.76 * vec3(vgHash(c), vgHash(c + 17.3), vgHash(c + 41.7)) - f; float q = dot(r, r); if (q < a) { b = a; a = q; id = vgHash(c + 71.9); } else if (q < b) b = q; }
    return vec2(sqrt(b) - sqrt(a), id); }
float vgStreak(float u, float v, float near, float fine) { return mix(vgGrit(vec3(u * 5.0, v * 260.0 + u * 9.0, 7.0)), 0.5, near) * 0.6 + mix(vgGrit(vec3(u * 11.0, v * 640.0 - u * 14.0, 3.0)), 0.5, fine) * 0.4; }      // fine lines along u
void vgWear(vec4 d, vec3 p, vec3 n, int skin, inout vec3 base, inout float metal, inout float rough, inout float coat, inout float coatRough, inout float flake) {
    float up = smoothstep(0.15, 0.85, normalize(n).y); n = abs(normalize(n)); float px = max(length(dFdx(p)), length(dFdy(p))), top = smoothstep(0.62, 0.80, n.y);
    // long scratches in the direction things slid past, broken by a slow pattern: level along the sides, lengthwise on top
    float near = smoothstep(0.002, 0.006, px), fine = smoothstep(0.0008, 0.0025, px), slow = vgGrit(p * 7.0) * 0.6 + vgGrit(p * 23.0) * 0.4, turn = smoothstep(-0.10, 0.10, n.x - n.z), side = 0.0;
    if (top < 1.0 && turn < 1.0) side += (1.0 - turn) * vgStreak(p.x, p.y, near, fine); if (top < 1.0 && turn > 0.0) side += turn * vgStreak(p.z, p.y, near, fine);
    float line = top > 0.0 ? mix(side, vgStreak(p.z, p.x, near, fine), top) : side;
    float s = clamp(d.x, 0.0, 1.0), rub = clamp(s * smoothstep(0.30, 0.75, slow + 0.25 * s) * 1.1, 0.0, 1.0), scuff = smoothstep(0.66 - 0.42 * rub, 0.84 - 0.34 * rub, line) * smoothstep(0.02, 0.15, rub), deep = smoothstep(0.90 - 0.32 * rub, 0.97 - 0.28 * rub, line) * smoothstep(0.25, 0.60, rub);
    if (skin > 0) {
        // along the sharp line of a fold the paint cracks into angular flakes; some of them have jumped off
        float c = d.y * smoothstep(0.34, 0.70, slow), prime = 0.9 * deep, bare = deep * smoothstep(0.35, 0.7, rub), crack = 0.0;
        if (c > 0.12) { vec2 q = vgFlake(p * vec3(95.0, 120.0, 95.0)), r = vgFlake(p * vec3(310.0, 260.0, 310.0)); float far = smoothstep(0.0015, 0.006, px), a = smoothstep(0.22, 1.0, c), off = smoothstep(0.0, 0.04, 0.52 * a - q.y - 0.10 * (1.0 - r.x)), rim = smoothstep(0.02, 0.09 + 25.0 * px, q.x + 0.05 * r.y);
            crack = smoothstep(0.05 + 30.0 * px, 0.015, q.x) * smoothstep(0.26, 0.66, c) * (1.0 - far); prime = max(prime, off); bare = max(bare, off * rim * smoothstep(0.26, 0.38, 0.52 * a - q.y + 0.25 * r.y)); }
        base = mix(base, base * 0.75 + 0.10, 0.55 * scuff); coat *= 1.0 - 0.75 * scuff; coatRough = mix(coatRough, 0.45, scuff * 0.8); rough = mix(rough, 0.55, 0.6 * scuff);
        base *= 1.0 - 0.7 * crack; coat *= 1.0 - crack; base = mix(base, vec3(mix(0.075, 0.21, smoothstep(0.02, 0.35, dot(base, vec3(0.3, 0.59, 0.11))))), prime);      // the maker matches the primer to the colour above it
        metal *= 1.0 - prime; rough = mix(rough, 0.72, prime); coat *= 1.0 - prime; flake *= 1.0 - prime;
        if (skin == 2) { base = mix(base, vec3(0.030, 0.030, 0.031) + 0.05 * scuff, bare); rough = mix(rough, 0.62, bare); }      // black plastic under the primer
        else { base = mix(base, vec3(0.36, 0.355, 0.35), bare); metal = mix(metal, 1.0, bare); rough = mix(rough, 0.42 + 0.2 * slow, bare); }
    } else { base = mix(base, base * 0.6 + 0.11, (metal > 0.5 ? 0.25 : 0.5) * scuff); rough = mix(rough, 0.75, 0.6 * scuff); }
    // what the airbags, the road and the filler of the lamps leave behind: grey dust, more of it where it can lie
    float g = d.w * smoothstep(0.25, 0.95, 0.35 * slow + 0.35 * vgGrit(p * 55.0) + 0.30 * vgGrit(p * 170.0) + 0.35 * d.w) * (0.45 + 0.35 * up);
    base = mix(base, vec3(0.112, 0.112, 0.110), 0.20 * g); metal *= 1.0 - 0.3 * g; rough = mix(rough, 0.80, 0.45 * g); coat *= 1.0 - 0.45 * g; flake *= 1.0 - g;
}
void vgWear(vec4 d, vec3 p, vec3 n, bool paint, inout vec3 base, inout float metal, inout float rough, inout float coat, inout float coatRough, inout float flake) { vgWear(d, p, n, paint ? 1 : 0, base, metal, rough, coat, coatRough, flake); }
// the back of a lacquered panel, which only a wreck shows: raw plastic behind a bumper cover, thin primer coat behind sheet. Ask vgBehind with the
// vertex normal and the position, both in the same space, eye: from the point to the camera.
bool vgBehind(vec3 n, vec3 p, vec3 eye) { vec3 g = cross(dFdx(p), dFdy(p)); if (dot(g, eye) < 0.0) g = -g; return dot(n, g) < -0.15 * length(g); }
void vgInside(vec3 p, int skin, inout vec3 base, inout float metal, inout float rough, inout float coat, inout float flake) {
    float px = max(length(dFdx(p)), length(dFdy(p))), slow = vgGrit(p * 9.0) * 0.6 + vgGrit(p * 31.0) * 0.4, grain = mix(vgGrit(p * 900.0), 0.5, smoothstep(0.0004, 0.0015, px)); metal = 0.0; flake = 0.0; coat = 0.0;
    if (skin == 2) { base = vec3(0.021, 0.0215, 0.0225) * (0.8 + 0.5 * slow + 0.25 * (grain - 0.5)); rough = 0.52 + 0.14 * slow; }
    else { base = base * 0.62 + 0.010; base *= 0.86 + 0.28 * slow; rough = 0.50 + 0.12 * grain; coat = 0.08; }
}
)"; }
}  // namespace vg
