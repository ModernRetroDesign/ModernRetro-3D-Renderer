#version 450
#extension GL_GOOGLE_include_directive : require
#include "advanced.glsl"
layout(set=0,binding=0) uniform sampler2D images[4];
layout(location=0) in vec2 uv;
layout(location=0) out vec4 pixel;
// clip columns carry exposure/contrast/saturation/tone, tint/encode, bloom and pass settings.
vec3 source(vec2 p) {
    if(frame.gradePaletteSettings.y>0) {
        ivec2 size=textureSize(images[0],0);
        return texelFetch(images[0],clamp(ivec2(p*vec2(size)),ivec2(0),size-1),0).rgb;
    }
    return texture(images[0],p).rgb;
}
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
    if(frame.environment.x>0) {
        float depth=texture(images[2],uv).r;
        vec4 nr=texture(images[1],uv);
        if(nr.a<=-1) {
            // Special transparent surfaces overwrite this auxiliary target only. Main depth remains opaque.
            vec3 n=vec3(nr.xy,1-abs(nr.x)-abs(nr.y));
            if(n.z<0)n.xy=(1-abs(n.yx))*mix(vec2(-1),vec2(1),greaterThanEqual(n.xy,vec2(0)));
            n=normalize(n);
            vec2 q=clamp(uv+n.xz*fract(-nr.a),vec2(.001),vec2(.999));
            vec4 other=texture(images[1],q);
            float background=texture(images[2],q).r;
            // Reject foreground leaks and offsets leaving the same refractive surface.
            if(other.a<=-1 && abs(other.z-nr.z)<.02 && background>nr.z)color=mix(color,source(q),.35);
            if(nr.a>-1.2 && depth<.9999 && depth>nr.z) {
                float thickness=length(positionAt(uv,depth)-positionAt(uv,nr.z));
                color+=vec3(.15,.23,.22)*(1-smoothstep(0,.18,thickness))*.25;
            }
        }
        if(frame.weather.z>0) {
            vec2 offset=vec2(sin(uv.y*40+frame.environment.y*1.1),cos(uv.x*35+frame.environment.y*.9))*frame.effects.x;
            color=mix(color,source(clamp(uv+offset,vec2(0),vec2(1))),.25);
            float distanceToEye=depth<.9999?length(positionAt(uv,depth)-frame.eye.xyz):50;
            float attenuation=1-exp(-distanceToEye*frame.underwater.w);
            color=mix(color,frame.underwater.rgb,clamp(attenuation,0,1));
            // Presentation approximation; no physical photon transport or world collision inference.
            if(depth<.9999) {
                vec3 p=positionAt(uv,depth);
                float caustic=pow(max(0,sin(p.x*7+frame.environment.y)+sin(p.z*9-frame.environment.y*.7))*.5,8);
                color+=vec3(.1,.3,.25)*caustic*frame.effects.y;
            }
        }
    }
    if(options.y>0) {
        float depth=texture(images[2],uv).r;
        vec4 nr=texture(images[1],uv);
        if(depth<.9999 && nr.a>=0 && nr.a<.8) {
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
    if(any(notEqual(frame.gradeLift.rgb,vec3(0))) || any(notEqual(frame.gradeGamma.rgb,vec3(1))) ||
       any(notEqual(frame.gradeGain.rgb,vec3(1))))
        color=pow(max(vec3(0),color+frame.gradeLift.rgb),1/frame.gradeGamma.rgb)*frame.gradeGain.rgb;
    if(frame.gradePaletteSettings.x>0) {
        float best=1e30;vec3 approved=frame.gradePalette[0].rgb;
        for(int i=0;i<int(frame.gradePaletteSettings.x);++i) {
            vec3 delta=color-frame.gradePalette[i].rgb;float distance=dot(delta,delta);
            if(distance<best){best=distance;approved=frame.gradePalette[i].rgb;}
        }
        color=approved;
    }
    if(tint.w>0) color=mix(1.055*pow(color,vec3(1/2.4))-.055,12.92*color,lessThan(color,vec3(.0031308)));
    pixel=vec4(color,1);
}
