#ifndef GL_FRAME_H
#define GL_FRAME_H

/**
 * @file gl_frame.h
 * This header declares what the OpenGL layer of bar-like hands to the Vulkan renderer: the
 * frames of recorded drawing, and the queue they wait in. The layer turns every draw and every
 * clearing that RecoilEngine and the game ask for into an item of the frame under way: the
 * state it depends on, the pictures it draws into, and, for a draw, the shader program and
 * what the program reads, which gl_frame_program.h declares. A draw of the old style is drawn
 * with a program too, one the layer writes itself. A swap of OpenGL's buffers finishes the
 * frame and puts it in the queue, and the renderer takes every finished frame once and replays
 * its items in order. The pictures an item draws into
 * live on the card and keep what was drawn from one frame to the next; a texture of OpenGL
 * that is drawn into is such a picture, and so is OpenGL's window. The header names neither
 * OpenGL nor Vulkan, so both halves can read it. 01-12-2026
 */

#include <cstdint>
#include <memory>
#include <vector>

#include "gl_layer/gl_frame_format.h"
#include "gl_layer/gl_frame_placed.h"

/**
 * gl_frame_vertex_t is one corner of a primitive that OpenGL was given vertex by vertex, as
 * the layer hands it to a shader program: its position, its colour, its texture coordinate
 * and its normal, each as OpenGL was given it, before any matrix. 01-12-2026
 */
struct gl_frame_vertex_t {
    float pos[4];
    float color[4];
    float uv[2];
    float normal[3];
};

/* The shape of what a shader samples: one 2D image, the six faces of a cube, or the slices
of a 3D image. 01-12-2026 */
enum gl_frame_shape_t : uint8_t { GL_FRAME_SHAPE_2D, GL_FRAME_SHAPE_CUBE, GL_FRAME_SHAPE_3D };

/**
 * gl_frame_pixels_t is the first level of a texture as the renderer samples it: the pixels
 * in the format `format` names, row after row from the first row OpenGL was given. Most
 * textures have four bytes for a pixel, red, green, blue and alpha; a channel that the
 * texture's format lacks holds 255 then, so that a texture multiplies the colour of a draw
 * the way OpenGL defines for its format. A texture whose format holds more than a byte for a
 * channel, or numbers beyond 0 to 1, keeps them in a format of that width, and one that was
 * given compressed keeps its blocks. A cube holds its six faces one after the other, in the
 * order OpenGL numbers them, and a 3D image its slices. 01-12-2026
 */
struct gl_frame_pixels_t {
    uint64_t serial = 0;   /* A number no other image of the run has. 01-12-2026 */
    uint64_t version = 0;  /* It grows every time the pixels change. 01-12-2026 */
    int width = 0;
    int height = 0;
    /* A gl_frame_shape_t, and how many images of the width and the height the pixels hold:
    1, the 6 faces of a cube, or the slices of a 3D image. 01-12-2026 */
    uint8_t shape = GL_FRAME_SHAPE_2D;
    int layers = 1;
    /* A gl_frame_format_t that a texture can keep: any but the two packed ones.
    01-12-2026 */
    uint8_t format = GL_FRAME_RGBA8;
    bool has_colour = true;  /* False for a format that holds alpha only. 01-12-2026 */
    bool has_alpha = true;   /* False for a format without alpha. 01-12-2026 */
    /* True when the texture has smaller levels. The renderer makes them itself from the
    first level, each half as wide and as high as the one before; what OpenGL was given for
    them is not kept. A 3D image keeps one level. Pixels in a format of blocks differ: the
    card cannot make their smaller levels, so they hold the levels OpenGL was given,
    `levels_given` of them, and the renderer samples no others. 01-12-2026 */
    bool smaller_levels = false;
    int levels_given = 1;
    /* The pixels: all the images of the first level one after the other, and for a format of
    blocks all the images of each further level given after them. The renderer takes the
    bytes of a single 2D image away once the card holds this version of them, and sets
    `on_card`: the layer then keeps the record to name the image and changes it no more. The
    two members are the only ones the renderer writes. 01-12-2026 */
    mutable std::vector<uint8_t> bytes;
    mutable bool on_card = false;
};

