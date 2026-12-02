/**
 * @file gl_draw_scene.cpp
 * This file takes the scene of bar-like into the pictures of OpenGL. The scene is not drawn
 * through OpenGL: bar-like's own renderer draws it, with the pipelines the composer made for
 * the render pass of the swapchain. So the file keeps pictures of colour and depth for that
 * renderer to draw into, one for the whole scene and two for the ground alone, with a render
 * pass of their own that differs from the swapchain's only in what those pipelines do not
 * ask of a render pass: it keeps what was drawn, and it leaves its pictures in the layouts
 * they were drawn in. Where a recorded frame names the place of the scene, one covering
 * draw writes the picture of the whole scene into the pictures of OpenGL: the bytes of the
 * colour as they are, which are the values a screen shows and so the values OpenGL would
 * have written, and the depth as it is; a frame may ask for the colour to be faded by a fog
 * on its way in. The ground alone is put in by gl_draw_ground.cpp. 02-12-2026
 */

#include <algorithm>
#include <vector>

#include "gl_draw/gl_draw_parts.h"

namespace {

/* The layouts the two images of a picture are drawn in, and the ones they rest in once
the picture is drawn, in which a covering draw reads them. 01-12-2026 */
const VkImageLayout COLOUR_DRAWN = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
const VkImageLayout DEPTH_DRAWN = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
const VkImageLayout COLOUR_REST = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
const VkImageLayout DEPTH_REST = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

/* Answers the format through which the bytes of a format of colour are read as they are: a
format that keeps linear light as the bytes a screen shows has a twin that hands out those
bytes, and every other format is its own. 01-12-2026 */
VkFormat values_format(VkFormat format) {
    switch (format) {
        case VK_FORMAT_B8G8R8A8_SRGB: return VK_FORMAT_B8G8R8A8_UNORM;
        case VK_FORMAT_R8G8B8A8_SRGB: return VK_FORMAT_R8G8B8A8_UNORM;
        default: return format;
    }
}

/* Makes the render pass of the pictures. A pipeline may draw in another render pass than the
one it was made for when the two are the same but for what they load and store and the
layouts their pictures begin and end in, so the pass is described by what utils describes the
swapchain's with, and only those are changed: both pictures keep what was drawn, and stay in
the layouts they were drawn in. 01-12-2026 */
void make_pass(gl_draw_scene_t *scene) {
    std::vector<VkAttachmentDescription> attachments =
            vku::rpass_attachments(scene->rp->m_swapchain);
    attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachments[0].finalLayout = COLOUR_DRAWN;
    attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachments[1].finalLayout = DEPTH_DRAWN;
    const VkAttachmentReference drawn = {0, COLOUR_DRAWN};
    const VkAttachmentReference tested = {1, DEPTH_DRAWN};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &drawn;
    subpass.pDepthStencilAttachment = &tested;
    const VkSubpassDependency dependency = vku::rpass_dependency(false);

    VkRenderPassCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    info.attachmentCount = (uint32_t)attachments.size();
    info.pAttachments = attachments.data();
    info.subpassCount = 1;
    info.pSubpasses = &subpass;
    info.dependencyCount = 1;
    info.pDependencies = &dependency;
    gl_draw_check(vkCreateRenderPass(scene->dev->vk_dev, &info, nullptr, &scene->pass));
}

/* Makes one image of a picture, which is drawn into and then read by a shader.
01-12-2026 */
void make_image(gl_draw_scene_t *scene, VkExtent2D extent, VkFormat format,
        VkImageUsageFlags drawn_as, gl_draw_image_t *made) {
    gl_draw_image_need_t need;
    need.width = extent.width;
    need.height = extent.height;
    need.format = format;
    need.usage = drawn_as | VK_IMAGE_USAGE_SAMPLED_BIT;
    need.other_formats = values_format(format) != format;
    gl_draw_image_make(scene->dev, need, made);
}

/* Makes the view that reads the bytes of the image of colour of a picture as they are.
01-12-2026 */
void make_values_view(gl_draw_scene_t *scene, gl_draw_scene_picture_t *picture) {
    VkImageViewCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    info.image = picture->colour.image;
    info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    info.format = values_format(picture->colour.format);
    info.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    gl_draw_check(vkCreateImageView(scene->dev->vk_dev, &info, nullptr, &picture->values));
}

void make_framebuffer(gl_draw_scene_t *scene, VkExtent2D extent,
        gl_draw_scene_picture_t *picture) {
    const VkImageView views[2] = {picture->colour.view, picture->depth.view};
    VkFramebufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    info.renderPass = scene->pass;
    info.attachmentCount = 2;
    info.pAttachments = views;
    info.width = extent.width;
    info.height = extent.height;
    info.layers = 1;
    gl_draw_check(vkCreateFramebuffer(scene->dev->vk_dev, &info, nullptr,
            &picture->framebuffer));
}

/* Makes one picture for a size and the formats of the swapchain. 02-12-2026 */
void make_picture(gl_draw_scene_t *scene, VkExtent2D extent, VkFormat colour, VkFormat depth,
        gl_draw_scene_picture_t *picture) {
    make_image(scene, extent, colour, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, &picture->colour);
    make_image(scene, extent, depth, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            &picture->depth);
    make_values_view(scene, picture);
    make_framebuffer(scene, extent, picture);
}

/* Destroys the pictures and their render pass, and leaves the rest of the part.
02-12-2026 */
void drop_pictures(gl_draw_scene_t *scene) {
    const VkDevice dev = scene->dev->vk_dev;
    if (scene->pass == VK_NULL_HANDLE)
        return;
    for (gl_draw_scene_picture_t &picture : scene->pictures) {
        vkDestroyFramebuffer(dev, picture.framebuffer, nullptr);
        vkDestroyImageView(dev, picture.values, nullptr);
        gl_draw_image_destroy(dev, &picture.colour);
        gl_draw_image_destroy(dev, &picture.depth);
        picture = gl_draw_scene_picture_t();
    }
    vkDestroyRenderPass(dev, scene->pass, nullptr);
    scene->pass = VK_NULL_HANDLE;
}

/* Lets the two covering draws read the pictures: the one of the scene its colour and its
depth, and the one of the ground the colour, the directions and the depth of the ground.
02-12-2026 */
void show_pictures(gl_draw_t *draw) {
    const gl_draw_scene_t &scene = draw->scene;
    const VkDevice dev = scene.dev->vk_dev;
    const VkSampler sampler = gl_draw_cover_sampler(&draw->textures);
    const gl_draw_scene_picture_t &whole = scene.pictures[GL_DRAW_SCENE_WHOLE];
    const gl_draw_scene_picture_t &ground = scene.pictures[GL_DRAW_SCENE_GROUND];
    const gl_draw_scene_picture_t &normals = scene.pictures[GL_DRAW_SCENE_NORMALS];
    gl_draw_cover_show(dev, scene.cover, 0, sampler, whole.values, COLOUR_REST);
    gl_draw_cover_show(dev, scene.cover, 1, sampler, whole.depth.view, DEPTH_REST);
    gl_draw_cover_show(dev, scene.ground_cover, 0, sampler, ground.values, COLOUR_REST);
    gl_draw_cover_show(dev, scene.ground_cover, 1, sampler, normals.values, COLOUR_REST);
    gl_draw_cover_show(dev, scene.ground_cover, 2, sampler, ground.depth.view, DEPTH_REST);
}

/* Makes the pictures for the size and the formats the swapchain has now, when there are
none that fit, and lets the covering draws read them. 02-12-2026 */
void ensure_pictures(gl_draw_t *draw) {
    gl_draw_scene_t *scene = &draw->scene;
    const vku::swapchain_t &swapchain = *scene->rp->m_swapchain;
    const VkExtent2D extent = swapchain.vk_extent;
    const VkFormat colour = swapchain.vk_surf_fmt.format;
    const VkFormat depth = swapchain.m_depth_view->m_image->m_format;
    const gl_draw_scene_picture_t &first = scene->pictures[0];
    const bool fits = scene->pass != VK_NULL_HANDLE && first.colour.format == colour
            && first.depth.format == depth && first.colour.extent.width == extent.width
            && first.colour.extent.height == extent.height;
    if (fits)
        return;
    if (scene->rp->vk_samples != VK_SAMPLE_COUNT_1_BIT)
        throw vku::except_t("The pictures of the scene are made for a swapchain of one "
                "sample a pixel");
    drop_pictures(scene);
    make_pass(scene);
    for (gl_draw_scene_picture_t &picture : scene->pictures)
        make_picture(scene, extent, colour, depth, &picture);
    show_pictures(draw);
}

/* Answers the pipeline that puts the scene into the pictures of an item, and makes it the
first time. It writes the channels the picture of colour keeps, and the depth when the item
has a picture of depth. 01-12-2026 */
VkPipeline pipeline_of(gl_draw_t *draw, const gl_draw_item_t &with) {
    gl_draw_scene_t *scene = &draw->scene;
    const uint32_t mask = with.colour_channels | (with.has_alpha ? 8u : 0u);
    VkPipeline &pipeline = scene->pipelines[with.pass | with.colour_formats[0] << 8
            | mask << 16];
    if (pipeline != VK_NULL_HANDLE)
        return pipeline;
    gl_draw_cover_need_t need;
    need.pass = gl_draw_pass(&draw->targets, with.pass, with.colour_formats, 1);
    need.vert = scene->vert->vk_shader;
    need.frag = scene->frag->vk_shader;
    need.layout = scene->cover.layout;
    need.writes_depth = with.pass != GL_DRAW_PASS_COLOUR;
    /* The bits of the mask stand for red, green, blue and alpha in the order of Vulkan's own
    bits. 01-12-2026 */
    need.colour_masks[0] = mask;
    pipeline = gl_draw_cover_pipeline(scene->dev->vk_dev, need);
    return pipeline;
}

} // namespace

