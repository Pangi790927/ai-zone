#version 450

// This shader places one vertex of a piece of the ground on the screen. It passes on the
// colour of the ground there, the direction the ground faces, and where the vertex lies on
// the grid that is painted on the ground. 02-12-2026

// `to_screen` takes a vertex of the piece to the screen. `grid` holds the x and the z of
// the corner of the piece counted from the two centre lines of the grid, the width of a
// cell of the grid, and how many cells lie between two brighter lines. 02-12-2026
layout(push_constant) uniform push_t {
    mat4 to_screen;
    vec4 grid;
} push;

// The place of a vertex has its x and its z counted from the corner of its piece. The
// direction arrives as numbers from -1 to 1, the colour as numbers from 0 to 1. 02-12-2026
layout(location = 0) in vec3 in_place;
layout(location = 1) in vec4 in_normal;
layout(location = 2) in vec4 in_colour;

// `out_cells` is the place counted in cells of the grid from its two centre lines.
// 02-12-2026
layout(location = 0) out vec3 out_colour;
layout(location = 1) out vec3 out_normal;
layout(location = 2) out vec2 out_cells;

void main() {
    gl_Position = push.to_screen * vec4(in_place, 1.0);
    out_colour = in_colour.rgb;
    out_normal = in_normal.xyz;
    out_cells = (push.grid.xy + in_place.xz) / push.grid.z;
}
