/**
 * @file gl_test_scenes_formats.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * scenes that test the formats that keep more than a byte for a channel, or numbers beyond 0
 * to 1: textures of such formats that are drawn into, and textures that are given such
 * pixels. Each value is written by one program and shown by a second one, which scales it
 * back into what the window can hold. It also holds the scenes of a compressed texture that
 * brings its smaller levels along, and of a texture that is given pixels after the ones it
 * had went to the card. tests/gl/formats.lua knows where each square must appear and in
 * which colour. 01-12-2026
 */

#include <cstring>

#include <glad/glad.h>

#include "gl_layer/gl_test_scenes.h"

namespace {

/* A program that fills what it draws into with one value. 01-12-2026 */
const char *const WRITE_VERTEX =
        "#version 330\n"
        "layout(location = 0) in vec2 pos;\n"
        "void main() { gl_Position = vec4(pos * 2.0 - 1.0, 0.0, 1.0); }\n";

const char *const WRITE_FRAGMENT =
        "#version 330\n"
        "uniform vec4 value;\n"
        "out vec4 frag;\n"
        "void main() { frag = value; }\n";

/* A program that shows one level of a texture in a square of the window, with every colour
multiplied by a scale and moved by a shift. 01-12-2026 */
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
        "uniform float scale;\n"
        "uniform float shift;\n"
        "uniform float level;\n"
        "in vec2 uv;\n"
        "out vec4 frag;\n"
        "void main() { frag = vec4(textureLod(tex, uv, level).rgb * scale + shift, 1.0); }\n";

/* What the scenes of this file draw with: the two programs, and a vertex array of the unit
square as two triangles. 01-12-2026 */
struct tools_t {
    GLuint write, show, array, buffer;
};

tools_t make_tools() {
    const float square[] = {0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1};
    tools_t tools = {};
    tools.write = gl_test_program(WRITE_VERTEX, WRITE_FRAGMENT, nullptr);
    tools.show = gl_test_program(SHOW_VERTEX, SHOW_FRAGMENT, nullptr);
    glGenVertexArrays(1, &tools.array);
    glBindVertexArray(tools.array);
    glGenBuffers(1, &tools.buffer);
    glBindBuffer(GL_ARRAY_BUFFER, tools.buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(square), square, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    return tools;
}

void drop_tools(const tools_t &tools) {
    glUseProgram(0);
    glBindVertexArray(0);
    glDeleteVertexArrays(1, &tools.array);
    glDeleteBuffers(1, &tools.buffer);
    glDeleteProgram(tools.write);
    glDeleteProgram(tools.show);
}

/* Makes a texture of 8 by 8 pixels of an internal format, sampled without filtering, and
leaves it bound. 01-12-2026 */
GLuint make_texture(GLenum internal, GLenum format, GLenum type, const void *pixels) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, (GLint)internal, 8, 8, 0, format, type, pixels);
    return texture;
}

