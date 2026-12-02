skeleton
========

The skeleton is what lets the project build, run and be tested before any feature exists. Its
requests were first written as notes inside the files themselves; this folder gathers them.

## Status

The game builds, starts and passes its tests. 29-11-2026

| Item                        | What it does                                         | State |
|-----------------------------|------------------------------------------------------|-------|
| `run.sh`                    | The script builds the program with the OpenGL layer  | works |
|                             | and starts Beyond All Reason on it; with             |       |
|                             | `--test-gl`, `--test-bar` or `--bench` it runs the   |       |
|                             | tests or the measurements instead, never showing a   |       |
|                             | window.                                              |       |
| `makefile`                  | The makefile builds the game and the sources of      | works |
|                             | utils it needs into `build/`, following the          |       |
|                             | makefiles of `~/workspace/math_writer`.              |       |
| `src/main.cpp`              | The entry point builds the composer state, parses    | works |
|                             | `data/render.yaml` and runs `co_main` on the state's |       |
|                             | coroutine pool. `co_main` awaits `lua_main`, because |       |
|                             | all the high level logic is in Lua.                  |       |
| `scripts/main.lua`          | The script holds the main coroutine, which runs      | works |
|                             | frames until the player leaves and yields to the     |       |
|                             | pool after each.                                     |       |
| rendering                   | Rendering uses the Vulkan code of                    | works |
|                             | `~/workspace/utils` through its composer: the        |       |
|                             | objects are declared in yaml and driven from Lua.    |       |
| `includes/general_macros.h` | The header holds the macros that the whole project   | empty |
|                             | uses.                                                |       |
| `tests/`                    | A test is a Lua file run by the program itself when  | works |
|                             | it is started with `--test <file>`, which never      |       |
|                             | shows the window.                                    |       |

## Open points

- The sketch of `main.cpp` made its own pool with `co::create_pool()`. The composer state already
  owns a pool, which the Lua coroutines run on, so `main` uses that one (`vc::luaw_get_pool`).
- A normal run has the Vulkan validation layer on, as the tests do. It costs speed, and nothing
  turns it off yet.

## Decisions

- 29-11-2026: The makefile follows the makefiles of `~/workspace/math_writer`. The first note named
  `~/workspace/math_utils`, which does not exist.
- 29-11-2026: The start script is `./run.sh`.
- 29-11-2026: The pre include of a feature is `includes/<name>/pre_<name>.h`, as
  `../../includes/README.md` describes.
- 29-11-2026: For now the work is done directly in the working directory, without a branch of its
  own. Proposals will carry the work later.
- 29-11-2026: The tests run in a hidden `--test` mode: the window is never shown, the input is
  scripted, and what a test writes goes under `test_run/`. This is the mechanism of math_writer that
  the first note asked for.
- 29-11-2026: Object files go under `build/obj/`, the ones of utils too, so a build writes nothing
  into the utils directory.
- 29-11-2026: Composers are named as composers: `troop_composer.h`, not `troop.h`.

## History

- 29-11-2026: The notes spread through the first files were gathered into this folder.
- 29-11-2026: The makefile, `run.sh`, the entry point and the test mode were written, together with
  the scene.
- 30-11-2026: The build moved to C++23, Lua is compiled to round a fraction down where a whole
  number is wanted, and `make recoil-check` compiles the bridged files of RecoilEngine.
- 30-11-2026: `interfaces/game_object.h` was removed on request. The camera and the troop hold their
  own x, y and z, and every object derives from `vc::object_t` directly.
