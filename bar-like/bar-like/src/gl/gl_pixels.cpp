/**
 * @file gl_pixels.cpp
 * This file keeps the pixels of textures: of 2D textures, of the six faces of cubes and of
 * the slices of 3D textures. glTexImage2D, glTexImage3D and glTexSubImage2D hand over pixels
 * in one of many layouts; the pixels of the first level are read, under the pixel-store
 * state, into the form the renderer samples, which gl_pixel_formats.cpp decides by the
 * internal format of the texture. The smaller levels are not kept: the renderer makes them
 * from the first. An image given in an S3TC format is kept as the blocks it came in, with
 * the smaller levels that are given after it, because the card takes the blocks as they are
 * and cannot make smaller levels of them. The renderer takes the bytes of a 2D texture away
 * once the card holds them; pixels that are given to a part of such a texture afterwards go
 * into a picture on the card, which the texture gets for it. An image in a layout the layer
 * cannot read leaves its texture without pixels, and the layout is logged once by
 * gl_pixels_report.cpp. 01-12-2026
 */

#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

#include "gl_layer.h"
#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_pixels.h"

namespace {

uint64_t images_made = 0;

/* Where the rows of an image handed over by the caller lie, under the pixel-store state.
01-12-2026 */
struct rows_t {
    const unsigned char *first;
    size_t stride;
};

/* The pixels come from the bound unpack buffer when there is one; `data` is then a place in
that buffer. 01-12-2026 */
const unsigned char *source_of(const void *data) {
    const gl_buffer_t *buffer = gl_bound_buffer(GL_PIXEL_UNPACK_BUFFER);
    if (!buffer)
        return static_cast<const unsigned char *>(data);
    const size_t offset = reinterpret_cast<size_t>(data);
    return offset < buffer->data.size() ? buffer->data.data() + offset : nullptr;
}

rows_t rows_of(const unsigned char *data, int width, int pixel_bytes) {
    const int row_length = (int)gl_get(GL_UNPACK_ROW_LENGTH);
    const int alignment = std::max(1, (int)gl_get(GL_UNPACK_ALIGNMENT));
    const size_t row_bytes = (size_t)(row_length > 0 ? row_length : width) * pixel_bytes;
    const size_t stride = (row_bytes + alignment - 1) / alignment * alignment;
    const size_t skip = (size_t)gl_get(GL_UNPACK_SKIP_ROWS) * stride
            + (size_t)gl_get(GL_UNPACK_SKIP_PIXELS) * pixel_bytes;
    return {data + skip, stride};
}

/* Reads a rectangle of pixels handed over by the caller into one of the images the pixels
of a texture hold. The caller may hand several images over at once, one after the other, as
the slices of a 3D texture come; `slice` tells which of them is read. 01-12-2026 */
void read_rectangle(gl_frame_pixels_t *pixels, const gl_pixel_kind_t &kind, int x, int y,
        int width, int height, const gl_pixel_layout_t &layout, const unsigned char *data,
        int layer = 0, int slice = 0) {
    const size_t each = (size_t)gl_frame_format_bytes(pixels->format);
    const rows_t rows = rows_of(data, width, layout.bytes * layout.components);
    const size_t image = (size_t)pixels->width * pixels->height * each;
    for (int row = 0; row < height; row++) {
        const unsigned char *in = rows.first + rows.stride * ((size_t)slice * height + row);
        uint8_t *out = pixels->bytes.data() + image * layer
                + ((size_t)(y + row) * pixels->width + x) * each;
        gl_pixels_convert_row(layout, kind, in, out, width);
    }
}

/* Makes the pixels of a texture anew: black and see-through where the format has those
channels, and what OpenGL gives for a channel where it lacks one. Pixels in a format of
blocks start as blocks of zeros, which are black. 01-12-2026 */
std::shared_ptr<gl_frame_pixels_t> make_pixels(const gl_pixel_kind_t &kind, int width,
        int height, uint8_t shape = GL_FRAME_SHAPE_2D, int layers = 1) {
    auto pixels = std::make_shared<gl_frame_pixels_t>();
    pixels->serial = ++images_made;
    pixels->width = width;
    pixels->height = height;
    pixels->shape = shape;
    pixels->layers = layers;
    pixels->format = kind.format;
    pixels->has_colour = kind.has_colour;
    pixels->has_alpha = kind.has_alpha;
    pixels->bytes.resize(gl_frame_level_bytes(kind.format, width, height, 0) * layers);
    if (gl_frame_format_info(kind.format).block_bytes == 0)
        gl_pixels_fill_empty(kind, pixels->bytes.data(), (size_t)width * height * layers);
    return pixels;
}

/* Answers the shape of the pixels a texture keeps and how many images they hold, by the
target it was bound to first; false for a kind of texture whose pixels are not kept.
01-12-2026 */
bool shape_of(const gl_texture_t &texture, const gl_image_t &first, uint8_t *shape,
        int *layers) {
    switch (texture.target) {
        case GL_TEXTURE_2D: *shape = GL_FRAME_SHAPE_2D; *layers = 1; return true;
        case GL_TEXTURE_CUBE_MAP: *shape = GL_FRAME_SHAPE_CUBE; *layers = 6; return true;
        case GL_TEXTURE_3D:
            *shape = GL_FRAME_SHAPE_3D;
            *layers = first.depth;
            return first.depth > 0;
    }
    return false;
}

bool in_image(const gl_frame_pixels_t &pixels, int x, int y, int width, int height) {
    return x >= 0 && y >= 0 && width >= 0 && height >= 0 && x + width <= pixels.width
            && y + height <= pixels.height;
}

/* Answers the pixels that a part of a texture's first level is read into, and writes where in
them the part begins. A texture with a picture on the card gets pixels of the part alone,
which are then drawn into the picture; any other texture gets the pixels it keeps. A texture
whose pixels are blocks, or have gone to the card, gets a picture on the card first, into
which what it holds is drawn. 01-12-2026 */
std::shared_ptr<gl_frame_pixels_t> pixels_for_part(gl_texture_t *texture,
        const gl_image_t &image, int width, int height, int *x, int *y) {
    const gl_frame_pixels_t *kept = texture->pixels.get();
    if (kept && (kept->on_card || gl_frame_format_info(kept->format).block_bytes > 0))
        gl_texture_surface(texture);
    if (!image.surface)
        return gl_pixels_ensure(texture) ? texture->pixels : nullptr;
    if (image.surface->depth_stencil || width <= 0 || height <= 0)
        return nullptr;
    *x = 0;
    *y = 0;
    return make_pixels(gl_pixels_kind(image.internal_format), width, height);
}

void tex_sub_image_2d(GLenum target, GLint level, GLint x, GLint y, GLsizei width,
        GLsizei height, GLenum format, GLenum type, const void *data) {
    gl_texture_t *texture = gl_bound_texture(target);
    if (!texture || !gl_is_first_level_2d(target, level))
        return;
    const auto found = texture->images.find({target, level});
    if (found == texture->images.end())
        return;
    const gl_image_t &image = found->second;
    int at_x = x, at_y = y;
    const std::shared_ptr<gl_frame_pixels_t> pixels = pixels_for_part(texture, image, width,
            height, &at_x, &at_y);
    if (!pixels)
        return;
    gl_pixel_layout_t layout;
    const unsigned char *source = source_of(data);
    const bool readable = gl_pixels_layout(format, type, &layout) && source
            && in_image(*pixels, at_x, at_y, width, height);
    gl_pixels_note_layout(image.internal_format, format, type, readable);
    if (!readable)
        return;
    read_rectangle(pixels.get(), gl_pixels_kind(image.internal_format), at_x, at_y, width,
            height, layout, source);
    pixels->version++;
    if (image.surface)
        gl_record_upload(pixels, image.surface, x, y);
}

} // namespace