void gl_draw_scene_init(gl_draw_scene_t *scene, vc::ref_t<vku::device_t> dev,
        vc::ref_t<vku::renderpass_t> rp, vc::ref_t<vku::shader_t> vert,
        vc::ref_t<vku::shader_t> frag, vc::ref_t<vku::shader_t> ground_frag) {
    scene->dev = dev;
    scene->rp = rp;
    scene->vert = vert;
    scene->frag = frag;
    scene->ground_frag = ground_frag;
    gl_draw_cover_make(dev->vk_dev, 2, &scene->cover, sizeof(gl_draw_scene_push_t));
    gl_draw_cover_make(dev->vk_dev, 3, &scene->ground_cover, sizeof(gl_draw_ground_push_t));
}

void gl_draw_scene_begin(gl_draw_t *draw, VkCommandBuffer cbuff, int part,
        const float colour[3]) {
    ensure_pictures(draw);
    gl_draw_scene_t *scene = &draw->scene;
    VkClearValue clears[2]{};
    std::copy(colour, colour + 3, clears[0].color.float32);
    clears[0].color.float32[3] = 1.0f;
    clears[1].depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo info{};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    info.renderPass = scene->pass;
    info.framebuffer = scene->pictures[part].framebuffer;
    info.renderArea = {{0, 0}, scene->pictures[part].colour.extent};
    info.clearValueCount = 2;
    info.pClearValues = clears;
    vkCmdBeginRenderPass(cbuff, &info, VK_SUBPASS_CONTENTS_INLINE);
    scene->open = part;
}

