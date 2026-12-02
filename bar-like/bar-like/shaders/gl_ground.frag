#version 450

// This shader puts one pixel of the ground of bar-like into the pictures of a target of
// OpenGL that has several pictures of colour. The ground was drawn alone into two pictures:
// one holds its colour, as the bytes a screen shows, and one holds the direction it faces,
// a vector of length 1 whose numbers were brought from -1 to 1 into 0 to 1. Each picture of
// the target gets what the push constants name for it: the colour, the direction, or four
// numbers of its own; the first two are written opaque. The depth is written as the ground
// has it. A pixel that shows no ground is at the farthest depth and is left alone.
// 02-12-2026
layout(set = 0, binding = 0) uniform sampler2D ground_colour;
layout(set = 0, binding = 1) uniform sampler2D ground_normal;
layout(set = 0, binding = 2) uniform sampler2D ground_depth;

// What each picture takes is kept in four bits of `parts`, the first picture in the lowest
// four: 0 for the colour, 1 for the direction and 2 for the four numbers of `values`.
// 02-12-2026
layout(push_constant) uniform push_t {
    vec4 values[6];
    uint parts;
} push;

layout(location = 0) in vec2 in_uv;

layout(location = 0) out vec4 out_pictures[6];

void main() {
    float depth = textureLod(ground_depth, in_uv, 0.0).r;
    if (depth >= 1.0)
        discard;
    vec4 colour = vec4(textureLod(ground_colour, in_uv, 0.0).rgb, 1.0);
    vec4 normal = vec4(textureLod(ground_normal, in_uv, 0.0).rgb, 1.0);
    for (int at = 0; at < 6; at++) {
        uint part = (push.parts >> (4 * at)) & 15u;
        out_pictures[at] = part == 0u ? colour : part == 1u ? normal : push.values[at];
    }
    gl_FragDepth = depth;
}
