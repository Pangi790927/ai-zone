/**
 * @file gl_uniforms.cpp
 * This file keeps the values of the uniforms of shader programs. The uniforms of a program
 * that stand outside every block live in one run of bytes, laid out as the block the
 * translation gathers them into, so that a draw hands the run to the renderer as it is. A
 * draw holds the version of the run it was recorded with; a write that would change bytes a
 * draw holds makes a new version first, and a write of the values that are there already
 * changes nothing, so the draws of a frame share one version while the program is given the
 * same values. The texture unit of a sampler is kept beside the run. The uniforms that
 * stand for state of OpenGL are written by gl_uniform_state.cpp. 01-12-2026
 */

#include <algorithm>
#include <cstring>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_shaded.h"

namespace {

/* What the numbers of a uniform are, and how many columns and rows one element has.
01-12-2026 */
enum base_t : uint8_t { BASE_FLOAT, BASE_INT, BASE_UINT, BASE_BOOL };

struct shape_t {
    GLenum type;
    base_t base;
    int columns;
    int rows;
};

const shape_t SHAPES[] = {
    {GL_FLOAT, BASE_FLOAT, 1, 1}, {GL_FLOAT_VEC2, BASE_FLOAT, 1, 2},
    {GL_FLOAT_VEC3, BASE_FLOAT, 1, 3}, {GL_FLOAT_VEC4, BASE_FLOAT, 1, 4},
    {GL_INT, BASE_INT, 1, 1}, {GL_INT_VEC2, BASE_INT, 1, 2}, {GL_INT_VEC3, BASE_INT, 1, 3},
    {GL_INT_VEC4, BASE_INT, 1, 4}, {GL_UNSIGNED_INT, BASE_UINT, 1, 1},
    {GL_UNSIGNED_INT_VEC2, BASE_UINT, 1, 2}, {GL_UNSIGNED_INT_VEC3, BASE_UINT, 1, 3},
    {GL_UNSIGNED_INT_VEC4, BASE_UINT, 1, 4}, {GL_BOOL, BASE_BOOL, 1, 1},
    {GL_BOOL_VEC2, BASE_BOOL, 1, 2}, {GL_BOOL_VEC3, BASE_BOOL, 1, 3},
    {GL_BOOL_VEC4, BASE_BOOL, 1, 4}, {GL_FLOAT_MAT2, BASE_FLOAT, 2, 2},
    {GL_FLOAT_MAT3, BASE_FLOAT, 3, 3}, {GL_FLOAT_MAT4, BASE_FLOAT, 4, 4},
    {GL_FLOAT_MAT2x3, BASE_FLOAT, 2, 3}, {GL_FLOAT_MAT2x4, BASE_FLOAT, 2, 4},
    {GL_FLOAT_MAT3x2, BASE_FLOAT, 3, 2}, {GL_FLOAT_MAT3x4, BASE_FLOAT, 3, 4},
    {GL_FLOAT_MAT4x2, BASE_FLOAT, 4, 2}, {GL_FLOAT_MAT4x3, BASE_FLOAT, 4, 3},
};

/* The bytes a column of a matrix takes in the layout std140, whatever its rows. 01-12-2026 */
const size_t COLUMN_BYTES = 16;

const shape_t *shape_of(int type) {
    for (const shape_t &shape : SHAPES) {
        if ((int)shape.type == type)
            return &shape;
    }
    return nullptr;
}

/* Answers the uniform outside the blocks that a location belongs to, and which of its
elements the location names. 01-12-2026 */
const gl_glsl_uniform_t *find_uniform(const gl_program_t *program, GLint location,
        int *element) {
    if (!program || !program->translation || !program->translation->translated || location < 0)
        return nullptr;
    for (const gl_glsl_uniform_t &uniform : program->translation->uniforms) {
        if (uniform.block < 0 && location >= uniform.location
                && location < uniform.location + uniform.count) {
            *element = location - uniform.location;
            return &uniform;
        }
    }
    return nullptr;
}

/* Writes bytes into the run of uniform values, unless they stand there already. A version
that a recorded draw holds is left as it is, and a new one takes its place. 01-12-2026 */
void poke(gl_program_t *program, size_t at, const void *bytes, size_t size) {
    std::shared_ptr<gl_frame_bytes_t> &version = program->uniform_bytes;
    if (!version || at + size > version->bytes.size()
            || memcmp(version->bytes.data() + at, bytes, size) == 0)
        return;
    if (version.use_count() > 1)
        version = gl_bytes_new(version->bytes.data(), version->bytes.size());
    memcpy(version->bytes.data() + at, bytes, size);
}

/* Answers the four bytes a number takes in a uniform of a base type. 01-12-2026 */
uint32_t encode(base_t base, double value) {
    uint32_t bits = 0;
    if (base == BASE_FLOAT) {
        const float number = (float)value;
        memcpy(&bits, &number, sizeof(bits));
    } else if (base == BASE_INT) {
        const int32_t number = (int32_t)value;
        memcpy(&bits, &number, sizeof(bits));
    } else {
        bits = base == BASE_BOOL ? value != 0 : (uint32_t)value;
    }
    return bits;
}

double decode(base_t base, uint32_t bits) {
    if (base == BASE_FLOAT) {
        float number;
        memcpy(&number, &bits, sizeof(number));
        return number;
    }
    return base == BASE_INT ? (double)(int32_t)bits : (double)bits;
}

gl_program_t *current() {
    return gl_find_program((GLuint)gl_get(GL_CURRENT_PROGRAM));
}

/* Sets elements of a uniform that is no matrix, from values of any kind of number.
01-12-2026 */
template <typename number_t>
void set_values(gl_program_t *program, GLint location, int components, GLsizei count,
        const number_t *values) {
    int element = 0;
    const gl_glsl_uniform_t *uniform = find_uniform(program, location, &element);
    for (GLsizei i = 0; uniform && i < count && element + i < uniform->count; i++) {
        double numbers[4];
        for (int c = 0; c < components; c++)
            numbers[c] = (double)values[i * components + c];
        gl_uniform_store(program, *uniform, element + i, numbers, 1, components);
    }
}

void set_matrices(gl_program_t *program, GLint location, int columns, int rows, GLsizei count,
        GLboolean transpose, const GLfloat *values) {
    int element = 0;
    const gl_glsl_uniform_t *uniform = find_uniform(program, location, &element);
    for (GLsizei i = 0; uniform && i < count && element + i < uniform->count; i++) {
        const GLfloat *matrix = values + i * columns * rows;
        double numbers[16];
        for (int c = 0; c < columns; c++) {
            for (int r = 0; r < rows; r++)
                numbers[c * rows + r] = transpose ? matrix[r * columns + c] : matrix[c * rows + r];
        }
        gl_uniform_store(program, *uniform, element + i, numbers, columns, rows);
    }
}

/* Hands the numbers of one element of a uniform back to the caller. 01-12-2026 */
template <typename number_t>
void get_uniform(GLuint name, GLint location, number_t *params) {
    gl_program_t *program = gl_find_program(name);
    int element = 0;
    const gl_glsl_uniform_t *uniform = find_uniform(program, location, &element);
    if (!uniform)
        return;
    if (uniform->binding >= 0) {
        params[0] = (number_t)program->sampler_units[uniform->offset + element];
        return;
    }
    const shape_t *shape = shape_of(uniform->type);
    const size_t base = (size_t)uniform->offset + (size_t)element * uniform->array_stride;
    const std::vector<uint8_t> &bytes = program->uniform_bytes->bytes;
    for (int column = 0; shape && column < shape->columns; column++) {
        for (int row = 0; row < shape->rows; row++) {
            uint32_t bits = 0;
            const size_t at = base + column * COLUMN_BYTES + row * sizeof(bits);
            if (at + sizeof(bits) <= bytes.size())
                memcpy(&bits, bytes.data() + at, sizeof(bits));
            params[column * shape->rows + row] = (number_t)decode(shape->base, bits);
        }
    }
}

/* Gives a uniform the values its source writes for it. One number for a vector fills the
vector, and one number for a matrix fills its diagonal, as the constructors of GLSL do; a
sampler array takes the texture units from the one its layout names onward. 01-12-2026 */
void store_initial(gl_program_t *program, const gl_glsl_uniform_t &uniform) {
    const std::vector<double> &initial = uniform.initial;
    const shape_t *shape = shape_of(uniform.type);
    const int columns = shape ? shape->columns : 1, rows = shape ? shape->rows : 1;
    const size_t each = (size_t)columns * rows;
    for (int element = 0; element < uniform.count; element++) {
        double numbers[16] = {};
        for (size_t i = 0; i < each; i++) {
            const size_t at = (size_t)element * each + i;
            if (initial.size() == 1 && uniform.binding >= 0)
                numbers[i] = initial[0] + element;
            else if (initial.size() == 1)
                numbers[i] = columns == 1 || i / rows == i % rows ? initial[0] : 0;
            else
                numbers[i] = at < initial.size() ? initial[at] : 0;
        }
        gl_uniform_store(program, uniform, element, numbers, columns, rows);
    }
}

/* Makes the answers of the functions that set a uniform of one kind of number, in the
program that is in use and in a program that is named. 01-12-2026 */
#define GL_UNIFORM_ANSWERS(suffix, number_t) \
    GL_ANSWER(Uniform1##suffix, [](GLint l, number_t x) { \
        set_values(current(), l, 1, 1, &x); }); \
    GL_ANSWER(Uniform2##suffix, [](GLint l, number_t x, number_t y) { \
        const number_t v[] = {x, y}; set_values(current(), l, 2, 1, v); }); \
    GL_ANSWER(Uniform3##suffix, [](GLint l, number_t x, number_t y, number_t z) { \
        const number_t v[] = {x, y, z}; set_values(current(), l, 3, 1, v); }); \
    GL_ANSWER(Uniform4##suffix, [](GLint l, number_t x, number_t y, number_t z, number_t w) { \
        const number_t v[] = {x, y, z, w}; set_values(current(), l, 4, 1, v); }); \
    GL_ANSWER(Uniform1##suffix##v, [](GLint l, GLsizei n, const number_t *v) { \
        set_values(current(), l, 1, n, v); }); \
    GL_ANSWER(Uniform2##suffix##v, [](GLint l, GLsizei n, const number_t *v) { \
        set_values(current(), l, 2, n, v); }); \
    GL_ANSWER(Uniform3##suffix##v, [](GLint l, GLsizei n, const number_t *v) { \
        set_values(current(), l, 3, n, v); }); \
    GL_ANSWER(Uniform4##suffix##v, [](GLint l, GLsizei n, const number_t *v) { \
        set_values(current(), l, 4, n, v); }); \
    GL_ANSWER(ProgramUniform1##suffix, [](GLuint p, GLint l, number_t x) { \
        set_values(gl_find_program(p), l, 1, 1, &x); }); \
    GL_ANSWER(ProgramUniform1##suffix##v, [](GLuint p, GLint l, GLsizei n, const number_t *v) { \
        set_values(gl_find_program(p), l, 1, n, v); }); \
    GL_ANSWER(ProgramUniform2##suffix##v, [](GLuint p, GLint l, GLsizei n, const number_t *v) { \
        set_values(gl_find_program(p), l, 2, n, v); }); \
    GL_ANSWER(ProgramUniform3##suffix##v, [](GLuint p, GLint l, GLsizei n, const number_t *v) { \
        set_values(gl_find_program(p), l, 3, n, v); }); \
    GL_ANSWER(ProgramUniform4##suffix##v, [](GLuint p, GLint l, GLsizei n, const number_t *v) { \
        set_values(gl_find_program(p), l, 4, n, v); })

