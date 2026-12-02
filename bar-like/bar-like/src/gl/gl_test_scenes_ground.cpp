/**
 * @file gl_test_scenes_ground.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * scenes about the ground of bar-like put alone into a target of several pictures, the way
 * RecoilEngine's ground drawer fills the pictures a game reads the ground from: five
 * pictures of colour and one of depth, of the size of the window. Each scene fills such a
 * target and then shows one thing of it over the whole window, so that
 * tests/gl/ground.lua can read it pixel by pixel: one of the pictures of colour, the alpha
 * of all five, the depth compared with the depth the whole scene left in the window, and
 * the place of the world that the depth gives back. One more scene has the whole scene put
 * into the window through a fog. 02-12-2026
 */

#include <algorithm>
#include <vector>

#include <glad/glad.h>

#include "gl_layer.h"
#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_frame.h"
#include "gl_layer/gl_test_scenes.h"

namespace {

/* How many pictures of colour the target has, what each takes of the ground, and the four
numbers of the ones that take numbers: the direction of the ground, its colour, a colour of
three different numbers, nothing at all, and numbers with an alpha of a half. 02-12-2026 */
const int PICTURES = 5;
const uint8_t PARTS[PICTURES] = {GL_FRAME_GROUND_NORMAL, GL_FRAME_GROUND_COLOUR,
        GL_FRAME_GROUND_VALUE, GL_FRAME_GROUND_VALUE, GL_FRAME_GROUND_VALUE};
const float VALUES[PICTURES][4] = {{}, {}, {0.2f, 0.4f, 0.6f, 1}, {0, 0, 0, 0},
        {1, 0.5f, 0.25f, 0.5f}};

/* What every picture of colour is cleared to before the ground is put in, which no part of
the ground looks like: a purple with an alpha of three quarters. 02-12-2026 */
const float CLEARED[4] = {0.5f, 0, 0.5f, 0.75f};

const char *const COVER_VERTEX =
        "#version 330\n"
        "layout(location = 0) in vec2 pos;\n"
        "out vec2 uv;\n"
        "void main() { uv = pos; gl_Position = vec4(pos * 2.0 - 1.0, 0.0, 1.0); }\n";

/* Shows the colour of a picture, or its alpha as a grey. 02-12-2026 */
const char *const SHOW_FRAGMENT =
        "#version 330\n"
        "uniform sampler2D picture;\n"
        "uniform float alpha_only;\n"
        "in vec2 uv;\n"
        "out vec4 frag;\n"
        "void main() {\n"
        "    vec4 texel = texture(picture, uv);\n"
        "    frag = vec4(mix(texel.rgb, vec3(texel.a), alpha_only), 1.0);\n"
        "}\n";

/* Compares the depth of the ground with the depth of the whole scene: black where both
are the farthest depth, green where they are the same number, blue where the scene is
nearer, and red where the ground is nearer than the scene that holds it. 02-12-2026 */
const char *const SAME_FRAGMENT =
        "#version 330\n"
        "uniform sampler2D ground_depth;\n"
        "uniform sampler2D scene_depth;\n"
        "in vec2 uv;\n"
        "out vec4 frag;\n"
        "void main() {\n"
        "    float ground = texture(ground_depth, uv).r;\n"
        "    float scene = texture(scene_depth, uv).r;\n"
        "    vec3 verdict = scene < ground ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);\n"
        "    if (ground == scene)\n"
        "        verdict = ground >= 1.0 ? vec3(0.0) : vec3(0.0, 1.0, 0.0);\n"
        "    frag = vec4(verdict, 1.0);\n"
        "}\n";

/* Takes a pixel back into the world through the depth of the ground and the matrix the
scene was drawn with, whose clip space counts its rows from the top, and shows the place:
x, z and y, each as its part of a stretch of four world units. A pixel without ground is
purple. 02-12-2026 */
const char *const WORLD_FRAGMENT =
        "#version 330\n"
        "uniform sampler2D ground_depth;\n"
        "uniform mat4 view_proj;\n"
        "in vec2 uv;\n"
        "out vec4 frag;\n"
        "void main() {\n"
        "    float depth = texture(ground_depth, uv).r;\n"
        "    vec4 place = inverse(view_proj)\n"
        "            * vec4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, depth, 1.0);\n"
        "    vec3 world = place.xyz / place.w;\n"
        "    frag = depth >= 1.0 ? vec4(0.5, 0.0, 0.5, 1.0) : vec4(fract(world.xzy / 4.0), 1.0);\n"
        "}\n";

/* Makes a texture of the size of the window that is read texel by texel, and leaves it
bound. 02-12-2026 */
GLuint window_texture(GLint kind, GLenum format, GLenum type) {
    int width = 0, height = 0;
    gl_window_size(&width, &height);
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, kind, width, height, 0, format, type, nullptr);
    return texture;
}

