#version 330

// Light rays (Gate 07c): soft slanted shafts from the surface, drawn additively over
// the water. Drawn on one quad covering the world: fragTexCoord.y = depth (0 surface).

in vec2 fragTexCoord;
in vec4 fragColor;

uniform float time;
uniform float strength;   // sun above the horizon, 0..1 (look.cpp light_ray_intensity at depth 0)

out vec4 finalColor;

const float SLANT   = 0.35;   // how far rays lean per unit of depth
const float OPACITY = 0.30;   // peak brightness added at the surface

void main() {
    float depth = fragTexCoord.y;
    float x = fragTexCoord.x + depth * SLANT;

    // two slow, out-of-step wave patterns multiplied -> irregular shafts
    float a = 0.5 + 0.5 * sin(x * 37.0 + time * 0.35);
    float b = 0.5 + 0.5 * sin(x * 61.0 - time * 0.21 + 1.3);
    float bands = pow(a * b, 2.0);

    float shallow = 1.0 - depth;   // mirrors light_ray_intensity's depth term
    float intensity = bands * shallow * shallow * strength * OPACITY;
    finalColor = vec4(vec3(1.0, 0.96, 0.85) * intensity, intensity);
}
