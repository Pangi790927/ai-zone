/**
 * @file gl_draw_stores.cpp
 * This file keeps, on the card, the large buffers of OpenGL that shader programs read as
 * blocks. The OpenGL layer names such a buffer a store and never hands it over whole: it
 * records writes of the parts that changed, in order with the draws. Here every store gets
 * a buffer of its size on the card, and a write becomes a copy on the card, from the place
 * its bytes were put for the replay, recorded into the command buffer between the draws.
 * The card runs the commands in the order they were recorded, and a barrier on each side of
 * the copy keeps it apart from the draws around it, so a draw reads exactly the writes that
 * were recorded before it. 01-12-2026
 */

#include <algorithm>

#include "gl_draw/gl_draw_programs.h"

namespace {

/* Records that the copies into a buffer wait for the draws that read it, or that the draws
that follow wait for the copies. 01-12-2026 */
void keep_apart(VkCommandBuffer cbuff, VkBuffer buffer, bool before_copy) {
    VkBufferMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    barrier.srcAccessMask = before_copy ? VK_ACCESS_SHADER_READ_BIT
            : VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = before_copy ? VK_ACCESS_TRANSFER_WRITE_BIT
            : VK_ACCESS_SHADER_READ_BIT;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.buffer = buffer;
    barrier.size = VK_WHOLE_SIZE;
    const VkPipelineStageFlags drawing = VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT;
    const VkPipelineStageFlags copying = VK_PIPELINE_STAGE_TRANSFER_BIT;
    vkCmdPipelineBarrier(cbuff, before_copy ? drawing : copying,
            before_copy ? copying : drawing, 0, 0, nullptr, 1, &barrier, 0, nullptr);
}

} // namespace

void gl_draw_stores_init(gl_draw_stores_t *stores, vc::ref_t<vku::device_t> dev) {
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(dev->vk_phy_dev, &properties);
    stores->dev = dev;
    stores->uniform_step = std::max<VkDeviceSize>(1,
            properties.limits.minUniformBufferOffsetAlignment);
    stores->storage_step = std::max<VkDeviceSize>(1,
            properties.limits.minStorageBufferOffsetAlignment);
}

void gl_draw_stores_begin(gl_draw_stores_t *stores) {
    std::erase_if(stores->by_serial, [](const auto &entry) {
        return entry.second.named.expired();
    });
}

VkBuffer gl_draw_store(gl_draw_stores_t *stores, const gl_frame_store_p &store) {
    gl_draw_store_t &made = stores->by_serial[store->serial];
    if (!made.buffer) {
        made.named = store;
        made.buffer = vku::buffer_t::create(stores->dev, std::max<size_t>(store->size, 1),
                VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT
                        | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_SHARING_MODE_EXCLUSIVE,
                VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    }
    return made.buffer->vk_buff;
}

bool gl_draw_store_fits(const gl_draw_stores_t &stores, const gl_frame_block_t &block) {
    const VkDeviceSize step = block.storage ? stores.storage_step : stores.uniform_step;
    return block.store_offset % step == 0;
}

void gl_draw_store_write(gl_draw_stores_t *stores, const gl_draw_buffers_t &buffers,
        VkCommandBuffer cbuff, const gl_frame_write_t &write) {
    const VkBuffer store = gl_draw_store(stores, write.store);
    VkBufferCopy region{};
    VkBuffer from = VK_NULL_HANDLE;
    region.srcOffset = gl_draw_buffers_find(buffers, write.data, &from);
    region.dstOffset = write.offset;
    region.size = write.data.size;
    keep_apart(cbuff, store, true);
    vkCmdCopyBuffer(cbuff, from, store, 1, &region);
    keep_apart(cbuff, store, false);
}

void gl_draw_stores_uninit(gl_draw_stores_t *stores) {
    *stores = gl_draw_stores_t();
}