void gl_pixels_empty(gl_texture_t *texture, GLenum internal) {
    texture->unreadable = !gl_pixels_kind(internal).readable;
    texture->levels_drawn = false;
    texture->pixels = nullptr;
}

const gl_image_t *gl_texture_first(const gl_texture_t &texture) {
    const GLenum first = texture.target == GL_TEXTURE_CUBE_MAP
            ? (GLenum)GL_TEXTURE_CUBE_MAP_POSITIVE_X : texture.target;
    const auto found = texture.images.find({first, 0});
    return found == texture.images.end() ? nullptr : &found->second;
}

/* Gives a texture pixels of a kind when it has none and its first level has a size.
01-12-2026 */
static bool ensure_kind(gl_texture_t *texture, const gl_pixel_kind_t &kind) {
    if (texture->pixels)
        return true;
    const gl_image_t *image = gl_texture_first(*texture);
    uint8_t shape = GL_FRAME_SHAPE_2D;
    int layers = 1;
    if (texture->unreadable || !image || image->width <= 0 || image->height <= 0
            || !shape_of(*texture, *image, &shape, &layers))
        return false;
    texture->pixels = make_pixels(kind, image->width, image->height, shape, layers);
    return true;
}

bool gl_pixels_ensure(gl_texture_t *texture) {
    const gl_image_t *image = gl_texture_first(*texture);
    return texture->pixels || (image && ensure_kind(texture,
            gl_pixels_kind(image->internal_format)));
}

