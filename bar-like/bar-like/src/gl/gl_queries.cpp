/**
 * @file gl_queries.cpp
 * This file answers the OpenGL functions that read a value of the state back: glGetIntegerv
 * and its relatives, and glIsEnabled. Every answer comes from the model. A value the model does
 * not keep is answered with one zero and remembered for the report of the counts. 01-12-2026
 */

#include <cmath>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_fixed.h"

namespace {

/* The target whose bound texture a query constant asks for, or 0 when the constant asks for
something else. 01-12-2026 */
GLenum texture_target_of(GLenum pname) {
    switch (pname) {
        case GL_TEXTURE_BINDING_1D: return GL_TEXTURE_1D;
        case GL_TEXTURE_BINDING_2D: return GL_TEXTURE_2D;
        case GL_TEXTURE_BINDING_3D: return GL_TEXTURE_3D;
        case GL_TEXTURE_BINDING_CUBE_MAP: return GL_TEXTURE_CUBE_MAP;
        case GL_TEXTURE_BINDING_RECTANGLE: return GL_TEXTURE_RECTANGLE;
        case GL_TEXTURE_BINDING_1D_ARRAY: return GL_TEXTURE_1D_ARRAY;
        case GL_TEXTURE_BINDING_2D_ARRAY: return GL_TEXTURE_2D_ARRAY;
        case GL_TEXTURE_BINDING_CUBE_MAP_ARRAY: return GL_TEXTURE_CUBE_MAP_ARRAY;
        case GL_TEXTURE_BINDING_BUFFER: return GL_TEXTURE_BUFFER;
        case GL_TEXTURE_BINDING_2D_MULTISAMPLE: return GL_TEXTURE_2D_MULTISAMPLE;
        case GL_TEXTURE_BINDING_2D_MULTISAMPLE_ARRAY: return GL_TEXTURE_2D_MULTISAMPLE_ARRAY;
    }
    return 0;
}

/* Reads a value of the state from the model. Three kinds of values are not kept under their
constant: the texture bound to a target, which belongs to the active texture unit, the buffer
of indices, which belongs to the bound vertex array, the time, and the matrix stacks. A
capability that every texture unit has of its own is read for the active unit. 01-12-2026 */
bool read_value(GLenum pname, gl_value_t *value) {
    if (const GLenum target = texture_target_of(pname)) {
        const GLuint unit = (GLuint)gl_get(GL_ACTIVE_TEXTURE) - GL_TEXTURE0;
        auto bound = gl_model.bound_textures.find({unit, target});
        *value = {1, {bound == gl_model.bound_textures.end() ? 0.0 : (double)bound->second}};
        return true;
    }
    if (pname == GL_ELEMENT_ARRAY_BUFFER_BINDING) {
        gl_vertex_array_t *array =
                gl_model.vertex_arrays.find((GLuint)gl_get(GL_VERTEX_ARRAY_BINDING));
        *value = {1, {array ? (double)array->element_buffer : 0.0}};
        return true;
    }
    if (pname == GL_TIMESTAMP) {
        *value = {1, {gl_timestamp()}};
        return true;
    }
    if (gl_matrix_value(pname, value))
        return true;
    auto found = gl_model.values.find(gl_capability_key(pname));
    if (found == gl_model.values.end())
        return false;
    *value = found->second;
    return true;
}

/* Writes a value of the state to the caller in the type the caller asked for. `convert` turns
one number of the model into that type. 01-12-2026 */
template <typename out_t, typename convert_t>
void answer(const char *question, GLenum pname, out_t *out, convert_t convert) {
    gl_value_t value;
    if (!read_value(pname, &value)) {
        gl_note_unanswered(question, pname);
        value = {1, {0}};
    }
    for (int i = 0; i < value.count; i++)
        out[i] = convert(value.v[i]);
}

void get_integerv(GLenum pname, GLint *data) {
    answer("glGetIntegerv", pname, data, [](double v) { return (GLint)(int64_t)std::llround(v); });
}

void get_integer64v(GLenum pname, GLint64 *data) {
    answer("glGetInteger64v", pname, data, [](double v) { return (GLint64)std::llround(v); });
}

void get_floatv(GLenum pname, GLfloat *data) {
    answer("glGetFloatv", pname, data, [](double v) { return (GLfloat)v; });
}

void get_doublev(GLenum pname, GLdouble *data) {
    answer("glGetDoublev", pname, data, [](double v) { return v; });
}

void get_booleanv(GLenum pname, GLboolean *data) {
    answer("glGetBooleanv", pname, data, [](double v) { return (GLboolean)(v != 0); });
}

/* Answers the constant under which the model keeps one element of a value that is asked for
by a number. 01-12-2026 */
GLenum indexed_key(GLenum pname, GLuint index) {
    return gl_is_point_value(pname) ? gl_point_key(pname, index) : gl_indexed(pname, index);
}

void get_integeri_v(GLenum pname, GLuint index, GLint *data) {
    answer("glGetIntegeri_v", indexed_key(pname, index), data,
            [](double v) { return (GLint)(int64_t)std::llround(v); });
}

void get_integer64i_v(GLenum pname, GLuint index, GLint64 *data) {
    answer("glGetInteger64i_v", indexed_key(pname, index), data,
            [](double v) { return (GLint64)std::llround(v); });
}

GLboolean is_enabled(GLenum capability) {
    return gl_get(gl_capability_key(capability)) != 0;
}

} // namespace

void gl_install_queries() {
    GL_ANSWER(GetIntegerv, get_integerv);
    GL_ANSWER(GetInteger64v, get_integer64v);
    GL_ANSWER(GetFloatv, get_floatv);
    GL_ANSWER(GetDoublev, get_doublev);
    GL_ANSWER(GetBooleanv, get_booleanv);
    GL_ANSWER(GetIntegeri_v, get_integeri_v);
    GL_ANSWER(GetInteger64i_v, get_integer64i_v);
    GL_ANSWER(IsEnabled, is_enabled);
}
