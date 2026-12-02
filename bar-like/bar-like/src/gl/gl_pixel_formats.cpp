/**
 * @file gl_pixel_formats.cpp
 * This file knows the formats of pixels. An internal format of OpenGL tells what a texture
 * keeps of a pixel, and from it the file decides the form the layer keeps the pixels in: four
 * bytes for most, and for a format that holds more than a byte for a channel, or numbers
 * beyond 0 to 1, a form of that width. The caller of OpenGL hands pixels over in one of many
 * layouts, a format and a type, and the file turns a row of them into the kept form. It also
 * answers what a picture on the card keeps of an internal format, and which format of blocks
 * a compressed internal format is. 01-12-2026
 */

#include <algorithm>
#include <cmath>
#include <cstring>

#include "gl_layer/gl_pixels.h"

namespace {

/* What a texture keeps of a pixel, by the family of its internal format. 01-12-2026 */
enum base_t : uint8_t { BASE_RGBA, BASE_RGB, BASE_ALPHA, BASE_LUMINANCE, BASE_LUMINANCE_ALPHA,
        BASE_INTENSITY, BASE_RED, BASE_RG, BASE_UNREADABLE };

base_t base_of(GLenum internal) {
    switch (internal) {
        case 4: case GL_RGBA: case GL_RGBA8: case GL_RGBA16: case GL_RGBA16F: case GL_RGBA32F:
        case GL_SRGB_ALPHA: case GL_SRGB8_ALPHA8: case GL_COMPRESSED_RGBA: case GL_RGB5_A1:
        case GL_RGBA4: case GL_RGB10_A2: case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:
        case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT: case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT:
        case GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT: case GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT3_EXT:
        case GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT:
            return BASE_RGBA;
        case 3: case GL_RGB: case GL_RGB8: case GL_RGB16: case GL_RGB16F: case GL_RGB32F:
        case GL_SRGB: case GL_SRGB8: case GL_COMPRESSED_RGB: case GL_RGB5: case GL_RGB565:
        case GL_R11F_G11F_B10F: case GL_COMPRESSED_RGB_S3TC_DXT1_EXT:
        case GL_COMPRESSED_SRGB_S3TC_DXT1_EXT:
            return BASE_RGB;
        case GL_ALPHA: case GL_ALPHA8: case GL_ALPHA16: case GL_COMPRESSED_ALPHA:
            return BASE_ALPHA;
        case 1: case GL_LUMINANCE: case GL_LUMINANCE8: case GL_LUMINANCE16:
        case GL_COMPRESSED_LUMINANCE:
            return BASE_LUMINANCE;
        case 2: case GL_LUMINANCE_ALPHA: case GL_LUMINANCE8_ALPHA8:
        case GL_COMPRESSED_LUMINANCE_ALPHA:
            return BASE_LUMINANCE_ALPHA;
        case GL_INTENSITY: case GL_INTENSITY8: case GL_INTENSITY16:
            return BASE_INTENSITY;
        case GL_RED: case GL_R8: case GL_R16: case GL_R16F: case GL_R32F:
            return BASE_RED;
        case GL_RG: case GL_RG8: case GL_RG16: case GL_RG16F: case GL_RG32F:
            return BASE_RG;
    }
    return BASE_UNREADABLE;
}

/* Answers the wide form the pixels of an internal format are kept in, or GL_FRAME_RGBA8 for
a format that four bytes hold. A format of three colours is kept with an alpha of 1. The two
packed formats are kept in the next wider form here, because pixels are not handed over
packed. 01-12-2026 */
uint8_t wide_format_of(GLenum internal) {
    switch (internal) {
        case GL_R16: return GL_FRAME_R16;
        case GL_RG16: return GL_FRAME_RG16;
        case GL_RGB16: case GL_RGBA16: case GL_RGB10_A2: return GL_FRAME_RGBA16;
        case GL_R16F: return GL_FRAME_R16F;
        case GL_RG16F: return GL_FRAME_RG16F;
        case GL_RGB16F: case GL_RGBA16F: case GL_R11F_G11F_B10F: return GL_FRAME_RGBA16F;
        case GL_R32F: return GL_FRAME_R32F;
        case GL_RG32F: return GL_FRAME_RG32F;
        case GL_RGB32F: case GL_RGBA32F: return GL_FRAME_RGBA32F;
    }
    return GL_FRAME_RGBA8;
}

/* Answers the bytes of one component of a type, or 0 for a type the layer cannot read.
GL_UNSIGNED_INT_8_8_8_8_REV packs a pixel as its four bytes in order on this machine.
01-12-2026 */
int component_bytes(GLenum type, int components) {
    switch (type) {
        case GL_UNSIGNED_BYTE: return 1;
        case GL_UNSIGNED_INT_8_8_8_8_REV: return components == 4 ? 1 : 0;
        case GL_UNSIGNED_SHORT: return 2;
        case GL_HALF_FLOAT: return 2;
        case GL_FLOAT: return 4;
    }
    return 0;
}

/* Answers the float of 16 bits nearest to a number; one too large for it becomes infinite.
01-12-2026 */
uint16_t float_to_half(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    const uint32_t sign = (bits >> 16) & 0x8000;
    const int exponent = (int)((bits >> 23) & 0xFF) - 127 + 15;
    const uint32_t mantissa = bits & 0x7FFFFF;
    if (exponent >= 31)
        return (uint16_t)(sign | 0x7C00 | (std::isnan(value) ? 0x200 : 0));
    if (exponent <= 0) {
        if (exponent < -10)
            return (uint16_t)sign;
        return (uint16_t)(sign | (((mantissa | 0x800000) >> (1 - exponent)) + 0x1000) >> 13);
    }
    return (uint16_t)(sign | (((uint32_t)exponent << 10) + ((mantissa + 0x1000) >> 13)));
}

/* Answers a colour from 0 to 1 as a byte; what is not a number becomes 0. 01-12-2026 */
uint8_t to_byte(float value) {
    if (!(value > 0))
        return 0;
    return (uint8_t)(std::min(value, 1.0f) * 255.0f + 0.5f);
}

/* Reads one component as a byte from 0 to 255. 01-12-2026 */
uint8_t read_byte(const unsigned char *at, GLenum type) {
    uint16_t two = 0;
    float four = 0;
    switch (type) {
        case GL_UNSIGNED_SHORT: memcpy(&two, at, sizeof(two)); return (uint8_t)(two >> 8);
        case GL_HALF_FLOAT:
            memcpy(&two, at, sizeof(two));
            return to_byte(gl_frame_half_to_float(two));
        case GL_FLOAT: memcpy(&four, at, sizeof(four)); return to_byte(four);
    }
    return *at;
}

/* Reads one component as the number it stands for, with whole numbers brought to 0 to 1.
01-12-2026 */
float read_number(const unsigned char *at, GLenum type) {
    uint16_t two = 0;
    float four = 0;
    switch (type) {
        case GL_UNSIGNED_SHORT: memcpy(&two, at, sizeof(two)); return (float)two / 65535.0f;
        case GL_HALF_FLOAT: memcpy(&two, at, sizeof(two)); return gl_frame_half_to_float(two);
        case GL_FLOAT: memcpy(&four, at, sizeof(four)); return four;
    }
    return (float)*at / 255.0f;
}

/* Writes the four bytes the renderer samples for one pixel of a texture, from the red, green,
blue and alpha the caller gave. A channel the texture's format lacks is written as 255.
01-12-2026 */
void write_bytes(uint8_t base, const uint8_t in[4], uint8_t *out) {
    const uint8_t r = in[0], a = in[3];
    switch (base) {
        case BASE_RGBA: out[0] = r; out[1] = in[1]; out[2] = in[2]; out[3] = a; break;
        case BASE_RGB: out[0] = r; out[1] = in[1]; out[2] = in[2]; out[3] = 255; break;
        case BASE_ALPHA: out[0] = out[1] = out[2] = 255; out[3] = a; break;
        case BASE_LUMINANCE: out[0] = out[1] = out[2] = r; out[3] = 255; break;
        case BASE_LUMINANCE_ALPHA: out[0] = out[1] = out[2] = r; out[3] = a; break;
        case BASE_INTENSITY: out[0] = out[1] = out[2] = out[3] = r; break;
        case BASE_RED: out[0] = r; out[1] = out[2] = 0; out[3] = 255; break;
        case BASE_RG: out[0] = r; out[1] = in[1]; out[2] = 0; out[3] = 255; break;
    }
}

/* Writes one pixel of a wide form from red, green, blue and alpha; a format of three colours
gets an alpha of 1. 01-12-2026 */
void write_wide(const gl_pixel_kind_t &kind, const float in[4], uint8_t *out) {
    const float value[4] = {in[0], in[1], in[2], kind.base == BASE_RGB ? 1.0f : in[3]};
    const gl_frame_format_info_t info = gl_frame_format_info(kind.format);
    for (int channel = 0; channel < info.channels; channel++) {
        const float number = value[channel];
        if (info.channel_bytes == 4) {
            memcpy(out + channel * 4, &number, 4);
            continue;
        }
        const uint16_t two = info.floats ? float_to_half(number)
                : (uint16_t)(std::clamp(number > 0 ? number : 0.0f, 0.0f, 1.0f) * 65535.0f + 0.5f);
        memcpy(out + channel * 2, &two, 2);
    }
}

/* Copies a row of pixels that come as four bytes each into a texture that keeps all four,
with red and blue changing places when the caller gave blue first. This is the layout most
images come in, and it needs no look at the single components. 01-12-2026 */
void copy_row(const unsigned char *in, uint8_t *out, int width, bool blue_first) {
    if (!blue_first) {
        memcpy(out, in, (size_t)width * 4);
        return;
    }
    for (int column = 0; column < width; column++, in += 4, out += 4) {
        out[0] = in[2];
        out[1] = in[1];
        out[2] = in[0];
        out[3] = in[3];
    }
}

/* Answers whether a row comes in the very form its texture keeps it in: as many numbers for
a pixel, in the same order, each of the same kind and width. 02-12-2026 */
bool comes_as_kept(const gl_pixel_layout_t &layout, const gl_pixel_kind_t &kind) {
    const gl_frame_format_info_t info = gl_frame_format_info(kind.format);
    const GLenum type = info.channel_bytes == 4 ? GL_FLOAT
            : info.floats ? GL_HALF_FLOAT : GL_UNSIGNED_SHORT;
    const bool family = kind.base == BASE_RED || kind.base == BASE_RG || kind.base == BASE_RGBA;
    if (!family || info.channel_bytes < 2 || layout.type != type
            || layout.components != info.channels || layout.bytes != info.channel_bytes)
        return false;
    for (int channel = 0; channel < info.channels; channel++) {
        if (layout.place[channel] != channel)
            return false;
    }
    return true;
}

/* Turns a row into pixels of a wide form, through the numbers the components stand for; a
row that comes in that form is copied. 02-12-2026 */
void convert_wide_row(const gl_pixel_layout_t &layout, const gl_pixel_kind_t &kind,
        const unsigned char *in, uint8_t *out, int width) {
    const int each = gl_frame_format_bytes(kind.format);
    if (comes_as_kept(layout, kind)) {
        memcpy(out, in, (size_t)width * each);
        return;
    }
    for (int column = 0; column < width; column++, in += layout.bytes * layout.components) {
        float rgba[4] = {0, 0, 0, 1};
        for (int channel = 0; channel < 4; channel++) {
            if (layout.place[channel] >= 0)
                rgba[channel] = read_number(in + layout.place[channel] * layout.bytes,
                        layout.type);
        }
        write_wide(kind, rgba, out + (size_t)column * each);
    }
}

} // namespace

