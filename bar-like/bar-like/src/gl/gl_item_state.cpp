/**
 * @file gl_item_state.cpp
 * This file reads, from the model of the OpenGL state, what one recorded draw depends on, and
 * writes it into the item of the draw in the words of the renderer: blending, the depth and
 * the stencil test, culling, the rectangles, the alpha test and the way a texture is sampled.
 * 01-12-2026
 */

#include <algorithm>

#include "gl_layer/gl_fixed.h"

namespace {

/* OpenGL numbers its comparisons from GL_NEVER in the order of gl_frame_compare_t.
01-12-2026 */
uint8_t compare_of(GLenum func) {
    return func >= GL_NEVER && func <= GL_ALWAYS ? (uint8_t)(func - GL_NEVER)
            : (uint8_t)GL_FRAME_ALWAYS;
}

uint8_t factor_of(GLenum factor) {
    switch (factor) {
        case GL_ZERO: return GL_FRAME_ZERO;
        case GL_ONE: return GL_FRAME_ONE;
        case GL_SRC_COLOR: return GL_FRAME_SRC_COLOR;
        case GL_ONE_MINUS_SRC_COLOR: return GL_FRAME_ONE_MINUS_SRC_COLOR;
        case GL_DST_COLOR: return GL_FRAME_DST_COLOR;
        case GL_ONE_MINUS_DST_COLOR: return GL_FRAME_ONE_MINUS_DST_COLOR;
        case GL_SRC_ALPHA: return GL_FRAME_SRC_ALPHA;
        case GL_ONE_MINUS_SRC_ALPHA: return GL_FRAME_ONE_MINUS_SRC_ALPHA;
        case GL_DST_ALPHA: return GL_FRAME_DST_ALPHA;
        case GL_ONE_MINUS_DST_ALPHA: return GL_FRAME_ONE_MINUS_DST_ALPHA;
        case GL_CONSTANT_COLOR: return GL_FRAME_CONSTANT_COLOR;
        case GL_ONE_MINUS_CONSTANT_COLOR: return GL_FRAME_ONE_MINUS_CONSTANT_COLOR;
        case GL_CONSTANT_ALPHA: return GL_FRAME_CONSTANT_ALPHA;
        case GL_ONE_MINUS_CONSTANT_ALPHA: return GL_FRAME_ONE_MINUS_CONSTANT_ALPHA;
        case GL_SRC_ALPHA_SATURATE: return GL_FRAME_SRC_ALPHA_SATURATE;
    }
    return GL_FRAME_ONE;
}

uint8_t equation_of(GLenum equation) {
    switch (equation) {
        case GL_FUNC_SUBTRACT: return GL_FRAME_SUBTRACT;
        case GL_FUNC_REVERSE_SUBTRACT: return GL_FRAME_REVERSE_SUBTRACT;
        case GL_MIN: return GL_FRAME_MIN;
        case GL_MAX: return GL_FRAME_MAX;
    }
    return GL_FRAME_ADD;
}

/* The old GL_CLAMP is taken as a clamp to the edge, which is how drivers draw it.
01-12-2026 */
uint8_t wrap_of(GLenum wrap) {
    switch (wrap) {
        case GL_MIRRORED_REPEAT: return GL_FRAME_MIRRORED_REPEAT;
        case GL_CLAMP:
        case GL_CLAMP_TO_EDGE: return GL_FRAME_CLAMP_TO_EDGE;
        case GL_CLAMP_TO_BORDER: return GL_FRAME_CLAMP_TO_BORDER;
    }
    return GL_FRAME_REPEAT;
}

void read_blending(gl_frame_item_t *item) {
    gl_frame_raster_t &raster = item->raster;
    raster.blend = gl_enabled(GL_BLEND);
    if (!raster.blend)
        return;
    raster.src_rgb = factor_of((GLenum)gl_get(GL_BLEND_SRC_RGB));
    raster.dst_rgb = factor_of((GLenum)gl_get(GL_BLEND_DST_RGB));
    raster.src_alpha = factor_of((GLenum)gl_get(GL_BLEND_SRC_ALPHA));
    raster.dst_alpha = factor_of((GLenum)gl_get(GL_BLEND_DST_ALPHA));
    raster.equation_rgb = equation_of((GLenum)gl_get(GL_BLEND_EQUATION_RGB));
    raster.equation_alpha = equation_of((GLenum)gl_get(GL_BLEND_EQUATION_ALPHA));
    gl_read(GL_BLEND_COLOR, item->blend_color, 4);
}

uint8_t stencil_op_of(GLenum op) {
    switch (op) {
        case GL_ZERO: return GL_FRAME_SET_ZERO;
        case GL_REPLACE: return GL_FRAME_REPLACE_REF;
        case GL_INCR: return GL_FRAME_INCR;
        case GL_INCR_WRAP: return GL_FRAME_INCR_WRAP;
        case GL_DECR: return GL_FRAME_DECR;
        case GL_DECR_WRAP: return GL_FRAME_DECR_WRAP;
        case GL_INVERT: return GL_FRAME_INVERT;
    }
    return GL_FRAME_KEEP;
}

/* The constants under which the model keeps the stencil state of one side. 01-12-2026 */
struct stencil_names_t {
    GLenum func, ref, value_mask, fail, depth_fail, pass, write_mask;
};

const stencil_names_t STENCIL_NAMES[2] = {
    {GL_STENCIL_FUNC, GL_STENCIL_REF, GL_STENCIL_VALUE_MASK, GL_STENCIL_FAIL,
            GL_STENCIL_PASS_DEPTH_FAIL, GL_STENCIL_PASS_DEPTH_PASS, GL_STENCIL_WRITEMASK},
    {GL_STENCIL_BACK_FUNC, GL_STENCIL_BACK_REF, GL_STENCIL_BACK_VALUE_MASK,
            GL_STENCIL_BACK_FAIL, GL_STENCIL_BACK_PASS_DEPTH_FAIL,
            GL_STENCIL_BACK_PASS_DEPTH_PASS, GL_STENCIL_BACK_WRITEMASK},
};

/* Reads the stencil test of both sides. The stencil has 8 bits, so the reference is kept
between 0 and 255 and the masks lose their higher bits. 01-12-2026 */
void read_stencil(gl_frame_item_t *item) {
    gl_frame_stencil_face_t *faces[2] = {&item->raster.stencil_front,
            &item->raster.stencil_back};
    for (int side = 0; side < 2; side++) {
        const stencil_names_t &names = STENCIL_NAMES[side];
        faces[side]->func = compare_of((GLenum)gl_get(names.func));
        faces[side]->fail = stencil_op_of((GLenum)gl_get(names.fail));
        faces[side]->depth_fail = stencil_op_of((GLenum)gl_get(names.depth_fail));
        faces[side]->pass = stencil_op_of((GLenum)gl_get(names.pass));
        item->stencil_ref[side] = (uint8_t)std::clamp(gl_get(names.ref), 0.0, 255.0);
        item->stencil_compare_mask[side] = (uint8_t)(uint32_t)gl_get(names.value_mask);
        item->stencil_write_mask[side] = (uint8_t)(uint32_t)gl_get(names.write_mask);
    }
}

/* OpenGL writes depth only while the depth test is on, and a target without depth passes
every fragment. 01-12-2026 */
void read_depth(gl_frame_item_t *item, bool has_depth) {
    gl_frame_raster_t &raster = item->raster;
    raster.depth_test = has_depth && gl_enabled(GL_DEPTH_TEST);
    raster.depth_write = raster.depth_test && gl_get(GL_DEPTH_WRITEMASK) != 0;
    raster.depth_func = raster.depth_test ? compare_of((GLenum)gl_get(GL_DEPTH_FUNC))
            : (uint8_t)GL_FRAME_ALWAYS;
    raster.depth_offset = raster.topology == GL_FRAME_TRIANGLES
            && gl_enabled(GL_POLYGON_OFFSET_FILL);
    if (raster.depth_offset) {
        item->offset_factor = (float)gl_get(GL_POLYGON_OFFSET_FACTOR);
        item->offset_units = (float)gl_get(GL_POLYGON_OFFSET_UNITS);
    }
}

void read_culling(gl_frame_raster_t *raster) {
    raster->front_ccw = (GLenum)gl_get(GL_FRONT_FACE) != GL_CW;
    raster->cull = GL_FRAME_CULL_NONE;
    if (raster->topology != GL_FRAME_TRIANGLES || !gl_enabled(GL_CULL_FACE))
        return;
    switch ((GLenum)gl_get(GL_CULL_FACE_MODE)) {
        case GL_FRONT: raster->cull = GL_FRAME_CULL_FRONT; break;
        case GL_FRONT_AND_BACK: raster->cull = GL_FRAME_CULL_BOTH; break;
        default: raster->cull = GL_FRAME_CULL_BACK;
    }
}

void read_alpha_test(gl_frame_item_t *item) {
    item->alpha_func = GL_FRAME_ALWAYS;
    if (!gl_enabled(GL_ALPHA_TEST))
        return;
    item->alpha_func = compare_of((GLenum)gl_get(GL_ALPHA_TEST_FUNC));
    item->alpha_ref = std::clamp((float)gl_get(GL_ALPHA_TEST_REF), 0.0f, 1.0f);
}

/* Answers a parameter of a texture, or what OpenGL gives a texture whose parameter was never
set. 01-12-2026 */
GLenum parameter_of(const gl_texture_t &texture, GLenum pname, GLenum unset) {
    const auto found = texture.params.find(pname);
    return found == texture.params.end() ? unset : (GLenum)found->second.v[0];
}

/* Answers whether a filter mixes the texels of one level. 01-12-2026 */
bool is_linear(GLenum filter) {
    return filter == GL_LINEAR || filter == GL_LINEAR_MIPMAP_NEAREST
            || filter == GL_LINEAR_MIPMAP_LINEAR;
}

/* Answers how a filter for a texture that is drawn smaller reads the smaller levels.
01-12-2026 */
uint8_t levels_of(GLenum filter) {
    switch (filter) {
        case GL_NEAREST_MIPMAP_NEAREST: case GL_LINEAR_MIPMAP_NEAREST:
            return GL_FRAME_LEVELS_NEAREST;
        case GL_NEAREST_MIPMAP_LINEAR: case GL_LINEAR_MIPMAP_LINEAR:
            return GL_FRAME_LEVELS_LINEAR;
    }
    return GL_FRAME_LEVELS_NONE;
}

/* Answers the channel a constant of the swizzle of a texture names. 01-12-2026 */
uint8_t channel_of(GLenum source) {
    switch (source) {
        case GL_GREEN: return GL_FRAME_CHANNEL_GREEN;
        case GL_BLUE: return GL_FRAME_CHANNEL_BLUE;
        case GL_ALPHA: return GL_FRAME_CHANNEL_ALPHA;
        case GL_ZERO: return GL_FRAME_CHANNEL_ZERO;
        case GL_ONE: return GL_FRAME_CHANNEL_ONE;
    }
    return GL_FRAME_CHANNEL_RED;
}

} // namespace

