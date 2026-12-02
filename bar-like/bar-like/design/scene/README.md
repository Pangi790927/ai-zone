scene
=====

The scene is what bar-like draws itself: the ground with its grid. Beyond All Reason draws its
units, its marks and its interface over it, through the OpenGL layer (see `../opengl/README.md`).

## Status

In the program with the OpenGL layer the scene is the ground under what BAR draws. It is drawn from
the view of Recoil's camera into a picture of its own, which the layer puts where Recoil draws its
ground. The keys and the mouse go to BAR, the Escape key included, and closing the window leaves. In
the older program without the layer only the ground is drawn. A program started without a match
shows the ground alone; the tests that need no match run that way. The scene began as a small game
of bar-like's own, with troops, a free camera, selection and orders, which was removed on
02-12-2026. 02-12-2026

## How it is built

| Part    | Where                        | What it does                                        |
|---------|------------------------------|-----------------------------------------------------|
| frame   | `scripts/main.lua`           | It runs one frame: the input, one turn of the       |
|         |                              | world, drawing.                                     |
| world   | `scripts/world.lua`          | It holds the flat map, the camera and the match of  |
|         |                              | Beyond All Reason: it starts RecoilEngine, lets it  |
|         |                              | make one turn a frame, reads its units and brings   |
|         |                              | the camera to the view Recoil draws from.           |
| ground  | `interfaces/ground.h`,       | C++ answers how high the ground is at a place, from |
|         | `includes/map_composer.h`    | the flat map; see `../map/README.md`.               |
| camera  | `includes/camera_composer.h` | C++ holds the camera and makes its matrices.        |
| shapes  | `includes/shapes_composer.h` | C++ writes the vertices of the grid and of the      |
|         |                              | surface of the ground.                              |
| drawing | `scripts/render.lua`,        | Lua records the draws of a frame on the Vulkan      |
|         | `data/render.yaml`           | objects that the config declares.                   |

## Decisions

- 29-11-2026: Lua drives the frame. The config declares the Vulkan objects, Lua runs the loop, and
  bar-like's own C++ gives Lua the helpers that utils lacks.
- 02-12-2026: A frame is handed to the card and not waited for; the next frame waits for it before
  it records anything, and a frame that is saved is waited for at once.
- 02-12-2026: The small game is gone, on the user's word that bar-like is only ever a program with
  Recoil in it. With it went the troops, the mock mover, the hill map, the free camera with its two
  modes, selection, orders and the simulation in fixed steps, and the decisions that were about
  them. One module, `scripts/world.lua`, is the world.

## Open points

- The picture of the whole scene and the picture of the ground alone now hold the same draws, since
  nothing but the ground is in the scene. The OpenGL layer still asks for both.
- The comments at the head of `includes/bar_like_composer_base.h` and of
  `includes/recoil_object_composer.h` still speak of the game of bar-like. Every file of Recoil
  reads the two headers, so the wording is mended with the next change that recompiles all of
  Recoil.

## History

- 29-11-2026: The scene was written from the request for a grid, the two camera modes and some
  troops to select.
- 29-11-2026: The move order, the fixed simulation step and the mock mover were added.
- 29-11-2026: A stale swapchain no longer ends the game: the frame is drawn or skipped and the
  swapchain is made again before the next one.
- 30-11-2026: The grid, the troops and the clicks moved from a flat plane onto the mock map.
- 02-12-2026: The ground got a filled surface, built from what builds the grid. The lines are drawn
  over it a little nearer to the eye and write no depth. The world says the colour of the surface.
- 02-12-2026: The small game and the program without Recoil were removed: about 900 lines of Lua and
  C++ and two of its tests. The checks of the other four tests that are about what stays run in the
  program with the OpenGL layer.
