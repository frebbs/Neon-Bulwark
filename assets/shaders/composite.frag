// composite.frag: final image = tone_map(scene + bloom * strength),
// optionally with a CRT look on top.
#version 450

layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2D scene;   // the HDR image of the game
layout(set = 2, binding = 1) uniform sampler2D bloom;   // bloom level 0 (half size, blurred)

layout(set = 3, binding = 0) uniform Params {
    float bloom_strength;
    float exposure;
    float crt;         // 0 = off, 1 = on
    float scanlines;   // scanline count over the image height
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

vec3 hdr_at(vec2 uv)
{
    return texture(scene, uv).rgb + texture(bloom, uv).rgb * bloom_strength;
}

void main()
{
    vec3 hdr;
    if (crt > 0.5) {
        // Chromatic aberration: an old tube's three colour beams don't line
        // up perfectly, more so towards the edges. Sample red slightly
        // outwards and blue slightly inwards from the centre.
        vec2 from_centre = v_uv - 0.5;
        vec2 shift = from_centre * 0.004;
        hdr.r = hdr_at(v_uv + shift).r;
        hdr.g = hdr_at(v_uv).g;
        hdr.b = hdr_at(v_uv - shift).b;
    } else {
        hdr = hdr_at(v_uv);
    }

    vec3 color = aces(hdr * exposure);

    if (crt > 0.5) {
        // Scanlines: darken between the lines with a smooth cosine wave.
        float line = 0.5 + 0.5 * cos(v_uv.y * scanlines * 6.2831853);
        color *= mix(0.72, 1.0, line);
        // Vignette: corners slightly darker, like a curved glass tube.
        float dist = length(v_uv - 0.5);
        color *= mix(1.0, 0.7, smoothstep(0.35, 0.75, dist));
    }
    out_color = vec4(color, 1.0);
}
