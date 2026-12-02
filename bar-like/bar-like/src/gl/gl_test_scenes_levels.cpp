/**
 * @file gl_test_scenes_levels.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * scenes that test what a match asked of pictures beyond drawing into their first level: the
 * making of the smaller levels of a texture that was drawn into, drawing into a smaller
 * level, a copy of depth between framebuffer objects, a framebuffer object of depth alone,
 * renderbuffers with several samples, points whose size follows their distance, and the
 * answers of a query and of a buffer that is filled with one value. tests/gl/levels.lua
 * knows where each shape must appear. 01-12-2026
 */

#include <cstring>

#include <glad/glad.h>

#include "gl_layer/gl_test_scenes.h"

namespace {

/* A program that shows one level of a texture in a square of the window. 01-12-2026 */
const char *const LEVEL_VERTEX =
        "#version 330\n"
        "layout(location = 0) in vec2 pos;\n"
        "uniform mat4 mvp;\n"
        "uniform vec4 place;\n"
        "out vec2 uv;\n"
        "void main() { uv = pos; gl_Position = mvp * vec4(place.xy + pos * place.zw, 0, 1); }\n";

const char *const LEVEL_FRAGMENT =
        "#version 330\n"
        "uniform sampler2D tex;\n"
        "uniform float level;\n"
        "in vec2 uv;\n"
        "out vec4 frag;\n"
        "void main() { frag = vec4(textureLod(tex, uv, level).rgb, 1.0); }\n";

/* Shows a level of the bound texture in a square of 100 pixels of the window. 01-12-2026 */
void show_level(float x, float y, float level) {
    const float square[] = {0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1};
    const GLuint program = gl_test_program(LEVEL_VERTEX, LEVEL_FRAGMENT, nullptr);
    GLuint array = 0, buffer = 0;
    glGenVertexArrays(1, &array);
    glBindVertexArray(array);
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(square), square, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    gl_test_use(program);
    glUniform4f(glGetUniformLocation(program, "place"), x, y, 100, 100);
    glUniform1f(glGetUniformLocation(program, "level"), level);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glUseProgram(0);
    glBindVertexArray(0);
    glDeleteVertexArrays(1, &array);
    glDeleteBuffers(1, &buffer);
    glDeleteProgram(program);
}

/* Makes a texture of 64 by 64 pixels whose smaller levels are read from the nearest one,
and leaves it bound. 01-12-2026 */
GLuint make_texture() {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    return texture;
}

/* Makes a framebuffer object that draws into a level of a texture, with a renderbuffer of
depth of 64 by 64 when asked to, and leaves it bound. 01-12-2026 */
GLuint make_framebuffer(GLuint texture, GLint level, GLuint *depth) {
    GLuint framebuffer = 0;
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, level);
    if (depth) {
        glGenRenderbuffers(1, depth);
        glBindRenderbuffer(GL_RENDERBUFFER, *depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, 64, 64);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                *depth);
    }
    return framebuffer;
}

