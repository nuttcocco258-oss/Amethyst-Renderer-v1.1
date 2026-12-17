#pragma once

inline constexpr char const* VERTEX = R"(
attribute vec4 a_position;
attribute vec2 a_texCoord;
varying vec2 uv;
void main() {
    gl_Position = a_position;
    uv = a_texCoord;
}
)";

inline constexpr char const* FRAGMENT = R"(
#ifdef GL_ES
precision mediump float;
#endif

varying vec2 uv;
uniform sampler2D screen;
uniform vec2 texel, sun;
uniform float samples, compare, time;
uniform float bloom, bloomRadius, threshold, rays, relief;
uniform float exposure, contrast, saturation, temperature, tonemap, amethyst;
uniform float sharpen, chroma, vignette, grain;

float luma(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
vec3 tex(vec2 p) { return texture2D(screen, clamp(p, 0.0, 1.0)).rgb; }
vec3 bright(vec2 p) {
    vec3 c = tex(p);
    return c * smoothstep(threshold, threshold + 0.25, max(c.r, max(c.g, c.b)));
}

void main() {
    vec3 original = tex(uv);
    if (compare > 0.5 && uv.x < 0.5) {
        gl_FragColor = vec4(uv.x > 0.498 ? vec3(1.0) : original, 1.0);
        return;
    }

    // Aberración cromática
    vec2 off = (uv - 0.5) * chroma * 0.008;
    vec3 col = vec3(tex(uv + off).r, original.g, tex(uv - off).b);

    // Nitidez y relieve
    vec3 l = tex(uv - vec2(texel.x, 0.0)), r = tex(uv + vec2(texel.x, 0.0));
    vec3 d = tex(uv - vec2(0.0, texel.y)), u = tex(uv + vec2(0.0, texel.y));
    col += (original * 4.0 - l - r - u - d) * sharpen * 0.35;
    float slope = luma(tex(uv + texel * vec2(-3.0, 3.0))) - luma(tex(uv + texel * vec2(3.0, -3.0)));
    col *= 1.0 + slope * relief * 0.35;

    // Bloom en espiral y rayos de luz
    vec3 glow = vec3(0.0), shaft = vec3(0.0);
    float total = 0.0;
    vec2 toSun = (sun - uv) / samples;
    for (int i = 0; i < 48; i++) {
        float n = float(i);
        if (n >= samples) break;
        float t = (n + 0.5) / samples;
        float a = n * 2.39996;
        vec2 dir = vec2(cos(a), sin(a)) * sqrt(t);
        float w = 1.0 - t * 0.7;
        glow += bright(uv + dir * texel * 45.0 * bloomRadius) * w;
        total += w;
        shaft += bright(uv + toSun * n * 0.8) * (1.0 - t);
    }
    col += glow / total * bloom;
    col += shaft / samples * rays;

    // Color
    col *= exposure;
    col *= vec3(1.0 + temperature * 0.12, 1.0, 1.0 - temperature * 0.12);
    vec3 aces = clamp((col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14), 0.0, 1.0);
    col = mix(col, aces, tonemap);
    col = (col - 0.5) * contrast + 0.5;
    col = mix(vec3(luma(col)), col, saturation);
    vec3 gem = mix(vec3(0.85, 0.75, 1.15), vec3(1.12, 0.95, 1.12), clamp(luma(col), 0.0, 1.0));
    col *= mix(vec3(1.0), gem, amethyst);

    // Viñeta y grano
    col *= 1.0 - smoothstep(0.35, 0.8, distance(uv, vec2(0.5))) * vignette;
    float noise = fract(sin(dot(uv + fract(time), vec2(12.9898, 78.233))) * 43758.5453);
    col += (noise - 0.5) * grain * 0.12;

    gl_FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)";
