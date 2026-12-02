/**
 * @file gl_draw_replay.cpp
 * This file replays the frames of recorded OpenGL drawing into the command buffer of a frame
 * of bar-like. It takes every frame OpenGL finished, finds for every item the pictures it
 * draws into and what its shader program reads, and then records the items in order. Items
 * that follow each other into the same pictures share a render pass; a change of pictures
 * ends the pass and begins another, which keeps what its pictures hold. An item that stands
 * for the scene of bar-like, or for its ground alone, has the picture bar-like drew of it
 * put into its pictures. All of this comes before the render pass of the swapchain, in
 * which the picture of the window is then shown. 02-12-2026
 */

#include <algorithm>
#include <chrono>

#include "gl_draw/gl_draw_parts.h"

namespace {

/* Measures the steps of a replay: each call of `lap` adds the time since the call before, or
since the stopwatch was made, to one step. 01-12-2026 */
struct stopwatch_t {
    using clock_t = std::chrono::steady_clock;

    gl_draw_counts_t *counts;
    clock_t::time_point last = clock_t::now();

    void lap(gl_draw_step_t step) {
        const clock_t::time_point now = clock_t::now();
        counts->micros[step] += std::chrono::duration_cast<std::chrono::microseconds>(
                now - last).count();
        last = now;
    }
};

/* Answers whether an item is replayed by commands that no render pass may hold: a write
into a store, the making of the smaller levels of a picture, and a copy of depth.
01-12-2026 */
bool between_passes(const gl_frame_item_t &item) {
    return item.kind == GL_FRAME_WRITE || item.kind == GL_FRAME_LEVELS
            || item.kind == GL_FRAME_COPY_DEPTH;
}

/* Finds what an item that is replayed between render passes needs, and makes what is missing
of it: the bytes and the store of a write, and the pictures of a copy of depth. 01-12-2026 */
void prepare_between(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item) {
    if (item.kind == GL_FRAME_WRITE) {
        gl_draw_buffers_want(&draw->buffers, item.write->data.bytes);
        gl_draw_store(&draw->stores, item.write->store);
    } else if (item.kind == GL_FRAME_COPY_DEPTH) {
        gl_draw_surface(&draw->targets, cbuff, item.depth);
        gl_draw_surface(&draw->targets, cbuff, item.copy_from);
    }
}

/* Finds the pictures of colour an item draws into and what the replay needs to know of
them, and makes the ones that are missing. 01-12-2026 */
void prepare_colours(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item,
        gl_draw_item_t *with) {
    const gl_draw_surface_t *first = gl_draw_surface(&draw->targets, cbuff, item.colour);
    const uint32_t level = std::min<uint32_t>(item.level, first->image.levels - 1);
    with->colour_formats[0] = first->format;
    for (size_t i = 0; i < item.more_colours.size(); i++)
        with->colour_formats[i + 1] = gl_draw_surface(&draw->targets, cbuff,
                item.more_colours[i])->format;
    with->extent = {std::max(1u, first->extent.width >> level),
            std::max(1u, first->extent.height >> level)};
    with->colours = (uint8_t)(1 + item.more_colours.size());
    with->has_alpha = item.colour->has_alpha;
    with->window = item.colour->window;
    with->colour_channels = item.colour->colour_channels;
}

/* Finds what one item draws with, and makes what is missing of it. An item without a
picture of colour draws into its picture of depth and stencil alone. 01-12-2026 */
gl_draw_item_t prepare_item(gl_draw_t *draw, VkCommandBuffer cbuff,
        const gl_frame_item_t &item) {
    gl_draw_item_t with;
    if (between_passes(item)) {
        prepare_between(draw, cbuff, item);
        return with;
    }
    if (item.depth)
        with.extent = gl_draw_surface(&draw->targets, cbuff, item.depth)->extent;
    if (item.colour)
        prepare_colours(draw, cbuff, item, &with);
    with.framebuffer = gl_draw_framebuffer(&draw->targets, item);
    with.pass = gl_draw_pass_of(item.depth.get());
    if (item.program)
        gl_draw_program_prepare(draw, cbuff, item, &with);
    return with;
}

/* Gives the pictures their smaller levels that an item of the frames makes them for or
draws into one of. This comes before anything else of the replay is found, because a picture
that gets its levels now is made anew. 01-12-2026 */
void prepare_levels(gl_draw_t *draw, VkCommandBuffer cbuff,
        const std::vector<gl_frame_t> &frames) {
    for (const gl_frame_t &frame : frames) {
        for (const gl_frame_item_t &item : frame.items) {
            const bool drawn = !between_passes(item) && item.level > 0 && item.colour;
            if (item.kind == GL_FRAME_LEVELS || drawn)
                gl_draw_surface_levels(&draw->targets, cbuff, item.colour);
        }
    }
}

/* Finds what every item of the frames draws with. This comes before any render pass is
begun, because a new picture is cleared outside of one, and before any item is recorded,
because pixels are copied to the card outside of one. The bytes that the draws read are put
on the card once all of them are known, and each draw then gets its descriptor set.
01-12-2026 */
std::vector<gl_draw_item_t> prepare_items(gl_draw_t *draw, VkCommandBuffer cbuff,
        const std::vector<gl_frame_t> &frames, stopwatch_t *watch) {
    std::vector<gl_draw_item_t> prepared;
    prepare_levels(draw, cbuff, frames);
    for (const gl_frame_t &frame : frames) {
        for (const gl_frame_item_t &item : frame.items)
            prepared.push_back(prepare_item(draw, cbuff, item));
    }
    watch->lap(GL_DRAW_STEP_PREPARE);
    gl_draw_buffers_place(&draw->buffers);
    watch->lap(GL_DRAW_STEP_BYTES);
    size_t at = 0;
    for (const gl_frame_t &frame : frames) {
        for (const gl_frame_item_t &item : frame.items) {
            if (item.program)
                gl_draw_program_bind(draw, item, &prepared[at]);
            at++;
        }
    }
    watch->lap(GL_DRAW_STEP_SETS);
    return prepared;
}

void begin_pass(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_draw_item_t &with) {
    VkRenderPassBeginInfo info{};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    info.renderPass = gl_draw_pass(&draw->targets, with.pass, with.colour_formats, with.colours);
    info.framebuffer = with.framebuffer;
    info.renderArea = {{0, 0}, with.extent};
    vkCmdBeginRenderPass(cbuff, &info, VK_SUBPASS_CONTENTS_INLINE);
}

/* Records one item and counts it. A draw whose program of fixed function could not be
written has none and is passed over. 01-12-2026 */
void record_item(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item,
        const gl_draw_item_t &with, gl_draw_counts_t *counts) {
    if (item.kind == GL_FRAME_CLEAR) {
        gl_draw_clear_record(cbuff, item, with);
        counts->clears++;
        return;
    }
    if (item.kind == GL_FRAME_SCENE) {
        gl_draw_scene_record(draw, cbuff, item, with);
        counts->scene_puts++;
        return;
    }
    if (item.kind == GL_FRAME_GROUND) {
        gl_draw_ground_record(draw, cbuff, item, with);
        counts->ground_puts++;
        return;
    }
    if (!item.program)
        return;
    if (!with.program) {
        (with.misplaced_block ? counts->misplaced_blocks
                : with.no_geometry_stage ? counts->no_geometry_stage : counts->unread_formats)++;
        return;
    }
    gl_draw_item_record(draw, cbuff, item, with);
    (with.window ? counts->window_draws : counts->texture_draws)++;
    counts->program_draws += !item.program->fixed;
}

/* Records one item that no render pass may hold, and counts it. 01-12-2026 */
void record_between(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item,
        gl_draw_counts_t *counts) {
    if (item.kind == GL_FRAME_WRITE) {
        gl_draw_store_write(&draw->stores, draw->buffers, cbuff, *item.write);
        counts->store_writes++;
    } else if (item.kind == GL_FRAME_LEVELS) {
        gl_draw_levels_record(draw, cbuff, item);
        counts->level_fills++;
    } else {
        gl_draw_depth_copy_record(draw, cbuff, item);
        counts->depth_copies++;
    }
}

/* Records the items of the frames in order, and begins a render pass whenever an item draws
into other pictures than the one before it. An item that is a copy on the card, which no
render pass may hold, ends the pass that is open. 01-12-2026 */
void record_frames(gl_draw_t *draw, VkCommandBuffer cbuff, const std::vector<gl_frame_t> &frames,
        const std::vector<gl_draw_item_t> &prepared, gl_draw_counts_t *counts) {
    VkFramebuffer open = VK_NULL_HANDLE;
    size_t at = 0;
    for (const gl_frame_t &frame : frames) {
        for (const gl_frame_item_t &item : frame.items) {
            const gl_draw_item_t &with = prepared[at++];
            const bool between = between_passes(item);
            if (open != VK_NULL_HANDLE && (between || with.framebuffer != open)) {
                vkCmdEndRenderPass(cbuff);
                open = VK_NULL_HANDLE;
            }
            if (between) {
                record_between(draw, cbuff, item, counts);
                continue;
            }
            if (open == VK_NULL_HANDLE) {
                begin_pass(draw, cbuff, with);
                open = with.framebuffer;
                counts->passes++;
            }
            record_item(draw, cbuff, item, with, counts);
        }
    }
    if (open != VK_NULL_HANDLE)
        vkCmdEndRenderPass(cbuff);
}

void add_counts(gl_draw_counts_t *total, const gl_draw_counts_t &counts) {
    total->frames += counts.frames;
    total->passes += counts.passes;
    total->window_draws += counts.window_draws;
    total->texture_draws += counts.texture_draws;
    total->clears += counts.clears;
    total->program_draws += counts.program_draws;
    total->unread_formats += counts.unread_formats;
    total->misplaced_blocks += counts.misplaced_blocks;
    total->store_writes += counts.store_writes;
    total->level_fills += counts.level_fills;
    total->depth_copies += counts.depth_copies;
    total->no_geometry_stage += counts.no_geometry_stage;
    total->scene_puts += counts.scene_puts;
    total->ground_puts += counts.ground_puts;
    for (int step = 0; step < GL_DRAW_STEP_COUNT; step++)
        total->micros[step] += counts.micros[step];
}

} // namespace

gl_draw_counts_t gl_draw_replay(gl_draw_t *draw, VkCommandBuffer cbuff) {
    /* The command buffer of the frame before has finished, so what it used may go.
    01-12-2026 */
    gl_draw_textures_collect(&draw->textures);
    gl_draw_targets_collect(&draw->targets);
    gl_draw_buffers_begin(&draw->buffers);
    gl_draw_stores_begin(&draw->stores);
    gl_draw_programs_begin(&draw->programs);
    const std::vector<gl_frame_t> frames = gl_frames_take();
    gl_draw_counts_t counts;
    counts.frames = (int64_t)frames.size();
    if (!frames.empty()) {
        stopwatch_t watch{&counts};
        const std::vector<gl_draw_item_t> prepared = prepare_items(draw, cbuff, frames, &watch);
        record_frames(draw, cbuff, frames, prepared, &counts);
        watch.lap(GL_DRAW_STEP_RECORD);
        vkCmdSetLineWidth(cbuff, 1.0f);
        if (frames.back().window)
            draw->window.shown = frames.back().window;
    }
    draw->last = counts;
    add_counts(&draw->total, counts);
    return counts;
}