/* Clears a part of the bound framebuffer of 64 by 64 to a colour. 01-12-2026 */
void clear_part(int x, int width, float r, float g, float b) {
    glEnable(GL_SCISSOR_TEST);
    glScissor(x, 0, width, 64);
    glClearColor(r, g, b, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
}

/* The texture that two scenes share, and the framebuffer object that draws into it.
01-12-2026 */
GLuint kept_texture = 0;
GLuint kept_framebuffer = 0;

/* A texture of 64 by 64 is drawn into, red on its left half and blue on its right, shown at
(100, 100), and kept. Its picture is made without smaller levels. 01-12-2026 */
void scene_levels_before() {
    kept_texture = make_texture();
    kept_framebuffer = make_framebuffer(kept_texture, 0, nullptr);
    clear_part(0, 32, 1, 0, 0);
    clear_part(32, 32, 0, 0, 1);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    show_level(100, 100, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

/* The kept texture has its smaller levels made. Its smallest level, one pixel, is shown at
(250, 100): the mean of red and blue. Its first level, shown at (400, 100), is as it was.
The right half is then drawn green and the levels are made again: the smallest level, shown
at (550, 100), is the mean of red and green. 01-12-2026 */
void scene_levels_after() {
    glBindTexture(GL_TEXTURE_2D, kept_texture);
    glGenerateMipmap(GL_TEXTURE_2D);
    show_level(250, 100, 6);
    show_level(400, 100, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, kept_framebuffer);
    clear_part(32, 32, 0, 1, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glGenerateMipmap(GL_TEXTURE_2D);
    show_level(550, 100, 6);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteFramebuffers(1, &kept_framebuffer);
    glDeleteTextures(1, &kept_texture);
}

/* A texture with two levels is cleared to red at its first level and to green at its
second, each through a framebuffer object of its own; the first level is shown at (100, 250)
and the second at (250, 250). 01-12-2026 */
void scene_level_target() {
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    const GLuint texture = make_texture();
    glTexImage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 32, 32, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    GLuint framebuffers[2];
    framebuffers[0] = make_framebuffer(texture, 0, nullptr);
    glClearColor(1, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    framebuffers[1] = make_framebuffer(texture, 1, nullptr);
    glViewport(0, 0, 32, 32);
    glClearColor(0, 1, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    show_level(100, 250, 0);
    show_level(250, 250, 1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteFramebuffers(2, framebuffers);
    glDeleteTextures(1, &texture);
}

/* Draws a rectangle over a part of the bound framebuffer of 64 by 64, given in clip space,
at a depth. 01-12-2026 */
void clip_quad(float x0, float x1, float z) {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glBegin(GL_QUADS);
    glVertex3f(x0, -1, z);
    glVertex3f(x1, -1, z);
    glVertex3f(x1, 1, z);
    glVertex3f(x0, 1, z);
    glEnd();
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

/* Two framebuffer objects of 64 by 64, each with a texture of colour and a renderbuffer of
depth. Into the first a near rectangle is drawn over its left half. Its depth is copied to
the second, which is cleared to red; a blue rectangle drawn all over the second at a middle
depth then shows only on the right half, where the copied depth is still the farthest. The
texture of the second is shown at (400, 250). 01-12-2026 */
void scene_depth_copy() {
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    GLuint textures[2], framebuffers[2], depths[2];
    glViewport(0, 0, 64, 64);
    glEnable(GL_DEPTH_TEST);
    for (int i = 0; i < 2; i++) {
        textures[i] = make_texture();
        framebuffers[i] = make_framebuffer(textures[i], 0, &depths[i]);
        glClearColor(1, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (i == 0) {
            glColor3f(1, 1, 1);
            clip_quad(-1, 0, -0.5f);
        }
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffers[0]);
    glBlitFramebuffer(0, 0, 64, 64, 0, 0, 64, 64, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    glColor3f(0, 0, 1);
    clip_quad(-1, 1, 0);
    glDisable(GL_DEPTH_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    show_level(400, 250, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteFramebuffers(2, framebuffers);
    glDeleteRenderbuffers(2, depths);
    glDeleteTextures(2, textures);
}

/* A framebuffer object that has a texture of depth and nothing else. The depth of another
framebuffer object, near on its left half, is copied into it, and a rectangle at a middle
depth is then drawn into it over its right quarter. The texture of depth is shown at
(100, 400) as a shader reads it, its depth as a grey: a quarter on the left half, the
farthest in the third quarter and a half in the last. 01-12-2026 */
void scene_depth_alone() {
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    GLuint depth = 0, framebuffers[2], other_depth = 0;
    glViewport(0, 0, 64, 64);
    glEnable(GL_DEPTH_TEST);
    const GLuint colour = make_texture();
    framebuffers[0] = make_framebuffer(colour, 0, &other_depth);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    clip_quad(-1, 0, -0.5f);

    glGenTextures(1, &depth);
    glBindTexture(GL_TEXTURE_2D, depth);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, 64, 64, 0, GL_DEPTH_COMPONENT,
            GL_UNSIGNED_INT, nullptr);
    glGenFramebuffers(1, &framebuffers[1]);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffers[1]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
    glDrawBuffer(GL_NONE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffers[0]);
    glBlitFramebuffer(0, 0, 64, 64, 0, 0, 64, 64, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    clip_quad(0.5f, 1, 0);
    glDisable(GL_DEPTH_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    show_level(100, 400, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteFramebuffers(2, framebuffers);
    glDeleteRenderbuffers(1, &other_depth);
    glDeleteTextures(1, &depth);
    glDeleteTextures(1, &colour);
}

/* A framebuffer object whose colour and whose depth and stencil are renderbuffers with two
samples for a pixel, as the game's second interface system makes one. It is cleared to dark
blue, a yellow rectangle is drawn over its left half, and its colour is copied into the
window at (550, 250), 64 pixels wide and high. 01-12-2026 */
void scene_samples() {
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    GLuint framebuffer = 0, buffers[2];
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glGenRenderbuffers(2, buffers);
    glBindRenderbuffer(GL_RENDERBUFFER, buffers[0]);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 2, GL_RGBA8, 64, 64);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, buffers[0]);
    glBindRenderbuffer(GL_RENDERBUFFER, buffers[1]);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 2, GL_DEPTH24_STENCIL8, 64, 64);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
            buffers[1]);
    glViewport(0, 0, 64, 64);
    glClearColor(0, 0, 0.5f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glColor3f(1, 1, 0);
    clip_quad(-1, 0, 0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glBlitFramebuffer(0, 0, 64, 64, 550, 250, 614, 314, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteRenderbuffers(2, buffers);
}

/* Two white points of the size 40 at y = 450. The first, at x = 150, is drawn as it is. The
second, at x = 300, is drawn with a size that follows the distance by a constant of 4, which
halves it. 01-12-2026 */
void scene_points() {
    const GLfloat follows[] = {4, 0, 0};
    const GLfloat keeps[] = {1, 0, 0};
    glPointSize(40);
    glColor3f(1, 1, 1);
    glBegin(GL_POINTS);
    glVertex2f(150, 450);
    glEnd();
    glPointParameterfv(GL_POINT_DISTANCE_ATTENUATION, follows);
    glBegin(GL_POINTS);
    glVertex2f(300, 450);
    glEnd();
    glPointParameterfv(GL_POINT_DISTANCE_ATTENUATION, keeps);
}

/* Answers whether a query of samples tells of a draw made while it ran, and of none when
nothing was drawn. 01-12-2026 */
bool query_answers() {
    GLuint queries[2], drawn = 0, empty = 1;
    glGenQueries(2, queries);
    glBeginQuery(GL_SAMPLES_PASSED, queries[0]);
    glColor3f(0, 0, 1);
    gl_test_quad(400, 400, 420, 420);
    glEndQuery(GL_SAMPLES_PASSED);
    glBeginQuery(GL_SAMPLES_PASSED, queries[1]);
    glEndQuery(GL_SAMPLES_PASSED);
    glGetQueryObjectuiv(queries[0], GL_QUERY_RESULT, &drawn);
    glGetQueryObjectuiv(queries[1], GL_QUERY_RESULT, &empty);
    glDeleteQueries(2, queries);
    return drawn > 0 && empty == 0;
}

/* Answers whether a buffer that is filled with one byte holds it everywhere. 01-12-2026 */
bool fill_answers() {
    const unsigned char value = 7;
    unsigned char held[16] = {};
    GLuint buffer = 0;
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(held), nullptr, GL_DYNAMIC_DRAW);
    glClearBufferData(GL_ARRAY_BUFFER, GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, &value);
    glGetBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(held), held);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDeleteBuffers(1, &buffer);
    for (unsigned char byte : held) {
        if (byte != value)
            return false;
    }
    return true;
}

/* Two squares of 50 at y = 400 that are green when an answer of the layer is right and red
when it is wrong: at x = 500 for the query of samples, at x = 600 for the filled buffer.
01-12-2026 */
void scene_state_answers() {
    const bool right[2] = {query_answers(), fill_answers()};
    for (int i = 0; i < 2; i++) {
        glColor3f(right[i] ? 0 : 1, right[i] ? 1 : 0, 0);
        gl_test_quad(500 + 100 * i, 400, 550 + 100 * i, 450);
    }
}

} // namespace

const gl_test_scene_t GL_TEST_LEVEL_SCENES[] = {
    {"levels_before", scene_levels_before},
    {"levels_after", scene_levels_after},
    {"level_target", scene_level_target},
    {"depth_copy", scene_depth_copy},
    {"depth_alone", scene_depth_alone},
    {"samples", scene_samples},
    {"points", scene_points},
    {"state_answers", scene_state_answers},
};

const int GL_TEST_LEVEL_SCENE_COUNT = 8;
