/**
 * @file gl_test_scenes_geometry.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * scenes that draw with a program that has a geometry stage, the way the game draws its
 * marks at units: every vertex is a point that the geometry stage turns into a square.
 * Places are in pixels of the window counted from its lower left corner, and
 * tests/gl/geometry.lua knows where each square must appear. 01-12-2026
 */

#include <cstddef>
#include <iterator>

#include <glad/glad.h>

#include "gl_layer/gl_test_scenes.h"

namespace {

const char *const POINT_VERTEX =
        "#version 330\n"
        "layout(location = 0) in vec3 centre;\n"
        "layout(location = 1) in vec4 colour;\n"
        "layout(location = 2) in float half_side;\n"
        "out DataVS {\n"
        "    vec4 v_colour;\n"
        "    float v_half;\n"
        "};\n"
        "void main() { v_colour = colour; v_half = half_side; gl_Position = vec4(centre, 1.0); }\n";

/* The geometry stage reads the uniform matrix and a uniform of its own, and hands the colour
on in a block with another name than the one it reads. 01-12-2026 */
const char *const SQUARE_GEOMETRY =
        "#version 330\n"
        "layout(points) in;\n"
        "layout(triangle_strip, max_vertices = 4) out;\n"
        "uniform mat4 mvp;\n"
        "uniform float grow = 1.0;\n"
        "in DataVS {\n"
        "    vec4 v_colour;\n"
        "    float v_half;\n"
        "} dataIn[];\n"
        "out DataGS {\n"
        "    vec4 g_colour;\n"
        "};\n"
        "void corner(float x, float y) {\n"
        "    vec4 at = gl_in[0].gl_Position;\n"
        "    at.xy += vec2(x, y) * dataIn[0].v_half * grow;\n"
        "    gl_Position = mvp * at;\n"
        "    g_colour = dataIn[0].v_colour;\n"
        "    EmitVertex();\n"
        "}\n"
        "void main() {\n"
        "    corner(-1.0, -1.0);\n"
        "    corner(1.0, -1.0);\n"
        "    corner(-1.0, 1.0);\n"
        "    corner(1.0, 1.0);\n"
        "    EndPrimitive();\n"
        "}\n";

const char *const SQUARE_FRAGMENT =
        "#version 330\n"
        "in DataGS {\n"
        "    vec4 g_colour;\n"
        "};\n"
        "out vec4 frag;\n"
        "void main() { frag = g_colour; }\n";

/* The same three stages with the values handed on one by one instead of in blocks; what the
geometry stage reads is then an array without a length for each value. 01-12-2026 */
const char *const LOOSE_VERTEX =
        "#version 330\n"
        "layout(location = 0) in vec3 centre;\n"
        "layout(location = 1) in vec4 colour;\n"
        "layout(location = 2) in float half_side;\n"
        "out vec4 v_colour;\n"
        "out float v_half;\n"
        "void main() { v_colour = colour; v_half = half_side; gl_Position = vec4(centre, 1.0); }\n";

const char *const LOOSE_GEOMETRY =
        "#version 330\n"
        "layout(points) in;\n"
        "layout(triangle_strip, max_vertices = 4) out;\n"
        "uniform mat4 mvp;\n"
        "in vec4 v_colour[];\n"
        "in float v_half[];\n"
        "out vec4 g_colour;\n"
        "void main() {\n"
        "    for (int i = 0; i < 4; i++) {\n"
        "        vec4 at = gl_in[0].gl_Position;\n"
        "        at.xy += vec2(i % 2 == 0 ? -1.0 : 1.0, i < 2 ? -1.0 : 1.0) * v_half[0];\n"
        "        gl_Position = mvp * at;\n"
        "        g_colour = v_colour[0];\n"
        "        EmitVertex();\n"
        "    }\n"
        "    EndPrimitive();\n"
        "}\n";

const char *const LOOSE_FRAGMENT =
        "#version 330\n"
        "in vec4 g_colour;\n"
        "out vec4 frag;\n"
        "void main() { frag = g_colour; }\n";

/* A point as the scenes give it: where the square has its middle, its colour, and half the
length of its side. 01-12-2026 */
struct point_t {
    float centre[3];
    float colour[4];
    float half_side;
};

/* Makes a vertex array of points and leaves it bound. 01-12-2026 */
GLuint point_array(const point_t *points, int count, GLuint *buffer) {
    GLuint array = 0;
    glGenVertexArrays(1, &array);
    glBindVertexArray(array);
    glGenBuffers(1, buffer);
    glBindBuffer(GL_ARRAY_BUFFER, *buffer);
    glBufferData(GL_ARRAY_BUFFER, count * (GLsizeiptr)sizeof(point_t), points, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(point_t), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(point_t),
            reinterpret_cast<const void *>(offsetof(point_t, colour)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(point_t),
            reinterpret_cast<const void *>(offsetof(point_t, half_side)));
    return array;
}

/* Three points become three squares: a red one of 60 pixels around (130, 130), a green one
of 100 pixels around (300, 150), and a blue one of 40 pixels around (450, 120). A second draw
of the first point alone, with the uniform of the geometry stage set to a half, puts a
yellow square of 30 pixels around (130, 300). 01-12-2026 */
void scene_geometry_squares() {
    const point_t points[] = {
        {{130, 130, 0}, {1, 0, 0, 1}, 30},
        {{300, 150, 0}, {0, 1, 0, 1}, 50},
        {{450, 120, 0}, {0, 0, 1, 1}, 20},
        {{130, 300, 0}, {1, 1, 0, 1}, 30},
    };
    GLuint buffer = 0;
    const GLuint array = point_array(points, 4, &buffer);
    const GLuint program = gl_test_program(POINT_VERTEX, SQUARE_FRAGMENT, SQUARE_GEOMETRY);
    gl_test_use(program);
    glDrawArrays(GL_POINTS, 0, 3);
    glUniform1f(glGetUniformLocation(program, "grow"), 0.5f);
    glDrawArrays(GL_POINTS, 3, 1);
    glUseProgram(0);
    glBindVertexArray(0);
    glDeleteVertexArrays(1, &array);
    glDeleteBuffers(1, &buffer);
    glDeleteProgram(program);
}

/* A white rectangle of fixed function lies at the depth 0 from (100, 400) to (500, 500).
With the depth test on, two squares of 60 pixels come out of a geometry stage, of the
program that hands its values on one by one: a red one around (200, 450), nearer than the
rectangle, which shows, and a green one around (400, 450), farther away, which the rectangle
hides. 01-12-2026 */
void scene_geometry_depth() {
    const point_t points[] = {
        {{200, 450, 0.5f}, {1, 0, 0, 1}, 30},
        {{400, 450, -0.5f}, {0, 1, 0, 1}, 30},
    };
    glEnable(GL_DEPTH_TEST);
    glColor3f(1, 1, 1);
    gl_test_quad(100, 400, 500, 500);
    GLuint buffer = 0;
    const GLuint array = point_array(points, 2, &buffer);
    const GLuint program = gl_test_program(LOOSE_VERTEX, LOOSE_FRAGMENT, LOOSE_GEOMETRY);
    gl_test_use(program);
    glDrawArrays(GL_POINTS, 0, 2);
    glUseProgram(0);
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(0);
    glDeleteVertexArrays(1, &array);
    glDeleteBuffers(1, &buffer);
    glDeleteProgram(program);
}

} // namespace

const gl_test_scene_t GL_TEST_GEOMETRY_SCENES[] = {
    {"geometry_squares", scene_geometry_squares},
    {"geometry_depth", scene_geometry_depth},
};

const int GL_TEST_GEOMETRY_SCENE_COUNT = std::size(GL_TEST_GEOMETRY_SCENES);
