/**
 * @file gl_draw_programs.cpp
 * This file keeps the translated shader programs on the card. A program gets its shader
 * modules and the layout of its descriptor set the first time a draw names it: one binding
 * for the block of its loose uniforms, one for each of its samplers and one for each of its
 * blocks, as the translation numbered them. Its pipelines are made by the replay and kept
 * here. A program is destroyed when neither OpenGL nor a recorded item holds its translation
 * any more. The file also hands out the descriptor sets of the draws, from pools that are
 * emptied when the next replay begins, and tells in which Vulkan format the vertices of a
 * draw are read. 01-12-2026
 */

#include <algorithm>

#include "gl_draw/gl_draw_programs.h"

namespace {

/* What one pool can hand out: sets, and descriptors of uniform blocks, of storage blocks and
of textures, in the order of gl_draw_set_pool_t::left. 01-12-2026 */
const uint32_t POOL_ROOM[4] = {1024, 2048, 512, 4096};

const VkDescriptorType POOL_TYPES[3] = {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER};

/* The Vulkan words for the stages, in the order of gl_glsl_stage_t. 01-12-2026 */
const VkShaderStageFlagBits STAGE_BITS[GL_GLSL_STAGE_COUNT] = {VK_SHADER_STAGE_VERTEX_BIT,
        VK_SHADER_STAGE_FRAGMENT_BIT, VK_SHADER_STAGE_GEOMETRY_BIT};

/* Answers the bindings of the descriptor set of a program, each for all its stages.
01-12-2026 */
std::vector<VkDescriptorSetLayoutBinding> bindings_of(const gl_glsl_program_t &translated,
        VkShaderStageFlags stages) {
    std::vector<VkDescriptorSetLayoutBinding> bindings;
    if (translated.uniform_bytes > 0)
        bindings.push_back({0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, stages, nullptr});
    for (const gl_glsl_uniform_t &uniform : translated.uniforms) {
        if (uniform.binding >= 0)
            bindings.push_back({(uint32_t)uniform.binding,
                    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, (uint32_t)uniform.count, stages,
                    nullptr});
    }
    for (const gl_glsl_block_t &block : translated.blocks) {
        bindings.push_back({(uint32_t)block.binding, block.storage
                ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1,
                stages, nullptr});
    }
    return bindings;
}

/* Answers how much of a pool one set of a program takes, in the order of POOL_ROOM.
01-12-2026 */
void room_of(const gl_glsl_program_t &translated, uint32_t room[4]) {
    room[0] = 1;
    room[1] = translated.uniform_bytes > 0 ? 1 : 0;
    room[2] = 0;
    room[3] = (uint32_t)translated.sampler_elements;
    for (const gl_glsl_block_t &block : translated.blocks)
        room[block.storage ? 2 : 1]++;
}

VkShaderModule make_module(VkDevice dev, const std::vector<uint32_t> &spirv) {
    VkShaderModuleCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    info.codeSize = spirv.size() * sizeof(uint32_t);
    info.pCode = spirv.data();
    VkShaderModule module = VK_NULL_HANDLE;
    gl_draw_check(vkCreateShaderModule(dev, &info, nullptr, &module));
    return module;
}

/* Makes the modules and the layouts of a program, for the stages it has. 01-12-2026 */
void make_program(VkDevice dev, const gl_glsl_program_t &translated, gl_draw_program_t *made) {
    for (int stage = 0; stage < GL_GLSL_STAGE_COUNT; stage++) {
        if (translated.spirv[stage].empty())
            continue;
        made->modules[stage] = make_module(dev, translated.spirv[stage]);
        made->stages |= STAGE_BITS[stage];
    }
    const std::vector<VkDescriptorSetLayoutBinding> bindings = bindings_of(translated,
            made->stages);
    VkDescriptorSetLayoutCreateInfo set_info{};
    set_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    set_info.bindingCount = (uint32_t)bindings.size();
    set_info.pBindings = bindings.data();
    gl_draw_check(vkCreateDescriptorSetLayout(dev, &set_info, nullptr, &made->set_layout));

    const VkPushConstantRange range = {made->stages, 0, sizeof(gl_glsl_draw_t)};
    VkPipelineLayoutCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    info.setLayoutCount = 1;
    info.pSetLayouts = &made->set_layout;
    info.pushConstantRangeCount = 1;
    info.pPushConstantRanges = &range;
    gl_draw_check(vkCreatePipelineLayout(dev, &info, nullptr, &made->layout));
}

void destroy_program(VkDevice dev, gl_draw_program_t *program) {
    for (const auto &[key, pipeline] : program->pipelines)
        vkDestroyPipeline(dev, pipeline, nullptr);
    vkDestroyPipelineLayout(dev, program->layout, nullptr);
    vkDestroyDescriptorSetLayout(dev, program->set_layout, nullptr);
    for (VkShaderModule module : program->modules)
        vkDestroyShaderModule(dev, module, nullptr);
}

void add_pool(gl_draw_programs_t *programs) {
    VkDescriptorPoolSize sizes[3];
    for (int i = 0; i < 3; i++)
        sizes[i] = {POOL_TYPES[i], POOL_ROOM[i + 1]};
    VkDescriptorPoolCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    info.maxSets = POOL_ROOM[0];
    info.poolSizeCount = 3;
    info.pPoolSizes = sizes;
    gl_draw_set_pool_t pool;
    gl_draw_check(vkCreateDescriptorPool(programs->dev->vk_dev, &info, nullptr, &pool.pool));
    std::copy(POOL_ROOM, POOL_ROOM + 4, pool.left);
    programs->pools.push_back(pool);
}

/* Answers the pool that still has room for one set of a program, and takes the room.
01-12-2026 */
VkDescriptorPool pool_with_room(gl_draw_programs_t *programs, const uint32_t room[4]) {
    while (true) {
        if (programs->pool_in_use == programs->pools.size())
            add_pool(programs);
        gl_draw_set_pool_t &pool = programs->pools[programs->pool_in_use];
        bool fits = true;
        for (int i = 0; i < 4; i++)
            fits &= pool.left[i] >= room[i];
        if (fits) {
            for (int i = 0; i < 4; i++)
                pool.left[i] -= room[i];
            return pool.pool;
        }
        if (std::equal(pool.left, pool.left + 4, POOL_ROOM))
            throw vku::except_t("A shader program reads more than a descriptor pool holds");
        programs->pool_in_use++;
    }
}

/* The Vulkan formats of the kinds of number, each for one to four numbers: first as they are
read as floats of their value, then scaled to 0 or -1 to 1, then as whole numbers; a place
without a format holds VK_FORMAT_UNDEFINED. The rows follow gl_frame_number_t. 01-12-2026 */
const VkFormat U = VK_FORMAT_UNDEFINED;
const VkFormat FORMATS[8][3][4] = {
    {{VK_FORMAT_R32_SFLOAT, VK_FORMAT_R32G32_SFLOAT, VK_FORMAT_R32G32B32_SFLOAT,
            VK_FORMAT_R32G32B32A32_SFLOAT}, {U, U, U, U}, {U, U, U, U}},
    {{VK_FORMAT_R16_SFLOAT, VK_FORMAT_R16G16_SFLOAT, VK_FORMAT_R16G16B16_SFLOAT,
            VK_FORMAT_R16G16B16A16_SFLOAT}, {U, U, U, U}, {U, U, U, U}},
    {{VK_FORMAT_R8_SSCALED, VK_FORMAT_R8G8_SSCALED, VK_FORMAT_R8G8B8_SSCALED,
            VK_FORMAT_R8G8B8A8_SSCALED},
     {VK_FORMAT_R8_SNORM, VK_FORMAT_R8G8_SNORM, VK_FORMAT_R8G8B8_SNORM, VK_FORMAT_R8G8B8A8_SNORM},
     {VK_FORMAT_R8_SINT, VK_FORMAT_R8G8_SINT, VK_FORMAT_R8G8B8_SINT, VK_FORMAT_R8G8B8A8_SINT}},
    {{VK_FORMAT_R8_USCALED, VK_FORMAT_R8G8_USCALED, VK_FORMAT_R8G8B8_USCALED,
            VK_FORMAT_R8G8B8A8_USCALED},
     {VK_FORMAT_R8_UNORM, VK_FORMAT_R8G8_UNORM, VK_FORMAT_R8G8B8_UNORM, VK_FORMAT_R8G8B8A8_UNORM},
     {VK_FORMAT_R8_UINT, VK_FORMAT_R8G8_UINT, VK_FORMAT_R8G8B8_UINT, VK_FORMAT_R8G8B8A8_UINT}},
    {{VK_FORMAT_R16_SSCALED, VK_FORMAT_R16G16_SSCALED, VK_FORMAT_R16G16B16_SSCALED,
            VK_FORMAT_R16G16B16A16_SSCALED},
     {VK_FORMAT_R16_SNORM, VK_FORMAT_R16G16_SNORM, VK_FORMAT_R16G16B16_SNORM,
            VK_FORMAT_R16G16B16A16_SNORM},
     {VK_FORMAT_R16_SINT, VK_FORMAT_R16G16_SINT, VK_FORMAT_R16G16B16_SINT,
            VK_FORMAT_R16G16B16A16_SINT}},
    {{VK_FORMAT_R16_USCALED, VK_FORMAT_R16G16_USCALED, VK_FORMAT_R16G16B16_USCALED,
            VK_FORMAT_R16G16B16A16_USCALED},
     {VK_FORMAT_R16_UNORM, VK_FORMAT_R16G16_UNORM, VK_FORMAT_R16G16B16_UNORM,
            VK_FORMAT_R16G16B16A16_UNORM},
     {VK_FORMAT_R16_UINT, VK_FORMAT_R16G16_UINT, VK_FORMAT_R16G16B16_UINT,
            VK_FORMAT_R16G16B16A16_UINT}},
    {{U, U, U, U}, {U, U, U, U}, {VK_FORMAT_R32_SINT, VK_FORMAT_R32G32_SINT,
            VK_FORMAT_R32G32B32_SINT, VK_FORMAT_R32G32B32A32_SINT}},
    {{U, U, U, U}, {U, U, U, U}, {VK_FORMAT_R32_UINT, VK_FORMAT_R32G32_UINT,
            VK_FORMAT_R32G32B32_UINT, VK_FORMAT_R32G32B32A32_UINT}},
};

/* Answers whether the device reads vertices in a format. 01-12-2026 */
bool reads_format(gl_draw_programs_t *programs, VkFormat format) {
    if (format == VK_FORMAT_UNDEFINED)
        return false;
    const auto known = programs->vertex_formats.find((uint32_t)format);
    if (known != programs->vertex_formats.end())
        return known->second;
    VkFormatProperties properties;
    vkGetPhysicalDeviceFormatProperties(programs->dev->vk_phy_dev, format, &properties);
    const bool reads = (properties.bufferFeatures & VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT) != 0;
    programs->vertex_formats[(uint32_t)format] = reads;
    return reads;
}

} // namespace

