#version 450
layout(location = 0) in vec3 vPos;
layout(location = 1) in vec3 vNrm;
layout(location = 0) out vec4 outColor;
layout(push_constant) uniform PC { mat4 viewProj; vec4 base; vec4 params; vec4 cam; } pc;
// params: x metallic, y roughness, z clearcoat, w emissive
vec3 env(vec3 d) {   // tiny analytic studio: dark room, overhead softbox, two side strips
    vec3 c = mix(vec3(0.02), vec3(0.20), smoothstep(-0.2, 0.06, d.y));
    c = mix(c, vec3(0.04), smoothstep(0.1, 0.8, d.y));
    if (d.y > 0.05) { vec2 p = d.xz / d.y * 5.0; c += vec3(5.0) * smoothstep(1.9, 1.6, abs(p.x)) * smoothstep(3.9, 3.5, abs(p.y)); }
    float sx = abs(d.x); if (sx > 0.2) { vec3 p = d / sx * 6.0; c += vec3(3.0) * smoothstep(4.6, 4.4, abs(p.z)) * smoothstep(0.42, 0.30, abs(p.y - 0.6)); }
    return c;
}
void main() {
    vec3 N = normalize(vNrm);
    vec3 V = normalize(pc.cam.xyz - vPos);
    if (dot(N, V) < 0.0) N = -N;
    float metal = pc.params.x, rough = pc.params.y, cc = pc.params.z;
    vec3 base = pc.base.rgb;
    float nv = max(dot(N, V), 0.0);
    vec3 f0 = mix(vec3(0.04), base, metal);
    vec3 F = f0 + (1.0 - f0) * pow(1.0 - nv, 5.0);
    vec3 R = reflect(-V, N);
    vec3 spec = mix(env(R), env(N) * 0.7, rough) * F;
    vec3 diff = base * (1.0 - metal) * (0.35 * env(N) + 0.25);
    vec3 col = diff + spec;
    if (cc > 0.0) { float fc = 0.04 + 0.96 * pow(1.0 - nv, 5.0); col = col * (1.0 - fc * cc) + env(R) * fc * cc; }
    col += base * pc.params.w * 4.0;
    col = col / (col + 0.8);            // simple tone map
    outColor = vec4(pow(col, vec3(1.0 / 2.2)), pc.base.a);
}
