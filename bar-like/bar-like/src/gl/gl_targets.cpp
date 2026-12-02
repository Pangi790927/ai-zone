/**
 * @file gl_targets.cpp
 * This file tells where the drawing of OpenGL goes. A draw, a clearing or a copy is aimed at
 * the framebuffer that is bound for drawing: the window, or a framebuffer object. Either way
 * it lands in pictures on the card, which the renderer keeps from frame to frame: the window
 * has one of colour and one of depth and stencil, both of the size the program told the
 * layer, and a framebuffer object borrows the pictures of what is attached to it, a 2D
 * texture, a face of a cube, or a renderbuffer. A picture is named the first time something
 * is aimed at it. What is served is a framebuffer object whose first buffer of colour is a
 * level of a 2D texture or of a face of a cube, or a renderbuffer, whose further buffers of
 * colour are the first levels of 2D textures of the same size, and whose depth and stencil,
 * when it has them, are one texture or one renderbuffer; a framebuffer object with depth or
 * stencil and no colour is served too. For anything else the reason is answered, and the
 * caller counts what it leaves out. An image that OpenGL made with several
 * samples for a pixel is served with one, so its edges are not smoothed. 01-12-2026
 */

#include <algorithm>
#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <tuple>

#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_pixels.h"

namespace {

uint64_t surfaces_made = 0;

/* The two pictures of the window; null until something is aimed at the window, and made anew
when the window has another size. 01-12-2026 */
gl_frame_surface_p window_colour;
gl_frame_surface_p window_depth;

gl_frame_surface_p make_surface(int width, int height, bool depth_stencil, bool has_alpha,
        bool window, uint8_t colour_channels = 7, bool sampled_depth = false,
        uint8_t shape = GL_FRAME_SHAPE_2D, uint8_t format = GL_FRAME_RGBA8) {
    auto surface = std::make_shared<gl_frame_surface_t>();
    surface->serial = ++surfaces_made;
    surface->width = width;
    surface->height = height;
    surface->depth_stencil = depth_stencil;
    surface->has_alpha = has_alpha;
    surface->window = window;
    surface->colour_channels = colour_channels;
    surface->sampled_depth = sampled_depth;
    surface->shape = shape;
    surface->format = format;
    return surface;
}

/* Answers whether an internal format holds depth, and whether it holds stencil. 01-12-2026 */
void depth_format(GLenum internal, bool *has_depth, bool *has_stencil) {
    switch (internal) {
        case GL_DEPTH_COMPONENT: case GL_DEPTH_COMPONENT16: case GL_DEPTH_COMPONENT24:
        case GL_DEPTH_COMPONENT32: case GL_DEPTH_COMPONENT32F:
            *has_depth = true; *has_stencil = false; return;
        case GL_DEPTH_STENCIL: case GL_DEPTH24_STENCIL8: case GL_DEPTH32F_STENCIL8:
            *has_depth = true; *has_stencil = true; return;
        case GL_STENCIL_INDEX: case GL_STENCIL_INDEX1: case GL_STENCIL_INDEX4:
        case GL_STENCIL_INDEX8: case GL_STENCIL_INDEX16:
            *has_depth = false; *has_stencil = true; return;
    }
    *has_depth = false;
    *has_stencil = false;
}

/* Gives an image its picture on the card when it has none and its format is served: one of
colour for a format with red, with or without green, blue and alpha, and one of depth and
stencil for a format with either. The depth of the image of a texture may be sampled.
01-12-2026 */
gl_frame_surface_p surface_of_image(gl_image_t *image, bool of_texture,
        uint8_t shape = GL_FRAME_SHAPE_2D) {
    if (image->surface || image->width <= 0 || image->height <= 0)
        return image->surface;
    bool has_alpha = false, has_depth = false, has_stencil = false;
    depth_format(image->internal_format, &has_depth, &has_stencil);
    const uint8_t channels = gl_pixels_colour_channels(image->internal_format, &has_alpha);
    if (channels != 0)
        image->surface = make_surface(image->width, image->height, false, has_alpha, false,
                channels, false, shape, gl_pixels_surface_format(image->internal_format));
    else if (has_depth || has_stencil)
        image->surface = make_surface(image->width, image->height, true, false, false, 7,
                of_texture && has_depth);
    return image->surface;
}

/* Answers the texture that stands at an attachment: a 2D texture, or a cube of which the
attachment names one face, whose number is written; or the reason the attachment is not
served. 01-12-2026 */
gl_frame_drop_t texture_at(const gl_attachment_t &attachment, gl_texture_t **texture,
        uint8_t *face) {
    *texture = gl_model.textures.find(attachment.name);
    if (!*texture)
        return GL_FRAME_DROP_TARGET_INCOMPLETE;
    const bool plain = (*texture)->target == GL_TEXTURE_2D
            && (attachment.face == 0 || attachment.face == GL_TEXTURE_2D);
    const bool of_cube = (*texture)->target == GL_TEXTURE_CUBE_MAP
            && attachment.face >= GL_TEXTURE_CUBE_MAP_POSITIVE_X
            && attachment.face <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z;
    if (attachment.layer != 0 || (!plain && !of_cube))
        return GL_FRAME_DROP_TARGET_KIND;
    *face = of_cube ? (uint8_t)(attachment.face - GL_TEXTURE_CUBE_MAP_POSITIVE_X) : 0;
    const gl_image_t *image = gl_texture_first(**texture);
    if (!image || image->width <= 0 || image->height <= 0)
        return GL_FRAME_DROP_TARGET_INCOMPLETE;
    return GL_FRAME_DROP_COUNT;
}

/* Answers the picture of colour behind an attachment, a renderbuffer or a level of a
texture, with the face and the level of it that are drawn into, or the reason it is not
served. A texture that is drawn into at a smaller level is remembered to have its smaller
levels drawn. 01-12-2026 */
gl_frame_drop_t colour_at(const gl_attachment_t &attachment, gl_frame_surface_p *colour,
        uint8_t *face, uint8_t *level) {
    *face = 0;
    *level = 0;
    if (attachment.kind == GL_RENDERBUFFER) {
        gl_image_t *image = gl_model.renderbuffers.find(attachment.name);
        *colour = image ? surface_of_image(image, false) : nullptr;
    } else {
        gl_texture_t *texture = nullptr;
        const gl_frame_drop_t fault = texture_at(attachment, &texture, face);
        if (fault != GL_FRAME_DROP_COUNT)
            return fault;
        const GLenum part = attachment.face ? attachment.face : (GLenum)GL_TEXTURE_2D;
        if (attachment.level < 0 || !texture->images.count({part, attachment.level}))
            return GL_FRAME_DROP_TARGET_INCOMPLETE;
        *colour = gl_texture_surface(texture);
        *level = (uint8_t)attachment.level;
        if (*level > 0)
            texture->levels_drawn = true;
    }
    return *colour && !(*colour)->depth_stencil ? GL_FRAME_DROP_COUNT
            : GL_FRAME_DROP_TARGET_FORMAT;
}

/* Answers the image behind an attachment of depth or stencil, a renderbuffer or the first
level of a 2D texture, or the reason it is not served. 01-12-2026 */
gl_frame_drop_t depth_image_at(const gl_attachment_t &attachment, gl_image_t **image) {
    if (attachment.kind == GL_RENDERBUFFER) {
        *image = gl_model.renderbuffers.find(attachment.name);
        const bool sized = *image && (*image)->width > 0 && (*image)->height > 0;
        return sized ? GL_FRAME_DROP_COUNT : GL_FRAME_DROP_TARGET_INCOMPLETE;
    }
    gl_texture_t *texture = nullptr;
    uint8_t face = 0;
    const gl_frame_drop_t fault = texture_at(attachment, &texture, &face);
    if (fault != GL_FRAME_DROP_COUNT)
        return fault;
    if (texture->target != GL_TEXTURE_2D || attachment.level != 0)
        return GL_FRAME_DROP_TARGET_KIND;
    *image = &texture->images.find({GL_TEXTURE_2D, 0})->second;
    return GL_FRAME_DROP_COUNT;
}

const gl_attachment_t *attachment_at(const gl_framebuffer_t &framebuffer, GLenum point) {
    const auto found = framebuffer.attachments.find(point);
    return found == framebuffer.attachments.end() ? nullptr : &found->second;
}

/* Writes the depth and the stencil of a framebuffer object into a target. One image must
stand behind both, of the size of the level of colour that is drawn into; a framebuffer with
neither is served without a picture of depth. 01-12-2026 */
gl_frame_drop_t read_depth_part(const gl_framebuffer_t &framebuffer, gl_target_t *target) {
    const gl_attachment_t *both = attachment_at(framebuffer, GL_DEPTH_STENCIL_ATTACHMENT);
    const gl_attachment_t *depth = attachment_at(framebuffer, GL_DEPTH_ATTACHMENT);
    const gl_attachment_t *stencil = attachment_at(framebuffer, GL_STENCIL_ATTACHMENT);
    depth = depth ? depth : both;
    stencil = stencil ? stencil : both;
    const gl_attachment_t *either = depth ? depth : stencil;
    if (!either)
        return GL_FRAME_DROP_COUNT;
    if (depth && stencil && (depth->kind != stencil->kind || depth->name != stencil->name))
        return GL_FRAME_DROP_TARGET_ATTACHMENTS;
    gl_image_t *image = nullptr;
    const gl_frame_drop_t fault = depth_image_at(*either, &image);
    if (fault != GL_FRAME_DROP_COUNT)
        return fault;
    const gl_frame_surface_t *colour = target->colour.get();
    if (colour && (image->width != std::max(1, colour->width >> target->level)
            || image->height != std::max(1, colour->height >> target->level)))
        return GL_FRAME_DROP_TARGET_INCOMPLETE;
    bool has_depth = false, has_stencil = false;
    depth_format(image->internal_format, &has_depth, &has_stencil);
    if (!has_depth && !has_stencil)
        return GL_FRAME_DROP_TARGET_FORMAT;
    target->depth = surface_of_image(image, either->kind == GL_TEXTURE);
    target->has_depth = depth && has_depth;
    target->has_stencil = stencil && has_stencil;
    return GL_FRAME_DROP_COUNT;
}

/* The most pictures of colour a target has, which is what the renderer draws into at once.
01-12-2026 */
const size_t MAX_COLOURS = 8;

/* Writes into a target the further pictures of colour of a framebuffer object: the ones
behind the buffers it draws into after the first. Each must be a 2D picture of the size of
the first, drawn into at its first level as the first is. 01-12-2026 */
gl_frame_drop_t read_more_colours(const gl_framebuffer_t &framebuffer, gl_target_t *target) {
    for (size_t i = 1; i < framebuffer.draw_buffers.size(); i++) {
        const gl_attachment_t *attachment = attachment_at(framebuffer,
                framebuffer.draw_buffers[i]);
        if (!attachment)
            continue;
        gl_frame_surface_p colour;
        uint8_t face = 0, level = 0;
        const gl_frame_drop_t fault = colour_at(*attachment, &colour, &face, &level);
        if (fault != GL_FRAME_DROP_COUNT)
            return fault;
        if (level != 0 || target->level != 0 || colour->shape != GL_FRAME_SHAPE_2D
                || target->colour->shape != GL_FRAME_SHAPE_2D
                || colour->width != target->colour->width
                || colour->height != target->colour->height
                || target->more_colours.size() + 2 > MAX_COLOURS)
            return GL_FRAME_DROP_TARGET_ATTACHMENTS;
        target->more_colours.push_back(std::move(colour));
    }
    return GL_FRAME_DROP_COUNT;
}

/* Answers where a framebuffer object draws. One without a first attachment of colour is
served when it has depth or stencil: it then draws into that picture alone. 01-12-2026 */
gl_frame_drop_t object_target(const gl_framebuffer_t &framebuffer, GLenum buffer,
        gl_target_t *target) {
    const gl_attachment_t *first = attachment_at(framebuffer, GL_COLOR_ATTACHMENT0);
    if (first && buffer != GL_NONE && buffer != GL_COLOR_ATTACHMENT0)
        return GL_FRAME_DROP_TARGET_ATTACHMENTS;
    gl_frame_drop_t fault = GL_FRAME_DROP_COUNT;
    if (first)
        fault = colour_at(*first, &target->colour, &target->face, &target->level);
    else
        target->writes_colour = false;
    if (fault == GL_FRAME_DROP_COUNT && first)
        fault = read_more_colours(framebuffer, target);
    if (fault == GL_FRAME_DROP_COUNT)
        fault = read_depth_part(framebuffer, target);
    const bool nothing = fault == GL_FRAME_DROP_COUNT && !target->colour && !target->depth;
    return nothing ? GL_FRAME_DROP_TARGET_ATTACHMENTS : fault;
}

/* Makes the pictures of the window when there are none of the size the window has now.
01-12-2026 */
void ensure_window() {
    int width = 0, height = 0;
    gl_window_size(&width, &height);
    if (window_colour && window_colour->width == width && window_colour->height == height)
        return;
    window_colour = make_surface(width, height, false, true, true);
    window_depth = make_surface(width, height, true, false, false);
}

} // namespace