/* A target as RecoilEngine makes one for the unlit ground: pictures of colour of four bytes
a pixel and a picture of depth that holds floats, all textures. 02-12-2026 */
struct ground_target_t {
    GLuint framebuffer = 0;
    GLuint colours[PICTURES] = {};
    GLuint depth = 0;
};

/* Makes a target with a number of pictures of colour and leaves it bound for drawing.
02-12-2026 */
ground_target_t make_target(int colours) {
    ground_target_t target;
    GLenum buffers[PICTURES] = {};
    glGenFramebuffers(1, &target.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
    for (int i = 0; i < colours; i++) {
        target.colours[i] = window_texture(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
        buffers[i] = GL_COLOR_ATTACHMENT0 + i;
        glFramebufferTexture2D(GL_FRAMEBUFFER, buffers[i], GL_TEXTURE_2D, target.colours[i], 0);
    }
    target.depth = window_texture(GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, target.depth, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (colours > 0)
        glDrawBuffers(colours, buffers);
    else
        glDrawBuffer(GL_NONE);
    return target;
}

void drop_target(const ground_target_t &target) {
    glDeleteFramebuffers(1, &target.framebuffer);
    glDeleteTextures(PICTURES, target.colours);
    glDeleteTextures(1, &target.depth);
}

/* Makes the target of the ground, clears it and has the ground put into it, and binds the
window again. 02-12-2026 */
ground_target_t filled_target() {
    const ground_target_t target = make_target(PICTURES);
    gl_frame_ground_t ground;
    std::copy(PARTS, PARTS + PICTURES, ground.parts);
    for (int i = 0; i < PICTURES; i++)
        std::copy(VALUES[i], VALUES[i] + 4, ground.values[i]);
    glClearColor(CLEARED[0], CLEARED[1], CLEARED[2], CLEARED[3]);
    glClearDepth(1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    gl_layer_place_ground(ground);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return target;
}

/* What a covering draw is made with: a program, and the vertex array of a square from
(0, 0) to (1, 1) with its buffer. 02-12-2026 */
struct cover_t {
    GLuint program = 0;
    GLuint array = 0;
    GLuint buffer = 0;
};

/* Makes a program that covers the viewport and binds it with its square. 02-12-2026 */
cover_t begin_cover(const char *fragment) {
    const float corners[] = {0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1};
    cover_t cover;
    cover.program = gl_test_program(COVER_VERTEX, fragment, nullptr);
    glGenVertexArrays(1, &cover.array);
    glBindVertexArray(cover.array);
    glGenBuffers(1, &cover.buffer);
    glBindBuffer(GL_ARRAY_BUFFER, cover.buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glUseProgram(cover.program);
    return cover;
}

/* Gives a sampler of the program a texture on a texture unit. 02-12-2026 */
void give_texture(const cover_t &cover, const char *sampler, GLuint unit, GLuint texture) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(glGetUniformLocation(cover.program, sampler), (GLint)unit);
    glActiveTexture(GL_TEXTURE0);
}

void end_cover(const cover_t &cover) {
    glUseProgram(0);
    glBindVertexArray(0);
    glDeleteVertexArrays(1, &cover.array);
    glDeleteBuffers(1, &cover.buffer);
    glDeleteProgram(cover.program);
}

/* Fills the target of the ground and shows one of its pictures of colour over the whole
window. 02-12-2026 */
void show_picture(int which) {
    const ground_target_t target = filled_target();
    const cover_t cover = begin_cover(SHOW_FRAGMENT);
    give_texture(cover, "picture", 0, target.colours[which]);
    glUniform1f(glGetUniformLocation(cover.program, "alpha_only"), 0);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    end_cover(cover);
    drop_target(target);
}

void scene_ground_normal() { show_picture(0); }
void scene_ground_colour() { show_picture(1); }
void scene_ground_value() { show_picture(2); }
void scene_ground_empty() { show_picture(3); }
void scene_ground_misc() { show_picture(4); }

/* Shows the alpha of the five pictures as greys, each in one of five upright bands of the
window, the first picture in the leftmost. 02-12-2026 */
void scene_ground_alphas() {
    int width = 0, height = 0;
    gl_window_size(&width, &height);
    const ground_target_t target = filled_target();
    const cover_t cover = begin_cover(SHOW_FRAGMENT);
    glUniform1f(glGetUniformLocation(cover.program, "alpha_only"), 1);
    glEnable(GL_SCISSOR_TEST);
    for (int i = 0; i < PICTURES; i++) {
        glScissor(width * i / PICTURES, 0, width / PICTURES, height);
        give_texture(cover, "picture", 0, target.colours[i]);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    glDisable(GL_SCISSOR_TEST);
    end_cover(cover);
    drop_target(target);
}

/* Copies the depth of the window, which holds the whole scene from the start of a test
scene, into a texture of depth, and compares the depth of the ground with it pixel by
pixel. 02-12-2026 */
void scene_ground_depth_same() {
    int width = 0, height = 0;
    gl_window_size(&width, &height);
    const ground_target_t ground = filled_target();
    const ground_target_t scene = make_target(0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    const cover_t cover = begin_cover(SAME_FRAGMENT);
    give_texture(cover, "ground_depth", 0, ground.depth);
    give_texture(cover, "scene_depth", 1, scene.depth);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    end_cover(cover);
    drop_target(scene);
    drop_target(ground);
}

/* Shows the place of the world behind every pixel of the ground, taken back through the
depth of the ground and the matrix the test gave as its first 16 numbers. 02-12-2026 */
void scene_ground_world() {
    const std::vector<float> &numbers = gl_test_numbers();
    if (numbers.size() < 16)
        return;
    const ground_target_t target = filled_target();
    const cover_t cover = begin_cover(WORLD_FRAGMENT);
    give_texture(cover, "ground_depth", 0, target.depth);
    glUniformMatrix4fv(glGetUniformLocation(cover.program, "view_proj"), 1, GL_FALSE,
            numbers.data());
    glDrawArrays(GL_TRIANGLES, 0, 6);
    end_cover(cover);
    drop_target(target);
}

/* The colour of the fog of the scene below: an orange that nothing of the scene has.
02-12-2026 */
const float FOG_COLOUR[3] = {1, 0.5f, 0};

/* Clears the window and has the whole scene put into it again, this time seen through a
fog. The test gives 21 numbers: the matrix its camera drew the scene with, whose clip space
counts its rows from the top, the place of the eye, and the distances at which the fog
begins and ends. A pixel is taken back into the world through that matrix, and the eye is
taken away from the place, which leaves the way from the eye to it. 02-12-2026 */
void scene_ground_fog() {
    const std::vector<float> &numbers = gl_test_numbers();
    if (numbers.size() < 21)
        return;
    gl_matrix_t view_proj, rows_up = {1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    std::copy_n(numbers.begin(), 16, view_proj.begin());
    gl_matrix_t from_eye = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (int axis = 0; axis < 3; axis++)
        from_eye[12 + axis] = -numbers[16 + axis];
    const gl_matrix_t to_eye = gl_matrix_multiply(from_eye,
            gl_matrix_multiply(gl_matrix_inverse(view_proj), rows_up));
    gl_frame_fog_t fog;
    std::copy_n(FOG_COLOUR, 3, fog.colour);
    fog.start = numbers[19];
    fog.end = numbers[20];
    std::copy_n(to_eye.begin(), 16, fog.to_eye);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    gl_layer_place_scene(&fog);
}

} // namespace

const gl_test_scene_t GL_TEST_GROUND_SCENES[] = {
    {"ground_normal", scene_ground_normal},
    {"ground_colour", scene_ground_colour},
    {"ground_value", scene_ground_value},
    {"ground_empty", scene_ground_empty},
    {"ground_misc", scene_ground_misc},
    {"ground_alphas", scene_ground_alphas},
    {"ground_depth_same", scene_ground_depth_same},
    {"ground_world", scene_ground_world},
    {"ground_fog", scene_ground_fog},
};

const int GL_TEST_GROUND_SCENE_COUNT = std::size(GL_TEST_GROUND_SCENES);
