#ifndef GL_DRAW_COVER_H
#define GL_DRAW_COVER_H

/**
 * @file gl_draw_cover.h
 * This header is internal to the renderer of recorded OpenGL drawing, in src/gl_draw/. It
 * declares the draws of the renderer that cover a rectangle with a picture instead of
 * replaying the vertices of an item: the one that puts the scene of bar-like into the
 * pictures of OpenGL where a recorded frame asks for it, the one that puts the ground of
 * bar-like alone into them, and the one that shows the picture of OpenGL's window in the
 * window of bar-like. It also declares the pictures the scene and the ground are drawn
 * into before they are put in, and what the draws share. 02-12-2026
 */

#include <map>
#include <vector>

#include "bar_like_composer.h"
#include "gl_draw/gl_draw_targets.h"
#include "gl_layer/gl_frame.h"

struct gl_draw_t;
struct gl_draw_item_t;
struct gl_draw_textures_t;

/**
 * gl_draw_cover_t is what a covering draw reads its pictures through: one descriptor set that
 * holds a number of pictures, each with a sampler, for the fragment shader, with the layout
 * of the set, the pool it comes from and the pipeline layout. 01-12-2026
 */
struct gl_draw_cover_t {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkDescriptorPool pool = VK_NULL_HANDLE;
    VkDescriptorSet set = VK_NULL_HANDLE;
};

/**
 * gl_draw_cover_make makes the descriptor set of a covering draw and its layouts. 02-12-2026
 *
 * @param dev         The device.
 * @param pictures    How many pictures the fragment shader reads; they take the bindings
 *                    from 0 on.
 * @param cover       Where everything is written; it must be empty.
 * @param push_bytes  How many bytes of push constants the fragment shader reads, which the
 *                    caller pushes before it records the draw; 0 for none.
 *
 * It throws vku::except_t when Vulkan refuses something.
 */
void gl_draw_cover_make(VkDevice dev, uint32_t pictures, gl_draw_cover_t *cover,
        uint32_t push_bytes = 0);

/**
 * gl_draw_cover_sampler answers the sampler a covering draw reads a picture with: it takes
 * the pixel nearest to the place, which is the pixel itself while the picture read and the
 * picture drawn into have one size, and it does not wrap. 01-12-2026
 *
 * @param textures  The store of the renderer's samplers.
 */
VkSampler gl_draw_cover_sampler(gl_draw_textures_t *textures);

/**
 * gl_draw_cover_show makes one binding of the descriptor set show a picture. No command
 * buffer that uses the set may still be running. 01-12-2026
 *
 * @param binding  The binding.
 * @param sampler  The sampler the picture is read with.
 * @param view     The view of the picture.
 * @param layout   The layout the picture is in while it is read.
 */
void gl_draw_cover_show(VkDevice dev, const gl_draw_cover_t &cover, uint32_t binding,
        VkSampler sampler, VkImageView view, VkImageLayout layout);

/**
 * gl_draw_cover_destroy destroys what gl_draw_cover_make made and leaves the part empty. No
 * command buffer that uses it may still be running. 01-12-2026
 */
void gl_draw_cover_destroy(VkDevice dev, gl_draw_cover_t *cover);

/**
 * gl_draw_cover_need_t is what the pipeline of a covering draw is made for: the render pass
 * it draws in and how many samples a pixel has there, its two shaders, its pipeline layout,
 * whether it writes the depth its fragment shader gives, how many pictures of colour the
 * pass draws into, and which of red, green, blue and alpha it writes in each. 02-12-2026
 */
struct gl_draw_cover_need_t {
    VkRenderPass pass = VK_NULL_HANDLE;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    VkShaderModule vert = VK_NULL_HANDLE;
    VkShaderModule frag = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    bool writes_depth = false;
    uint32_t colours = 1;
    VkColorComponentFlags colour_masks[GL_DRAW_MAX_COLOURS] = {};
};

/**
 * gl_draw_cover_pipeline makes the pipeline of a covering draw: one triangle without
 * vertices of its own, which the vertex shader lays over the whole viewport, drawn without
 * blending and without a test. The viewport and the scissor box are left for the command
 * buffer to set. 01-12-2026
 *
 * @return The pipeline. It throws vku::except_t when Vulkan refuses to make it.
 */
VkPipeline gl_draw_cover_pipeline(VkDevice dev, const gl_draw_cover_need_t &need);

/**
 * gl_draw_cover_record records a covering draw into a command buffer that is inside the
 * render pass of the pipeline and has its viewport and its scissor box set. 01-12-2026
 */
void gl_draw_cover_record(VkCommandBuffer cbuff, VkPipeline pipeline,
        const gl_draw_cover_t &cover);

