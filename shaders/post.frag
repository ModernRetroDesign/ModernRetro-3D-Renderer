#version 450
#extension GL_GOOGLE_include_directive : require
#include "advanced.glsl"
layout(set=0,binding=0) uniform sampler2D images[4];
layout(location=0) in vec2 uv;
layout(location=0) out vec4 pixel;
// clip columns carry exposure/contrast/saturation/tone, tint/encode, bloom and pass settings.
vec3 source(vec2 p) { return texture(images[0],p).rgb; }
vec3 positionAt(vec2 p,float depth) {
    vec4 world=frame.inverseViewProjection*vec4(p*2-1,depth,1);
    return world.xyz/world.w;
}
void main() {
    vec4 grade=push.clip[0],tint=push.clip[1],bloom=push.clip[2],options=push.clip[3];
    int pass=int(options.x);
    vec3 color=source(uv);
    if(pass==1) {
        float brightness=max(max(color.r,color.g),color.b);
        pixel=vec4(color*max(0,brightness-bloom.x)/max(brightness,.001),1); return;
    }
    if(pass==2 || pass==3) {
        vec2 stepUV=(pass==2 ? vec2(1,0) : vec2(0,1))*bloom.z/vec2(textureSize(images[0],0));
        color=source(uv)*.227027;
        color+=(source(uv+stepUV*1.384615)+source(uv-stepUV*1.384615))*.316216;
        color+=(source(uv+stepUV*3.230769)+source(uv-stepUV*3.230769))*.070270;
        pixel=vec4(color,1); return;
    }
    if(options.y>0) {
        float depth=texture(images[2],uv).r;
        vec4 nr=texture(images[1],uv);
        if(depth<.9999 && nr.a<.8) {
            vec3 world=positionAt(uv,depth),N=normalize(nr.xyz*2-1);
            vec3 direction=reflect(normalize(world-frame.eye.xyz),N);
            for(int i=1;i<=24;i++) {
                vec3 samplePoint=world+N*.08+direction*float(i)*.25;
                vec4 projected=frame.viewProjection*vec4(samplePoint,1);
                vec3 ndc=projected.xyz/projected.w;
                vec2 q=ndc.xy*.5+.5;
                if(projected.w<=0 || any(lessThan(q,vec2(0))) || any(greaterThan(q,vec2(1)))) break;
                float sampled=texture(images[2],q).r;
                vec3 surface=positionAt(q,sampled);
                if(sampled<.9999 && length(surface-frame.eye.xyz)<length(samplePoint-frame.eye.xyz) &&
                    length(surface-samplePoint)<.65) {
                    float fade=clamp(min(min(q.x,1-q.x),min(q.y,1-q.y))*8,0,1);
                    color=mix(color,source(q),fade*(1-nr.a)*.35*options.y); break;
                }
            }
        }
    }
    color+=texture(images[3],uv).rgb*bloom.y;
    color*=grade.x;
    if(grade.w==1) color=color/(1+color);
    if(grade.w==2) color=clamp((color*(2.51*color+.03))/(color*(2.43*color+.59)+.14),0,1);
    color=mix(vec3(dot(color,vec3(.2126,.7152,.0722))),color,grade.z);
    color=max(vec3(0),(color-.18)*grade.y+.18)*tint.rgb;
    if(tint.w>0) color=mix(1.055*pow(color,vec3(1/2.4))-.055,12.92*color,lessThan(color,vec3(.0031308)));
    pixel=vec4(color,1);
}
