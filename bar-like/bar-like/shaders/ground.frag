#version 450

// This shader paints the ground: the colour the map gave it, and over that the lines of a
// grid, which are counted from the place of the pixel on the ground and so run on across
// the pieces the ground is drawn in. A dim line runs along every cell of the grid, a
// brighter one along every few cells, and two coloured ones along the two centre lines. A
// line is a pixel wide at any distance; where the lines of a kind would lie closer
// than a few pixels they fade away, so that far ground keeps its own colour. The colours
// are written the way a screen shows them (sRGB), and the picture stores linear light, so
// the colour is converted on its way out. 02-12-2026
layout(push_constant) uniform push_t {
    mat4 to_screen;
    vec4 grid;
} push;

layout(location = 0) in vec3 in_colour;
layout(location = 2) in vec2 in_cells;

layout(location = 0) out vec4 out_color;

// The colours of the dim lines, of the brighter lines, of the centre line that runs along
// x and of the one that runs along z. 02-12-2026
const vec3 DIM = vec3(0.26, 0.28, 0.32);
const vec3 BRIGHT = vec3(0.48, 0.50, 0.56);
const vec3 ALONG_X = vec3(0.80, 0.25, 0.25);
const vec3 ALONG_Z = vec3(0.25, 0.45, 0.90);

// Lines that lie this many pixels apart or closer are not painted, and lines twice as far
// apart or farther are painted in full. 02-12-2026
const float FADED_APART = 3.0;

// Answers the linear light of a colour written in sRGB. 29-11-2026
vec3 to_linear(vec3 srgb) {
    vec3 low = srgb / 12.92;
    vec3 high = pow((srgb + 0.055) / 1.055, vec3(2.4));
    return mix(low, high, step(vec3(0.04045), srgb));
}

// Answers whether a line that lies `away` from the pixel is painted on it, as 1 or 0, for
// the lines across each of the two axes; `per_pixel` is how far a pixel reaches, in the
// same unit. A line is painted on the pixels within half a pixel of it, which makes it one
// pixel wide and leaves it nowhere broken. 02-12-2026
vec2 covered(vec2 away, vec2 per_pixel) {
    return step(away, 0.5 * per_pixel);
}

// Answers how strongly the lines that lie at every whole number of `at` are painted at the
// pixel, across each of the two axes. 02-12-2026
vec2 lines(vec2 at, vec2 per_pixel) {
    vec2 away = abs(fract(at + 0.5) - 0.5);
    vec2 apart = 1.0 / per_pixel;
    return covered(away, per_pixel) * smoothstep(FADED_APART, 2.0 * FADED_APART, apart);
}

void main() {
    vec2 per_pixel = max(fwidth(in_cells), vec2(1e-6));
    vec2 dim = lines(in_cells, per_pixel);
    vec2 bright = lines(in_cells / push.grid.w, per_pixel / push.grid.w);
    vec2 centre = covered(abs(in_cells), per_pixel);
    vec3 colour = mix(in_colour, DIM, max(dim.x, dim.y));
    colour = mix(colour, BRIGHT, max(bright.x, bright.y));
    colour = mix(colour, ALONG_Z, centre.x);
    colour = mix(colour, ALONG_X, centre.y);
    out_color = vec4(to_linear(colour), 1.0);
}
