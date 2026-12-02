#ifndef VULKAN_COMPAT_H
#define VULKAN_COMPAT_H

/**
 * @file vulkan_compat.h
 * This header declares the Vulkan constants that utils names and that the Vulkan headers of this
 * machine (version 1.4.309) are too old to have. The makefile includes it ahead of every source
 * file, the ones of utils too. 29-11-2026
 *
 * Each constant sits in the namespace of the utils code that names it, so with newer Vulkan
 * headers it only hides the header's own constant of the same value and nothing has to change.
 * The values are the ones of the Vulkan headers 1.4.321. Once the machine's headers have all
 * three, this file and its line in the makefile can go.
 */

#include <vulkan/vulkan_core.h>

namespace vulkan_utils {

constexpr VkQueueFlagBits VK_QUEUE_DATA_GRAPH_BIT_ARM = (VkQueueFlagBits)0x00000400;

}

namespace virt_composer {

constexpr VkImageUsageFlagBits VK_IMAGE_USAGE_TENSOR_ALIASING_BIT_ARM =
        (VkImageUsageFlagBits)0x00800000;
constexpr VkImageUsageFlagBits VK_IMAGE_USAGE_TILE_MEMORY_BIT_QCOM =
        (VkImageUsageFlagBits)0x08000000;

}

#endif
