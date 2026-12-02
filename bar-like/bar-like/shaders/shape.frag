#version 450

// This shader paints a shape with the colour its vertices carry. The colours of the game are
// written the way a screen shows them (sRGB), and the picture stores linear light, so the colour
// is converted on its way out. 29-11-2026
layout(location = 0) in vec3 in_color;

layout(location = 0) out vec4 out_color;

// Answers the linear light of a colour written in sRGB. 29-11-2026
vec3 to_linear(vec3 srgb) {
    vec3 low = srgb / 12.92;
    vec3 high = pow((srgb + 0.055) / 1.055, vec3(2.4));
    return mix(low, high, step(vec3(0.04045), srgb));
}

void main() {
    out_color = vec4(to_linear(in_color), 1.0);
}
