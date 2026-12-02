/**
 * @file gl_test_scenes_text.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds two
 * scenes: one that asks the layer about a linked program and shows whether every answer was
 * right, and one that draws glyphs with the calls, the shaders and the buffers of
 * RecoilEngine's font renderer. tests/gl/programs.lua and tests/gl/text.lua know what must
 * appear. 01-12-2026
 */

#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>

#include <glad/glad.h>

#include "gl_layer/gl_test_scenes.h"

namespace {

const char *const ANSWER_VERTEX =
        "#version 420\n"
        "layout(location = 3) in vec2 pos;\n"
        "in vec4 shade;\n"
        "in float extra;\n"
        "uniform mat4 mvp;\n"
        "uniform vec3 lights[4];\n"
        "uniform float gain = 0.25;\n"
        "layout(std140) uniform Paint { vec4 colour; vec2 shift; };\n"
        "out vec4 vcol;\n"
        "void main() {\n"
        "    vcol = shade * gain + vec4(lights[3] + lights[0], extra) + colour;\n"
        "    gl_Position = mvp * vec4(pos + shift, 0.0, 1.0);\n"
        "}\n";

const char *const ANSWER_FRAGMENT =
        "#version 420\n"
        "uniform sampler2D tex;\n"
        "uniform ivec2 cell;\n"
        "in vec4 vcol;\n"
        "out vec4 frag;\n"
        "void main() { frag = vcol * texelFetch(tex, cell, 0); }\n";

/* Counts an answer that is wrong, and says which. 01-12-2026 */
void expect(bool right, const char *what, int *wrong) {
    if (right)
        return;
    (*wrong)++;
    fprintf(stderr, "[bar-like gl test] a wrong answer about a program: %s\n", what);
}

/* Checks the list of active uniforms: an array is named by its first element and tells its
length, and each uniform tells its type. 01-12-2026 */
void expect_uniforms(GLuint program, int *wrong) {
    GLint count = 0;
    glGetProgramiv(program, GL_ACTIVE_UNIFORMS, &count);
    bool lights = false, tex = false, gain = false, cell = false;
    for (GLint i = 0; i < count; i++) {
        char name[64];
        GLint size = 0;
        GLenum type = 0;
        glGetActiveUniform(program, (GLuint)i, sizeof(name), nullptr, &size, &type, name);
        const std::string uniform = name;
        lights |= uniform == "lights[0]" && size == 4 && type == GL_FLOAT_VEC3;
        tex |= uniform == "tex" && size == 1 && type == GL_SAMPLER_2D;
        gain |= uniform == "gain" && type == GL_FLOAT;
        cell |= uniform == "cell" && type == GL_INT_VEC2;
    }
    expect(lights, "the active uniform lights[0] of four vec3", wrong);
    expect(tex, "the active uniform tex, a sampler2D", wrong);
    expect(gain && cell, "the active uniforms gain and cell", wrong);
}

/* Checks the values of uniforms: the one the source writes, and ones that were set.
01-12-2026 */
void expect_values(GLuint program, int *wrong) {
    GLfloat floats[4] = {};
    GLint ints[4] = {};
    glGetUniformfv(program, glGetUniformLocation(program, "gain"), floats);
    expect(floats[0] == 0.25f, "the value the source gives the uniform gain", wrong);
    glUseProgram(program);
    glUniform3f(glGetUniformLocation(program, "lights[1]"), 1, 2, 3);
    glUniform2i(glGetUniformLocation(program, "cell"), 7, 9);
    glUseProgram(0);
    glGetUniformfv(program, glGetUniformLocation(program, "lights") + 1, floats);
    expect(floats[0] == 1 && floats[1] == 2 && floats[2] == 3, "the value of lights[1]", wrong);
    glGetUniformiv(program, glGetUniformLocation(program, "cell"), ints);
    expect(ints[0] == 7 && ints[1] == 9, "the value of cell", wrong);
}

/* A program is linked and asked about: where its vertex inputs are, one by its layout, one
bound by the caller and one left to the linker; where its uniforms are; what its active
uniforms are; its uniform block; and the values of its uniforms. A square of 100 pixels at
(100, 100) is green when every answer was right and red otherwise. 01-12-2026 */
void scene_program_answers() {
    const GLuint program = glCreateProgram();
    const GLenum stages[] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER};
    const char *const sources[] = {ANSWER_VERTEX, ANSWER_FRAGMENT};
    for (int i = 0; i < 2; i++) {
        const GLuint shader = glCreateShader(stages[i]);
        glShaderSource(shader, 1, &sources[i], nullptr);
        glCompileShader(shader);
        glAttachShader(program, shader);
        glDeleteShader(shader);
    }
    glBindAttribLocation(program, 5, "shade");
    glLinkProgram(program);
    int wrong = 0;
    GLint value = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &value);
    expect(value == GL_TRUE, "the link status", &wrong);
    expect(glGetAttribLocation(program, "pos") == 3, "the location of pos", &wrong);
    expect(glGetAttribLocation(program, "shade") == 5, "the location of shade", &wrong);
    expect(glGetAttribLocation(program, "extra") == 0, "the location of extra", &wrong);
    expect(glGetAttribLocation(program, "absent") == -1, "the location of no input", &wrong);
    const GLint lights = glGetUniformLocation(program, "lights");
    expect(lights >= 0 && glGetUniformLocation(program, "mvp") >= 0, "uniform locations",
            &wrong);
    expect(glGetUniformLocation(program, "lights[2]") == lights + 2,
            "the location of an element of an array", &wrong);
    expect(glGetUniformLocation(program, "absent") == -1, "the location of no uniform", &wrong);
    const GLuint block = glGetUniformBlockIndex(program, "Paint");
    expect(block != GL_INVALID_INDEX, "the index of the block Paint", &wrong);
    expect(glGetUniformBlockIndex(program, "Absent") == GL_INVALID_INDEX,
            "the index of no block", &wrong);
    glGetActiveUniformBlockiv(program, block, GL_UNIFORM_BLOCK_DATA_SIZE, &value);
    expect(value >= 24 && value <= 32, "the size of the block Paint", &wrong);
    expect_uniforms(program, &wrong);
    expect_values(program, &wrong);
    glDeleteProgram(program);
    glColor3f(wrong ? 1.0f : 0.0f, wrong ? 0.0f : 1.0f, 0);
    gl_test_quad(100, 100, 200, 200);
}

