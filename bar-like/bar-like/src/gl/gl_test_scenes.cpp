/**
 * @file gl_test_scenes.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds small,
 * fixed scenes of old-style OpenGL drawing, each made through the same OpenGL functions Recoil
 * calls, so that a test can check what the layer and the renderer make of them without a match,
 * and it finds a scene of any of the files of scenes by its name. Every scene draws in pixels
 * of the window, counted from its lower left corner, and the tests of tests/gl/ know where each
 * shape must appear. 01-12-2026
 */

#include <cstring>

#include <glad/glad.h>

#include "gl_layer.h"
#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_test_scenes.h"

/* The numbers the test gave for its scenes. 02-12-2026 */
static std::vector<float> test_numbers;

void gl_layer_test_numbers(const float *numbers, int count) {
    test_numbers.assign(numbers, numbers + count);
}

const std::vector<float> &gl_test_numbers() {
    return test_numbers;
}

void gl_test_quad(float x0, float y0, float x1, float y1) {
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(x0, y0);
    glTexCoord2f(1, 0); glVertex2f(x1, y0);
    glTexCoord2f(1, 1); glVertex2f(x1, y1);
    glTexCoord2f(0, 1); glVertex2f(x0, y1);
    glEnd();
}

namespace {

/* The short name the scenes of this file draw their rectangles by. 01-12-2026 */
void quad(float x0, float y0, float x1, float y1) {
    gl_test_quad(x0, y0, x1, y1);
}

/* A red triangle with its right angle at (100, 100) and legs of 200 pixels. 01-12-2026 */
void scene_triangle() {
    glColor3f(1, 0, 0);
    glBegin(GL_TRIANGLES);
    glVertex2f(100, 100);
    glVertex2f(300, 100);
    glVertex2f(100, 300);
    glEnd();
}

/* A green square from (400, 100) to (600, 300), given as GL_QUADS, and beside it a blue
rectangle from (650, 100) to (700, 300), given through glRectf. 01-12-2026 */
void scene_quads() {
    glColor3f(0, 1, 0);
    glBegin(GL_QUADS);
    glVertex2f(400, 100);
    glVertex2f(600, 100);
    glVertex2f(600, 300);
    glVertex2f(400, 300);
    glEnd();
    glColor4ub(0, 0, 255, 255);
    glRectf(650, 100, 700, 300);
}

/* A white line loop around the square from (1000.5, 500.5) to (1100.5, 600.5); the halves put
the lines through the middles of pixels. 01-12-2026 */
void scene_line_loop() {
    glColor3f(1, 1, 1);
    glBegin(GL_LINE_LOOP);
    glVertex2f(1000.5f, 500.5f);
    glVertex2f(1100.5f, 500.5f);
    glVertex2f(1100.5f, 600.5f);
    glVertex2f(1000.5f, 600.5f);
    glEnd();
}

/* Three stippled lines, each through the middles of pixels. A white one from x = 100 to 420
at y = 300, whose pattern draws 8 pixels and leaves 8 out, beginning with a dash. A yellow one
at y = 340, whose pattern leaves out and draws by turns, each bit standing for 4 pixels,
beginning with a gap. A cyan strip at y = 380 of two lines of 12 pixels with the first
pattern, which runs on from the first line into the second: 8 pixels drawn, 8 left out, 8
drawn. 01-12-2026 */
void scene_stipple() {
    glEnable(GL_LINE_STIPPLE);
    glLineStipple(1, 0x00FF);
    glColor3f(1, 1, 1);
    glBegin(GL_LINES);
    glVertex2f(100, 300.5f);
    glVertex2f(420, 300.5f);
    glEnd();
    glLineStipple(4, 0xAAAA);
    glColor3f(1, 1, 0);
    glBegin(GL_LINES);
    glVertex2f(100, 340.5f);
    glVertex2f(420, 340.5f);
    glEnd();
    glLineStipple(1, 0x00FF);
    glColor3f(0, 1, 1);
    glBegin(GL_LINE_STRIP);
    glVertex2f(100, 380.5f);
    glVertex2f(112, 380.5f);
    glVertex2f(124, 380.5f);
    glEnd();
    glDisable(GL_LINE_STIPPLE);
}

/* Makes a texture of two by two pixels, sampled without filtering, and leaves it bound.
01-12-2026 */
GLuint small_texture(GLint internal, GLenum format, const unsigned char *pixels) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, internal, 2, 2, 0, format, GL_UNSIGNED_BYTE, pixels);
    return texture;
}

