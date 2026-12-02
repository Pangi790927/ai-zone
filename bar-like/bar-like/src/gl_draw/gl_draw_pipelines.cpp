/**
 * @file gl_draw_pipelines.cpp
 * This file makes the Vulkan pipelines that replay the drawing of OpenGL. OpenGL changes
 * blending, the depth test, the stencil test and culling between any two draws, and a Vulkan
 * pipeline fixes them, so one pipeline is made for every state that occurs with a program,
 * for each kind of render pass it occurs in; the caller keeps it for the next draw with the
 * same state. The pipeline of utils fixes most of this state at one value, so the pipelines
 * are made here with Vulkan directly. 01-12-2026
 */

#include "gl_draw/gl_draw_parts.h"

namespace {

/* The Vulkan words for the words of the recorded frame, each list in the order of its enum
in gl_frame.h. 01-12-2026 */
const VkPrimitiveTopology TOPOLOGIES[] = {VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        VK_PRIMITIVE_TOPOLOGY_LINE_LIST, VK_PRIMITIVE_TOPOLOGY_POINT_LIST,
        VK_PRIMITIVE_TOPOLOGY_LINE_STRIP, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
        VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN};

const VkCompareOp COMPARES[] = {VK_COMPARE_OP_NEVER, VK_COMPARE_OP_LESS, VK_COMPARE_OP_EQUAL,
        VK_COMPARE_OP_LESS_OR_EQUAL, VK_COMPARE_OP_GREATER, VK_COMPARE_OP_NOT_EQUAL,
        VK_COMPARE_OP_GREATER_OR_EQUAL, VK_COMPARE_OP_ALWAYS};

const VkBlendFactor FACTORS[] = {VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE,
        VK_BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR,
        VK_BLEND_FACTOR_DST_COLOR, VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR,
        VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        VK_BLEND_FACTOR_DST_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA,
        VK_BLEND_FACTOR_CONSTANT_COLOR, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR,
        VK_BLEND_FACTOR_CONSTANT_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA,
        VK_BLEND_FACTOR_SRC_ALPHA_SATURATE};

const VkBlendOp EQUATIONS[] = {VK_BLEND_OP_ADD, VK_BLEND_OP_SUBTRACT,
        VK_BLEND_OP_REVERSE_SUBTRACT, VK_BLEND_OP_MIN, VK_BLEND_OP_MAX};

const VkStencilOp STENCIL_OPS[] = {VK_STENCIL_OP_KEEP, VK_STENCIL_OP_ZERO,
        VK_STENCIL_OP_REPLACE, VK_STENCIL_OP_INCREMENT_AND_CLAMP,
        VK_STENCIL_OP_INCREMENT_AND_WRAP, VK_STENCIL_OP_DECREMENT_AND_CLAMP,
        VK_STENCIL_OP_DECREMENT_AND_WRAP, VK_STENCIL_OP_INVERT};

const VkCullModeFlags CULLS[] = {VK_CULL_MODE_NONE, VK_CULL_MODE_FRONT_BIT,
        VK_CULL_MODE_BACK_BIT, VK_CULL_MODE_FRONT_AND_BACK};

/* What the command buffer sets for every item instead of the pipeline. 01-12-2026 */
const VkDynamicState DYNAMIC_STATES[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR,
        VK_DYNAMIC_STATE_LINE_WIDTH, VK_DYNAMIC_STATE_DEPTH_BIAS,
        VK_DYNAMIC_STATE_BLEND_CONSTANTS, VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK,
        VK_DYNAMIC_STATE_STENCIL_WRITE_MASK, VK_DYNAMIC_STATE_STENCIL_REFERENCE};

VkPipelineShaderStageCreateInfo stage_of(VkShaderStageFlagBits stage, VkShaderModule module) {
    VkPipelineShaderStageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    info.stage = stage;
    info.module = module;
    info.pName = "main";
    return info;
}

VkPipelineRasterizationStateCreateInfo raster_state(const gl_frame_raster_t &raster) {
    VkPipelineRasterizationStateCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    info.polygonMode = VK_POLYGON_MODE_FILL;
    info.cullMode = CULLS[raster.cull];
    info.frontFace = raster.front_ccw ? VK_FRONT_FACE_COUNTER_CLOCKWISE
            : VK_FRONT_FACE_CLOCKWISE;
    info.depthBiasEnable = raster.depth_offset;
    info.lineWidth = 1.0f;
    return info;
}

VkStencilOpState stencil_face(const gl_frame_stencil_face_t &face) {
    VkStencilOpState state{};
    state.compareOp = COMPARES[face.func];
    state.failOp = STENCIL_OPS[face.fail];
    state.depthFailOp = STENCIL_OPS[face.depth_fail];
    state.passOp = STENCIL_OPS[face.pass];
    return state;
}

VkPipelineDepthStencilStateCreateInfo depth_state(const gl_frame_raster_t &raster) {
    VkPipelineDepthStencilStateCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    info.depthTestEnable = raster.depth_test;
    info.depthWriteEnable = raster.depth_write;
    info.depthCompareOp = COMPARES[raster.depth_func];
    info.stencilTestEnable = raster.stencil_test;
    info.front = stencil_face(raster.stencil_front);
    info.back = stencil_face(raster.stencil_back);
    info.maxDepthBounds = 1.0f;
    return info;
}

VkPipelineColorBlendAttachmentState blend_state(const gl_frame_raster_t &raster) {
    VkPipelineColorBlendAttachmentState state{};
    state.blendEnable = raster.blend;
    state.srcColorBlendFactor = FACTORS[raster.src_rgb];
    state.dstColorBlendFactor = FACTORS[raster.dst_rgb];
    state.colorBlendOp = EQUATIONS[raster.equation_rgb];
    state.srcAlphaBlendFactor = FACTORS[raster.src_alpha];
    state.dstAlphaBlendFactor = FACTORS[raster.dst_alpha];
    state.alphaBlendOp = EQUATIONS[raster.equation_alpha];
    /* The bits of the recorded colour mask stand for red, green, blue and alpha in the order
    of Vulkan's own bits. 01-12-2026 */
    state.colorWriteMask = raster.color_mask;
    return state;
}

} // namespace