/* The two shaders of RecoilEngine's font renderer, as rts/Rendering/Fonts/glFontRenderer.cpp
has them. 01-12-2026 */
const char *const FONT_VERTEX =
        "#version 150 compatibility\n"
        "#extension GL_ARB_explicit_attrib_location : enable\n"
        "layout (location = 0) in vec3 pos;\n"
        "layout (location = 1) in vec2 uv;\n"
        "layout (location = 2) in vec4 col;\n"
        "out Data {\n"
        "    vec4 vCol;\n"
        "    vec2 vUV;\n"
        "};\n"
        "void main() {\n"
        "    vCol = col;\n"
        "    vUV  = uv;\n"
        "    gl_Position = gl_ModelViewProjectionMatrix * vec4(pos, 1.0);\n"
        "}\n";

const char *const FONT_FRAGMENT =
        "#version 150\n"
        "uniform sampler2D tex;\n"
        "in Data{\n"
        "    vec4 vCol;\n"
        "    vec2 vUV;\n"
        "};\n"
        "out vec4 outColor;\n"
        "void main() {\n"
        "    vec2 texSize = vec2(textureSize(tex, 0));\n"
        "    float alpha = texture(tex, vUV / texSize).x;\n"
        "    outColor = vec4(vCol.r, vCol.g, vCol.b, vCol.a * alpha);\n"
        "}\n";

/* One corner of a glyph as RecoilEngine's render buffer of the type VA_TYPE_TC holds it.
01-12-2026 */
struct glyph_corner_t {
    float pos[3];
    float s, t;
    unsigned char colour[4];
};

/* The buffers and the vertex array of one render buffer, and how far each buffer is filled.
01-12-2026 */
struct glyph_buffer_t {
    GLuint array = 0;
    GLuint vertices = 0, indices = 0;
    GLuint corners = 0, elements = 0;
};

