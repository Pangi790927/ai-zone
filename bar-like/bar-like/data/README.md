data
====

This directory holds the assets of the game and anything else that counts as data.

| Path                     | What it holds                                                         |
|--------------------------|-----------------------------------------------------------------------|
| `render.yaml`            | This config declares every Vulkan object the game draws with, and     |
|                          | names the shaders of `../shaders` and the Lua script that drives      |
|                          | them. The program parses it at start. It declares the shaders of the  |
|                          | ground, how a vertex of a piece of the ground is laid out and the two |
|                          | pipelines the ground is drawn with; the shaders of the OpenGL layer   |
|                          | are declared here as well.                                            |
| `recoil/bar_effects.txt` | This start script is the one below with two groups of hostile units   |
|                          | given at the start; the test of effects uses it.                      |
| `recoil/bar_play.txt`    | This start script gives the player three more units; the test that    |
|                          | plays uses it.                                                        |
| `recoil/bench_busy.txt`  | This start script gives two hostile groups of some forty units each   |
|                          | beside the player's commander, with towers and buildings, and fresh   |
|                          | units three more times; `run.sh --bench` measures the frames of that  |
|                          | fight.                                                                |
| `recoil/bar_flat.txt`    | This is the start script that RecoilEngine reads to start a match of  |
|                          | Beyond All Reason on a map of bar-like; `run.sh` gives it to the      |
|                          | engine.                                                               |
| `recoil/layouts/`        | Each file in it lists the units of a base that was built by hand in a |
|                          | match, as the game listed them: the kind of each unit, its team, its  |
|                          | place and the way it faces. A start script that gives the units can   |
|                          | be made from such a list; nothing makes one yet.                      |
| `recoil/maps/`           | Each directory in it describes a map of bar-like to RecoilEngine, in  |
|                          | the form Recoil reads the description of any map. `bar_like_flat.sdd` |
|                          | is told for every map of bar-like, flat or not: a name, that          |
|                          | explosions do not dig into the ground, that the map has no plane of   |
|                          | water, which also keeps the game from drawing mirrored copies of the  |
|                          | map around it, and where two teams start. It holds no heights; those  |
|                          | come from the ground of bar-like.                                     |
