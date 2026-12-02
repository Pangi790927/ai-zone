/**
 * @file gl_record.cpp
 * This file records what OpenGL draws vertex by vertex, and its clearings. RecoilEngine
 * draws before the frame of bar-like exists, so each such draw and each clearing becomes an
 * item of the frame under way, aimed at the pictures of the framebuffer that is bound, and
 * the renderer replays the frames later. A primitive is drawn with the shader program in
 * use; without one it is drawn with a program the layer writes for the state of fixed
 * function as it stands: its texture, its lighting and its fog. A draw that cannot be shown
 * rightly is left out and counted by its reason: one that needs state that is not drawn
 * with, and one aimed at a framebuffer object that is not served. The file also records the
 * places at which the scene of bar-like, and its ground alone, are put among OpenGL's
 * drawing. 02-12-2026
 */

#include <algorithm>
#include <string>
#include <utility>

#include "gl_layer.h"
#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_pixels.h"
#include "gl_layer/gl_shaded.h"

namespace {

/* Answers whether one of the kinds of texture is switched on for a texture unit, leaving out
the 2D kind when asked to. 01-12-2026 */
bool unit_textures(GLuint unit, bool also_2d) {
    for (GLenum kind : {GL_TEXTURE_1D, GL_TEXTURE_3D, GL_TEXTURE_CUBE_MAP, GL_TEXTURE_RECTANGLE}) {
        if (gl_enabled(gl_texture_key(kind, unit)))
            return true;
    }
    return also_2d && gl_enabled(gl_texture_key(GL_TEXTURE_2D, unit));
}

bool generates_coordinates() {
    return gl_enabled(GL_TEXTURE_GEN_S) || gl_enabled(GL_TEXTURE_GEN_T)
            || gl_enabled(GL_TEXTURE_GEN_R) || gl_enabled(GL_TEXTURE_GEN_Q);
}

/* Answers the 2D texture that the first texture unit draws with, or nullptr when the draw has
no texture: texturing is off, or the bound texture has no image, which OpenGL treats as off.
01-12-2026 */
gl_texture_t *drawn_texture() {
    if (!gl_enabled(GL_TEXTURE_2D))
        return nullptr;
    const auto bound = gl_model.bound_textures.find({0, GL_TEXTURE_2D});
    if (bound == gl_model.bound_textures.end())
        return nullptr;
    gl_texture_t *texture = gl_model.textures.find(bound->second);
    if (!texture || !texture->images.count({GL_TEXTURE_2D, 0}))
        return nullptr;
    return texture;
}

/* Answers why the texturing of a draw cannot be shown, or GL_FRAME_DROP_COUNT when it can.
01-12-2026 */
gl_frame_drop_t texturing_fault(const gl_texture_t *texture) {
    for (GLuint unit = 1; unit < GL_TEXTURE_UNIT_COUNT; unit++) {
        if (unit_textures(unit, true))
            return GL_FRAME_DROP_TEXTURING;
    }
    if (unit_textures(0, false))
        return GL_FRAME_DROP_TEXTURING;
    if (!texture)
        return GL_FRAME_DROP_COUNT;
    const GLenum mode = (GLenum)gl_get(GL_TEXTURE_ENV_MODE);
    if (generates_coordinates() || (mode != GL_MODULATE && mode != GL_REPLACE))
        return GL_FRAME_DROP_TEXTURING;
    return GL_FRAME_DROP_COUNT;
}

bool clips_by_planes() {
    for (GLenum plane = GL_CLIP_DISTANCE0; plane <= GL_CLIP_DISTANCE5; plane++) {
        if (gl_enabled(plane))
            return true;
    }
    return false;
}

/* Answers why the state leaves a primitive of fixed function out, or GL_FRAME_DROP_COUNT
when the state is one that is drawn with. 01-12-2026 */
gl_frame_drop_t fault_of(GLenum mode, const gl_texture_t *texture) {
    const char *state = gl_enabled(GL_COLOR_LOGIC_OP) ? "a logic operation"
            : clips_by_planes() ? "clip planes" : nullptr;
    if (state) {
        gl_program_note_unserved(std::string("fixed function is not drawn with ") + state);
        return GL_FRAME_DROP_OTHER_STATE;
    }
    /* A point sprite takes its texture coordinates from the point itself. 01-12-2026 */
    if (mode == GL_POINTS && gl_enabled(GL_POINT_SPRITE))
        return GL_FRAME_DROP_TEXTURING;
    return texturing_fault(texture);
}

/* Writes into a key what the texture of a draw does to its colour and which channels the
texture gives. A texture whose format the layer cannot read is counted, and the draw is then
drawn without it. A picture of depth gives its depth as colour, and no alpha. 01-12-2026 */
void read_texture(gl_texture_t *texture, gl_fixed_key_t *key) {
    if (!texture)
        return;
    const gl_frame_surface_p &surface = gl_texture_first(*texture)->surface;
    if (!surface && !gl_pixels_ensure(texture)) {
        gl_frame_recording_stats().white_textures++;
        return;
    }
    key->texture = (GLenum)gl_get(GL_TEXTURE_ENV_MODE) == GL_REPLACE ? GL_FIXED_REPLACE
            : GL_FIXED_MODULATE;
    key->has_colour = surface ? 1 : texture->pixels->has_colour;
    key->has_alpha = surface ? !surface->depth_stencil && surface->has_alpha
            : texture->pixels->has_alpha;
}

/* Writes into a key the lighting of fixed function as it stands. 01-12-2026 */
void read_lighting(gl_fixed_key_t *key) {
    key->lighting = gl_enabled(GL_LIGHTING);
    if (!key->lighting)
        return;
    for (int light = 0; light < GL_LIGHT_COUNT; light++)
        key->lights |= (uint8_t)(gl_enabled(GL_LIGHT0 + light) << light);
    key->local_viewer = gl_get(GL_LIGHT_MODEL_LOCAL_VIEWER) != 0;
    key->normalize = gl_enabled(GL_NORMALIZE);
    if (!gl_enabled(GL_COLOR_MATERIAL))
        return;
    switch ((GLenum)gl_get(GL_COLOR_MATERIAL_PARAMETER)) {
        case GL_EMISSION: key->material = GL_FIXED_MATERIAL_EMISSION; break;
        case GL_AMBIENT: key->material = GL_FIXED_MATERIAL_AMBIENT; break;
        case GL_DIFFUSE: key->material = GL_FIXED_MATERIAL_DIFFUSE; break;
        case GL_SPECULAR: key->material = GL_FIXED_MATERIAL_SPECULAR; break;
        default: key->material = GL_FIXED_MATERIAL_AMBIENT_AND_DIFFUSE;
    }
}

/* Answers whether the size of a point follows its distance from the eye: it does unless
the three numbers of the distance are 1, 0 and 0, with which a point keeps its size.
01-12-2026 */
bool points_shrink(GLenum mode) {
    float distance[3] = {1, 0, 0};
    gl_read(GL_POINT_DISTANCE_ATTENUATION, distance, 3);
    return mode == GL_POINTS && (distance[0] != 1 || distance[1] != 0 || distance[2] != 0);
}

/* Answers the key of the program that draws a primitive of fixed function under the state
as it stands. 01-12-2026 */
gl_fixed_key_t key_of_state(GLenum mode, gl_texture_t *texture) {
    gl_fixed_key_t key;
    read_texture(texture, &key);
    read_lighting(&key);
    if (gl_enabled(GL_FOG)) {
        const GLenum fog = (GLenum)gl_get(GL_FOG_MODE);
        key.fog = fog == GL_LINEAR ? GL_FIXED_FOG_LINEAR : fog == GL_EXP2 ? GL_FIXED_FOG_EXP2
                : GL_FIXED_FOG_EXP;
    }
    key.point_distance = points_shrink(mode);
    return key;
}

/* Answers the bits of colour a clearing must be allowed to write to clear a picture whole:
the ones of red, green and blue the picture keeps, and alpha where it keeps one. 01-12-2026 */
uint8_t whole_colour(const gl_frame_surface_t &colour) {
    return colour.colour_channels | (colour.has_alpha ? 8 : 0);
}

/* Records a clearing that a mask limits to some bits. A clearing of Vulkan knows no masks
and a draw does, so the clearing becomes the drawing of a rectangle over the whole picture,
inside the scissor box: in the colour to clear to, through the colour mask, or with a stencil
test that puts the value to clear to into the bits the stencil mask lets through.
01-12-2026 */
void record_masked_clear(const gl_target_t &target, uint8_t colour_bits, uint8_t stencil_bits) {
    const float whole[4] = {0, 0, (float)target.colour->width, (float)target.colour->height};
    const float nowhere[4] = {};
    float colour[4];
    gl_read(GL_COLOR_CLEAR_VALUE, colour, 4);
    gl_frame_item_t item = gl_record_rectangle(target.colour, whole, nowhere, colour, nullptr);
    item.depth = target.depth;
    item.face = target.face;
    item.level = target.level;
    item.viewport[2] = std::max(1, target.colour->width >> target.level);
    item.viewport[3] = std::max(1, target.colour->height >> target.level);
    item.raster.color_mask = colour_bits;
    item.scissor = gl_enabled(GL_SCISSOR_TEST);
    gl_read(GL_SCISSOR_BOX, item.scissor_box, 4);
    if (stencil_bits != 0) {
        item.raster.stencil_test = 1;
        item.raster.stencil_front = {GL_FRAME_ALWAYS, GL_FRAME_REPLACE_REF,
                GL_FRAME_REPLACE_REF, GL_FRAME_REPLACE_REF};
        item.raster.stencil_back = item.raster.stencil_front;
        for (int side = 0; side < 2; side++) {
            item.stencil_ref[side] = (uint8_t)(uint32_t)gl_get(GL_STENCIL_CLEAR_VALUE);
            item.stencil_write_mask[side] = stencil_bits;
        }
    }
    gl_frame_recording().items.push_back(std::move(item));
}

/* Adds the clearing of colour to a clearing item when the colour mask lets all of it
through and the picture is a single 2D image; a clearing under a mask that lets a part of the
colour through becomes a draw of its own. 01-12-2026 */
void add_colour_clear(const gl_target_t &target, gl_frame_item_t *item) {
    if (!target.writes_colour || !target.colour)
        return;
    const uint8_t whole = whole_colour(*target.colour);
    const uint8_t let_through = gl_item_color_mask() & whole;
    if (let_through == 0)
        return;
    /* A face of a cube is cleared by a draw too, as gl_frame_item_t asks. 01-12-2026 */
    if (let_through != whole || target.colour->shape != GL_FRAME_SHAPE_2D) {
        record_masked_clear(target, let_through, 0);
        return;
    }
    item->clear_parts |= GL_FRAME_CLEAR_COLOUR;
    gl_read(GL_COLOR_CLEAR_VALUE, item->clear_color, 4);
}

/* Adds the clearing of the stencil to a clearing item when the stencil mask lets all eight
bits through. 01-12-2026 */
void add_stencil_clear(const gl_target_t &target, gl_frame_item_t *item) {
    const uint8_t mask = (uint8_t)(uint32_t)gl_get(GL_STENCIL_WRITEMASK);
    /* A clearing under a mask is the drawing of a rectangle, which a target without a
    picture of colour is not given. 01-12-2026 */
    if (mask != 0 && mask != 255 && target.colour)
        record_masked_clear(target, 0, mask);
    if (mask != 255)
        return;
    item->clear_parts |= GL_FRAME_CLEAR_STENCIL;
    item->clear_stencil = (uint8_t)(uint32_t)gl_get(GL_STENCIL_CLEAR_VALUE);
}

/* Records the clearing of the pictures that drawing goes to: the colour, the depth and the
stencil, each when it is asked for, when the target has it and when its mask lets it be
written; the scissor box limits it. What a mask lets through whole is cleared by one clearing
item, and what a mask lets through in part by a draw of its own. 01-12-2026 */
void clear(GLbitfield mask) {
    gl_target_t target;
    const gl_frame_drop_t fault = gl_target_of_draw(&target);
    if (fault != GL_FRAME_DROP_COUNT) {
        gl_record_drop(fault);
        gl_target_note_drawing(true);
        return;
    }
    gl_frame_item_t item;
    item.kind = GL_FRAME_CLEAR;
    item.colour = target.colour;
    item.depth = target.depth;
    item.face = target.face;
    item.level = target.level;
    item.more_colours = target.more_colours;
    if (mask & GL_COLOR_BUFFER_BIT)
        add_colour_clear(target, &item);
    if ((mask & GL_DEPTH_BUFFER_BIT) && target.has_depth && gl_get(GL_DEPTH_WRITEMASK) != 0) {
        item.clear_parts |= GL_FRAME_CLEAR_DEPTH;
        item.clear_depth = (float)gl_get(GL_DEPTH_CLEAR_VALUE);
    }
    if ((mask & GL_STENCIL_BUFFER_BIT) && target.has_stencil)
        add_stencil_clear(target, &item);
    if (item.clear_parts == 0)
        return;
    gl_item_read_rectangles(&item);
    if ((item.clear_parts & GL_FRAME_CLEAR_COLOUR) && !item.scissor)
        gl_target_note_drawing(false);
    gl_frame_recording().items.push_back(std::move(item));
}

} // namespace

