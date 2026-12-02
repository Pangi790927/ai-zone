#ifndef GL_DRAW_TARGETS_H
#define GL_DRAW_TARGETS_H

/**
 * @file gl_draw_targets.h
 * This header is internal to the renderer of recorded OpenGL drawing, in src/gl_draw/. It
 * declares the images the replay makes, and the pictures that recorded items draw into: an
 * image on the card for every surface the OpenGL layer names, of colour or of depth and
 * stencil, which keeps its content from one frame to the next; the render passes the items
 * are replayed in; and the framebuffers that join a picture of colour with one of depth. The
 * composer of utils has no render pass but the swapchain's, and its images are single 2D
 * images of one level, so all of these are made with Vulkan directly. 01-12-2026
 */

#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

#include "bar_like_composer.h"
#include "gl_layer/gl_frame.h"

/**
 * gl_draw_check throws the error a call of Vulkan answered, as a vku::except_t, when it
 * answered one. 01-12-2026
 */
inline void gl_draw_check(VkResult result) {
    if (result != VK_SUCCESS)
        throw vku::except_t(result);
}

/* The format of a picture of colour and of pixels that keep four bytes for a pixel: the
numbers OpenGL wrote, with no conversion on the way in or out. 01-12-2026 */
const VkFormat GL_DRAW_COLOUR_FORMAT = VK_FORMAT_R8G8B8A8_UNORM;

/**
 * gl_draw_format answers the Vulkan format that stands for a format of the recorded frame.
 * 01-12-2026
 *
 * @param format  A gl_frame_format_t.
 */
VkFormat gl_draw_format(uint8_t format);

/**
 * gl_draw_formats_with answers the formats of the recorded frame that the device offers with
 * some features, one bit for each gl_frame_format_t. The bit of GL_FRAME_RGBA8 is always
 * set. 01-12-2026
 *
 * @param device    The device.
 * @param features  The features an image of the format must have with optimal tiling.
 */
uint32_t gl_draw_formats_with(VkPhysicalDevice device, VkFormatFeatureFlags features);

/**
 * gl_draw_narrow answers the first level of the pixels of a texture as four bytes for a
 * pixel, for a device that does not sample the format they are kept in: a number beyond 0
 * to 1 is cut off, a colour the format lacks is 0, an alpha it lacks is 255, and blocks are
 * unpacked. 01-12-2026
 *
 * @param pixels  Pixels in a format other than GL_FRAME_RGBA8.
 */
std::vector<uint8_t> gl_draw_narrow(const gl_frame_pixels_t &pixels);

/**
 * gl_draw_unblock answers the first level of pixels that are kept as blocks, unpacked to
 * four bytes for a pixel, all their images one after the other. 01-12-2026
 *
 * @param pixels  Pixels in a format of blocks.
 */
std::vector<uint8_t> gl_draw_unblock(const gl_frame_pixels_t &pixels);

/**
 * gl_draw_image_t is an image on the card that the replay made with Vulkan directly, with
 * its memory and the view through which a shader reads all of it: one 2D image, the six
 * faces of a cube, or the slices of a 3D image, each with its levels. 01-12-2026
 */
struct gl_draw_image_t {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkImageAspectFlags aspects = VK_IMAGE_ASPECT_COLOR_BIT;
    VkExtent2D extent = {};
    uint32_t layers = 1;  /* The faces of a cube or the slices of a 3D image. 01-12-2026 */
    uint32_t levels = 1;
    uint8_t shape = GL_FRAME_SHAPE_2D;  /* A gl_frame_shape_t. 01-12-2026 */
};

/**
 * gl_draw_image_need_t is what an image is made for: its shape, a gl_frame_shape_t, its
 * size, its faces or slices, whether it has every smaller level down to one pixel, or
 * instead a given number of levels when `given_levels` is not 0, its format, what it is
 * used as, and whether views of it may read its bytes as another format of the same size.
 * 01-12-2026
 */
