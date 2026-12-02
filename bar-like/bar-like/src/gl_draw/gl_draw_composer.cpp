/**
 * @file gl_draw_composer.cpp
 * This file gives Lua the renderer of recorded OpenGL drawing: Lua makes it once from Vulkan
 * objects of the config, calls it in every frame, first to draw the scene and its ground
 * into the pictures OpenGL's drawing takes them from, then to replay what OpenGL recorded,
 * and inside the render pass of the swapchain to show OpenGL's window, and lets it go before
 * the device ends. It
 * also gives Lua the two things a script tells or asks the OpenGL layer directly: the size
 * of the window, and a test scene. 01-12-2026
 */

#include "gl_draw_composer.h"

#include "gl_draw/gl_draw_parts.h"
#include "gl_layer.h"

/* The renderer, which is made by vc.gl_draw_init and lives until vc.gl_draw_stop; null
outside that time. 01-12-2026 */
static gl_draw_t *g_draw = nullptr;

/* Reads from the device how wide a line and how large a point it draws. 01-12-2026 */
static void read_limits(gl_draw_t *draw, const vku::device_t &dev) {
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(dev.vk_phy_dev, &props);
    if (dev.vk_features.wideLines)
        draw->max_line_width = props.limits.lineWidthRange[1];
    if (dev.vk_features.largePoints)
        draw->max_point_size = props.limits.pointSizeRange[1];
}

static void gl_draw_stop() {
    if (!g_draw)
        return;
    gl_draw_window_uninit(&g_draw->window);
    gl_draw_scene_uninit(&g_draw->scene);
    gl_draw_programs_uninit(&g_draw->programs);
    gl_draw_stores_uninit(&g_draw->stores);
    gl_draw_buffers_uninit(&g_draw->buffers);
    gl_draw_textures_uninit(&g_draw->textures);
    gl_draw_targets_uninit(&g_draw->targets);
    delete g_draw;
    g_draw = nullptr;
}

static void gl_draw_init(vc::ref_t<vku::device_t> dev, vc::ref_t<vku::cmdpool_t> cp,
        vc::ref_t<vku::renderpass_t> rp, std::vector<vc::ref_t<vku::shader_t>> shaders)
{
    const bool all = shaders.size() == 4 && shaders[0] && shaders[1] && shaders[2]
            && shaders[3];
    if (!dev || !cp || !rp || !all)
        throw vc::except_t("gl_draw_init needs a device, a command pool, a render pass and "
                "four shaders: the vertex shader of a covering draw, the fragment shader "
                "that shows the window, the one that puts the scene in and the one that "
                "puts the ground in");
    gl_draw_stop();
    g_draw = new gl_draw_t();
    gl_draw_targets_init(&g_draw->targets, dev);
    gl_draw_textures_init(&g_draw->textures, dev, cp);
    gl_draw_buffers_init(&g_draw->buffers, dev);
    gl_draw_stores_init(&g_draw->stores, dev);
    gl_draw_programs_init(&g_draw->programs, dev);
    gl_draw_scene_init(&g_draw->scene, dev, rp, shaders[0], shaders[2], shaders[3]);
    gl_draw_window_init(&g_draw->window, dev, rp, shaders[0], shaders[1]);
    read_limits(g_draw, *dev);
}

/* Answers the renderer and the Vulkan command buffer a call of Lua works on, and throws when
either is missing. 01-12-2026 */
static VkCommandBuffer checked_cbuff(const char *caller, vc::ref_t<vku::cmdbuff_t> cbuff) {
    if (!g_draw)
        throw vc::except_t(std::format("{} was called before gl_draw_init", caller));
    if (!cbuff)
        throw vc::except_t("The command buffer parameter can't be null");
    return cbuff->vk_buff;
}

static int64_t gl_replay(vc::ref_t<vku::cmdbuff_t> cbuff) {
    const gl_draw_counts_t counts = gl_draw_replay(g_draw, checked_cbuff("gl_replay", cbuff));
    return counts.window_draws + counts.texture_draws;
}

