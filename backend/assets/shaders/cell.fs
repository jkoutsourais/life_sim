#version 330

// Cell look (Gates 07b/07c). Each cell is one quad; this draws the round cell inside it,
// plus a tail behind it when the quad is widened (tails on) and the cell is thrusting.
// fragTexCoord: 0..1 across the quad. fragColor.rgb: lens colour.
// fragColor.a: high nibble = energy, low nibble = tail strength (see pack_energy_tail).

in vec2 fragTexCoord;
in vec4 fragColor;

uniform float time;          // seconds: energy pulse + tail wiggle
uniform float tail_extent;   // quad half-width in radii: 1 = no room for a tail, else look.h's tail_extent

out vec4 finalColor;

// --------- LOOK CONSTANTS (tweak by eye) --------- //
const float MEMBRANE_START = 0.80;    // fraction of radius where the membrane ring begins
const float MEMBRANE_END   = 0.90;
const float NUCLEUS        = 0.24;    // nucleus radius, fraction of cell radius
const float PULSE          = 0.08;    // +- brightness at full energy
const float PULSE_SPEED    = 3.14159; // ~2 s period
const float TINY_EDGE      = 0.33;    // fwidth above this = cell under ~3 px: flat disc
const float TAIL_START     = 0.85;    // tail begins just inside the membrane
const float TAIL_WIDTH     = 0.16;    // half-thickness at the root, in radii
const float TAIL_WIGGLE    = 0.22;    // sideways swing at the tip, in radii

void main() {
    // quad space: x along the thrust (body centred at 0, tail toward -x), y across, in radii
    vec2 p = vec2((fragTexCoord.x * 2.0 - 1.0) * tail_extent, fragTexCoord.y * 2.0 - 1.0);
    float d = length(p);
    float edge = fwidth(d);                         // one screen pixel, in units of radius

    float alpha_byte = floor(fragColor.a * 255.0 + 0.5);
    float energy = floor(alpha_byte / 16.0) / 15.0;
    float tail = mod(alpha_byte, 16.0) / 15.0;

    vec3 base = fragColor.rgb;
    float body_alpha = 1.0 - smoothstep(1.0 - edge, 1.0, d);

    // --------- TAIL --------- //
    float tail_alpha = 0.0;
    if (tail > 0.0 && tail_extent > 1.0 && p.x < -TAIL_START) {
        float s = (-p.x - TAIL_START) / (tail_extent - TAIL_START);           // 0 root .. 1 tip
        float reach = tail;                                                    // weak thrust = short tail
        float phase = dot(base, vec3(6.2831, 3.1, 1.7));
        float centre = TAIL_WIGGLE * s * sin(-p.x * 5.0 - time * 10.0 * (0.5 + tail) + phase);
        float half_w = TAIL_WIDTH * (1.0 - s);
        float across = 1.0 - smoothstep(half_w - edge, half_w, abs(p.y - centre));
        tail_alpha = across * (1.0 - smoothstep(reach - 0.1, reach, s)) * (0.4 + 0.6 * tail);
    }

    float alpha = max(body_alpha, tail_alpha);
    if (alpha <= 0.0) discard;

    if (edge > TINY_EDGE) {                         // far zoomed out: just a dot
        finalColor = vec4(base, body_alpha);
        return;
    }

    float phase = dot(base, vec3(6.2831, 3.1, 1.7));   // desync neighbours a little
    float pulse = 1.0 + PULSE * energy * sin(time * PULSE_SPEED + phase);

    vec3 body = base * mix(1.08, 0.78, d * d) * pulse;                          // soft radial body
    body = mix(body, base * 0.45, smoothstep(MEMBRANE_START, MEMBRANE_END, d));  // membrane ring
    float nucleus = 1.0 - smoothstep(NUCLEUS - edge, NUCLEUS, d);
    body = mix(body, base * 0.55 + vec3(0.12), nucleus * 0.85);                  // nucleus dot

    vec3 colour = body_alpha > tail_alpha ? body : base * 0.6;                  // tail a shade darker
    finalColor = vec4(colour, alpha);
}
