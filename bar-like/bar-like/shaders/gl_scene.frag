#version 450

// This shader puts one pixel of the scene of bar-like into a picture of OpenGL. The colour is
// read as the bytes the picture of the scene holds, which are the values a screen shows and
// so the values OpenGL would have written, and it is written opaque. The depth is written as
// the scene has it, so that what OpenGL draws afterwards is tested against the scene. When
// the push constants name a fog, the colour of a pixel the scene drew something at is first
// mixed with the colour of the fog, by the distance of that thing from the eye: all its own
// up to the distance at which the fog begins, all fog from the distance at which it ends.
// 02-12-2026
layout(set = 0, binding = 0) uniform sampler2D scene_colour;
layout(set = 0, binding = 1) uniform sampler2D scene_depth;

// `to_eye` takes a pixel back to its place before the eye, from its place across the picture,
// its place from the lowest row OpenGL counts to the highest, both from -1 to 1, and its
// depth. `fog_colour.a` is 1 when there is a fog. `fog_range` holds the distance at which
// the fog begins and the one at which it ends. 02-12-2026
layout(push_constant) uniform push_t {
    mat4 to_eye;
    vec4 fog_colour;
    vec4 fog_range;
} push;

layout(location = 0) in vec2 in_uv;

layout(location = 0) out vec4 out_color;

void main() {
    vec3 colour = textureLod(scene_colour, in_uv, 0.0).rgb;
    float depth = textureLod(scene_depth, in_uv, 0.0).r;
    if (push.fog_colour.a > 0.5 && depth < 1.0) {
        vec4 place = push.to_eye * vec4(in_uv.x * 2.0 - 1.0, 1.0 - in_uv.y * 2.0, depth, 1.0);
        float seen = (push.fog_range.y - length(place.xyz / place.w))
                / (push.fog_range.y - push.fog_range.x);
        colour = mix(push.fog_colour.rgb, colour, clamp(seen, 0.0, 1.0));
    }
    out_color = vec4(colour, 1.0);
    gl_FragDepth = depth;
}
