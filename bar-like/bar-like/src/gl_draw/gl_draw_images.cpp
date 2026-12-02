/**
 * @file gl_draw_images.cpp
 * This file makes the images of the replay with Vulkan directly: an image of one of the
 * shapes OpenGL's textures have, one 2D image, the six faces of a cube or the slices of a 3D
 * image, with one level or with every smaller level down to one pixel, its memory, and the
 * views through which it is read and drawn into. It also records the changes of layout an
 * image goes through and the making of the smaller levels from the first, which the card
 * does by drawing each level half as large as the one before. 01-12-2026
 */

#include <algorithm>

#include "gl_draw/gl_draw_targets.h"

namespace {

const VkComponentMapping AS_THEY_ARE = {VK_COMPONENT_SWIZZLE_IDENTITY,
        VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
        VK_COMPONENT_SWIZZLE_IDENTITY};

/* Answers how many levels an image of a size has down to one pixel. 01-12-2026 */
uint32_t level_count(uint32_t width, uint32_t height) {
    uint32_t levels = 1;
    while ((std::max(width, height) >> levels) > 0)
        levels++;
    return levels;
}

/* Answers the levels an image is made with for a need: the number it gives, never more than
there are down to one pixel, or all of those, or one. A 3D image keeps one. 01-12-2026 */
uint32_t levels_of(const gl_draw_image_need_t &need) {
    const uint32_t all = level_count(need.width, need.height);
    if (need.shape == GL_FRAME_SHAPE_3D)
        return 1;
    if (need.given_levels != 0)
        return std::min(need.given_levels, all);
    return need.smaller_levels ? all : 1;
}

VkImageAspectFlags aspects_of(VkFormat format) {
    switch (format) {
        case VK_FORMAT_D24_UNORM_S8_UINT: case VK_FORMAT_D32_SFLOAT_S8_UINT:
            return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
        case VK_FORMAT_D32_SFLOAT: case VK_FORMAT_D16_UNORM: case VK_FORMAT_X8_D24_UNORM_PACK32:
            return VK_IMAGE_ASPECT_DEPTH_BIT;
        default:
            return VK_IMAGE_ASPECT_COLOR_BIT;
    }
}

VkImageCreateInfo create_info(const gl_draw_image_need_t &need) {
    const bool solid = need.shape == GL_FRAME_SHAPE_3D;
    VkImageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.flags = need.shape == GL_FRAME_SHAPE_CUBE ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
    if (need.other_formats)
        info.flags |= VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
    info.imageType = solid ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
    info.format = need.format;
    info.extent = {need.width, need.height, solid ? need.layers : 1};
    info.mipLevels = levels_of(need);
    info.arrayLayers = solid ? 1 : need.layers;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    /* The smaller levels are made by copies from level to level. 01-12-2026 */
    info.usage = need.usage | (info.mipLevels > 1 ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0);
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    return info;
}

/* Gives a new image memory of its own. 01-12-2026 */
void give_memory(vc::ref_t<vku::device_t> dev, gl_draw_image_t *made) {
    VkMemoryRequirements wanted;
    vkGetImageMemoryRequirements(dev->vk_dev, made->image, &wanted);
    VkMemoryAllocateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    info.allocationSize = wanted.size;
    info.memoryTypeIndex = vku::find_memory_type(dev, wanted.memoryTypeBits,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, wanted.size);
    gl_draw_check(vkAllocateMemory(dev->vk_dev, &info, nullptr, &made->memory));
    gl_draw_check(vkBindImageMemory(dev->vk_dev, made->image, made->memory, 0));
}

/* Answers the layers and the levels of an image: all of them, or one face at one level. A 3D
image has one layer, whatever its slices. 01-12-2026 */
VkImageSubresourceRange range_of(const gl_draw_image_t &image, VkImageAspectFlags aspects,
        int face, uint32_t level) {
    const uint32_t layers = image.shape == GL_FRAME_SHAPE_3D ? 1 : image.layers;
    if (face < 0)
        return {aspects, 0, image.levels, 0, layers};
    return {aspects, level, 1, (uint32_t)face, 1};
}

/* What a layout lets the card do with an image, and at which stages. 01-12-2026 */
struct use_t {
    VkAccessFlags access;
    VkPipelineStageFlags stages;
};

use_t use_of(VkImageLayout layout) {
    switch (layout) {
        case VK_IMAGE_LAYOUT_UNDEFINED:
            return {0, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT};
        case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
            return {VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT};
        case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
            return {VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT};
        default:
            return {VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT
                    | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT
                    | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT
                    | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                    VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT};
    }
}

/* Records the copy of one level of an image into the next, half as large, with the texels
mixed. 01-12-2026 */
void halve_level(VkCommandBuffer cbuff, const gl_draw_image_t &image, uint32_t from) {
    const auto size_at = [&](uint32_t level) {
        return VkOffset3D{(int32_t)std::max(1u, image.extent.width >> level),
                (int32_t)std::max(1u, image.extent.height >> level), 1};
    };
    VkImageBlit blit{};
    blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, from, 0, image.layers};
    blit.srcOffsets[1] = size_at(from);
    blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, from + 1, 0, image.layers};
    blit.dstOffsets[1] = size_at(from + 1);
    vkCmdBlitImage(cbuff, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image.image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
}

} // namespace