gl_pixel_kind_t gl_pixels_kind(GLenum internal) {
    const base_t base = base_of(internal);
    gl_pixel_kind_t kind;
    kind.base = base;
    kind.format = wide_format_of(internal);
    kind.readable = base != BASE_UNREADABLE;
    kind.has_colour = base != BASE_ALPHA;
    kind.has_alpha = base == BASE_RGBA || base == BASE_ALPHA || base == BASE_LUMINANCE_ALPHA
            || base == BASE_INTENSITY;
    return kind;
}

uint8_t gl_pixels_block_format(GLenum internal) {
    switch (internal) {
        case GL_COMPRESSED_RGB_S3TC_DXT1_EXT: case GL_COMPRESSED_SRGB_S3TC_DXT1_EXT:
            return GL_FRAME_DXT1;
        case GL_COMPRESSED_RGBA_S3TC_DXT1_EXT: case GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT:
            return GL_FRAME_DXT1_ALPHA;
        case GL_COMPRESSED_RGBA_S3TC_DXT3_EXT: case GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT3_EXT:
            return GL_FRAME_DXT3;
        case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT: case GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT:
            return GL_FRAME_DXT5;
    }
    return GL_FRAME_RGBA8;
}

uint8_t gl_pixels_surface_format(GLenum internal) {
    if (internal == GL_RGB10_A2)
        return GL_FRAME_RGB10_A2;
    return internal == GL_R11F_G11F_B10F ? (uint8_t)GL_FRAME_R11G11B10F : wide_format_of(internal);
}