/* Answers whether a texture keeps pixels that a new face of a cube can be read into: the
ones of a cube of the size its first level has now, in a format. 01-12-2026 */
static bool keeps_cube(const gl_texture_t &texture, const gl_image_t &image, uint8_t format) {
    return texture.pixels && texture.pixels->shape == GL_FRAME_SHAPE_CUBE
            && texture.pixels->width == image.width && texture.pixels->height == image.height
            && texture.pixels->format == format;
}

void gl_pixels_store(gl_texture_t *texture, GLenum internal, int layer, GLenum format,
        GLenum type, const void *data) {
    const gl_image_t *image = gl_texture_first(*texture);
    if (!image)
        return;
    /* The faces of a cube come one by one and share the pixels; any other image begins
    anew. 01-12-2026 */
    if (!keeps_cube(*texture, *image, gl_pixels_kind(internal).format))
        gl_pixels_empty(texture, internal);
    const unsigned char *source = source_of(data);
    /* An image given without pixels is empty until it is filled, and the layout named with it
    says nothing. 01-12-2026 */
    if (!source) {
        gl_pixels_note_layout(internal, 0, 0, !texture->unreadable);
        return;
    }
    gl_pixel_layout_t layout;
    const bool readable = gl_pixels_layout(format, type, &layout) && gl_pixels_ensure(texture)
            && layer < texture->pixels->layers;
    gl_pixels_note_layout(internal, format, type, readable);
    if (!readable) {
        texture->unreadable = true;
        texture->pixels = nullptr;
        return;
    }
    gl_frame_pixels_t *pixels = texture->pixels.get();
    const int slices = pixels->shape == GL_FRAME_SHAPE_3D ? pixels->layers : 1;
    for (int slice = 0; slice < slices; slice++)
        read_rectangle(pixels, gl_pixels_kind(internal), 0, 0, pixels->width, pixels->height,
                layout, source, layer + slice, slice);
    pixels->version++;
}

/* Answers where the blocks of one image of a level begin in pixels of blocks. 01-12-2026 */
static size_t block_place(const gl_frame_pixels_t &pixels, int level, int layer) {
    size_t place = 0;
    for (int before = 0; before < level; before++)
        place += gl_frame_level_bytes(pixels.format, pixels.width, pixels.height, before)
                * pixels.layers;
    return place + gl_frame_level_bytes(pixels.format, pixels.width, pixels.height, level)
            * layer;
}

/* Copies the blocks of one image of a level into the pixels of a texture. The levels come in
order, each after the one before it; the bytes grow by a level when its first image comes.
It answers false for blocks that do not fit what the texture keeps. 01-12-2026 */
static bool store_blocks(gl_frame_pixels_t *pixels, int level, int layer,
        const unsigned char *blocks, size_t size) {
    const size_t each = gl_frame_level_bytes(pixels->format, pixels->width, pixels->height,
            level);
    if (pixels->on_card || layer >= pixels->layers || level > pixels->levels_given
            || size < each)
        return false;
    if (level == pixels->levels_given) {
        pixels->bytes.resize(pixels->bytes.size() + each * pixels->layers);
        pixels->levels_given++;
    }
    memcpy(pixels->bytes.data() + block_place(*pixels, level, layer), blocks, each);
    pixels->version++;
    return true;
}

void gl_pixels_store_compressed(gl_texture_t *texture, GLenum internal, int layer, int level,
        const void *data, size_t size) {
    const gl_image_t *image = gl_texture_first(*texture);
    gl_pixel_kind_t kind = gl_pixels_kind(internal);
    kind.format = gl_pixels_block_format(internal);
    const bool blocks = gl_frame_format_info(kind.format).block_bytes > 0;
    const bool cube = texture->target == GL_TEXTURE_CUBE_MAP;
    const bool goes_on = level > 0 || (image && cube && keeps_cube(*texture, *image, kind.format));
    if (!goes_on)
        gl_pixels_empty(texture, internal);
    const auto *bytes = static_cast<const unsigned char *>(data);
    const bool readable = blocks && !texture->unreadable && bytes && size > 0
            && !gl_bound_buffer(GL_PIXEL_UNPACK_BUFFER) && ensure_kind(texture, kind)
            && texture->pixels->format == kind.format
            && store_blocks(texture->pixels.get(), level, layer, bytes, size);
    if (level == 0)
        gl_pixels_note_layout(internal, 0, 0, readable);
    /* A smaller level that does not fit is passed over, and the texture keeps the levels it
    has. 01-12-2026 */
    if (!readable && level == 0) {
        texture->unreadable = true;
        texture->pixels = nullptr;
    }
}

uint64_t gl_layer_pixel_bytes() {
    uint64_t bytes = 0;
    for (const auto &[name, texture] : gl_model.textures.objects)
        bytes += texture.pixels ? texture.pixels->bytes.size() : 0;
    return bytes;
}

void gl_install_pixels() {
    GL_ANSWER(TexSubImage2D, tex_sub_image_2d);
}
