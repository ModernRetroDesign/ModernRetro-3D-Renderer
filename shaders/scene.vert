#version 450

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
layout(location = 3) in vec3 color;

layout(push_constant) uniform Draw {
    mat4 clipFromLocal;
    vec4 color;
    vec4 surface; // Rotation quaternion x/y, pattern, emission
    vec4 inverseScale;
    vec4 fogColor;
} draw;

layout(location = 0) out vec3 surfaceNormal;
layout(location = 1) out vec2 surfaceUV;
layout(location = 2) out vec3 vertexColor;

void main() {
    vertexColor = color;
    gl_Position = draw.clipFromLocal * vec4(position, 1.0);
    vec3 q = vec3(draw.surface.xy, draw.fogColor.w);
    float w = sqrt(max(0.0, 1.0 - dot(q, q)));
    vec3 n = normal * draw.inverseScale.xyz;
    vec3 t = 2.0 * cross(q, n);
    surfaceNormal = n + w * t + cross(q, t);
    uint flags = uint(draw.color.a);
    surfaceUV = uv * vec2(1u + ((flags >> 1u) & 7u), 1u + ((flags >> 4u) & 7u));
}
