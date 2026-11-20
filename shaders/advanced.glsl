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
} frame;
layout(set=1,binding=1,std430) readonly buffer Draws { DrawData draws[]; };
layout(set=1,binding=2) uniform sampler2D shadowAtlas;
layout(set=1,binding=3) uniform sampler2D environmentMap;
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
vec3 environment(vec3 direction, float roughness) {
    vec3 sky=mix(vec3(.055,.07,.10),vec3(.4,.58,.8),clamp(direction.y*.5+.5,0,1));
    if(frame.shadowSettings.w > 0) {
        vec2 uv=vec2(atan(direction.z,direction.x)/6.2831853+.5,acos(clamp(direction.y,-1,1))/3.14159265);
        vec3 sampled=texture(environmentMap,uv).rgb;
        sky=mix(sampled,frame.ambient.rgb,roughness*.75);
    }
    return sky;
}