/* Shows a level of the bound texture in a square of 100 pixels of the window. 01-12-2026 */
void show(const tools_t &tools, float x, float y, float scale, float shift, float level = 0) {
    gl_test_use(tools.show);
    glUniform4f(glGetUniformLocation(tools.show, "place"), x, y, 100, 100);
    glUniform1f(glGetUniformLocation(tools.show, "scale"), scale);
    glUniform1f(glGetUniformLocation(tools.show, "shift"), shift);
    glUniform1f(glGetUniformLocation(tools.show, "level"), level);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

/* Makes a texture of an internal format, has the first program write a value all over it
as many times as told, each added to what is there, and shows it with the second program.
01-12-2026 */
void write_and_show(const tools_t &tools, GLenum internal, const float value[4], int times,
        float x, float scale, float shift) {
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    const GLuint texture = make_texture(internal, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    GLuint framebuffer = 0;
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    glViewport(0, 0, 8, 8);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(tools.write);
    glUniform4fv(glGetUniformLocation(tools.write, "value"), 1, value);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    for (int i = 0; i < times; i++)
        glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    show(tools, x, 100, scale, shift);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &texture);
}

/* Textures of wide formats that are drawn into, each shown in a square of 100 at y = 100.
Into floats of 16 bits, (1, 2, 0.25) is added twice and shown at a quarter: (0.5, 1, 0.125),
at x = 100. Into the packed floats, 3 is written and shown at a quarter, at x = 250. Into 16
bits from 0 to 1, a red of 100.5 parts of 255 is written, and shown as what it has above 100
parts: a half, at x = 400. Into one float of 16 bits, 1.5 is written and shown at a half,
with the green and blue the format lacks as 0, at x = 550. Into 10 bits for a colour, a red
of 513 parts of 1023 is written and shown as what it has above 512.5 parts: a half, at
x = 700. A picture kept with 8 bits would show none of these. 01-12-2026 */
void scene_wide_targets() {
    const tools_t tools = make_tools();
    const float added[] = {1, 2, 0.25f, 0.5f};
    const float three[] = {3, 3, 3, 1};
    const float fine[] = {100.5f / 255.0f, 0, 0, 1};
    const float above_one[] = {1.5f, 1.5f, 1.5f, 1};
    const float ten_bits[] = {513.0f / 1023.0f, 0, 0, 1};
    write_and_show(tools, GL_RGBA16F, added, 2, 100, 0.25f, 0);
    write_and_show(tools, GL_R11F_G11F_B10F, three, 1, 250, 0.25f, 0);
    write_and_show(tools, GL_RGBA16, fine, 1, 400, 255, -100);
    write_and_show(tools, GL_R16F, above_one, 1, 550, 0.5f, 0);
    write_and_show(tools, GL_RGB10_A2, ten_bits, 1, 700, 1023, -512.5f);
    drop_tools(tools);
}

/* Textures that are given wide pixels, each shown in a square of 100 at y = 300. One float
of 32 bits holds 3 and is shown at a quarter, at x = 100. Four floats of 16 bits, given as
floats of 32, hold (2, 4, 0.5) and are shown at a quarter, at x = 250. One number of 16 bits
holds 32928 of 65535, which is an eighth of a part of 255 above 128 parts, and is shown as
four times what it has above 128 parts: a half, at x = 400. 01-12-2026 */
void scene_wide_pixels() {
    const tools_t tools = make_tools();
    float one[64], four[256];
    unsigned short sixteen[64];
    const float colour[4] = {2, 4, 0.5f, 1};
    for (int i = 0; i < 64; i++) {
        one[i] = 3;
        sixteen[i] = 32928;
        for (int channel = 0; channel < 4; channel++)
            four[i * 4 + channel] = colour[channel];
    }
    GLuint textures[3];
    textures[0] = make_texture(GL_R32F, GL_RED, GL_FLOAT, one);
    show(tools, 100, 300, 0.25f, 0);
    textures[1] = make_texture(GL_RGBA16F, GL_RGBA, GL_FLOAT, four);
    show(tools, 250, 300, 0.25f, 0);
    textures[2] = make_texture(GL_R16, GL_RED, GL_UNSIGNED_SHORT, sixteen);
    show(tools, 400, 300, 255 * 4, -128 * 4);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(3, textures);
    drop_tools(tools);
}

/* A texture of 8 by 8 pixels given compressed, as blocks of DXT1, with a second level of 4
by 4: the first level is red and the second blue. The first is shown at (100, 450) and the
second at (250, 450), which shows that the level that was given is the one sampled.
01-12-2026 */
void scene_block_levels() {
    const tools_t tools = make_tools();
    unsigned char red[32], blue[8] = {0x1F, 0x00, 0x1F, 0x00, 0, 0, 0, 0};
    const unsigned char red_block[8] = {0x00, 0xF8, 0x00, 0xF8, 0, 0, 0, 0};
    for (int block = 0; block < 4; block++)
        memcpy(red + block * 8, red_block, 8);
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGB_S3TC_DXT1_EXT, 8, 8, 0,
            sizeof(red), red);
    glCompressedTexImage2D(GL_TEXTURE_2D, 1, GL_COMPRESSED_RGB_S3TC_DXT1_EXT, 4, 4, 0,
            sizeof(blue), blue);
    show(tools, 100, 450, 1, 0, 0);
    show(tools, 250, 450, 1, 0, 1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(1, &texture);
    drop_tools(tools);
}

/* The texture that two scenes share. 01-12-2026 */
GLuint kept_texture = 0;

/* Draws the kept texture with fixed function on the square from (400, 450) to (500, 550).
01-12-2026 */
void draw_kept() {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, kept_texture);
    glColor3f(1, 1, 1);
    gl_test_quad(400, 450, 500, 550);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}

/* A texture of two by two pixels, red and green below and blue and white above, is drawn at
(400, 450) and kept. Once the frame is replayed its pixels are on the card, and the layer
holds them no longer. 01-12-2026 */
void scene_taken_before() {
    const unsigned char pixels[] = {255, 0, 0, 255, 0, 255, 0, 255,
            0, 0, 255, 255, 255, 255, 255, 255};
    glGenTextures(1, &kept_texture);
    glBindTexture(GL_TEXTURE_2D, kept_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    draw_kept();
}

/* The upper right pixel of the kept texture is given anew, black, after its pixels went to
the card, and the texture is drawn again at (400, 450): the other three pixels are as they
were. 01-12-2026 */
void scene_taken_after() {
    const unsigned char black[] = {0, 0, 0, 255};
    glBindTexture(GL_TEXTURE_2D, kept_texture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, black);
    draw_kept();
    glDeleteTextures(1, &kept_texture);
}

} // namespace

const gl_test_scene_t GL_TEST_FORMAT_SCENES[] = {
    {"wide_targets", scene_wide_targets},
    {"wide_pixels", scene_wide_pixels},
    {"block_levels", scene_block_levels},
    {"taken_before", scene_taken_before},
    {"taken_after", scene_taken_after},
};

const int GL_TEST_FORMAT_SCENE_COUNT = 5;
