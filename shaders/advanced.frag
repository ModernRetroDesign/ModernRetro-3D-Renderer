#version 450
#extension GL_GOOGLE_include_directive : require
#include "advanced.glsl"
layout(set=0,binding=0) uniform sampler2D maps[4];
layout(location=0) in vec3 world;
layout(location=1) in vec3 surfaceNormal;
layout(location=2) in vec2 texcoord;
layout(location=3) in vec3 vertexColor;
layout(location=4) flat in uint drawIndex;
layout(location=0) out vec4 pixel;
layout(location=1) out vec4 normalRoughness;
const float pi=3.14159265359;
void main() {
    DrawData d=draws[drawIndex];
    vec2 uv=texcoord;
    if(d.options.w==1) {
        vec2 halfPixel=.5/vec2(textureSize(maps[0],0));
        uv=clamp(uv,min(d.uv.xy,d.uv.zw)+halfPixel,max(d.uv.xy,d.uv.zw)-halfPixel);
    } else uv=fract(uv);
    vec4 sampleColor=texture(maps[0],uv)*d.color*vec4(vertexColor,1);
    if(d.options.z==0) sampleColor.a=1;
    if(sampleColor.a<=0 || (d.options.z==1 && sampleColor.a<d.options.y)) discard;
    int flags=int(d.style.z);
    if((flags&8)==0 && !gl_FrontFacing) discard;
    vec3 N=normalize(surfaceNormal);
    if(!gl_FrontFacing) N=-N;
    if((flags&1)!=0) {
        vec3 q1=dFdx(world),q2=dFdy(world);
        vec2 st1=dFdx(texcoord),st2=dFdy(texcoord);
        vec3 T=q1*st2.y-q2*st1.y;
        if(dot(T,T)>1e-8) {
            T=normalize(T-N*dot(N,T));
            vec3 B=normalize(cross(N,T))*sign(st1.x*st2.y-st1.y*st2.x);
            vec3 mapped=texture(maps[1],uv).xyz*2-1;
            mapped.xy*=d.options.x;
            N=normalize(mat3(T,B,N)*mapped);
        }
    }
    vec3 base=sampleColor.rgb;
    vec3 orm=(flags&2)!=0 ? texture(maps[2],uv).rgb : vec3(1);
    float metallic=clamp(d.surface.x*orm.b,0,1),roughness=clamp(d.surface.y*orm.g,.045,1);
    float ao=orm.r*d.surface.z;
    if(frame.environment.x>0 && d.optics.w>0) {base*=mix(1,.62,d.optics.w);roughness=mix(roughness,.09,d.optics.w);}
    if(frame.environment.x>0 && d.animation.w>0) {
        float snow=frame.weather.w*smoothstep(.3,.9,N.y);
        base=mix(base,vec3(.8,.85,.9),snow);roughness=mix(roughness,.95,snow);
    }
    vec3 V=normalize(frame.eye.xyz-world),F0=mix(vec3(.04),base,metallic);
    vec3 color=base*frame.ambient.rgb*ao;
    float influence=0;
    bool unlit=d.options.w==1 && d.style.x==0;
    bool emissiveSprite=d.options.w==1 && d.style.x==3;
    if(unlit || emissiveSprite) color=base;
    else if(d.options.w!=1 || d.style.x==2) {
        for(int i=0;i<int(frame.settings.x);i++) {
            LightData light=frame.lights[i];
            vec3 delta=light.positionType.xyz-world;
            float distanceToLight=length(delta),attenuation=1;
            vec3 L=light.positionType.w==0 ? normalize(-light.directionRange.xyz) : delta/max(distanceToLight,.001);
            if(light.positionType.w!=0) {
                float r=distanceToLight/light.directionRange.w;
                attenuation=pow(clamp(1-pow(r,4),0,1),2)/max(distanceToLight*distanceToLight,.01);
                if(light.positionType.w==2) {
                    float angle=dot(-L,normalize(light.directionRange.xyz));
                    attenuation*=smoothstep(light.coneShadow.y,light.coneShadow.x,angle);
                }
            }
            float noL=max(dot(N,L),0),noV=max(dot(N,V),.001);
            if(noL<=0) continue;
            vec3 H=normalize(V+L);
            float a=roughness*roughness,a2=a*a,noH=max(dot(N,H),0),voH=max(dot(V,H),0);
            float D=a2/max(pi*pow(noH*noH*(a2-1)+1,2),.00001);
            float k=pow(roughness+1,2)/8;
            float G=(noV/(noV*(1-k)+k))*(noL/(noL*(1-k)+k));
            vec3 F=F0+(1-F0)*pow(1-voH,5);
            vec3 specular=D*G*F/max(4*noV*noL,.001);
            vec3 brdf=frame.settings.y>0 ? (1-F)*(1-metallic)*base/pi+specular : base/pi;
            int slot=int(light.coneShadow.z);
            if(slot==0 && light.coneShadow.w>1) {
                vec4 near=frame.shadowMatrix[0]*vec4(world,1);
                if(any(greaterThan(abs(near.xy/near.w),vec2(.92)))) slot=1;
            }
            float shadow=visibility(world,N,slot);
            color+=brdf*light.colorIntensity.rgb*light.colorIntensity.w*attenuation*noL*shadow;
            influence+=attenuation*noL*shadow;
        }
        vec3 F=F0+(1-F0)*pow(1-max(dot(N,V),0),5);
        float reflection=frame.environment.x>0 && d.environment.x>0?d.optics.y:1;
        color+=environment(reflect(-V,N),roughness)*F*(1-roughness*.65)*ao*frame.settings.z*reflection;
    }
    color+=d.emissiveColor.rgb*((flags&4)!=0 ? texture(maps[3],uv).rgb : vec3(1))*d.surface.w;
    float distanceToEye=length(world-frame.eye.xyz);
    float fog=1-exp(-pow(max(0,distanceToEye-frame.fog.y)*frame.fog.x,2));
    if(d.style.y>0) color=mix(color,frame.fogColor.rgb,clamp(fog,0,1));
    if(frame.environment.x>0) {
        float heightFog=1-exp(-distanceToEye*frame.effects.z*exp(-max(0,world.y-frame.effects.w)*.5));
        if(d.style.y>0)color=mix(color,frame.fogColor.rgb,clamp(heightFog,0,1));
        color+=frame.weather.y*base;
    }
    int debug=int(frame.settings.w);
    if(debug==1) color=N*.5+.5;
    if(debug==2) color=vec3(roughness);
    if(debug==3) color=vec3(metallic);
    if(debug==4) color=base;
    if(debug==5) color=vec3(gl_FragCoord.z);
    if(debug==6) color=vec3(visibility(world,N,0));
    if(debug==7) color=vec3(influence);
    if(debug==8) color=vec3(max(max(color.r,color.g),color.b)/4);
    pixel=vec4(color,sampleColor.a);
    normalRoughness=vec4(N*.5+.5,roughness);
    if(frame.environment.x>0 && d.animation.y>0) {
        vec3 n=N/(abs(N.x)+abs(N.y)+abs(N.z));
        vec2 oct=n.z>=0?n.xy:(1-abs(n.yx))*mix(vec2(-1),vec2(1),greaterThanEqual(n.xy,vec2(0)));
        normalRoughness=vec4(oct,gl_FragCoord.z,-(d.environment.x==1 && d.animation.z>0?1:2)-d.optics.x);
    }
}
