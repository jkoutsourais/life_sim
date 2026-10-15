#version 330

// Post-processing (Gate 07c): the whole scene arrives as one texture. Bright areas glow
// (single-pass bloom: blur of a bright-pass), then a light vignette darkens the edges.

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec2 resolution;    // screen size in pixels
uniform float bloom;        // glow strength, 0 = off
uniform float vignette;     // edge darkening, 0 = off

out vec4 finalColor;

const float BRIGHT_FROM = 0.55;   // luminance where glow starts
const float BRIGHT_FULL = 0.90;
const float SPREAD      = 3.0;    // pixels between blur taps

vec3 bright_part(vec3 c) {
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    return c * smoothstep(BRIGHT_FROM, BRIGHT_FULL, l);
}

void main() {
    vec3 colour = texture(texture0, fragTexCoord).rgb;

    if (bloom > 0.0) {
        vec3 glow = vec3(0.0);
        float total = 0.0;
        for (int i = -3; i <= 3; ++i) {
            for (int j = -3; j <= 3; ++j) {
                float w = exp(-float(i * i + j * j) / 6.0);
                vec2 offset = vec2(float(i), float(j)) * SPREAD / resolution;
                glow += bright_part(texture(texture0, fragTexCoord + offset).rgb) * w;
                total += w;
            }
        }
        colour += glow / total * bloom;
    }

    vec2 q = fragTexCoord - 0.5;
    colour *= 1.0 - vignette * dot(q, q) * 2.0;

    finalColor = vec4(colour, 1.0);
}