struct gl_draw_image_need_t {
    uint8_t shape = GL_FRAME_SHAPE_2D;
    uint32_t width = 1, height = 1, layers = 1;
    bool smaller_levels = false;
    uint32_t given_levels = 0;
    VkFormat format = GL_DRAW_COLOUR_FORMAT;
    VkImageUsageFlags usage = 0;
    bool other_formats = false;
};

/**
 * gl_draw_image_make makes an image with its memory and its view. 01-12-2026
 *
 * @param dev   The device.
 * @param need  What the image is made for.
 * @param made  Where the image is written; it must be empty.
 *
 * It throws vku::except_t when Vulkan refuses something.
 */
void gl_draw_image_make(vc::ref_t<vku::device_t> dev, const gl_draw_image_need_t &need,
        gl_draw_image_t *made);

/**
 * gl_draw_image_fits answers whether an image is one that gl_draw_image_make would make for
 * a need, so that it can be used again. 01-12-2026
 */
bool gl_draw_image_fits(const gl_draw_image_t &image, const gl_draw_image_need_t &need);

/**
 * gl_draw_image_view makes another view of an image. 01-12-2026
 *
 * @param dev         The device.
 * @param image       The image.
 * @param aspects     The aspects the view shows, such as the depth alone.
 * @param components  What the view hands a shader as red, green, blue and alpha.
 * @param face        The one face or slice the view shows as a 2D image of one level, which
 *                    is what an item draws into; -1 for all of the image in its shape, with
 *                    all its levels.
 * @param level       The level a view of one face shows.
 *
 * @return The view. It throws vku::except_t when Vulkan refuses to make it.
 */
VkImageView gl_draw_image_view(VkDevice dev, const gl_draw_image_t &image,
        VkImageAspectFlags aspects, const VkComponentMapping &components, int face,
        uint32_t level = 0);

/**
 * gl_draw_image_layout records the change of the layout of some levels of an image, all its
 * faces, into a command buffer that is outside a render pass. 01-12-2026
 *
 * @param first_level, levels  The levels.
 * @param from, to             The layout they are in and the one they get; what the levels
 *                             hold is lost when `from` is VK_IMAGE_LAYOUT_UNDEFINED.
 */
void gl_draw_image_layout(VkCommandBuffer cbuff, const gl_draw_image_t &image,
        uint32_t first_level, uint32_t levels, VkImageLayout from, VkImageLayout to);

/**
 * gl_draw_image_fill_levels records the making of every smaller level of an image from the
 * level before it, into a command buffer that is outside a render pass. The whole image must
 * be in the layout a copy writes into, and is left in the layout `rest`. 01-12-2026
 */
void gl_draw_image_fill_levels(VkCommandBuffer cbuff, const gl_draw_image_t &image,
        VkImageLayout rest);

/**
 * gl_draw_image_copy_first records the copy of the first level of one image of colour into
 * the first level of another of the same size, shape and format, into a command buffer that
 * is outside a render pass. Both images must be in the layout shaders read from and are left
 * in it. 01-12-2026
 */
void gl_draw_image_copy_first(VkCommandBuffer cbuff, const gl_draw_image_t &from,
        const gl_draw_image_t &to);

/**
 * gl_draw_image_destroy destroys an image, its view and its memory, and leaves it empty. No
 * command buffer that uses it may still be running. 01-12-2026
 */
void gl_draw_image_destroy(VkDevice dev, gl_draw_image_t *image);

/**
 * gl_draw_channels_view answers a view of an image that hands a shader the channels a way
 * of sampling asks for: the image's own view when it asks for the four as they are, and
 * otherwise a view of its own, which is made the first time and kept. Of an image of depth
 * and stencil the view shows the depth alone, as red. 01-12-2026
 *
 * @param dev       The device.
 * @param image     The image.
 * @param sampling  The way of sampling.
 * @param views     The views of the image made here so far, by the channels they hand on.
 */