/* Two textured squares of 200 pixels. The first, at (700, 100), has a texture whose lower row
is red and green and whose upper row is blue and white. The second, at (950, 100), has a
texture given as three bytes a pixel with rows that are not padded: yellow and cyan below,
magenta and grey above; its upper right pixel is then replaced by black. The white colour of
the draw leaves the colours of the textures as they are. 01-12-2026 */
void scene_textured() {
    const unsigned char first[] = {255, 0, 0, 255, 0, 255, 0, 255,
            0, 0, 255, 255, 255, 255, 255, 255};
    const unsigned char second[] = {255, 255, 0, 0, 255, 255,
            255, 0, 255, 128, 128, 128};
    const unsigned char black[] = {0, 0, 0};
    glEnable(GL_TEXTURE_2D);
    glColor3f(1, 1, 1);
    GLuint textures[2];
    textures[0] = small_texture(GL_RGBA8, GL_RGBA, first);
    quad(700, 100, 900, 300);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    textures[1] = small_texture(GL_RGB8, GL_RGB, second);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 1, 1, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, black);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    quad(950, 100, 1150, 300);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(2, textures);
}

/* Makes a texture of four by four pixels from one block of an S3TC format, sampled without
filtering, and leaves it bound. 01-12-2026 */
GLuint block_texture(GLenum format, const unsigned char *block, GLsizei size) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glCompressedTexImage2D(GL_TEXTURE_2D, 0, format, 4, 4, 0, size, block);
    return texture;
}

/* Two squares of 200 pixels with textures given compressed. The first, at (100, 100), is one
block of DXT1 whose rows are red, blue, red and blue from the bottom. The second, at
(400, 100), is one block of DXT5, green all over, opaque in its two lower rows and fully
see-through in its two upper ones; it is blended by its alpha. 01-12-2026 */
void scene_compressed() {
    const unsigned char dxt1[] = {0x00, 0xF8, 0x1F, 0x00, 0x00, 0x55, 0x00, 0x55};
    const unsigned char dxt5[] = {0xFF, 0x00, 0x00, 0x00, 0x00, 0x49, 0x92, 0x24,
            0xE0, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    glEnable(GL_TEXTURE_2D);
    glColor3f(1, 1, 1);
    GLuint textures[2];
    textures[0] = block_texture(GL_COMPRESSED_RGB_S3TC_DXT1_EXT, dxt1, sizeof(dxt1));
    quad(100, 100, 300, 300);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    textures[1] = block_texture(GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, dxt5, sizeof(dxt5));
    quad(400, 100, 600, 300);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(2, textures);
}

/* An opaque blue square from (100, 400) to (300, 600), and a red square of half opacity from
(200, 400) to (400, 600), blended over it by its alpha. 01-12-2026 */
void scene_blend() {
    glColor3f(0, 0, 1);
    quad(100, 400, 300, 600);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1, 0, 0, 0.5f);
    quad(200, 400, 400, 600);
}

/* A square from (450, 350) to (650, 550) in the colour (51, 102, 153), of which the scissor
box lets through only the part from (500, 400) to (550, 450). 01-12-2026 */
void scene_scissor() {
    glEnable(GL_SCISSOR_TEST);
    glScissor(500, 400, 50, 50);
    glColor3f(0.2f, 0.4f, 0.6f);
    quad(450, 350, 650, 550);
}