/**
 * gl_frame_surface_t names one picture on the card that recorded drawing fills and that keeps
 * its content until it is drawn into again: a texture that is attached to a framebuffer
 * object, a renderbuffer, or one of the two pictures of OpenGL's window. The renderer makes
 * the picture the first time an item names it and lets it go when nothing holds this record
 * any more. A picture of colour has smaller levels from the first time an item draws into
 * one or makes them; until then a shader samples its first level alone. Row 0 of the
 * picture is the row OpenGL counts as its lowest. A picture of colour starts black and
 * see-through, and one of depth and stencil starts at the farthest depth and at a stencil
 * of 0. The first level of a cube is one picture of six faces: an item draws into one face
 * of it, and a shader samples all six. 01-12-2026
 */
struct gl_frame_surface_t {
    uint64_t serial = 0;  /* A number no other surface of the run has. 01-12-2026 */
    int width = 0;
    int height = 0;
    /* True for a picture of depth and stencil, false for one of colour. 01-12-2026 */
    bool depth_stencil = false;
    /* The gl_frame_format_t of a picture of colour, which is the one OpenGL named for it
    where the layer knows one as wide; the renderer keeps the picture in it when the device
    draws into the format and samples it, and in four bytes for a pixel otherwise.
    01-12-2026 */
    uint8_t format = GL_FRAME_RGBA8;
    /* False for a picture of colour whose format has no alpha: its alpha is never written
    and reads as 1. 01-12-2026 */
    bool has_alpha = true;
    /* Which of red, green and blue a picture of colour keeps, as the bits 1, 2 and 4; a
    channel its format lacks is never written and reads as 0. 01-12-2026 */
    uint8_t colour_channels = 7;
    /* A gl_frame_shape_t: GL_FRAME_SHAPE_2D, or GL_FRAME_SHAPE_CUBE for a picture of colour
    with six faces of the width and the height. 01-12-2026 */
    uint8_t shape = GL_FRAME_SHAPE_2D;
    /* True for a picture of depth and stencil that belongs to a texture, whose depth a
    shader may sample. 01-12-2026 */
    bool sampled_depth = false;
    /* True for the colour of OpenGL's window, which is the picture the window of bar-like
    shows. 01-12-2026 */
    bool window = false;
};

/* A surface as the items and the layer hold it. 01-12-2026 */
using gl_frame_surface_p = std::shared_ptr<const gl_frame_surface_t>;

/* The kind of primitive an item's vertices form. A primitive given vertex by vertex has one
of the first three: its strips, fans, quads and polygons were turned into them when it was
recorded. A draw from arrays may also keep a strip or a fan as it is. 01-12-2026 */
enum gl_frame_topology_t : uint8_t {
    GL_FRAME_TRIANGLES, GL_FRAME_LINES, GL_FRAME_POINTS, GL_FRAME_LINE_STRIP,
    GL_FRAME_TRIANGLE_STRIP, GL_FRAME_TRIANGLE_FAN
};

/* The comparisons of the depth test and of the alpha test, in the order OpenGL numbers them.
01-12-2026 */
enum gl_frame_compare_t : uint8_t {
    GL_FRAME_NEVER, GL_FRAME_LESS, GL_FRAME_EQUAL, GL_FRAME_LEQUAL, GL_FRAME_GREATER,
    GL_FRAME_NOTEQUAL, GL_FRAME_GEQUAL, GL_FRAME_ALWAYS
};

/* The factors of blending. 01-12-2026 */
enum gl_frame_factor_t : uint8_t {
    GL_FRAME_ZERO, GL_FRAME_ONE, GL_FRAME_SRC_COLOR, GL_FRAME_ONE_MINUS_SRC_COLOR,
    GL_FRAME_DST_COLOR, GL_FRAME_ONE_MINUS_DST_COLOR, GL_FRAME_SRC_ALPHA,
    GL_FRAME_ONE_MINUS_SRC_ALPHA, GL_FRAME_DST_ALPHA, GL_FRAME_ONE_MINUS_DST_ALPHA,
    GL_FRAME_CONSTANT_COLOR, GL_FRAME_ONE_MINUS_CONSTANT_COLOR, GL_FRAME_CONSTANT_ALPHA,
    GL_FRAME_ONE_MINUS_CONSTANT_ALPHA, GL_FRAME_SRC_ALPHA_SATURATE
};

