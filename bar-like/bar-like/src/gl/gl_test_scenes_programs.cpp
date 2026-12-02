/**
 * @file gl_test_scenes_programs.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * scenes that draw with a shader program from vertex buffers: a triangle with a uniform colour
 * and a uniform matrix, draws with indices and with a base vertex, draws whose numbers lie in a
 * buffer, primitives the renderer has to cut up, draws with instances, and a draw kept in a
 * display list. Every scene draws in
 * pixels of the window, counted from its lower left corner, and tests/gl/programs.lua knows
 * where each shape must appear. 01-12-2026
 */

#include <algorithm>
#include <cstring>

#include <glad/glad.h>

#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_test_scenes.h"

const char *const GL_TEST_PLAIN_VERTEX =
        "#version 330\n"
        "layout(location = 0) in vec2 pos;\n"
        "layout(location = 1) in vec3 col;\n"
        "uniform mat4 mvp;\n"
        "out vec3 vcol;\n"
        "void main() { vcol = col; gl_Position = mvp * vec4(pos, 0.0, 1.0); }\n";

const char *const GL_TEST_PLAIN_FRAGMENT =
        "#version 330\n"
        "in vec3 vcol;\n"
        "uniform vec4 tint;\n"
        "out vec4 frag;\n"
        "void main() { frag = vec4(vcol, 1.0) * tint; }\n";

unsigned gl_test_program(const char *vertex, const char *fragment, const char *geometry) {
    const GLuint program = glCreateProgram();
    const GLenum stages[] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER, GL_GEOMETRY_SHADER};
    const char *const sources[] = {vertex, fragment, geometry};
    for (int i = 0; i < 3; i++) {
        if (!sources[i])
            continue;
        const GLuint shader = glCreateShader(stages[i]);
        glShaderSource(shader, 1, &sources[i], nullptr);
        glCompileShader(shader);
        glAttachShader(program, shader);
        glDeleteShader(shader);
    }
    glLinkProgram(program);
    return program;
}

void gl_test_use(unsigned program) {
    float projection[16], modelview[16];
    glGetFloatv(GL_PROJECTION_MATRIX, projection);
    glGetFloatv(GL_MODELVIEW_MATRIX, modelview);
    gl_matrix_t p, m;
    std::copy(projection, projection + 16, p.begin());
    std::copy(modelview, modelview + 16, m.begin());
    glUseProgram(program);
    glUniformMatrix4fv(glGetUniformLocation(program, "mvp"), 1, GL_FALSE,
            gl_matrix_multiply(p, m).data());
}

void gl_test_square(float *out, float x, float y, float size, float r, float g, float b) {
    const float corners[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 6; i++) {
        const float corner[5] = {x + corners[i][0] * size, y + corners[i][1] * size, r, g, b};
        std::copy(corner, corner + 5, out + i * 5);
    }
}

namespace {

/* Makes a vertex array that reads corners of five floats, a place and a colour, from a new
buffer with the given bytes, and leaves both bound. 01-12-2026 */
GLuint plain_array(const void *data, size_t bytes, GLuint *buffer) {
    GLuint array = 0;
    glGenVertexArrays(1, &array);
    glBindVertexArray(array);
    glGenBuffers(1, buffer);
    glBindBuffer(GL_ARRAY_BUFFER, *buffer);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)bytes, data, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float),
            reinterpret_cast<const void *>(2 * sizeof(float)));
    return array;
}

void drop(GLuint program, GLuint array, GLuint *buffers, int count) {
    glUseProgram(0);
    glBindVertexArray(0);
    glDeleteVertexArrays(1, &array);
    glDeleteBuffers(count, buffers);
    glDeleteProgram(program);
}

