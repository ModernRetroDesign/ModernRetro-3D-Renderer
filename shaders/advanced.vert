#version 450
#extension GL_GOOGLE_include_directive : require
#include "advanced.glsl"
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec3 color;
layout(location=4) in uvec4 joints;
layout(location=5) in vec4 weights;
layout(location=0) out vec3 world;
layout(location=1) out vec3 surfaceNormal;
layout(location=2) out vec2 texcoord;
layout(location=3) out vec3 vertexColor;
layout(location=4) flat out uint drawIndex;
void main() {
    vertexColor=color;
    drawIndex=uint(push.config.x)+uint(gl_InstanceIndex);
    DrawData d=draws[drawIndex];
    mat4 skin=skinMatrix(d,joints,weights);
    mat4 model=d.model*skin;
    vec4 point=model*vec4(position,1);
    point.xyz=deformEnvironment(d,point.xyz,uv);
    world=point.xyz;
    mat3 basis=mat3(skin);
    vec3 skinNormal=abs(determinant(basis))>1e-8?transpose(inverse(basis))*normal:normal;
    surfaceNormal=normalize(transpose(inverse(mat3(d.model)))*skinNormal);
    if(frame.environment.x>0 && d.environment.x==1) {
        float phase=frame.environment.y*d.environment.w+d.animation.x;
        surfaceNormal=normalize(vec3(-d.environment.y*d.environment.z*cos(world.x*d.environment.z+phase),1,
            -.685*d.environment.y*d.environment.z*cos(world.z*d.environment.z*1.37+phase*.83)));
    }
    texcoord=mix(d.uv.xy,d.uv.zw,uv)*d.uvTransform.xy+d.uvTransform.zw;
    gl_Position=push.clip*point;
}
