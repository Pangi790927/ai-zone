/**
 * @file gl_draw_program_items.cpp
 * This file replays the draws that OpenGL made with a shader program. Such a draw comes
 * with its translated program and with a version of everything the program reads. Before
 * anything is recorded, the program is found on the card, the textures of its samplers are
 * found, and the versions of bytes are put on the card; then the draw gets a descriptor set
 * of its own that names them all. Recording the draw binds a pipeline made for the program,
 * the layout of its vertices and the state of the item, the descriptor set, one buffer for
 * each vertex attribute, and the indices. 01-12-2026
 */

#include <cstring>

#include "gl_draw/gl_draw_parts.h"

namespace {

/* Answers the texture of one sampler element: a picture that was drawn, pixels the layer
keeps, or, without either, the black pixel of the shape the sampler reads; a sampler that
compares with depth reads the farthest depth then. A picture of depth is read in the layout
it rests in. 01-12-2026 */
VkDescriptorImageInfo image_of(gl_draw_t *draw, VkCommandBuffer cbuff,
        const gl_frame_texture_t &texture) {
    const VkSampler sampler = gl_draw_sampler(&draw->textures,
            gl_draw_sampler_number(texture.sampling));
    const gl_frame_surface_p &surface = texture.surface || !texture.depth ? texture.surface
            : draw->textures.far_depth;
    if (surface) {
        gl_draw_surface_t *picture = gl_draw_surface(&draw->targets, cbuff, surface);
        return {sampler, gl_draw_channels_view(draw->targets.dev->vk_dev, picture->image,
                texture.sampling, &picture->channel_views), surface->depth_stencil
                ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    }
    return {sampler, gl_draw_texture_view(&draw->textures, cbuff, texture.pixels
            ? texture.pixels : draw->textures.black[texture.shape], texture.sampling),
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
}

VkWriteDescriptorSet write_of(VkDescriptorSet set, uint32_t binding, VkDescriptorType type) {
    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = set;
    write.dstBinding = binding;
    write.descriptorCount = 1;
    write.descriptorType = type;
    return write;
}

/* Answers the bytes a block of the program takes in its buffer, by its binding. A uniform
block is given exactly its own size; a storage block, whose last member may be an array
without a length, is given all the bytes behind it. 01-12-2026 */
VkDeviceSize range_of(const gl_glsl_program_t &translated, const gl_frame_block_t &block) {
    for (const gl_glsl_block_t &known : translated.blocks) {
        if ((uint32_t)known.binding == block.binding && !known.storage)
            return (VkDeviceSize)known.size;
    }
    return block.store ? block.store_size : block.data.size;
}

/* Answers where the bytes of a block lie on the card: in the buffer of its store, or in the
buffer its version was put in. 01-12-2026 */
VkDescriptorBufferInfo place_of(gl_draw_t *draw, const gl_glsl_program_t &translated,
        const gl_frame_block_t &block) {
    VkDescriptorBufferInfo info{};
    if (block.store) {
        info.buffer = gl_draw_store(&draw->stores, block.store);
        info.offset = block.store_offset;
    } else {
        info.offset = gl_draw_buffers_find(draw->buffers, block.data, &info.buffer);
    }
    info.range = range_of(translated, block);
    return info;
}

/* Answers the key a pipeline of a program is kept under: the state, then for each vertex
attribute its location, its format, its stride and whether it changes from instance to
instance. 01-12-2026 */
std::vector<uint8_t> pipeline_bytes(const gl_draw_pipeline_key_t &key,
        const gl_frame_program_draw_t &program, const gl_draw_item_t &with) {
    std::vector<uint8_t> bytes(sizeof(key));
    memcpy(bytes.data(), &key, sizeof(key));
    for (size_t i = 0; i < program.attributes.size(); i++) {
        const gl_frame_attribute_t &attribute = program.attributes[i];
        const uint32_t words[3] = {(uint32_t)with.formats[i], attribute.stride,
                (uint32_t)attribute.location << 8 | attribute.per_instance};
        const auto *raw = reinterpret_cast<const uint8_t *>(words);
        bytes.insert(bytes.end(), raw, raw + sizeof(words));
    }
    return bytes;
}

/* Makes the pipeline of a program for a state and a layout of vertices. Every attribute has
a binding of its own, the one of its place in the draw. 01-12-2026 */
VkPipeline make_pipeline(gl_draw_t *draw, const gl_draw_pipeline_key_t &key,
        const gl_frame_program_draw_t &program, const gl_draw_item_t &with) {
    std::vector<VkVertexInputBindingDescription> bindings;
    std::vector<VkVertexInputAttributeDescription> attributes;
    for (size_t i = 0; i < program.attributes.size(); i++) {
        const gl_frame_attribute_t &attribute = program.attributes[i];
        bindings.push_back({(uint32_t)i, attribute.stride, attribute.per_instance
                ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX});
        attributes.push_back({attribute.location, (uint32_t)i, with.formats[i], 0});
    }
    VkPipelineVertexInputStateCreateInfo vertex_input{};
    vertex_input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertex_input.vertexBindingDescriptionCount = (uint32_t)bindings.size();
    vertex_input.pVertexBindingDescriptions = bindings.data();
    vertex_input.vertexAttributeDescriptionCount = (uint32_t)attributes.size();
    vertex_input.pVertexAttributeDescriptions = attributes.data();
    return gl_draw_make_pipeline(&draw->targets, key, {with.program->modules[GL_GLSL_VERTEX],
            with.program->modules[GL_GLSL_FRAGMENT], &vertex_input, with.program->layout,
            with.program->modules[GL_GLSL_GEOMETRY]});
}

VkPipeline pipeline_of(gl_draw_t *draw, const gl_draw_pipeline_key_t &key,
        const gl_frame_program_draw_t &program, const gl_draw_item_t &with) {
    VkPipeline &pipeline = with.program->pipelines[pipeline_bytes(key, program, with)];
    if (pipeline == VK_NULL_HANDLE)
        pipeline = make_pipeline(draw, key, program, with);
    return pipeline;
}

/* Answers the push constants of a draw with a program. 01-12-2026 */
gl_glsl_draw_t push_of(const gl_glsl_tail_t &tail, const gl_frame_item_t &item) {
    const gl_frame_program_draw_t &program = *item.program;
    gl_glsl_draw_t push{};
    push.tail = tail;
    push.clip[0] = item.clip_depth_symmetric;
    push.clip[1] = !item.clip_y_up;
    push.clip[2] = program.own_point_size;
    push.clip[3] = program.clip_distances;
    std::copy(program.numbers, program.numbers + 4, push.draw);
    return push;
}

void bind_vertices(const gl_draw_t &draw, VkCommandBuffer cbuff,
        const gl_frame_program_draw_t &program) {
    for (size_t i = 0; i < program.attributes.size(); i++) {
        VkBuffer buffer = VK_NULL_HANDLE;
        const VkDeviceSize offset = gl_draw_buffers_find(draw.buffers,
                program.attributes[i].data, &buffer);
        vkCmdBindVertexBuffers(cbuff, (uint32_t)i, 1, &buffer, &offset);
    }
}

} // namespace

void gl_draw_program_prepare(gl_draw_t *draw, VkCommandBuffer cbuff, const gl_frame_item_t &item,
        gl_draw_item_t *with) {
    const gl_frame_program_draw_t &program = *item.program;
    for (const gl_frame_attribute_t &attribute : program.attributes) {
        with->formats.push_back(gl_draw_vertex_format(&draw->programs, attribute));
        if (with->formats.back() == VK_FORMAT_UNDEFINED)
            return;
    }
    for (const gl_frame_block_t &block : program.blocks) {
        if (block.store && !gl_draw_store_fits(draw->stores, block)) {
            with->misplaced_block = true;
            return;
        }
    }
    if (!program.program->spirv[GL_GLSL_GEOMETRY].empty()
            && !draw->programs.dev->vk_features.geometryShader) {
        with->no_geometry_stage = true;
        return;
    }
    with->program = gl_draw_program(&draw->programs, program.program);
    for (const gl_frame_attribute_t &attribute : program.attributes)
        gl_draw_buffers_want(&draw->buffers, attribute.data.bytes);
    for (const gl_frame_block_t &block : program.blocks)
        gl_draw_buffers_want(&draw->buffers, block.data.bytes);
    gl_draw_buffers_want(&draw->buffers, program.indices.bytes);
    gl_draw_buffers_want(&draw->buffers, program.uniforms);
    for (const gl_frame_texture_t &texture : program.textures)
        with->images.push_back(image_of(draw, cbuff, texture));
}

void gl_draw_program_bind(gl_draw_t *draw, const gl_frame_item_t &item, gl_draw_item_t *with) {
    if (!with->program)
        return;
    const gl_frame_program_draw_t &program = *item.program;
    const gl_glsl_program_t &translated = *program.program;
    with->set = gl_draw_program_set(&draw->programs, translated, *with->program);
    std::vector<VkDescriptorBufferInfo> buffers(program.blocks.size() + 1);
    std::vector<VkWriteDescriptorSet> writes;
    if (program.uniforms) {
        buffers[0].offset = gl_draw_buffers_find(draw->buffers, {program.uniforms, 0, 0},
                &buffers[0].buffer);
        buffers[0].range = (VkDeviceSize)translated.uniform_bytes;
        writes.push_back(write_of(with->set, 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER));
        writes.back().pBufferInfo = &buffers[0];
    }
    for (size_t i = 0; i < program.blocks.size(); i++) {
        const gl_frame_block_t &block = program.blocks[i];
        VkDescriptorBufferInfo &info = buffers[i + 1];
        info = place_of(draw, translated, block);
        writes.push_back(write_of(with->set, block.binding, block.storage
                ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER));
        writes.back().pBufferInfo = &info;
    }
    for (size_t i = 0; i < program.textures.size(); i++) {
        writes.push_back(write_of(with->set, program.textures[i].binding,
                VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER));
        writes.back().dstArrayElement = program.textures[i].element;
        writes.back().pImageInfo = &with->images[i];
    }
    vkUpdateDescriptorSets(draw->programs.dev->vk_dev, (uint32_t)writes.size(), writes.data(), 0,
            nullptr);
}

void gl_draw_program_record(gl_draw_t *draw, VkCommandBuffer cbuff,
        const gl_draw_pipeline_key_t &key, const gl_glsl_tail_t &tail,
        const gl_frame_item_t &item, const gl_draw_item_t &with) {
    const gl_frame_program_draw_t &program = *item.program;
    if (!with.program)
        return;
    const gl_glsl_draw_t push = push_of(tail, item);
    vkCmdBindPipeline(cbuff, VK_PIPELINE_BIND_POINT_GRAPHICS,
            pipeline_of(draw, key, program, with));
    vkCmdBindDescriptorSets(cbuff, VK_PIPELINE_BIND_POINT_GRAPHICS, with.program->layout, 0, 1,
            &with.set, 0, nullptr);
    vkCmdPushConstants(cbuff, with.program->layout, with.program->stages, 0, sizeof(push),
            &push);
    bind_vertices(*draw, cbuff, program);
    if (program.index_bytes == 0) {
        vkCmdDraw(cbuff, program.count, program.instances, 0, 0);
        return;
    }
    VkBuffer indices = VK_NULL_HANDLE;
    const VkDeviceSize offset = gl_draw_buffers_find(draw->buffers, program.indices, &indices);
    vkCmdBindIndexBuffer(cbuff, indices, offset, program.index_bytes == 2 ? VK_INDEX_TYPE_UINT16
            : VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(cbuff, program.count, program.instances, 0, program.vertex_offset, 0);
}
