utils gaps
==========

bar-like builds on `~/workspace/utils`, and this folder lists what bar-like had to add or work
around because utils does not have it yet. Nothing in utils was changed. Each row is a candidate for
a proposal to utils, after which the bridge in bar-like can go.

## Status

The gaps below were met while the scene was written. 29-11-2026

| What is missing                                 | How bar-like bridges it                        |
|-------------------------------------------------|------------------------------------------------|
| The Vulkan headers of this machine (1.4.309)    | `includes/vulkan_compat.h` declares the three  |
| lack three constants that `vulkan_utils.h` and  | constants, and the makefile reads it ahead of  |
| `vulkan_composer.h` name, so utils' Vulkan code | every source file.                             |
| does not compile here as it is.                 |                                                |
| `virt_composer.h` does not include its          | The makefile reads `virt_composer.h` and       |
| coroutine component yet. The component          | `virt_composer_coroutines.h` ahead of every    |
| registers a type, so every source file must     | source file, and gives `LUA_IMPL` to           |
| read it at the same place or the type ids       | `virt_composer.cpp` itself.                    |
| disagree.                                       |                                                |
| The composer gives Lua the keys only: no mouse  | `src/input/` registers them as `vc.mouse_pos`, |
| position, mouse buttons, cursor mode, window    | `vc.mouse_button`, `vc.set_cursor_mode`,       |
| size or close request.                          | `vc.window_size`, `vc.set_window_size` and     |
|                                                 | `vc.window_should_close`.                      |
| A swapchain made from yaml cannot choose its    | `src/vku_extra/` adds the config type          |
| present mode or be made readable.               | `bl::swapchain_t` with `m_vsync` and           |
|                                                 | `m_readable`.                                  |
| `begin_rpass_clear`, `set_line_width` and       | `src/vku_extra/` binds them.                   |
| `copy_swc_img_to_buff` of the command buffer    |                                                |
| are not bound to Lua.                           |                                                |
| Lua cannot write numbers into a memory block,   | `src/vku_extra/` adds `vc.write_f32`.          |
| such as the push constants.                     |                                                |
| Nothing remakes the swapchain and what hangs on | `src/vku_extra/` adds `vc.swapchain_rebuild`.  |
| it after the window changed size.               |                                                |
| `aquire_next_img` and `present` throw when      | `src/vku_extra/` adds `vc.acquire_image` and   |
| Vulkan answers that the swapchain is suboptimal | `vc.present_image`, which report a stale       |
| or out of date, which is what a resized window  | swapchain instead, and `scripts/render.lua`    |
| answers; a suboptimal acquire has in fact       | rebuilds it before the next frame.             |
| succeeded.                                      |                                                |
| A picture read back from the swapchain cannot   | `src/vku_extra/` adds `vc.save_ppm`.           |
| be saved to a file.                             |                                                |
| `VK_ASSERT` compiles only inside the namespace  | `src/vku_extra/` checks Vulkan results with a  |
| of utils.                                       | small function of its own.                     |
| `vc.signal_close` is a TODO that only prints.   | The Lua loop asks `vc.window_should_close` and |
|                                                 | the Escape key itself.                         |

## Decisions

No decision is recorded yet.

## History

- 29-11-2026: The list was written with the scene.
- 29-11-2026: The first run in a visible window ended after 15 seconds, when acquiring a picture
  answered VK_SUBOPTIMAL_KHR. The row about a stale swapchain was added with its bridge.
