#include "vku_extra_composer.h"

#include <fstream>

using cmdbuff_p   = vc::ref_t<vku::cmdbuff_t>;
using swapchain_p = vc::ref_t<vku::swapchain_t>;
using buffer_p    = vc::ref_t<vku::buffer_t>;

/* True when the swapchains built from a config present without waiting for the screen, whatever
their `m_vsync` asks. 01-12-2026 */
static bool g_present_unpaced = false;

void vku_extra_present_unpaced() {
    g_present_unpaced = true;
}

/* True when the instances built from a config ask for their checking layers too.
01-12-2026 */
static bool g_check_calls = false;

void vku_extra_check_calls() {
    g_check_calls = true;
}

/* Throws the Vulkan error a call answered, when it answered one. 29-11-2026 */
static void vk_check(vc::ret_t res) {
    if (VkResult(res) != VK_SUCCESS)
        throw vku::except_t(VkResult(res));
}

static void begin_rpass_clear(cmdbuff_p cbuff, vc::ref_t<vku::framebuffs_t> fbs, uint32_t img_idx,
        double r, double g, double b)
{
    if (!cbuff)
        throw vc::except_t("The command buffer parameter can't be null");
    cbuff->begin_rpass_clear(fbs, img_idx, {(float)r, (float)g, (float)b, 1.0f});
}

static void swapchain_rebuild(swapchain_p swc, vc::ref_t<vku::renderpass_t> rp,
        std::vector<vc::ref_t<vku::pipeline_t>> pipelines, vc::ref_t<vku::framebuffs_t> fbs)
{
    if (!swc || !rp || !fbs)
        throw vc::except_t("swapchain_rebuild needs a swapchain, a render pass and framebuffers");
    /* What hangs on the swapchain is let go from the last made to the first, and made again in
    the opposite order. 29-11-2026 */
    fbs->uninit();
    for (auto &pl : pipelines)
        pl->uninit();
    rp->uninit();
    swc->uninit();
    vk_check(swc->init());
    vk_check(rp->init());
    for (auto &pl : pipelines)
        vk_check(pl->init());
    vk_check(fbs->init());
}

static std::vector<int64_t> acquire_image(swapchain_p swc, vc::ref_t<vku::sem_t> sem) {
    uint32_t img = 0;
    try {
        vku::aquire_next_img(swc, sem, &img);
    }
    catch (vku::except_t &e) {
        /* A suboptimal swapchain still handed out a picture; an out of date one did not.
        29-11-2026 */
        if (e.vk_err == VK_SUBOPTIMAL_KHR)
            return {img, 1};
        if (e.vk_err == VK_ERROR_OUT_OF_DATE_KHR)
            return {-1, 1};
        throw;
    }
    return {img, 0};
}

static bool present_image(swapchain_p swc, std::vector<vc::ref_t<vku::sem_t>> wait_sems,
        uint32_t img_idx)
{
    try {
        vku::present(swc, wait_sems, img_idx);
    }
    catch (vku::except_t &e) {
        if (e.vk_err == VK_SUBOPTIMAL_KHR || e.vk_err == VK_ERROR_OUT_OF_DATE_KHR)
            return true;
        throw;
    }
    return false;
}

static std::vector<int64_t> swapchain_size(swapchain_p swc) {
    if (!swc)
        throw vc::except_t("The swapchain parameter can't be null");
    return {swc->vk_extent.width, swc->vk_extent.height};
}

static void write_f32(void *dst, size_t offset, std::vector<double> numbers) {
    if (!dst)
        throw vc::except_t("write_f32 needs a place to write to");
    std::vector<float> floats(numbers.begin(), numbers.end());
    memcpy((uint8_t *)dst + offset, floats.data(), floats.size() * sizeof(float));
}

/* Answers which byte of a 4-byte pixel of the format holds red: 2 for the blue-first formats and
0 for the red-first ones. It throws for a format that is not 4 bytes of 8 bits. 29-11-2026 */
static int ppm_red_offset(VkFormat format) {
    switch (format) {
        case VK_FORMAT_B8G8R8A8_SRGB:
        case VK_FORMAT_B8G8R8A8_UNORM:
            return 2;
        case VK_FORMAT_R8G8B8A8_SRGB:
        case VK_FORMAT_R8G8B8A8_UNORM:
            return 0;
        default:
            throw vc::except_t("save_ppm knows only the 8-bit BGRA and RGBA swapchain formats");
    }
}

