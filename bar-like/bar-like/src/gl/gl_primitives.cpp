/**
 * @file gl_primitives.cpp
 * This file turns the primitives of OpenGL into the three kinds the renderer draws: lists of
 * triangles, of lines and of points. A filled primitive is first cut into faces of three or
 * four corners; each face then becomes triangles, or with the polygon mode GL_LINE the lines
 * around it, so that a quad shows its four sides and no diagonal. 01-12-2026
 */

#include <algorithm>

#include "gl_layer/gl_fixed.h"

namespace {

using vertices_t = std::vector<gl_frame_vertex_t>;

/* One face of a filled primitive: the places of its corners among the given vertices, in
drawing order, and the place of the vertex whose colour a flat face takes. 01-12-2026 */
struct face_t {
    int corners[4];
    int count;
    int flat;
};

/* Appends one vertex, with the colour and the normal of another one when the shading is
flat. 01-12-2026 */
void emit(const vertices_t &in, int place, int flat_place, bool flat, vertices_t *out) {
    gl_frame_vertex_t vertex = in[place];
    if (flat) {
        std::copy(in[flat_place].color, in[flat_place].color + 4, vertex.color);
        std::copy(in[flat_place].normal, in[flat_place].normal + 3, vertex.normal);
    }
    out->push_back(vertex);
}

/* A strip turns the other way round at every second triangle; the first two corners are
swapped there so that every triangle faces the same side. 01-12-2026 */
face_t strip_face(int i) {
    if (i % 2 == 0)
        return {{i, i + 1, i + 2, 0}, 3, i + 2};
    return {{i + 1, i, i + 2, 0}, 3, i + 2};
}

/* Answers the faces of a filled primitive of `count` vertices. A polygon is cut into a fan
around its first vertex, whose colour a flat polygon takes. 01-12-2026 */
std::vector<face_t> faces_of(GLenum mode, int count) {
    std::vector<face_t> faces;
    switch (mode) {
        case GL_TRIANGLES:
            for (int i = 0; i + 2 < count; i += 3)
                faces.push_back({{i, i + 1, i + 2, 0}, 3, i + 2});
            break;
        case GL_TRIANGLE_STRIP:
            for (int i = 0; i + 2 < count; i++)
                faces.push_back(strip_face(i));
            break;
        case GL_TRIANGLE_FAN:
            for (int i = 1; i + 1 < count; i++)
                faces.push_back({{0, i, i + 1, 0}, 3, i + 1});
            break;
        case GL_POLYGON:
            for (int i = 1; i + 1 < count; i++)
                faces.push_back({{0, i, i + 1, 0}, 3, 0});
            break;
        case GL_QUADS:
            for (int i = 0; i + 3 < count; i += 4)
                faces.push_back({{i, i + 1, i + 2, i + 3}, 4, i + 3});
            break;
        case GL_QUAD_STRIP:
            for (int i = 0; i + 3 < count; i += 2)
                faces.push_back({{i, i + 1, i + 3, i + 2}, 4, i + 3});
            break;
    }
    return faces;
}

/* Appends the triangles of a face: a fan around its first corner. 01-12-2026 */
void fill_face(const vertices_t &in, const face_t &face, bool flat, vertices_t *out) {
    for (int i = 1; i + 1 < face.count; i++) {
        emit(in, face.corners[0], face.flat, flat, out);
        emit(in, face.corners[i], face.flat, flat, out);
        emit(in, face.corners[i + 1], face.flat, flat, out);
    }
}

/* Appends the lines around a face. 01-12-2026 */
void outline_face(const vertices_t &in, const face_t &face, bool flat, vertices_t *out) {
    for (int i = 0; i < face.count; i++) {
        emit(in, face.corners[i], face.flat, flat, out);
        emit(in, face.corners[(i + 1) % face.count], face.flat, flat, out);
    }
}

/* Appends the lines around a polygon, which has no diagonals to show. 01-12-2026 */
void outline_polygon(const vertices_t &in, bool flat, vertices_t *out) {
    const int count = (int)in.size();
    for (int i = 0; i < count; i++) {
        emit(in, i, 0, flat, out);
        emit(in, (i + 1) % count, 0, flat, out);
    }
}

/* Appends the lines of a line primitive; a flat line takes the colour of its second end.
A loop closes with a line from its last vertex to its first. 01-12-2026 */
void assemble_lines(GLenum mode, const vertices_t &in, bool flat, vertices_t *out) {
    const int count = (int)in.size();
    const int step = mode == GL_LINES ? 2 : 1;
    for (int i = 0; i + 1 < count; i += step) {
        emit(in, i, i + 1, flat, out);
        emit(in, i + 1, i + 1, flat, out);
    }
    if (mode == GL_LINE_LOOP && count > 2) {
        emit(in, count - 1, 0, flat, out);
        emit(in, 0, 0, flat, out);
    }
}

bool is_filled_mode(GLenum mode) {
    return mode == GL_TRIANGLES || mode == GL_TRIANGLE_STRIP || mode == GL_TRIANGLE_FAN
            || mode == GL_QUADS || mode == GL_QUAD_STRIP || mode == GL_POLYGON;
}

void assemble_filled(GLenum mode, bool outline, const vertices_t &in, bool flat,
        vertices_t *out) {
    if (outline && mode == GL_POLYGON) {
        outline_polygon(in, flat, out);
        return;
    }
    for (const face_t &face : faces_of(mode, (int)in.size())) {
        if (outline)
            outline_face(in, face, flat, out);
        else
            fill_face(in, face, flat, out);
    }
}

} // namespace

bool gl_is_line_mode(GLenum mode) {
    return mode == GL_LINES || mode == GL_LINE_STRIP || mode == GL_LINE_LOOP;
}

bool gl_assemble(GLenum mode, GLenum polygon_mode, bool flat, const vertices_t &in,
        vertices_t *out, uint8_t *topology) {
    if (mode == GL_POINTS) {
        out->insert(out->end(), in.begin(), in.end());
        *topology = GL_FRAME_POINTS;
        return true;
    }
    if (gl_is_line_mode(mode)) {
        assemble_lines(mode, in, flat, out);
        *topology = GL_FRAME_LINES;
        return true;
    }
    if (!is_filled_mode(mode) || (polygon_mode != GL_FILL && polygon_mode != GL_LINE))
        return false;
    /* A list of filled triangles that are not shaded flat is the list the renderer draws:
    its whole triangles are taken as they come. 02-12-2026 */
    if (mode == GL_TRIANGLES && polygon_mode == GL_FILL && !flat) {
        out->insert(out->end(), in.begin(), in.begin() + in.size() / 3 * 3);
        *topology = GL_FRAME_TRIANGLES;
        return true;
    }
    const bool outline = polygon_mode == GL_LINE;
    assemble_filled(mode, outline, in, flat, out);
    *topology = outline ? GL_FRAME_LINES : GL_FRAME_TRIANGLES;
    return true;
}
