/**
 * @file gl_matrix.cpp
 * This file answers the OpenGL functions of the matrix stacks: the stack of the modelview
 * matrix, of the projection matrix, and of the texture matrix of every texture unit. Each
 * function changes the matrix on top of the stack that glMatrixMode chose. 01-12-2026
 */

#include <cmath>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_fixed.h"

namespace {

const gl_matrix_t IDENTITY = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

/* One matrix stack: the matrix on top, and the ones glPushMatrix saved under it. 01-12-2026 */
struct stack_t {
    gl_matrix_t top = IDENTITY;
    std::vector<gl_matrix_t> saved;
};

stack_t modelview;
stack_t projection;
stack_t texture[GL_TEXTURE_UNIT_COUNT];
/* The stack of a matrix mode the layer does not draw with, such as GL_COLOR. 01-12-2026 */
stack_t unused;

stack_t &texture_stack() {
    const GLuint unit = (GLuint)gl_get(GL_ACTIVE_TEXTURE) - GL_TEXTURE0;
    return texture[unit < GL_TEXTURE_UNIT_COUNT ? unit : 0];
}

/* Answers the stack that glMatrixMode chose. 01-12-2026 */
stack_t &current() {
    switch ((GLenum)gl_get(GL_MATRIX_MODE)) {
        case GL_MODELVIEW: return modelview;
        case GL_PROJECTION: return projection;
        case GL_TEXTURE: return texture_stack();
    }
    return unused;
}

/* Answers a matrix whose rows are the columns of the given one. 01-12-2026 */
template <typename number_t>
gl_matrix_t transposed(const number_t *m) {
    gl_matrix_t result;
    for (int column = 0; column < 4; column++) {
        for (int row = 0; row < 4; row++)
            result[column * 4 + row] = (float)m[row * 4 + column];
    }
    return result;
}

template <typename number_t>
gl_matrix_t as_matrix(const number_t *m) {
    gl_matrix_t result;
    for (int i = 0; i < 16; i++)
        result[i] = (float)m[i];
    return result;
}

void load(gl_matrix_t matrix) { current().top = matrix; }

void multiply(gl_matrix_t matrix) {
    stack_t &stack = current();
    stack.top = gl_matrix_multiply(stack.top, matrix);
}

void load_identity() { load(IDENTITY); }

void load_matrixf(const GLfloat *m) { gl_listed(load, as_matrix(m)); }
void load_matrixd(const GLdouble *m) { gl_listed(load, as_matrix(m)); }
void mult_matrixf(const GLfloat *m) { gl_listed(multiply, as_matrix(m)); }
void mult_matrixd(const GLdouble *m) { gl_listed(multiply, as_matrix(m)); }
void load_transposef(const GLfloat *m) { gl_listed(load, transposed(m)); }
void load_transposed(const GLdouble *m) { gl_listed(load, transposed(m)); }
void mult_transposef(const GLfloat *m) { gl_listed(multiply, transposed(m)); }
void mult_transposed(const GLdouble *m) { gl_listed(multiply, transposed(m)); }

void translated(GLdouble x, GLdouble y, GLdouble z) {
    gl_matrix_t matrix = IDENTITY;
    matrix[12] = (float)x;
    matrix[13] = (float)y;
    matrix[14] = (float)z;
    multiply(matrix);
}

void scaled(GLdouble x, GLdouble y, GLdouble z) {
    gl_matrix_t matrix = IDENTITY;
    matrix[0] = (float)x;
    matrix[5] = (float)y;
    matrix[10] = (float)z;
    multiply(matrix);
}

/* Turns by an angle in degrees around the axis (x, y, z), which need not have the length 1.
An axis without a length turns nothing. 01-12-2026 */
void rotated(GLdouble angle, GLdouble x, GLdouble y, GLdouble z) {
    const double length = std::sqrt(x * x + y * y + z * z);
    if (length == 0)
        return;
    x /= length;
    y /= length;
    z /= length;
    const double radians = angle * 3.14159265358979323846 / 180.0;
    const double c = std::cos(radians), s = std::sin(radians), t = 1 - c;
    gl_matrix_t matrix = IDENTITY;
    matrix[0] = (float)(x * x * t + c);
    matrix[1] = (float)(y * x * t + z * s);
    matrix[2] = (float)(z * x * t - y * s);
    matrix[4] = (float)(x * y * t - z * s);
    matrix[5] = (float)(y * y * t + c);
    matrix[6] = (float)(z * y * t + x * s);
    matrix[8] = (float)(x * z * t + y * s);
    matrix[9] = (float)(y * z * t - x * s);
    matrix[10] = (float)(z * z * t + c);
    multiply(matrix);
}

void translatef(GLfloat x, GLfloat y, GLfloat z) { translated(x, y, z); }
void scalef(GLfloat x, GLfloat y, GLfloat z) { scaled(x, y, z); }
void rotatef(GLfloat angle, GLfloat x, GLfloat y, GLfloat z) { rotated(angle, x, y, z); }

void ortho(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble nearest,
        GLdouble farthest) {
    if (left == right || bottom == top || nearest == farthest)
        return;
    gl_matrix_t matrix = IDENTITY;
    matrix[0] = (float)(2 / (right - left));
    matrix[5] = (float)(2 / (top - bottom));
    matrix[10] = (float)(-2 / (farthest - nearest));
    matrix[12] = (float)(-(right + left) / (right - left));
    matrix[13] = (float)(-(top + bottom) / (top - bottom));
    matrix[14] = (float)(-(farthest + nearest) / (farthest - nearest));
    multiply(matrix);
}

void frustum(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble nearest,
        GLdouble farthest) {
    if (left == right || bottom == top || nearest == farthest)
        return;
    gl_matrix_t matrix = {};
    matrix[0] = (float)(2 * nearest / (right - left));
    matrix[5] = (float)(2 * nearest / (top - bottom));
    matrix[8] = (float)((right + left) / (right - left));
    matrix[9] = (float)((top + bottom) / (top - bottom));
    matrix[10] = (float)(-(farthest + nearest) / (farthest - nearest));
    matrix[11] = -1;
    matrix[14] = (float)(-2 * farthest * nearest / (farthest - nearest));
    multiply(matrix);
}

void push_matrix() {
    stack_t &stack = current();
    stack.saved.push_back(stack.top);
}

/* A pop without a push before it leaves the stack as it is, where OpenGL would report an
error. 01-12-2026 */
void pop_matrix() {
    stack_t &stack = current();
    if (stack.saved.empty())
        return;
    stack.top = stack.saved.back();
    stack.saved.pop_back();
}

gl_value_t matrix_value(const stack_t &stack) {
    gl_value_t value;
    value.count = 16;
    for (int i = 0; i < 16; i++)
        value.v[i] = stack.top[i];
    return value;
}

gl_value_t depth_value(const stack_t &stack) {
    return {1, {(double)stack.saved.size() + 1}};
}

} // namespace

