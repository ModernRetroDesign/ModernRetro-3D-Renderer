// SPDX-License-Identifier: MIT
struct LightData { vec4 positionType; vec4 directionRange; vec4 colorIntensity; vec4 coneShadow; };
struct DrawData {
    mat4 model;
    vec4 color;
    vec4 surface;
    vec4 options;
    vec4 uv;
    vec4 uvTransform;
    vec4 style;
    vec4 emissiveColor;
    vec4 skin; // matrix offset, palette size; zero size means static
    vec4 environment; // surface type, wave amplitude/frequency/speed
    vec4 optics; // refraction offset, reflection, foliage wind, wetness
    vec4 animation; // phase, depth-aware optics metadata enabled
};
layout(set=1,binding=0,std140) uniform Frame {
    mat4 viewProjection;
    mat4 inverseViewProjection;
    mat4 shadowMatrix[3];
    vec4 eye;
    vec4 ambient;
    vec4 fog;
    vec4 fogColor;
    vec4 settings; // light count, PBR, reflection strength, debug mode
    vec4 shadowSettings; // bias, normal bias, atlas enabled, environment texture
    LightData lights[8];
    vec4 environment; // enabled, source seconds, sky mode, sky enabled
    vec4 zenith, horizon, sun, moon, sky, wind, weather, underwater, effects, windConfig;
    vec4 gradeLift, gradeGamma, gradeGain;
    vec4 gradePaletteSettings;
    vec4 gradePalette[256];
} frame;
layout(set=1,binding=1,std430) readonly buffer Draws { DrawData draws[]; };
layout(set=1,binding=2) uniform sampler2D shadowAtlas;
layout(set=1,binding=3) uniform sampler2D environmentMap;
layout(set=1,binding=4,std430) readonly buffer SkinMatrices { mat4 skinMatrices[]; };
mat4 skinMatrix(DrawData d,uvec4 joints,vec4 weights) {
    if(d.skin.y==0 || dot(weights,vec4(1))==0) return mat4(1);
    mat4 m=mat4(0);
    for(int i=0;i<4;i++) if(weights[i]>0 && joints[i]<uint(d.skin.y))
        m+=skinMatrices[uint(d.skin.x)+joints[i]]*weights[i];
    return m;
}
layout(push_constant) uniform Push { mat4 clip; vec4 config; } push;
float visibility(vec3 world, vec3 normal, int slot) {
    if (frame.shadowSettings.z == 0 || slot < 0) return 1;
    vec4 p = frame.shadowMatrix[slot] * vec4(world + normal * frame.shadowSettings.y,1);
    p.xyz /= p.w;
    if (any(greaterThan(abs(p.xy),vec2(1))) || p.z < 0 || p.z > 1) return 1;
    vec2 local = p.xy * .5 + .5;
    vec2 uv = vec2((local.x + float(slot))/3,local.y);
    vec2 texel = 1.0 / vec2(textureSize(shadowAtlas,0));
    float result=0;
    for(int y=-1;y<=1;y++) for(int x=-1;x<=1;x++) {
        vec2 q=uv+vec2(x,y)*texel;
        q.x=clamp(q.x,float(slot)/3+texel.x*.5,float(slot+1)/3-texel.x*.5);
        result += p.z-frame.shadowSettings.x <= texture(shadowAtlas,q).r ? 1 : 0;
    }
    return result/9;
}
float envNoise(vec2 p) { return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453); }
vec3 skyRadiance(vec3 direction) {
    vec3 d=normalize(direction);
    vec3 result=mix(frame.horizon.rgb,frame.zenith.rgb,pow(clamp(d.y,0,1),.55));
    if(frame.environment.z>0 && frame.shadowSettings.w>0) {
        vec2 uv=vec2(atan(d.z,d.x)/6.2831853+.5,acos(clamp(d.y,-1,1))/3.14159265);
        result=texture(environmentMap,uv).rgb;
    } else {
        float sun=pow(max(dot(d,normalize(frame.sun.xyz)),0),800);
        float moon=pow(max(dot(d,normalize(frame.moon.xyz)),0),1800);
        result+=vec3(1,.83,.55)*sun*frame.sun.w+vec3(.65,.76,1)*moon*frame.moon.w;
        vec2 cells=floor(d.xz/max(.05,d.y)*400);
        result+=vec3(step(.997,envNoise(cells))*frame.sky.x*smoothstep(0,.3,d.y));
    }
    if(d.y>0) {
        vec2 p=d.xz/max(d.y,.12)*frame.sky.z+frame.wind.xz*frame.wind.w*frame.environment.y*.015;
        float cloud=(sin(p.x*1.3+sin(p.y*.6))+sin(p.y*1.9+cos(p.x*.8)))*.25+.5;
        cloud=smoothstep(1-frame.sky.y,1,cloud)*smoothstep(0,.2,d.y);
        result=mix(result,vec3(.72,.77,.83),cloud*.8);
    }
    result=mix(result,frame.horizon.rgb,frame.sky.w*pow(1-abs(d.y),4));
    return result+vec3(frame.weather.y);
}
vec3 deformEnvironment(DrawData d,vec3 world,vec2 uv) {
    if(frame.environment.x==0) return world;
    float t=frame.environment.y;
    if(d.environment.x==1) {
        float phase=t*d.environment.w+d.animation.x;
        world.y+=d.environment.y*(sin(world.x*d.environment.z+phase)+.5*sin(world.z*d.environment.z*1.37+phase*.83));
    }
    if(d.environment.x==3 && d.optics.z>0) {
        float bend=pow(clamp(1-uv.y,0,1),2)*d.optics.z;
        float phase=frame.windConfig.z*.713+world.x*.17+world.z*.23;
        float speed=frame.wind.w+frame.windConfig.x*(.5+.5*sin(t*.73+phase));
        float noise=frame.windConfig.y*sin(t*1.37+phase)*sin(t*.41+world.y);
        vec2 wind=frame.wind.xz*speed+vec2(noise,-noise);
        world.xz+=clamp(wind*.12,vec2(-2),vec2(2))*bend;
    }
    return world;
}
vec3 environment(vec3 direction, float roughness) {
    vec3 sky=mix(vec3(.055,.07,.10),vec3(.4,.58,.8),clamp(direction.y*.5+.5,0,1));
    if(frame.shadowSettings.w > 0) {
        vec2 uv=vec2(atan(direction.z,direction.x)/6.2831853+.5,acos(clamp(direction.y,-1,1))/3.14159265);
        vec3 sampled=texture(environmentMap,uv).rgb;
        sky=mix(sampled,frame.ambient.rgb,roughness*.75);
    }
    if(frame.environment.x>0 && frame.environment.w>0)sky=mix(skyRadiance(direction),frame.ambient.rgb,roughness*.6);
    return sky;
}

