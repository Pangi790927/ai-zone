#version 450

// This shader places one vertex of a shape on the screen and tints its colour. The matrix and
// the tint come as push constants, so one shape is drawn many times without a buffer of its
// own. 29-11-2026
layout(push_constant) uniform push_t {
    mat4 mvp;
    vec4 tint;
} push;

layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_color;

layout(location = 0) out vec3 out_color;

void main() {
    gl_Position = push.mvp * vec4(in_pos, 1.0);
    out_color = in_color * push.tint.rgb;
}