/* Answers the picture a script names: "scene" for the whole scene, "ground" for the ground
alone and "normals" for the ground with its directions in the place of colours. It throws
for another name. 02-12-2026 */
static int scene_part(const std::string &name) {
    static const char *const NAMES[GL_DRAW_SCENE_PARTS] = {"scene", "ground", "normals"};
    for (int part = 0; part < GL_DRAW_SCENE_PARTS; part++) {
        if (name == NAMES[part])
            return part;
    }
    throw vc::except_t(std::format("gl_scene_begin knows no picture named {}", name));
}

/* In a program without the layer no frame of OpenGL asks for the scene, so no picture of it
is drawn. 01-12-2026 */
static bool gl_scene_begin(vc::ref_t<vku::cmdbuff_t> cbuff, std::string picture, double r,
        double g, double b) {
    const VkCommandBuffer vk_cbuff = checked_cbuff("gl_scene_begin", cbuff);
    const int part = scene_part(picture);
    if (!gl_layer_present())
        return false;
    const float colour[3] = {(float)r, (float)g, (float)b};
    gl_draw_scene_begin(g_draw, vk_cbuff, part, colour);
    return true;
}

static void gl_scene_end(vc::ref_t<vku::cmdbuff_t> cbuff) {
    gl_draw_scene_end(g_draw, checked_cbuff("gl_scene_end", cbuff));
}

static bool gl_window_draw(vc::ref_t<vku::cmdbuff_t> cbuff) {
    return gl_draw_window_record(g_draw, checked_cbuff("gl_window_draw", cbuff));
}

/* Appends the counts of a replay, each under its name with some words put after it.
01-12-2026 */
static void add_replay_counts(std::vector<std::pair<std::string, int64_t>> *stats,
        const gl_draw_counts_t &counts, const std::string &when) {
    stats->push_back({"frames replayed" + when, counts.frames});
    stats->push_back({"render passes of the replay" + when, counts.passes});
    stats->push_back({"draws replayed into the window" + when, counts.window_draws});
    stats->push_back({"draws replayed into textures" + when, counts.texture_draws});
    stats->push_back({"clearings replayed" + when, counts.clears});
    stats->push_back({"draws with a shader program replayed" + when, counts.program_draws});
    stats->push_back({"draws passed over for the format of their vertices" + when,
            counts.unread_formats});
    stats->push_back({"draws passed over for the place of a block in its store" + when,
            counts.misplaced_blocks});
    stats->push_back({"draws passed over for want of a geometry stage" + when,
            counts.no_geometry_stage});
    stats->push_back({"writes into stores replayed" + when, counts.store_writes});
    stats->push_back({"makings of smaller levels replayed" + when, counts.level_fills});
    stats->push_back({"copies of depth replayed" + when, counts.depth_copies});
    stats->push_back({"pictures of the scene put in" + when, counts.scene_puts});
    stats->push_back({"pictures of the ground put in" + when, counts.ground_puts});
    const char *const steps[GL_DRAW_STEP_COUNT] = {"finding pictures, textures and programs",
            "copying bytes of buffers", "writing descriptor sets", "recording items"};
    for (int step = 0; step < GL_DRAW_STEP_COUNT; step++)
        stats->push_back({std::string("microseconds of the replay ") + steps[step] + when,
                counts.micros[step]});
}

