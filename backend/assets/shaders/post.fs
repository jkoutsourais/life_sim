#version 330

// Post-processing (Gate 07c): the whole scene arrives as one texture; a light vignette
// darkens the edges. (Bloom was tried and removed.)

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform float vignette;     // edge darkening, 0 = off

out vec4 finalColor;

void main() {
    vec3 colour = texture(texture0, fragTexCoord).rgb;
    vec2 q = fragTexCoord - 0.5;
    colour *= 1.0 - vignette * dot(q, q) * 2.0;
    finalColor = vec4(colour, 1.0);
}
