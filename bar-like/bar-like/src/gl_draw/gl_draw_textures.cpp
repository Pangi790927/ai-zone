/**
 * @file gl_draw_textures.cpp
 * This file gives the replay of recorded OpenGL drawing its textures. The pixels that the
 * OpenGL layer recorded for a texture, one 2D image, the faces of a cube or the slices of a
 * 3D image, are copied into an image on the card, again when the pixels change, by commands
 * of the frame's own command buffer, which also make the smaller levels; the image is let
 * go when nothing holds the pixels any more. One sampler is kept for every way of sampling
 * that was asked for; the pictures that were drawn into are shown through the same
 * samplers. The samplers are made with Vulkan directly, because the ones of utils have one
 * fixed way of wrapping. 01-12-2026
 */

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "gl_draw/gl_draw_parts.h"

namespace {

const VkSamplerAddressMode WRAPS[] = {VK_SAMPLER_ADDRESS_MODE_REPEAT,
        VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER};

/* The bits of the number of a sampler: the two filters, the three ways of wrapping, the use
of the smaller levels, and the comparison with depth. 01-12-2026 */
const uint32_t WRAP_S_AT = 2, WRAP_T_AT = 4, WRAP_R_AT = 6, LEVELS_AT = 8, COMPARE_AT = 10,
        COMPARE_FUNC_AT = 11;

/* A sampler that does not use the smaller levels is kept to the first one. The border,
where wrapping asks for one, is see-through black, which is what OpenGL starts a texture
with. Vulkan numbers its comparisons as gl_frame_compare_t does. 01-12-2026 */
VkSampler make_sampler(VkDevice dev, uint32_t number) {
    const uint32_t levels = (number >> LEVELS_AT) & 3;
    VkSamplerCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    info.minFilter = (number & 1) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    info.magFilter = (number & 2) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    info.mipmapMode = levels == GL_FRAME_LEVELS_LINEAR ? VK_SAMPLER_MIPMAP_MODE_LINEAR
            : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    info.addressModeU = WRAPS[(number >> WRAP_S_AT) & 3];
    info.addressModeV = WRAPS[(number >> WRAP_T_AT) & 3];
    info.addressModeW = WRAPS[(number >> WRAP_R_AT) & 3];
    info.maxAnisotropy = 1.0f;
    info.compareEnable = (number >> COMPARE_AT) & 1;
    info.compareOp = (VkCompareOp)((number >> COMPARE_FUNC_AT) & 7);
    info.maxLod = levels == GL_FRAME_LEVELS_NONE ? 0.25f : VK_LOD_CLAMP_NONE;
    info.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    VkSampler sampler = VK_NULL_HANDLE;
    gl_draw_check(vkCreateSampler(dev, &info, nullptr, &sampler));
    return sampler;
}

/* The most bytes of pixels a replay copies to the card inside the command buffer of its
frame. Such a copy needs its bytes to stay in memory until the card has run the command
buffer; past this many, as when a match loads and a thousand textures come at once, a copy
is handed to the card on its own and waited for instead. 01-12-2026 */
const size_t STAGED_BYTES = 64u * 1024 * 1024;

/* Records the copy of the bytes of pixels into an image made for them; what the image held
is lost. The bytes hold the first level, of which the card then makes the smaller ones, or,
for an image of blocks, every level the image has, one after the other. The bytes wait in a
buffer that is appended to the ones the store keeps until the card has run the commands.
01-12-2026 */
void record_copy(gl_draw_textures_t *textures, VkCommandBuffer cbuff,
        const gl_draw_image_t &image, const std::vector<uint8_t> &bytes, uint8_t format) {
    vc::ref_t<vku::buffer_t> staging = vku::buffer_t::create(textures->dev, bytes.size(),
            VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_SHARING_MODE_EXCLUSIVE,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    memcpy(staging->map_data(0, bytes.size()), bytes.data(), bytes.size());
    staging->unmap_data();
    /* The slices of a 3D image lie along its depth, and the faces of a cube are layers.
    01-12-2026 */
    const bool solid = image.shape == GL_FRAME_SHAPE_3D;
    const bool blocks = gl_frame_format_info(format).block_bytes > 0;
    std::vector<VkBufferImageCopy> regions;
    VkDeviceSize place = 0;
    for (uint32_t level = 0; level < (blocks ? image.levels : 1); level++) {
        VkBufferImageCopy region{};
        region.bufferOffset = place;
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0,
                solid ? 1 : image.layers};
        region.imageExtent = {std::max(1u, image.extent.width >> level),
                std::max(1u, image.extent.height >> level), solid ? image.layers : 1};
        place += gl_frame_level_bytes(format, (int)image.extent.width,
                (int)image.extent.height, (int)level) * image.layers;
        if (place <= bytes.size())
            regions.push_back(region);
    }
    const VkImageLayout written = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    const VkImageLayout rest = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    gl_draw_image_layout(cbuff, image, 0, image.levels, VK_IMAGE_LAYOUT_UNDEFINED, written);
    vkCmdCopyBufferToImage(cbuff, staging->vk_buff, image.image, written,
            (uint32_t)regions.size(), regions.data());
    if (blocks)
        gl_draw_image_layout(cbuff, image, 0, image.levels, written, rest);
    else
        gl_draw_image_fill_levels(cbuff, image, rest);
    textures->staged.push_back(staging);
    textures->staged_bytes += bytes.size();
}

/* Copies the bytes of pixels into an image by a command buffer of its own, and waits until
the card has run it. 01-12-2026 */
void copy_at_once(gl_draw_textures_t *textures, const gl_draw_image_t &image,
        const std::vector<uint8_t> &bytes, uint8_t format) {
    vc::ref_t<vku::cmdbuff_t> cbuff = vku::cmdbuff_t::create(textures->cp, true);
    vc::ref_t<vku::fence_t> fence = vku::fence_t::create(textures->dev);
    cbuff->begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    record_copy(textures, cbuff->vk_buff, image, bytes, format);
    cbuff->end();
    vku::submit_cmdbuff({}, cbuff, fence, {});
    vku::wait_fences({fence}, true, UINT64_MAX);
    textures->staged.pop_back();
    textures->staged_bytes -= bytes.size();
}

/* Answers what the image of some pixels is made for, in a format. Pixels that are blocks
bring their levels along, and any others have theirs made by the card. 01-12-2026 */
gl_draw_image_need_t need_of(const gl_frame_pixels_t &pixels, uint8_t format) {
    gl_draw_image_need_t need;
    need.shape = pixels.shape;
    need.width = (uint32_t)pixels.width;
    need.height = (uint32_t)pixels.height;
    need.layers = (uint32_t)pixels.layers;
    need.smaller_levels = pixels.smaller_levels;
    if (gl_frame_format_info(format).block_bytes > 0)
        need.given_levels = pixels.smaller_levels ? (uint32_t)pixels.levels_given : 1;
    need.format = gl_draw_format(format);
    need.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    return need;
}

/* Brings the image of a texture up to date with its pixels. An image that no longer fits
is made anew, and one that fits is written over. Pixels of a format the device does not
sample are narrowed to four bytes first. The bytes of a single 2D image are taken away from
the pixels once they are on their way to the card. 01-12-2026 */
void upload(gl_draw_textures_t *textures, VkCommandBuffer cbuff, gl_draw_texture_t *texture,
        const gl_frame_pixels_t &pixels) {
    const VkDevice dev = textures->dev->vk_dev;
    const bool as_kept = (textures->sampled_formats & (1u << pixels.format)) != 0;
    const uint8_t format = as_kept ? pixels.format : (uint8_t)GL_FRAME_RGBA8;
    const gl_draw_image_need_t need = need_of(pixels, format);
    texture->version = pixels.version;
    if (!gl_draw_image_fits(texture->image, need)) {
        gl_draw_channels_drop(dev, &texture->channel_views);
        if (texture->image.image != VK_NULL_HANDLE)
            gl_draw_image_destroy(dev, &texture->image);
        gl_draw_image_make(textures->dev, need, &texture->image);
    }
    const std::vector<uint8_t> narrowed = as_kept ? std::vector<uint8_t>()
            : gl_draw_narrow(pixels);
    const std::vector<uint8_t> &bytes = as_kept ? pixels.bytes : narrowed;
    if (textures->staged_bytes + bytes.size() <= STAGED_BYTES)
        record_copy(textures, cbuff, texture->image, bytes, format);
    else
        copy_at_once(textures, texture->image, bytes, format);
    if (pixels.shape == GL_FRAME_SHAPE_2D && pixels.layers == 1) {
        std::vector<uint8_t>().swap(pixels.bytes);
        pixels.on_card = true;
    }
}

/* Destroys the image of a texture and the views made of it. 01-12-2026 */
void destroy_texture(VkDevice dev, gl_draw_texture_t *texture) {
    gl_draw_channels_drop(dev, &texture->channel_views);
    if (texture->image.image != VK_NULL_HANDLE)
        gl_draw_image_destroy(dev, &texture->image);
}

/* Answers the texture of some pixels, with its image up to date. Pixels whose bytes were
taken to the card keep the image they have. 01-12-2026 */
gl_draw_texture_t *texture_of(gl_draw_textures_t *textures, VkCommandBuffer cbuff,
        const std::shared_ptr<const gl_frame_pixels_t> &pixels) {
    gl_draw_texture_t *texture = &textures->by_serial[pixels->serial];
    const bool stale = texture->version != pixels->version && !pixels->on_card;
    if (texture->image.image == VK_NULL_HANDLE || stale) {
        texture->pixels = pixels;
        upload(textures, cbuff, texture, *pixels);
    }
    return texture;
}

/* Makes the pixels of a texture of one opaque pixel, on each face when it is a cube.
01-12-2026 */
std::shared_ptr<gl_frame_pixels_t> one_pixel(uint64_t serial, uint8_t colour, uint8_t shape) {
    auto pixels = std::make_shared<gl_frame_pixels_t>();
    pixels->serial = serial;
    pixels->width = 1;
    pixels->height = 1;
    pixels->shape = shape;
    pixels->layers = shape == GL_FRAME_SHAPE_CUBE ? 6 : 1;
    for (int layer = 0; layer < pixels->layers; layer++)
        pixels->bytes.insert(pixels->bytes.end(), {colour, colour, colour, 255});
    return pixels;
}

} // namespace

