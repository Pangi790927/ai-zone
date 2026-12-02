#version 450

// This shader places one vertex of a shape on the screen and passes its colour on. The matrix
// comes as a push constant. 02-12-2026
layout(push_constant) uniform push_t {
    mat4 mvp;
} push;

layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_color;

layout(location = 0) out vec3 out_color;

void main() {
    gl_Position = push.mvp * vec4(in_pos, 1.0);
    out_color = in_color;
}