/* The pictures bar-like's own renderer draws for the pictures of OpenGL: the whole scene;
the ground alone, in its colours; and the ground alone with the direction it faces in the
place of its colour. 02-12-2026 */
enum gl_draw_scene_part_t : int {
    GL_DRAW_SCENE_WHOLE, GL_DRAW_SCENE_GROUND, GL_DRAW_SCENE_NORMALS, GL_DRAW_SCENE_PARTS
};

/**
 * gl_draw_scene_picture_t is one picture bar-like's own renderer draws into: a pair of
 * images, colour and depth, with the framebuffer that joins them. The image of colour keeps
 * linear light as the bytes a screen shows, as the swapchain does; `values` reads those
 * bytes as they are. `drawn` is set once the picture was drawn into. 02-12-2026
 */
struct gl_draw_scene_picture_t {
    gl_draw_image_t colour;
    gl_draw_image_t depth;
    VkImageView values = VK_NULL_HANDLE;
    VkFramebuffer framebuffer = VK_NULL_HANDLE;
    bool drawn = false;
};

/**
 * gl_draw_scene_t holds the pictures of the scene of bar-like and of its ground, and what
 * puts them into the pictures of OpenGL. They are drawn by the pipelines the composer made
 * for the render pass of the swapchain, so each has the size, the formats and the one
 * sample a pixel that the swapchain has, and they share a render pass of their own that
 * those pipelines may draw in and that keeps what was drawn. The bytes of a picture of
 * colour are the values OpenGL would have written for the colour. 02-12-2026
 */
struct gl_draw_scene_t {
    vc::ref_t<vku::device_t> dev;
    vc::ref_t<vku::renderpass_t> rp;
    vc::ref_t<vku::shader_t> vert;
    vc::ref_t<vku::shader_t> frag;
    vc::ref_t<vku::shader_t> ground_frag;
    VkRenderPass pass = VK_NULL_HANDLE;
    gl_draw_scene_picture_t pictures[GL_DRAW_SCENE_PARTS];
    /* The gl_draw_scene_part_t whose render pass is open, or -1. 02-12-2026 */
    int open = -1;
    /* What the draw that puts the scene in reads, the colour and the depth of the whole
    scene, and what the draw that puts the ground in reads: the colour, the directions and
    the depth of the ground. 02-12-2026 */
    gl_draw_cover_t cover;
    gl_draw_cover_t ground_cover;
    /* The pipelines that put the scene in, by the kind of render pass, the format of the
    picture of colour that is drawn into and the channels of it that are written; and the
    ones that put the ground in, by the kind of render pass and the format and the written
    channels of every picture of colour. 02-12-2026 */
    std::map<uint32_t, VkPipeline> pipelines;
    std::map<std::vector<uint8_t>, VkPipeline> ground_pipelines;
};

/**
 * gl_draw_ground_push_t is what the fragment shader of the draw that puts the ground in is
 * told through its push constants: the four numbers of each picture of colour, and what
 * each picture takes, a gl_frame_ground_part_t in four bits for each, the first picture in
 * the lowest four. 02-12-2026
 */
struct gl_draw_ground_push_t {
    float values[GL_FRAME_GROUND_PICTURES][4];
    uint32_t parts;
};

/**
 * gl_draw_scene_push_t is what the fragment shader of the draw that puts the scene in is
 * told through its push constants: the matrix that takes a pixel back to its place before
 * the eye, the colour of the fog with a fourth number that is 1 when there is a fog and 0
 * when there is none, and the two distances between which the fog thickens. 02-12-2026
 */
struct gl_draw_scene_push_t {
    float to_eye[16];
    float fog_colour[4];
    float fog_range[4];
};

/**
 * gl_draw_scene_init prepares the part of the renderer that takes the scene and the ground
 * in. The pictures themselves are made by the first gl_draw_scene_begin. 02-12-2026
 *
 * @param scene        The part; it must be empty.
 * @param dev          The device everything is made on.
 * @param rp           The render pass of the swapchain, whose size and formats the pictures
 *                     follow.
 * @param vert         The vertex shader of a draw that covers a picture.
 * @param frag         The fragment shader that puts the scene into another picture.
 * @param ground_frag  The fragment shader that puts the ground into other pictures.
 *
 * It throws vku::except_t when Vulkan refuses something.
 */
void gl_draw_scene_init(gl_draw_scene_t *scene, vc::ref_t<vku::device_t> dev,
        vc::ref_t<vku::renderpass_t> rp, vc::ref_t<vku::shader_t> vert,
        vc::ref_t<vku::shader_t> frag, vc::ref_t<vku::shader_t> ground_frag);

