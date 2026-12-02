recoil api
==========

This folder holds the plan of what bar-like does with each part of the Lua API of RecoilEngine, the
API that Beyond All Reason (BAR) is written against. The far target is that bar-like can take
Recoil's place under BAR. The plan is laid out slice by slice: each slice of the API is presented,
and a rough verdict is recorded for it.

## Status

The API has 1,284 documented functions, and BAR's game code names 723 of them. All fifteen slices
have their verdict, so the plan is laid out; nothing of it is built. 29-11-2026

The counts come from `api_scan.py` in this folder, which reads the engine's documentation comments
and counts the names in BAR's Lua; they are text counts, close but not exact.

## The verdicts

| Word | What it means                                                             |
|------|---------------------------------------------------------------------------|
| same | We implement it with Recoil's meaning.                                    |
| ours | We design our own version, and a thin compatible layer sits on top of it. |
| stub | It exists and answers something harmless.                                 |
| drop | It is not provided.                                                       |

## The slices

An answer of "same for all" to a slice means that the suggestion made for each of its groups is
accepted, with any difference named beside it. The verdicts below are those suggestions.

| #  | Slice                          | Verdict                                                   |
|----|--------------------------------|-----------------------------------------------------------|
| 1  | Map and ground                 | ours: the map is our own and is decided later (see        |
|    |                                | `../map/README.md`); Recoil's ground functions become a   |
|    |                                | layer over it                                             |
| 2  | Game setup: teams, players,    | same: the game clock, the options, Recoil's model of      |
|    | options, rules parameters      | players, teams and ally teams, and the rules parameters.  |
|    |                                | stub: the cheat and developer switches, which answer      |
|    |                                | false at first, and the team statistics, which become     |
|    |                                | real with the economy                                     |
| 3  | Units: creating, destroying,   | same: making and removing units, lists and counts,        |
|    | reading their state            | identity and ownership, health and life stages, size and  |
|    |                                | shape, switches. same on the outside for the searches by  |
|    |                                | place, whose structure is ours and part of the map. stub  |
|    |                                | now and same later: carrying other units                  |
| 4  | Units: movement and physics    | same: reading and setting position and direction, the     |
|    |                                | heading arithmetic, `TestMoveOrder`, and the five         |
|    |                                | scripted-movement functions BAR uses. same names for the  |
|    |                                | movement tuning, whose numbers feed our own movement      |
|    |                                | code. stub: the other goal functions. drop: the 25 unused |
|    |                                | scripted-movement functions and the path requests from    |
|    |                                | Lua. The movers, the path finding and the crowding behind |
|    |                                | are ours; the path finder is of particular interest and   |
|    |                                | is studied later with the map                             |
| 5  | Orders and command queues      | same: giving orders, reading queues, the list of orders a |
|    |                                | unit accepts, the built-in orders by name and number,     |
|    |                                | factory queues, the order the player is about to give,    |
|    |                                | the tests, and the events. The behaviour of each order is |
|    |                                | ours to write, and it is expected to be the same as in    |
|    |                                | Recoil; for now troops can behave the same                |
| 6  | Economy and building           | same: metal and energy of a team and of a unit, building, |
|    |                                | stockpiles, reclaiming, and the events and vetoes of a    |
|    |                                | unit's life. same on the outside for placing a building;  |
|    |                                | where metal lies and where a building may stand are       |
|    |                                | answered by our map                                       |
| 7  | Weapons, projectiles, damage   | same: weapon state, direct damage, projectiles, shields   |
|    |                                | and experience, and the events and vetoes of combat. same |
|    |                                | name and a stub until our renderer draws them: the        |
|    |                                | effects fired from game logic. The twelve kinds of weapon |
|    |                                | BAR's units use are the list to reproduce                 |
| 8  | Sight: line of sight, radar,   | same: asking whether a place or a unit is seen, cloak and |
|    | cloak                          | stealth, overrides, sensor ranges and radar error, and    |
|    |                                | the events and vetoes of sight. The grids behind live in  |
|    |                                | our map. What the local camera shows belongs to the local |
|    |                                | side                                                      |
| 9  | Features (trees, wrecks)       | same for the functions; the objects behind them are ours, |
|    |                                | a kind of map object of which a Recoil feature is one use |
|    |                                | (see `../map/README.md`). stub: grass, and the drawing    |
|    |                                | functions until the renderer draws features               |
| 10 | Unit pieces and animation      | same: reading and changing pieces, calls into a unit's    |
|    | scripts                        | script, what a Lua unit script may do, and an interpreter |
|    |                                | for the compiled scripts that 912 of BAR's unit types     |
|    |                                | use. stub: model lights and preloading                    |
| 11 | Local player: camera, mouse,   | same: who the local player is, screen and world           |
|    | keys, selection                | conversions, mouse, keys and bindings, selection and      |
|    |                                | groups, screen and window, and the events of input. ours  |
|    |                                | underneath for the camera: our camera stays, and the      |
|    |                                | layer translates Recoil's camera state to and from it.    |
|    |                                | drop: the ten unused scripted-camera functions            |
| 12 | Local services: sound, chat,   | same: files inside the archives, settings, messages       |
|    | settings, files                | between the Lua sides, sound, chat and markers, timers,   |
|    |                                | program control, compression. same function for the text  |
|    |                                | commands to the engine, of which each is decided when its |
|    |                                | subject comes up                                          |
| 13 | Drawing: old style, new style, | same, emulated on our renderer: drawing vertex by vertex, |
|    | engine-backed                  | stored drawings, the matrix stack, drawing state,         |
|    |                                | textures, drawing into textures, shaders (their sources   |
|    |                                | translated), vertex buffers, text, and the moments Lua    |
|    |                                | may draw. ours underneath: what asks the engine's own     |
|    |                                | renderer. stub: queries and debugging aids. The second UI |
|    |                                | system that BAR's newer screens use is not decided        |
| 14 | The events the engine sends to | same: the life of a match, players and teams, what        |
|    | Lua                            | happens to a unit as it moves, and the controls over the  |
|    |                                | events. The events of slices 5 to 13 are as answered      |
|    |                                | there. drop: the 62 events BAR never defines, until       |
|    |                                | something needs one, among them saving and loading;       |
|    |                                | whether bar-like saves games in a way of its own is asked |
|    |                                | and not answered                                          |
| 15 | The definition tables          | same: the unit, weapon and feature tables, built from the |
|    | (`UnitDefs` and friends)       | same files by the same steps, and the asset files read as |
|    |                                | they are. same files for the rules of the game, each      |
|    |                                | switch decided with its subject. same for the constants   |
|    |                                | of the match except the map's size, which follows the     |
|    |                                | open point of the map. same names with our own answers    |
|    |                                | for what the engine and the machine can do                |

