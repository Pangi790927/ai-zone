#ifndef BAR_LIKE_COMPOSER_BASE_H
#define BAR_LIKE_COMPOSER_BASE_H

/**
 * @file bar_like_composer_base.h
 * This header brings the composer of utils and the one composer type that the code of
 * RecoilEngine carries. It is the first part of bar_like_composer.h, and it is all that a
 * source file of Recoil reads of bar-like. A type's id is counted from the order in which a
 * source file reads the registrations, so Recoil's type stands ahead of every type of the game
 * of bar-like: the game's types can then change without Recoil's files being compiled again.
 * 01-12-2026
 *
 * A source file of bar-like includes bar_like_composer.h and never this header alone.
 */

/* The coroutine component comes right after virt_composer.h and before any header that
registers types, which is also the order the makefile gives to the source files of utils.
29-11-2026 */
#include "virt_composer.h"
#include "virt_composer_coroutines.h"
#include "vulkan_composer.h"

namespace vc  = virt_composer;
namespace vku = vulkan_utils;
namespace vkc = vulkan_composer;

#include "recoil_object_composer.h"

#endif
