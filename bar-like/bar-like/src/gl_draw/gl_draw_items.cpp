/**
 * @file gl_draw_items.cpp
 * This file records single items of recorded OpenGL drawing into a command buffer that is
 * inside the render pass of the item's pictures: a draw, of which it sets the viewport, the
 * scissor box and the other state the pipelines leave open and chooses the state of the
 * pipeline, and a clearing. The program of a draw, its vertices and what it reads are
 * handed on to gl_draw_program_items.cpp. A picture keeps its rows the way OpenGL counts
 * them, the lowest first, so a place of OpenGL is the same place of the picture and nothing
 * is turned over here. The file also records the two kinds of items that are copies on the
 * card: the making of the smaller levels of a picture, and a copy of depth and stencil
 * between two pictures. 01-12-2026
 */

#include <algorithm>

#include "gl_draw/gl_draw_parts.h"

namespace {

/* Answers the part of a rectangle of OpenGL that lies inside a picture. 01-12-2026 */
VkRect2D inside(const int box[4], VkExtent2D extent) {
    const int left = std::clamp(box[0], 0, (int)extent.width);
    const int right = std::clamp(box[0] + box[2], 0, (int)extent.width);
    const int low = std::clamp(box[1], 0, (int)extent.height);
    const int high = std::clamp(box[1] + box[3], 0, (int)extent.height);
    return {{left, low}, {(uint32_t)std::max(0, right - left),
            (uint32_t)std::max(0, high - low)}};
}

/* Answers the part of the picture an item may write to: its scissor box, or all of it.
01-12-2026 */
VkRect2D scissor_of(const gl_frame_item_t &item, VkExtent2D extent) {
    if (!item.scissor)
        return {{0, 0}, extent};
    return inside(item.scissor_box, extent);
}

/* Sets what the pipelines leave to the command buffer beside the rectangles. 01-12-2026 */
void set_dynamic_state(const gl_draw_t &draw, VkCommandBuffer cbuff,
        const gl_frame_item_t &item) {
    vkCmdSetLineWidth(cbuff, std::clamp(item.line_width, 1.0f, draw.max_line_width));
    vkCmdSetDepthBias(cbuff, item.offset_units, 0.0f, item.offset_factor);
    vkCmdSetBlendConstants(cbuff, item.blend_color);
    const VkStencilFaceFlags faces[2] = {VK_STENCIL_FACE_FRONT_BIT, VK_STENCIL_FACE_BACK_BIT};
    for (int side = 0; side < 2; side++) {
        vkCmdSetStencilReference(cbuff, faces[side], item.stencil_ref[side]);
        vkCmdSetStencilCompareMask(cbuff, faces[side], item.stencil_compare_mask[side]);
        vkCmdSetStencilWriteMask(cbuff, faces[side], item.stencil_write_mask[side]);
    }
}

/* Answers the key of the pipeline that draws the colour of an item. OpenGL tells the front
of a triangle by the way it turns in a picture whose rows are counted upward, and Vulkan by
the way it turns in one whose rows are counted downward; the picture holds OpenGL's lowest row
first, so the two disagree when OpenGL's clip space has y toward the higher rows. A picture
without alpha never has its alpha written, and a channel of colour the picture lacks is not
written either. A draw of fixed function into pictures without colour, with no alpha test,
leaves its fragment stage nothing to do, since that stage only makes a colour; its pipeline
has none. 01-12-2026 */
gl_draw_pipeline_key_t key_of(const gl_frame_item_t &item, const gl_draw_item_t &with) {
    gl_draw_pipeline_key_t key;
    key.raster = item.raster;
    key.fragment = with.colours != 0 || !item.program->fixed
            || item.alpha_func != GL_FRAME_ALWAYS;
    key.raster.front_ccw = key.raster.front_ccw != (uint8_t)item.clip_y_up;
    key.raster.color_mask &= with.colour_channels | 8;
    if (!with.has_alpha)
        key.raster.color_mask &= 7;
    key.pass = with.pass;
    key.colours = with.colours;
    std::copy(with.colour_formats, with.colour_formats + with.colours, key.formats);
    key.outputs = (uint8_t)(item.program->program->outputs & ((1u << with.colours) - 1));
    return key;
}

/* Answers what the stages apply after the shaders of an item have run: the alpha test, and
the size of a point. 01-12-2026 */
gl_glsl_tail_t tail_of(const gl_draw_t &draw, const gl_frame_item_t &item) {
    gl_glsl_tail_t tail{};
    tail.params[0] = item.alpha_ref;
    tail.params[1] = std::clamp(item.point_size, 1.0f, draw.max_point_size);
    tail.flags[0] = item.alpha_func;
    return tail;
}

} // namespace