/* The ways blending combines the two weighted colours. 01-12-2026 */
enum gl_frame_equation_t : uint8_t {
    GL_FRAME_ADD, GL_FRAME_SUBTRACT, GL_FRAME_REVERSE_SUBTRACT, GL_FRAME_MIN, GL_FRAME_MAX
};

/* Which faces of a triangle are left out. 01-12-2026 */
enum gl_frame_cull_t : uint8_t {
    GL_FRAME_CULL_NONE, GL_FRAME_CULL_FRONT, GL_FRAME_CULL_BACK, GL_FRAME_CULL_BOTH
};

/* How a texture coordinate outside 0 to 1 is brought back. 01-12-2026 */
enum gl_frame_wrap_t : uint8_t {
    GL_FRAME_REPEAT, GL_FRAME_MIRRORED_REPEAT, GL_FRAME_CLAMP_TO_EDGE, GL_FRAME_CLAMP_TO_BORDER
};

/* What the stencil test does to the stencil of a pixel. 01-12-2026 */
enum gl_frame_stencil_op_t : uint8_t {
    GL_FRAME_KEEP, GL_FRAME_SET_ZERO, GL_FRAME_REPLACE_REF, GL_FRAME_INCR, GL_FRAME_INCR_WRAP,
    GL_FRAME_DECR, GL_FRAME_DECR_WRAP, GL_FRAME_INVERT
};

/**
 * gl_frame_stencil_face_t is the stencil test for the triangles that face one way: the
 * comparison, a gl_frame_compare_t, and what is done to the stencil when the stencil test
 * fails, when it passes and the depth test fails, and when both pass, each a
 * gl_frame_stencil_op_t. 01-12-2026
 */
struct gl_frame_stencil_face_t {
    uint8_t func = GL_FRAME_ALWAYS;
    uint8_t fail = GL_FRAME_KEEP, depth_fail = GL_FRAME_KEEP, pass = GL_FRAME_KEEP;
};

/**
 * gl_frame_raster_t is the part of an item's state that a Vulkan pipeline is made for. Two
 * items with equal values, byte for byte, are drawn by one pipeline; every member is one byte
 * so that the bytes hold nothing else. 01-12-2026
 */
struct gl_frame_raster_t {
    uint8_t topology = GL_FRAME_TRIANGLES;
    uint8_t blend = 0;
    uint8_t src_rgb = GL_FRAME_ONE, dst_rgb = GL_FRAME_ZERO;
    uint8_t src_alpha = GL_FRAME_ONE, dst_alpha = GL_FRAME_ZERO;
    uint8_t equation_rgb = GL_FRAME_ADD, equation_alpha = GL_FRAME_ADD;
    uint8_t depth_test = 0, depth_write = 0;
    uint8_t depth_func = GL_FRAME_LESS;
    uint8_t cull = GL_FRAME_CULL_NONE;
    /* 1 when a face drawn counter-clockwise looks at the viewer. 01-12-2026 */
    uint8_t front_ccw = 1;
    /* The bits 1, 2, 4 and 8 let red, green, blue and alpha in. 01-12-2026 */
    uint8_t color_mask = 15;
    uint8_t depth_offset = 0;
    /* The stencil test, for the faces that look at the viewer and for the ones that look
    away; lines and points use the first. 01-12-2026 */
    uint8_t stencil_test = 0;
    gl_frame_stencil_face_t stencil_front, stencil_back;
    /* 1 when the largest index its type can hold ends a strip or a fan and begins another.
    01-12-2026 */
    uint8_t restart = 0;
};

/* What a shader gets as one of the four numbers of a texel: one of the four channels the
texture holds, or 0, or 1. 01-12-2026 */
enum gl_frame_channel_t : uint8_t {
    GL_FRAME_CHANNEL_RED, GL_FRAME_CHANNEL_GREEN, GL_FRAME_CHANNEL_BLUE, GL_FRAME_CHANNEL_ALPHA,
    GL_FRAME_CHANNEL_ZERO, GL_FRAME_CHANNEL_ONE
};

/* How a texture that is drawn smaller reads its smaller levels: not at all, from the one
that fits best, or from the two that fit best, mixed. 01-12-2026 */
enum gl_frame_levels_t : uint8_t {
    GL_FRAME_LEVELS_NONE, GL_FRAME_LEVELS_NEAREST, GL_FRAME_LEVELS_LINEAR
};

