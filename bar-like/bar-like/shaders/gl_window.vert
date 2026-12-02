#version 450

// This shader places the one triangle of a draw that covers a whole viewport with a picture.
// The triangle has no vertices of its own: its three corners are made from their numbers. The
// renderer of OpenGL's drawing uses it twice, to show the picture of OpenGL's window on the
// screen and to put the scene of bar-like into a picture of OpenGL. A picture of OpenGL keeps
// OpenGL's lowest row first, and the screen and the scene keep their top row first, so either
// way the coordinate into the picture that is read runs against the rows of the one that is
// drawn into. 01-12-2026
layout(location = 0) out vec2 out_uv;

void main() {
    vec2 corner = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
    out_uv = vec2(corner.x, 1.0 - corner.y);
}