void gl_draw_textures_init(gl_draw_textures_t *textures, vc::ref_t<vku::device_t> dev,
        vc::ref_t<vku::cmdpool_t> cp) {
    textures->dev = dev;
    textures->cp = cp;
    /* The smaller levels of blocks are given, so the card need not make them. 01-12-2026 */
    const VkFormatFeatureFlags sampled = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT
            | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    const uint32_t blocks = 1u << GL_FRAME_DXT1 | 1u << GL_FRAME_DXT1_ALPHA | 1u << GL_FRAME_DXT3
            | 1u << GL_FRAME_DXT5;
    textures->sampled_formats = gl_draw_formats_with(dev->vk_phy_dev, sampled
            | VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT)
            | (gl_draw_formats_with(dev->vk_phy_dev, sampled) & blocks);
    if (getenv("BL_GL_NO_BLOCKS"))
        textures->sampled_formats &= ~blocks;
    /* The layer numbers the pixels of its textures and its surfaces upward from 1, so the
    black pixels and the far depth have the largest serials to themselves. 01-12-2026 */
    for (uint8_t shape = 0; shape < 3; shape++)
        textures->black[shape] = one_pixel(UINT64_MAX - shape, 0, shape);
    auto far_depth = std::make_shared<gl_frame_surface_t>();
    far_depth->serial = UINT64_MAX;
    far_depth->width = far_depth->height = 1;
    far_depth->depth_stencil = far_depth->sampled_depth = true;
    textures->far_depth = far_depth;
}