/**
 * gl_frame_sampling_t is how a texture is sampled: whether it is filtered when it is drawn
 * smaller and larger, how a coordinate outside 0 to 1 is brought back along each axis, each
 * a gl_frame_wrap_t, what a shader program gets as red, green, blue and alpha of a texel,
 * each a gl_frame_channel_t, the use of the smaller levels, a gl_frame_levels_t, and the
 * comparison a sampler of depth makes between the value the shader gives and the depth of
 * the texel, a gl_frame_compare_t, when `compare` is set. 01-12-2026
 */
struct gl_frame_sampling_t {
    bool min_linear = true, mag_linear = true;
    uint8_t wrap_s = GL_FRAME_REPEAT, wrap_t = GL_FRAME_REPEAT;
    uint8_t channels[4] = {GL_FRAME_CHANNEL_RED, GL_FRAME_CHANNEL_GREEN, GL_FRAME_CHANNEL_BLUE,
            GL_FRAME_CHANNEL_ALPHA};
    uint8_t wrap_r = GL_FRAME_REPEAT;
    uint8_t levels = GL_FRAME_LEVELS_NONE;
    bool compare = false;
    uint8_t compare_func = GL_FRAME_LEQUAL;
};

struct gl_frame_program_draw_t;
struct gl_frame_write_t;

/* What an item does: it draws its vertices; it clears parts of its pictures, inside the
scissor box when there is one; it writes bytes into a store that later draws read, which
gl_frame_program.h declares; it makes every smaller level of its picture of colour from the
first, each from the one before; it copies a rectangle of depth and stencil from one
picture to another; it puts the scene of bar-like into its pictures; or it puts the ground
of bar-like, alone, into its pictures. 02-12-2026 */
enum gl_frame_kind_t : uint8_t {
    GL_FRAME_DRAW, GL_FRAME_CLEAR, GL_FRAME_WRITE, GL_FRAME_LEVELS, GL_FRAME_COPY_DEPTH,
    GL_FRAME_SCENE, GL_FRAME_GROUND
};

/* The parts a clearing item clears, as bits of its `clear_parts`. The colour is cleared by
such an item only in a picture that is a single 2D image: the colour of a face of a cube is
cleared by an item that draws a rectangle over the face, because a clearing inside a render
pass was seen to land on the first face whatever face it names (Mesa's driver for Intel).
01-12-2026 */
enum gl_frame_clear_t : uint8_t {
    GL_FRAME_CLEAR_COLOUR = 1, GL_FRAME_CLEAR_DEPTH = 2, GL_FRAME_CLEAR_STENCIL = 4
};

/**
 * gl_frame_item_t is one recorded draw, or one recorded clearing, with everything it depends
 * on as it stood when OpenGL was asked for it. Rectangles are in pixels of the picture the
 * item draws into, counted from the corner OpenGL counts from, its lower left one.
 *
 * An item of the kind GL_FRAME_SCENE stands where the caller of OpenGL asked for the scene of
 * bar-like, which is drawn by bar-like's own renderer and not through OpenGL. The renderer
 * puts the picture of the scene into the item's pictures, stretched over the item's
 * viewport and inside its scissor box: the colour as the values OpenGL would have written
 * for it, opaque, and the depth as it is, so that the items after it meet the scene as they
 * would meet what OpenGL drew. The stencil is left as it is. When the item has a `fog`, the
 * colour of everything the scene drew is first faded toward the colour of the fog by its
 * distance from the eye. Of such an item only the pictures, the viewport, the scissor box
 * and `fog` are read. 02-12-2026
 *
 * An item of the kind GL_FRAME_GROUND stands where the caller of OpenGL asked for the ground
 * of bar-like alone, without anything that stands on it. The renderer writes, where the
 * ground is seen and inside the item's viewport and scissor box, what `ground` names into
 * each picture of colour, and the depth of the ground, which is the depth the scene has
 * there when nothing hides the ground. Where no ground is seen the pictures are left as
 * they are, and so is the stencil. Of such an item only the pictures, the viewport, the
 * scissor box and `ground` are read. 02-12-2026
 */
