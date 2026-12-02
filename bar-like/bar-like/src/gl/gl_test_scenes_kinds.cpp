/**
 * @file gl_test_scenes_kinds.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * scenes that draw with textures of other kinds than one 2D image of colour: the six faces
 * of a cube, the slices of a 3D texture, a texture with smaller levels, and a texture of
 * depth that was drawn into, read as depth and through a sampler that compares; and the
 * scenes that draw into other targets than one 2D texture: into the faces of a cube, and
 * into two textures at once. Every scene draws squares of 60 pixels in a row, in pixels of
 * the window counted from its lower left corner; tests/gl/kinds.lua knows their colours.
 * 01-12-2026
 */

#include <algorithm>
#include <vector>

#include <glad/glad.h>

#include "gl_layer/gl_test_scenes.h"

namespace {

const char *const KIND_VERTEX =
        "#version 330\n"
        "layout(location = 0) in vec2 pos;\n"
        "uniform mat4 mvp;\n"
        "uniform vec2 shift;\n"
        "out vec2 at;\n"
        "void main() { at = pos; gl_Position = mvp * vec4(pos * 60.0 + shift, 0.0, 1.0); }\n";

const char *const CUBE_FRAGMENT =
        "#version 330\n"
        "uniform samplerCube faces;\n"
        "uniform vec3 toward;\n"
        "out vec4 frag;\n"
        "void main() { frag = texture(faces, toward); }\n";

const char *const SOLID_FRAGMENT =
        "#version 330\n"
        "uniform sampler3D slices;\n"
        "uniform float deep;\n"
        "in vec2 at;\n"
        "out vec4 frag;\n"
        "void main() { frag = texture(slices, vec3(at, deep)); }\n";

const char *const FLAT_FRAGMENT =
        "#version 330\n"
        "uniform sampler2D image;\n"
        "in vec2 at;\n"
        "out vec4 frag;\n"
        "void main() { frag = vec4(texture(image, at).rgb, 1.0); }\n";

const char *const SHADOW_FRAGMENT =
        "#version 330\n"
        "uniform sampler2DShadow shadow;\n"
        "uniform float depth;\n"
        "in vec2 at;\n"
        "out vec4 frag;\n"
        "void main() { frag = vec4(vec3(texture(shadow, vec3(at, depth))), 1.0); }\n";

/* What a scene draws with: a program, and the vertex array of a unit square with its
buffer. 01-12-2026 */
struct setup_t {
    GLuint program = 0;
    GLuint array = 0;
    GLuint buffer = 0;
};

setup_t begin(const char *fragment) {
    const float corners[] = {0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1};
    setup_t setup;
    glGenVertexArrays(1, &setup.array);
    glBindVertexArray(setup.array);
    glGenBuffers(1, &setup.buffer);
    glBindBuffer(GL_ARRAY_BUFFER, setup.buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    setup.program = gl_test_program(KIND_VERTEX, fragment, nullptr);
    gl_test_use(setup.program);
    return setup;
}

void end(const setup_t &setup) {
    glUseProgram(0);
    glBindVertexArray(0);
    glDeleteVertexArrays(1, &setup.array);
    glDeleteBuffers(1, &setup.buffer);
    glDeleteProgram(setup.program);
}

/* Draws the square number `place` of the row at the height y; the squares lie 100 pixels
apart, and the first at x = 100. 01-12-2026 */
void square(const setup_t &setup, float place, float y) {
    glUniform2f(glGetUniformLocation(setup.program, "shift"), 100.0f + 100.0f * place, y);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

/* Six squares at y = 100, each in the colour of one face of a cube of one pixel a face:
red, green, blue, yellow, cyan and magenta for the faces toward +x, -x, +y, -y, +z and -z.
A seventh square is drawn with a cube sampler whose unit holds no cube, and is black.
01-12-2026 */
void scene_kind_cube() {
    const unsigned char colours[6][4] = {{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255},
            {255, 255, 0, 255}, {0, 255, 255, 255}, {255, 0, 255, 255}};
    const float toward[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1},
            {0, 0, -1}};
    GLuint cube = 0;
    glGenTextures(1, &cube);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cube);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    for (int face = 0; face < 6; face++)
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_RGBA8, 1, 1, 0, GL_RGBA,
                GL_UNSIGNED_BYTE, colours[face]);
    const setup_t setup = begin(CUBE_FRAGMENT);
    for (int face = 0; face < 6; face++) {
        glUniform3fv(glGetUniformLocation(setup.program, "toward"), 1, toward[face]);
        square(setup, face, 100);
    }
    glUniform1i(glGetUniformLocation(setup.program, "faces"), 5);
    square(setup, 6, 100);
    end(setup);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glDeleteTextures(1, &cube);
}

