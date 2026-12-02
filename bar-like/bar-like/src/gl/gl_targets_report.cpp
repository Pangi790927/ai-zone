/**
 * @file gl_targets_report.cpp
 * This file tells what the layer knows of the pictures on the card, for the log and for the
 * report of the counts: it logs a framebuffer object that something was aimed at and that is
 * not served, with the shape of its attachments, and it measures how many pictures OpenGL
 * names and how many pixels they hold. 01-12-2026
 */

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <tuple>

#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_pixels.h"

namespace {

/* Answers the image behind an attachment, whatever its kind, or nullptr. 01-12-2026 */
const gl_image_t *any_image_at(const gl_attachment_t &attachment) {
    if (attachment.kind == GL_RENDERBUFFER)
        return gl_model.renderbuffers.find(attachment.name);
    const gl_texture_t *texture = gl_model.textures.find(attachment.name);
    if (!texture)
        return nullptr;
    for (const auto &[place, image] : texture->images) {
        if (place.second == attachment.level)
            return &image;
    }
    return nullptr;
}

/* Answers the words that describe the attachments of a framebuffer object: of each one the
point, the kind, the format and the samples, and for a texture the target it was bound to
first, the level, the face and the layer that are attached. 01-12-2026 */
std::string shape_of(const gl_framebuffer_t &framebuffer) {
    std::string shape;
    for (const auto &[point, attachment] : framebuffer.attachments) {
        const gl_image_t *image = any_image_at(attachment);
        const gl_texture_t *texture = attachment.kind == GL_TEXTURE
                ? gl_model.textures.find(attachment.name) : nullptr;
        char words[160];
        snprintf(words, sizeof(words), " [point 0x%04X %s format 0x%04X samples %d target "
                "0x%04X level %d face 0x%04X layer %d]", point,
                attachment.kind == GL_RENDERBUFFER ? "renderbuffer" : "texture",
                image ? image->internal_format : 0, image ? image->samples : 0,
                texture ? texture->target : 0, attachment.level, attachment.face,
                attachment.layer);
        shape += words;
    }
    return shape;
}

} // namespace

void gl_target_note_unserved(const gl_framebuffer_t &framebuffer, gl_frame_drop_t fault) {
    static std::set<std::tuple<int, size_t, GLenum, GLenum>> noted;
    GLenum point = 0, format = 0;
    if (!framebuffer.attachments.empty()) {
        const gl_image_t *image = any_image_at(framebuffer.attachments.begin()->second);
        point = framebuffer.attachments.begin()->first;
        format = image ? image->internal_format : 0;
    }
    if (!noted.insert({fault, framebuffer.attachments.size(), point, format}).second)
        return;
    fprintf(stderr, "[bar-like gl] left out, as %s: a framebuffer object that draws into %zu "
            "buffers and has%s\n", gl_frame_drop_name(fault), framebuffer.draw_buffers.size(),
            shape_of(framebuffer).c_str());
}

namespace {

/* What the report says of the pictures: how many of colour and of depth there are, how many
pixels they hold, and how many textures keep pixels in memory beside their picture.
01-12-2026 */
struct tally_t {
    size_t colour = 0;
    size_t depth = 0;
    size_t pixels = 0;
    size_t kept_too = 0;
};

/* The tally of the frame, among those that ended, in which the pictures held the most
pixels. 01-12-2026 */
tally_t most;

void add_to_tally(const gl_frame_surface_p &surface, tally_t *tally) {
    if (!surface)
        return;
    (surface->depth_stencil ? tally->depth : tally->colour)++;
    tally->pixels += (size_t)surface->width * (size_t)surface->height;
}

} // namespace

void gl_targets_frame_end() {
    tally_t tally;
    for (const auto &[name, texture] : gl_model.textures.objects) {
        const gl_image_t *first = gl_texture_first(texture);
        if (!first || !first->surface)
            continue;
        add_to_tally(first->surface, &tally);
        tally.kept_too += texture.pixels != nullptr;
    }
    for (const auto &[name, renderbuffer] : gl_model.renderbuffers.objects)
        add_to_tally(renderbuffer.surface, &tally);
    add_to_tally(gl_window_surface(), &tally);
    add_to_tally(gl_window_depth_surface(), &tally);
    most.kept_too = std::max(most.kept_too, tally.kept_too);
    if (tally.pixels > most.pixels)
        most = {tally.colour, tally.depth, tally.pixels, most.kept_too};
}

void gl_targets_write_report(FILE *file) {
    fprintf(file, "\nThe most pixels the pictures on the card held at the end of a frame: %zu, "
            "in %zu\npictures of colour and %zu of depth and stencil; %llu pictures were named "
            "over the run\n", most.pixels, most.colour, most.depth,
            (unsigned long long)gl_surfaces_named());
    fprintf(file, "%12zu  textures at most that kept pixels in memory beside their picture\n",
            most.kept_too);
}

