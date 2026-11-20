#version 450

layout(set = 0, binding = 0) uniform sampler2D atlas;
layout(location = 0) in vec2 spriteUV;
layout(location = 0) out vec4 pixel;

layout(push_constant) uniform Draw {
    mat4 clip;
    vec4 uv;
    vec4 tint;
    vec4 options;
} draw;

void main() {
    vec2 halfTexel = 0.5 / vec2(textureSize(atlas, 0));
    vec2 lo = min(draw.uv.xy, draw.uv.zw) + halfTexel;
    vec2 hi = max(draw.uv.xy, draw.uv.zw) - halfTexel;
    pixel = texture(atlas, clamp(spriteUV, lo, max(lo, hi))) * draw.tint;
    if (pixel.a <= 0 || pixel.a < draw.options.x) { discard; }
    if (draw.options.y != 0) {
        pixel.rgb = mix(1.055 * pow(pixel.rgb, vec3(1.0 / 2.4)) - 0.055, 12.92 * pixel.rgb,
                        lessThan(pixel.rgb, vec3(0.0031308)));
    }
}