/* Two triangles from one buffer, each with its right angle at its first corner and legs of
200 pixels: one at (100, 100) whose corners are yellow, one at (400, 100) whose corners are
cyan. The uniform colour halves the green of both. 01-12-2026 */
void scene_program_triangle() {
    const float corners[] = {
        100, 100, 1, 1, 0, 300, 100, 1, 1, 0, 100, 300, 1, 1, 0,
        400, 100, 0, 1, 1, 600, 100, 0, 1, 1, 400, 300, 0, 1, 1,
    };
    GLuint buffer = 0;
    const GLuint array = plain_array(corners, sizeof(corners), &buffer);
    const GLuint program = gl_test_program(GL_TEST_PLAIN_VERTEX, GL_TEST_PLAIN_FRAGMENT,
            nullptr);
    gl_test_use(program);
    glUniform4f(glGetUniformLocation(program, "tint"), 1, 0.5f, 1, 1);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    drop(program, array, &buffer, 1);
}

/* Writes the four corners of a square, counter-clockwise from the lower left. 01-12-2026 */
void quad_corners(float *out, float x, float y, float size, float r, float g, float b) {
    const float corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 4; i++) {
        const float corner[5] = {x + corners[i][0] * size, y + corners[i][1] * size, r, g, b};
        std::copy(corner, corner + 5, out + i * 5);
    }
}

/* Four squares of four corners each lie in one buffer. The first, magenta at (700, 100) and
200 wide, is drawn with indices of two bytes. The second, green at (950, 100), is drawn with
the same indices and a base vertex of 4. The third, yellow at (100, 400) and 100 wide, is
drawn as GL_QUADS without indices, from the corner 8 on. The fourth is drawn as a line loop,
white, around the square from (300.5, 400.5) to (400.5, 500.5), with indices of one byte.
01-12-2026 */
void scene_program_indexed() {
    float corners[16 * 5];
    quad_corners(corners, 700, 100, 200, 1, 0, 1);
    quad_corners(corners + 20, 950, 100, 200, 0, 1, 0);
    quad_corners(corners + 40, 100, 400, 100, 1, 1, 0);
    quad_corners(corners + 60, 300.5f, 400.5f, 100, 1, 1, 1);
    const GLushort indices[] = {0, 1, 2, 0, 2, 3};
    const GLubyte loop[] = {12, 13, 14, 15};
    GLuint buffers[3] = {};
    const GLuint array = plain_array(corners, sizeof(corners), &buffers[0]);
    glGenBuffers(2, buffers + 1);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    const GLuint program = gl_test_program(GL_TEST_PLAIN_VERTEX, GL_TEST_PLAIN_FRAGMENT,
            nullptr);
    gl_test_use(program);
    glUniform4f(glGetUniformLocation(program, "tint"), 1, 1, 1, 1);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, nullptr);
    glDrawElementsBaseVertex(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, nullptr, 4);
    glDrawArrays(GL_QUADS, 8, 4);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers[2]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(loop), loop, GL_STATIC_DRAW);
    glDrawElements(GL_LINE_LOOP, 4, GL_UNSIGNED_BYTE, nullptr);
    drop(program, array, buffers, 3);
}

/* The numbers of one draw with indices as a buffer of indirect draws holds them.
01-12-2026 */
struct indirect_t {
    GLuint count, instances, first_index, base_vertex, base_instance;
};

/* Two squares of 200 pixels drawn by one call whose draws lie in a buffer: both use the same
six indices, the first, magenta, at (100, 100), and the second, green, at (400, 100), through
a base vertex of 4. 01-12-2026 */
void scene_program_indirect() {
    float corners[8 * 5];
    quad_corners(corners, 100, 100, 200, 1, 0, 1);
    quad_corners(corners + 20, 400, 100, 200, 0, 1, 0);
    const GLuint indices[] = {0, 1, 2, 0, 2, 3};
    const indirect_t draws[] = {{6, 1, 0, 0, 0}, {6, 1, 0, 4, 0}};
    GLuint buffers[3] = {};
    const GLuint array = plain_array(corners, sizeof(corners), &buffers[0]);
    glGenBuffers(2, buffers + 1);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, buffers[2]);
    glBufferData(GL_DRAW_INDIRECT_BUFFER, sizeof(draws), draws, GL_STATIC_DRAW);
    const GLuint program = gl_test_program(GL_TEST_PLAIN_VERTEX, GL_TEST_PLAIN_FRAGMENT,
            nullptr);
    gl_test_use(program);
    glUniform4f(glGetUniformLocation(program, "tint"), 1, 1, 1, 1);
    glMultiDrawElementsIndirect(GL_TRIANGLES, GL_UNSIGNED_INT, nullptr, 2, 0);
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
    drop(program, array, buffers, 3);
}

