/**
 * @file gl_test_scenes_window.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * test scenes about the picture of OpenGL's window itself: the stencil test in it, a clearing
 * of a part of it, opaque colours in it, its size, a copy out of it, the answers to the
 * reading back of pixels, and the depth of the scene of bar-like in it. Places are in pixels
 * of the window counted from its lower left corner. 01-12-2026
 */

#include <glad/glad.h>

#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_test_scenes.h"

namespace {

/* The square from (300, 300) to (400, 400) is written into the stencil of the window as 1,
without colour. A cyan square from (250, 250) to (450, 450) is then drawn where the stencil is
1, so only the first square shows. The stencil is cleared after that, and a magenta square
drawn where the stencil is 1 shows nowhere. 01-12-2026 */
void scene_window_stencil() {
    glEnable(GL_STENCIL_TEST);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glStencilFunc(GL_ALWAYS, 1, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    gl_test_quad(300, 300, 400, 400);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    glStencilFunc(GL_EQUAL, 1, 0xFF);
    glColor3f(0, 1, 1);
    gl_test_quad(250, 250, 450, 450);
    glClear(GL_STENCIL_BUFFER_BIT);
    glColor3f(1, 0, 1);
    gl_test_quad(250, 250, 450, 450);
}

/* An orange square from (500, 300) to (700, 500), of which a clearing of colour, limited by
the scissor box to the part from (550, 350) to (650, 450), makes the middle magenta, the
colour the clearing names. 01-12-2026 */
void scene_window_clear_box() {
    glColor3f(1, 0.5f, 0);
    gl_test_quad(500, 300, 700, 500);
    glEnable(GL_SCISSOR_TEST);
    glScissor(550, 350, 100, 100);
    glClearColor(1, 0, 1, 1);
    glClear(GL_COLOR_BUFFER_BIT);
}

/* Four opaque squares of 40 at y = 600, from x = 100 on and 50 apart, in the colours
(13, 77, 201), (250, 128, 3), (128, 128, 128) and (1, 2, 3). 01-12-2026 */
void scene_window_colours() {
    const unsigned char colours[4][3] = {{13, 77, 201}, {250, 128, 3}, {128, 128, 128},
            {1, 2, 3}};
    for (int i = 0; i < 4; i++) {
        glColor3ub(colours[i][0], colours[i][1], colours[i][2]);
        gl_test_quad(100 + 50.0f * (float)i, 600, 140 + 50.0f * (float)i, 640);
    }
}

/* A white square of 50 whose upper right corner lies 10 pixels inside the upper right corner
of the window, whatever size the window has. 01-12-2026 */
void scene_window_corner() {
    int width = 0, height = 0;
    gl_window_size(&width, &height);
    glColor3f(1, 1, 1);
    gl_test_quad((float)width - 60, (float)height - 60, (float)width - 10, (float)height - 10);
}

/* A green square from (100, 500) to (164, 564) is copied out of the window into a texture by
glCopyTexSubImage2D, and the texture is drawn at (300, 500). 01-12-2026 */
void scene_window_copy() {
    glColor3f(0, 1, 0);
    gl_test_quad(100, 500, 164, 564);
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 100, 500, 64, 64);
    glEnable(GL_TEXTURE_2D);
    glColor3f(1, 1, 1);
    gl_test_quad(300, 500, 364, 564);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(1, &texture);
}

/* Two rectangles that the depth test orders against the scene of bar-like, which the window
holds from the start of the scene, colour and depth. The cyan one, from (370, 320) to
(520, 425), is drawn very near and hides the scene. The yellow one, from (570, 210) to
(790, 620), is drawn almost at the farthest depth, behind everything the scene draws, so it
shows only where the scene drew nothing, which is above the far edge of the ground.
02-12-2026 */
void scene_window_ground() {
    glEnable(GL_DEPTH_TEST);
    glColor3f(0, 1, 1);
    glTranslatef(0, 0, 0.9f);
    gl_test_quad(370, 320, 520, 425);
    glColor3f(1, 1, 0);
    glTranslatef(0, 0, -0.9f - 0.9998f);
    gl_test_quad(570, 210, 790, 620);
}

/* Draws a square of 40 at a place, green when a condition holds and red when it does not.
01-12-2026 */
void verdict(bool holds, float x, float y) {
    glColor3f(holds ? 0.0f : 1.0f, holds ? 1.0f : 0.0f, 0);
    gl_test_quad(x, y, x + 40, y + 40);
}

/* Two squares of 40 at y = 660 that are green when the layer answers the reading back of
pixels as it says it does. The first, at x = 100, stands for glReadPixels, which answers
zeros. The second, at x = 150, stands for glGetTexImage of a texture whose pixels the layer
keeps, which answers those pixels. 01-12-2026 */
void scene_window_read_back() {
    unsigned char read[4] = {9, 9, 9, 9};
    glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, read);
    verdict(read[0] == 0 && read[1] == 0 && read[2] == 0 && read[3] == 0, 100, 660);

    const unsigned char given[4] = {10, 20, 30, 40};
    unsigned char got[4] = {9, 9, 9, 9};
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, given);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, got);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(1, &texture);
    verdict(std::equal(given, given + 4, got), 150, 660);
}

} // namespace

const gl_test_scene_t GL_TEST_WINDOW_SCENES[] = {
    {"window_stencil", scene_window_stencil},
    {"window_clear_box", scene_window_clear_box},
    {"window_colours", scene_window_colours},
    {"window_corner", scene_window_corner},
    {"window_copy", scene_window_copy},
    {"window_read_back", scene_window_read_back},
    {"window_ground", scene_window_ground},
};

const int GL_TEST_WINDOW_SCENE_COUNT = std::size(GL_TEST_WINDOW_SCENES);