/* Two squares at y = 200 from a 3D texture of one pixel and two slices, the first red and
the second green: the first square reads the first slice and the second the other.
01-12-2026 */
void scene_kind_solid() {
    const unsigned char slices[2][4] = {{255, 0, 0, 255}, {0, 255, 0, 255}};
    GLuint solid = 0;
    glGenTextures(1, &solid);
    glBindTexture(GL_TEXTURE_3D, solid);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, 1, 1, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, slices);
    const setup_t setup = begin(SOLID_FRAGMENT);
    glUniform1f(glGetUniformLocation(setup.program, "deep"), 0.25f);
    square(setup, 0, 200);
    glUniform1f(glGetUniformLocation(setup.program, "deep"), 0.75f);
    square(setup, 1, 200);
    end(setup);
    glBindTexture(GL_TEXTURE_3D, 0);
    glDeleteTextures(1, &solid);
}

/* The side of the chessboard, in pixels. 01-12-2026 */
const int BOARD = 512;

/* Makes a texture whose pixels are black and white in turn, like a chessboard, sampled
without mixing texels, and leaves it bound. 01-12-2026 */
GLuint chessboard() {
    std::vector<unsigned char> pixels((size_t)BOARD * BOARD * 4, 255);
    for (int y = 0; y < BOARD; y++) {
        for (int x = 0; x < BOARD; x++) {
            const unsigned char shade = (x + y) % 2 ? 255 : 0;
            std::fill_n(pixels.begin() + ((size_t)y * BOARD + x) * 4, 3, shade);
        }
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, BOARD, BOARD, 0, GL_RGBA, GL_UNSIGNED_BYTE,
            pixels.data());
    return texture;
}

/* Three squares at y = 300 show a chessboard of 512 by 512 pixels on 60 pixels. The first
is drawn before the texture has smaller levels: every pixel of it is black or white. Then
the smaller levels are made and the filter reads the one that fits best, a level in which
the chessboard has run to grey: the second square, drawn with the program, and the third,
drawn by fixed function, are grey all over. 01-12-2026 */
void scene_kind_levels() {
    const GLuint texture = chessboard();
    const setup_t setup = begin(FLAT_FRAGMENT);
    square(setup, 0, 300);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
    square(setup, 1, 300);
    end(setup);
    glEnable(GL_TEXTURE_2D);
    glColor3f(1, 1, 1);
    gl_test_quad(300, 300, 360, 360);
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(1, &texture);
}

/* Makes a framebuffer object of 64 by 64 pixels whose depth is a texture, and draws into its
left half at a depth of a quarter; the right half keeps the farthest depth. The window's
framebuffer is bound afterwards, and the texture of depth is answered, bound and sampled
without mixing texels. 01-12-2026 */
GLuint depth_target(GLuint *colour, GLuint *framebuffer) {
    GLuint depth = 0;
    glGenTextures(1, colour);
    glBindTexture(GL_TEXTURE_2D, *colour);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenTextures(1, &depth);
    glBindTexture(GL_TEXTURE_2D, depth);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, 64, 64, 0, GL_DEPTH_COMPONENT,
            GL_UNSIGNED_INT, nullptr);
    glGenFramebuffers(1, framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, *framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *colour, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
    glPushAttrib(GL_VIEWPORT_BIT | GL_ENABLE_BIT);
    glViewport(0, 0, 64, 64);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    /* A position of z = -0.5 in clip space lands at a depth of a quarter. 01-12-2026 */
    glBegin(GL_QUADS);
    glVertex3f(-1, -1, -0.5f);
    glVertex3f(0, -1, -0.5f);
    glVertex3f(0, 1, -0.5f);
    glVertex3f(-1, 1, -0.5f);
    glEnd();
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return depth;
}

/* Four squares at y = 400 read a texture of depth whose left half holds a quarter and whose
right half the farthest depth. The first reads the depth as a colour: its left half is a
dark grey of a quarter and its right half white. The texture is then told to compare, and
the second square compares a depth of a half with it: the left half, which lies nearer than
that, is black, and the right half white. The third compares a depth of an eighth, which
lies nearer than both halves, and is white all over. The fourth compares through a sampler
whose unit holds no texture, and is white. 01-12-2026 */
void scene_kind_depth() {
    GLuint colour = 0, framebuffer = 0;
    const GLuint depth = depth_target(&colour, &framebuffer);
    setup_t setup = begin(FLAT_FRAGMENT);
    square(setup, 0, 400);
    end(setup);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    setup = begin(SHADOW_FRAGMENT);
    glUniform1f(glGetUniformLocation(setup.program, "depth"), 0.5f);
    square(setup, 1, 400);
    glUniform1f(glGetUniformLocation(setup.program, "depth"), 0.125f);
    square(setup, 2, 400);
    glUniform1i(glGetUniformLocation(setup.program, "shadow"), 5);
    glUniform1f(glGetUniformLocation(setup.program, "depth"), 0.5f);
    square(setup, 3, 400);
    end(setup);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &colour);
    glDeleteTextures(1, &depth);
}