uint8_t gl_item_color_mask() {
    int mask[4] = {1, 1, 1, 1};
    gl_read(GL_COLOR_WRITEMASK, mask, 4);
    uint8_t bits = 0;
    for (int i = 0; i < 4; i++)
        bits |= (uint8_t)((mask[i] != 0) << i);
    return bits;
}

void gl_item_read_rectangles(gl_frame_item_t *item) {
    gl_read(GL_VIEWPORT, item->viewport, 4);
    gl_read(GL_DEPTH_RANGE, item->depth_range, 2);
    item->scissor = gl_enabled(GL_SCISSOR_TEST);
    gl_read(GL_SCISSOR_BOX, item->scissor_box, 4);
}

void gl_item_read_state(gl_frame_item_t *item, const gl_target_t &target) {
    item->colour = target.colour;
    item->depth = target.depth;
    item->face = target.face;
    item->level = target.level;
    item->more_colours = target.more_colours;
    read_blending(item);
    read_depth(item, target.has_depth);
    item->raster.stencil_test = target.has_stencil && gl_enabled(GL_STENCIL_TEST);
    if (item->raster.stencil_test)
        read_stencil(item);
    read_culling(&item->raster);
    /* A framebuffer that draws into no buffer of colour writes none of the four channels.
    01-12-2026 */
    item->raster.color_mask = target.writes_colour ? gl_item_color_mask() : 0;
    read_alpha_test(item);
    gl_item_read_rectangles(item);
    item->line_width = (float)gl_get(GL_LINE_WIDTH);
    item->point_size = (float)gl_get(GL_POINT_SIZE);
    item->clip_y_up = (GLenum)gl_get(GL_CLIP_ORIGIN) != GL_UPPER_LEFT;
    item->clip_depth_symmetric = (GLenum)gl_get(GL_CLIP_DEPTH_MODE) != GL_ZERO_TO_ONE;
}

