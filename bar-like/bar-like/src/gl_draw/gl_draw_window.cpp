/**
 * @file gl_draw_window.cpp
 * This file shows the picture of OpenGL's window in the window of bar-like, with one draw
 * inside the render pass of the swapchain. The picture holds the colours OpenGL wrote, as a
 * screen shows them, and the scene of bar-like where a recorded frame took it in; the
 * shaders of the draw turn those colours into the light the swapchain keeps, and nothing
 * else of the picture is changed on the way. The draw reads the picture through a
 * descriptor set of its own, which is written again when OpenGL's window has become another
 * picture. 01-12-2026
 */

#include "gl_draw/gl_draw_parts.h"

namespace {

void drop_pipeline(gl_draw_window_t *window) {
    if (window->pipeline != VK_NULL_HANDLE)
        vkDestroyPipeline(window->dev->vk_dev, window->pipeline, nullptr);
    window->pipeline = VK_NULL_HANDLE;
    window->made_for = VK_NULL_HANDLE;
}

/* Answers the pipeline for the render pass the swapchain has now; the swapchain's rebuilding
makes the render pass again, and the pipeline with it. It writes every channel: the alpha of
the swapchain's picture becomes 1. 01-12-2026 */
VkPipeline pipeline_of(gl_draw_window_t *window) {
    if (window->made_for == window->rp->vk_render_pass)
        return window->pipeline;
    drop_pipeline(window);
    gl_draw_cover_need_t need;
    need.pass = window->rp->vk_render_pass;
    need.samples = window->rp->vk_samples;
    need.vert = window->vert->vk_shader;
    need.frag = window->frag->vk_shader;
    need.layout = window->cover.layout;
    need.colour_masks[0] = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT
            | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    window->pipeline = gl_draw_cover_pipeline(window->dev->vk_dev, need);
    window->made_for = window->rp->vk_render_pass;
    return window->pipeline;
}

/* Makes the descriptor set show the picture of a surface, when it shows another one.
01-12-2026 */
void show_in_set(gl_draw_t *draw, const gl_draw_surface_t &picture, uint64_t serial) {
    gl_draw_window_t *window = &draw->window;
    if (window->set_shows == serial)
        return;
    gl_draw_cover_show(window->dev->vk_dev, window->cover, 0,
            gl_draw_cover_sampler(&draw->textures), picture.image.view,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    window->set_shows = serial;
}

} // namespace

void gl_draw_window_init(gl_draw_window_t *window, vc::ref_t<vku::device_t> dev,
        vc::ref_t<vku::renderpass_t> rp, vc::ref_t<vku::shader_t> vert,
        vc::ref_t<vku::shader_t> frag) {
    window->dev = dev;
    window->rp = rp;
    window->vert = vert;
    window->frag = frag;
    gl_draw_cover_make(dev->vk_dev, 1, &window->cover);
}

bool gl_draw_window_record(gl_draw_t *draw, VkCommandBuffer cbuff) {
    gl_draw_surface_t *picture = draw->window.shown
            ? gl_draw_surface_find(&draw->targets, *draw->window.shown) : nullptr;
    if (!picture)
        return false;
    const VkExtent2D extent = draw->window.rp->m_swapchain->vk_extent;
    const VkViewport viewport = {0, 0, (float)extent.width, (float)extent.height, 0, 1};
    const VkRect2D scissor = {{0, 0}, extent};
    show_in_set(draw, *picture, draw->window.shown->serial);
    vkCmdSetViewport(cbuff, 0, 1, &viewport);
    vkCmdSetScissor(cbuff, 0, 1, &scissor);
    gl_draw_cover_record(cbuff, pipeline_of(&draw->window), draw->window.cover);
    return true;
}

void gl_draw_window_uninit(gl_draw_window_t *window) {
    if (!window->dev)
        return;
    drop_pipeline(window);
    gl_draw_cover_destroy(window->dev->vk_dev, &window->cover);
    *window = gl_draw_window_t();
}