gl_frame_surface_p gl_window_surface() {
    return window_colour;
}

gl_frame_surface_p gl_window_depth_surface() {
    return window_depth;
}

uint64_t gl_surfaces_named() {
    return surfaces_made;
}

gl_frame_surface_p gl_texture_surface(gl_texture_t *texture) {
    const GLenum first = texture->target == GL_TEXTURE_CUBE_MAP
            ? (GLenum)GL_TEXTURE_CUBE_MAP_POSITIVE_X : (GLenum)GL_TEXTURE_2D;
    const auto found = texture->images.find({first, 0});
    if (found == texture->images.end() || texture->target != (first == GL_TEXTURE_2D
            ? first : (GLenum)GL_TEXTURE_CUBE_MAP))
        return nullptr;
    gl_image_t *image = &found->second;
    const bool cube = first != GL_TEXTURE_2D;
    if (image->surface || !surface_of_image(image, true, cube ? GL_FRAME_SHAPE_CUBE
            : GL_FRAME_SHAPE_2D) || image->surface->depth_stencil)
        return image->surface;
    /* The pixels a 2D texture was given are drawn into its new picture, which holds them
    from here on. 01-12-2026 */
    if (!cube && texture->pixels)
        gl_record_upload(texture->pixels, image->surface, 0, 0);
    texture->pixels = nullptr;
    return image->surface;
}

