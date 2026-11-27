#version 450
#extension GL_GOOGLE_include_directive : require
#include "advanced.glsl"
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=4) in uvec4 joints;
layout(location=5) in vec4 weights;
layout(location=0) out vec2 texcoord;
layout(location=1) flat out uint drawIndex;
void main() {
    drawIndex=uint(push.config.x)+uint(gl_InstanceIndex);
    DrawData d=draws[drawIndex];
    texcoord=mix(d.uv.xy,d.uv.zw,uv)*d.uvTransform.xy+d.uvTransform.zw;
    vec4 point=d.model*skinMatrix(d,joints,weights)*vec4(position,1);
    point.xyz=deformEnvironment(d,point.xyz,uv);
    gl_Position=push.clip*point;
}
