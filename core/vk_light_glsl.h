// vk_light_glsl.h - light that knows the car stands in its own way, as shader text. The studio puts it into its own shaders; a game puts the same
// text in front of its fragment shader (GLSL 330 and up, Vulkan GLSL included: no uniforms, only functions) or copies the lines it needs.
//
//   attribute  vec4 open (4 bytes per vertex, unorm) from vg::carOpenness(): x how much of the sky this place sees, yzw from where (* 2 - 1)
//   vertex     vWay = mat3(model) * (open.yzw * 2 - 1);  vOpen = open.x;   doors ajar: mix the closed set and the open set first
//   ambient    light *= vgBounce(vOpen, albedo);                          instead of the sky's full light
//   mirror     float s = vgSeen(vOpen, vWay, R, roughness);  reflection = mix(vgOwn(sky, paint), reflection, s);
//   lenses     materials "Lens_...": solid glass; light = vgLens(...), see below
#pragma once
namespace vg {
inline const char* lightFragmentGLSL() { return R"(
// What a surface mirrors along R comes from outside only within the cone through which it sees out at all: grilles, arches, gaps and the flank
// under a shoulder stop shining like the sky. (Cone against cone, as in ground truth occlusion.)
float vgSeen(float open, vec3 way, vec3 R, float rough) {
    float l = length(way); if (l < 0.05) return 1.0;
    float cone = asin(sqrt(clamp(open, 0.0, 1.0))), lobe = max(acos(exp2(-3.32193 * rough * rough * rough * rough)), 0.20), d = acos(clamp(dot(R, way) / l, -1.0, 1.0));
    return mix(1.0 - smoothstep(cone - lobe, cone + lobe, d), 1.0, max(0.5 * open, smoothstep(0.72, 0.97, open)));
}
// Light that reaches a place after it has been about in it: a bright cabin closes softly, a black gap hard.
vec3 vgBounce(float open, vec3 albedo) {
    vec3 a = 2.0404 * albedo - 0.3324, b = -4.7951 * albedo + 0.6417, c = 2.7552 * albedo + 0.6903;
    return max(vec3(open), ((open * a + b) * open + c) * open);
}
// What the car shows itself where the sky is not seen: its own paint in the light round about, and dark gaps.
vec3 vgOwn(vec3 skyLight, vec3 paint) { return skyLight * (0.30 * paint + 0.03); }
// A lens as a solid piece of glass: the view bends going in and again going out behind. outDir: where to look up the surroundings through it;
// colour: tint of its glass; returns the share of light that goes through (multiply by the surroundings along outDir and by colour).
float vgLens(vec3 N, vec3 V, out vec3 outDir) {
    vec3 q = refract(-V, N, 1.0 / 1.49); vec3 back = -normalize(N + 0.9 * q); vec3 o = refract(q, back, 1.49); outDir = dot(o, o) > 0.01 ? o : reflect(q, back);
    float c = 1.0 - max(dot(N, V), 0.0), F = 0.04 + 0.96 * c * c * c * c * c; return (1.0 - F) * (1.0 - F);
}
)"; }
// With ray tracing hardware (Vulkan, GL_EXT_ray_query) the cone gives way to one real ray, for paint, glass and chrome near the camera:
// s = min(s, vgSeenRay(...)) where the lobe is narrow (roughness below 0.3). cars: acceleration structure of the cars, panes left out of it.
inline const char* lightRayGLSL() { return R"(
float vgSeenRay(accelerationStructureEXT cars, vec3 p, vec3 Ng, vec3 R, float far) {
    rayQueryEXT q; rayQueryInitializeEXT(q, cars, gl_RayFlagsOpaqueEXT | gl_RayFlagsTerminateOnFirstHitEXT, 0xFF, p + Ng * 0.002, 0.0, R, far);
    while (rayQueryProceedEXT(q)) {}
    return rayQueryGetIntersectionTypeEXT(q, true) == gl_RayQueryCommittedIntersectionNoneEXT ? 1.0 : 0.0;
}
)"; }
}  // namespace vg
