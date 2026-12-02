#ifndef GL_LAYER_H
#define GL_LAYER_H

/**
 * @file gl_layer.h
 * This header declares what the rest of bar-like asks of its OpenGL layer. The layer, written
 * in src/gl/, is bar-like's own implementation of the OpenGL functions that RecoilEngine and
 * the game Beyond All Reason draw with: Recoil's code calls it where it would call a driver.
 * The layer keeps a model of the OpenGL state, answers queries from it, counts every call, and
 * records the drawing, of the old style and with shader programs, aimed at the window or at a
 * texture, as frames, which gl_layer/gl_frame.h hands to the renderer. In a program that was
 * linked without the layer the functions below do nothing. 01-12-2026
 */

#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * gl_layer_present answers whether the program was linked with the layer. 01-12-2026
 *
 * @return 1 in the program that has the layer and 0 in one that has not.
 */
int gl_layer_present();

/**
 * gl_layer_set_window_size tells the layer the size of the window of bar-like, which is the
 * size RecoilEngine is told its own window and display have, and the size of the picture
 * that what OpenGL draws into its window lands in. It is called before Recoil starts, and
 * again when the size changes; what the picture held is lost then. 01-12-2026
 *
 * @param width, height  The size of the window, in pixels.
 */
void gl_layer_set_window_size(int width, int height);

/**
 * gl_layer_test_scene draws one of the test scenes of the layer: a small, fixed piece of
 * OpenGL drawing, made through the same functions RecoilEngine calls, and finished
 * as a frame for the renderer. It lets a test check the layer without a match. The scenes are
 * listed in the files src/gl/gl_test_scenes*.cpp. The layer is told the size as the size of
 * the window. 01-12-2026
 *
 * @param name           The name of the scene, such as "triangle".
 * @param width, height  The size of the window the scene is drawn for, in pixels.
 *
 * @return 0 when the scene was drawn, and -1 for a name that is not a scene's or in a program
 *         without the layer.
 */
int gl_layer_test_scene(const char *name, int width, int height);

struct gl_frame_ground_t;
struct gl_frame_fog_t;

/**
 * gl_layer_place_scene tells the layer that the scene of bar-like belongs here in the order
 * of OpenGL's drawing: into the framebuffer that is bound for drawing now, over the viewport
 * and inside the scissor box as they stand, after everything OpenGL drew so far in this frame
 * and before what it draws next. The scene is drawn by bar-like's own renderer, so the layer
 * only records the place, and the renderer puts the picture of the scene there, colour and
 * depth, when it replays the frame. RecoilEngine's ground drawer calls it where Recoil's own
 * ground would be drawn. A framebuffer that is not served, or one without a single 2D picture
 * of colour, takes no scene, and the call is counted as left out. In a program without the
 * layer the call does nothing. 02-12-2026
 *
 * @param fog  The fog the scene is seen through, which fades the colour of what the scene
 *             drew by its distance from the eye, or null for none; it is declared in
 *             gl_layer/gl_frame_placed.h.
 */
void gl_layer_place_scene(const gl_frame_fog_t *fog);

/**
 * gl_layer_test_numbers gives the test scenes of the layer numbers that only the test
 * knows, such as the matrix its camera draws with; a scene drawn afterwards reads them. In
 * a program without the layer the call does nothing. 02-12-2026
 *
 * @param numbers  The numbers, which are copied.
 * @param count    How many they are.
 */
void gl_layer_test_numbers(const float *numbers, int count);


/**
 * gl_layer_place_ground tells the layer that the ground of bar-like, alone, belongs here in
 * the order of OpenGL's drawing, as gl_layer_place_scene tells it of the whole scene: into
 * the framebuffer that is bound for drawing now, over the viewport and inside the scissor
 * box as they stand. Where the ground is seen, each picture of colour the framebuffer draws
 * into gets what `ground` names for it, and the picture of depth gets the depth of the
 * ground; elsewhere the pictures keep what they hold. RecoilEngine's ground drawer calls it
 * where Recoil's own ground would be drawn into the pictures a game reads the ground from.
 * A framebuffer that is not served, one without a 2D picture of colour and one with more
 * pictures of colour than GL_FRAME_GROUND_PICTURES takes no ground, and the call is counted
 * as left out. In a program without the layer the call does nothing. 02-12-2026
 *
 * @param ground  What each picture of colour takes, declared in
 *                gl_layer/gl_frame_placed.h.
 */
void gl_layer_place_ground(const gl_frame_ground_t &ground);

/**
 * gl_layer_frame_end tells the layer that a frame of the caller has ended. The calls counted
 * since the previous end are kept as the calls of one frame. 01-12-2026
 */
void gl_layer_frame_end();

/**
 * gl_layer_frame_nanos answers how long the OpenGL functions took in the last frame that
 * ended, which is the time RecoilEngine and the game spent inside the layer while they drew
 * that frame. 01-12-2026
 *
 * @return The nanoseconds, and 0 in a program without the layer.
 */
uint64_t gl_layer_frame_nanos();

/**
 * gl_layer_call_time_t tells of one OpenGL function over a stretch of the run: its name, how
 * many times it was called and how many nanoseconds were spent inside it. 02-12-2026
 */
struct gl_layer_call_time_t {
    const char *name;
    uint64_t calls;
    uint64_t nanos;
};

/**
 * gl_layer_times_mark begins a stretch of the run whose calls of OpenGL functions
 * gl_layer_times_since_mark tells of. In a program without the layer it does nothing.
 * 02-12-2026
 */
void gl_layer_times_mark();

/**
 * gl_layer_times_since_mark answers the OpenGL functions that took the most time since the
 * last call of gl_layer_times_mark, or since the program started when there was none, the
 * most costly first. 02-12-2026
 *
 * @param most  The most functions that are answered.
 *
 * @return The functions that took any time, and none in a program without the layer.
 */
std::vector<gl_layer_call_time_t> gl_layer_times_since_mark(size_t most);

/**
 * gl_layer_write_counts writes how many times each OpenGL function was called, most called
 * first, and how long the most costly ones took, over the whole run and in the last frame
 * that ended, to the file
 * `test_run/gl_calls.txt` under the directory the program was started in. 01-12-2026
 *
 * @return 0 when the file was written and -1 when it could not be, or when the program has no
 *         layer.
 */
int gl_layer_write_counts();

/**
 * gl_layer_pixel_bytes answers how many bytes of pixels of textures the layer holds in memory
 * now. The pixels of a texture go to the card when it is first drawn with, and the layer
 * holds them no longer then. 01-12-2026
 *
 * @return The bytes, and 0 in a program without the layer.
 */
uint64_t gl_layer_pixel_bytes();

/**
 * gl_layer_program_counts answers how many times OpenGL was asked to link a shader program
 * since the program started, and how many of those programs were translated for the
 * renderer; the draws of the others are left out. 01-12-2026
 *
 * @param linked      Where the count of links is written.
 * @param translated  Where the count of translated programs is written.
 */
void gl_layer_program_counts(uint64_t *linked, uint64_t *translated);

#endif