VkImageView gl_draw_channels_view(VkDevice dev, const gl_draw_image_t &image,
        const gl_frame_sampling_t &sampling, std::map<uint32_t, VkImageView> *views);

/**
 * gl_draw_channels_drop destroys the views gl_draw_channels_view made of one image. No
 * command buffer that uses them may still be running. 01-12-2026
 */
void gl_draw_channels_drop(VkDevice dev, std::map<uint32_t, VkImageView> *views);

/* The kinds of render pass an item is replayed in: into a picture of colour alone, into one
of colour and one of depth and stencil, or into one of colour and one of depth and stencil
whose depth shaders may sample, which rests in a layout that allows both. 01-12-2026 */
enum gl_draw_pass_t : uint8_t {
    GL_DRAW_PASS_COLOUR, GL_DRAW_PASS_DEPTH, GL_DRAW_PASS_SAMPLED_DEPTH, GL_DRAW_PASS_COUNT
};

/**
 * gl_draw_surface_t is the image on the card behind one surface of the OpenGL layer. Between
 * render passes a picture of colour rests in the layout shaders read from; one of depth and
 * stencil rests in the layout of an attachment, or, when shaders may sample its depth, in
 * the layout that allows every use. 01-12-2026
 */
struct gl_draw_surface_t {
    gl_draw_image_t image;
    /* The gl_frame_format_t a picture of colour is kept in: the one its surface names, or
    GL_FRAME_RGBA8 where the device does not offer that one. 01-12-2026 */
    uint8_t format = GL_FRAME_RGBA8;
    /* The views an item draws into, each of one face at one level, by the face and, eight
    bits higher, the level; a view is made the first time it is drawn into. 01-12-2026 */
    std::map<uint32_t, VkImageView> drawn_views;
    VkExtent2D extent = {};
    bool has_alpha = true;
    /* It expires when neither OpenGL nor a recorded item names the surface any more.
    01-12-2026 */
    std::weak_ptr<const gl_frame_surface_t> named;
    /* For a picture of colour, the framebuffers that begin with it, by what they join it
    with: the serial of the picture of depth, 0 for none, the face and the level that are
    drawn into, and the serials of the further pictures of colour. A picture of depth and
    stencil has the one framebuffer that draws into it alone here. 01-12-2026 */
    std::map<std::vector<uint64_t>, VkFramebuffer> framebuffers;
    /* The views that hand a shader other channels than the picture holds. 01-12-2026 */
    std::map<uint32_t, VkImageView> channel_views;
};

/* The most pictures of colour an item draws into at once. 01-12-2026 */
const uint32_t GL_DRAW_MAX_COLOURS = 8;

/**
 * gl_draw_targets_t holds the pictures by the serial of their surface, the formats of
 * pictures of colour that the device draws into, blends in, samples and makes smaller levels
 * of, one bit for each gl_frame_format_t, and the render passes, by their kind and the
 * formats of the pictures of colour they draw into; a pass is made the first time it is
 * asked for. 01-12-2026
 */
struct gl_draw_targets_t {
    vc::ref_t<vku::device_t> dev;
    VkFormat depth_format = VK_FORMAT_UNDEFINED;
    uint32_t drawn_formats = 0;
    std::map<std::vector<uint8_t>, VkRenderPass> passes;
    std::unordered_map<uint64_t, gl_draw_surface_t> by_serial;
    /* The images that were replaced by ones with smaller levels and that the command buffer
    of the replay under way still reads; they go when the next replay begins. 01-12-2026 */
    std::vector<gl_draw_image_t> retired;
};

/**
 * gl_draw_targets_init chooses the format of depth and stencil the device offers, and asks
 * it which formats of colour it draws into. 01-12-2026
 *
 * @param targets  The store; it must be empty.
 * @param dev      The device everything is made on.
 */
void gl_draw_targets_init(gl_draw_targets_t *targets, vc::ref_t<vku::device_t> dev);