VkPipeline gl_draw_make_pipeline(gl_draw_targets_t *targets, const gl_draw_pipeline_key_t &key,
        const gl_draw_pipeline_parts_t &parts) {
    const gl_frame_raster_t &raster = key.raster;
    /* The fragment stage and the geometry stage are there only when the key and the parts
    have them. 01-12-2026 */
    VkPipelineShaderStageCreateInfo stages[3];
    uint32_t stage_count = 0;
    stages[stage_count++] = stage_of(VK_SHADER_STAGE_VERTEX_BIT, parts.vert);
    if (key.fragment)
        stages[stage_count++] = stage_of(VK_SHADER_STAGE_FRAGMENT_BIT, parts.frag);
    if (parts.geom != VK_NULL_HANDLE)
        stages[stage_count++] = stage_of(VK_SHADER_STAGE_GEOMETRY_BIT, parts.geom);
    VkPipelineInputAssemblyStateCreateInfo assembly{};
    assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    assembly.topology = TOPOLOGIES[raster.topology];
    assembly.primitiveRestartEnable = raster.restart;

    VkPipelineViewportStateCreateInfo viewport{};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;

    VkPipelineMultisampleStateCreateInfo multisample{};
    multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    const VkPipelineRasterizationStateCreateInfo rasterization = raster_state(raster);
    const VkPipelineDepthStencilStateCreateInfo depth = depth_state(raster);
    /* A picture of colour the fragment stage has no output for is left as it is.
    01-12-2026 */
    VkPipelineColorBlendAttachmentState attachments[GL_DRAW_MAX_COLOURS];
    for (uint32_t i = 0; i < key.colours; i++) {
        attachments[i] = blend_state(raster);
        if (!(key.outputs & (1u << i)))
            attachments[i].colorWriteMask = 0;
    }
    VkPipelineColorBlendStateCreateInfo blend{};
    blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blend.attachmentCount = key.colours;
    blend.pAttachments = attachments;

    VkPipelineDynamicStateCreateInfo dynamic{};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = std::size(DYNAMIC_STATES);
    dynamic.pDynamicStates = DYNAMIC_STATES;

    VkGraphicsPipelineCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.stageCount = stage_count;
    info.pStages = stages;
    info.pVertexInputState = parts.vertex_input;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &rasterization;
    info.pMultisampleState = &multisample;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = parts.layout;
    info.renderPass = gl_draw_pass(targets, key.pass, key.formats, key.colours);
    info.basePipelineIndex = -1;

    VkPipeline pipeline = VK_NULL_HANDLE;
    gl_draw_check(vkCreateGraphicsPipelines(targets->dev->vk_dev, VK_NULL_HANDLE, 1, &info,
            nullptr, &pipeline));
    return pipeline;
}
