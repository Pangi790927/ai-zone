#ifndef GL_DRAW_PARTS_H
#define GL_DRAW_PARTS_H

/**
 * @file gl_draw_parts.h
 * This header is internal to the renderer of recorded OpenGL drawing, in src/gl_draw/. It
 * declares what the replay draws with, beside the pictures of gl_draw_targets.h and the
 * programs of gl_draw_programs.h: the making of a pipeline for a state, and the textures,
 * made from recorded pixels, with their samplers. It also declares the renderer as a whole
 * and the replay of the recorded frames into their pictures; the taking in of the scene of
 * bar-like and the showing of the window's picture are declared in gl_draw_cover.h. All of
 * it is made with Vulkan directly, because the composer of utils has no object that fits.
 * 01-12-2026
 */

#include <array>
#include <map>
#include <unordered_map>

#include "bar_like_composer.h"
#include "gl_draw/gl_draw_cover.h"
#include "gl_draw/gl_draw_programs.h"
#include "gl_draw/gl_draw_targets.h"
#include "gl_layer/gl_frame.h"
#include "gl_layer/gl_glsl.h"

/**
 * gl_draw_pipeline_key_t is what a pipeline is made for beside its shaders: the raster state
 * of an item, the kind of render pass it is replayed in, whether the pipeline has a fragment
 * stage, how many pictures of colour the pass draws into, which of them the fragment stage
 * has an output for, one bit for each, the others being left as they are, and the
 * gl_frame_format_t each of them is kept in. Every member is made of single bytes, so that
 * two equal keys are equal byte for byte. 01-12-2026
 */
struct gl_draw_pipeline_key_t {
    gl_frame_raster_t raster;
    uint8_t pass = GL_DRAW_PASS_COLOUR;
    uint8_t fragment = 1;
    uint8_t colours = 1;
    uint8_t outputs = 1;
    uint8_t formats[GL_DRAW_MAX_COLOURS] = {};
};

/**
 * gl_draw_pipeline_parts_t is what a pipeline is made of beside the state of its key: the
 * shader modules of a translated program, the layout of the vertices, the pipeline layout,
 * and the module of a geometry stage, which is null for a pipeline without one. 01-12-2026
 */
struct gl_draw_pipeline_parts_t {
    VkShaderModule vert = VK_NULL_HANDLE;
    VkShaderModule frag = VK_NULL_HANDLE;
    const VkPipelineVertexInputStateCreateInfo *vertex_input = nullptr;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkShaderModule geom = VK_NULL_HANDLE;
};

/**
 * gl_draw_make_pipeline makes the pipeline of a key from its parts. The viewport, the
 * scissor, the line width, the depth bias, the blend constants and the reference and masks
 * of the stencil test are left for the command buffer to set. 01-12-2026
 *
 * @param targets  The store of the pictures, which hands out the render pass of the key.
 * @param key      The state; the front face of its raster state is the one Vulkan sees.
 * @param parts    The shaders and the layouts.
 *
 * @return The pipeline. It throws vku::except_t when Vulkan refuses to make it.
 */
VkPipeline gl_draw_make_pipeline(gl_draw_targets_t *targets, const gl_draw_pipeline_key_t &key,
        const gl_draw_pipeline_parts_t &parts);

/**
 * gl_draw_texture_t is the Vulkan image made from the pixels of one texture of OpenGL.
 * 01-12-2026
 */
struct gl_draw_texture_t {
    gl_draw_image_t image;
    uint64_t version = 0;  /* The version of the pixels the image holds. 01-12-2026 */
    std::weak_ptr<const gl_frame_pixels_t> pixels;
    /* The views that hand a shader other channels than the image holds. 01-12-2026 */
    std::map<uint32_t, VkImageView> channel_views;
};

/**
 * gl_draw_textures_t holds the textures of the replay by the serial of their pixels, and one
 * sampler for every way of sampling that was asked for. 01-12-2026
 */