static void save_ppm(std::string path, swapchain_p swc, buffer_p buffer) {
    if (!swc || !buffer)
        throw vc::except_t("save_ppm needs a swapchain and a buffer");
    uint32_t w = swc->vk_extent.width, h = swc->vk_extent.height;
    int red = ppm_red_offset(swc->vk_surf_fmt.format);

    std::ofstream file(path, std::ios::binary);
    if (!file)
        throw vc::except_t(std::format("save_ppm can't open {}", path));
    file << "P6\n" << w << " " << h << "\n255\n";

    const uint8_t *pixels = (const uint8_t *)buffer->map_data(0, (VkDeviceSize)w * h * 4);
    std::vector<uint8_t> row(w * 3);
    for (uint32_t y = 0; y < h; y++) {
        for (uint32_t x = 0; x < w; x++) {
            const uint8_t *px = pixels + ((size_t)y * w + x) * 4;
            row[x * 3 + 0] = px[red];
            row[x * 3 + 1] = px[1];
            row[x * 3 + 2] = px[2 - red];
        }
        file.write((const char *)row.data(), row.size());
    }
    buffer->unmap_data();
}

/* Reads a PPM file of the kind save_ppm writes, and answers its width, its height and its
pixels, three bytes each, row after row from the top. 01-12-2026 */
static std::tuple<int64_t, int64_t, std::string> load_ppm(std::string path) {
    std::ifstream file(path, std::ios::binary);
    std::string magic;
    int64_t w = 0, h = 0, max = 0;
    file >> magic >> w >> h >> max;
    if (!file || magic != "P6" || max != 255 || w <= 0 || h <= 0)
        throw vc::except_t(std::format("load_ppm can't read {} as a PPM picture", path));
    file.get();
    std::string pixels((size_t)(w * h * 3), '\0');
    file.read(pixels.data(), pixels.size());
    if (!file)
        throw vc::except_t(std::format("load_ppm found {} cut short", path));
    return {w, h, pixels};
}

/* Builds the swapchain that a config asks for with `m_type: bl::swapchain_t`. 29-11-2026 */
static co::task<vc::ref_t<vc::object_t>> build_swapchain(vc::virt_state_t *vs,
        const std::string &node_name, fkyaml::node &node)
{
    auto dev = co_await vc::resolve_obj<vku::device_t>(vs, node["m_device"]);
    auto surf = co_await vc::resolve_obj<vku::surface_t>(vs, node["m_surface"]);
    bool vsync = node["m_vsync"].is_null() || co_await vc::resolve_int(vs, node["m_vsync"]);
    bool readable = !node["m_readable"].is_null()
            && co_await vc::resolve_int(vs, node["m_readable"]);

    vku::swapchain_opts_t opts;
    if (vsync && !g_present_unpaced)
        opts.m_present_mode = VK_PRESENT_MODE_FIFO_KHR;
    if (readable)
        opts.m_extra_usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT;

    auto obj = vku::swapchain_t::create(dev, surf, opts);
    vc::mark_dependency_solved(vs, node_name, obj->to_related<vc::object_t>());
    co_return obj->to_related<vc::object_t>();
}

/* Appends the texts of a list of a config to a list; a field that is absent adds nothing.
01-12-2026 */
static void append_texts(fkyaml::node &list, const char *field, std::vector<std::string> *texts) {
    if (list.is_null())
        return;
    if (!list.is_sequence())
        throw vc::except_t(std::format("{} must be an array", field));
    for (auto &text : list)
        texts->push_back(text.as_str());
}

