/**
 * @file gl_test_scenes_feeds.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * scenes that test what a shader program reads beside its vertices: textures through
 * samplers on several texture units, uniform blocks and a shader storage block fed from
 * buffers, and the state of the compatibility profile, which a shader written in the old
 * dialect reads from the matrix stacks and from the vertices given one by one or through the
 * arrays of the old style. tests/gl/programs.lua knows where each shape must appear.
 * 01-12-2026
 */

#include <algorithm>
#include <cstring>
#include <iterator>

#include <glad/glad.h>

#include "gl_layer/gl_test_scenes.h"

namespace {

/* Makes a texture, sampled without filtering, from pixels of four bytes, and leaves it bound
to a texture unit. 01-12-2026 */
GLuint unit_texture(GLenum unit, int width, int height, const unsigned char *pixels) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glActiveTexture(unit);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
            pixels);
    glActiveTexture(GL_TEXTURE0);
    return texture;
}

/* The texture of two by two pixels most scenes sample: red and green in its lower row, blue
and white in its upper one. 01-12-2026 */
const unsigned char FOUR_COLOURS[] = {255, 0, 0, 255, 0, 255, 0, 255,
        0, 0, 255, 255, 255, 255, 255, 255};

const char *const TEXTURE_VERTEX =
        "#version 330\n"
        "layout(location = 0) in vec2 pos;\n"
        "layout(location = 1) in vec2 coord;\n"
        "uniform mat4 mvp;\n"
        "out vec2 uv;\n"
        "void main() { uv = coord; gl_Position = mvp * vec4(pos, 0.0, 1.0); }\n";

const char *const TEXTURE_FRAGMENT =
        "#version 330\n"
        "uniform sampler2D first;\n"
        "uniform sampler2D second;\n"
        "uniform sampler2D pair[2];\n"
        "uniform int paired;\n"
        "in vec2 uv;\n"
        "out vec4 frag;\n"
        "void main() {\n"
        "    if (paired != 0) frag = texture(pair[0], uv) * texture(pair[1], uv);\n"
        "    else frag = texture(first, uv) * texture(second, uv);\n"
        "}\n";

/* Makes a vertex array of a square with texture coordinates from 0 to 1, four floats for
each of its six corners, and leaves it bound. 01-12-2026 */
GLuint textured_square(float x, float y, float size, GLuint *buffer) {
    const float corners[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    float data[24];
    for (int i = 0; i < 6; i++) {
        const float corner[4] = {x + corners[i][0] * size, y + corners[i][1] * size,
                corners[i][0], corners[i][1]};
        std::copy(corner, corner + 4, data + i * 4);
    }
    GLuint array = 0;
    glGenVertexArrays(1, &array);
    glBindVertexArray(array);
    glGenBuffers(1, buffer);
    glBindBuffer(GL_ARRAY_BUFFER, *buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(data), data, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
            reinterpret_cast<const void *>(2 * sizeof(float)));
    return array;
}

/* Two squares of 200 pixels, at (100, 100) and at (400, 100), each the product of two
textures: the one of four colours on texture unit 3 and one pixel of the colour
(255, 128, 255) on unit 5. The first square reads them through two samplers, the second
through an array of two samplers set in the other order. Unit 0 holds no texture.
01-12-2026 */
void scene_program_textures() {
    const unsigned char tint[] = {255, 128, 255, 255};
    const GLint units[] = {5, 3};
    GLuint textures[2], buffers[2];
    textures[0] = unit_texture(GL_TEXTURE3, 2, 2, FOUR_COLOURS);
    textures[1] = unit_texture(GL_TEXTURE5, 1, 1, tint);
    const GLuint program = gl_test_program(TEXTURE_VERTEX, TEXTURE_FRAGMENT, nullptr);
    GLuint arrays[2];
    arrays[0] = textured_square(100, 100, 200, &buffers[0]);
    gl_test_use(program);
    glUniform1i(glGetUniformLocation(program, "first"), 3);
    glUniform1i(glGetUniformLocation(program, "second"), 5);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    arrays[1] = textured_square(400, 100, 200, &buffers[1]);
    glUniform1iv(glGetUniformLocation(program, "pair"), 2, units);
    glUniform1i(glGetUniformLocation(program, "paired"), 1);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glUseProgram(0);
    glBindVertexArray(0);
    glDeleteVertexArrays(2, arrays);
    glDeleteBuffers(2, buffers);
    glDeleteTextures(2, textures);
    glDeleteProgram(program);
}

const char *const BLOCK_VERTEX =
        "#version 430\n"
        "layout(location = 0) in vec2 pos;\n"
        "layout(std140) uniform Paint { vec4 colour; vec2 shift; };\n"
        "layout(std140, binding = 1) uniform Scale { float scale; };\n"
        "uniform mat4 mvp;\n"
        "void main() { gl_Position = mvp * vec4(pos * scale + shift, 0.0, 1.0); }\n";

const char *const BLOCK_FRAGMENT =
        "#version 430\n"
        "layout(std140) uniform Paint { vec4 colour; vec2 shift; };\n"
        "layout(std430, binding = 3) readonly buffer Palette { vec4 entries[]; };\n"
        "uniform int entry;\n"
        "out vec4 frag;\n"
        "void main() { frag = colour * entries[entry]; }\n";

/* What the uniform block Paint holds, in the layout std140. 01-12-2026 */
struct paint_t {
    float colour[4];
    float shift[2];
    float unused[2];
};

/* A square of one unit is drawn twice by a program that reads two uniform blocks and a
shader storage block. The block Paint, bound to the binding point 2 by the caller, gives a
yellow colour and where the square goes; the block Scale, whose layout names the binding
point 1, is a part of a larger buffer and makes the square 100 pixels wide; the storage
block at the binding point 3 holds two colours, of which a uniform chooses one. The first
draw goes to (100, 400) with the second colour and shows (128, 255, 0). Then the buffer
behind Paint is written again and the first colour is chosen: the second draw goes to
(300, 400) and shows red, and the first square stays where it was. 01-12-2026 */
void scene_program_block() {
    paint_t paint = {{1, 1, 0, 1}, {100, 400}, {}};
    float scales[128] = {};
    scales[64] = 100;
    const float palette[] = {1, 0, 0, 1, 0.5f, 1, 1, 1};
    const float corners[] = {0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1};
    GLuint array = 0, buffers[4];
    glGenVertexArrays(1, &array);
    glBindVertexArray(array);
    glGenBuffers(4, buffers);
    glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
    glBufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    const GLuint program = gl_test_program(BLOCK_VERTEX, BLOCK_FRAGMENT, nullptr);
    glUniformBlockBinding(program, glGetUniformBlockIndex(program, "Paint"), 2);
    glBindBuffer(GL_UNIFORM_BUFFER, buffers[1]);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(paint), &paint, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 2, buffers[1]);
    glBindBuffer(GL_UNIFORM_BUFFER, buffers[2]);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(scales), scales, GL_STATIC_DRAW);
    glBindBufferRange(GL_UNIFORM_BUFFER, 1, buffers[2], 256, 16);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffers[3]);
    glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(palette), palette, GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, buffers[3]);
    gl_test_use(program);
    glUniform1i(glGetUniformLocation(program, "entry"), 1);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    paint.shift[0] = 300;
    glBindBuffer(GL_UNIFORM_BUFFER, buffers[1]);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(paint), &paint);
    glUniform1i(glGetUniformLocation(program, "entry"), 0);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glUseProgram(0);
    glBindVertexArray(0);
    glDeleteVertexArrays(1, &array);
    glDeleteBuffers(4, buffers);
    glDeleteProgram(program);
}

