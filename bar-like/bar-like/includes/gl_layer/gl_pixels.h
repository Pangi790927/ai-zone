#ifndef GL_PIXELS_H
#define GL_PIXELS_H

/**
 * @file gl_pixels.h
 * This header is internal to the OpenGL layer. It declares what the layer keeps of the images
 * that textures are given: the pixels of the first level of a 2D texture, of a 3D texture and
 * of the faces of a cube, as the renderer samples them, the reading of the layouts they are
 * handed over in, and the report of the memory they take. 01-12-2026
 */

#include <cstdio>

#include <glad/glad.h>

#include "gl_layer/gl_frame.h"
#include "gl_layer/gl_model.h"

/**
 * gl_is_first_level_2d answers whether an image is the one the layer keeps the pixels of: the
 * first level of a 2D texture. 01-12-2026
 */
inline bool gl_is_first_level_2d(GLenum target, GLint level) {
    return target == GL_TEXTURE_2D && level == 0;
}

/**
 * gl_texture_first answers the image the pixels of a texture begin with: the first level of
 * a 2D or a 3D texture, or of the first face of a cube. 01-12-2026
 *
 * @return The image, or nullptr when the texture has none.
 */
const gl_image_t *gl_texture_first(const gl_texture_t &texture);

/**
 * gl_pixels_store gives a texture pixels of its first level, read from what the caller of
 * OpenGL hands over under the pixel-store state: the image of a 2D texture, one face of a
 * cube, or all the slices of a 3D texture. An image in a layout the layer cannot read leaves
 * the texture marked as unreadable and without pixels. 01-12-2026
 *
 * @param texture   The texture; the size of its first level must be set already.
 * @param internal  The internal format the texture keeps the image in.
 * @param layer     The face of a cube, counted from 0, and 0 for any other texture.
 * @param format, type   The layout of the pixels handed over.
 * @param data      The pixels, or a place in the bound unpack buffer; null for an image whose
 *                  pixels are given later.
 */
void gl_pixels_store(gl_texture_t *texture, GLenum internal, int layer, GLenum format,
        GLenum type, const void *data);

/**
 * gl_pixel_kind_t is how the layer keeps the pixels of a texture of one internal format:
 * the family of the format, which tells the channels a texture keeps and is the file's own
 * word, the gl_frame_format_t the kept pixels have, whether the layer can read the format at
 * all, and whether it holds colour and alpha. 01-12-2026
 */
struct gl_pixel_kind_t {
    uint8_t base = 0;
    uint8_t format = GL_FRAME_RGBA8;
    bool readable = false;
    bool has_colour = true;
    bool has_alpha = true;
};

/**
 * gl_pixels_kind answers how the pixels of an internal format are kept. 01-12-2026
 */
gl_pixel_kind_t gl_pixels_kind(GLenum internal);

/**
 * gl_pixel_layout_t is a layout pixels are handed to OpenGL in: how many components a pixel
 * has, where red, green, blue and alpha stand among them, with -1 for one the layout lacks,
 * the bytes of a component, and its type. 01-12-2026
 */
struct gl_pixel_layout_t {
    int components;
    int place[4];
    int bytes;
    GLenum type;
};

/**
 * gl_pixels_layout answers the layout a format and a type name. 01-12-2026
 *
 * @return False for a layout the layer cannot read; the layout is then not to be used.
 */
bool gl_pixels_layout(GLenum format, GLenum type, gl_pixel_layout_t *layout);

/**
 * gl_pixels_convert_row turns a row of pixels the caller of OpenGL handed over into kept
 * pixels. A component the layout lacks counts as 0 for a colour and as 1 for alpha, and a
 * layout of luminance gives its one value as red, green and blue. 01-12-2026
 *
 * @param layout  The layout of the row.
 * @param kind    How the texture keeps its pixels.
 * @param in      The first pixel of the row.
 * @param out     Where the kept pixels are written.
 * @param width   How many pixels the row has.
 */
void gl_pixels_convert_row(const gl_pixel_layout_t &layout, const gl_pixel_kind_t &kind,
        const unsigned char *in, uint8_t *out, int width);

