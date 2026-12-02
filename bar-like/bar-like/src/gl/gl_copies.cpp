/**
 * @file gl_copies.cpp
 * This file answers the OpenGL functions that move pixels between pictures, and the ones that
 * hand pixels back to the caller. A copy from one picture to another, which is what
 * glBlitFramebuffer and glCopyTexSubImage2D ask for, is recorded as the drawing of a textured
 * rectangle, with a program of fixed function that hands its positions on as they are: the
 * renderer then needs nothing beyond what it replays draws with, and the copy keeps its
 * place in the order of the frame. The pixels a texture is given after it got a
 * picture on the card reach that picture the same way. A copy of depth and stencil is an
 * item of its own kind, which the card copies as it is. Pixels cannot be handed back from a
 * picture, because the pictures are drawn after RecoilEngine has gone on: glReadPixels is
 * answered with zeros and counted, and glGetTexImage is answered from the pixels the layer
 * keeps where it keeps them. 01-12-2026
 */

#include <algorithm>
#include <cstring>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_pixels.h"
#include "gl_layer/gl_shaded.h"

namespace {

/* The corners of a rectangle as two triangles: for each corner, how far it lies from the
first corner of the rectangle toward the second, along x and along y. 01-12-2026 */
const float CORNERS[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};

float between(float first, float second, float share) {
    return first + (second - first) * share;
}

/* Where the rows of an image that is handed back to the caller lie, under the pixel-store
state. 01-12-2026 */
struct packed_rows_t {
    unsigned char *first;
    size_t stride;
    size_t row_bytes;
};

/* Answers where the rows of an image go: in the memory of the caller, or in the bound pack
buffer, of which `data` is then a place. It answers false for a layout the layer does not
know and for an image that does not fit in the buffer. 01-12-2026 */
bool packed_rows(GLenum format, GLenum type, int width, int height, void *data,
        packed_rows_t *rows) {
    const size_t pixel_bytes = gl_pixels_packed_bytes(format, type);
    if (pixel_bytes == 0 || width <= 0 || height <= 0)
        return false;
    const int row_length = (int)gl_get(GL_PACK_ROW_LENGTH);
    const size_t alignment = (size_t)std::max(1, (int)gl_get(GL_PACK_ALIGNMENT));
    rows->row_bytes = (size_t)width * pixel_bytes;
    const size_t full_row = (size_t)(row_length > 0 ? row_length : width) * pixel_bytes;
    rows->stride = (full_row + alignment - 1) / alignment * alignment;
    const size_t skip = (size_t)gl_get(GL_PACK_SKIP_ROWS) * rows->stride
            + (size_t)gl_get(GL_PACK_SKIP_PIXELS) * pixel_bytes;
    auto *base = static_cast<unsigned char *>(data);
    if (gl_buffer_t *buffer = gl_bound_buffer(GL_PIXEL_PACK_BUFFER)) {
        const size_t offset = reinterpret_cast<size_t>(data);
        const size_t end = offset + skip + rows->stride * (size_t)(height - 1) + rows->row_bytes;
        if (end > buffer->data.size())
            return false;
        base = buffer->data.data() + offset;
    }
    rows->first = base ? base + skip : nullptr;
    return base != nullptr;
}

/* Hands an image of zeros back to the caller, and counts it as pixels the layer could not
read back. 01-12-2026 */
void answer_zeros(GLenum format, GLenum type, int width, int height, void *data) {
    gl_record_drop(GL_FRAME_DROP_READ_BACK);
    packed_rows_t rows;
    if (!packed_rows(format, type, width, height, data, &rows))
        return;
    for (int row = 0; row < height; row++)
        memset(rows.first + rows.stride * (size_t)row, 0, rows.row_bytes);
}

/* The window and the framebuffer objects are drawn after the call returns, so there are no
pixels to read yet. 01-12-2026 */
void read_pixels(GLint, GLint, GLsizei width, GLsizei height, GLenum format, GLenum type,
        void *data) {
    answer_zeros(format, type, width, height, data);
}

/* Answers the pixels the layer keeps of the first level of a 2D texture, when it keeps them
as four bytes a pixel and the caller asks for them so; null otherwise, and for a texture
whose pixels have gone to the card. 01-12-2026 */
const gl_frame_pixels_t *kept_pixels(gl_texture_t *texture, const gl_image_t &image,
        GLenum target, GLint level, GLenum format, GLenum type) {
    const bool asked_as_kept = format == GL_RGBA && type == GL_UNSIGNED_BYTE;
    if (!gl_is_first_level_2d(target, level) || image.surface || !asked_as_kept
            || !gl_pixels_ensure(texture) || texture->pixels->format != GL_FRAME_RGBA8
            || texture->pixels->on_card)
        return nullptr;
    return texture->pixels.get();
}

void get_tex_image(GLenum target, GLint level, GLenum format, GLenum type, void *data) {
    gl_texture_t *texture = gl_bound_texture(target);
    if (!texture)
        return;
    const auto found = texture->images.find({target, level});
    if (found == texture->images.end())
        return;
    const gl_image_t &image = found->second;
    const gl_frame_pixels_t *pixels = kept_pixels(texture, image, target, level, format, type);
    packed_rows_t rows;
    if (!pixels || !packed_rows(format, type, pixels->width, pixels->height, data, &rows)) {
        answer_zeros(format, type, image.width, image.height, data);
        return;
    }
    for (int row = 0; row < pixels->height; row++) {
        memcpy(rows.first + rows.stride * (size_t)row,
                pixels->bytes.data() + rows.row_bytes * (size_t)row, rows.row_bytes);
    }
}

/* Records the copy of depth and stencil from the framebuffer read from to the one drawn to,
as an item of its own. Only a copy that neither stretches nor mirrors is served; the scissor
box limits it, and what lies outside either picture is left out of it. 01-12-2026 */
void record_depth_copy(const int from[4], const int to[4], GLbitfield mask) {
    gl_frame_item_t item;
    item.kind = GL_FRAME_COPY_DEPTH;
    gl_target_t target;
    const bool same_size = from[2] - from[0] == to[2] - to[0] && from[3] - from[1] == to[3] - to[1]
            && to[2] > to[0] && to[3] > to[1];
    if (!same_size || gl_target_of_read_depth(&item.copy_from) != GL_FRAME_DROP_COUNT
            || gl_target_of_draw(&target) != GL_FRAME_DROP_COUNT || !target.depth
            || target.depth == item.copy_from) {
        gl_record_drop(GL_FRAME_DROP_COPY);
        return;
    }
    item.depth = target.depth;
    int low[2] = {to[0], to[1]}, high[2] = {to[2], to[3]}, box[4] = {};
    gl_read(GL_SCISSOR_BOX, box, 4);
    const int limit[2] = {item.depth->width, item.depth->height};
    const int source[2] = {item.copy_from->width, item.copy_from->height};
    for (int axis = 0; axis < 2; axis++) {
        const int shift = from[axis] - to[axis];
        if (gl_enabled(GL_SCISSOR_TEST)) {
            low[axis] = std::max(low[axis], box[axis]);
            high[axis] = std::min(high[axis], box[axis] + box[axis + 2]);
        }
        low[axis] = std::max({low[axis], 0, -shift});
        high[axis] = std::min({high[axis], limit[axis], source[axis] - shift});
        item.scissor_box[axis] = low[axis];
        item.scissor_box[axis + 2] = high[axis] - low[axis];
        item.copy_at[axis] = low[axis] + shift;
    }
    if (item.scissor_box[2] <= 0 || item.scissor_box[3] <= 0)
        return;
    item.clear_parts = (uint8_t)((mask & GL_DEPTH_BUFFER_BIT && target.has_depth
            ? GL_FRAME_CLEAR_DEPTH : 0) | (mask & GL_STENCIL_BUFFER_BIT && target.has_stencil
            ? GL_FRAME_CLEAR_STENCIL : 0));
    if (item.clear_parts != 0)
        gl_frame_recording().items.push_back(std::move(item));
}

/* Copies a rectangle of the framebuffer read from over a rectangle of the one drawn to: its
colour as the drawing of a textured rectangle, and its depth and stencil as an item of their
own. 01-12-2026 */
void blit_framebuffer(GLint from_x0, GLint from_y0, GLint from_x1, GLint from_y1, GLint to_x0,
        GLint to_y0, GLint to_x1, GLint to_y1, GLbitfield mask, GLenum filter) {
    if (mask & (GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT)) {
        const int from[4] = {from_x0, from_y0, from_x1, from_y1};
        const int to[4] = {to_x0, to_y0, to_x1, to_y1};
        record_depth_copy(from, to, mask);
    }
    if (!(mask & GL_COLOR_BUFFER_BIT))
        return;
    gl_copy_t copy = {nullptr, nullptr, {(float)from_x0, (float)from_y0, (float)from_x1,
            (float)from_y1}, nullptr, {(float)to_x0, (float)to_y0, (float)to_x1, (float)to_y1},
            filter == GL_LINEAR, true};
    gl_target_t target;
    if (gl_target_of_read(&copy.surface) != GL_FRAME_DROP_COUNT
            || gl_target_of_draw(&target) != GL_FRAME_DROP_COUNT || target.level != 0
            || !target.colour) {
        gl_record_drop(GL_FRAME_DROP_COPY);
        return;
    }
    copy.into = target.colour;
    if (target.writes_colour)
        gl_record_copy(copy);
}

} // namespace