void gl_draw_programs_init(gl_draw_programs_t *programs, vc::ref_t<vku::device_t> dev) {
    programs->dev = dev;
}

void gl_draw_programs_begin(gl_draw_programs_t *programs) {
    const VkDevice dev = programs->dev->vk_dev;
    for (gl_draw_set_pool_t &pool : programs->pools) {
        gl_draw_check(vkResetDescriptorPool(dev, pool.pool, 0));
        std::copy(POOL_ROOM, POOL_ROOM + 4, pool.left);
    }
    programs->pool_in_use = 0;
    for (auto entry = programs->by_serial.begin(); entry != programs->by_serial.end();) {
        if (!entry->second.named.expired()) {
            ++entry;
            continue;
        }
        destroy_program(dev, &entry->second);
        entry = programs->by_serial.erase(entry);
    }
}

gl_draw_program_t *gl_draw_program(gl_draw_programs_t *programs,
        const std::shared_ptr<const gl_glsl_program_t> &translated) {
    gl_draw_program_t *program = &programs->by_serial[translated->serial];
    if (program->layout == VK_NULL_HANDLE) {
        program->named = translated;
        make_program(programs->dev->vk_dev, *translated, program);
    }
    return program;
}

VkDescriptorSet gl_draw_program_set(gl_draw_programs_t *programs,
        const gl_glsl_program_t &translated, const gl_draw_program_t &program) {
    uint32_t room[4];
    room_of(translated, room);
    VkDescriptorSetAllocateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    info.descriptorPool = pool_with_room(programs, room);
    info.descriptorSetCount = 1;
    info.pSetLayouts = &program.set_layout;
    VkDescriptorSet set = VK_NULL_HANDLE;
    gl_draw_check(vkAllocateDescriptorSets(programs->dev->vk_dev, &info, &set));
    return set;
}

VkFormat gl_draw_vertex_format(gl_draw_programs_t *programs,
        const gl_frame_attribute_t &attribute) {
    if (attribute.number > GL_FRAME_U32 || attribute.reading > GL_FRAME_READ_INTEGER
            || attribute.components < 1 || attribute.components > 4)
        return VK_FORMAT_UNDEFINED;
    const VkFormat *row = FORMATS[attribute.number][attribute.reading];
    /* Where the device reads no format of three numbers, the one of four is read instead,
    whose last number the shader does not see. 01-12-2026 */
    for (int count = attribute.components; count <= 4; count += count == 3 ? 1 : 4) {
        if (reads_format(programs, row[count - 1]))
            return row[count - 1];
    }
    return VK_FORMAT_UNDEFINED;
}

void gl_draw_programs_uninit(gl_draw_programs_t *programs) {
    if (!programs->dev)
        return;
    const VkDevice dev = programs->dev->vk_dev;
    for (auto &[serial, program] : programs->by_serial)
        destroy_program(dev, &program);
    for (const gl_draw_set_pool_t &pool : programs->pools)
        vkDestroyDescriptorPool(dev, pool.pool, nullptr);
    *programs = gl_draw_programs_t();
}