/* Shapes that the matrix stack moves. A translation to (600, 400) and a scale of 2 by 3 put
a yellow square of 50 on the rectangle from (600, 400) to (700, 550). Inside a push, a further
translation of 100 puts a cyan square of 10 at (800, 400), 20 wide and 30 tall. After the pop,
a magenta square of 10 given at (0, 60) lands at (600, 580), which shows the translation of
100 is gone. A white bar of 100 by 20, turned a quarter turn around (1000, 400), stands on
the rectangle from (980, 400) to (1000, 500). 01-12-2026 */
void scene_matrix() {
    glTranslatef(600, 400, 0);
    glScalef(2, 3, 1);
    glColor3f(1, 1, 0);
    quad(0, 0, 50, 50);
    glPushMatrix();
    glTranslatef(100, 0, 0);
    glColor3f(0, 1, 1);
    quad(0, 0, 10, 10);
    glPopMatrix();
    glColor3f(1, 0, 1);
    quad(0, 60, 10, 70);

    glLoadIdentity();
    glTranslatef(1000, 400, 0);
    glRotatef(90, 0, 0, 1);
    glColor3f(1, 1, 1);
    quad(0, 0, 100, 20);
}

/* A display list that draws a square of 40 in the current colour, called at (100, 640) and
at (200, 640) in orange, and once more through a second list that sets the colour to cyan and
moves a further 100 to the right before it calls the first. Making the lists draws nothing.
01-12-2026 */
void scene_list() {
    const GLfloat cyan[] = {0, 1, 1, 1};
    const GLuint lists = glGenLists(2);
    glColor3f(1, 0.5f, 0);
    glNewList(lists, GL_COMPILE);
    quad(0, 0, 40, 40);
    glEndList();
    glNewList(lists + 1, GL_COMPILE);
    glColor4fv(cyan);
    glTranslatef(100, 0, 0);
    glCallList(lists);
    glEndList();

    glTranslatef(100, 640, 0);
    glCallList(lists);
    glTranslatef(100, 0, 0);
    glCallList(lists);
    glCallList(lists + 1);
    glDeleteLists(lists, 2);
}

/* Three orange squares of 50 at x = 900, drawn with culling on. The first, at y = 400, turns
counter-clockwise and shows. The second, at y = 460, turns clockwise, so it is a back face and
is left out. The third, at y = 520, turns clockwise while clockwise is declared the front, and
shows. 01-12-2026 */
void scene_cull() {
    glEnable(GL_CULL_FACE);
    glColor3f(1, 0.5f, 0);
    quad(900, 400, 950, 450);
    glBegin(GL_QUADS);
    glVertex2f(900, 460);
    glVertex2f(900, 510);
    glVertex2f(950, 510);
    glVertex2f(950, 460);
    glEnd();
    glFrontFace(GL_CW);
    glBegin(GL_QUADS);
    glVertex2f(900, 520);
    glVertex2f(900, 570);
    glVertex2f(950, 570);
    glVertex2f(950, 520);
    glEnd();
}

/* Draws a rectangle at a depth. 01-12-2026 */
void quad_at(float x0, float y0, float x1, float y1, float z) {
    glBegin(GL_QUADS);
    glVertex3f(x0, y0, z);
    glVertex3f(x1, y0, z);
    glVertex3f(x1, y1, z);
    glVertex3f(x0, y1, z);
    glEnd();
}

/* Shapes that the depth test orders. A yellow rectangle from (700, 400) to (850, 520) is
drawn very near, and the depth is cleared after it, so it hides nothing that follows. A green
square from (700, 400) to (800, 500) is drawn near, and then a blue one from (750, 400) to
(850, 500) farther away: where the two overlap, the green one stays. 01-12-2026 */
void scene_depth() {
    glEnable(GL_DEPTH_TEST);
    glColor3f(1, 1, 0);
    quad_at(700, 400, 850, 520, 0.9f);
    glClear(GL_DEPTH_BUFFER_BIT);
    glColor3f(0, 1, 0);
    quad_at(700, 400, 800, 500, 0.5f);
    glColor3f(0, 0, 1);
    quad_at(750, 400, 850, 500, -0.5f);
}