/**
 * gl_pixels_fill_empty writes the pixel a texture starts with, black and see-through where
 * its format has those channels, over pixels that hold zeros. 01-12-2026
 *
 * @param kind   How the texture keeps its pixels.
 * @param out    The kept pixels.
 * @param count  How many there are.
 */
void gl_pixels_fill_empty(const gl_pixel_kind_t &kind, uint8_t *out, size_t count);

/**
 * gl_pixels_colour_channels answers which of red, green and blue an internal format of colour
 * holds, as the bits 1, 2 and 4, which is what a picture of colour on the card keeps of it.
 * 01-12-2026
 *
 * @param has_alpha  Where it is written whether the format holds alpha too.
 *
 * @return The bits, or 0 for a format that is none of colour the layer draws into.
 */
uint8_t gl_pixels_colour_channels(GLenum internal, bool *has_alpha);

/**
 * gl_pixels_block_format answers the gl_frame_format_t of the blocks an image of a compressed
 * internal format comes in, and GL_FRAME_RGBA8 for a format whose blocks the layer does not
 * know. Only the S3TC formats are known. 01-12-2026
 */
uint8_t gl_pixels_block_format(GLenum internal);

/**
 * gl_pixels_surface_format answers the gl_frame_format_t in which a picture of an internal
 * format of colour is asked to be kept on the card. 01-12-2026
 */
uint8_t gl_pixels_surface_format(GLenum internal);

/**
 * gl_pixels_packed_bytes answers how many bytes one pixel takes in a layout that pixels are
 * handed to the caller of OpenGL in. 01-12-2026
 *
 * @return The bytes, or 0 for a layout the layer does not know.
 */
size_t gl_pixels_packed_bytes(GLenum format, GLenum type);

/**
 * gl_pixels_empty takes the pixels of a texture away, for a first level that is given anew.
 * The memory for its pixels is taken only when they are filled or drawn with. 01-12-2026
 *
 * @param internal  The internal format of the new first level.
 */
void gl_pixels_empty(gl_texture_t *texture, GLenum internal);

/**
 * gl_pixels_ensure gives a texture pixels when it has none and its first level has a size and
 * a format the layer can read: black and see-through where the format has those channels.
 * The pixels have the shape of the texture: one image, six faces or the slices of a 3D
 * texture. 01-12-2026
 *
 * @return True when the texture has pixels afterwards. Their bytes may have gone to the
 *         card, see gl_frame_pixels_t.
 */
bool gl_pixels_ensure(gl_texture_t *texture);

/**
 * gl_pixels_store_compressed gives a texture an image in a compressed format, as the blocks
 * it comes in: the image of a 2D texture or one face of a cube, of the first level or of a
 * smaller one that follows the levels given before. Only the S3TC formats are kept; a first
 * level in another one leaves the texture marked as unreadable and without pixels.
 * 01-12-2026
 *
 * @param texture     The texture; the size of its first level must be set already.
 * @param internal    The compressed format of the image.
 * @param layer       The face of a cube, counted from 0, and 0 for a 2D texture.
 * @param level       The level of the image.
 * @param data, size  The compressed image and its bytes.
 */
void gl_pixels_store_compressed(gl_texture_t *texture, GLenum internal, int layer, int level,
        const void *data, size_t size);

/**
 * gl_pixels_note_layout remembers, for the report of the counts, that an image of a layout
 * was handed over and whether the layer could read it. 01-12-2026
 *
 * @param internal      The internal format of the texture.
 * @param format, type  The layout of the pixels; 0 for an image given without pixels or in
 *                      a compressed format.
 */
void gl_pixels_note_layout(GLenum internal, GLenum format, GLenum type, bool readable);

/**
 * gl_pixels_frame_end measures how much memory the pixels of the textures take that the
 * layer still holds, at the end of a frame of the caller, for the report of the counts.
 * 01-12-2026
 */
void gl_pixels_frame_end();

/**
 * gl_pixels_write_report writes, to the report of the counts, how much memory the pixels of
 * the textures took at most, and which layouts of texture images were given during the run,
 * with whether each could be read. 01-12-2026
 */
void gl_pixels_write_report(FILE *file);

/* Makes the answers of the functions that give and change the pixels of textures the answers
of their OpenGL functions; the loader of the layer calls it. 01-12-2026 */
void gl_install_pixels();

#endif
