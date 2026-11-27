// SPDX-License-Identifier: MIT
#version 450
layout(set=0,binding=0) uniform sampler2D movie;
layout(set=1,binding=0,std140) uniform Grade {vec4 controls;vec4 tint;vec4 lift;vec4 gamma;vec4 gain;} grade;
layout(push_constant) uniform Draw {mat4 clip;vec4 uv;vec4 tint;vec4 options;} draw;
layout(location=0) in vec2 spriteUV;
layout(location=0) out vec4 pixel;
void main(){
    if(draw.options.w>0){pixel=draw.tint;return;}
    pixel=texture(movie,spriteUV)*draw.tint;
    vec3 color=pixel.rgb*grade.controls.x;
    if(grade.controls.w==1)color=color/(1+color);
    if(grade.controls.w==2)color=clamp((color*(2.51*color+.03))/(color*(2.43*color+.59)+.14),0,1);
    color=mix(vec3(dot(color,vec3(.2126,.7152,.0722))),color,grade.controls.z);
    color=max(vec3(0),(color-.18)*grade.controls.y+.18)*grade.tint.rgb;
    color=pow(max(vec3(0),color+grade.lift.rgb),1/grade.gamma.rgb)*grade.gain.rgb;
    if(draw.options.y>0)color=mix(1.055*pow(color,vec3(1/2.4))-.055,12.92*color,lessThan(color,vec3(.0031308)));
    pixel.rgb=color;
}
