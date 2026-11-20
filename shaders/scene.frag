#version 450

layout(location = 0) in vec3 surfaceNormal;
layout(location = 1) in vec2 surfaceUV;
layout(location = 2) in vec3 vertexColor;
layout(location = 0) out vec4 pixel;
layout(set = 0, binding = 0) uniform sampler2D albedo;

layout(push_constant) uniform Draw {
    mat4 clipFromLocal;
    vec4 color;
    vec4 surface;
    vec4 inverseScale;
    vec4 fogColor;
} draw;

void main() {
    vec3 sun = normalize(vec3(-0.46, 0.85, 0.55));
    float lit = 0.30 + 0.70 * max(dot(normalize(surfaceNormal), sun), 0.0);
    float light = clamp(1.0 - draw.inverseScale.w * (1.0 - lit), 0.0, 1.0);
    vec2 tile = floor(surfaceUV * vec2(12, 4));
    float checker = 1.0 - draw.surface.z * mod(tile.x + tile.y, 2.0);
    uint flags = uint(draw.color.a);
    vec2 sampleUV = (flags >> 1u) != 0u ? fract(surfaceUV) : surfaceUV;
    vec3 color = draw.color.rgb * vertexColor * texture(albedo, sampleUV).rgb * mix(light, 1.0, draw.surface.w) * checker;
    float fog = 0.7 * smoothstep(12.0, 36.0, 1.0 / gl_FragCoord.w);
    color = mix(color, draw.fogColor.rgb, fog);
    if ((flags & 1u) != 0u) {
        color = mix(1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055, 12.92 * color,
                    lessThan(color, vec3(0.0031308)));
    }
    pixel = vec4(color, 1.0);
}