/* Makes the buffers as the render buffer does: each is given its size without bytes, and
the vertex array names three attributes, the place, the texture coordinate and the colour as
four bytes. 01-12-2026 */
glyph_buffer_t make_glyph_buffer() {
    glyph_buffer_t buffer;
    glGenBuffers(1, &buffer.vertices);
    glBindBuffer(GL_ARRAY_BUFFER, buffer.vertices);
    glBufferData(GL_ARRAY_BUFFER, 4096 * sizeof(glyph_corner_t), nullptr, GL_STREAM_DRAW);
    glGenBuffers(1, &buffer.indices);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer.indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, 6144 * sizeof(GLuint), nullptr, GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glGenVertexArrays(1, &buffer.array);
    glBindVertexArray(buffer.array);
    glBindBuffer(GL_ARRAY_BUFFER, buffer.vertices);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer.indices);
    const GLsizei stride = sizeof(glyph_corner_t);
    glEnableVertexAttribArray(0);
    glVertexAttribDivisor(0, 0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride,
            reinterpret_cast<const void *>(offsetof(glyph_corner_t, s)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride,
            reinterpret_cast<const void *>(offsetof(glyph_corner_t, colour)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return buffer;
}

/* Adds the quad of one glyph and submits it, as the render buffer does: the new corners and
the new indices are written behind the ones already there, with glBufferSubData, and the draw
reads its indices from where they were written. The glyph covers the atlas from (0, 0) to
(4, 4), in texels. 01-12-2026 */
void submit_glyph(glyph_buffer_t *buffer, float x, float y, float size,
        const unsigned char colour[4]) {
    glyph_corner_t quad[4] = {{{x, y + size, 0}, 0, 4, {}}, {{x + size, y + size, 0}, 4, 4, {}},
            {{x + size, y, 0}, 4, 0, {}}, {{x, y, 0}, 0, 0, {}}};
    for (glyph_corner_t &corner : quad)
        memcpy(corner.colour, colour, 4);
    const GLuint base = buffer->corners;
    const GLuint elements[6] = {base + 3, base + 0, base + 1, base + 3, base + 1, base + 2};
    glBindBuffer(GL_ARRAY_BUFFER, buffer->vertices);
    glBufferSubData(GL_ARRAY_BUFFER, base * sizeof(glyph_corner_t), sizeof(quad), quad);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer->indices);
    glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, buffer->elements * sizeof(GLuint),
            sizeof(elements), elements);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glBindVertexArray(buffer->array);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT,
            reinterpret_cast<const void *>(buffer->elements * sizeof(GLuint)));
    glBindVertexArray(0);
    buffer->corners += 4;
    buffer->elements += 6;
}

/* Gives the atlas of glyphs its image anew, one byte for each texel, as the font renderer
does whenever a glyph was added. With `inverse` unset the atlas holds an L: its first column
and its first row are filled; with it set, everything else is. The L is given in the format
that holds alpha alone, with the texture told to hand its alpha to a shader as red, which is
how the font renderer is built here; the other image is given in the format of one red
channel, its other way. 01-12-2026 */
void upload_atlas(GLuint atlas, bool inverse) {
    const GLint from_alpha[] = {GL_ALPHA, GL_ALPHA, GL_ALPHA, GL_ALPHA};
    const GLint as_they_are[] = {GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA};
    unsigned char texels[16];
    for (int i = 0; i < 16; i++)
        texels[i] = ((i % 4 == 0 || i / 4 == 0) != inverse) ? 255 : 0;
    glBindTexture(GL_TEXTURE_2D, atlas);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, inverse ? as_they_are : from_alpha);
    if (inverse)
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 4, 4, 0, GL_RED, GL_UNSIGNED_BYTE, texels);
    else
        glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, 4, 4, 0, GL_ALPHA, GL_UNSIGNED_BYTE, texels);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
}

/* Glyphs drawn as RecoilEngine's font renderer draws text: an atlas of one byte for a texel,
the two font shaders, corners streamed into buffers, and the state the renderer sets around
a draw; only the filter of the atlas differs, which is the nearest texel here, so that every
pixel of a texel has one colour. A yellow glyph of 80 pixels at (100, 100) shows the L of the
atlas, 20 pixels to a texel. The atlas is then given anew with everything but the L filled,
and a cyan glyph at (300, 100) shows that, while the first glyph keeps the L it was drawn
with. 01-12-2026 */
void scene_program_text() {
    const unsigned char yellow[4] = {255, 255, 0, 255}, cyan[4] = {0, 255, 255, 255};
    GLuint atlas = 0;
    glGenTextures(1, &atlas);
    glBindTexture(GL_TEXTURE_2D, atlas);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    const GLuint program = gl_test_program(FONT_VERTEX, FONT_FRAGMENT, nullptr);
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "tex"), 0);
    glUseProgram(0);
    glyph_buffer_t buffer = make_glyph_buffer();

    for (int glyph = 0; glyph < 2; glyph++) {
        upload_atlas(atlas, glyph == 1);
        glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_ALPHA_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBindTexture(GL_TEXTURE_2D, atlas);
        glUseProgram(program);
        submit_glyph(&buffer, 100 + 200 * (float)glyph, 100, 80, glyph ? cyan : yellow);
        glUseProgram(0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glPopAttrib();
    }
    glDeleteVertexArrays(1, &buffer.array);
    glDeleteBuffers(1, &buffer.vertices);
    glDeleteBuffers(1, &buffer.indices);
    glDeleteTextures(1, &atlas);
    glDeleteProgram(program);
}

} // namespace

const gl_test_scene_t GL_TEST_TEXT_SCENES[] = {
    {"program_answers", scene_program_answers},
    {"program_text", scene_program_text},
};

const int GL_TEST_TEXT_SCENE_COUNT = std::size(GL_TEST_TEXT_SCENES);
