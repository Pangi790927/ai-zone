includes
========

This directory holds the headers of the project.

## The files of a feature

A feature is made of the files below. They are shown for a feature named `map`.

| Part                | How many    | Where it lives                                              |
|---------------------|-------------|-------------------------------------------------------------|
| header              | exactly one | `map.h`, in this directory. It is the main header of the    |
|                     |             | feature.                                                    |
| inner include files | one or many | `map/`, the folder named after the header without its `.h`. |
| pre include         | none or one | `map/pre_map.h`. It is an internal file for the objects of  |
|                     |             | the feature: it holds their private part, so that the       |
|                     |             | private part stays out of the main header.                  |
| source files        | one or many | `../src/map/`                                               |

## Composers

A header that registers something with the composer of utils, a type or functions for Lua, is a
composer and is named `<name>_composer.h`; its source file is `../src/<name>/<name>_composer.cpp`. A
composer that registers a type is included through `bar_like_composer.h` only, which keeps the types
in one order for every source file.

## The headers

| Header                     | What it declares                                                   |
|----------------------------|--------------------------------------------------------------------|
| `bar_like_composer.h`      | It brings the composer of utils and every composer type of         |
|                            | bar-like in one fixed order. Every source file includes it, and a  |
|                            | header that registers a type is added to its list.                 |
| `bar_like_composer_base.h` | It is the first part of that list: the composer of utils and the   |
|                            | type of Recoil's objects. A source file of Recoil reads only this  |
|                            | part.                                                              |
| `app_composer.h`           | The options of a run, and what Lua asks about the run: testing,    |
|                            | whether the program was started with a match, the map and the      |
|                            | place on it that the command line names, the directory it was      |
|                            | started in, time, the yield between frames.                        |
| `input_composer.h`         | The functions Lua gets for the window, for a test's scripted       |
|                            | devices, and for handing the devices to RecoilEngine. Its inner    |
|                            | header is in `input_composer/`.                                    |
| `recoil_composer/`         | The inner header of the bridge for the textures of the ground.     |
| `camera_composer.h`        | `camera_t`, the eye the world is drawn from.                       |
| `map_composer.h`           | The maps, each of which is a ground: `flat_map_t`, with one height |
|                            | everywhere, and `hill_map_t`, the map of hills. `moved_ground_t`   |
|                            | is a ground that answers as another ground answers a distance      |
|                            | further on.                                                        |
| `recoil_object_composer.h` | The composer type that every object of RecoilEngine carries.       |
| `recoil_composer.h`        | The bridge to the engine of RecoilEngine linked into the program:  |
|                            | the functions that start Recoil, let it make one step, stop it and |
|                            | read its units, `recoil_look_at`, which brings the camera of the   |
|                            | match to a place, and `recoil_map_t`, the map Recoil is given.     |
| `recoil_unit_composer.h`   | `recoil_unit_t`, the handle a script holds of one unit of Recoil,  |
|                            | and the Lua functions of the bridge.                               |
| `gl_layer.h`               | What the rest of bar-like asks of the OpenGL layer. Its inner      |
|                            | headers are in `gl_layer/`; one of them, `gl_frame.h`, declares    |
|                            | the recorded frames, the pictures they draw into and the queue     |
|                            | that the layer hands to the renderer.                              |
| `gl_glsl/`                 | The inner header of the translator of GLSL. What the translator    |
|                            | offers is declared in `gl_layer/gl_glsl.h`.                        |
| `gl_draw_composer.h`       | The Lua functions that replay OpenGL's recorded frame with Vulkan. |
|                            | Its inner headers are in `gl_draw/`.                               |
| `ground_pieces_composer.h` | `ground_pieces_t`, which chooses the pieces of the ground a view   |
|                            | shows, keeps them on the card and records their draws. Its inner   |
|                            | header is in `ground_pieces_composer/`.                            |
| `vku_extra_composer.h`     | The Vulkan pieces that the composer of utils does not expose yet.  |
| `vulkan_compat.h`          | The Vulkan constants that this machine's headers are too old to    |
|                            | have.                                                              |
| `general_macros.h`         | The macros that the whole project uses. It is still empty.         |
