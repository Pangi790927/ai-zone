#ifndef GL_DRAW_COMPOSER_H
#define GL_DRAW_COMPOSER_H

#include "bar_like_composer.h"

/**
 * gl_draw_register_meta gives Lua the renderer that shows, in the window of bar-like, what
 * RecoilEngine and the game draw with OpenGL. The OpenGL layer of bar-like records that
 * drawing as frames (see gl_layer/gl_frame.h). The renderer replays every frame once with
 * Vulkan, into pictures of its own that keep their content: one for every texture OpenGL
 * draws into, and one for OpenGL's window, which it then shows. The scene of bar-like and
 * its ground alone are drawn by bar-like's own renderer into pictures that the renderer
 * keeps too, and those are put into the pictures of OpenGL where a frame asks for them, so
 * that OpenGL's drawing and the scene share one picture and one depth. In a program without
 * the layer there are no frames, and the renderer draws nothing. 02-12-2026
 *
 * | Lua function                         | What it does                                      |
 * |--------------------------------------|---------------------------------------------------|
 * | vc.gl_draw_init(dev, cp, rp,         | It makes the renderer for a device, a command     |
 * |                 shaders)             | pool and the render pass of the swapchain.        |
 * |                                      | `shaders` lists four: the vertex shader of a draw |
 * |                                      | that covers a picture, the fragment shader that   |
 * |                                      | shows OpenGL's window, the one that puts the      |
 * |                                      | scene into a picture of OpenGL, and the one that  |
 * |                                      | puts the ground into the pictures of a target of  |
 * |                                      | OpenGL.                                           |
 * | vc.gl_scene_begin(cbuff, picture,    | It begins the render pass of one of the pictures  |
 * |                   r, g, b)           | OpenGL's drawing takes from bar-like, cleared to  |
 * |                                      | the colour (r, g, b), given as linear light, and  |
 * |                                      | answers true; the caller draws with the pipelines |
 * |                                      | of the swapchain's render pass and then calls     |
 * |                                      | gl_scene_end. `picture` is "scene" for the whole  |
 * |                                      | scene, "ground" for the ground alone, and         |
 * |                                      | "normals" for the ground alone drawn with the     |
 * |                                      | direction it faces in the place of its colour. In |
 * |                                      | a program without the OpenGL layer it begins      |
 * |                                      | nothing and answers false. The command buffer     |
 * |                                      | must be outside a render pass, and the command    |
 * |                                      | buffer of the frame before must have finished on  |
 * |                                      | the card.                                         |
 * | vc.gl_scene_end(cbuff)               | It ends the render pass gl_scene_begin began,     |
 * |                                      | after which gl_replay can put that picture into   |
 * |                                      | the pictures of OpenGL.                           |
 * | vc.gl_replay(cbuff)                  | It records every frame OpenGL finished since the  |
 * |                                      | last call into the command buffer, each item into |
 * |                                      | the picture it is aimed at, and answers how many  |
 * |                                      | draws it recorded. Where a frame asks for the     |
 * |                                      | scene or for the ground, the pictures             |
 * |                                      | gl_scene_begin last began are put in; a picture   |
 * |                                      | that was never drawn is not. The command buffer   |
 * |                                      | must be outside a render pass, and the command    |
 * |                                      | buffer of the frame before must have finished on  |
 * |                                      | the card. The line width of the command buffer is |
 * |                                      | 1 afterwards.                                     |
 * | vc.gl_window_draw(cbuff)             | It records the one draw that shows the picture of |
 * |                                      | OpenGL's window over all of the render pass of    |
 * |                                      | the swapchain, which the command buffer must be   |
 * |                                      | inside of, and answers whether there was a        |
 * |                                      | picture to show. The viewport and the scissor box |
 * |                                      | of the command buffer are the whole picture       |
 * |                                      | afterwards.                                       |
 * | vc.gl_draw_stop()                    | It destroys the renderer. The device must be      |
 * |                                      | idle, and it must be called before the device     |
 * |                                      | ends.                                             |
 * | vc.gl_draw_stats()                   | It answers counts as a list of {name, count}. Of  |
 * |                                      | the last frame OpenGL finished: "items",          |
 * |                                      | "vertices", "program_draws", "store_writes" and   |
 * |                                      | "store_bytes", the writes into the stores of      |
 * |                                      | large blocks, "white_textures", the items whose   |
 * |                                      | texture could not be read, "incomplete_textures", |
 * |                                      | the items whose texture lacks drawing that was    |
 * |                                      | left out, "unserved_draws", the draws that were   |
 * |                                      | left out because of the framebuffer object they   |
 * |                                      | were aimed at, and one entry for every reason     |
 * |                                      | something was left out for, named in words. Of    |
 * |                                      | the last replay, and again with " over the run"   |
 * |                                      | after the name for all replays: "frames           |
 * |                                      | replayed", "render passes of the replay", "draws  |
 * |                                      | replayed into the window",                        |
 * |                                      | "draws replayed into textures", "clearings        |
 * |                                      | replayed", "draws with a shader program           |
 * |                                      | replayed", "writes into stores replayed",         |
 * |                                      | "pictures of the scene put in", "pictures of the  |
 * |                                      | ground put in", the draws that were passed over,  |
 * |                                      | each beginning with "draws passed over for" and   |
 * |                                      | its reason, and                                   |
 * |                                      | "microseconds of the replay" followed by the name |
 * |                                      | of each of its steps. Then "programs linked",     |
 * |                                      | "programs translated" and "programs not           |
 * |                                      | translated", counted over the run. Last,          |
 * |                                      | "microseconds inside the OpenGL functions" tells  |
 * |                                      | how long the last step of RecoilEngine spent in   |
 * |                                      | the OpenGL layer.                                 |
 * | vc.gl_call_times_mark()              | It begins a stretch of the run whose calls of     |
 * |                                      | OpenGL functions vc.gl_call_times tells of.       |
 * |                                      | 02-12-2026                                        |
 * | vc.gl_call_times()                   | It answers the 20 OpenGL functions that took the  |
 * |                                      | most time since vc.gl_call_times_mark, or since   |
 * |                                      | the program started, the most costly first, as a  |
 * |                                      | list of {name, calls, microseconds}; the list is  |
 * |                                      | empty in a program without the layer. 02-12-2026  |
 * | vc.gl_layer_present()                | It answers whether the program has the OpenGL     |
 * |                                      | layer.                                            |
 * | vc.gl_window_size(width, height)     | It tells the OpenGL layer the size of the window, |
 * |                                      | which RecoilEngine is told its own window has and |
 * |                                      | which the picture of OpenGL's window takes.       |
 * | vc.gl_test_scene(name, width,        | It draws one of the layer's test scenes for a     |
 * |                  height)             | window of the given size, as a finished frame,    |
 * |                                      | and answers false for a name that is no scene's   |
 * |                                      | or in a program without the layer.                |
 * | vc.gl_test_numbers(ptr, count)       | It gives the test scenes `count` floats from the  |
 * |                                      | block at `ptr`, such as the matrix a camera draws |
 * |                                      | with; a scene drawn afterwards reads them.        |
 *
 * @param vs  The state the functions are registered in.
 *
 * @return 0 on success and a negative value when the registration failed.
 */
int gl_draw_register_meta(vc::virt_state_t *vs);

#endif
