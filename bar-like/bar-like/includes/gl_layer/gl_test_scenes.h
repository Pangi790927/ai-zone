#ifndef GL_TEST_SCENES_H
#define GL_TEST_SCENES_H

/**
 * @file gl_test_scenes.h
 * This header is internal to the test scenes of the OpenGL layer, which are test support and
 * no part of the layer's work for RecoilEngine. It declares what the files of scenes share.
 * 01-12-2026
 */

#include <vector>

/**
 * gl_test_scene_t is one test scene: its name and the function that draws it through the
 * OpenGL functions, in pixels of the window counted from its lower left corner. 01-12-2026
 */
struct gl_test_scene_t {
    const char *name;
    void (*draw)();
};

/**
 * gl_test_quad draws a rectangle as a quad in the current colour, with texture coordinates
 * that run from 0 to 1 over it. 01-12-2026
 *
 * @param x0, y0  Its lower left corner.
 * @param x1, y1  Its upper right corner.
 */
void gl_test_quad(float x0, float y0, float x1, float y1);

/**
 * gl_test_program makes a shader program from the sources of a vertex and a fragment shader,
 * the way RecoilEngine does: each shader is deleted right after it is attached, before the
 * program is linked. 01-12-2026
 *
 * @param vertex, fragment  The sources.
 * @param geometry          The source of a geometry shader, or null for none.
 *
 * @return The name of the linked program.
 */
unsigned gl_test_program(const char *vertex, const char *fragment, const char *geometry);

/**
 * gl_test_use binds a program and gives its uniform `mvp`, when it has one, the product of
 * the matrices on top of the projection and the modelview stacks. 01-12-2026
 */
void gl_test_use(unsigned program);

/**
 * gl_test_square writes the six corners of a square as two triangles, five floats for each
 * corner: its place and a colour. 01-12-2026
 *
 * @param out      Where the 30 floats are written.
 * @param x, y     The lower left corner.
 * @param size     The length of a side.
 * @param r, g, b  The colour of every corner.
 */
void gl_test_square(float *out, float x, float y, float size, float r, float g, float b);

/**
 * gl_test_numbers answers the numbers the test gave for its scenes with
 * gl_layer_test_numbers; none when it gave none. 02-12-2026
 */
const std::vector<float> &gl_test_numbers();

/* The sources of a program that draws corners of two floats at location 0 with a colour of
three floats at location 1, through the uniform matrix `mvp`, multiplied by the uniform
colour `tint`. 01-12-2026 */
extern const char *const GL_TEST_PLAIN_VERTEX;
extern const char *const GL_TEST_PLAIN_FRAGMENT;

/* The scenes that draw into textures and test the pictures of the window, in
src/gl/gl_test_scenes_targets.cpp and src/gl/gl_test_scenes_window.cpp, and the ones that
draw with shader programs, in src/gl/gl_test_scenes_programs.cpp,
src/gl/gl_test_scenes_feeds.cpp, src/gl/gl_test_scenes_shaders.cpp,
src/gl/gl_test_scenes_text.cpp, src/gl/gl_test_scenes_stores.cpp,
src/gl/gl_test_scenes_kinds.cpp and src/gl/gl_test_scenes_geometry.cpp, the ones that
test lighting and fog, in src/gl/gl_test_scenes_shading.cpp, the ones that test wide
formats, in src/gl/gl_test_scenes_formats.cpp, the ones that test smaller levels, copies
of depth and other things a match asked for, in src/gl/gl_test_scenes_levels.cpp, and the
ones that test the ground of bar-like put into several pictures, in
src/gl/gl_test_scenes_ground.cpp. 02-12-2026 */
extern const gl_test_scene_t GL_TEST_TARGET_SCENES[];
extern const int GL_TEST_TARGET_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_WINDOW_SCENES[];
extern const int GL_TEST_WINDOW_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_PROGRAM_SCENES[];
extern const int GL_TEST_PROGRAM_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_FEED_SCENES[];
extern const int GL_TEST_FEED_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_SHADER_SCENES[];
extern const int GL_TEST_SHADER_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_TEXT_SCENES[];
extern const int GL_TEST_TEXT_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_STORE_SCENES[];
extern const int GL_TEST_STORE_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_KIND_SCENES[];
extern const int GL_TEST_KIND_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_GEOMETRY_SCENES[];
extern const int GL_TEST_GEOMETRY_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_SHADING_SCENES[];
extern const int GL_TEST_SHADING_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_FORMAT_SCENES[];
extern const int GL_TEST_FORMAT_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_LEVEL_SCENES[];
extern const int GL_TEST_LEVEL_SCENE_COUNT;
extern const gl_test_scene_t GL_TEST_GROUND_SCENES[];
extern const int GL_TEST_GROUND_SCENE_COUNT;

#endif