/**
 * gl_draw_pass answers the render pass of a kind that draws into a number of pictures of
 * colour of some formats, and makes it the first time. A pass keeps what its pictures hold
 * when it begins. 01-12-2026
 *
 * @param kind     A gl_draw_pass_t.
 * @param formats  The gl_frame_format_t each picture of colour is kept in.
 * @param colours  How many pictures of colour, from 0, for a pass of depth and stencil
 *                 alone, to GL_DRAW_MAX_COLOURS.
 */
VkRenderPass gl_draw_pass(gl_draw_targets_t *targets, uint8_t kind, const uint8_t *formats,
        uint32_t colours);

/**
 * gl_draw_surface answers the picture of a surface, and makes it the first time the surface
 * is asked for. A new picture is cleared by commands recorded into the command buffer, which
 * must be outside a render pass: colour to see-through black, or to opaque black when the
 * surface has no alpha, and depth and stencil to the farthest depth and 0. 01-12-2026
 *
 * @param targets  The store.
 * @param cbuff    The command buffer of the frame.
 * @param surface  The surface an item names.
 *
 * @return The picture; it stays where it is until it is collected. It throws vku::except_t
 *         when Vulkan refuses something.
 */
gl_draw_surface_t *gl_draw_surface(gl_draw_targets_t *targets, VkCommandBuffer cbuff,
        const gl_frame_surface_p &surface);

/**
 * gl_draw_surface_find answers the picture of a surface when it was made already.
 * 01-12-2026
 *
 * @return The picture, or nullptr when no item drew into the surface yet.
 */
gl_draw_surface_t *gl_draw_surface_find(gl_draw_targets_t *targets,
        const gl_frame_surface_t &surface);

/**
 * gl_draw_surface_levels answers the picture of a surface of colour with every smaller level
 * down to one pixel. A picture that was made without them is made anew, and what its first
 * level held is copied over, by commands recorded into the command buffer, which must be
 * outside a render pass; a picture that is made here starts as gl_draw_surface makes it. It
 * is called before anything of the replay under way was found or recorded, because the
 * views and the framebuffers of the picture are made again. 01-12-2026
 */
gl_draw_surface_t *gl_draw_surface_levels(gl_draw_targets_t *targets, VkCommandBuffer cbuff,
        const gl_frame_surface_p &surface);

/**
 * gl_draw_pass_of answers the kind of render pass an item is replayed in, by the picture of
 * depth and stencil it draws into, which is null for none. 01-12-2026
 */
uint8_t gl_draw_pass_of(const gl_frame_surface_t *depth);

/**
 * gl_draw_depth_rest answers the layout the picture of a surface of depth and stencil rests
 * in between render passes. 01-12-2026
 */
VkImageLayout gl_draw_depth_rest(const gl_frame_surface_t &depth);

/**
 * gl_draw_framebuffer answers the framebuffer that joins the pictures an item draws into,
 * the face and the level of its first picture of colour, its further pictures of colour and
 * its picture of depth and stencil, and makes it the first time. 01-12-2026
 *
 * @param targets  The store.
 * @param item     The item; the pictures of all its surfaces must have been made.
 *
 * @return The framebuffer, for the render pass of the kind and the count that fit the item.
 */
VkFramebuffer gl_draw_framebuffer(gl_draw_targets_t *targets, const gl_frame_item_t &item);

/**
 * gl_draw_targets_collect lets go of the pictures whose surfaces nothing names any more, and
 * of the framebuffers that joined them. No command buffer that uses them may still be
 * running. 01-12-2026
 */
void gl_draw_targets_collect(gl_draw_targets_t *targets);

/**
 * gl_draw_targets_uninit destroys the pictures, the framebuffers and the render passes. No
 * command buffer that uses them may still be running. 01-12-2026
 */
void gl_draw_targets_uninit(gl_draw_targets_t *targets);

#endif