/* Builds the instance that a config asks for with `m_type: bl::instance_t`. 01-12-2026 */
static co::task<vc::ref_t<vc::object_t>> build_instance(vc::virt_state_t *vs,
        const std::string &node_name, fkyaml::node &node)
{
    const std::string name = co_await vc::resolve_str(vs, node["m_app_name"]);
    const std::string engine = co_await vc::resolve_str(vs, node["m_engine_name"]);
    std::vector<std::string> extensions, layers;
    append_texts(node["m_extensions"], "m_extensions", &extensions);
    append_texts(node["m_layers"], "m_layers", &layers);
    if (g_check_calls)
        append_texts(node["m_checking_layers"], "m_checking_layers", &layers);

    auto obj = vku::instance_t::create(name, engine, extensions, layers);
    vc::mark_dependency_solved(vs, node_name, obj->to_related<vc::object_t>());
    co_return obj->to_related<vc::object_t>();
}

/* Builds the pipeline that a config asks for with `m_type: bl::pipeline_t`. 02-12-2026 */
static co::task<vc::ref_t<vc::object_t>> build_pipeline(vc::virt_state_t *vs,
        const std::string &node_name, fkyaml::node &node)
{
    const auto width = co_await vc::resolve_int(vs, node["m_width"]);
    const auto height = co_await vc::resolve_int(vs, node["m_height"]);
    auto rp = co_await vc::resolve_obj<vku::renderpass_t>(vs, node["m_renderpass"]);
    if (!node["m_shaders"].is_sequence())
        throw vc::except_t("m_shaders must be an array");
    std::vector<vc::ref_t<vku::shader_t>> shaders;
    for (auto &shader : node["m_shaders"])
        shaders.push_back(co_await vc::resolve_obj<vku::shader_t>(vs, shader));
    const auto topology = vc::get_enum_val<VkPrimitiveTopology>(node["m_topology"]);
    auto input = co_await vc::resolve_obj<vkc::vertex_input_desc_t>(vs, node["m_input_desc"]);
    auto layout = co_await vc::resolve_obj<vku::pipeline_layout_t>(vs,
            node["m_pipeline_layout"]);
    vku::pipeline_state_t state;
    state.m_depth_write = node["m_depth_write"].is_null()
            || co_await vc::resolve_int(vs, node["m_depth_write"]);

    auto obj = vku::pipeline_t::create(width, height, rp, shaders, topology, input->vid, layout,
            {}, nullptr, state);
    vc::mark_dependency_solved(vs, node_name, obj->to_related<vc::object_t>());
    co_return obj->to_related<vc::object_t>();
}

int vku_extra_register_meta(vc::virt_state_t *vs) {
    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"begin_rpass_clear", vc::luaw_function_wrapper<begin_rpass_clear, cmdbuff_p,
                vc::ref_t<vku::framebuffs_t>, uint32_t, double, double, double>},
        {"swapchain_rebuild", vc::luaw_function_wrapper<swapchain_rebuild, swapchain_p,
                vc::ref_t<vku::renderpass_t>, std::vector<vc::ref_t<vku::pipeline_t>>,
                vc::ref_t<vku::framebuffs_t>>},
        {"acquire_image", vc::luaw_function_wrapper<acquire_image, swapchain_p,
                vc::ref_t<vku::sem_t>>},
        {"present_image", vc::luaw_function_wrapper<present_image, swapchain_p,
                std::vector<vc::ref_t<vku::sem_t>>, uint32_t>},
        {"swapchain_size", vc::luaw_function_wrapper<swapchain_size, swapchain_p>},
        {"write_f32", vc::luaw_function_wrapper<write_f32, void *, size_t, std::vector<double>>},
        {"save_ppm", vc::luaw_function_wrapper<save_ppm, std::string, swapchain_p, buffer_p>},
        {"load_ppm", vc::luaw_function_wrapper<load_ppm, std::string>},
    }));

    VC_REGISTER_MEMBER_FUNCTION(vs, vku::cmdbuff_t, copy_swc_img_to_buff, swapchain_p, uint32_t,
            buffer_p);
    VC_REGISTER_MEMBER_FUNCTION(vs, vku::cmdbuff_t, set_line_width, float);

    ASSERT_FN(vc::add_named_builder_callback(vs, "bl::swapchain_t", build_swapchain));
    ASSERT_FN(vc::add_named_builder_callback(vs, "bl::instance_t", build_instance));
    ASSERT_FN(vc::add_named_builder_callback(vs, "bl::pipeline_t", build_pipeline));
    return 0;
}