gl_frame_item_t gl_record_rectangle(const gl_frame_surface_p &into, const float to[4],
        const float from[4], const float colour[4], const gl_frame_texture_t *texture) {
    gl_frame_item_t item;
    item.colour = into;
    item.viewport[2] = into->width;
    item.viewport[3] = into->height;
    /* A position is given in clip space, in which the picture reaches from -1 to 1, and the
    program hands it on as it is. 01-12-2026 */
    gl_fixed_key_t key;
    key.transform = 0;
    key.texture = texture ? GL_FIXED_MODULATE : GL_FIXED_UNTEXTURED;
    const gl_program_t *program = gl_fixed_program(key);
    if (!program)
        return item;
    std::vector<gl_frame_vertex_t> corners;
    for (const float *corner : CORNERS) {
        const float x = between(to[0], to[2], corner[0]);
        const float y = between(to[1], to[3], corner[1]);
        corners.push_back({{2 * x / (float)into->width - 1, 2 * y / (float)into->height - 1, 0,
                1}, {colour[0], colour[1], colour[2], colour[3]},
                {between(from[0], from[2], corner[0]), between(from[1], from[3], corner[1])},
                {}});
    }
    auto draw = std::make_shared<gl_frame_program_draw_t>();
    draw->program = program->translation;
    draw->fixed = true;
    gl_program_feed_vertices(*program->translation, corners, draw.get());
    if (texture)
        gl_fixed_feed_texture(*program, *texture, draw.get());
    item.program = std::move(draw);
    return item;
}