/* A scene that draws nothing, for a frame to compare the others with. 01-12-2026 */
void scene_empty() {
}

const gl_test_scene_t SCENES[] = {
    {"empty", scene_empty},
    {"triangle", scene_triangle},
    {"quads", scene_quads},
    {"line_loop", scene_line_loop},
    {"stipple", scene_stipple},
    {"textured", scene_textured},
    {"compressed", scene_compressed},
    {"blend", scene_blend},
    {"scissor", scene_scissor},
    {"matrix", scene_matrix},
    {"list", scene_list},
    {"cull", scene_cull},
    {"depth", scene_depth},
};

/* Tells the layer the size of the window the scene is drawn for, and loads the layer when
RecoilEngine has not done so, as in a program started without a match. 01-12-2026 */
void load_layer(int width, int height) {
    gl_layer_set_window_size(width, height);
    if (GLVersion.major == 0)
        gladLoadGL();
}

/* Saves the state and sets what every scene starts from: a window cleared of what the scene
before left in it and then given the scene of bar-like, as RecoilEngine clears its window at
the start of a frame and then asks for its ground, a viewport over the whole window, and
matrices under which a position is a pixel counted from the lower left corner. 01-12-2026 */
void begin_scene(int width, int height) {
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    gl_layer_place_scene(nullptr);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, width, 0, height, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
}

void end_scene() {
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glPopAttrib();
}

/* Answers the scene of a name among the scenes of a list, or nullptr. 01-12-2026 */
const gl_test_scene_t *find_scene(const char *name, const gl_test_scene_t *scenes, int count) {
    for (int i = 0; i < count; i++) {
        if (strcmp(scenes[i].name, name) == 0)
            return &scenes[i];
    }
    return nullptr;
}

} // namespace

int gl_layer_test_scene(const char *name, int width, int height) {
    /* The lists of scenes, the ones of this file first. 01-12-2026 */
    const std::pair<const gl_test_scene_t *, int> lists[] = {
        {SCENES, (int)std::size(SCENES)},
        {GL_TEST_TARGET_SCENES, GL_TEST_TARGET_SCENE_COUNT},
        {GL_TEST_WINDOW_SCENES, GL_TEST_WINDOW_SCENE_COUNT},
        {GL_TEST_PROGRAM_SCENES, GL_TEST_PROGRAM_SCENE_COUNT},
        {GL_TEST_FEED_SCENES, GL_TEST_FEED_SCENE_COUNT},
        {GL_TEST_SHADER_SCENES, GL_TEST_SHADER_SCENE_COUNT},
        {GL_TEST_TEXT_SCENES, GL_TEST_TEXT_SCENE_COUNT},
        {GL_TEST_STORE_SCENES, GL_TEST_STORE_SCENE_COUNT},
        {GL_TEST_KIND_SCENES, GL_TEST_KIND_SCENE_COUNT},
        {GL_TEST_GEOMETRY_SCENES, GL_TEST_GEOMETRY_SCENE_COUNT},
        {GL_TEST_SHADING_SCENES, GL_TEST_SHADING_SCENE_COUNT},
        {GL_TEST_FORMAT_SCENES, GL_TEST_FORMAT_SCENE_COUNT},
        {GL_TEST_LEVEL_SCENES, GL_TEST_LEVEL_SCENE_COUNT},
        {GL_TEST_GROUND_SCENES, GL_TEST_GROUND_SCENE_COUNT},
    };
    const gl_test_scene_t *scene = nullptr;
    for (size_t i = 0; i < std::size(lists) && !scene; i++)
        scene = find_scene(name, lists[i].first, lists[i].second);
    if (!scene)
        return -1;
    load_layer(width, height);
    begin_scene(width, height);
    scene->draw();
    end_scene();
    gl_frame_swap();
    return 0;
}