void gl_item_read_sampling(const gl_texture_t &texture, gl_frame_sampling_t *sampling) {
    const GLenum unset[4] = {GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA};
    for (int i = 0; i < 4; i++)
        sampling->channels[i] = channel_of(parameter_of(texture, GL_TEXTURE_SWIZZLE_R + i,
                unset[i]));
    const GLenum smaller = parameter_of(texture, GL_TEXTURE_MIN_FILTER,
            GL_NEAREST_MIPMAP_LINEAR);
    sampling->min_linear = is_linear(smaller);
    sampling->mag_linear = is_linear(parameter_of(texture, GL_TEXTURE_MAG_FILTER, GL_LINEAR));
    sampling->wrap_s = wrap_of(parameter_of(texture, GL_TEXTURE_WRAP_S, GL_REPEAT));
    sampling->wrap_t = wrap_of(parameter_of(texture, GL_TEXTURE_WRAP_T, GL_REPEAT));
    sampling->wrap_r = wrap_of(parameter_of(texture, GL_TEXTURE_WRAP_R, GL_REPEAT));
    /* The pixels the layer keeps have smaller levels when OpenGL gave some, and the
    renderer makes them; a picture that was drawn has them once they were made or drawn.
    01-12-2026 */
    const bool has_levels = texture.pixels ? texture.pixels->smaller_levels
            : texture.levels_drawn;
    sampling->levels = has_levels ? levels_of(smaller) : (uint8_t)GL_FRAME_LEVELS_NONE;
    sampling->compare = parameter_of(texture, GL_TEXTURE_COMPARE_MODE, GL_NONE)
            == GL_COMPARE_REF_TO_TEXTURE;
    sampling->compare_func = compare_of(parameter_of(texture, GL_TEXTURE_COMPARE_FUNC,
            GL_LEQUAL));
}
