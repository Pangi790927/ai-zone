#version 450

// This shader shows one pixel of the picture of OpenGL's window on the screen. The picture
// holds the colours OpenGL wrote, as a screen shows them (sRGB), and the swapchain keeps
// linear light, so the colour is converted on its way out; the bytes that reach the screen
// are the ones the picture holds. 01-12-2026
layout(set = 0, binding = 0) uniform sampler2D window;

layout(location = 0) in vec2 in_uv;

layout(location = 0) out vec4 out_color;

// Answers the linear light of a colour written in sRGB. 01-12-2026
vec3 to_linear(vec3 srgb) {
    vec3 low = srgb / 12.92;
    vec3 high = pow((srgb + 0.055) / 1.055, vec3(2.4));
    return mix(low, high, step(vec3(0.04045), srgb));
}

void main() {
    out_color = vec4(to_linear(textureLod(window, in_uv, 0.0).rgb), 1.0);
}
