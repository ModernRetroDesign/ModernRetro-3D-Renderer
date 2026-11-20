#version 450
#extension GL_GOOGLE_include_directive : require
#include "advanced.glsl"
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec3 color;
layout(location=0) out vec3 world;
layout(location=1) out vec3 surfaceNormal;
layout(location=2) out vec2 texcoord;
layout(location=3) out vec3 vertexColor;
void main() {
    vertexColor=color;
    DrawData d=draws[int(push.config.x)];
    vec4 point=d.model*vec4(position,1);
    world=point.xyz;
    surfaceNormal=normalize(transpose(inverse(mat3(d.model)))*normal);
    texcoord=mix(d.uv.xy,d.uv.zw,uv)*d.uvTransform.xy+d.uvTransform.zw;
    gl_Position=push.clip*point;
}