bool gl_pixels_layout(GLenum format, GLenum type, gl_pixel_layout_t *layout) {
    switch (format) {
        case GL_RGBA: *layout = {4, {0, 1, 2, 3}, 0, type}; break;
        case GL_BGRA: *layout = {4, {2, 1, 0, 3}, 0, type}; break;
        case GL_RGB: *layout = {3, {0, 1, 2, -1}, 0, type}; break;
        case GL_BGR: *layout = {3, {2, 1, 0, -1}, 0, type}; break;
        case GL_RG: *layout = {2, {0, 1, -1, -1}, 0, type}; break;
        case GL_RED: *layout = {1, {0, -1, -1, -1}, 0, type}; break;
        case GL_ALPHA: *layout = {1, {-1, -1, -1, 0}, 0, type}; break;
        case GL_LUMINANCE: *layout = {1, {0, 0, 0, -1}, 0, type}; break;
        case GL_LUMINANCE_ALPHA: *layout = {2, {0, 0, 0, 1}, 0, type}; break;
        default: return false;
    }
    layout->bytes = component_bytes(type, layout->components);
    return layout->bytes > 0;
}

void gl_pixels_convert_row(const gl_pixel_layout_t &layout, const gl_pixel_kind_t &kind,
        const unsigned char *in, uint8_t *out, int width) {
    if (kind.format != GL_FRAME_RGBA8) {
        convert_wide_row(layout, kind, in, out, width);
        return;
    }
    const bool four_bytes = layout.bytes == 1 && layout.components == 4 && kind.base == BASE_RGBA
            && layout.place[1] == 1 && layout.place[3] == 3;
    if (four_bytes) {
        copy_row(in, out, width, layout.place[0] == 2);
        return;
    }
    for (int column = 0; column < width; column++, in += layout.bytes * layout.components) {
        uint8_t rgba[4] = {0, 0, 0, 255};
        for (int channel = 0; channel < 4; channel++) {
            if (layout.place[channel] >= 0)
                rgba[channel] = read_byte(in + layout.place[channel] * layout.bytes, layout.type);
        }
        write_bytes(kind.base, rgba, out + column * 4);
    }
}