void gl_draw_scene_end(gl_draw_t *draw, VkCommandBuffer cbuff) {
    gl_draw_scene_t *scene = &draw->scene;
    gl_draw_scene_picture_t *picture = &scene->pictures[scene->open];
    vkCmdEndRenderPass(cbuff);
    gl_draw_image_layout(cbuff, picture->colour, 0, 1, COLOUR_DRAWN, COLOUR_REST);
    gl_draw_image_layout(cbuff, picture->depth, 0, 1, DEPTH_DRAWN, DEPTH_REST);
    picture->drawn = true;
    scene->open = -1;
}

/* Answers what the fragment shader is told for an item: its fog, or that it has none.
02-12-2026 */
static gl_draw_scene_push_t push_of(const gl_frame_fog_t *fog) {
    gl_draw_scene_push_t push{};
    if (!fog)
        return push;
    std::copy(fog->to_eye, fog->to_eye + 16, push.to_eye);
    std::copy(fog->colour, fog->colour + 3, push.fog_colour);
    push.fog_colour[3] = 1.0f;
    push.fog_range[0] = fog->start;
    push.fog_range[1] = fog->end;
    return push;
}

void gl_draw_scene_record(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item,
        const gl_draw_item_t &with) {
    const gl_draw_scene_t &scene = draw->scene;
    if (!scene.pictures[GL_DRAW_SCENE_WHOLE].drawn
            || !gl_draw_item_rectangles(cbuff, item, with.extent))
        return;
    const gl_draw_scene_push_t push = push_of(item.fog.get());
    vkCmdPushConstants(cbuff, scene.cover.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push),
            &push);
    gl_draw_cover_record(cbuff, pipeline_of(draw, with), scene.cover);
}

void gl_draw_scene_uninit(gl_draw_scene_t *scene) {
    if (!scene->dev)
        return;
    const VkDevice dev = scene->dev->vk_dev;
    for (const auto &[made_for, pipeline] : scene->pipelines)
        vkDestroyPipeline(dev, pipeline, nullptr);
    for (const auto &[made_for, pipeline] : scene->ground_pipelines)
        vkDestroyPipeline(dev, pipeline, nullptr);
    drop_pictures(scene);
    gl_draw_cover_destroy(dev, &scene->cover);
    gl_draw_cover_destroy(dev, &scene->ground_cover);
    *scene = gl_draw_scene_t();
}