struct gl_draw_textures_t {
    vc::ref_t<vku::device_t> dev;
    vc::ref_t<vku::cmdpool_t> cp;
    std::unordered_map<uint64_t, gl_draw_texture_t> by_serial;
    /* The formats of pixels that the device samples with filtering and makes smaller levels
    of, one bit for each gl_frame_format_t; pixels of any other format are narrowed to four
    bytes before they are copied to the card. 01-12-2026 */
    uint32_t sampled_formats = 0;
    /* The textures of an opaque black pixel that a sampler of a program without a texture
    reads, by the shape the sampler reads, a gl_frame_shape_t; and the picture of the
    farthest depth that a sampler which compares with depth reads without a texture.
    01-12-2026 */
    std::shared_ptr<gl_frame_pixels_t> black[3];
    gl_frame_surface_p far_depth;
    std::map<uint32_t, VkSampler> samplers;
    /* The buffers that hold the pixels the command buffer of the replay under way copies
    into images, and how many bytes they hold together. 01-12-2026 */
    std::vector<vc::ref_t<vku::buffer_t>> staged;
    size_t staged_bytes = 0;
};

/**
 * gl_draw_textures_init prepares an empty store of textures. 01-12-2026
 *
 * @param textures  The store; it must be empty.
 * @param dev       The device everything is made on.
 * @param cp        The command pool the copies of pixels to the card are recorded from.
 */
void gl_draw_textures_init(gl_draw_textures_t *textures, vc::ref_t<vku::device_t> dev,
        vc::ref_t<vku::cmdpool_t> cp);

/**
 * gl_draw_textures_collect lets go of the textures whose pixels no texture of OpenGL and no
 * recorded frame holds any more, and of the pixels the replay before copied to the card. No
 * command buffer that uses them may still be running. 01-12-2026
 */
void gl_draw_textures_collect(gl_draw_textures_t *textures);

/**
 * gl_draw_sampler_number answers the number of the sampler a way of sampling asks for: its
 * filters, its ways of wrapping, its use of the smaller levels and its comparison with
 * depth. 01-12-2026
 */
uint32_t gl_draw_sampler_number(const gl_frame_sampling_t &sampling);

/**
 * gl_draw_sampler answers the sampler of a number, and makes it the first time. 01-12-2026
 */
VkSampler gl_draw_sampler(gl_draw_textures_t *textures, uint32_t number);

/**
 * gl_draw_texture_view answers a view of the image that holds some recorded pixels, which
 * hands a shader the channels a way of sampling asks for. The pixels are copied to the card
 * the first time, and again when they changed, by commands recorded into the command buffer,
 * which must be outside a render pass. So it is called for every item of a replay before
 * the first of them is recorded. 01-12-2026
 */
VkImageView gl_draw_texture_view(gl_draw_textures_t *textures, VkCommandBuffer cbuff,
        const std::shared_ptr<const gl_frame_pixels_t> &pixels,
        const gl_frame_sampling_t &sampling);

/**
 * gl_draw_textures_uninit destroys the textures and the samplers. No command buffer that
 * uses them may still be running. 01-12-2026
 */
void gl_draw_textures_uninit(gl_draw_textures_t *textures);

/* The steps of a replay whose time is measured: the finding of what every item draws with,
which makes pictures, programs and textures and copies new pixels to the card; the copying of
the bytes that the draws read; the writing of their descriptor sets; and the recording of the
items, which makes the pipelines that are missing. 01-12-2026 */
enum gl_draw_step_t : int {
    GL_DRAW_STEP_PREPARE, GL_DRAW_STEP_BYTES, GL_DRAW_STEP_SETS, GL_DRAW_STEP_RECORD,
    GL_DRAW_STEP_COUNT
};

/**
 * gl_draw_counts_t counts what a replay recorded, and how long its steps took. 01-12-2026
 */