void gl_pixels_fill_empty(const gl_pixel_kind_t &kind, uint8_t *out, size_t count) {
    const size_t each = (size_t)gl_frame_format_bytes(kind.format);
    uint8_t empty[16] = {};
    const uint8_t no_bytes[4] = {};
    const float no_numbers[4] = {};
    if (kind.format == GL_FRAME_RGBA8)
        write_bytes(kind.base, no_bytes, empty);
    else
        write_wide(kind, no_numbers, empty);
    /* Zeros are what the caller's memory holds already. 01-12-2026 */
    if (std::all_of(empty, empty + each, [](uint8_t byte) { return byte == 0; }))
        return;
    for (size_t i = 0; i < count; i++)
        memcpy(out + i * each, empty, each);
}

uint8_t gl_pixels_colour_channels(GLenum internal, bool *has_alpha) {
    const base_t base = base_of(internal);
    *has_alpha = base == BASE_RGBA;
    switch (base) {
        case BASE_RGBA: case BASE_RGB: return 7;
        case BASE_RG: return 3;
        case BASE_RED: return 1;
        default: return 0;
    }
}

size_t gl_pixels_packed_bytes(GLenum format, GLenum type) {
    if (format == GL_DEPTH_STENCIL)
        return type == GL_UNSIGNED_INT_24_8 ? 4 : 0;
    gl_pixel_layout_t layout = {1, {0, -1, -1, -1}, 0, type};
    if (format == GL_DEPTH_COMPONENT || format == GL_STENCIL_INDEX)
        return (size_t)component_bytes(type, 1);
    return gl_pixels_layout(format, type, &layout) ? (size_t)layout.components * layout.bytes : 0;
}
