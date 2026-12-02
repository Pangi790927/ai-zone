/**
 * @file gl_draw_targets.cpp
 * This file keeps the pictures that recorded OpenGL drawing goes into. The OpenGL layer names
 * a surface for the window and for every texture or renderbuffer that is drawn into; here
 * each surface gets an image on the card, which is made when the first item names it, holds
 * what was drawn across frames, and is let go when nothing names the surface any more. A
 * picture of colour gets its smaller levels the first time an item needs them. A
 * render pass loads what its pictures hold, and takes the picture of colour from the layout
 * shaders read it in and returns it there, so that a picture can be drawn into in one pass
 * and sampled in the next without a step between. A picture of depth whose depth shaders
 * may sample stays in the one layout that allows drawing into it and sampling it, for the
 * same reason. 01-12-2026
 */

#include <algorithm>

#include "gl_draw/gl_draw_targets.h"

namespace {

const VkComponentMapping AS_THEY_ARE = {VK_COMPONENT_SWIZZLE_IDENTITY,
        VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
        VK_COMPONENT_SWIZZLE_IDENTITY};

/* The layouts a picture of depth and stencil rests in, by the kind of render pass it is
drawn into in; the first kind has none. 01-12-2026 */
const VkImageLayout DEPTH_RESTS[GL_DRAW_PASS_COUNT] = {VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL};

/* Answers the first format of depth with eight bits of stencil that the device can draw
into. The one that keeps depth as a float of 32 bits comes first: the scene of bar-like
keeps its depth so, and that depth is put into the pictures of OpenGL as it is. 01-12-2026 */
VkFormat choose_depth_format(VkPhysicalDevice device) {
    for (VkFormat format : {VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT}) {
        VkFormatProperties properties;
        vkGetPhysicalDeviceFormatProperties(device, format, &properties);
        if (properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)
            return format;
    }
    throw vku::except_t("The device has no format of depth with stencil to draw into");
}

/* Describes an attachment that keeps its content through the pass and rests in one layout
before and after it. 01-12-2026 */
VkAttachmentDescription kept_attachment(VkFormat format, VkImageLayout rest) {
    VkAttachmentDescription attachment{};
    attachment.format = format;
    attachment.samples = VK_SAMPLE_COUNT_1_BIT;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachment.initialLayout = rest;
    attachment.finalLayout = rest;
    return attachment;
}

/* The pass waits for whatever read or drew its pictures before it, and what reads or draws
them after it waits for the pass. 01-12-2026 */
void fill_dependencies(VkSubpassDependency dependencies[2]) {
    const VkPipelineStageFlags drawing = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
            | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT
            | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    const VkAccessFlags written = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT
            | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT
            | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT
            | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    const VkPipelineStageFlags outside = drawing | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
            | VK_PIPELINE_STAGE_TRANSFER_BIT;
    const VkAccessFlags touched = written | VK_ACCESS_SHADER_READ_BIT
            | VK_ACCESS_TRANSFER_WRITE_BIT;
    dependencies[0] = {VK_SUBPASS_EXTERNAL, 0, outside, drawing, touched, written, 0};
    dependencies[1] = {0, VK_SUBPASS_EXTERNAL, drawing, outside, written, touched, 0};
}

/* Makes the render pass of a kind for a number of pictures of colour of some formats; the
picture of depth and stencil, when the kind has one, comes after them. 01-12-2026 */
VkRenderPass make_pass(const gl_draw_targets_t &targets, uint8_t kind, const uint8_t *formats,
        uint32_t colours) {
    const bool with_depth = kind != GL_DRAW_PASS_COLOUR;
    std::vector<VkAttachmentDescription> attachments;
    std::vector<VkAttachmentReference> drawn;
    for (uint32_t i = 0; i < colours; i++) {
        attachments.push_back(kept_attachment(gl_draw_format(formats[i]),
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
        drawn.push_back({i, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL});
    }
    if (with_depth)
        attachments.push_back(kept_attachment(targets.depth_format, DEPTH_RESTS[kind]));
    const VkAttachmentReference depth = {colours, DEPTH_RESTS[kind]};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = colours;
    subpass.pColorAttachments = drawn.data();
    subpass.pDepthStencilAttachment = with_depth ? &depth : nullptr;
    VkSubpassDependency dependencies[2];
    fill_dependencies(dependencies);

    VkRenderPassCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    info.attachmentCount = (uint32_t)attachments.size();
    info.pAttachments = attachments.data();
    info.subpassCount = 1;
    info.pSubpasses = &subpass;
    info.dependencyCount = 2;
    info.pDependencies = dependencies;
    VkRenderPass pass = VK_NULL_HANDLE;
    gl_draw_check(vkCreateRenderPass(targets.dev->vk_dev, &info, nullptr, &pass));
    return pass;
}

/* Records the clearing of a new picture, all its levels, and brings it to the layout it
rests in. 01-12-2026 */
void clear_new(VkCommandBuffer cbuff, const gl_draw_surface_t &made,
        const gl_frame_surface_t &surface) {
    const gl_draw_image_t &image = made.image;
    const VkImageSubresourceRange range = {image.aspects, 0, image.levels, 0, image.layers};
    const VkImageLayout cleared = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    gl_draw_image_layout(cbuff, image, 0, image.levels, VK_IMAGE_LAYOUT_UNDEFINED, cleared);
    if (surface.depth_stencil) {
        const VkClearDepthStencilValue farthest = {1.0f, 0};
        vkCmdClearDepthStencilImage(cbuff, image.image, cleared, &farthest, 1, &range);
    }
    else {
        const VkClearColorValue black = {{0.0f, 0.0f, 0.0f, made.has_alpha ? 0.0f : 1.0f}};
        vkCmdClearColorImage(cbuff, image.image, cleared, &black, 1, &range);
    }
    gl_draw_image_layout(cbuff, image, 0, image.levels, cleared, surface.depth_stencil
            ? DEPTH_RESTS[gl_draw_pass_of(&surface)] : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

/* Makes the image of a surface, with or without smaller levels. A picture of colour gets
the format its surface names when the device draws into it. 01-12-2026 */
void make_image(const gl_draw_targets_t &targets, const gl_frame_surface_t &surface,
        bool smaller_levels, gl_draw_surface_t *made) {
    gl_draw_image_need_t need;
    need.shape = surface.shape;
    need.width = (uint32_t)surface.width;
    need.height = (uint32_t)surface.height;
    need.layers = surface.shape == GL_FRAME_SHAPE_CUBE ? 6 : 1;
    need.smaller_levels = smaller_levels;
    made->format = !surface.depth_stencil && (targets.drawn_formats & (1u << surface.format))
            ? surface.format : (uint8_t)GL_FRAME_RGBA8;
    need.format = surface.depth_stencil ? targets.depth_format : gl_draw_format(made->format);
    need.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    if (surface.depth_stencil)
        need.usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT
                | (surface.sampled_depth ? VK_IMAGE_USAGE_SAMPLED_BIT : 0);
    else
        need.usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    made->extent = {need.width, need.height};
    made->has_alpha = surface.has_alpha;
    gl_draw_image_make(targets.dev, need, &made->image);
}

/* Answers the view through which an item draws into one face of a picture at one level, and
makes it the first time. A 2D picture of one level is drawn into through the view of its
image. 01-12-2026 */
VkImageView drawn_view(const gl_draw_targets_t &targets, gl_draw_surface_t *picture,
        uint32_t face, uint32_t level) {
    if (picture->image.levels == 1 && picture->image.layers == 1)
        return picture->image.view;
    VkImageView &view = picture->drawn_views[face | level << 8];
    if (view == VK_NULL_HANDLE)
        view = gl_draw_image_view(targets.dev->vk_dev, picture->image, picture->image.aspects,
                AS_THEY_ARE, (int)face, level);
    return view;
}

/* Destroys the views and the framebuffers that were made of the image of a picture, and
leaves the image. 01-12-2026 */
void destroy_views(VkDevice dev, gl_draw_surface_t *picture) {
    for (const auto &[joined, framebuffer] : picture->framebuffers)
        vkDestroyFramebuffer(dev, framebuffer, nullptr);
    picture->framebuffers.clear();
    gl_draw_channels_drop(dev, &picture->channel_views);
    for (const auto &[place, view] : picture->drawn_views)
        vkDestroyImageView(dev, view, nullptr);
    picture->drawn_views.clear();
}

/* Destroys everything of a picture. 01-12-2026 */
void destroy_picture(VkDevice dev, gl_draw_surface_t *picture) {
    destroy_views(dev, picture);
    gl_draw_image_destroy(dev, &picture->image);
}

/* Destroys the framebuffers that join any picture of colour with one picture, of depth or
of colour, which is about to be let go. The face in the key of a framebuffer is no serial,
and the framebuffer of a picture of depth alone has a key of one number. 01-12-2026 */
void forget_joined(gl_draw_targets_t *targets, uint64_t gone) {
    for (auto &[serial, colour] : targets->by_serial) {
        std::erase_if(colour.framebuffers, [&](const auto &joined) {
            const std::vector<uint64_t> &with = joined.first;
            if (with.size() < 2 || (with[0] != gone
                    && std::find(with.begin() + 2, with.end(), gone) == with.end()))
                return false;
            vkDestroyFramebuffer(targets->dev->vk_dev, joined.second, nullptr);
            return true;
        });
    }
}

} // namespace

void gl_draw_targets_init(gl_draw_targets_t *targets, vc::ref_t<vku::device_t> dev) {
    targets->dev = dev;
    targets->depth_format = choose_depth_format(dev->vk_phy_dev);
    targets->drawn_formats = gl_draw_formats_with(dev->vk_phy_dev,
            VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT
            | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT
            | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_BLIT_SRC_BIT
            | VK_FORMAT_FEATURE_BLIT_DST_BIT);
}

VkRenderPass gl_draw_pass(gl_draw_targets_t *targets, uint8_t kind, const uint8_t *formats,
        uint32_t colours) {
    std::vector<uint8_t> key = {kind};
    key.insert(key.end(), formats, formats + colours);
    VkRenderPass &pass = targets->passes[key];
    if (pass == VK_NULL_HANDLE)
        pass = make_pass(*targets, kind, formats, colours);
    return pass;
}

gl_draw_surface_t *gl_draw_surface(gl_draw_targets_t *targets, VkCommandBuffer cbuff,
        const gl_frame_surface_p &surface) {
    gl_draw_surface_t *made = &targets->by_serial[surface->serial];
    if (made->image.image != VK_NULL_HANDLE)
        return made;
    made->named = surface;
    make_image(*targets, *surface, false, made);
    clear_new(cbuff, *made, *surface);
    return made;
}

gl_draw_surface_t *gl_draw_surface_levels(gl_draw_targets_t *targets, VkCommandBuffer cbuff,
        const gl_frame_surface_p &surface) {
    gl_draw_surface_t *picture = &targets->by_serial[surface->serial];
    const bool made_before = picture->image.image != VK_NULL_HANDLE;
    if (surface->depth_stencil || (made_before && picture->image.levels > 1))
        return made_before ? picture : gl_draw_surface(targets, cbuff, surface);
    const gl_draw_image_t old = picture->image;
    if (made_before) {
        forget_joined(targets, surface->serial);
        destroy_views(targets->dev->vk_dev, picture);
        picture->image = gl_draw_image_t();
    }
    picture->named = surface;
    make_image(*targets, *surface, true, picture);
    clear_new(cbuff, *picture, *surface);
    if (made_before) {
        gl_draw_image_copy_first(cbuff, old, picture->image);
        targets->retired.push_back(old);
    }
    return picture;
}

gl_draw_surface_t *gl_draw_surface_find(gl_draw_targets_t *targets,
        const gl_frame_surface_t &surface) {
    const auto found = targets->by_serial.find(surface.serial);
    return found == targets->by_serial.end() ? nullptr : &found->second;
}

VkImageLayout gl_draw_depth_rest(const gl_frame_surface_t &depth) {
    return DEPTH_RESTS[gl_draw_pass_of(&depth)];
}

uint8_t gl_draw_pass_of(const gl_frame_surface_t *depth) {
    if (!depth)
        return GL_DRAW_PASS_COLOUR;
    return depth->sampled_depth ? GL_DRAW_PASS_SAMPLED_DEPTH : GL_DRAW_PASS_DEPTH;
}

/* Answers the framebuffer of a picture of depth and stencil alone, which is kept with that
picture. 01-12-2026 */
VkFramebuffer depth_framebuffer(gl_draw_targets_t *targets, const gl_frame_surface_t &depth) {
    gl_draw_surface_t &picture = targets->by_serial.at(depth.serial);
    VkFramebuffer &framebuffer = picture.framebuffers[{0}];
    if (framebuffer != VK_NULL_HANDLE)
        return framebuffer;
    VkFramebufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    info.renderPass = gl_draw_pass(targets, gl_draw_pass_of(&depth), nullptr, 0);
    info.attachmentCount = 1;
    info.pAttachments = &picture.image.view;
    info.width = picture.extent.width;
    info.height = picture.extent.height;
    info.layers = 1;
    gl_draw_check(vkCreateFramebuffer(targets->dev->vk_dev, &info, nullptr, &framebuffer));
    return framebuffer;
}

VkFramebuffer gl_draw_framebuffer(gl_draw_targets_t *targets, const gl_frame_item_t &item) {
    if (!item.colour)
        return depth_framebuffer(targets, *item.depth);
    gl_draw_surface_t &picture = targets->by_serial.at(item.colour->serial);
    const uint32_t level = std::min<uint32_t>(item.level, picture.image.levels - 1);
    std::vector<uint64_t> joined = {item.depth ? item.depth->serial : 0,
            item.face | (uint64_t)level << 8};
    std::vector<VkImageView> views = {drawn_view(*targets, &picture, item.face, level)};
    std::vector<uint8_t> formats = {picture.format};
    for (const gl_frame_surface_p &more : item.more_colours) {
        gl_draw_surface_t &further = targets->by_serial.at(more->serial);
        joined.push_back(more->serial);
        views.push_back(drawn_view(*targets, &further, 0, 0));
        formats.push_back(further.format);
    }
    VkFramebuffer &framebuffer = picture.framebuffers[joined];
    if (framebuffer != VK_NULL_HANDLE)
        return framebuffer;
    if (item.depth)
        views.push_back(targets->by_serial.at(item.depth->serial).image.view);
    VkFramebufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    info.renderPass = gl_draw_pass(targets, gl_draw_pass_of(item.depth.get()), formats.data(),
            (uint32_t)formats.size());
    info.attachmentCount = (uint32_t)views.size();
    info.pAttachments = views.data();
    info.width = std::max(1u, picture.extent.width >> level);
    info.height = std::max(1u, picture.extent.height >> level);
    info.layers = 1;
    gl_draw_check(vkCreateFramebuffer(targets->dev->vk_dev, &info, nullptr, &framebuffer));
    return framebuffer;
}

void gl_draw_targets_collect(gl_draw_targets_t *targets) {
    for (gl_draw_image_t &image : targets->retired)
        gl_draw_image_destroy(targets->dev->vk_dev, &image);
    targets->retired.clear();
    for (auto entry = targets->by_serial.begin(); entry != targets->by_serial.end();) {
        if (!entry->second.named.expired()) {
            ++entry;
            continue;
        }
        forget_joined(targets, entry->first);
        destroy_picture(targets->dev->vk_dev, &entry->second);
        entry = targets->by_serial.erase(entry);
    }
}

void gl_draw_targets_uninit(gl_draw_targets_t *targets) {
    if (!targets->dev)
        return;
    const VkDevice dev = targets->dev->vk_dev;
    for (auto &[serial, picture] : targets->by_serial)
        destroy_picture(dev, &picture);
    for (gl_draw_image_t &image : targets->retired)
        gl_draw_image_destroy(dev, &image);
    for (const auto &[key, pass] : targets->passes)
        vkDestroyRenderPass(dev, pass, nullptr);
    *targets = gl_draw_targets_t();
}