struct gl_frame_item_t {
    gl_frame_kind_t kind = GL_FRAME_DRAW;

    /* The picture of colour the item draws into, which is null for a target of depth and
    stencil alone, and the picture of depth and stencil, which is null when the target has
    neither; one of the two is there, and two have one size. `face` is the face of the
    picture of colour the item draws into, when that is a cube. 01-12-2026 */
    gl_frame_surface_p colour;
    gl_frame_surface_p depth;
    uint8_t face = 0;
    /* The level of the picture of colour the item draws into: 0 for the picture as it was
    named, and each level above it half as wide and as high as the one before, down to one
    pixel. The picture of depth and stencil then has the size of that level. 01-12-2026 */
    uint8_t level = 0;
    /* The further pictures of colour the item draws into, for a framebuffer object with
    several: the second output of a shader program goes to the first of them, and so on.
    They are 2D pictures of the size of the first. 01-12-2026 */
    std::vector<gl_frame_surface_p> more_colours;

    /* What the clip space of OpenGL is for the positions the program of a draw gives: y
    grows toward the higher rows, and depth runs from -1 to 1 instead of from 0 to 1.
    01-12-2026 */
    bool clip_y_up = true;
    bool clip_depth_symmetric = true;

    gl_frame_raster_t raster;
    int viewport[4] = {};
    float depth_range[2] = {0, 1};
    bool scissor = false;
    int scissor_box[4] = {};
    float line_width = 1;
    float point_size = 1;
    float blend_color[4] = {};
    float offset_factor = 0, offset_units = 0;

    /* The reference of the stencil test, the bits of the stencil it compares and the bits it
    may write, each for the faces that look at the viewer and then for the others.
    01-12-2026 */
    uint8_t stencil_ref[2] = {};
    uint8_t stencil_compare_mask[2] = {255, 255};
    uint8_t stencil_write_mask[2] = {255, 255};

    /* A fragment whose alpha fails this comparison with `alpha_ref` is not drawn; without an
    alpha test the comparison is GL_FRAME_ALWAYS. 01-12-2026 */
    uint8_t alpha_func = GL_FRAME_ALWAYS;
    float alpha_ref = 0;

    /* What a clearing item clears, a set of gl_frame_clear_t, and the values it sets.
    01-12-2026 */
    uint8_t clear_parts = 0;
    float clear_color[4] = {};
    float clear_depth = 1;
    uint8_t clear_stencil = 0;

    /* For a draw: the program and what it reads, declared in gl_frame_program.h. Null for
    every other item. 01-12-2026 */
    std::shared_ptr<const gl_frame_program_draw_t> program;

    /* For an item of the kind GL_FRAME_WRITE: the store and the bytes. Such an item draws
    into no picture, and nothing else of it is read. Null for every other item. 01-12-2026 */
    std::shared_ptr<const gl_frame_write_t> write;

    /* For an item of the kind GL_FRAME_COPY_DEPTH: the picture of depth and stencil that is
    read, and the lower left corner of the rectangle read from it. The rectangle has the
    size of `scissor_box`, which is the rectangle of `depth` that is written, and
    `clear_parts` tells which of depth and stencil are copied. Both rectangles lie inside
    their pictures. Null for every other item. 01-12-2026 */
    gl_frame_surface_p copy_from;
    int copy_at[2] = {};

    /* For an item of the kind GL_FRAME_GROUND: what each of its pictures of colour takes,
    of which it has GL_FRAME_GROUND_PICTURES at most. Null for every other item.
    02-12-2026 */
    std::shared_ptr<const gl_frame_ground_t> ground;

    /* For an item of the kind GL_FRAME_SCENE: the fog the scene is seen through, or null
    for none. Null for every other item. 02-12-2026 */
    std::shared_ptr<const gl_frame_fog_t> fog;
};