/* Six squares at y = 500 from a cube whose faces were drawn into, one after the other,
through a framebuffer object: each face is cleared to a colour of its own, red, green, blue,
yellow, cyan and black, and the last is then covered by a magenta rectangle of fixed
function. 01-12-2026 */
void scene_kind_cube_target() {
    const float colours[6][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 0}, {0, 1, 1}, {0, 0, 0}};
    const float toward[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1},
            {0, 0, -1}};
    GLuint cube = 0, framebuffer = 0;
    glGenTextures(1, &cube);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cube);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    for (int face = 0; face < 6; face++)
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_RGBA8, 16, 16, 0, GL_RGBA,
                GL_UNSIGNED_BYTE, nullptr);
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glPushAttrib(GL_VIEWPORT_BIT | GL_COLOR_BUFFER_BIT);
    glViewport(0, 0, 16, 16);
    for (int face = 0; face < 6; face++) {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, cube, 0);
        glClearColor(colours[face][0], colours[face][1], colours[face][2], 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glColor3f(1, 0, 1);
    gl_test_quad(-1, -1, 1, 1);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    const setup_t setup = begin(CUBE_FRAGMENT);
    for (int face = 0; face < 6; face++) {
        glUniform3fv(glGetUniformLocation(setup.program, "toward"), 1, toward[face]);
        square(setup, face, 500);
    }
    end(setup);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &cube);
}

const char *const TWO_FRAGMENT =
        "#version 330\n"
        "layout(location = 0) out vec4 first;\n"
        "layout(location = 1) out vec4 second;\n"
        "void main() { first = vec4(1.0, 0.0, 0.0, 1.0); second = vec4(0.0, 1.0, 0.0, 1.0); }\n";

const char *const ONE_FRAGMENT =
        "#version 330\n"
        "out vec4 only;\n"
        "void main() { only = vec4(1.0, 1.0, 0.0, 1.0); }\n";

/* Makes a texture of 60 by 60 pixels without pixels, sampled without mixing texels.
01-12-2026 */
GLuint empty_texture() {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 60, 60, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    return texture;
}

/* Two textures of 60 pixels are drawn into at once through one framebuffer object, and
then shown at y = 600, the first at x = 100 and the second at x = 200. Both are cleared to
blue. A program with two outputs draws over their left third: red into the first and green
into the second. A program with one output draws over their right third: yellow into the
first, and the second keeps its blue there. 01-12-2026 */
void scene_kind_two_targets() {
    const GLuint textures[2] = {empty_texture(), empty_texture()};
    const GLenum buffers[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    GLuint framebuffer = 0;
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    for (int i = 0; i < 2; i++)
        glFramebufferTexture2D(GL_FRAMEBUFFER, buffers[i], GL_TEXTURE_2D, textures[i], 0);
    glDrawBuffers(2, buffers);
    glPushAttrib(GL_VIEWPORT_BIT | GL_COLOR_BUFFER_BIT);
    glViewport(0, 0, 60, 60);
    glClearColor(0, 0, 1, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, 180, 0, 60, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    setup_t setup = begin(TWO_FRAGMENT);
    square(setup, -1, 0);
    end(setup);
    setup = begin(ONE_FRAGMENT);
    square(setup, 0.2f, 0);
    end(setup);
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    glEnable(GL_TEXTURE_2D);
    glColor3f(1, 1, 1);
    for (int i = 0; i < 2; i++) {
        glBindTexture(GL_TEXTURE_2D, textures[i]);
        gl_test_quad(100.0f + 100.0f * i, 600, 160.0f + 100.0f * i, 660);
    }
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(2, textures);
}

} // namespace

const gl_test_scene_t GL_TEST_KIND_SCENES[] = {
    {"kind_cube", scene_kind_cube},
    {"kind_solid", scene_kind_solid},
    {"kind_levels", scene_kind_levels},
    {"kind_depth", scene_kind_depth},
    {"kind_cube_target", scene_kind_cube_target},
    {"kind_two_targets", scene_kind_two_targets},
};

const int GL_TEST_KIND_SCENE_COUNT = std::size(GL_TEST_KIND_SCENES);
