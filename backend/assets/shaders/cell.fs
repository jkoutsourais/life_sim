#version 330

// Cell look (Gate 07b). Each cell is one quad; this draws the round cell inside it.
// fragTexCoord: 0..1 across the quad. fragColor.rgb: lens colour. fragColor.a: energy 0..1.

in vec2 fragTexCoord;
in vec4 fragColor;

uniform float time;          // seconds, for the energy pulse

out vec4 finalColor;

// --------- LOOK CONSTANTS (tweak by eye) --------- //
const float MEMBRANE_START = 0.80;    // fraction of radius where the membrane ring begins
const float MEMBRANE_END   = 0.90;
const float NUCLEUS        = 0.24;    // nucleus radius, fraction of cell radius
const float PULSE          = 0.08;    // +- brightness at full energy
const float PULSE_SPEED    = 3.14159; // ~2 s period
const float TINY_EDGE      = 0.33;    // fwidth above this = cell under ~3 px: flat disc

void main() {
    vec2 p = fragTexCoord * 2.0 - 1.0;
    float d = length(p);
    float edge = fwidth(d);                         // one screen pixel, in units of radius
    float alpha = 1.0 - smoothstep(1.0 - edge, 1.0, d);
    if (alpha <= 0.0) discard;

    vec3 base = fragColor.rgb;
    if (edge > TINY_EDGE) {                         // far zoomed out: just a dot
        finalColor = vec4(base, alpha);
        return;
    }

    float energy = fragColor.a;
    float phase = dot(base, vec3(6.2831, 3.1, 1.7));   // desync neighbours a little
    float pulse = 1.0 + PULSE * energy * sin(time * PULSE_SPEED + phase);

    vec3 body = base * mix(1.08, 0.78, d * d) * pulse;                          // soft radial body
    body = mix(body, base * 0.45, smoothstep(MEMBRANE_START, MEMBRANE_END, d));  // membrane ring
    float nucleus = 1.0 - smoothstep(NUCLEUS - edge, NUCLEUS, d);
    body = mix(body, base * 0.55 + vec3(0.12), nucleus * 0.85);                  // nucleus dot

    finalColor = vec4(body, alpha);
}
