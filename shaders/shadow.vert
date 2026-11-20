#version 450
#extension GL_GOOGLE_include_directive : require
#include "advanced.glsl"
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=0) out vec2 texcoord;
void main() {
    DrawData d=draws[int(push.config.x)];
    texcoord=mix(d.uv.xy,d.uv.zw,uv)*d.uvTransform.xy+d.uvTransform.zw;
    gl_Position=push.clip*d.model*vec4(position,1);
}