## Lua 5.4 against BAR's own tests

BAR has 2,825 tests of its own, in 260 files, that run without the engine. The folder `lua_check/`
runs them on stock Lua 5.1 and on the unmodified Lua 5.4 of utils, with `compat54.lua` giving back
the functions that 5.4 removed. `lua_check/check.sh` does the whole run; the results below come from
the same files run by hand, and `check.sh` itself has not been run yet.

Of the 2,818 tests that pass on Lua 5.1, 2,815 pass on Lua 5.4 when it is built with the switch that
rounds a fraction down where a whole number is wanted (`LUA_FLOORN2I`). The other three, and what
else the run showed, are in the table. The tests cover the part of BAR that runs without an engine;
the drawing code and most of the UI are not in them.

| What was found           | Where                       | What it means                          |
|--------------------------|-----------------------------|----------------------------------------|
| One test expects `got 5` | `parameter_validators.lua`, | This is the only test that the writing |
| and reads `got 5.0`      | line 515, of the mission    | of whole fractions as `5.0` breaks,    |
|                          | API                         | and what it breaks is the text of an   |
|                          |                             | error message. The Lua of utils is     |
|                          |                             | therefore left as it is.               |
| One test never ends      | `memory_guard.lua`, which   | The guard asks `getfenv` whose code is |
|                          | stops a widget that         | running. A function that names no      |
|                          | allocates too much          | global has no table of globals in Lua  |
|                          |                             | 5.4, so the guard does not recognise   |
|                          |                             | it and does not stop it. The other 27  |
|                          |                             | tests of the guard pass. This is the   |
|                          |                             | inexact corner of `getfenv`, and it    |
|                          |                             | needs a patch to BAR or another way of |
|                          |                             | telling whose code runs.               |
| One test file does not   | `json_spec.lua`, a test,    | Lua 5.4 refuses the text `\uZ` inside  |
| compile                  | not game code               | a string, which 5.1 reads as `uZ`.     |
|                          |                             | With that one text written as 5.1      |
|                          |                             | reads it, its 18 tests pass. A second  |
|                          |                             | test fails only because it reports     |
|                          |                             | this file.                             |
| Without the switch, one  | `unit_areaattack.lua`, line | The game's code gives `math.random` a  |
| more test fails          | 60, a gadget                | fraction, which stock Lua 5.4 refuses. |
|                          |                             | The switch covers it. It is set when   |
|                          |                             | Lua is compiled, in our makefile, and  |
|                          |                             | changes nothing in utils.              |

The four files are, under BAR's directory,
`luarules/mission_api/validation/parameter_validators.lua`, `luaui/Include/memory_guard.lua`,
`spec/common/json_spec.lua` and `luarules/gadgets/unit_areaattack.lua`.