const char *const OLD_VERTEX =
        "#version 120\n"
        "varying vec2 uv;\n"
        "void main() {\n"
        "    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
        "    gl_FrontColor = gl_Color;\n"
        "    uv = gl_MultiTexCoord0.st;\n"
        "}\n";

const char *const OLD_FRAGMENT =
        "#version 120\n"
        "uniform sampler2D tex;\n"
        "varying vec2 uv;\n"
        "void main() { gl_FragColor = texture2D(tex, uv) * gl_Color; }\n";

/* One corner as the arrays of the old style give it. 01-12-2026 */
struct old_corner_t {
    float x, y;
    float s, t;
    unsigned char colour[4];
};

/* Three squares of 200 pixels with the texture of four colours, drawn through the names of
the compatibility profile. The first is given vertex by vertex with a shader in the old
dialect bound, under a modelview matrix that moves it to (100, 400), in the colour
(255, 255, 128), which halves the blue of the texture. The second comes from the arrays of
the old style, with the same shader, at (400, 400) and in white. The third comes from the
same arrays without a shader, moved to (700, 400) by the matrix stack. 01-12-2026 */
void scene_program_old_names() {
    const old_corner_t corners[] = {{400, 400, 0, 0, {255, 255, 255, 255}},
            {600, 400, 1, 0, {255, 255, 255, 255}}, {600, 600, 1, 1, {255, 255, 255, 255}},
            {400, 600, 0, 1, {255, 255, 255, 255}}};
    const GLuint texture = unit_texture(GL_TEXTURE0, 2, 2, FOUR_COLOURS);
    const GLuint program = gl_test_program(OLD_VERTEX, OLD_FRAGMENT, nullptr);
    glUseProgram(program);
    glPushMatrix();
    glTranslatef(100, 400, 0);
    glColor3f(1, 1, 0.5f);
    gl_test_quad(0, 0, 200, 200);
    glPopMatrix();

    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(2, GL_FLOAT, sizeof(old_corner_t), &corners[0].x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(old_corner_t), &corners[0].s);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(old_corner_t), corners[0].colour);
    glDrawArrays(GL_QUADS, 0, 4);
    glUseProgram(0);
    glEnable(GL_TEXTURE_2D);
    glTranslatef(300, 0, 0);
    glDrawArrays(GL_QUADS, 0, 4);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(1, &texture);
    glDeleteProgram(program);
}

} // namespace

const gl_test_scene_t GL_TEST_FEED_SCENES[] = {
    {"program_textures", scene_program_textures},
    {"program_block", scene_program_block},
    {"program_old_names", scene_program_old_names},
};

const int GL_TEST_FEED_SCENE_COUNT = std::size(GL_TEST_FEED_SCENES);