/* Makes the answers of the two functions that set matrices of one shape. 01-12-2026 */
#define GL_MATRIX_ANSWERS(name, columns, rows) \
    GL_ANSWER(UniformMatrix##name##fv, \
            [](GLint l, GLsizei n, GLboolean transpose, const GLfloat *v) { \
        set_matrices(current(), l, columns, rows, n, transpose, v); }); \
    GL_ANSWER(ProgramUniformMatrix##name##fv, \
            [](GLuint p, GLint l, GLsizei n, GLboolean transpose, const GLfloat *v) { \
        set_matrices(gl_find_program(p), l, columns, rows, n, transpose, v); })

} // namespace

void gl_uniforms_start(gl_program_t *program) {
    const gl_glsl_program_t &translation = *program->translation;
    program->uniform_bytes = gl_bytes_new(nullptr, (size_t)translation.uniform_bytes);
    program->sampler_units.assign((size_t)translation.sampler_elements, 0);
    for (const gl_glsl_uniform_t &uniform : translation.uniforms) {
        if (uniform.block < 0 && !uniform.initial.empty())
            store_initial(program, uniform);
    }
}

void gl_uniform_store(gl_program_t *program, const gl_glsl_uniform_t &uniform, int element,
        const double *numbers, int given_columns, int given_rows) {
    if (uniform.binding >= 0) {
        const size_t at = (size_t)uniform.offset + element;
        if (at < program->sampler_units.size())
            program->sampler_units[at] = (GLint)numbers[0];
        return;
    }
    const shape_t *shape = shape_of(uniform.type);
    if (!shape)
        return;
    const size_t base = (size_t)uniform.offset + (size_t)element * uniform.array_stride;
    const int rows = std::min(shape->rows, given_rows);
    for (int column = 0; column < std::min(shape->columns, given_columns); column++) {
        uint32_t bits[4];
        for (int row = 0; row < rows; row++)
            bits[row] = encode(shape->base, numbers[column * given_rows + row]);
        poke(program, base + column * COLUMN_BYTES, bits, (size_t)rows * sizeof(uint32_t));
    }
}

void gl_install_uniforms() {
    GL_UNIFORM_ANSWERS(f, GLfloat);
    GL_UNIFORM_ANSWERS(i, GLint);
    GL_UNIFORM_ANSWERS(ui, GLuint);
    GL_MATRIX_ANSWERS(2, 2, 2);
    GL_MATRIX_ANSWERS(3, 3, 3);
    GL_MATRIX_ANSWERS(4, 4, 4);
    GL_MATRIX_ANSWERS(2x3, 2, 3);
    GL_MATRIX_ANSWERS(2x4, 2, 4);
    GL_MATRIX_ANSWERS(3x2, 3, 2);
    GL_MATRIX_ANSWERS(3x4, 3, 4);
    GL_MATRIX_ANSWERS(4x2, 4, 2);
    GL_MATRIX_ANSWERS(4x3, 4, 3);
    GL_ANSWER(GetUniformfv, get_uniform<GLfloat>);
    GL_ANSWER(GetUniformiv, get_uniform<GLint>);
    GL_ANSWER(GetUniformuiv, get_uniform<GLuint>);
}