static std::vector<std::pair<std::string, int64_t>> gl_draw_stats() {
    const gl_frame_stats_t frame = gl_frame_stats();
    std::vector<std::pair<std::string, int64_t>> stats = {
        {"items", (int64_t)frame.items},
        {"vertices", (int64_t)frame.vertices},
        {"program_draws", (int64_t)frame.program_draws},
        {"store_writes", (int64_t)frame.store_writes},
        {"store_bytes", (int64_t)frame.store_bytes},
        {"white_textures", (int64_t)frame.white_textures},
        {"incomplete_textures", (int64_t)frame.incomplete_textures},
        {"unserved_draws", (int64_t)frame.unserved_draws},
    };
    for (int reason = 0; reason < GL_FRAME_DROP_COUNT; reason++)
        stats.push_back({gl_frame_drop_name(reason), (int64_t)frame.dropped[reason]});
    if (g_draw) {
        add_replay_counts(&stats, g_draw->last, "");
        add_replay_counts(&stats, g_draw->total, " over the run");
    }
    uint64_t linked = 0, translated = 0;
    gl_layer_program_counts(&linked, &translated);
    stats.push_back({"programs linked", (int64_t)linked});
    stats.push_back({"programs translated", (int64_t)translated});
    stats.push_back({"programs not translated", (int64_t)(linked - translated)});
    stats.push_back({"bytes of pixels the layer holds", (int64_t)gl_layer_pixel_bytes()});
    stats.push_back({"microseconds inside the OpenGL functions",
            (int64_t)(gl_layer_frame_nanos() / 1000)});
    return stats;
}

/* How many OpenGL functions gl_call_times answers at most. 02-12-2026 */
static const size_t CALL_TIME_ROWS = 20;

static std::vector<std::tuple<std::string, int64_t, int64_t>> gl_call_times() {
    std::vector<std::tuple<std::string, int64_t, int64_t>> rows;
    for (const gl_layer_call_time_t &time : gl_layer_times_since_mark(CALL_TIME_ROWS))
        rows.push_back({time.name, (int64_t)time.calls, (int64_t)(time.nanos / 1000)});
    return rows;
}

static bool gl_layer_present_lua() {
    return gl_layer_present() != 0;
}

static void gl_window_size(int64_t width, int64_t height) {
    gl_layer_set_window_size((int)width, (int)height);
}

static bool gl_test_scene(std::string name, int64_t width, int64_t height) {
    return gl_layer_test_scene(name.c_str(), (int)width, (int)height) == 0;
}

static void gl_test_numbers(void *numbers, int64_t count) {
    if (!numbers || count < 0)
        throw vc::except_t("gl_test_numbers needs a block of floats and their count");
    gl_layer_test_numbers((const float *)numbers, (int)count);
}

int gl_draw_register_meta(vc::virt_state_t *vs) {
    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"gl_draw_init", vc::luaw_function_wrapper<gl_draw_init, vc::ref_t<vku::device_t>,
                vc::ref_t<vku::cmdpool_t>, vc::ref_t<vku::renderpass_t>,
                std::vector<vc::ref_t<vku::shader_t>>>},
        {"gl_replay", vc::luaw_function_wrapper<gl_replay, vc::ref_t<vku::cmdbuff_t>>},
        {"gl_scene_begin", vc::luaw_function_wrapper<gl_scene_begin, vc::ref_t<vku::cmdbuff_t>,
                std::string, double, double, double>},
        {"gl_scene_end", vc::luaw_function_wrapper<gl_scene_end, vc::ref_t<vku::cmdbuff_t>>},
        {"gl_window_draw", vc::luaw_function_wrapper<gl_window_draw,
                vc::ref_t<vku::cmdbuff_t>>},
        {"gl_draw_stop", vc::luaw_function_wrapper<gl_draw_stop>},
        {"gl_draw_stats", vc::luaw_function_wrapper<gl_draw_stats>},
        {"gl_call_times_mark", vc::luaw_function_wrapper<gl_layer_times_mark>},
        {"gl_call_times", vc::luaw_function_wrapper<gl_call_times>},
        {"gl_layer_present", vc::luaw_function_wrapper<gl_layer_present_lua>},
        {"gl_window_size", vc::luaw_function_wrapper<gl_window_size, int64_t, int64_t>},
        {"gl_test_scene", vc::luaw_function_wrapper<gl_test_scene, std::string, int64_t,
                int64_t>},
        {"gl_test_numbers", vc::luaw_function_wrapper<gl_test_numbers, void *, int64_t>},
    }));
    return 0;
}
