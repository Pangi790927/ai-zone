tests
=====

This directory holds the tests. A test is a Lua file that the program itself runs when it is started
with `--test <file>`. The program then never shows its window and does not wait for the screen
between frames, so a test run does not disturb the desktop, and everything a test writes goes under
`../test_run/`.

```
./run.sh --test            # builds, then runs every test of lua/
./run.sh --test camera     # runs only the tests whose file name contains "camera"
./run.sh --test-bar         # runs every test of bar/, each on a match of Beyond All Reason
./run.sh --test-gl          # runs gl/ and then bar/, in the program with the OpenGL layer
./run.sh --bench            # measures the frames of the matches of bench/; it is no test
```

A test of `bar/` runs in a directory of its own under `../build/`, whose settings `run.sh` forgets
before each test, so every match starts on the default settings of Beyond All Reason and nothing a
match played by hand left behind reaches a test. 02-12-2026

`run.sh` prints PASS or FAIL for each test, keeps each test's output in `test_run/<name>.log`, and
exits with 1 when a test failed.

| Path                | What it does                                                               |
|---------------------|----------------------------------------------------------------------------|
| `harness.lua`       | It is what a test uses to drive the game: a scripted keyboard and mouse,   |
|                     | frames with a fixed step of time, checks that are counted, and the reading |
|                     | of pixels from a saved frame.                                              |
| `lua/camera.lua`    | It checks that the keys move the camera in both modes and that the mouse   |
|                     | turns it only while locked.                                                |
| `lua/selection.lua` | It checks selecting by a click, by a rectangle and with Control, and saves |
|                     | two frames.                                                                |
| `lua/move.lua`      | It checks that a squad ordered to a place slides to rest there in its      |
|                     | arrangement, and saves two frames.                                         |
| `lua/window.lua`    | It checks the real mouse and window functions, the game's own loop, and    |
|                     | that the swapchain follows the window when its size changes.               |
| `lua/map.lua`       | It checks that the mock map is not flat, has no edges and does not jump,   |
|                     | that troops stand on it, and that the flat map has one height everywhere;  |
|                     | it saves one frame.                                                        |
| `lua/lua.lua`       | It checks that the game's Lua rounds a fraction down where a whole number  |
|                     | is wanted.                                                                 |
| `bar/scene.lua`     | It starts a match of Beyond All Reason inside the program, checks that the |
|                     | match makes its steps and that its two commanders stand on the flat map    |
|                     | where the start script puts them, and saves one frame. It needs the        |
|                     | program that has RecoilEngine in it. In the program with the OpenGL layer  |
|                     | it also checks that Recoil's view has the size of the window, that draws   |
|                     | are replayed, with and without programs, that programs translate, that     |
|                     | view and draws follow a new size, and, from a near view, that the          |
|                     | commander's model is drawn. It checks that the grid lies where Recoil's    |
|                     | camera puts it, that the commander hides the grid behind it, and that a    |
|                     | ring BAR draws lies at its distance.                                       |
| `bar/play.lua`      | It plays a match with a scripted keyboard and mouse: it moves the camera,  |
|                     | selects by a click and by a rectangle, orders a walk, builds, presses      |
|                     | bound keys, types chat and a command, opens a window made with RmlUi, and  |
|                     | leaves. In the older program it only starts the match.                     |
| `bar_play.lua`      | It is not a test: it holds the checks that `bar/play.lua` makes.           |
| `bar/sight.lua`     | It checks what BAR paints on the ground from the ground's depth: the sheet |
|                     | of a picked radar is a disc on the ground to its range, the lines of fog   |
|                     | lie beyond sight and radar, the copies of the map mirrored around it have  |
|                     | one shade, and the lamp of the commander lights the ground before it.      |
| `bar/far.lua`       | It checks that a unit keeps its colour seen from afar, and that the ground |
|                     | and a unit are faded by the formula of Recoil's fog.                       |
| `bench/calm.lua`    | It is not a test: `./run.sh --bench` runs it to measure the frames of a    |
|                     | calm match, two commanders on the flat map seen from afar.                 |
| `bench/busy.lua`    | It is not a test: `./run.sh --bench` runs it to measure the frames of a    |
|                     | fight of some 110 units seen from near. Its start script is                |
|                     | `../data/recoil/bench_busy.txt`.                                           |
| `bench_match.lua`   | It is not a test: it times every frame over a fixed number of steps of a   |
|                     | match, on the graphics preset and the size of the window that the          |
|                     | environment names, and prints the frames a second, the mean of each part   |
|                     | of a frame and the costliest OpenGL functions.                             |
| `bar_view.lua`      | It is not a test: it brings Recoil's camera to a place and reads patches   |
|                     | of a saved frame for the tests of `bar/`.                                  |
| `bar_sight.lua`     | It is not a test: it holds the checks of the fog lines, the mirrored       |
|                     | copies and the lamp that `bar/sight.lua` makes.                            |
| `bar_radar.lua`     | It is not a test: it holds the checks of the radar's sheet that            |
|                     | `bar/sight.lua` makes.                                                     |
| `bar_far.lua`       | It is not a test: it holds the checks that `bar/far.lua` makes.            |
| `bar_buffers.lua`   | It is not a test: it checks that the pictures a game reads the ground from |
|                     | were filled in the last frame.                                             |
| `bar_ground.lua`    | It is not a test: it holds the checks of the ground in a frame of a match, |
|                     | which the two tests of `bar/` use.                                         |
| `bar/effects.lua`   | It starts a match in which two groups of units are given and fight, checks |
|                     | that some die, and saves two frames. Its start script is                   |
|                     | `../data/recoil/bar_effects.txt`.                                          |
| `gl/shapes.lua`     | It draws a triangle, squares, an outline and squares of both windings      |
|                     | through the OpenGL layer and reads their pixels in the saved frame.        |
| `gl/texture.lua`    | It checks plain and compressed textures drawn through the layer, texel by  |
|                     | texel.                                                                     |
| `gl/blend.lua`      | It checks the scissor box, the depth test and blending, which gives        |
|                     | OpenGL's own mix between two draws of OpenGL.                              |
| `gl/targets.lua`    | It checks drawing into textures: that a texture keeps what was drawn into  |
|                     | it, that a frame is replayed once, depth and stencil on a target, and      |
|                     | copies between targets.                                                    |
| `gl/programs.lua`   | It checks draws with shader programs: buffers, indices, instances,         |
|                     | samplers, blocks, buffers and values rewritten between two draws, the old  |
|                     | dialect, and what a program answers when asked.                            |
| `gl/stores.lua`     | It checks large blocks of storage that are kept on the card: each draw     |
|                     | sees the bytes written before it.                                          |
| `gl/kinds.lua`      | It checks textures that are cubes, solids, depth or have smaller levels,   |
|                     | faces of a cube as targets, and two colour targets at once.                |
| `gl/geometry.lua`   | It checks programs with a geometry stage.                                  |
| `gl/shading.lua`    | It checks the lighting and the fog of the old style, and a program that    |
|                     | reads the lights.                                                          |
| `gl/formats.lua`    | It checks colours beyond 8 bits in targets and in given pixels, and        |
|                     | compressed textures.                                                       |
| `gl/levels.lua`     | It checks smaller levels of drawn textures, copies of depth, targets of    |
|                     | depth alone and with samples, and points.                                  |
| `gl/text.lua`       | It draws glyphs the way Recoil's font renderer draws them and checks them  |
|                     | texel by texel.                                                            |
| `gl/ground.lua`     | It checks the ground put into several pictures and a depth picture: the    |
|                     | depth equals the window's, a place rebuilt from it is the ground's, and    |
|                     | the facing, the colour and the fog are right.                              |
| `gl/window.lua`     | It checks OpenGL's window: the stencil test, a clear limited to a box,     |
|                     | opaque colours, copies out of it, and that it follows a new size.          |
| `gl/matrix.lua`     | It checks the matrix stack and stored drawings of the layer.               |

## Adding a test

A new file in `lua/` is picked up by its name. It returns a function that receives the game (see
`game` in `../scripts/main.lua`) and returns true when everything it checked held. A frame is saved
by giving `harness.frames` a path; the picture is a PPM file.
