/**
 * @file gl_draw_blocks.cpp
 * This file unpacks the pixels of textures that were given in the S3TC formats, DXT1, DXT3
 * and DXT5, for a device that does not sample those formats itself. Such an image is a grid
 * of blocks of four by four pixels; a block holds two colours of 16 bits and, for every
 * pixel, which mix of the two it takes, and the formats differ in how a block holds alpha.
 * 01-12-2026
 */

#include <algorithm>
#include <cstring>

#include "gl_draw/gl_draw_targets.h"

namespace {

/* The three ways a block holds alpha. 01-12-2026 */
enum alpha_t { ALPHA_OF_COLOUR, ALPHA_EXPLICIT, ALPHA_INTERPOLATED };

/* How a format of blocks holds alpha, and whether it has alpha at all: every pixel of the
DXT1 format without alpha is opaque. 01-12-2026 */
struct format_t {
    alpha_t alpha;
    bool has_alpha;
};

format_t format_of(uint8_t format) {
    switch (format) {
        case GL_FRAME_DXT1: return {ALPHA_OF_COLOUR, false};
        case GL_FRAME_DXT1_ALPHA: return {ALPHA_OF_COLOUR, true};
        case GL_FRAME_DXT3: return {ALPHA_EXPLICIT, true};
    }
    return {ALPHA_INTERPOLATED, true};
}

/* Writes a colour of 16 bits, five of red, six of green and five of blue, as three bytes.
01-12-2026 */
void expand_565(uint16_t packed, uint8_t *rgb) {
    const int r = packed >> 11, g = (packed >> 5) & 63, b = packed & 31;
    rgb[0] = (uint8_t)((r << 3) | (r >> 2));
    rgb[1] = (uint8_t)((g << 2) | (g >> 4));
    rgb[2] = (uint8_t)((b << 3) | (b >> 2));
}

/* Unpacks the colours of a block into 16 pixels of four bytes. A block whose first colour is
not the greater one has three colours and a fourth entry that is black, and see-through
where the format takes alpha from the colour; only DXT1 has such blocks. 01-12-2026 */
void unpack_colours(const uint8_t *block, bool may_punch, uint8_t pixels[16][4]) {
    uint16_t first, second;
    memcpy(&first, block, 2);
    memcpy(&second, block + 2, 2);
    uint8_t palette[4][4] = {{0, 0, 0, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}, {0, 0, 0, 255}};
    expand_565(first, palette[0]);
    expand_565(second, palette[1]);
    const bool four = first > second || !may_punch;
    for (int i = 0; i < 3; i++) {
        const int a = palette[0][i], b = palette[1][i];
        palette[2][i] = (uint8_t)(four ? (2 * a + b) / 3 : (a + b) / 2);
        palette[3][i] = (uint8_t)(four ? (a + 2 * b) / 3 : 0);
    }
    if (!four)
        palette[3][3] = 0;
    uint32_t picks;
    memcpy(&picks, block + 4, 4);
    for (int i = 0; i < 16; i++)
        memcpy(pixels[i], palette[(picks >> (2 * i)) & 3], 4);
}

/* Writes the alpha that DXT3 holds for each pixel as four bits. 01-12-2026 */
void unpack_explicit_alpha(const uint8_t *block, uint8_t pixels[16][4]) {
    for (int i = 0; i < 16; i++) {
        const int nibble = (block[i / 2] >> (4 * (i % 2))) & 15;
        pixels[i][3] = (uint8_t)(nibble * 17);
    }
}

/* Writes the alpha that DXT5 holds as two alphas and, for each pixel, which mix of them it
takes. 01-12-2026 */
void unpack_interpolated_alpha(const uint8_t *block, uint8_t pixels[16][4]) {
    const int a = block[0], b = block[1];
    uint8_t palette[8] = {(uint8_t)a, (uint8_t)b, 0, 0, 0, 0, 0, 255};
    const int steps = a > b ? 7 : 5;
    for (int i = 1; i < steps; i++)
        palette[i + 1] = (uint8_t)(((steps - i) * a + i * b) / steps);
    uint64_t picks = 0;
    memcpy(&picks, block + 2, 6);
    for (int i = 0; i < 16; i++)
        pixels[i][3] = palette[(picks >> (3 * i)) & 7];
}

void unpack_block(const format_t &format, const uint8_t *block, uint8_t pixels[16][4]) {
    if (format.alpha == ALPHA_OF_COLOUR) {
        unpack_colours(block, true, pixels);
        return;
    }
    unpack_colours(block + 8, false, pixels);
    if (format.alpha == ALPHA_EXPLICIT)
        unpack_explicit_alpha(block, pixels);
    else
        unpack_interpolated_alpha(block, pixels);
}

/* Copies the pixels of an unpacked block that lie inside an image of four bytes a pixel.
01-12-2026 */
void place_block(const uint8_t pixels[16][4], bool has_alpha, int left, int top, int width,
        int height, uint8_t *image) {
    for (int i = 0; i < 16; i++) {
        const int x = left + i % 4, y = top + i / 4;
        if (x >= width || y >= height)
            continue;
        uint8_t *out = image + ((size_t)y * width + x) * 4;
        memcpy(out, pixels[i], 4);
        if (!has_alpha)
            out[3] = 255;
    }
}

} // namespace

std::vector<uint8_t> gl_draw_unblock(const gl_frame_pixels_t &pixels) {
    const format_t format = format_of(pixels.format);
    const size_t block_bytes = gl_frame_format_info(pixels.format).block_bytes;
    const size_t each = gl_frame_level_bytes(pixels.format, pixels.width, pixels.height, 0);
    const size_t plain = (size_t)pixels.width * pixels.height * 4;
    const int across = (pixels.width + 3) / 4, down = (pixels.height + 3) / 4;
    std::vector<uint8_t> unpacked(plain * pixels.layers);
    for (int layer = 0; layer < pixels.layers; layer++) {
        const uint8_t *blocks = pixels.bytes.data() + each * layer;
        if (each * (layer + 1) > pixels.bytes.size())
            break;
        for (int at = 0; at < across * down; at++) {
            uint8_t block[16][4];
            unpack_block(format, blocks + (size_t)at * block_bytes, block);
            place_block(block, format.has_alpha, at % across * 4, at / across * 4, pixels.width,
                    pixels.height, unpacked.data() + plain * layer);
        }
    }
    return unpacked;
}
