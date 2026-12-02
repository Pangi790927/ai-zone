#ifndef GL_DRAW_PROGRAMS_H
#define GL_DRAW_PROGRAMS_H

/**
 * @file gl_draw_programs.h
 * This header is internal to the renderer of recorded OpenGL drawing, in src/gl_draw/. It
 * declares what the draws made with a shader program need beside the stores of
 * gl_draw_parts.h: the buffers on the card that hold the versions of bytes such draws read,
 * the buffers that stand for the large buffers of OpenGL and are written in parts, and the
 * translated programs with their shader modules, their layouts, their pipelines and the
 * descriptor sets of their draws. 01-12-2026
 */

#include <map>
#include <unordered_map>
#include <vector>

#include "bar_like_composer.h"
#include "gl_draw/gl_draw_targets.h"
#include "gl_layer/gl_frame_program.h"

/**
 * gl_draw_fit_buffer makes a buffer that the host writes large enough for some bytes: it is
 * made anew, twice as large as needed, when the bytes do not fit or when it is far too large
 * for them, and left as it is otherwise. 01-12-2026
 *
 * @param dev     The device.
 * @param buffer  The buffer; null before the first call.
 * @param bytes   The bytes it has to hold; nothing is done for 0.
 * @param usage   What the buffer is bound as.
 */
void gl_draw_fit_buffer(vc::ref_t<vku::device_t> dev, vc::ref_t<vku::buffer_t> *buffer,
        size_t bytes, VkBufferUsageFlags usage);

/**
 * gl_draw_bytes_t is where one version of bytes lies on the card. A version that is wanted
 * for the first time lies in the buffer all such versions of a replay share; a large one that
 * is wanted again in a later replay gets a buffer of its own, which it keeps. 01-12-2026
 */
struct gl_draw_bytes_t {
    /* It expires when neither OpenGL nor a recorded item holds the version. 01-12-2026 */
    std::weak_ptr<const gl_frame_bytes_t> named;
    vc::ref_t<vku::buffer_t> own;
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceSize offset = 0;
    uint64_t wanted_in = 0;  /* The number of the replay that wanted it last. 01-12-2026 */
};

/**
 * gl_draw_buffers_t holds the versions of bytes on the card, by their serial. 01-12-2026
 */
struct gl_draw_buffers_t {
    vc::ref_t<vku::device_t> dev;
    vc::ref_t<vku::buffer_t> shared;
    std::unordered_map<uint64_t, gl_draw_bytes_t> by_serial;
    /* The versions the replay under way wants, each once. 01-12-2026 */
    std::vector<gl_frame_bytes_p> wanted;
    /* Every version begins at a multiple of this many bytes, which suits vertices, indices
    and the blocks of shaders alike. 01-12-2026 */
    VkDeviceSize alignment = 256;
    uint64_t replay = 0;
};

/**
 * gl_draw_buffers_init prepares an empty store. 01-12-2026
 */
void gl_draw_buffers_init(gl_draw_buffers_t *buffers, vc::ref_t<vku::device_t> dev);

/**
 * gl_draw_buffers_begin begins a replay: the versions nothing holds any more are let go. No
 * command buffer that uses them may still be running. 01-12-2026
 */
void gl_draw_buffers_begin(gl_draw_buffers_t *buffers);

/**
 * gl_draw_buffers_want tells that an item of the replay under way reads a version; null is
 * passed over. 01-12-2026
 */
void gl_draw_buffers_want(gl_draw_buffers_t *buffers, const gl_frame_bytes_p &bytes);

/**
 * gl_draw_buffers_place copies every wanted version that is not on the card yet to it. It is
 * called once in a replay, after the last gl_draw_buffers_want and before the first
 * gl_draw_buffers_find. 01-12-2026
 */
void gl_draw_buffers_place(gl_draw_buffers_t *buffers);

/**
 * gl_draw_buffers_find answers where a run of bytes lies on the card. 01-12-2026
 *
 * @param span    The run; its version must have been wanted and placed in this replay.
 * @param buffer  Where the buffer is written.
 *
 * @return The place of the run in the buffer.
 */
VkDeviceSize gl_draw_buffers_find(const gl_draw_buffers_t &buffers, const gl_frame_span_t &span,
        VkBuffer *buffer);

/**
 * gl_draw_buffers_uninit lets go of every buffer. No command buffer that uses them may still
 * be running. 01-12-2026
 */
void gl_draw_buffers_uninit(gl_draw_buffers_t *buffers);

/**
 * gl_draw_store_t is the buffer on the card that stands for one store of the OpenGL layer.
 * 01-12-2026
 */
struct gl_draw_store_t {
    /* It expires when neither OpenGL nor a recorded item names the store. 01-12-2026 */
    std::weak_ptr<const gl_frame_store_t> named;
    vc::ref_t<vku::buffer_t> buffer;
};

/**
 * gl_draw_stores_t holds the stores on the card by their serial, and the multiples of bytes
 * at which the device lets a uniform block and a storage block begin in a buffer.
 * 01-12-2026
 */
struct gl_draw_stores_t {
    vc::ref_t<vku::device_t> dev;
    std::unordered_map<uint64_t, gl_draw_store_t> by_serial;
    VkDeviceSize uniform_step = 1;
    VkDeviceSize storage_step = 1;
};