void gl_record_copy(const gl_copy_t &copy) {
    if (copy.surface == copy.into) {
        gl_record_drop(GL_FRAME_DROP_COPY);
        return;
    }
    const float width = (float)(copy.pixels ? copy.pixels->width : copy.surface->width);
    const float height = (float)(copy.pixels ? copy.pixels->height : copy.surface->height);
    const float from[4] = {copy.from[0] / width, copy.from[1] / height, copy.from[2] / width,
            copy.from[3] / height};
    const float white[4] = {1, 1, 1, 1};
    gl_frame_texture_t source;
    source.pixels = copy.pixels;
    source.surface = copy.surface;
    source.sampling = {copy.linear, copy.linear, GL_FRAME_CLAMP_TO_EDGE, GL_FRAME_CLAMP_TO_EDGE};
    gl_frame_item_t item = gl_record_rectangle(copy.into, copy.to, from, white, &source);
    item.scissor = copy.scissored && gl_enabled(GL_SCISSOR_TEST);
    gl_read(GL_SCISSOR_BOX, item.scissor_box, 4);
    gl_frame_recording().items.push_back(std::move(item));
}

void gl_record_upload(std::shared_ptr<const gl_frame_pixels_t> pixels,
        gl_frame_surface_p into, int x, int y) {
    const float width = (float)pixels->width, height = (float)pixels->height;
    gl_record_copy({std::move(pixels), nullptr, {0, 0, width, height}, std::move(into),
            {(float)x, (float)y, (float)x + width, (float)y + height}, false, false});
}

void gl_record_copy_to_texture(gl_texture_t *texture, int x, int y, int width, int height,
        int x_offset, int y_offset) {
    gl_copy_t copy = {nullptr, nullptr, {(float)x, (float)y, (float)(x + width),
            (float)(y + height)}, gl_texture_surface(texture), {(float)x_offset,
            (float)y_offset, (float)(x_offset + width), (float)(y_offset + height)}, false,
            false};
    if (!copy.into || copy.into->depth_stencil
            || gl_target_of_read(&copy.surface) != GL_FRAME_DROP_COUNT) {
        gl_record_drop(GL_FRAME_DROP_COPY);
        return;
    }
    gl_record_copy(copy);
}

void gl_install_copies() {
    GL_ANSWER(BlitFramebuffer, blit_framebuffer);
    GL_ANSWER(ReadPixels, read_pixels);
    GL_ANSWER(GetTexImage, get_tex_image);
}
