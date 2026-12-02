/**
 * @file gl_test_scenes_targets.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * test scenes that draw into textures through framebuffer objects, the way the game draws its
 * panels: each scene makes a small texture, draws into it, and then draws the texture into the
 * window, where a test of tests/gl/ reads its pixels. Places are in pixels counted from the
 * lower left corner, of the texture while it is drawn into and of the window otherwise.
 * 01-12-2026
 */

#include <glad/glad.h>

#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_test_scenes.h"

namespace {

/* A texture that is drawn into, with the framebuffer object it is attached to and the
renderbuffer that gives it depth or stencil, which is 0 for a target without one.
01-12-2026 */
struct target_t {
    GLuint texture = 0;
    GLuint framebuffer = 0;
    GLuint renderbuffer = 0;
    int width = 0;
    int height = 0;
};

/* Makes a texture without pixels, sampled without filtering, and leaves it bound.
01-12-2026 */
GLuint empty_texture(int width, int height) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
            nullptr);
    return texture;
}

/* Attaches a texture to a new framebuffer object, with a renderbuffer of the given format at
the given attachment when the format is not 0. The window's framebuffer is bound afterwards.
01-12-2026 */
target_t attach(GLuint texture, int width, int height, GLenum format, GLenum point) {
    target_t target = {texture, 0, 0, width, height};
    glGenFramebuffers(1, &target.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    if (format != 0) {
        glGenRenderbuffers(1, &target.renderbuffer);
        glBindRenderbuffer(GL_RENDERBUFFER, target.renderbuffer);
        glRenderbufferStorage(GL_RENDERBUFFER, format, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, point, GL_RENDERBUFFER, target.renderbuffer);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    return target;
}

target_t make_target(int width, int height) {
    return attach(empty_texture(width, height), width, height, 0, 0);
}

/* Aims the drawing at a target, with a viewport and matrices under which a position is a
pixel of its texture. 01-12-2026 */
void begin_target(const target_t &target) {
    glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
    glPushAttrib(GL_VIEWPORT_BIT);
    glViewport(0, 0, target.width, target.height);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, target.width, 0, target.height, -1, 1);
    glMatrixMode(GL_MODELVIEW);
}

/* Aims the drawing at the window again, as it was before begin_target. 01-12-2026 */
void end_target() {
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

/* Draws the texture of a target into the window, in white, with its lower left corner at a
place and one pixel of the texture on `scale` pixels of the window. 01-12-2026 */
void show(const target_t &target, float x, float y, float scale = 1) {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, target.texture);
    glColor3f(1, 1, 1);
    gl_test_quad(x, y, x + (float)target.width * scale, y + (float)target.height * scale);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}

void free_target(target_t *target) {
    glDeleteFramebuffers(1, &target->framebuffer);
    glDeleteTextures(1, &target->texture);
    if (target->renderbuffer != 0)
        glDeleteRenderbuffers(1, &target->renderbuffer);
    *target = target_t();
}

void clear_to(float r, float g, float b, float a) {
    glClearColor(r, g, b, a);
    glClear(GL_COLOR_BUFFER_BIT);
}

/* A texture of 256 by 128, cleared to a dark blue (0, 0, 128), with a yellow square from
(32, 32) to (96, 96) and a red one in its upper right corner, from (224, 96) to (256, 128).
It is shown at (100, 100), and the texture and its framebuffer are deleted before the frame
ends. 01-12-2026 */
void scene_target_shape() {
    target_t target = make_target(256, 128);
    begin_target(target);
    clear_to(0, 0, 128 / 255.0f, 1);
    glColor3f(1, 1, 0);
    gl_test_quad(32, 32, 96, 96);
    glColor3f(1, 0, 0);
    gl_test_quad(224, 96, 256, 128);
    end_target();
    show(target, 100, 100);
    free_target(&target);
}

/* The texture that four scenes share, which stays between frames. 01-12-2026 */
target_t kept;

/* A texture of 64 by 64 is made, cleared to opaque black, shown at (400, 100) and kept.
01-12-2026 */
void scene_target_keep_draw() {
    kept = make_target(64, 64);
    begin_target(kept);
    clear_to(0, 0, 0, 1);
    end_target();
    show(kept, 400, 100);
}

/* A grey of a quarter (64) is added once over all of the kept texture, which is not cleared
here, and the texture is shown at (400, 100). 01-12-2026 */
void scene_target_keep_add() {
    begin_target(kept);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glColor4f(64 / 255.0f, 64 / 255.0f, 64 / 255.0f, 0);
    gl_test_quad(0, 0, 64, 64);
    glDisable(GL_BLEND);
    end_target();
    show(kept, 400, 100);
}

/* The kept texture is shown again at (400, 100), and nothing is drawn into it. 01-12-2026 */
void scene_target_keep_show() {
    show(kept, 400, 100);
}

void scene_target_keep_free() {
    free_target(&kept);
}

/* A texture of 128 by 128, cleared to see-through black, with an opaque green square from
(32, 32) to (96, 96). It is shown at (600, 100), blended by its alpha. 01-12-2026 */
void scene_target_see_through() {
    target_t target = make_target(128, 128);
    begin_target(target);
    clear_to(0, 0, 0, 0);
    glColor3f(0, 1, 0);
    gl_test_quad(32, 32, 96, 96);
    end_target();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    show(target, 600, 100);
    free_target(&target);
}

/* Draws, with the depth test on, a green rectangle from (0, 0) to (80, 128) near and then a
blue one from (48, 0) to (128, 128) farther away, into a target cleared to black.
01-12-2026 */
void draw_near_then_far(const target_t &target) {
    begin_target(target);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glColor3f(0, 1, 0);
    glBegin(GL_QUADS);
    glVertex3f(0, 0, 0.5f); glVertex3f(80, 0, 0.5f);
    glVertex3f(80, 128, 0.5f); glVertex3f(0, 128, 0.5f);
    glEnd();
    glColor3f(0, 0, 1);
    glBegin(GL_QUADS);
    glVertex3f(48, 0, -0.5f); glVertex3f(128, 0, -0.5f);
    glVertex3f(128, 128, -0.5f); glVertex3f(48, 128, -0.5f);
    glEnd();
    glDisable(GL_DEPTH_TEST);
    end_target();
}

/* Two textures of 128 by 128 get the same two rectangles with the depth test on. The first,
shown at (800, 100), has a renderbuffer of depth, so the near green one stays where the two
overlap. The second, shown at (950, 100), has no depth, so the blue one, drawn later, lies
over the green. 01-12-2026 */
void scene_target_depth() {
    target_t with_depth = attach(empty_texture(128, 128), 128, 128, GL_DEPTH_COMPONENT24,
            GL_DEPTH_ATTACHMENT);
    target_t without = make_target(128, 128);
    draw_near_then_far(with_depth);
    draw_near_then_far(without);
    show(with_depth, 800, 100);
    show(without, 950, 100);
    free_target(&with_depth);
    free_target(&without);
}

/* A texture of 128 by 128 with a renderbuffer of depth and stencil. The square from (32, 32)
to (96, 96) is written into the stencil as 1 without colour; then red is drawn over the whole
texture where the stencil is 1, and blue where it is not. It is shown at (100, 300).
01-12-2026 */
void scene_target_stencil() {
    target_t target = attach(empty_texture(128, 128), 128, 128, GL_DEPTH24_STENCIL8,
            GL_DEPTH_STENCIL_ATTACHMENT);
    begin_target(target);
    glClearColor(0, 0, 0, 1);
    glClearStencil(0);
    glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glEnable(GL_STENCIL_TEST);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glStencilFunc(GL_ALWAYS, 1, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    gl_test_quad(32, 32, 96, 96);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    glStencilFunc(GL_EQUAL, 1, 0xFF);
    glColor3f(1, 0, 0);
    gl_test_quad(0, 0, 128, 128);
    glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
    glColor3f(0, 0, 1);
    gl_test_quad(0, 0, 128, 128);
    glDisable(GL_STENCIL_TEST);
    end_target();
    show(target, 100, 300);
    free_target(&target);
}

/* A texture of 128 by 128 with a renderbuffer of depth and stencil, cleared to blue. A
clearing to white under a colour mask that lets red and alpha through turns it magenta. The
square from (32, 32) to (96, 96) gets the stencil 3, and a clearing of the stencil to 0 under
a stencil mask of 1 leaves 2 there. Yellow is then drawn where the stencil is 2, which is the
square, and cyan where it is 3, which is nowhere. It is shown at (300, 300). 01-12-2026 */
void scene_target_masked_clear() {
    target_t target = attach(empty_texture(128, 128), 128, 128, GL_DEPTH24_STENCIL8,
            GL_DEPTH_STENCIL_ATTACHMENT);
    begin_target(target);
    glClearColor(0, 0, 1, 1);
    glClearStencil(0);
    glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glColorMask(GL_TRUE, GL_FALSE, GL_FALSE, GL_TRUE);
    clear_to(1, 1, 1, 1);
    glEnable(GL_STENCIL_TEST);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glStencilFunc(GL_ALWAYS, 3, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    gl_test_quad(32, 32, 96, 96);
    glStencilMask(1);
    glClear(GL_STENCIL_BUFFER_BIT);
    glStencilMask(0xFF);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    glStencilFunc(GL_EQUAL, 2, 0xFF);
    glColor3f(1, 1, 0);
    gl_test_quad(0, 0, 128, 128);
    glStencilFunc(GL_EQUAL, 3, 0xFF);
    glColor3f(0, 1, 1);
    gl_test_quad(0, 0, 128, 128);
    glDisable(GL_STENCIL_TEST);
    end_target();
    show(target, 300, 300);
    free_target(&target);
}

/* A texture of 64 by 64, red with a green square in its lower left quarter, is copied by
glBlitFramebuffer into a second texture, which is shown at (800, 300), and into the window,
stretched to twice its size, at (900, 300). 01-12-2026 */
void scene_target_blit() {
    target_t from = make_target(64, 64);
    target_t to = make_target(64, 64);
    begin_target(from);
    clear_to(1, 0, 0, 1);
    glColor3f(0, 1, 0);
    gl_test_quad(0, 0, 32, 32);
    end_target();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, from.framebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, to.framebuffer);
    glBlitFramebuffer(0, 0, 64, 64, 0, 0, 64, 64, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, 64, 64, 900, 300, 1028, 428, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    show(to, 800, 300);
    free_target(&from);
    free_target(&to);
}

/* A texture of 4 by 4 that is given yellow pixels, then gets a blue square drawn into its
lower left 2 by 2, and then has its upper right pixel replaced by red through
glTexSubImage2D. It is shown at (1050, 300), 50 pixels of the window to each of its own.
01-12-2026 */
void scene_target_upload() {
    unsigned char yellow[4 * 4 * 4];
    for (int i = 0; i < 16; i++) {
        const unsigned char pixel[4] = {255, 255, 0, 255};
        std::copy(pixel, pixel + 4, yellow + i * 4);
    }
    const unsigned char red[4] = {255, 0, 0, 255};
    const GLuint texture = empty_texture(4, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, yellow);
    target_t target = attach(texture, 4, 4, 0, 0);
    begin_target(target);
    glColor3f(0, 0, 1);
    gl_test_quad(0, 0, 2, 2);
    end_target();
    glBindTexture(GL_TEXTURE_2D, target.texture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 3, 3, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, red);
    show(target, 1050, 300, 50);
    free_target(&target);
}

} // namespace

const gl_test_scene_t GL_TEST_TARGET_SCENES[] = {
    {"target_shape", scene_target_shape},
    {"target_keep_draw", scene_target_keep_draw},
    {"target_keep_add", scene_target_keep_add},
    {"target_keep_show", scene_target_keep_show},
    {"target_keep_free", scene_target_keep_free},
    {"target_see_through", scene_target_see_through},
    {"target_depth", scene_target_depth},
    {"target_stencil", scene_target_stencil},
    {"target_masked_clear", scene_target_masked_clear},
    {"target_blit", scene_target_blit},
    {"target_upload", scene_target_upload},
};

const int GL_TEST_TARGET_SCENE_COUNT = std::size(GL_TEST_TARGET_SCENES);
