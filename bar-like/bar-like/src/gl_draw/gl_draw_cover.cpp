/**
 * @file gl_draw_cover.cpp
 * This file holds what the covering draws of the renderer share: the showing of the
 * picture of OpenGL's window, and the putting of the scene of bar-like and of its ground
 * into pictures of OpenGL. Each of them draws one triangle that has no vertices of its own
 * and covers the whole viewport, and whose fragment shader reads its pictures through a
 * descriptor set of its own. 02-12-2026
 */

#include <vector>

#include "gl_draw/gl_draw_parts.h"

namespace {

const VkDynamicState DYNAMIC_STATES[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};

VkPipelineShaderStageCreateInfo stage_of(VkShaderStageFlagBits stage, VkShaderModule module) {
    VkPipelineShaderStageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    info.stage = stage;
    info.module = module;
    info.pName = "main";
    return info;
}

/* A covering draw passes the depth test wherever it draws, and writes the depth its fragment
shader gives when it is asked to. 01-12-2026 */
VkPipelineDepthStencilStateCreateInfo depth_state(bool writes_depth) {
    VkPipelineDepthStencilStateCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    info.depthTestEnable = writes_depth;
    info.depthWriteEnable = writes_depth;
    info.depthCompareOp = VK_COMPARE_OP_ALWAYS;
    info.maxDepthBounds = 1.0f;
    return info;
}

} // namespace

void gl_draw_cover_make(VkDevice dev, uint32_t pictures, gl_draw_cover_t *cover,
        uint32_t push_bytes) {
    std::vector<VkDescriptorSetLayoutBinding> bindings(pictures);
    for (uint32_t i = 0; i < pictures; i++) {
        bindings[i].binding = i;
        bindings[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        bindings[i].descriptorCount = 1;
        bindings[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    }
    VkDescriptorSetLayoutCreateInfo set_info{};
    set_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    set_info.bindingCount = pictures;
    set_info.pBindings = bindings.data();
    gl_draw_check(vkCreateDescriptorSetLayout(dev, &set_info, nullptr, &cover->set_layout));

    const VkPushConstantRange pushed = {VK_SHADER_STAGE_FRAGMENT_BIT, 0, push_bytes};
    VkPipelineLayoutCreateInfo layout_info{};
    layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout_info.setLayoutCount = 1;
    layout_info.pSetLayouts = &cover->set_layout;
    layout_info.pushConstantRangeCount = push_bytes > 0 ? 1 : 0;
    layout_info.pPushConstantRanges = &pushed;
    gl_draw_check(vkCreatePipelineLayout(dev, &layout_info, nullptr, &cover->layout));

    const VkDescriptorPoolSize size = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, pictures};
    VkDescriptorPoolCreateInfo pool_info{};
    pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool_info.maxSets = 1;
    pool_info.poolSizeCount = 1;
    pool_info.pPoolSizes = &size;
    gl_draw_check(vkCreateDescriptorPool(dev, &pool_info, nullptr, &cover->pool));

    VkDescriptorSetAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocation.descriptorPool = cover->pool;
    allocation.descriptorSetCount = 1;
    allocation.pSetLayouts = &cover->set_layout;
    gl_draw_check(vkAllocateDescriptorSets(dev, &allocation, &cover->set));
}

VkSampler gl_draw_cover_sampler(gl_draw_textures_t *textures) {
    gl_frame_sampling_t nearest;
    nearest.min_linear = false;
    nearest.mag_linear = false;
    nearest.wrap_s = GL_FRAME_CLAMP_TO_EDGE;
    nearest.wrap_t = GL_FRAME_CLAMP_TO_EDGE;
    return gl_draw_sampler(textures, gl_draw_sampler_number(nearest));
}

void gl_draw_cover_show(VkDevice dev, const gl_draw_cover_t &cover, uint32_t binding,
        VkSampler sampler, VkImageView view, VkImageLayout layout) {
    const VkDescriptorImageInfo image = {sampler, view, layout};
    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = cover.set;
    write.dstBinding = binding;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &image;
    vkUpdateDescriptorSets(dev, 1, &write, 0, nullptr);
}

void gl_draw_cover_destroy(VkDevice dev, gl_draw_cover_t *cover) {
    vkDestroyDescriptorPool(dev, cover->pool, nullptr);
    vkDestroyPipelineLayout(dev, cover->layout, nullptr);
    vkDestroyDescriptorSetLayout(dev, cover->set_layout, nullptr);
    *cover = gl_draw_cover_t();
}

VkPipeline gl_draw_cover_pipeline(VkDevice dev, const gl_draw_cover_need_t &need) {
    const VkPipelineShaderStageCreateInfo stages[] = {
        stage_of(VK_SHADER_STAGE_VERTEX_BIT, need.vert),
        stage_of(VK_SHADER_STAGE_FRAGMENT_BIT, need.frag),
    };
    VkPipelineVertexInputStateCreateInfo vertex_input{};
    vertex_input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo assembly{};
    assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport{};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rasterization{};
    rasterization.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterization.polygonMode = VK_POLYGON_MODE_FILL;
    rasterization.cullMode = VK_CULL_MODE_NONE;
    rasterization.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo multisample{};
    multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = need.samples;
    const VkPipelineDepthStencilStateCreateInfo depth = depth_state(need.writes_depth);
    VkPipelineColorBlendAttachmentState attachments[GL_DRAW_MAX_COLOURS] = {};
    for (uint32_t i = 0; i < need.colours; i++)
        attachments[i].colorWriteMask = need.colour_masks[i];
    VkPipelineColorBlendStateCreateInfo blend{};
    blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blend.attachmentCount = need.colours;
    blend.pAttachments = attachments;
    VkPipelineDynamicStateCreateInfo dynamic{};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = std::size(DYNAMIC_STATES);
    dynamic.pDynamicStates = DYNAMIC_STATES;

    VkGraphicsPipelineCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.stageCount = std::size(stages);
    info.pStages = stages;
    info.pVertexInputState = &vertex_input;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &rasterization;
    info.pMultisampleState = &multisample;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = need.layout;
    info.renderPass = need.pass;
    info.basePipelineIndex = -1;
    VkPipeline pipeline = VK_NULL_HANDLE;
    gl_draw_check(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline));
    return pipeline;
}

void gl_draw_cover_record(VkCommandBuffer cbuff, VkPipeline pipeline,
        const gl_draw_cover_t &cover) {
    vkCmdBindPipeline(cbuff, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdBindDescriptorSets(cbuff, VK_PIPELINE_BIND_POINT_GRAPHICS, cover.layout, 0, 1,
            &cover.set, 0, nullptr);
    vkCmdDraw(cbuff, 3, 1, 0, 0);
}
