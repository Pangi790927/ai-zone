bar-like
========

bar-like is a game engine written from scratch that learns from RecoilEngine, the engine of Beyond
All Reason (BAR). It is built around a map of our own, and infinite maps are one of its principal
targets; diverse objects on the map, such as houses and vegetation, are the second. The far target
is that bar-like can take Recoil's place under BAR, through a layer that speaks Recoil's Lua API.

RecoilEngine and the BAR game are cloned beside this directory, in `../RecoilEngine` and
`../Beyond-All-Reason`, as references to read; git ignores them. The game builds on
`~/workspace/utils` (the composer, Vulkan, Lua) and `~/workspace/co-lib` (coroutines), which the
makefile reaches as `../../../utils`.

This README is the entry point of the project, and it points to every other README.

## Rules

- `make recoil-gl` builds RecoilEngine's windowed flavour from the clone beside bar-like, and
  `./run.sh` then builds bar-like and starts Beyond All Reason on it, inside our program and in our
  window, drawn through the OpenGL layer of bar-like and played with the mouse and the keys;
  `./run.sh --bar` does the same. `./run.sh --test-gl` runs the tests of that layer, the tests that
  need no match and the tests on a match with that program, without showing a window. `make recoil`
  builds Recoil's flavour without a window, and `./run.sh --test-bar` runs the tests on a match with
  the older program made from it. A test run makes no sound, does not wait for the screen and leaves
  the real mouse and keyboard alone. The tests on a match run in directories of their own under
  `build/` and start on the default settings of Beyond All Reason, apart from the directory and the
  settings of a match played with `./run.sh`. `./run.sh --bench` measures how long a frame of a
  match takes, in a calm scene and in a fight, on the default settings of Beyond All Reason and on
  its lowest preset, without showing a window; `BL_BENCH_SIZE=1920x1200` before it sets the size of
  the window. `./run.sh --map hills` starts the match on the map of hills in place of the flat map,
  and `--place <x> <z>` after it starts it on another part of the map; the two come before any other
  word, `--bench` included.
- The layout below stays as it is, and each element gets its own subdirectory inside it, for example
  `src/map/` or `src/debugging/`.
- The READMEs stay small and clean.
- The instructions in `human/` prevail over every other documented decision.

## Layout

| Path                     | What it holds                                                         |
|--------------------------|-----------------------------------------------------------------------|
| `human/README`           | The human's own instructions live here. An AI never alters them.      |
| `design/README.md`       | Each feature has a folder here that records its status, progress,     |
|                          | history and decisions.                                                |
| `docs/README.md`         | Reference documentation of other projects, such as Vulkan, is kept    |
|                          | here.                                                                 |
| `src/README.md`          | The `.cpp` files live here, and its README describes the code at a    |
|                          | high level.                                                           |
| `includes/README.md`     | The headers live here, and its README states which files make up a    |
|                          | feature.                                                              |
| `interfaces/README.md`   | The interfaces that features share with each other live here.         |
| `recoil/README.md`       | The files of RecoilEngine that bar-like owns live here as copies, the |
|                          | changed ones and the ones it will change, with the ledger that lists  |
|                          | them.                                                                 |
| `recoil_seams/README.md` | The headers that bar-like puts in the place of headers of             |
|                          | RecoilEngine live here.                                               |
| `scripts/README.md`      | The Lua scripts live here; they hold the high level logic of the      |
|                          | game.                                                                 |
| `shaders/README.md`      | The GLSL shaders live here.                                           |
| `data/README.md`         | The config of the Vulkan objects lives here, with the assets and      |
|                          | anything else that counts as data.                                    |
| `tests/README.md`        | The tests live here; they are Lua files that drive the game with a    |
|                          | scripted keyboard and mouse.                                          |
| `build/`                 | The build output goes here; git ignores it.                           |
| `test_run/`              | The logs and the saved frames of the tests go here; git ignores it.   |
| `makefile`               | The makefile builds the program with the OpenGL layer,                |
|                          | `build/bar-like-gl`, and the older one without a window,              |
|                          | `build/bar-like-recoil`.                                              |
| `run.sh`                 | The script builds bar-like and then starts Beyond All Reason on it or |
|                          | runs the tests.                                                       |
