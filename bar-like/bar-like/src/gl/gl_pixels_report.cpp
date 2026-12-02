/**
 * @file gl_pixels_report.cpp
 * This file measures what the pixels of the textures cost and which layouts of images the
 * caller of OpenGL handed over, for the report of the counts: the memory the layer held at
 * most for pixels, by the size of the textures, and every layout with whether the layer
 * could read it. A layout that cannot be read is logged the first time it comes.
 * 01-12-2026
 */

#include <algorithm>
#include <cstdio>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_pixels.h"

namespace {

/* How many times an image of each layout was given: the internal format, the format and the
type of the pixels, with whether the layer could read it. 01-12-2026 */
struct seen_t {
    uint64_t count = 0;
    bool readable = false;
};
std::map<std::tuple<GLenum, GLenum, GLenum>, seen_t> seen;

/* The most memory the pixels took that the layer held at the end of a frame, how many
textures had some then, and how many bytes the textures of each size held, by width and
height. 01-12-2026 */
size_t most_textures = 0;
size_t most_bytes = 0;
std::map<std::pair<int, int>, size_t> most_sizes;

/* How many sizes of textures the report lists, largest first. 01-12-2026 */
const size_t LISTED_SIZES = 12;

/* Writes the sizes of the textures that held the most memory together, largest first.
01-12-2026 */
void write_sizes(FILE *file) {
    std::vector<std::pair<size_t, std::pair<int, int>>> order;
    for (const auto &[size, bytes] : most_sizes)
        order.push_back({bytes, size});
    std::sort(order.rbegin(), order.rend());
    for (size_t i = 0; i < order.size() && i < LISTED_SIZES; i++) {
        const std::pair<int, int> size = order[i].second;
        fprintf(file, "%12zu  bytes in textures of %dx%d\n", order[i].first, size.first,
                size.second);
    }
}

} // namespace

void gl_pixels_note_layout(GLenum internal, GLenum format, GLenum type, bool readable) {
    seen_t &entry = seen[{internal, format, type}];
    /* An image that was made without pixels has neither format nor type. Such an image of
    depth is what a framebuffer object draws into, and it is sampled as the picture that
    drawing fills; only pixels given to it by the caller would be lost. 02-12-2026 */
    if (entry.count++ == 0 && !readable && format == 0 && type == 0) {
        fprintf(stderr, "[bar-like gl] a texture image of the internal format 0x%04X was made "
                "without pixels; the layer keeps no pixels of this format, so it shows only "
                "what is drawn into it\n", internal);
    } else if (entry.count == 1 && !readable) {
        fprintf(stderr, "[bar-like gl] a texture image of the internal format 0x%04X, given as "
                "format 0x%04X and type 0x%04X, cannot be read; it is drawn as no texture\n",
                internal, format, type);
    }
    entry.readable = readable;
}

void gl_pixels_frame_end() {
    size_t textures = 0, bytes = 0;
    std::map<std::pair<int, int>, size_t> sizes;
    for (const auto &[name, texture] : gl_model.textures.objects) {
        if (!texture.pixels || texture.pixels->bytes.empty())
            continue;
        textures++;
        bytes += texture.pixels->bytes.size();
        sizes[{texture.pixels->width, texture.pixels->height}] += texture.pixels->bytes.size();
    }
    if (bytes > most_bytes) {
        most_textures = textures;
        most_bytes = bytes;
        most_sizes = std::move(sizes);
    }
}

void gl_pixels_write_report(FILE *file) {
    fprintf(file, "\nThe most memory the layer held at the end of a frame for the pixels of "
            "textures,\nwhich go to the card when they are first drawn with: %zu bytes, of %zu "
            "textures\n", most_bytes, most_textures);
    write_sizes(file);
    fprintf(file, "\nImages given to the first level of 2D textures, by layout: %zu\n",
            seen.size());
    fprintf(file, "A format and a type of 0 stand for an image given without pixels, or in a\n");
    fprintf(file, "compressed format.\n");
    for (const auto &[layout, entry] : seen) {
        fprintf(file, "%12llu  internal 0x%04X  format 0x%04X  type 0x%04X  %s\n",
                (unsigned long long)entry.count, std::get<0>(layout), std::get<1>(layout),
                std::get<2>(layout), entry.readable ? "read" : "not read");
    }
}