void gl_record_leave_out(gl_frame_drop_t fault, bool with_program) {
    const bool for_target = fault >= GL_FRAME_DROP_TARGET_ATTACHMENTS
            && fault <= GL_FRAME_DROP_TARGET_INCOMPLETE;
    if (for_target && !with_program)
        gl_frame_recording_stats().unserved_draws++;
    gl_record_drop(fault);
    gl_target_note_drawing(true);
}

/* Records an item that stands for something bar-like draws itself, when the target of the
drawing can take it: a served target whose first picture of colour is a 2D picture drawn
into at its first level, with `more_colours` further ones at most. Otherwise the call is
counted as left out. The item is given the pictures and the rectangles; the caller has
written its kind and what else it carries. 02-12-2026 */
static void record_placed(gl_frame_item_t item, size_t more_colours) {
    gl_target_t target;
    gl_frame_drop_t fault = gl_target_of_draw(&target);
    const bool takes = fault == GL_FRAME_DROP_COUNT && target.colour
            && target.colour->shape == GL_FRAME_SHAPE_2D && target.level == 0
            && target.more_colours.size() <= more_colours;
    if (!takes) {
        gl_record_drop(fault != GL_FRAME_DROP_COUNT ? fault : GL_FRAME_DROP_TARGET_KIND);
        return;
    }
    item.colour = target.colour;
    item.depth = target.depth;
    item.more_colours = target.more_colours;
    gl_item_read_rectangles(&item);
    gl_frame_recording().items.push_back(std::move(item));
}

