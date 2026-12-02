design
======

Each feature has its own folder in this directory. The folder records the feature's status,
progress, history and decisions, and whatever else explains how the feature came to be.

The instructions in `../human` prevail over anything written here.

## Features

| Folder          | Feature                                                      | Status         |
|-----------------|--------------------------------------------------------------|----------------|
| `skeleton/`     | The skeleton is what lets the project build, run and be      | works          |
|                 | tested: the makefile, `run.sh`, the entry point, the Lua     |                |
|                 | main script and the tests.                                   |                |
| `scene/`        | The scene is the first thing the game shows: a grid, a       | works in tests |
|                 | camera with two modes, and small troops that the mouse       |                |
|                 | selects.                                                     |                |
| `utils_gaps/`   | The gaps are what bar-like had to add or work around because | listed         |
|                 | utils does not have it yet; each is a candidate for a        |                |
|                 | proposal to utils.                                           |                |
| `map/`          | The map is our own, with infinite maps as a principal target | BAR plays on a |
|                 | of the project.                                              | flat one       |
| `recoil_api/`   | The plan of what bar-like does with each part of Recoil's    | laid out       |
|                 | Lua API, toward taking Recoil's place under BAR.             |                |
| `opengl/`       | BAR's own drawing reaches our window through an              | stage 4 done,  |
|                 | implementation of ours of the OpenGL functions, on our       | untried by     |
|                 | Vulkan renderer.                                             | hand           |
| `recoil_reuse/` | The plan of how bar-like reuses Recoil's code through        | BAR runs in    |
|                 | bridges, and the rules that keep it apart from our own.      | our window     |
