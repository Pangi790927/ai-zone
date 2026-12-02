/**
 * @file gl_draw_formats.cpp
 * This file tells the replay which Vulkan format stands for each format of the recorded
 * frame, and asks the device what it can do with one. A picture is kept in the format the
 * OpenGL layer names for it only when the device draws into that format, blends in it and
 * samples it with filtering; pixels are copied to the card as they are kept only when the
 * device samples their format with filtering and, unless they are blocks, makes smaller
 * levels of it. Everything else falls back to four bytes for a pixel, and the pixels are
 * then narrowed here: a number beyond 0 to 1 is cut off, of 16 bits the higher 8 are kept,
 * and blocks are unpacked by gl_draw_blocks.cpp. 01-12-2026
 */

#include <algorithm>
#include <cstring>

#include "gl_draw/gl_draw_targets.h"

namespace {

/* The Vulkan formats in the order of gl_frame_format_t. 01-12-2026 */
const VkFormat FORMATS[GL_FRAME_FORMAT_COUNT] = {
    VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R16_UNORM, VK_FORMAT_R16G16_UNORM,
    VK_FORMAT_R16G16B16A16_UNORM, VK_FORMAT_R16_SFLOAT, VK_FORMAT_R16G16_SFLOAT,
    VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R32_SFLOAT, VK_FORMAT_R32G32_SFLOAT,
    VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_A2B10G10R10_UNORM_PACK32,
    VK_FORMAT_B10G11R11_UFLOAT_PACK32, VK_FORMAT_BC1_RGB_UNORM_BLOCK,
    VK_FORMAT_BC1_RGBA_UNORM_BLOCK, VK_FORMAT_BC2_UNORM_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK,
};

/* Reads one number of a pixel as a byte from 0 to 255. 01-12-2026 */
uint8_t byte_of(const uint8_t *at, const gl_frame_format_info_t &info) {
    float value = 0;
    uint16_t two = 0;
    if (info.channel_bytes == 4) {
        memcpy(&value, at, 4);
    } else {
        memcpy(&two, at, 2);
        if (!info.floats)
            return (uint8_t)(two >> 8);
        value = gl_frame_half_to_float(two);
    }
    return value > 0 ? (uint8_t)(std::min(value, 1.0f) * 255.0f + 0.5f) : 0;
}

} // namespace

VkFormat gl_draw_format(uint8_t format) {
    return FORMATS[format < GL_FRAME_FORMAT_COUNT ? format : (uint8_t)GL_FRAME_RGBA8];
}

uint32_t gl_draw_formats_with(VkPhysicalDevice device, VkFormatFeatureFlags features) {
    uint32_t able = 1u << GL_FRAME_RGBA8;
    for (uint32_t format = 0; format < GL_FRAME_FORMAT_COUNT; format++) {
        VkFormatProperties properties;
        vkGetPhysicalDeviceFormatProperties(device, FORMATS[format], &properties);
        if ((properties.optimalTilingFeatures & features) == features)
            able |= 1u << format;
    }
    return able;
}

std::vector<uint8_t> gl_draw_narrow(const gl_frame_pixels_t &pixels) {
    const gl_frame_format_info_t info = gl_frame_format_info(pixels.format);
    if (info.block_bytes > 0)
        return gl_draw_unblock(pixels);
    const size_t each = (size_t)gl_frame_format_bytes(pixels.format);
    const size_t count = each > 0 ? pixels.bytes.size() / each : 0;
    std::vector<uint8_t> narrow(count * 4);
    for (size_t i = 0; i < count; i++) {
        const uint8_t *in = pixels.bytes.data() + i * each;
        uint8_t *out = narrow.data() + i * 4;
        out[3] = 255;
        for (int channel = 0; channel < info.channels && info.channel_bytes > 1; channel++)
            out[channel] = byte_of(in + channel * info.channel_bytes, info);
    }
    return narrow;
}
