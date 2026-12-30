#version 450
layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNrm;
layout(location = 2) in vec2 inUV;
layout(location = 6) in vec4 inOpen;      // vg::carOpenness(), 4 bytes per vertex
#ifdef MOVING_PARTS
layout(location = 3) in vec4 row0;
layout(location = 4) in vec4 row1;
layout(location = 5) in vec4 row2;
#endif
layout(push_constant) uniform PC { mat4 viewProj; vec4 base; vec4 params; vec4 cam; vec4 light; } pc;
layout(location = 0) out vec3 vPos;
layout(location = 1) out vec3 vNrm;
layout(location = 2) out vec4 vOpen;
void main() {
    if (pc.cam.w < 0.0) {
        vec2 p = vec2(gl_VertexIndex == 1 ? 3 : -1, gl_VertexIndex == 2 ? 3 : -1);
        gl_Position = vec4(p, 1.0, 1.0);
        vPos = mat3(pc.viewProj) * vec3(p, 1.0);
        vNrm = vec3(0,1,0); vOpen = vec4(1,0,0,0);
        return;
    }
#ifdef MOVING_PARTS
    mat3 rot = transpose(mat3(row0.xyz, row1.xyz, row2.xyz));
    vPos = rot * inPos + vec3(row0.w, row1.w, row2.w);
    vNrm = rot * inNrm; vOpen = vec4(inOpen.x, rot * (inOpen.yzw * 2.0 - 1.0));
#else
    vPos = inPos; vNrm = inNrm; vOpen = vec4(inOpen.x, inOpen.yzw * 2.0 - 1.0);
#endif
    gl_Position = pc.viewProj * vec4(vPos, 1.0);
    gl_Position.y = -gl_Position.y;   // Vulkan clip space has +Y down
}
