#ifndef VKU_EXTRA_COMPOSER_H
#define VKU_EXTRA_COMPOSER_H

#include "bar_like_composer.h"

/**
 * vku_extra_register_meta gives a config and Lua the Vulkan pieces that bar-like needs and that
 * the composer of utils does not expose yet. Each of them is a candidate to move into utils.
 * 29-11-2026
 *
 * A config gains the type `bl::swapchain_t`, which builds a swapchain of utils from `m_device`
 * and `m_surface` and takes two optional fields: `m_vsync` (1 by default) presents in step with
 * the screen instead of as fast as possible, and `m_readable` (0 by default) lets its pictures be
 * copied back, which a screenshot needs.
 *
 * A config also gains the type `bl::instance_t`, which builds an instance of utils from
 * `m_app_name`, `m_engine_name`, `m_extensions` and `m_layers`, and takes one more optional
 * field: `m_checking_layers` lists layers that are asked for only in a program that checks its
 * calls of Vulkan, see vku_extra_check_calls. 01-12-2026
 *
 * A config also gains the type `bl::pipeline_t`, which builds a pipeline of utils from the
 * fields `vku::pipeline_t` takes and one more optional field: `m_depth_write` (1 by default)
 * tells whether what the pipeline draws is written into the picture of depth; with 0 it is
 * still tested against that picture and leaves it as it is. 02-12-2026
 *
 * | Lua function                             | What it does                                    |
 * |------------------------------------------|-------------------------------------------------|
 * | vc.begin_rpass_clear(cbuff, fbs, img, r, | It begins the render pass of fbs on picture     |
 * |                      g, b)               | img, cleared to the colour (r, g, b).           |
 * | cbuff:copy_swc_img_to_buff(swc, img,     | It records a copy of picture img of a readable  |
 * |                            buffer)       | swapchain into a buffer.                        |
 * | cbuff:set_line_width(width)              | It sets the width of the lines drawn after it;  |
 * |                                          | a command buffer that draws must set it once.   |
 * | vc.acquire_image(swc, sem)               | It takes the next picture of the swapchain and  |
 * |                                          | answers {img, stale}. stale is 1 when the       |
 * |                                          | swapchain no longer matches its window and must |
 * |                                          | be rebuilt; img is then still a picture to draw |
 * |                                          | on, or -1 when none could be had.               |
 * | vc.present_image(swc, sems, img)         | It shows picture img once the semaphores are    |
 * |                                          | signalled, and answers true when the swapchain  |
 * |                                          | no longer matches its window.                   |
 * | vc.swapchain_size(swc)                   | It answers {width, height}, the size of the     |
 * |                                          | swapchain's pictures.                           |
 * | vc.swapchain_rebuild(swc, rp, pipelines, | It makes the swapchain again at the window's    |
 * |                      fbs)                | present size, with the render pass, the list of |
 * |                                          | pipelines and the framebuffers that hang on it. |
 * |                                          | The device must be idle.                        |
 * | vc.write_f32(ptr, offset, numbers)       | It writes the list of numbers as 32-bit floats, |
 * |                                          | starting offset bytes into the block at ptr.    |
 * | vc.save_ppm(path, swc, buffer)           | It writes a buffer that holds a picture of swc, |
 * |                                          | as copy_swc_img_to_buff leaves it, to a PPM     |
 * |                                          | file.                                           |
 * | vc.load_ppm(path)                        | It reads a PPM file that save_ppm wrote and     |
 * |                                          | answers {width, height, pixels}; pixels is a    |
 * |                                          | text of three bytes a pixel, red, green and     |
 * |                                          | blue, row after row from the top.               |
 *
 * @param vs  The state the pieces are registered in.
 *
 * @return 0 on success and a negative value when a registration failed.
 */
int vku_extra_register_meta(vc::virt_state_t *vs);

/**
 * vku_extra_present_unpaced makes every `bl::swapchain_t` that a config builds afterwards present
 * its pictures without waiting for the screen, whatever its `m_vsync` asks. A test run calls it
 * before the config is parsed: its window is never shown, and a screen that sleeps lets only
 * about one picture a second through to a swapchain that waits for it. 01-12-2026
 */
void vku_extra_present_unpaced();

/**
 * vku_extra_check_calls makes every `bl::instance_t` that a config builds afterwards ask for
 * its `m_checking_layers` too, which check every call of Vulkan and cost time in every frame. A
 * test run calls it before the config is parsed; any other run goes without them. 01-12-2026
 */
void vku_extra_check_calls();

#endif