/* Why the layer left something out instead of recording it. The first reasons are draws that
later stages will show: a program of the old assembly kind was bound; the shader program that
was bound could not be translated; it has a sampler of a kind that is not served, such as one
of an array of images or of whole numbers; its vertices, its indices or its blocks come in a
way that is not served; the vertices came from vertex arrays that fixed function cannot be
fed from; the draw needed more of texturing than one 2D texture that multiplies or replaces;
it needed a logic operation or clip planes; its kind of primitive, or its
polygon mode, is not handled.
The next are draws and clearings aimed at a framebuffer object that is not served: one that
has no first attachment of colour, draws into more pictures than are served or into
pictures of different sizes, or keeps its depth and its stencil in two images; one whose
attachment is a layer of an array, a smaller level, a multisampled image or a renderbuffer
of colour; one of a format that is not served; one that is not complete. Then: a draw that
samples the texture it draws into; a copy from one picture to another that is not served; a
reading back of pixels that the layer does not hold, which is answered with zeros, as every
reading from a picture is, because the pictures are drawn later; and the making of mipmaps
of a picture of depth. 01-12-2026 */
enum gl_frame_drop_t : int {
    GL_FRAME_DROP_PROGRAM,
    GL_FRAME_DROP_UNTRANSLATED,
    GL_FRAME_DROP_SAMPLER_KIND,
    GL_FRAME_DROP_PROGRAM_INPUT,
    GL_FRAME_DROP_ARRAYS,
    GL_FRAME_DROP_TEXTURING,
    GL_FRAME_DROP_OTHER_STATE,
    GL_FRAME_DROP_PRIMITIVE,
    GL_FRAME_DROP_TARGET_ATTACHMENTS,
    GL_FRAME_DROP_TARGET_KIND,
    GL_FRAME_DROP_TARGET_FORMAT,
    GL_FRAME_DROP_TARGET_INCOMPLETE,
    GL_FRAME_DROP_OWN_TARGET,
    GL_FRAME_DROP_COPY,
    GL_FRAME_DROP_READ_BACK,
    GL_FRAME_DROP_MIPMAP,
    GL_FRAME_DROP_COUNT
};

/**
 * gl_frame_stats_t counts what one frame of OpenGL held and what was left out of it.
 * 01-12-2026
 */
struct gl_frame_stats_t {
    uint64_t items = 0;
    /* The vertices of the primitives that were given vertex by vertex. 01-12-2026 */
    uint64_t vertices = 0;
    /* The items drawn with a shader program of OpenGL's caller; the others are drawn with
    one the layer wrote for fixed function. 01-12-2026 */
    uint64_t program_draws = 0;
    /* The items that write into a store, and the bytes they write. 01-12-2026 */
    uint64_t store_writes = 0;
    uint64_t store_bytes = 0;
    uint64_t dropped[GL_FRAME_DROP_COUNT] = {};
    /* The items whose texture has a format the layer cannot read: fixed function draws them
    as if they had no texture, and a shader program reads opaque black. 01-12-2026 */
    uint64_t white_textures = 0;
    /* The items whose texture lacks drawing that was left out, such as what a shader drew
    into it; they show the texture as far as it was drawn. 01-12-2026 */
    uint64_t incomplete_textures = 0;
    /* The draws of fixed function among what was left out because of the framebuffer object
    it was aimed at; the rest of what was left out for that are clearings. 01-12-2026 */
    uint64_t unserved_draws = 0;
};

/**
 * gl_frame_t is everything OpenGL drew between two swaps of its buffers, into the window
 * and into textures alike, in the order it was asked for. 01-12-2026
 */
struct gl_frame_t {
    uint64_t serial = 0;  /* It differs for every finished frame. 01-12-2026 */
    std::vector<gl_frame_item_t> items;
    /* The picture of colour of OpenGL's window when the frame was finished; null while
    nothing was aimed at the window yet. 01-12-2026 */
    gl_frame_surface_p window;
};

/**
 * gl_frames_take hands over every frame that OpenGL finished since the last call, oldest
 * first. A frame is handed over once, so its items are to be replayed once. 01-12-2026
 *
 * @return The frames; none when no frame was finished, and in a program without the layer.
 */
std::vector<gl_frame_t> gl_frames_take();

/**
 * gl_frame_stats answers the counts of the last frame that OpenGL finished. 01-12-2026
 */
gl_frame_stats_t gl_frame_stats();

/**
 * gl_frame_drop_name answers the words that tell a reason for leaving something out.
 * 01-12-2026
 *
 * @param reason  A value of gl_frame_drop_t below GL_FRAME_DROP_COUNT.
 */
const char *gl_frame_drop_name(int reason);

#endif