| File of `lua_check/` | What it is                                                             |
|----------------------|------------------------------------------------------------------------|
| `check.sh`           | This script fetches stock Lua 5.1 and the assertion library that BAR's |
|                      | tests use, builds the interpreters, runs every test file on each, and  |
|                      | prints the tests that pass on 5.1 and not on 5.4.                      |
| `run_one.sh`         | This script runs one test file with one interpreter; `check.sh` calls  |
|                      | it.                                                                    |
| `driver.c`           | This program is a bare Lua interpreter, built against stock Lua 5.1 or |
|                      | against the `minilua.h` of utils.                                      |
| `runner.lua`         | This script runs one test file the way BAR's test framework does and   |
|                      | writes one line per test.                                              |
| `compat54.lua`       | This file gives back the functions that Lua 5.4 removed. It is a first |
|                      | draft of what bar-like loads before BAR's scripts.                     |

## Open points

- The tests of BAR do not reach its drawing code or most of its UI, so the differences between the
  two Luas are not yet shown harmless there. One place to look is the text of shaders, which BAR's
  scripts build by joining numbers into it.
- BAR's newer screens use a second UI system, a web-page-like library that Recoil embeds (31 Lua
  files and 25 layout documents). What bar-like does with it is not decided.
- BAR has no saved games. bar-like wants saving in a way of its own; how is thought about later.
- How large the rectangle of our map that BAR plays on can be, and the path finder, are open points
  of the map (see `../map/README.md`).
- The order in which the slices are built is not written yet.

## Decisions

- 29-11-2026: bar-like is built with multiplayer in mind.
- 29-11-2026: A compatibility layer is wanted, so that BAR's own Lua can run on bar-like.
- 29-11-2026: The OpenGL functions that BAR's Lua draws with are emulated on our renderer.
- 29-11-2026: How exactly Lua's arithmetic must agree between machines is left open; only our own
  objects are saved, so it may not matter.
- 29-11-2026: Units are expected to behave as they do in Recoil when they carry out orders, such as
  attacking. The code behind is ours, and its target is the same behaviour.
- 29-11-2026: The path finder is studied later, together with the map.
- 29-11-2026: Recoil is reused as much as possible, in a controlled manner, on an architecture that
  is ours (see `../recoil_reuse/README.md`).
- 29-11-2026: The licence questions (Recoil is GPL, BAR's assets have their own terms) are figured
  out on the way.
- 30-11-2026: bar-like has one Lua, the Lua 5.4 of utils. BAR's scripts and Recoil's bindings are
  moved to it. This replaces a decision of the same day, that BAR's scripts run on Recoil's own Lua
  5.1 beside ours; it had been made on a cost of moving that the measurements did not confirm (see
  `../recoil_reuse/README.md`).
- 30-11-2026: The differences between Lua 5.1 and Lua 5.4 must be shown not to be a problem for BAR.
  The Lua of utils is not altered for a difference unless BAR is shown to need it.
- 30-11-2026: Saving is wanted in a way of our own, and it is thought about later.
- 30-11-2026: BAR plays on a finite rectangle of our map, the largest we can give it (see
  `../map/README.md`). The user replaced this on 02-12-2026: BAR's map is to have no limit of size.
- 30-11-2026: Recoil's text commands and the switches of its rules file are kept from Recoil (see
  `../recoil_reuse/README.md`).
- 30-11-2026: Recoil's licence, the GPL version 2 or later, is accepted for bar-like, because code
  is taken from Recoil. The terms of BAR's assets are still figured out on the way.

## History

- 29-11-2026: The folder was started with the first slice.
- 29-11-2026: The second slice was answered: same for all of it.
- 29-11-2026: The third slice was answered: same for all of it.
- 29-11-2026: The fourth slice was answered: same for all of it, with an interest in the path
  finder.
- 29-11-2026: The fifth slice was answered: same for all of it, and units are expected to behave as
  in Recoil when they carry out orders.
- 29-11-2026: The sixth slice was accepted as suggested: same for all of it.
- 29-11-2026: The seventh slice was answered: same for all of it.
- 29-11-2026: The eighth slice was answered: same for all of it.
- 29-11-2026: The ninth slice was accepted as suggested.
- 29-11-2026: The tenth slice was answered: same for all of it.
- 29-11-2026: The eleventh slice was answered: same for all of it.
- 29-11-2026: The twelfth slice was accepted as suggested.
- 29-11-2026: The thirteenth slice was accepted as suggested.
- 29-11-2026: The fourteenth slice was accepted as suggested.
- 29-11-2026: The fifteenth slice was accepted as suggested, which completes the walk.
- 29-11-2026: The verdicts of slices 2 to 11 were rewritten. They had been recorded as "same" for
  every group, and the answer "same for all" meant that each group's suggestion is accepted.
- 30-11-2026: Four open points were decided: the Lua that BAR's scripts run on, saving, the finite
  rectangle, and the text commands with the rule switches.
- 30-11-2026: The decision on Lua was replaced after the cost of moving to Lua 5.4 was measured and
  BAR's own tests were run on it: bar-like has one Lua, the 5.4 of utils.
