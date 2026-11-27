// SPDX-License-Identifier: MIT
#version 450
#extension GL_GOOGLE_include_directive : require
#include "advanced.glsl"
layout(location=0) in vec2 uv;
layout(location=0) out vec4 pixel;
layout(location=1) out vec4 normalRoughness;
void main() {
    vec4 p=frame.inverseViewProjection*vec4(uv*2-1,.9999,1);
    pixel=vec4(skyRadiance(normalize(p.xyz/p.w-frame.eye.xyz)),1);
    normalRoughness=vec4(.5,.5,1,1);
}