struct gl_draw_counts_t {
    int64_t frames = 0;         /* The frames of OpenGL it took. 01-12-2026 */
    int64_t passes = 0;         /* The render passes it began. 02-12-2026 */
    int64_t window_draws = 0;   /* The draws into the window. 01-12-2026 */
    int64_t texture_draws = 0;  /* The draws into other pictures. 01-12-2026 */
    int64_t clears = 0;
    /* The draws made with a shader program of the caller of OpenGL, which are among the
    draws above, and the draws that were passed over because the device reads no format
    that fits their vertices. 01-12-2026 */
    int64_t program_draws = 0;
    int64_t unread_formats = 0;
    /* The draws that were passed over because a block of theirs begins in its store where
    the device lets none begin, and the writes into stores that were recorded. 01-12-2026 */
    int64_t misplaced_blocks = 0;
    int64_t store_writes = 0;
    /* The makings of the smaller levels of a picture, and the copies of depth and stencil
    between pictures. 01-12-2026 */
    int64_t level_fills = 0;
    int64_t depth_copies = 0;
    /* The draws that were passed over because the program has a geometry stage and the
    device has none. 01-12-2026 */
    int64_t no_geometry_stage = 0;
    /* The times the picture of the scene of bar-like was put into a picture of OpenGL, and
    the times its ground alone was put into the pictures of a target. 02-12-2026 */
    int64_t scene_puts = 0;
    int64_t ground_puts = 0;
    /* The microseconds each step took, by gl_draw_step_t. 01-12-2026 */
    int64_t micros[GL_DRAW_STEP_COUNT] = {};
};

/**
 * gl_draw_t is the whole renderer of recorded OpenGL drawing: the stores, and the counts of
 * the last replay and of all of them. 01-12-2026
 */
struct gl_draw_t {
    gl_draw_targets_t targets;
    gl_draw_textures_t textures;
    gl_draw_buffers_t buffers;
    gl_draw_stores_t stores;
    gl_draw_programs_t programs;
    gl_draw_scene_t scene;
    gl_draw_window_t window;
    gl_draw_counts_t last;
    gl_draw_counts_t total;
    /* The widest line and the largest point the device draws; 1 where it draws no others.
    01-12-2026 */
    float max_line_width = 1;
    float max_point_size = 1;
};

/**
 * gl_draw_item_t is what the replay of one item draws with, found before anything is
 * recorded: the framebuffer of the pictures it draws into, their size, the kind of render
 * pass, the formats of the pictures of colour, whether the first of them keeps alpha,
 * whether it is the picture of OpenGL's window, and which of red, green and blue it keeps.
 * For a draw
 * there are also the program on the card, the descriptor set of the draw, the Vulkan
 * formats of its vertex attributes, and the textures of its samplers until they are written
 * into the set. 01-12-2026
 */
struct gl_draw_item_t {
    VkFramebuffer framebuffer = VK_NULL_HANDLE;
    VkExtent2D extent = {};
    uint8_t pass = GL_DRAW_PASS_COLOUR;
    /* How many pictures of colour it draws into; 0 for an item that draws into depth and
    stencil alone. 01-12-2026 */
    uint8_t colours = 0;
    /* The gl_frame_format_t each of them is kept in. 01-12-2026 */
    uint8_t colour_formats[GL_DRAW_MAX_COLOURS] = {};
    bool has_alpha = true;
    bool window = false;
    uint8_t colour_channels = 7;
    VkDescriptorSet set = VK_NULL_HANDLE;
    gl_draw_program_t *program = nullptr;
    std::vector<VkFormat> formats;
    std::vector<VkDescriptorImageInfo> images;
    /* True when the draw has no program here because a block of it begins in its store
    where the device lets none begin, and true when it has none because the program has a
    geometry stage and the device has not. 01-12-2026 */
    bool misplaced_block = false;
    bool no_geometry_stage = false;
};

