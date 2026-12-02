#ifndef GL_FRAME_FORMAT_H
#define GL_FRAME_FORMAT_H

/**
 * @file gl_frame_format.h
 * This header declares the formats in which the OpenGL layer of bar-like and the Vulkan
 * renderer keep the numbers of a picture on the card and of the pixels of a texture, and what
 * both halves need to know of each. Like gl_frame.h, which reads it, the header names neither
 * OpenGL nor Vulkan. 01-12-2026
 */

#include <cmath>
#include <cstddef>
#include <cstdint>

/* How the numbers of a picture on the card, or of the pixels of a texture, are stored. The
first is four bytes for a pixel, red, green, blue and alpha, each from 0 to 1. The next three
have one, two or four numbers of 16 bits from 0 to 1, the three after them floats of 16 bits,
and the three after those floats of 32 bits. Then come the two packed formats that only a
picture has: 10 bits for each colour with 2 of alpha, and floats of 11, 11 and 10 bits without
alpha. A format with fewer than four numbers gives 0 for the colours it lacks and 1 for
alpha. The last four are the formats of blocks that only the pixels of a texture have, as
OpenGL was given them compressed: a block of 8 or 16 bytes holds four by four pixels, in the
S3TC formats DXT1 without alpha, DXT1 with one bit of it, DXT3 and DXT5. 01-12-2026 */
enum gl_frame_format_t : uint8_t {
    GL_FRAME_RGBA8,
    GL_FRAME_R16, GL_FRAME_RG16, GL_FRAME_RGBA16,
    GL_FRAME_R16F, GL_FRAME_RG16F, GL_FRAME_RGBA16F,
    GL_FRAME_R32F, GL_FRAME_RG32F, GL_FRAME_RGBA32F,
    GL_FRAME_RGB10_A2, GL_FRAME_R11G11B10F,
    GL_FRAME_DXT1, GL_FRAME_DXT1_ALPHA, GL_FRAME_DXT3, GL_FRAME_DXT5,
    GL_FRAME_FORMAT_COUNT
};

/**
 * gl_frame_format_info_t tells how a format stores a pixel: how many numbers the pixel has,
 * how many bytes each number takes, which is 0 for a packed format, whose pixel takes four
 * bytes as a whole, and for a format of blocks, whether the numbers are floats, and how many
 * bytes a block of four by four pixels takes, which is 0 for a format without blocks.
 * 01-12-2026
 */
struct gl_frame_format_info_t {
    uint8_t channels;
    uint8_t channel_bytes;
    bool floats;
    uint8_t block_bytes;
};

/**
 * gl_frame_format_info answers how a format stores a pixel. 01-12-2026
 *
 * @param format  A gl_frame_format_t; any other number is answered as GL_FRAME_RGBA8.
 */
inline gl_frame_format_info_t gl_frame_format_info(uint8_t format) {
    const gl_frame_format_info_t infos[GL_FRAME_FORMAT_COUNT] = {
        {4, 1, false, 0}, {1, 2, false, 0}, {2, 2, false, 0}, {4, 2, false, 0},
        {1, 2, true, 0}, {2, 2, true, 0}, {4, 2, true, 0}, {1, 4, true, 0}, {2, 4, true, 0},
        {4, 4, true, 0}, {4, 0, false, 0}, {3, 0, true, 0}, {3, 0, false, 8},
        {4, 0, false, 8}, {4, 0, false, 16}, {4, 0, false, 16},
    };
    return infos[format < GL_FRAME_FORMAT_COUNT ? format : (uint8_t)GL_FRAME_RGBA8];
}

/**
 * gl_frame_format_bytes answers how many bytes one pixel takes in a format without blocks.
 * 01-12-2026
 *
 * @param format  A gl_frame_format_t.
 */
inline int gl_frame_format_bytes(uint8_t format) {
    const gl_frame_format_info_t info = gl_frame_format_info(format);
    return info.channel_bytes == 0 ? 4 : info.channels * info.channel_bytes;
}

/**
 * gl_frame_level_bytes answers how many bytes one image of a level takes in a format. A
 * level is half as wide and as high as the one before it, and never smaller than one pixel;
 * a format of blocks stores whole blocks. 01-12-2026
 *
 * @param format         A gl_frame_format_t.
 * @param width, height  The size of the first level.
 * @param level          The level, counted from 0.
 */
inline size_t gl_frame_level_bytes(uint8_t format, int width, int height, int level) {
    const size_t wide = (size_t)(width >> level > 1 ? width >> level : 1);
    const size_t high = (size_t)(height >> level > 1 ? height >> level : 1);
    const size_t block = gl_frame_format_info(format).block_bytes;
    if (block > 0)
        return ((wide + 3) / 4) * ((high + 3) / 4) * block;
    return wide * high * (size_t)gl_frame_format_bytes(format);
}

/**
 * gl_frame_half_to_float answers the number a float of 16 bits stands for. 01-12-2026
 */
inline float gl_frame_half_to_float(uint16_t half) {
    const int exponent = (half >> 10) & 31;
    const float fraction = (float)(half & 1023) / 1024.0f;
    float value;
    if (exponent == 0)
        value = std::ldexp(fraction, -14);
    else if (exponent == 31)
        value = fraction == 0 ? INFINITY : NAN;
    else
        value = std::ldexp(1.0f + fraction, exponent - 15);
    return (half & 0x8000) ? -value : value;
}

#endif
