#version 450
layout(location = 0) in vec3 vPos;
layout(location = 1) in vec3 vNrm;
layout(location = 2) in vec4 vOpen;      // openness and the way out of it
layout(location = 0) out vec4 outColor;
layout(push_constant) uniform PC { mat4 viewProj; vec4 base; vec4 params; vec4 cam; vec4 light; } pc;
// @vk_light_glsl.h
// World-space studio lighting. The reflected panels broaden with roughness.
float box(vec2 p, vec2 extent, float width) {
    vec2 r = abs(p) - extent;
    return 1.0 - smoothstep(-width, width, max(r.x,r.y));
}
vec3 studio(vec3 d, float rough) {
    float b = 0.045 + rough*rough*1.8;
    float sky = smoothstep(-0.19-b,0.13+b,d.y);
    vec3 c = mix(vec3(0.026),vec3(0.22,0.24,0.29),sky);
    float a = 1.0 / (1.0+rough*rough*5.0);
    vec2 ceiling = d.xz / max(d.y,0.01);
    c += vec3(2.6,2.8,3.2)*a*box(ceiling+vec2(0.3,0.2),vec2(0.55,1.3),b)*max(d.y,0.0);
    vec2 wall = d.zy / max(abs(d.x),0.01);
    c += vec3(2.7,2.8,3.1)*a*box(wall-vec2(0.0,0.47),vec2(1.7,0.13),b);
    c += vec3(0.8,0.77,0.70)*a*box(wall-vec2(0.55,0.16),vec2(1.25,0.035),b);
    c += vec3(1.9,1.75,1.5)*a*box(d.xy/max(abs(d.z),0.01)-vec2(0.15,0.42),vec2(0.65,0.24),b);
    return c;
}
void main() {
    if (pc.cam.w < 0.0) {
        vec3 ray = normalize(vPos);
        vec2 p = pc.cam.xz + ray.xz * pc.cam.y / max(-ray.y,0.001);
        if (pc.light.x > 0.0) {
            vec2 cell = round(p/pc.light.xy + vec2(1.5,1.0));
            p -= (clamp(cell, vec2(0), vec2(3,2)) - vec2(1.5,1.0)) * pc.light.xy;
        }
        vec2 q = (p - vec2(0.0,pc.base.z)) / pc.base.xy;
        vec2 w = vec2(abs(p.x),p.y);
        float t = min(length((w-pc.params.xy)*vec2(3.7,3.0)),length((w-pc.params.zw)*vec2(3.7,3.0)));
        float shadow = (1.0 - 0.82*exp(-0.9*dot(q*q,q*q)))*(1.0 - 0.94*exp(-t*t));
        vec3 bg = mix(vec3(0.40,0.42,0.46),vec3(0.13,0.14,0.16),smoothstep(-0.04,0.21,ray.y));
        bg *= 1.0 - 0.36*smoothstep(0.0,0.7,-ray.y);
        outColor = vec4(bg*shadow,1.0);
        return;
    }
    vec3 N = normalize(vNrm);
    vec3 V = normalize(pc.cam.xyz-vPos);
    if (dot(N,V)<0.0) N = -N;
    float nv = clamp(dot(N,V),0.0,1.0);
    float metal = pc.params.x, rough = pc.params.y, coat = pc.params.z;
    vec3 base = pc.base.rgb;
    float fresnel = pow(1.0-nv,5.0);
    vec3 F = mix(mix(vec3(0.04),base,metal),vec3(1.0),fresnel);
    vec3 R = reflect(-V,N);
    vec3 diffuse = base*(1.0-metal)*(0.18+0.64*smoothstep(-0.8,1.0,N.y));
    diffuse *= vgBounce(vOpen.x, base*(1.0-metal));
    vec3 own = vgOwn(vec3(0.5), vec3(0.2));      // what the car shows itself where it stands in its own way
    vec3 col = diffuse + mix(own, studio(R,rough), vgSeen(vOpen.x, vOpen.yzw, R, rough))*F;
    float fc = 0.04 + 0.96*fresnel;
    if (coat > 0.0) col = mix(col,mix(own,studio(R,pc.params.w),vgSeen(vOpen.x,vOpen.yzw,R,pc.params.w)),fc*coat);
    float alpha = pc.base.a;
    if (pc.cam.w > 0.0) {
        alpha = mix(alpha,0.96,fc);
        if (pc.cam.w > 1.5) col += vec3(0.08,0.21,0.43)*(1.0-nv);
    }
    col *= 0.42 + 0.58*smoothstep(0.02,0.48,vPos.y);
    col += pc.light.rgb * pc.light.w;
    col = clamp((col*(2.51*col+0.03))/(col*(2.43*col+0.59)+0.14),0.0,1.0);
    outColor = vec4(pow(col,vec3(1.0/2.2)),alpha);
}