const char *const INSTANCE_VERTEX =
        "#version 330\n"
        "layout(location = 0) in vec2 pos;\n"
        "layout(location = 2) in vec2 offset;\n"
        "layout(location = 3) in vec4 shade;\n"
        "uniform mat4 mvp;\n"
        "uniform float push;\n"
        "out vec3 vcol;\n"
        "void main() {\n"
        "    vcol = shade.rgb;\n"
        "    vec2 moved = pos + offset + vec2(push, 60.0 * float(gl_InstanceID));\n"
        "    gl_Position = mvp * vec4(moved, 0.0, 1.0);\n"
        "}\n";

/* What one instance of the instanced scene is given: where it lies and its colour, as bytes.
01-12-2026 */
struct instance_t {
    float x, y;
    unsigned char colour[4];
};

/* A square of 50 pixels, given as a strip of four corners, is drawn three times in one
draw. Each instance takes its place and its colour from a second buffer, one entry for each
instance, and is lifted by 60 pixels times its number: red at (100, 400), green at
(200, 460), blue at (300, 520). A second draw of one instance begins at the third entry and
is pushed 300 pixels to the right: it is blue, at (600, 400), and not lifted, because its
number is 0. 01-12-2026 */
void scene_program_instanced() {
    const float strip[] = {0, 0, 50, 0, 0, 50, 50, 50};
    const instance_t instances[] = {{100, 400, {255, 0, 0, 255}}, {200, 400, {0, 255, 0, 255}},
            {300, 400, {0, 0, 255, 255}}};
    GLuint array = 0, buffers[2] = {};
    glGenVertexArrays(1, &array);
    glBindVertexArray(array);
    glGenBuffers(2, buffers);
    glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
    glBufferData(GL_ARRAY_BUFFER, sizeof(strip), strip, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, buffers[1]);
    glBufferData(GL_ARRAY_BUFFER, sizeof(instances), instances, GL_STATIC_DRAW);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(instance_t), nullptr);
    glVertexAttribDivisor(2, 1);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(instance_t),
            reinterpret_cast<const void *>(offsetof(instance_t, colour)));
    glVertexAttribDivisor(3, 1);
    const GLuint program = gl_test_program(INSTANCE_VERTEX, GL_TEST_PLAIN_FRAGMENT, nullptr);
    gl_test_use(program);
    glUniform4f(glGetUniformLocation(program, "tint"), 1, 1, 1, 1);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, 3);
    glUniform1f(glGetUniformLocation(program, "push"), 300);
    glDrawArraysInstancedBaseInstance(GL_TRIANGLE_STRIP, 0, 4, 1, 2);
    drop(program, array, buffers, 2);
}