void gl_draw_image_make(vc::ref_t<vku::device_t> dev, const gl_draw_image_need_t &need,
        gl_draw_image_t *made) {
    const VkImageCreateInfo info = create_info(need);
    gl_draw_check(vkCreateImage(dev->vk_dev, &info, nullptr, &made->image));
    made->format = need.format;
    made->aspects = aspects_of(need.format);
    made->extent = {need.width, need.height};
    made->layers = need.layers;
    made->levels = info.mipLevels;
    made->shape = need.shape;
    give_memory(dev, made);
    made->view = gl_draw_image_view(dev->vk_dev, *made, made->aspects, AS_THEY_ARE, -1);
}

bool gl_draw_image_fits(const gl_draw_image_t &image, const gl_draw_image_need_t &need) {
    return image.image != VK_NULL_HANDLE && image.shape == need.shape
            && image.format == need.format && image.extent.width == need.width
            && image.extent.height == need.height && image.layers == need.layers
            && image.levels == levels_of(need);
}

VkImageView gl_draw_image_view(VkDevice dev, const gl_draw_image_t &image,
        VkImageAspectFlags aspects, const VkComponentMapping &components, int face,
        uint32_t level) {
    VkImageViewCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    info.image = image.image;
    info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    if (face < 0 && image.shape == GL_FRAME_SHAPE_CUBE)
        info.viewType = VK_IMAGE_VIEW_TYPE_CUBE;
    if (face < 0 && image.shape == GL_FRAME_SHAPE_3D)
        info.viewType = VK_IMAGE_VIEW_TYPE_3D;
    info.format = image.format;
    info.components = components;
    info.subresourceRange = range_of(image, aspects, face, level);
    VkImageView view = VK_NULL_HANDLE;
    gl_draw_check(vkCreateImageView(dev, &info, nullptr, &view));
    return view;
}

void gl_draw_image_layout(VkCommandBuffer cbuff, const gl_draw_image_t &image,
        uint32_t first_level, uint32_t levels, VkImageLayout from, VkImageLayout to) {
    const use_t before = use_of(from), after = use_of(to);
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcAccessMask = before.access;
    barrier.dstAccessMask = after.access;
    barrier.oldLayout = from;
    barrier.newLayout = to;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image.image;
    barrier.subresourceRange = range_of(image, image.aspects, -1, 0);
    barrier.subresourceRange.baseMipLevel = first_level;
    barrier.subresourceRange.levelCount = levels;
    vkCmdPipelineBarrier(cbuff, before.stages, after.stages, 0, 0, nullptr, 0, nullptr, 1,
            &barrier);
}

void gl_draw_image_fill_levels(VkCommandBuffer cbuff, const gl_draw_image_t &image,
        VkImageLayout rest) {
    const VkImageLayout written = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    const VkImageLayout read = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    for (uint32_t level = 0; level + 1 < image.levels; level++) {
        gl_draw_image_layout(cbuff, image, level, 1, written, read);
        halve_level(cbuff, image, level);
        gl_draw_image_layout(cbuff, image, level, 1, read, rest);
    }
    gl_draw_image_layout(cbuff, image, image.levels - 1, 1, written, rest);
}

void gl_draw_image_copy_first(VkCommandBuffer cbuff, const gl_draw_image_t &from,
        const gl_draw_image_t &to) {
    const VkImageLayout rest = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    const uint32_t layers = from.shape == GL_FRAME_SHAPE_3D ? 1 : from.layers;
    VkImageCopy region{};
    region.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, layers};
    region.dstSubresource = region.srcSubresource;
    region.extent = {from.extent.width, from.extent.height, 1};
    gl_draw_image_layout(cbuff, from, 0, 1, rest, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    gl_draw_image_layout(cbuff, to, 0, 1, rest, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdCopyImage(cbuff, from.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to.image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    gl_draw_image_layout(cbuff, from, 0, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rest);
    gl_draw_image_layout(cbuff, to, 0, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, rest);
}

void gl_draw_image_destroy(VkDevice dev, gl_draw_image_t *image) {
    vkDestroyImageView(dev, image->view, nullptr);
    vkDestroyImage(dev, image->image, nullptr);
    vkFreeMemory(dev, image->memory, nullptr);
    *image = gl_draw_image_t();
}

VkImageView gl_draw_channels_view(VkDevice dev, const gl_draw_image_t &image,
        const gl_frame_sampling_t &sampling, std::map<uint32_t, VkImageView> *views) {
    /* The channels in the order of gl_frame_channel_t. 01-12-2026 */
    const VkComponentSwizzle swizzles[] = {VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_G,
            VK_COMPONENT_SWIZZLE_B, VK_COMPONENT_SWIZZLE_A, VK_COMPONENT_SWIZZLE_ZERO,
            VK_COMPONENT_SWIZZLE_ONE};
    const uint8_t *channels = sampling.channels;
    const uint32_t code = channels[0] | channels[1] << 8 | channels[2] << 16
            | (uint32_t)channels[3] << 24;
    const gl_frame_sampling_t as_they_are;
    const bool of_depth = (image.aspects & VK_IMAGE_ASPECT_DEPTH_BIT) != 0;
    if (!of_depth && std::equal(channels, channels + 4, as_they_are.channels))
        return image.view;
    VkImageView &view = (*views)[code];
    if (view == VK_NULL_HANDLE) {
        view = gl_draw_image_view(dev, image, of_depth ? (VkImageAspectFlags)
                VK_IMAGE_ASPECT_DEPTH_BIT : image.aspects, {swizzles[channels[0]],
                swizzles[channels[1]], swizzles[channels[2]], swizzles[channels[3]]}, -1);
    }
    return view;
}

void gl_draw_channels_drop(VkDevice dev, std::map<uint32_t, VkImageView> *views) {
    for (const auto &[code, view] : *views)
        vkDestroyImageView(dev, view, nullptr);
    views->clear();
}
