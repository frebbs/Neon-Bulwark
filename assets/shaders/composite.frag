// composite.frag: final image = tone_map(scene + bloom * strength).
#version 450

layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2D scene;   // the HDR image of the game
layout(set = 2, binding = 1) uniform sampler2D bloom;   // bloom level 0 (half size, blurred)

layout(set = 3, binding = 0) uniform Params {
    float bloom_strength;
    float exposure;
    vec2  pad;
};

// Tone mapping squeezes 0..infinity into 0..1. This is Krzysztof Narkowicz's
// fit of the ACES film curve: a soft shoulder, so very bright colours fade
// towards white instead of being cut off flat. That's the "white-hot core"
// look of a real neon tube. f(1.0) is about 0.8, so plain 1.0 colours are
// slightly dimmed, leaving headroom for highlights.
vec3 aces(vec3 x)
{
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main()
{
    vec3 hdr = texture(scene, v_uv).rgb + texture(bloom, v_uv).rgb * bloom_strength;
    out_color = vec4(aces(hdr * exposure), 1.0);
}
