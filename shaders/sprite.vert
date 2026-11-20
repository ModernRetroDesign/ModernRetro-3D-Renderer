#version 450

layout(push_constant) uniform Draw {
    mat4 clip;
    vec4 uv;
    vec4 tint;
    vec4 options; // Alpha threshold, encode RGB for an UNORM surface.
} draw;

layout(location = 0) out vec2 spriteUV;
const vec2 corners[6] = vec2[](vec2(0,0), vec2(1,0), vec2(1,1), vec2(0,0), vec2(1,1), vec2(0,1));

void main() {
    vec2 corner = corners[gl_VertexIndex];
    gl_Position = draw.clip * vec4(corner, 0, 1);
    spriteUV = mix(draw.uv.xy, draw.uv.zw, corner);
}