void gl_target_note_drawing(bool left_out) {
    gl_framebuffer_t *framebuffer = gl_bound_framebuffer(GL_DRAW_FRAMEBUFFER);
    if (!framebuffer || (GLuint)gl_get(GL_DRAW_FRAMEBUFFER_BINDING) == 0)
        return;
    for (const auto &[point, attachment] : framebuffer->attachments) {
        gl_texture_t *texture = attachment.kind == GL_TEXTURE
                ? gl_model.textures.find(attachment.name) : nullptr;
        const bool colour = point >= GL_COLOR_ATTACHMENT0 && point <= GL_COLOR_ATTACHMENT15;
        if (!texture || !colour)
            continue;
        const GLenum face = attachment.face ? attachment.face : texture->target;
        const auto image = texture->images.find({face, attachment.level});
        if (image != texture->images.end())
            image->second.misses_drawing = left_out;
    }
}

gl_frame_drop_t gl_target_of_draw(gl_target_t *target) {
    const gl_framebuffer_t *framebuffer = gl_bound_framebuffer(GL_DRAW_FRAMEBUFFER);
    if (!framebuffer)
        return GL_FRAME_DROP_TARGET_INCOMPLETE;
    const GLenum buffer = framebuffer->draw_buffers.empty() ? (GLenum)GL_NONE
            : framebuffer->draw_buffers[0];
    target->writes_colour = buffer != GL_NONE;
    if ((GLuint)gl_get(GL_DRAW_FRAMEBUFFER_BINDING) != 0) {
        const gl_frame_drop_t fault = object_target(*framebuffer, buffer, target);
        if (fault != GL_FRAME_DROP_COUNT)
            gl_target_note_unserved(*framebuffer, fault);
        return fault;
    }
    ensure_window();
    target->colour = window_colour;
    target->depth = window_depth;
    target->has_depth = true;
    target->has_stencil = true;
    return GL_FRAME_DROP_COUNT;
}

