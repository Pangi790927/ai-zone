#version 450

// This shader paints the ground with the direction it faces in the place of a colour: a
// vector of length 1 whose three numbers are brought from -1 to 1 into 0 to 1. The picture
// stores linear light and hands out the bytes a screen shows, so the numbers are converted
// on their way out and are read back as they are. 02-12-2026
layout(location = 1) in vec3 in_normal;

layout(location = 0) out vec4 out_color;

// Answers the linear light of a colour written in sRGB. 29-11-2026
vec3 to_linear(vec3 srgb) {
    vec3 low = srgb / 12.92;
    vec3 high = pow((srgb + 0.055) / 1.055, vec3(2.4));
    return mix(low, high, step(vec3(0.04045), srgb));
}

void main() {
    out_color = vec4(to_linear(normalize(in_normal) * 0.5 + 0.5), 1.0);
}