void gl_layer_place_scene(const gl_frame_fog_t *fog) {
    gl_frame_item_t item;
    item.kind = GL_FRAME_SCENE;
    if (fog)
        item.fog = std::make_shared<const gl_frame_fog_t>(*fog);
    record_placed(std::move(item), 0);
}

void gl_layer_place_ground(const gl_frame_ground_t &ground) {
    gl_frame_item_t item;
    item.kind = GL_FRAME_GROUND;
    item.ground = std::make_shared<const gl_frame_ground_t>(ground);
    record_placed(std::move(item), GL_FRAME_GROUND_PICTURES - 1);
}

/* Brings the pixels of a texture up to date with whether it has smaller levels, which the
caller of OpenGL may give after the first. Pixels whose bytes have gone to the card stay as
they went. 01-12-2026 */
static void note_levels(gl_texture_t *texture) {
    const GLenum first = texture->target == GL_TEXTURE_CUBE_MAP
            ? (GLenum)GL_TEXTURE_CUBE_MAP_POSITIVE_X : texture->target;
    const bool smaller = texture->target != GL_TEXTURE_3D && texture->images.count({first, 1});
    if (texture->pixels->smaller_levels == smaller || texture->pixels->on_card)
        return;
    texture->pixels->smaller_levels = smaller;
    texture->pixels->version++;
}

