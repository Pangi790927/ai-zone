/**
 * @file gl_stipple.cpp
 * This file cuts the lines of a primitive of the old style into the dashes of OpenGL's line
 * stipple. OpenGL counts the pixels along a stippled line and draws only those whose turn
 * falls on a set bit of a pattern of 16 bits, each bit standing for a number of pixels. The
 * layer knows the matrices and the viewport when a primitive is given, so it measures every
 * line in pixels there and hands the renderer the dashes as plain lines. 01-12-2026
 */

#include <algorithm>
#include <cmath>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_fixed.h"

namespace {

using vertices_t = std::vector<gl_frame_vertex_t>;

/* The pattern as it stands: the bits, how many pixels each bit stands for, and how many
pixels of the line under way were counted already. 01-12-2026 */
struct stipple_t {
    uint16_t pattern = 0xFFFF;
    int repeat = 1;
    int counted = 0;

    bool on(int pixel) const {
        return (pattern >> (((counted + pixel) / repeat) % 16)) & 1;
    }
};

/* Answers the point of a line between two vertices that lies a part `t` of the way from the
first to the second. Under flat shading a line has the colour of its second vertex all
along. 01-12-2026 */
gl_frame_vertex_t between(const gl_frame_vertex_t &a, const gl_frame_vertex_t &b, float t,
        bool flat) {
    gl_frame_vertex_t at;
    for (int i = 0; i < 4; i++) {
        at.pos[i] = a.pos[i] + (b.pos[i] - a.pos[i]) * t;
        at.color[i] = flat ? b.color[i] : a.color[i] + (b.color[i] - a.color[i]) * t;
    }
    for (int i = 0; i < 2; i++)
        at.uv[i] = a.uv[i] + (b.uv[i] - a.uv[i]) * t;
    for (int i = 0; i < 3; i++)
        at.normal[i] = flat ? b.normal[i] : a.normal[i] + (b.normal[i] - a.normal[i]) * t;
    return at;
}

/* Takes a vertex to the clip space, through the matrices on top of the stacks. 01-12-2026 */
void to_clip(const gl_matrix_t &matrix, const float pos[4], float clip[4]) {
    for (int row = 0; row < 4; row++) {
        clip[row] = matrix[row] * pos[0] + matrix[4 + row] * pos[1] + matrix[8 + row] * pos[2]
                + matrix[12 + row] * pos[3];
    }
}

/* Cuts one line into its dashes and adds them, two vertices each. The line is as many
pixels long as its longer side in the window, which is how OpenGL counts them. A place a
part `s` of the way along the line in the window lies another part of the way along it in
the world when the view has depth; the dashes end where the pixels do. A line that reaches
behind the eye cannot be measured and is added whole. 01-12-2026 */
void cut_line(const gl_frame_vertex_t &a, const gl_frame_vertex_t &b, const gl_matrix_t &matrix,
        const float viewport[4], bool flat, stipple_t *stipple, vertices_t *out) {
    float from[4], to[4];
    to_clip(matrix, a.pos, from);
    to_clip(matrix, b.pos, to);
    if (from[3] <= 0 || to[3] <= 0) {
        out->insert(out->end(), {a, b});
        return;
    }
    const float wide = std::fabs(to[0] / to[3] - from[0] / from[3]) * viewport[2] / 2;
    const float tall = std::fabs(to[1] / to[3] - from[1] / from[3]) * viewport[3] / 2;
    const int pixels = (int)std::lround(std::max(wide, tall));
    auto part_at = [&](int pixel) {
        const float s = (float)pixel / pixels;
        return s * from[3] / ((1 - s) * to[3] + s * from[3]);
    };
    for (int pixel = 0; pixel < pixels;) {
        if (!stipple->on(pixel)) {
            pixel++;
            continue;
        }
        int end = pixel + 1;
        while (end < pixels && stipple->on(end))
            end++;
        out->push_back(between(a, b, part_at(pixel), flat));
        out->push_back(between(a, b, part_at(end), flat));
        pixel = end;
    }
    stipple->counted += pixels;
}

} // namespace

std::vector<gl_frame_vertex_t> gl_stipple_dashes(GLenum mode, const vertices_t &vertices) {
    stipple_t stipple;
    stipple.pattern = (uint16_t)gl_get(GL_LINE_STIPPLE_PATTERN);
    stipple.repeat = std::clamp((int)gl_get(GL_LINE_STIPPLE_REPEAT), 1, 256);
    const gl_matrix_t matrix = gl_matrix_multiply(gl_matrix_top(GL_PROJECTION),
            gl_matrix_top(GL_MODELVIEW));
    float viewport[4] = {};
    gl_read(GL_VIEWPORT, viewport, 4);
    const bool flat = (GLenum)gl_get(GL_SHADE_MODEL) == GL_FLAT;

    vertices_t dashes;
    const size_t count = vertices.size();
    /* Every line of GL_LINES starts the pattern anew; a strip and a loop carry it on from
    one line to the next, and a loop ends with the line back to its first vertex.
    01-12-2026 */
    const size_t step = mode == GL_LINES ? 2 : 1;
    for (size_t first = 0; first + 1 < count; first += step) {
        if (mode == GL_LINES)
            stipple.counted = 0;
        cut_line(vertices[first], vertices[first + 1], matrix, viewport, flat, &stipple,
                &dashes);
    }
    if (mode == GL_LINE_LOOP && count > 2)
        cut_line(vertices[count - 1], vertices[0], matrix, viewport, flat, &stipple, &dashes);
    return dashes;
}