/**
 * gl_draw_stores_init prepares an empty store of stores. 01-12-2026
 */
void gl_draw_stores_init(gl_draw_stores_t *stores, vc::ref_t<vku::device_t> dev);

/**
 * gl_draw_stores_begin begins a replay: the stores nothing names any more are let go. No
 * command buffer that uses them may still be running. 01-12-2026
 */
void gl_draw_stores_begin(gl_draw_stores_t *stores);

/**
 * gl_draw_store answers the buffer on the card of a store, and makes it the first time the
 * store is asked for; its bytes are unknown until they are written. 01-12-2026
 *
 * @return The buffer. It throws vku::except_t when Vulkan refuses something.
 */
VkBuffer gl_draw_store(gl_draw_stores_t *stores, const gl_frame_store_p &store);

/**
 * gl_draw_store_fits answers whether the device lets a block begin where it does in its
 * store. 01-12-2026
 */
bool gl_draw_store_fits(const gl_draw_stores_t &stores, const gl_frame_block_t &block);

/**
 * gl_draw_store_write records the copy of the bytes of a write into its store, into a
 * command buffer that is outside a render pass. Every draw recorded before it has read the
 * store by the time the card copies, and every draw recorded after it reads the new bytes.
 * 01-12-2026
 *
 * @param stores   The stores.
 * @param buffers  The versions of bytes; the one of the write must have been wanted and
 *                 placed in this replay.
 * @param cbuff    The command buffer.
 * @param write    The write.
 */
void gl_draw_store_write(gl_draw_stores_t *stores, const gl_draw_buffers_t &buffers,
        VkCommandBuffer cbuff, const gl_frame_write_t &write);

/**
 * gl_draw_stores_uninit lets go of every store. No command buffer that uses them may still
 * be running. 01-12-2026
 */
void gl_draw_stores_uninit(gl_draw_stores_t *stores);

/**
 * gl_draw_program_t is one translated program on the card: its shader modules, of which the
 * one of the geometry stage is null for a program without that stage, the stages it has, the
 * layout of its one descriptor set, and the pipelines made for it so far, by the state and
 * the layout of the vertices they were made for. 01-12-2026
 */
struct gl_draw_program_t {
    std::weak_ptr<const gl_glsl_program_t> named;
    VkShaderModule modules[GL_GLSL_STAGE_COUNT] = {};
    VkShaderStageFlags stages = 0;
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    std::map<std::vector<uint8_t>, VkPipeline> pipelines;
};

/**
 * gl_draw_set_pool_t is one descriptor pool the sets of program draws are taken from, with
 * what it can still hand out: sets, and descriptors of blocks, of storage blocks and of
 * textures. 01-12-2026
 */
struct gl_draw_set_pool_t {
    VkDescriptorPool pool = VK_NULL_HANDLE;
    uint32_t left[4] = {};
};

/**
 * gl_draw_programs_t holds the translated programs by their serial, and the descriptor
 * pools. A draw gets a descriptor set of its own, which lives until the next replay begins.
 * 01-12-2026
 */
struct gl_draw_programs_t {
    vc::ref_t<vku::device_t> dev;
    std::unordered_map<uint64_t, gl_draw_program_t> by_serial;
    std::vector<gl_draw_set_pool_t> pools;
    size_t pool_in_use = 0;
    /* The formats the device reads vertices in, asked once for each. 01-12-2026 */
    std::unordered_map<uint32_t, bool> vertex_formats;
};

/**
 * gl_draw_programs_init prepares an empty store. 01-12-2026
 */
void gl_draw_programs_init(gl_draw_programs_t *programs, vc::ref_t<vku::device_t> dev);

/**
 * gl_draw_programs_begin begins a replay: every descriptor set of the replay before is
 * taken back, and the programs nothing holds any more are destroyed with their pipelines. No
 * command buffer that uses them may still be running. 01-12-2026
 */
void gl_draw_programs_begin(gl_draw_programs_t *programs);

/**
 * gl_draw_program answers a translated program on the card, and makes its modules and its
 * layouts the first time it is asked for. 01-12-2026
 *
 * @return The program; it stays where it is until it is destroyed. It throws vku::except_t
 *         when Vulkan refuses something.
 */
gl_draw_program_t *gl_draw_program(gl_draw_programs_t *programs,
        const std::shared_ptr<const gl_glsl_program_t> &translated);

/**
 * gl_draw_program_set answers a new descriptor set for one draw of a program, with nothing
 * written into it yet. 01-12-2026
 */
VkDescriptorSet gl_draw_program_set(gl_draw_programs_t *programs,
        const gl_glsl_program_t &translated, const gl_draw_program_t &program);

/**
 * gl_draw_vertex_format answers the Vulkan format a vertex attribute is read in, or
 * VK_FORMAT_UNDEFINED when the device reads no format that fits. 01-12-2026
 */
VkFormat gl_draw_vertex_format(gl_draw_programs_t *programs,
        const gl_frame_attribute_t &attribute);

/**
 * gl_draw_programs_uninit destroys the programs, their pipelines and the descriptor pools.
 * No command buffer that uses them may still be running. 01-12-2026
 */
void gl_draw_programs_uninit(gl_draw_programs_t *programs);

#endif
