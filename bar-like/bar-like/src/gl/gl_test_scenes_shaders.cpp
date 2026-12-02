/**
 * @file gl_test_scenes_shaders.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * scenes that test how draws with a shader program fit in with the rest: their depth against
 * the depth of old-style draws, drawing into a texture, a program that cannot be translated,
 * the answers the layer gives about a linked program, and text drawn the way RecoilEngine's
 * font renderer draws it. tests/gl/programs.lua and tests/gl/text.lua know where each shape
 * must appear. 01-12-2026
 */

#include <algorithm>
#include <cstring>
#include <iterator>

#include <glad/glad.h>

#include "gl_layer/gl_test_scenes.h"

namespace {

/* Draws a square given as two triangles of plain corners, in a uniform colour, with the
plain program, which must be in use. The corners lie at the depth 0. 01-12-2026 */
void plain_square(GLuint program, float x, float y, float width, float height, float r,
        float g, float b) {
    float corners[30];
    gl_test_square(corners, 0, 0, 1, 1, 1, 1);
    for (int i = 0; i < 6; i++) {
        corners[i * 5] = x + corners[i * 5] * width;
        corners[i * 5 + 1] = y + corners[i * 5 + 1] * height;
    }
    GLuint array = 0, buffer = 0;
    glGenVertexArrays(1, &array);
    glBindVertexArray(array);
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float),
            reinterpret_cast<const void *>(2 * sizeof(float)));
    glUniform4f(glGetUniformLocation(program, "tint"), r, g, b, 1);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glDeleteVertexArrays(1, &array);
    glDeleteBuffers(1, &buffer);
}

/* Draws a rectangle of fixed function at a depth, in the current colour. 01-12-2026 */
void old_square(float x, float y, float size, float z) {
    glBegin(GL_QUADS);
    glVertex3f(x, y, z);
    glVertex3f(x + size, y, z);
    glVertex3f(x + size, y + size, z);
    glVertex3f(x, y + size, z);
    glEnd();
}

/* Shapes of fixed function and of a shader program that the depth test orders against each
other. A green square at (100, 100) is drawn near and a blue one at (250, 100) far, both 100
wide, and then a red bar of the program from (50, 130) to (400, 170) at the depth between
them: it shows over the blue square and not over the green one. Then the other way round: a
red bar of the program from (450, 130) to (800, 170) comes first, and of the two squares
drawn after it, the far blue one at (500, 100) stays behind it and the near green one at
(650, 100) covers it. 01-12-2026 */
void scene_program_depth() {
    const GLuint program = gl_test_program(GL_TEST_PLAIN_VERTEX, GL_TEST_PLAIN_FRAGMENT,
            nullptr);
    glEnable(GL_DEPTH_TEST);
    glColor3f(0, 1, 0);
    old_square(100, 100, 100, 0.5f);
    glColor3f(0, 0, 1);
    old_square(250, 100, 100, -0.5f);
    gl_test_use(program);
    plain_square(program, 50, 130, 350, 40, 1, 0, 0);
    plain_square(program, 450, 130, 350, 40, 1, 0, 0);
    glUseProgram(0);
    glColor3f(0, 0, 1);
    old_square(500, 100, 100, -0.5f);
    glColor3f(0, 1, 0);
    old_square(650, 100, 100, 0.5f);
    glDeleteProgram(program);
}

const char *const SHOW_VERTEX =
        "#version 330\n"
        "layout(location = 0) in vec2 pos;\n"
        "uniform mat4 mvp;\n"
        "uniform vec4 place;\n"
        "out vec2 uv;\n"
        "void main() { uv = pos; gl_Position = mvp * vec4(place.xy + pos * place.zw, 0, 1); }\n";

const char *const SHOW_FRAGMENT =
        "#version 330\n"
        "uniform sampler2D tex;\n"
        "in vec2 uv;\n"
        "out vec4 frag;\n"
        "void main() { frag = texture(tex, uv); }\n";

/* Makes a texture of 128 by 128 pixels in a format, sampled without filtering, and a
framebuffer object that draws into it, and leaves both bound. 01-12-2026 */
void make_target(GLenum format, GLuint *texture, GLuint *framebuffer) {
    glGenTextures(1, texture);
    glBindTexture(GL_TEXTURE_2D, *texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, (GLint)format, 128, 128, 0, GL_RGBA, GL_UNSIGNED_BYTE,
            nullptr);
    glGenFramebuffers(1, framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, *framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *texture, 0);
}

