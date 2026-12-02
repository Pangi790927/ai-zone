/**
 * @file gl_immediate.cpp
 * This file answers the OpenGL functions that draw vertex by vertex: glBegin and glEnd, the
 * forms of glVertex, glTexCoord and glNormal that RecoilEngine and the game call, and glRect.
 * The vertices given between glBegin and glEnd are gathered, each with the colour, the
 * texture coordinate and the normal that are current when it is given, and glEnd hands them
 * over to be recorded as one primitive. 01-12-2026
 */

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_fixed.h"

namespace {

/* The primitive that glBegin opened, and the vertices given since. 01-12-2026 */
bool in_begin = false;
GLenum begin_mode = GL_POINTS;
std::vector<gl_frame_vertex_t> gathered;

void begin(GLenum mode) {
    if (in_begin)
        return;
    in_begin = true;
    begin_mode = mode;
    gathered.clear();
}

void end() {
    if (!in_begin)
        return;
    in_begin = false;
    gl_record_primitive(begin_mode, gathered);
    gathered.clear();
}

/* A vertex given outside glBegin and glEnd draws nothing. 01-12-2026 */
void vertex4f(GLfloat x, GLfloat y, GLfloat z, GLfloat w) {
    if (!in_begin)
        return;
    gl_frame_vertex_t vertex = {{x, y, z, w}, {}, {}, {}};
    gl_read(GL_CURRENT_COLOR, vertex.color, 4);
    gl_read(GL_CURRENT_TEXTURE_COORDS, vertex.uv, 2);
    gl_read(GL_CURRENT_NORMAL, vertex.normal, 3);
    gathered.push_back(vertex);
}

void vertex3f(GLfloat x, GLfloat y, GLfloat z) { vertex4f(x, y, z, 1); }
void vertex2f(GLfloat x, GLfloat y) { vertex4f(x, y, 0, 1); }
void vertex2d(GLdouble x, GLdouble y) { vertex4f((float)x, (float)y, 0, 1); }
void vertex2i(GLint x, GLint y) { vertex4f((float)x, (float)y, 0, 1); }
void vertex3i(GLint x, GLint y, GLint z) { vertex4f((float)x, (float)y, (float)z, 1); }

void vertex3d(GLdouble x, GLdouble y, GLdouble z) {
    vertex4f((float)x, (float)y, (float)z, 1);
}

void vertex2fv(const GLfloat *v) { gl_listed(vertex4f, v[0], v[1], 0, 1); }
void vertex3fv(const GLfloat *v) { gl_listed(vertex4f, v[0], v[1], v[2], 1); }
void vertex4fv(const GLfloat *v) { gl_listed(vertex4f, v[0], v[1], v[2], v[3]); }

void vertex3dv(const GLdouble *v) {
    gl_listed(vertex4f, (float)v[0], (float)v[1], (float)v[2], 1);
}

/* The texture coordinate of the first texture unit is the only one drawn with; the third and
the fourth number of a coordinate are kept for a query and not drawn with. 01-12-2026 */
void tex_coord4f(GLfloat s, GLfloat t, GLfloat r, GLfloat q) {
    gl_set(GL_CURRENT_TEXTURE_COORDS, {s, t, r, q});
}

void tex_coord1f(GLfloat s) { tex_coord4f(s, 0, 0, 1); }
void tex_coord2f(GLfloat s, GLfloat t) { tex_coord4f(s, t, 0, 1); }
void tex_coord3f(GLfloat s, GLfloat t, GLfloat r) { tex_coord4f(s, t, r, 1); }
void tex_coord2d(GLdouble s, GLdouble t) { tex_coord4f((float)s, (float)t, 0, 1); }
void tex_coord2i(GLint s, GLint t) { tex_coord4f((float)s, (float)t, 0, 1); }
void tex_coord2fv(const GLfloat *v) { gl_listed(tex_coord4f, v[0], v[1], 0, 1); }
void tex_coord3fv(const GLfloat *v) { gl_listed(tex_coord4f, v[0], v[1], v[2], 1); }
void tex_coord4fv(const GLfloat *v) { gl_listed(tex_coord4f, v[0], v[1], v[2], v[3]); }

/* A coordinate given for another texture unit than the first is not kept. 01-12-2026 */
void multi_tex_coord4f(GLenum unit, GLfloat s, GLfloat t, GLfloat r, GLfloat q) {
    if (unit == GL_TEXTURE0)
        tex_coord4f(s, t, r, q);
}

void multi_tex_coord1f(GLenum unit, GLfloat s) { multi_tex_coord4f(unit, s, 0, 0, 1); }

void multi_tex_coord2f(GLenum unit, GLfloat s, GLfloat t) {
    multi_tex_coord4f(unit, s, t, 0, 1);
}

void multi_tex_coord3f(GLenum unit, GLfloat s, GLfloat t, GLfloat r) {
    multi_tex_coord4f(unit, s, t, r, 1);
}

void multi_tex_coord2fv(GLenum unit, const GLfloat *v) {
    gl_listed(multi_tex_coord4f, unit, v[0], v[1], 0, 1);
}

/* The normal that the vertices given from here on carry. 01-12-2026 */
void normal3f(GLfloat x, GLfloat y, GLfloat z) { gl_set(GL_CURRENT_NORMAL, {x, y, z}); }
void normal3d(GLdouble x, GLdouble y, GLdouble z) { gl_set(GL_CURRENT_NORMAL, {x, y, z}); }
void normal3fv(const GLfloat *v) { gl_listed(normal3f, v[0], v[1], v[2]); }

/* A rectangle is a polygon of four vertices in the plane z = 0; inside glBegin and glEnd it
draws nothing. 01-12-2026 */
void rectf(GLfloat x1, GLfloat y1, GLfloat x2, GLfloat y2) {
    if (in_begin)
        return;
    begin(GL_POLYGON);
    vertex2f(x1, y1);
    vertex2f(x2, y1);
    vertex2f(x2, y2);
    vertex2f(x1, y2);
    end();
}

void rectd(GLdouble x1, GLdouble y1, GLdouble x2, GLdouble y2) {
    rectf((float)x1, (float)y1, (float)x2, (float)y2);
}

void recti(GLint x1, GLint y1, GLint x2, GLint y2) {
    rectf((float)x1, (float)y1, (float)x2, (float)y2);
}

void rectfv(const GLfloat *a, const GLfloat *b) { gl_listed(rectf, a[0], a[1], b[0], b[1]); }

void install_vertices() {
    GL_ANSWER(Vertex2f, vertex2f);
    GL_ANSWER(Vertex2d, vertex2d);
    GL_ANSWER(Vertex2i, vertex2i);
    GL_ANSWER(Vertex2fv, vertex2fv);
    GL_ANSWER(Vertex3f, vertex3f);
    GL_ANSWER(Vertex3d, vertex3d);
    GL_ANSWER(Vertex3i, vertex3i);
    GL_ANSWER(Vertex3fv, vertex3fv);
    GL_ANSWER(Vertex3dv, vertex3dv);
    GL_ANSWER(Vertex4f, vertex4f);
    GL_ANSWER(Vertex4fv, vertex4fv);
}

void install_coordinates() {
    GL_ANSWER(TexCoord1f, tex_coord1f);
    GL_ANSWER(TexCoord2f, tex_coord2f);
    GL_ANSWER(TexCoord2d, tex_coord2d);
    GL_ANSWER(TexCoord2i, tex_coord2i);
    GL_ANSWER(TexCoord2fv, tex_coord2fv);
    GL_ANSWER(TexCoord3f, tex_coord3f);
    GL_ANSWER(TexCoord3fv, tex_coord3fv);
    GL_ANSWER(TexCoord4f, tex_coord4f);
    GL_ANSWER(TexCoord4fv, tex_coord4fv);
    GL_ANSWER(MultiTexCoord1f, multi_tex_coord1f);
    GL_ANSWER(MultiTexCoord2f, multi_tex_coord2f);
    GL_ANSWER(MultiTexCoord2fv, multi_tex_coord2fv);
    GL_ANSWER(MultiTexCoord3f, multi_tex_coord3f);
    GL_ANSWER(MultiTexCoord4f, multi_tex_coord4f);
    GL_ANSWER(Normal3f, normal3f);
    GL_ANSWER(Normal3d, normal3d);
    GL_ANSWER(Normal3fv, normal3fv);
}

} // namespace

void gl_install_immediate() {
    GL_ANSWER(Begin, begin);
    GL_ANSWER(End, end);
    install_vertices();
    install_coordinates();
    GL_ANSWER(Rectf, rectf);
    GL_ANSWER(Rectd, rectd);
    GL_ANSWER(Recti, recti);
    GL_ANSWER(Rectfv, rectfv);
}
