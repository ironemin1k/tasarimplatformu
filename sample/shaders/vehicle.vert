#version 450
layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNrm;
layout(location = 2) in vec2 inUV;
layout(push_constant) uniform PC { mat4 viewProj; vec4 base; vec4 params; vec4 cam; } pc;
layout(location = 0) out vec3 vPos;
layout(location = 1) out vec3 vNrm;
void main() {
    vPos = inPos; vNrm = inNrm;
    gl_Position = pc.viewProj * vec4(inPos, 1.0);
    gl_Position.y = -gl_Position.y;   // Vulkan clip space has +Y down
}