/* Clears the bound framebuffer object of 128 by 128 pixels to dark blue and has the plain
program draw a yellow triangle over its lower left half, given in clip space; the viewport is
put back afterwards. 01-12-2026 */
void draw_half(GLuint array, GLuint buffer) {
    const float half[] = {-1, -1, 1, 1, 0, 1, -1, 1, 1, 0, -1, 1, 1, 1, 0};
    const float identity[] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    glViewport(0, 0, 128, 128);
    glClearColor(0, 0, 0.5f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glClearColor(0, 0, 0, 0);
    const GLuint plain = gl_test_program(GL_TEST_PLAIN_VERTEX, GL_TEST_PLAIN_FRAGMENT, nullptr);
    glBindVertexArray(array);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(half), half, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float),
            reinterpret_cast<const void *>(2 * sizeof(float)));
    glUseProgram(plain);
    glUniformMatrix4fv(glGetUniformLocation(plain, "mvp"), 1, GL_FALSE, identity);
    glUniform4f(glGetUniformLocation(plain, "tint"), 1, 1, 1, 1);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glUseProgram(0);
    glDeleteProgram(plain);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
}

/* Shows the bound texture in the window, two pixels to each of its own, by a program that
samples it, at (500, 100). 01-12-2026 */
void show_by_program(GLuint array, GLuint buffer) {
    const float unit[] = {0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1};
    const GLuint show = gl_test_program(SHOW_VERTEX, SHOW_FRAGMENT, nullptr);
    glBindVertexArray(array);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(unit), unit, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glDisableVertexAttribArray(1);
    gl_test_use(show);
    glUniform4f(glGetUniformLocation(show, "place"), 500, 100, 256, 256);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glUseProgram(0);
    glDeleteProgram(show);
}

/* A texture of 128 by 128 pixels in a given format is cleared to dark blue through a
framebuffer object, and a program draws a yellow triangle over its lower left half. The
texture is then shown twice in the window, two pixels to each of its own: at (100, 100) by a
quad of fixed function, and at (500, 100) by a program that samples it. A texture that holds
red alone keeps the red of what was drawn: none of the dark blue, and all of the yellow.
01-12-2026 */
void draw_into_target(GLenum format) {
    GLuint texture = 0, framebuffer = 0, array = 0, buffers[2];
    glGenVertexArrays(1, &array);
    glGenBuffers(2, buffers);
    make_target(format, &texture, &framebuffer);
    draw_half(array, buffers[0]);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glEnable(GL_TEXTURE_2D);
    glColor3f(1, 1, 1);
    gl_test_quad(100, 100, 356, 356);
    glDisable(GL_TEXTURE_2D);
    show_by_program(array, buffers[1]);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteVertexArrays(1, &array);
    glDeleteBuffers(2, buffers);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &texture);
}

void scene_program_target() {
    draw_into_target(GL_RGBA8);
}

void scene_program_target_red() {
    draw_into_target(GL_R8);
}

/* Makes a program of the plain vertex and fragment shaders and a shader of one more stage.
01-12-2026 */
GLuint program_with_stage(GLenum stage, const char *source) {
    const GLuint program = glCreateProgram();
    const GLenum stages[] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER, stage};
    const char *const sources[] = {GL_TEST_PLAIN_VERTEX, GL_TEST_PLAIN_FRAGMENT, source};
    for (int i = 0; i < 3; i++) {
        const GLuint shader = glCreateShader(stages[i]);
        glShaderSource(shader, 1, &sources[i], nullptr);
        glCompileShader(shader);
        glAttachShader(program, shader);
        glDeleteShader(shader);
    }
    glLinkProgram(program);
    return program;
}

/* Two programs that the translator cannot take each draw a white square of 100 pixels, at
(100, 100) and at (300, 100): one has a tessellation shader, and the fragment shader of the
other calls a function that does not exist. Both report that they linked, and neither square
appears. A program that reported no link would have fixed function draw a red square at
(500, 100) in its place. 01-12-2026 */
void scene_program_untranslated() {
    const char *const tessellation =
            "#version 400\n"
            "layout(triangles) in;\n"
            "void main() { gl_Position = gl_in[0].gl_Position; }\n";
    const char *const broken =
            "#version 330\n"
            "out vec4 frag;\n"
            "void main() { frag = no_such_function(1.0); }\n";
    const GLuint programs[2] = {
        program_with_stage(GL_TESS_EVALUATION_SHADER, tessellation),
        gl_test_program(GL_TEST_PLAIN_VERTEX, broken, nullptr),
    };
    for (int i = 0; i < 2; i++) {
        GLint linked = 0;
        glGetProgramiv(programs[i], GL_LINK_STATUS, &linked);
        if (!linked) {
            glColor3f(1, 0, 0);
            gl_test_quad(500, 100, 600, 200);
        }
        gl_test_use(programs[i]);
        plain_square(programs[i], 100 + 200 * (float)i, 100, 100, 100, 1, 1, 1);
        glUseProgram(0);
        glDeleteProgram(programs[i]);
    }
}

} // namespace

const gl_test_scene_t GL_TEST_SHADER_SCENES[] = {
    {"program_depth", scene_program_depth},
    {"program_target", scene_program_target},
    {"program_target_red", scene_program_target_red},
    {"program_untranslated", scene_program_untranslated},
};

const int GL_TEST_SHADER_SCENE_COUNT = std::size(GL_TEST_SHADER_SCENES);