bool gl_draw_item_rectangles(VkCommandBuffer cbuff, const gl_frame_item_t &item,
        VkExtent2D extent) {
    const VkRect2D scissor = scissor_of(item, extent);
    if (item.viewport[2] <= 0 || item.viewport[3] <= 0 || scissor.extent.width == 0
            || scissor.extent.height == 0)
        return false;
    VkViewport viewport{};
    viewport.x = (float)item.viewport[0];
    viewport.y = (float)item.viewport[1];
    viewport.width = (float)item.viewport[2];
    viewport.height = (float)item.viewport[3];
    viewport.minDepth = std::clamp(item.depth_range[0], 0.0f, 1.0f);
    viewport.maxDepth = std::clamp(item.depth_range[1], 0.0f, 1.0f);
    vkCmdSetViewport(cbuff, 0, 1, &viewport);
    vkCmdSetScissor(cbuff, 0, 1, &scissor);
    return true;
}

void gl_draw_item_record(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item,
        const gl_draw_item_t &with) {
    if (!gl_draw_item_rectangles(cbuff, item, with.extent))
        return;
    set_dynamic_state(*draw, cbuff, item);
    gl_draw_program_record(draw, cbuff, key_of(item, with), tail_of(*draw, item), item, with);
}

void gl_draw_clear_record(VkCommandBuffer cbuff, const gl_frame_item_t &item,
        const gl_draw_item_t &with) {
    const VkClearRect rect = {scissor_of(item, with.extent), 0, 1};
    if (rect.rect.extent.width == 0 || rect.rect.extent.height == 0)
        return;
    VkClearAttachment attachments[GL_DRAW_MAX_COLOURS + 1] = {};
    uint32_t count = 0;
    if (item.clear_parts & GL_FRAME_CLEAR_COLOUR) {
        VkClearAttachment colour{};
        colour.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        std::copy(item.clear_color, item.clear_color + 4, colour.clearValue.color.float32);
        if (!with.has_alpha)
            colour.clearValue.color.float32[3] = 1.0f;
        /* A channel the picture lacks stays 0. 01-12-2026 */
        for (int channel = 0; channel < 3; channel++) {
            if (!(with.colour_channels & (1 << channel)))
                colour.clearValue.color.float32[channel] = 0.0f;
        }
        /* Every picture of colour of the item is cleared to the one colour. 01-12-2026 */
        for (uint32_t i = 0; i < with.colours; i++) {
            colour.colorAttachment = i;
            attachments[count++] = colour;
        }
    }
    VkClearAttachment &depth = attachments[count];
    if (item.clear_parts & GL_FRAME_CLEAR_DEPTH)
        depth.aspectMask |= VK_IMAGE_ASPECT_DEPTH_BIT;
    if (item.clear_parts & GL_FRAME_CLEAR_STENCIL)
        depth.aspectMask |= VK_IMAGE_ASPECT_STENCIL_BIT;
    depth.clearValue.depthStencil = {std::clamp(item.clear_depth, 0.0f, 1.0f),
            item.clear_stencil};
    if (depth.aspectMask != 0 && with.pass != GL_DRAW_PASS_COLOUR)
        count++;
    if (count > 0)
        vkCmdClearAttachments(cbuff, count, attachments, 1, &rect);
}

void gl_draw_levels_record(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item) {
    const gl_draw_surface_t *picture = gl_draw_surface_find(&draw->targets, *item.colour);
    if (!picture || picture->image.levels < 2)
        return;
    const gl_draw_image_t &image = picture->image;
    const VkImageLayout rest = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    gl_draw_image_layout(cbuff, image, 0, image.levels, rest,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    gl_draw_image_fill_levels(cbuff, image, rest);
}

void gl_draw_depth_copy_record(gl_draw_t *draw, VkCommandBuffer cbuff,
        const gl_frame_item_t &item) {
    const gl_draw_surface_t *from = gl_draw_surface_find(&draw->targets, *item.copy_from);
    const gl_draw_surface_t *to = gl_draw_surface_find(&draw->targets, *item.depth);
    if (!from || !to)
        return;
    const VkImageLayout from_rest = gl_draw_depth_rest(*item.copy_from);
    const VkImageLayout to_rest = gl_draw_depth_rest(*item.depth);
    VkImageAspectFlags aspects = 0;
    if (item.clear_parts & GL_FRAME_CLEAR_DEPTH)
        aspects |= VK_IMAGE_ASPECT_DEPTH_BIT;
    if (item.clear_parts & GL_FRAME_CLEAR_STENCIL)
        aspects |= VK_IMAGE_ASPECT_STENCIL_BIT;
    VkImageCopy region{};
    region.srcSubresource = {aspects, 0, 0, 1};
    region.dstSubresource = region.srcSubresource;
    region.srcOffset = {item.copy_at[0], item.copy_at[1], 0};
    region.dstOffset = {item.scissor_box[0], item.scissor_box[1], 0};
    region.extent = {(uint32_t)item.scissor_box[2], (uint32_t)item.scissor_box[3], 1};
    gl_draw_image_layout(cbuff, from->image, 0, 1, from_rest,
            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    gl_draw_image_layout(cbuff, to->image, 0, 1, to_rest, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdCopyImage(cbuff, from->image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            to->image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    gl_draw_image_layout(cbuff, from->image, 0, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            from_rest);
    gl_draw_image_layout(cbuff, to->image, 0, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, to_rest);
}