gl_frame_drop_t gl_target_of_read(gl_frame_surface_p *colour) {
    const gl_framebuffer_t *framebuffer = gl_bound_framebuffer(GL_READ_FRAMEBUFFER);
    if (!framebuffer || framebuffer->read_buffer == GL_NONE)
        return GL_FRAME_DROP_TARGET_INCOMPLETE;
    if ((GLuint)gl_get(GL_READ_FRAMEBUFFER_BINDING) == 0) {
        ensure_window();
        *colour = window_colour;
        return GL_FRAME_DROP_COUNT;
    }
    const gl_attachment_t *first = attachment_at(*framebuffer, GL_COLOR_ATTACHMENT0);
    if (!first || framebuffer->read_buffer != GL_COLOR_ATTACHMENT0)
        return GL_FRAME_DROP_TARGET_ATTACHMENTS;
    uint8_t face = 0, level = 0;
    const gl_frame_drop_t fault = colour_at(*first, colour, &face, &level);
    /* A copy reads the first level of a 2D picture. 01-12-2026 */
    if (fault == GL_FRAME_DROP_COUNT && ((*colour)->shape != GL_FRAME_SHAPE_2D || level != 0))
        return GL_FRAME_DROP_TARGET_KIND;
    return fault;
}

gl_frame_drop_t gl_target_of_read_depth(gl_frame_surface_p *depth) {
    const gl_framebuffer_t *framebuffer = gl_bound_framebuffer(GL_READ_FRAMEBUFFER);
    if (!framebuffer)
        return GL_FRAME_DROP_TARGET_INCOMPLETE;
    gl_target_t target;
    if ((GLuint)gl_get(GL_READ_FRAMEBUFFER_BINDING) == 0) {
        ensure_window();
        target.depth = window_depth;
    } else {
        const gl_frame_drop_t fault = object_target(*framebuffer, GL_COLOR_ATTACHMENT0, &target);
        if (fault != GL_FRAME_DROP_COUNT)
            return fault;
    }
    *depth = target.depth;
    return *depth ? GL_FRAME_DROP_COUNT : GL_FRAME_DROP_TARGET_ATTACHMENTS;
}
