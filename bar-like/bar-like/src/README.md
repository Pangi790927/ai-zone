src
===

This directory holds the `.cpp` files of the project. `main.cpp` stays at its top, and each feature
gets a subdirectory of its own. This README gives the high level description of the code.

The program is thin: `main.cpp` builds the composer state of utils, lets every feature register what
it gives to Lua, parses `../data/render.yaml`, and then runs the Lua `main` as a coroutine. The
features below are what C++ adds for Lua to use.

| Path           | What it does                                                                    |
|----------------|---------------------------------------------------------------------------------|
| `main.cpp`     | The entry point registers the features, parses the config and runs the Lua main |
|                | on the coroutine pool.                                                          |
| `app/`         | It reads the command line, hides the window for a test, and gives Lua the time, |
|                | a variable of the environment and the yield between frames.                     |
| `input/`       | It gives Lua the mouse, the cursor mode and the window's size and close         |
|                | request. It keeps the events the window received, or a test's scripted ones,    |
|                | hands them to RecoilEngine, and serves on the window what Recoil asks of it.    |
| `camera/`      | It moves and turns the camera and makes its matrices.                           |
| `troop/`       | It makes troops.                                                                |
| `mover/`       | It moves troops toward their goals. It is a mock that stands where a real mover |
|                | and a path finder will be.                                                      |
| `map/`         | It holds the two maps: the mock, low hills given by a formula, and the flat     |
|                | one. Neither has edges.                                                         |
| `recoil/`      | It holds the bridge to RecoilEngine, compiled as Recoil's code is.              |
|                | `recoil_composer.cpp` starts Recoil's engine, lets it make one step at a time,  |
|                | stops it and reads its units, `recoil_input.cpp` hands it the keyboard and the  |
|                | mouse, `recoil_ground_textures.cpp` makes the textures of the ground,           |
|                | `recoil_ground_map.cpp` puts a ground of bar-like into the slot Recoil keeps    |
|                | its map in, `recoil_ground_drawer.cpp` is the object Recoil asks to draw the    |
|                | ground, `recoil_log.cpp` lets a test watch Recoil's log, and `recoil_lua51.cpp` |
|                | makes a Lua state of Recoil look like Lua 5.1 to its scripts.                   |
|                | `recoil_absent.cpp` stands in for the bridge in the program that is linked      |
|                | without Recoil.                                                                 |
| `recoil_unit/` | It gives Lua the bridge to RecoilEngine, and keeps a handle for every unit of   |
|                | Recoil that is alive. It is compiled as a file of bar-like is.                  |
| `gl/`          | It holds the OpenGL layer: our own definition of every OpenGL function that     |
|                | Recoil reaches, a model of the OpenGL state that answers what is asked, the     |
|                | record of the draws, clearings and copies of every frame, old-style or with a   |
|                | shader program, aimed at the window or at a texture, with the contents of       |
|                | buffers as they stood, and the count and the time of every call. It keeps what  |
|                | runs of indices fetch and the vertices gathered from old-style arrays, so that  |
|                | a draw that repeats reads nothing again. It also stands in for all of SDL but   |
|                | sound, and holds the scenes the tests draw. It is linked only into              |
|                | `build/bar-like-gl`; `gl_absent.cpp` stands in for it elsewhere. See            |
|                | `../design/opengl/README.md`.                                                   |
| `gl_glsl/`     | It translates the GLSL of an OpenGL program to SPIR-V with glslang and tells    |
|                | what the program reads. It knows neither the state of OpenGL nor Vulkan.        |
| `gl_draw/`     | It replays every frame the OpenGL layer recorded, once, with Vulkan, into       |
|                | pictures that persist. It keeps the picture the scene of bar-like is drawn      |
|                | into, puts it into OpenGL's picture where the ground belongs, puts the ground   |
|                | alone into Recoil's pictures of the unlit ground, and shows the picture of      |
|                | OpenGL's window.                                                                |
| `shapes/`      | It writes the vertices of the shapes the game draws.                            |
| `vku_extra/`   | It adds the Vulkan pieces that the composer of utils lacks.                     |