/**
 * gl_draw_replay takes every frame OpenGL finished since the last call and records its items
 * into a command buffer, in the order OpenGL was asked for them, each into the pictures it
 * names; an item is so replayed once. The command buffer must be outside a render pass, and
 * every command buffer recorded by an earlier call must have finished on the card, because
 * pictures, textures and buffers may be made again. It leaves the line width of
 * the command buffer at 1. 01-12-2026
 *
 * @param draw   The renderer.
 * @param cbuff  The command buffer.
 *
 * @return What it recorded. It throws vku::except_t when Vulkan refuses something.
 */
gl_draw_counts_t gl_draw_replay(gl_draw_t *draw, VkCommandBuffer cbuff);

/**
 * gl_draw_item_rectangles sets the viewport and the scissor box of a command buffer to the
 * ones of an item. 01-12-2026
 *
 * @param extent  The size of the pictures the item draws into.
 *
 * @return False when the item can write nowhere, because its viewport or the part of its
 *         scissor box inside the pictures has no area; nothing is set then.
 */
bool gl_draw_item_rectangles(VkCommandBuffer cbuff, const gl_frame_item_t &item,
        VkExtent2D extent);

/**
 * gl_draw_item_record records one drawing item into a command buffer that is inside the
 * render pass of the item's pictures. 01-12-2026
 *
 * @param draw   The renderer.
 * @param cbuff  The command buffer.
 * @param item   The item; it must have a program on the card.
 * @param with   What the item draws with.
 */
void gl_draw_item_record(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item,
        const gl_draw_item_t &with);

/**
 * gl_draw_program_prepare finds what a draw draws with, as far as it can be found before
 * the bytes of the replay are on the card: the program, the formats of
 * the vertices and the textures of the samplers; and it tells the store of bytes which
 * versions the draw reads. A draw whose vertices the device reads no format for, one with a
 * block that begins in its store where the device lets none begin, and one whose program has
 * a geometry stage on a device without that stage, is left without a program, and is passed
 * over. 01-12-2026
 */
void gl_draw_program_prepare(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item,
        gl_draw_item_t *with);

/**
 * gl_draw_program_bind gives a prepared draw its descriptor set, once the bytes of the
 * replay are on the card. 01-12-2026
 */
void gl_draw_program_bind(gl_draw_t *draw, const gl_frame_item_t &item, gl_draw_item_t *with);

/**
 * gl_draw_program_record records the vertices of a draw, with the pipeline of a key, into
 * a command buffer that is inside the render pass of the item's pictures and has the item's
 * rectangles and its other dynamic state set. 01-12-2026
 *
 * @param key   The state.
 * @param tail  What the stages apply after the shaders.
 */
void gl_draw_program_record(gl_draw_t *draw, VkCommandBuffer cbuff,
        const gl_draw_pipeline_key_t &key, const gl_glsl_tail_t &tail,
        const gl_frame_item_t &item, const gl_draw_item_t &with);

/**
 * gl_draw_clear_record records one clearing item into a command buffer that is inside the
 * render pass of the item's pictures. 01-12-2026
 */
void gl_draw_clear_record(VkCommandBuffer cbuff, const gl_frame_item_t &item,
        const gl_draw_item_t &with);

/**
 * gl_draw_levels_record records the making of every smaller level of the picture of colour
 * of an item of the kind GL_FRAME_LEVELS, into a command buffer that is outside a render
 * pass. 01-12-2026
 */
void gl_draw_levels_record(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item);

/**
 * gl_draw_depth_copy_record records the copy of depth and stencil that an item of the kind
 * GL_FRAME_COPY_DEPTH asks for, into a command buffer that is outside a render pass.
 * 01-12-2026
 */
void gl_draw_depth_copy_record(gl_draw_t *draw, VkCommandBuffer cbuff,
        const gl_frame_item_t &item);

#endif