/* Six squares of 60 pixels in a row at y = 100, from x = 100 on, 100 apart, all drawn from
one program whose uniform colour changes before each draw, and from buffers that are written
again between the draws: given whole, written in part, given whole again, written through a
mapping, and, for the last two, a second buffer that stays mapped while it is drawn from.
Every corner is white, so each square shows the uniform colour of its own draw: red, green,
blue, yellow, cyan, magenta. 01-12-2026 */
void scene_program_versions() {
    const float tints[6][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 0}, {0, 1, 1}, {1, 0, 1}};
    float corners[30];
    const GLsizeiptr bytes = sizeof(corners);
    GLuint buffers[2] = {};
    gl_test_square(corners, 100, 100, 60, 1, 1, 1);
    const GLuint array = plain_array(corners, sizeof(corners), &buffers[0]);
    const GLuint program = gl_test_program(GL_TEST_PLAIN_VERTEX, GL_TEST_PLAIN_FRAGMENT,
            nullptr);
    gl_test_use(program);
    const GLint tint = glGetUniformLocation(program, "tint");
    const auto draw = [&](int number) {
        glUniform4f(tint, tints[number][0], tints[number][1], tints[number][2], 1);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    };
    draw(0);
    gl_test_square(corners, 200, 100, 60, 1, 1, 1);
    glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, corners);
    draw(1);
    gl_test_square(corners, 300, 100, 60, 1, 1, 1);
    glBufferData(GL_ARRAY_BUFFER, bytes, corners, GL_STREAM_DRAW);
    draw(2);
    gl_test_square(corners, 400, 100, 60, 1, 1, 1);
    memcpy(glMapBufferRange(GL_ARRAY_BUFFER, 0, bytes, GL_MAP_WRITE_BIT), corners, bytes);
    glUnmapBuffer(GL_ARRAY_BUFFER);
    draw(3);

    glGenBuffers(1, &buffers[1]);
    glBindBuffer(GL_ARRAY_BUFFER, buffers[1]);
    glBufferStorage(GL_ARRAY_BUFFER, bytes, nullptr, GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float),
            reinterpret_cast<const void *>(2 * sizeof(float)));
    void *mapped = glMapBufferRange(GL_ARRAY_BUFFER, 0, bytes,
            GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_FLUSH_EXPLICIT_BIT);
    gl_test_square(corners, 500, 100, 60, 1, 1, 1);
    memcpy(mapped, corners, bytes);
    glFlushMappedBufferRange(GL_ARRAY_BUFFER, 0, bytes);
    draw(4);
    gl_test_square(corners, 600, 100, 60, 1, 1, 1);
    memcpy(mapped, corners, bytes);
    draw(5);
    glUnmapBuffer(GL_ARRAY_BUFFER);
    drop(program, array, buffers, 2);
}

/* A display list that holds a draw with indices from buffers, as RecoilEngine's text is drawn
when a game writes it into a list. The list is made while the buffer holds a green square of
100 at (100, 400); making it draws nothing. The buffer is then given a red square at
(700, 400) instead, and no vertex array is bound, and the list is called twice: as it is, and
moved 200 to the right with a colour that halves its green. A green square shows at
(100, 400) and a darker one at (300, 400), and nothing red shows. 01-12-2026 */
void scene_program_listed() {
    const GLushort indices[] = {0, 1, 2, 0, 2, 3};
    float corners[20];
    quad_corners(corners, 100, 400, 100, 0, 1, 0);
    GLuint buffers[2] = {0, 0};
    const GLuint array = plain_array(corners, sizeof(corners), &buffers[0]);
    glGenBuffers(1, &buffers[1]);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    const GLuint program = gl_test_program(GL_TEST_PLAIN_VERTEX, GL_TEST_PLAIN_FRAGMENT,
            nullptr);
    const GLuint list = glGenLists(1);
    glNewList(list, GL_COMPILE);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, nullptr);
    glEndList();

    quad_corners(corners, 700, 400, 100, 1, 0, 0);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(corners), corners);
    glBindVertexArray(0);
    gl_test_use(program);
    glUniform4f(glGetUniformLocation(program, "tint"), 1, 1, 1, 1);
    glCallList(list);
    glTranslatef(200, 0, 0);
    gl_test_use(program);
    glUniform4f(glGetUniformLocation(program, "tint"), 1, 0.5f, 1, 1);
    glCallList(list);
    glDeleteLists(list, 1);
    drop(program, array, buffers, 2);
}

} // namespace

const gl_test_scene_t GL_TEST_PROGRAM_SCENES[] = {
    {"program_triangle", scene_program_triangle},
    {"program_indexed", scene_program_indexed},
    {"program_indirect", scene_program_indirect},
    {"program_instanced", scene_program_instanced},
    {"program_versions", scene_program_versions},
    {"program_listed", scene_program_listed},
};

const int GL_TEST_PROGRAM_SCENE_COUNT = std::size(GL_TEST_PROGRAM_SCENES);
