/**
 * @file gl_draw_buffers.cpp
 * This file puts the bytes that draws with shader programs read on the card: vertices,
 * indices, the values of uniforms and the contents of blocks. The OpenGL layer hands them
 * over as versions that never change, each with a serial. Most versions are read in one
 * replay only, such as the vertices of a text; all of those share one buffer, which is
 * written anew in every replay. A large version that is wanted again in a later replay, such
 * as a mesh that stays, then gets a buffer of its own and is not copied again. 01-12-2026
 */

#include <algorithm>
#include <cstring>

#include "gl_draw/gl_draw_programs.h"

namespace {

/* The smallest buffer that is made, in bytes. 01-12-2026 */
const size_t MIN_BUFFER_BYTES = 256 * 1024;

/* How many times larger than needed a buffer may be before it is made again smaller; the
frames that pile up while a match loads need far more than a frame of the match does.
01-12-2026 */
const size_t MAX_BUFFER_SLACK = 8;

/* What the buffers of versions are bound as, and that the card copies out of them.
01-12-2026 */
const VkBufferUsageFlags VERSION_USAGE = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT
        | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT
        | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT;

/* A version of at least this many bytes that is wanted again gets a buffer of its own; a
smaller one is copied into the shared buffer in every replay that wants it, which costs less
than a buffer and its memory. 01-12-2026 */
const size_t OWN_BYTES = 64 * 1024;

/* A version may be read a little past its end, by a format with more numbers than the
attribute has; this many bytes after it belong to it. 01-12-2026 */
const size_t VERSION_PADDING = 16;

vc::ref_t<vku::buffer_t> make_buffer(vc::ref_t<vku::device_t> dev, size_t bytes,
        VkBufferUsageFlags usage) {
    return vku::buffer_t::create(dev, bytes, usage, VK_SHARING_MODE_EXCLUSIVE,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
}

size_t aligned(const gl_draw_buffers_t &buffers, size_t bytes) {
    const size_t step = (size_t)buffers.alignment;
    return (bytes + VERSION_PADDING + step - 1) / step * step;
}

/* Gives a version that was wanted in an earlier replay a buffer of its own. 01-12-2026 */
void make_own(gl_draw_buffers_t *buffers, gl_draw_bytes_t *placed,
        const gl_frame_bytes_t &bytes) {
    const size_t size = bytes.bytes.size();
    placed->own = make_buffer(buffers->dev, aligned(*buffers, size), VERSION_USAGE);
    memcpy(placed->own->map_data(0, size), bytes.bytes.data(), size);
    placed->own->unmap_data();
    placed->buffer = placed->own->vk_buff;
    placed->offset = 0;
}

} // namespace

void gl_draw_fit_buffer(vc::ref_t<vku::device_t> dev, vc::ref_t<vku::buffer_t> *buffer,
        size_t bytes, VkBufferUsageFlags usage) {
    if (bytes == 0)
        return;
    const size_t capacity = *buffer ? (*buffer)->m_size : 0;
    if (capacity < bytes || capacity > std::max(bytes * MAX_BUFFER_SLACK, MIN_BUFFER_BYTES))
        *buffer = make_buffer(dev, std::max(bytes * 2, MIN_BUFFER_BYTES), usage);
}

void gl_draw_buffers_init(gl_draw_buffers_t *buffers, vc::ref_t<vku::device_t> dev) {
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(dev->vk_phy_dev, &properties);
    buffers->dev = dev;
    buffers->alignment = std::max({buffers->alignment,
            properties.limits.minUniformBufferOffsetAlignment,
            properties.limits.minStorageBufferOffsetAlignment});
}

void gl_draw_buffers_begin(gl_draw_buffers_t *buffers) {
    buffers->replay++;
    buffers->wanted.clear();
    std::erase_if(buffers->by_serial, [](const auto &entry) {
        return entry.second.named.expired();
    });
}

void gl_draw_buffers_want(gl_draw_buffers_t *buffers, const gl_frame_bytes_p &bytes) {
    if (!bytes)
        return;
    gl_draw_bytes_t &placed = buffers->by_serial[bytes->serial];
    if (placed.wanted_in == buffers->replay)
        return;
    /* A large version that an earlier replay wanted too is kept from now on. 01-12-2026 */
    if (placed.wanted_in != 0 && !placed.own && bytes->bytes.size() >= OWN_BYTES)
        make_own(buffers, &placed, *bytes);
    else if (!placed.own)
        buffers->wanted.push_back(bytes);
    placed.named = bytes;
    placed.wanted_in = buffers->replay;
}

void gl_draw_buffers_place(gl_draw_buffers_t *buffers) {
    size_t total = 0;
    for (const gl_frame_bytes_p &bytes : buffers->wanted)
        total += aligned(*buffers, bytes->bytes.size());
    if (total == 0)
        return;
    gl_draw_fit_buffer(buffers->dev, &buffers->shared, total, VERSION_USAGE);
    auto *mapped = static_cast<uint8_t *>(buffers->shared->map_data(0, total));
    size_t at = 0;
    for (const gl_frame_bytes_p &bytes : buffers->wanted) {
        gl_draw_bytes_t &placed = buffers->by_serial[bytes->serial];
        memcpy(mapped + at, bytes->bytes.data(), bytes->bytes.size());
        placed.buffer = buffers->shared->vk_buff;
        placed.offset = at;
        at += aligned(*buffers, bytes->bytes.size());
    }
    buffers->shared->unmap_data();
}

VkDeviceSize gl_draw_buffers_find(const gl_draw_buffers_t &buffers, const gl_frame_span_t &span,
        VkBuffer *buffer) {
    const gl_draw_bytes_t &placed = buffers.by_serial.at(span.bytes->serial);
    *buffer = placed.buffer;
    return placed.offset + span.offset;
}

void gl_draw_buffers_uninit(gl_draw_buffers_t *buffers) {
    *buffers = gl_draw_buffers_t();
}
