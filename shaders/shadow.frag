#version 450
#extension GL_GOOGLE_include_directive : require
#include "advanced.glsl"
layout(set=0,binding=0) uniform sampler2D maps[4];
layout(location=0) in vec2 texcoord;
layout(location=1) flat in uint drawIndex;
void main() {
    DrawData d=draws[drawIndex];
    vec4 color=texture(maps[0],d.options.w==1 ? texcoord : fract(texcoord))*d.color;
    if(d.options.z==0) color.a=1;
    if(color.a<=0 || (d.options.z!=0 && color.a<max(.1,d.options.y))) discard;
    if((int(d.style.z)&8)==0 && !gl_FrontFacing) discard;
}
