/**
 * @file gl_vertex_arrays.cpp
 * This file answers the OpenGL functions that say where the vertices of a draw come from:
 * the generic vertex attributes of a vertex array object, each with its pointer, its layout
 * and its divisor, the value an attribute has while its array is switched off, and the
 * arrays of the old style that glVertexPointer and its kin give. Nothing is read here; the
 * draws read the bytes when they are recorded. 01-12-2026
 */

#include <algorithm>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_shaded.h"

namespace {

gl_vertex_source_t *attribute(GLuint index) {
    gl_vertex_array_t *array = gl_bound_vertex_array();
    return array && index < (GLuint)GL_VERTEX_ATTRIB_COUNT ? &array->attributes[index] : nullptr;
}

/* Answers the array of the old style that a constant of the client state names; the array
of texture coordinates is the one of the client's active texture unit. 01-12-2026 */
gl_vertex_source_t *old_array(GLenum which) {
    gl_vertex_array_t *array = gl_bound_vertex_array();
    if (!array)
        return nullptr;
    const GLuint unit = (GLuint)gl_get(GL_CLIENT_ACTIVE_TEXTURE) - GL_TEXTURE0;
    switch (which) {
        case GL_VERTEX_ARRAY: return &array->old_vertex;
        case GL_NORMAL_ARRAY: return &array->old_normal;
        case GL_COLOR_ARRAY: return &array->old_color;
        case GL_TEXTURE_COORD_ARRAY:
            return &array->old_texcoord[unit < (GLuint)GL_TEXCOORD_ARRAY_COUNT ? unit : 0];
    }
    return nullptr;
}

/* Writes where an attribute comes from; the buffer bound to GL_ARRAY_BUFFER now is the one
the pointer counts in. 01-12-2026 */
void point(gl_vertex_source_t *source, GLint size, GLenum type, bool normalized, bool integer,
        GLsizei stride, const void *pointer) {
    if (!source)
        return;
    source->size = size;
    source->type = type;
    source->normalized = normalized;
    source->integer = integer;
    source->stride = stride;
    source->pointer = reinterpret_cast<uintptr_t>(pointer);
    source->buffer = (GLuint)gl_get(GL_ARRAY_BUFFER_BINDING);
}

void enable_attribute(GLuint index) {
    if (gl_vertex_source_t *source = attribute(index))
        source->enabled = true;
}

void disable_attribute(GLuint index) {
    if (gl_vertex_source_t *source = attribute(index))
        source->enabled = false;
}

void attribute_pointer(GLuint index, GLint size, GLenum type, GLboolean normalized,
        GLsizei stride, const void *pointer) {
    point(attribute(index), size, type, normalized != 0, false, stride, pointer);
}

void attribute_integer_pointer(GLuint index, GLint size, GLenum type, GLsizei stride,
        const void *pointer) {
    point(attribute(index), size, type, false, true, stride, pointer);
}

void attribute_divisor(GLuint index, GLuint divisor) {
    if (gl_vertex_source_t *source = attribute(index))
        source->divisor = divisor;
}

void attribute_value(GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w) {
    if (index >= (GLuint)GL_VERTEX_ATTRIB_COUNT)
        return;
    const float value[4] = {x, y, z, w};
    std::copy(value, value + 4, gl_model.attribute_values[index]);
}

void enable_client_state(GLenum which) {
    if (gl_vertex_source_t *source = old_array(which))
        source->enabled = true;
}

void disable_client_state(GLenum which) {
    if (gl_vertex_source_t *source = old_array(which))
        source->enabled = false;
}

void vertex_pointer(GLint size, GLenum type, GLsizei stride, const void *pointer) {
    point(old_array(GL_VERTEX_ARRAY), size, type, false, false, stride, pointer);
}

/* A colour given as whole numbers is scaled to the range from 0 to 1. 01-12-2026 */
void color_pointer(GLint size, GLenum type, GLsizei stride, const void *pointer) {
    point(old_array(GL_COLOR_ARRAY), size, type, true, false, stride, pointer);
}

void normal_pointer(GLenum type, GLsizei stride, const void *pointer) {
    point(old_array(GL_NORMAL_ARRAY), 3, type, true, false, stride, pointer);
}

void texcoord_pointer(GLint size, GLenum type, GLsizei stride, const void *pointer) {
    point(old_array(GL_TEXTURE_COORD_ARRAY), size, type, false, false, stride, pointer);
}

/* Answers what is asked about one attribute of the bound vertex array. 01-12-2026 */
void get_attribute(GLuint index, GLenum pname, GLint *params) {
    const gl_vertex_source_t *source = attribute(index);
    *params = 0;
    if (!source)
        return;
    switch (pname) {
        case GL_VERTEX_ATTRIB_ARRAY_ENABLED: *params = source->enabled; break;
        case GL_VERTEX_ATTRIB_ARRAY_SIZE: *params = source->size; break;
        case GL_VERTEX_ATTRIB_ARRAY_TYPE: *params = (GLint)source->type; break;
        case GL_VERTEX_ATTRIB_ARRAY_NORMALIZED: *params = source->normalized; break;
        case GL_VERTEX_ATTRIB_ARRAY_INTEGER: *params = source->integer; break;
        case GL_VERTEX_ATTRIB_ARRAY_STRIDE: *params = source->stride; break;
        case GL_VERTEX_ATTRIB_ARRAY_DIVISOR: *params = (GLint)source->divisor; break;
        case GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING: *params = (GLint)source->buffer; break;
        default: gl_note_unanswered("glGetVertexAttribiv", pname);
    }
}

} // namespace

gl_vertex_array_t *gl_bound_vertex_array() {
    return gl_model.vertex_arrays.find((GLuint)gl_get(GL_VERTEX_ARRAY_BINDING));
}

/* An attribute whose array is switched off has the value 0, 0, 0, 1 at the start.
01-12-2026 */
void gl_install_vertex_arrays() {
    for (float *value : gl_model.attribute_values)
        value[3] = 1;
    GL_ANSWER(EnableVertexAttribArray, enable_attribute);
    GL_ANSWER(DisableVertexAttribArray, disable_attribute);
    GL_ANSWER(VertexAttribPointer, attribute_pointer);
    GL_ANSWER(VertexAttribIPointer, attribute_integer_pointer);
    GL_ANSWER(VertexAttribDivisor, attribute_divisor);
    GL_ANSWER(VertexAttrib4f, attribute_value);
    GL_ANSWER(VertexAttrib1f, [](GLuint i, GLfloat x) { attribute_value(i, x, 0, 0, 1); });
    GL_ANSWER(VertexAttrib2f, [](GLuint i, GLfloat x, GLfloat y) {
        attribute_value(i, x, y, 0, 1); });
    GL_ANSWER(VertexAttrib3f, [](GLuint i, GLfloat x, GLfloat y, GLfloat z) {
        attribute_value(i, x, y, z, 1); });
    GL_ANSWER(VertexAttrib4fv, [](GLuint i, const GLfloat *v) {
        attribute_value(i, v[0], v[1], v[2], v[3]); });
    GL_ANSWER(GetVertexAttribiv, get_attribute);
    GL_ANSWER(EnableClientState, enable_client_state);
    GL_ANSWER(DisableClientState, disable_client_state);
    GL_ANSWER(VertexPointer, vertex_pointer);
    GL_ANSWER(ColorPointer, color_pointer);
    GL_ANSWER(NormalPointer, normal_pointer);
    GL_ANSWER(TexCoordPointer, texcoord_pointer);
}