/**
 * gl_draw_scene_begin begins the render pass of one of the pictures, cleared to a colour
 * and to the farthest depth, in a command buffer that is outside a render pass. The caller
 * draws with the pipelines of the swapchain's render pass and then calls gl_draw_scene_end.
 * The pictures are made again when the swapchain has another size or other formats than
 * they have, so no command buffer that used them may still be running. 02-12-2026
 *
 * @param draw    The renderer.
 * @param cbuff   The command buffer.
 * @param part    The picture, a gl_draw_scene_part_t below GL_DRAW_SCENE_PARTS.
 * @param colour  The red, green and blue the picture is cleared to, as linear light.
 *
 * It throws vku::except_t when Vulkan refuses something or the swapchain has more than one
 * sample a pixel.
 */
void gl_draw_scene_begin(gl_draw_t *draw, VkCommandBuffer cbuff, int part,
        const float colour[3]);

/**
 * gl_draw_scene_end ends the render pass gl_draw_scene_begin began and makes the picture
 * ready to be put into other pictures. 02-12-2026
 */
void gl_draw_scene_end(gl_draw_t *draw, VkCommandBuffer cbuff);

/**
 * gl_draw_scene_record records the putting of the picture of the scene into the pictures of
 * an item of the kind GL_FRAME_SCENE, into a command buffer that is inside the render pass of
 * those pictures. The scene's rows run from the top of the screen down and the pictures of
 * OpenGL keep OpenGL's lowest row first, so the scene is turned over on its way in. Nothing
 * is recorded before the scene was drawn once. 01-12-2026
 *
 * @param draw   The renderer.
 * @param cbuff  The command buffer.
 * @param item   The item.
 * @param with   What the item draws with.
 */
void gl_draw_scene_record(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item,
        const gl_draw_item_t &with);

/**
 * gl_draw_ground_record records the putting of the ground into the pictures of an item of
 * the kind GL_FRAME_GROUND, into a command buffer that is inside the render pass of those
 * pictures. Where the picture of the ground holds ground, every picture of colour of the
 * item gets what the item names for it and the picture of depth gets the depth of the
 * ground; the pictures are turned over on their way in, as the scene is. Nothing is recorded
 * before the two pictures of the ground were drawn once. 02-12-2026
 *
 * @param draw   The renderer.
 * @param cbuff  The command buffer.
 * @param item   The item.
 * @param with   What the item draws with.
 */
void gl_draw_ground_record(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item,
        const gl_draw_item_t &with);

/**
 * gl_draw_scene_uninit destroys the pictures and what puts them in, and leaves the part
 * empty. No command buffer that uses it may still be running. 02-12-2026
 */
void gl_draw_scene_uninit(gl_draw_scene_t *scene);

/**
 * gl_draw_window_t shows the picture of OpenGL's window in the window of bar-like: the
 * pipeline that does it, made for the render pass of the swapchain, the descriptor set
 * through which its fragment shader reads the picture, and the surface it shows. 01-12-2026
 */
struct gl_draw_window_t {
    vc::ref_t<vku::device_t> dev;
    vc::ref_t<vku::renderpass_t> rp;
    vc::ref_t<vku::shader_t> vert;
    vc::ref_t<vku::shader_t> frag;
    gl_draw_cover_t cover;
    /* The serial of the surface whose picture the set shows; 0 before the first.
    01-12-2026 */
    uint64_t set_shows = 0;
    VkPipeline pipeline = VK_NULL_HANDLE;
    /* The render pass the pipeline was made for; the swapchain's rebuilding makes another
    one. 01-12-2026 */
    VkRenderPass made_for = VK_NULL_HANDLE;
    /* The colour of the window as the last replayed frame left it; null before the first.
    01-12-2026 */
    gl_frame_surface_p shown;
};

/**
 * gl_draw_window_init makes what the showing needs beside its pipeline. 01-12-2026
 *
 * @param window     The part of the renderer that shows the window; it must be empty.
 * @param dev        The device everything is made on.
 * @param rp         The render pass of the swapchain.
 * @param vert, frag The two shaders that show the picture.
 *
 * It throws vku::except_t when Vulkan refuses something.
 */
void gl_draw_window_init(gl_draw_window_t *window, vc::ref_t<vku::device_t> dev,
        vc::ref_t<vku::renderpass_t> rp, vc::ref_t<vku::shader_t> vert,
        vc::ref_t<vku::shader_t> frag);

/**
 * gl_draw_window_record records the one draw that shows the picture of OpenGL's window over
 * all of the picture of the swapchain, whose render pass the command buffer must be inside
 * of: every pixel gets the colour OpenGL's window holds there, opaque. It draws nothing
 * before OpenGL finished a frame. It leaves the viewport and the scissor box of the command
 * buffer at the whole picture. 01-12-2026
 *
 * @return True when the picture was shown.
 */
bool gl_draw_window_record(gl_draw_t *draw, VkCommandBuffer cbuff);

/**
 * gl_draw_window_uninit destroys what the showing made and leaves the part empty. No command
 * buffer that uses it may still be running. 01-12-2026
 */
void gl_draw_window_uninit(gl_draw_window_t *window);

#endif