VkSampler gl_draw_sampler(gl_draw_textures_t *textures, uint32_t number) {
    VkSampler &sampler = textures->samplers[number];
    if (sampler == VK_NULL_HANDLE)
        sampler = make_sampler(textures->dev->vk_dev, number);
    return sampler;
}

VkImageView gl_draw_texture_view(gl_draw_textures_t *textures, VkCommandBuffer cbuff,
        const std::shared_ptr<const gl_frame_pixels_t> &pixels,
        const gl_frame_sampling_t &sampling) {
    gl_draw_texture_t *texture = texture_of(textures, cbuff, pixels);
    return gl_draw_channels_view(textures->dev->vk_dev, texture->image, sampling,
            &texture->channel_views);
}

uint32_t gl_draw_sampler_number(const gl_frame_sampling_t &sampling) {
    return (uint32_t)sampling.min_linear | (uint32_t)sampling.mag_linear << 1
            | (uint32_t)sampling.wrap_s << WRAP_S_AT | (uint32_t)sampling.wrap_t << WRAP_T_AT
            | (uint32_t)sampling.wrap_r << WRAP_R_AT | (uint32_t)sampling.levels << LEVELS_AT
            | (uint32_t)sampling.compare << COMPARE_AT
            | (uint32_t)(sampling.compare ? sampling.compare_func : 0) << COMPARE_FUNC_AT;
}

void gl_draw_textures_collect(gl_draw_textures_t *textures) {
    textures->staged.clear();
    textures->staged_bytes = 0;
    for (auto entry = textures->by_serial.begin(); entry != textures->by_serial.end();) {
        if (!entry->second.pixels.expired()) {
            ++entry;
            continue;
        }
        destroy_texture(textures->dev->vk_dev, &entry->second);
        entry = textures->by_serial.erase(entry);
    }
}

void gl_draw_textures_uninit(gl_draw_textures_t *textures) {
    if (!textures->dev)
        return;
    const VkDevice dev = textures->dev->vk_dev;
    for (auto &[serial, texture] : textures->by_serial)
        destroy_texture(dev, &texture);
    textures->by_serial.clear();
    for (const auto &[number, sampler] : textures->samplers)
        vkDestroySampler(dev, sampler, nullptr);
    *textures = gl_draw_textures_t();
}