bool gl_texture_read(gl_texture_t *texture, std::shared_ptr<const gl_frame_pixels_t> *pixels,
        gl_frame_surface_p *surface, gl_frame_sampling_t *sampling) {
    const gl_image_t *first = gl_texture_first(*texture);
    if (first->misses_drawing)
        gl_frame_recording_stats().incomplete_textures++;
    *surface = first->surface;
    if (!*surface && !gl_pixels_ensure(texture)) {
        gl_frame_recording_stats().white_textures++;
        return false;
    }
    if (!*surface) {
        note_levels(texture);
        *pixels = texture->pixels;
    }
    gl_item_read_sampling(*texture, sampling);
    return true;
}

namespace {

/* Records a primitive as fixed function draws it, or leaves it out and counts why; `fault`
is the reason no program may be used, if there is one. 01-12-2026 */
void record_fixed(GLenum mode, const std::vector<gl_frame_vertex_t> &vertices,
        gl_frame_drop_t fault) {
    gl_texture_t *texture = drawn_texture();
    if (fault == GL_FRAME_DROP_COUNT)
        fault = fault_of(mode, texture);
    gl_fixed_key_t key;
    gl_program_t *program = nullptr;
    if (fault == GL_FRAME_DROP_COUNT) {
        key = key_of_state(mode, texture);
        program = gl_fixed_program(key);
        fault = program ? GL_FRAME_DROP_COUNT : GL_FRAME_DROP_UNTRANSLATED;
    }
    if (fault != GL_FRAME_DROP_COUNT)
        gl_record_leave_out(fault, false);
    else
        gl_program_record_primitive(program, mode, vertices, &key);
}

} // namespace

void gl_record_primitive(GLenum mode, const std::vector<gl_frame_vertex_t> &vertices) {
    gl_frame_drop_t fault = GL_FRAME_DROP_COUNT;
    if (gl_program_t *program = gl_program_in_use(&fault)) {
        gl_program_record_primitive(program, mode, vertices, nullptr);
        return;
    }
    /* Stippled lines of fixed function are drawn as their dashes. 01-12-2026 */
    if (gl_is_line_mode(mode) && gl_enabled(GL_LINE_STIPPLE))
        record_fixed(GL_LINES, gl_stipple_dashes(mode, vertices), fault);
    else
        record_fixed(mode, vertices, fault);
}

/* OpenGL starts with a viewport and a scissor box that cover the window. 01-12-2026 */
void gl_install_record() {
    int width = 0, height = 0;
    gl_window_size(&width, &height);
    gl_set(GL_VIEWPORT, {0, 0, (double)width, (double)height});
    gl_set(GL_SCISSOR_BOX, {0, 0, (double)width, (double)height});
    GL_ANSWER(Clear, clear);
}
