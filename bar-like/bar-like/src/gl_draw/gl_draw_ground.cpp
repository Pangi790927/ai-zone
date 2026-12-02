/**
 * @file gl_draw_ground.cpp
 * This file takes the ground of bar-like, alone, into pictures of OpenGL. A game that runs
 * on RecoilEngine reads the ground from pictures of its own kind: the depth of the ground,
 * the direction it faces, its colour and some values, each in a picture of a target that has
 * several. bar-like's own renderer draws the ground into two pictures that gl_draw_scene.cpp
 * keeps, once in its colours and once with its directions in the place of colours. Where a
 * recorded frame names the place of the ground, one covering draw writes from those two
 * into every picture of the target what the frame names for it, and the depth of the
 * ground, and leaves alone every pixel that shows no ground. 02-12-2026
 */

#include <cstring>
#include <vector>

#include "gl_draw/gl_draw_parts.h"

namespace {

/* Answers the picture of colour an item draws into at a place in their order. 02-12-2026 */
const gl_frame_surface_t &colour_at(const gl_frame_item_t &item, uint32_t at) {
    return at == 0 ? *item.colour : *item.more_colours[at - 1];
}

/* Answers the channels a picture of colour keeps, as the bits Vulkan names red, green, blue
and alpha by. 02-12-2026 */
uint8_t kept_channels(const gl_frame_surface_t &colour) {
    return colour.colour_channels | (colour.has_alpha ? 8 : 0);
}

/* Answers the pipeline that puts the ground into the pictures of an item, and makes it the
first time. It writes the channels each picture of colour keeps, and the depth when the item
has a picture of depth. 02-12-2026 */
VkPipeline pipeline_of(gl_draw_t *draw, const gl_frame_item_t &item,
        const gl_draw_item_t &with) {
    gl_draw_scene_t *scene = &draw->scene;
    gl_draw_cover_need_t need;
    need.colours = with.colours;
    std::vector<uint8_t> made_for = {with.pass};
    for (uint32_t at = 0; at < with.colours; at++) {
        need.colour_masks[at] = kept_channels(colour_at(item, at));
        made_for.push_back(with.colour_formats[at]);
        made_for.push_back((uint8_t)need.colour_masks[at]);
    }
    VkPipeline &pipeline = scene->ground_pipelines[made_for];
    if (pipeline != VK_NULL_HANDLE)
        return pipeline;
    need.pass = gl_draw_pass(&draw->targets, with.pass, with.colour_formats, with.colours);
    need.vert = scene->vert->vk_shader;
    need.frag = scene->ground_frag->vk_shader;
    need.layout = scene->ground_cover.layout;
    need.writes_depth = with.pass != GL_DRAW_PASS_COLOUR;
    pipeline = gl_draw_cover_pipeline(scene->dev->vk_dev, need);
    return pipeline;
}

/* Answers what the fragment shader is told for an item. 02-12-2026 */
gl_draw_ground_push_t push_of(const gl_frame_ground_t &ground) {
    gl_draw_ground_push_t push{};
    memcpy(push.values, ground.values, sizeof(push.values));
    for (int at = 0; at < GL_FRAME_GROUND_PICTURES; at++)
        push.parts |= (uint32_t)ground.parts[at] << (4 * at);
    return push;
}

} // namespace

void gl_draw_ground_record(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item,
        const gl_draw_item_t &with) {
    const gl_draw_scene_t &scene = draw->scene;
    const bool drawn = scene.pictures[GL_DRAW_SCENE_GROUND].drawn
            && scene.pictures[GL_DRAW_SCENE_NORMALS].drawn;
    if (!drawn || !gl_draw_item_rectangles(cbuff, item, with.extent))
        return;
    const gl_draw_ground_push_t push = push_of(*item.ground);
    vkCmdPushConstants(cbuff, scene.ground_cover.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0,
            sizeof(push), &push);
    gl_draw_cover_record(cbuff, pipeline_of(draw, item, with), scene.ground_cover);
}
