scene
=====

The scene is the first thing the game shows: a grid on the ground, a camera that flies over it, and
a few small troops that the mouse selects. It exists so that there is something to see and to move
through while the map is studied.

## Status

The scene works in the tests, which check the camera, the selection, the move order and a resized
window, and save frames that were looked at. It ran once in a visible window and stopped on a stale
swapchain, which is mended; what a human sees and feels in it is not recorded yet. 29-11-2026

Started with `--bar`, the scene shows a match of Beyond All Reason. In the program without the
OpenGL layer only the grid on the flat map is drawn, from the view of Recoil's camera. In the
program with the layer the scene is the ground under what BAR draws itself: its units, its marks and
its interface. The scene draws no boxes there. The keys and the mouse go to BAR, the Escape key
included, and the camera is Recoil's; closing the window leaves. See `../opengl/README.md`.
01-12-2026

## Controls

| Input                 | What it does                                                             |
|-----------------------|--------------------------------------------------------------------------|
| W, A, S, D            | The camera moves forward, left, back and right, level with the ground.   |
| Space, left Shift     | The camera rises and sinks.                                              |
| E                     | The camera switches between its two modes; it starts unlocked.           |
| mouse, locked         | The cursor is hidden and moving the mouse turns the camera.              |
| mouse, unlocked       | The cursor is free. A left click selects the troop under it, and         |
|                       | dragging the left button selects the troops inside the rectangle.        |
| right click, unlocked | The selected troops go to the clicked place of the ground, keeping their |
|                       | arrangement.                                                             |
| left Control          | A selection made while it is held adds to the selected troops instead of |
|                       | replacing them.                                                          |
| Escape                | The game ends.                                                           |

## How it is built

| Part       | Where                         | What it does                                        |
|------------|-------------------------------|-----------------------------------------------------|
| frame      | `scripts/main.lua`            | It runs one frame: input, camera, selection,        |
|            |                               | orders, the world's time, drawing.                  |
| world      | `scripts/world.lua`,          | The scene asks one module for the ground, for the   |
|            | `scripts/world_own.lua`,      | things that stand on it, for their size, for time   |
|            | `scripts/world_bar.lua`       | to pass and for a group to be sent somewhere. Two   |
|            |                               | worlds answer: the game of bar-like itself, with    |
|            |                               | the mock map and the troops, and Beyond All Reason  |
|            |                               | on RecoilEngine's engine, whose things are Recoil's |
|            |                               | units.                                              |
| ground     | `interfaces/ground.h`,        | C++ answers how high the ground is at a place, from |
|            | `includes/map_composer.h`,    | a mock map; see `../map/README.md`.                 |
|            | `scripts/map.lua`             |                                                     |
| camera     | `includes/camera_composer.h`, | C++ holds the camera and makes its matrices; Lua    |
|            | `scripts/camera_ctl.lua`      | moves and turns it from the input.                  |
| troops     | `includes/troop_composer.h`,  | C++ holds each troop, with its place and its goal;  |
|            | `scripts/troops.lua`          | Lua makes the three starting squads and picks their |
|            |                               | colours.                                            |
| selection  | `scripts/selection.lua`       | Lua asks the camera where each troop is drawn and   |
|            |                               | compares that with the click or the rectangle.      |
| orders     | `scripts/orders.lua`          | Lua asks the camera for the point of the ground     |
|            |                               | under the cursor and gives each selected troop its  |
|            |                               | goal.                                               |
| simulation | `scripts/sim.lua`,            | Lua runs fixed steps, 30 to a second; in each, the  |
|            | `includes/mover_composer.h`   | mock mover in C++ pulls every moving troop toward   |
|            |                               | its goal against a drag, so it slides to rest       |
|            |                               | there, and puts it on the ground.                   |
| shapes     | `includes/shapes_composer.h`  | C++ writes the vertices of the grid, which lies on  |
|            |                               | the ground, of a troop's box and of the rectangle's |
|            |                               | outline.                                            |
| drawing    | `scripts/render.lua`,         | Lua records the draws of a frame on the Vulkan      |
|            | `data/render.yaml`            | objects that the config declares.                   |

## Decisions

- 29-11-2026: Lua drives the frame. The config declares the Vulkan objects, Lua runs the loop, the
  camera and the selection, and bar-like's own C++ gives Lua the helpers that utils lacks.
- 29-11-2026: E changes only what the mouse does. In both modes the keys move the camera the same
  way, and unlocking keeps the direction the camera had; nothing snaps to a strategy view.
- 29-11-2026: This step has selection only. Menus come later; utils has a C++ bridge for Dear ImGui
  on Vulkan and no Lua bindings for it.
- 29-11-2026: Shift lowers the camera, so adding to a selection is on Control.
- 29-11-2026: The mover is a mock, asked for as a simple stand-in for the path finder: a force
  toward the goal and a slide to rest. No slope slows a troop and no other troop is in its way, so
  troops pass through each other.
- 29-11-2026: The simulation advances in fixed steps of 1/30 of a second, apart from the drawn
  frames, as the multiplayer target needs.
- 29-11-2026: Every shape is drawn from one small vertex buffer with a matrix and a tint as push
  constants, one draw per troop. It is simple and enough for a few dozen troops.
- 02-12-2026: A frame is handed to the card and not waited for; the next frame waits for it before
  it records anything, and a frame that is saved is waited for at once.

## History

- 29-11-2026: The scene was written from the request for a grid, the two camera modes and some
  troops to select.
- 29-11-2026: The move order, the fixed simulation step and the mock mover were added.
- 29-11-2026: A stale swapchain no longer ends the game: the frame is drawn or skipped and the
  swapchain is made again before the next one.
- 30-11-2026: The grid, the troops and the clicks moved from a flat plane onto the mock map.
- 02-12-2026: The ground got a filled surface, built from what builds the grid. The lines are drawn
  over it a little nearer to the eye and write no depth. The world says the colour of the surface.
