// SPDX-License-Identifier: MIT
#version 450
layout(set=0,binding=0) uniform sampler2D sourceImage;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 pixel;
layout(push_constant) uniform Display {
    vec4 a; // scanline, mask, curvature, glow
    vec4 b; // softness, bleed, vignette, convergence
    vec4 c; // brightness, scanline rows, mask pattern, unorm attachment
    vec4 d; // static interlace treatment, content y, content height, output height
    vec4 e; // working range, final output mode, scRGB paper white scale, peak scale
} settings;
vec3 decode(vec3 v) {return mix(v/12.92,pow((v+.055)/1.055,vec3(2.4)),step(vec3(.04045),v));}
vec3 encode(vec3 v) {return mix(v*12.92,1.055*pow(max(v,vec3(0)),vec3(1.0/2.4))-.055,step(vec3(.0031308),v));}
vec3 readColor(vec2 p) {
    vec3 v=texture(sourceImage,clamp(p,vec2(0),vec2(1))).rgb;
    return settings.c.w>.5?decode(v):v;
}
void main() {
    if(settings.e.y>.5) {
        pixel=vec4(clamp(readColor(uv)*settings.e.z,vec3(0),vec3(settings.e.w)),1);return;
    }
    vec2 q=uv*2-1;
    vec2 p=(q*(1+settings.a.z*.15*dot(q,q)))*.5+.5;
    if(any(lessThan(p,vec2(0)))||any(greaterThan(p,vec2(1)))) {pixel=vec4(0,0,0,1);return;}
    vec2 stepUV=1/vec2(textureSize(sourceImage,0));
    vec3 center=readColor(p);
    vec3 soft=(readColor(p+vec2(stepUV.x,0))+readColor(p-vec2(stepUV.x,0))+
               readColor(p+vec2(0,stepUV.y))+readColor(p-vec2(0,stepUV.y)))*.25;
    vec3 color=mix(center,soft,settings.b.x*.7);
    float channelOffset=settings.b.w*1.5+settings.b.y*2;
    color.r=mix(color.r,readColor(p+vec2(stepUV.x*channelOffset,0)).r,min(1,settings.b.y+settings.b.w));
    color.b=mix(color.b,readColor(p-vec2(stepUV.x*channelOffset,0)).b,min(1,settings.b.y+settings.b.w));
    color+=soft*settings.a.w*.25;
    float row=(p.y*settings.d.w-settings.d.y)/max(settings.d.z,1)*settings.c.y;
    float line=.5+.5*cos(6.28318530718*row);
    color*=1-settings.a.x*line*.65;
    if(settings.d.x>.5)color*=1-.08*mod(floor(row),2);
    int column=int(mod(floor(gl_FragCoord.x),3));
    vec3 triad=column==0?vec3(1,.45,.45):column==1?vec3(.45,1,.45):vec3(.45,.45,1);
    if(settings.c.z<.5)triad*=mod(floor(gl_FragCoord.y),2)==0?1:.82;
    color*=mix(vec3(1),triad,settings.a.y);
    color*=1-settings.b.z*.65*clamp(dot(q,q)*.5,0,1);
    color=clamp(color*settings.c.x,0,max(1,settings.e.x));
    pixel=vec4(settings.c.w>.5?encode(color):color,1); // Opaque SDR display output.
}