const gl_matrix_t &gl_matrix_top(GLenum mode) {
    if (mode == GL_PROJECTION)
        return projection.top;
    return mode == GL_TEXTURE ? texture[0].top : modelview.top;
}

gl_matrix_t gl_matrix_multiply(const gl_matrix_t &a, const gl_matrix_t &b) {
    gl_matrix_t result;
    for (int column = 0; column < 4; column++) {
        for (int row = 0; row < 4; row++) {
            float sum = 0;
            for (int k = 0; k < 4; k++)
                sum += a[k * 4 + row] * b[column * 4 + k];
            result[column * 4 + row] = sum;
        }
    }
    return result;
}

bool gl_matrix_is_identity(const gl_matrix_t &matrix) {
    return matrix == IDENTITY;
}

const gl_matrix_t &gl_matrix_texture(GLuint unit) {
    return texture[unit < (GLuint)GL_TEXTURE_UNIT_COUNT ? unit : 0].top;
}

gl_matrix_t gl_matrix_transpose(const gl_matrix_t &matrix) {
    return transposed(matrix.data());
}

/* The inverse is the matrix of cofactors, transposed, over the determinant. The cofactor of
an entry is the determinant of the three rows and three columns that are left without the
entry's own, with a sign. 01-12-2026 */
gl_matrix_t gl_matrix_inverse(const gl_matrix_t &matrix) {
    const auto minor = [&](int skip_column, int skip_row) {
        double m[3][3];
        for (int column = 0, c = 0; column < 4; column++) {
            if (column == skip_column)
                continue;
            for (int row = 0, r = 0; row < 4; row++) {
                if (row != skip_row)
                    m[c][r++] = matrix[column * 4 + row];
            }
            c++;
        }
        return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
                - m[1][0] * (m[0][1] * m[2][2] - m[0][2] * m[2][1])
                + m[2][0] * (m[0][1] * m[1][2] - m[0][2] * m[1][1]);
    };
    double cofactors[16], determinant = 0;
    for (int column = 0; column < 4; column++) {
        for (int row = 0; row < 4; row++)
            cofactors[column * 4 + row] = ((column + row) % 2 ? -1 : 1) * minor(column, row);
    }
    for (int column = 0; column < 4; column++)
        determinant += matrix[column * 4] * cofactors[column * 4];
    if (determinant == 0)
        return IDENTITY;
    gl_matrix_t inverse;
    for (int column = 0; column < 4; column++) {
        for (int row = 0; row < 4; row++)
            inverse[column * 4 + row] = (float)(cofactors[row * 4 + column] / determinant);
    }
    return inverse;
}

bool gl_matrix_value(GLenum pname, gl_value_t *value) {
    switch (pname) {
        case GL_MODELVIEW_MATRIX: *value = matrix_value(modelview); return true;
        case GL_PROJECTION_MATRIX: *value = matrix_value(projection); return true;
        case GL_TEXTURE_MATRIX: *value = matrix_value(texture_stack()); return true;
        case GL_MODELVIEW_STACK_DEPTH: *value = depth_value(modelview); return true;
        case GL_PROJECTION_STACK_DEPTH: *value = depth_value(projection); return true;
        case GL_TEXTURE_STACK_DEPTH: *value = depth_value(texture_stack()); return true;
    }
    return false;
}

void gl_install_matrix() {
    GL_ANSWER(LoadIdentity, load_identity);
    GL_ANSWER(LoadMatrixf, load_matrixf);
    GL_ANSWER(LoadMatrixd, load_matrixd);
    GL_ANSWER(MultMatrixf, mult_matrixf);
    GL_ANSWER(MultMatrixd, mult_matrixd);
    GL_ANSWER(LoadTransposeMatrixf, load_transposef);
    GL_ANSWER(LoadTransposeMatrixd, load_transposed);
    GL_ANSWER(MultTransposeMatrixf, mult_transposef);
    GL_ANSWER(MultTransposeMatrixd, mult_transposed);
    GL_ANSWER(Translatef, translatef);
    GL_ANSWER(Translated, translated);
    GL_ANSWER(Scalef, scalef);
    GL_ANSWER(Scaled, scaled);
    GL_ANSWER(Rotatef, rotatef);
    GL_ANSWER(Rotated, rotated);
    GL_ANSWER(Ortho, ortho);
    GL_ANSWER(Frustum, frustum);
    GL_ANSWER(PushMatrix, push_matrix);
    GL_ANSWER(PopMatrix, pop_matrix);
}
