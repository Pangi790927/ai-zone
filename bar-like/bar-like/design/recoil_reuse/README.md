recoil reuse
============

This folder holds the plan of how bar-like reuses the code of RecoilEngine. The aim is to reuse as
much of Recoil as possible while the architecture stays ours, and to do it in a controlled manner:
at any time it must be plain which part is ours and which is the old engine's.

## Status

Beyond All Reason runs on RecoilEngine's engine inside the program of bar-like, on the Lua 5.4 of
utils and on the flat map of bar-like, and the frame loop of bar-like is the one that runs: it lets
Recoil make one turn of its own loop for every drawn frame, and the scene of bar-like draws the map
and the units of the match in our window. A test checks that the match makes its steps and that the
two commanders stand on the flat map where the start script puts them. With Recoil inside, the scene
draws 60 frames a second while the simulation makes its 30 steps. Recoil's own drawing and BAR's
interface are not shown. The classes in the table of parts are still proposals. 01-12-2026

## Rules

- Recoil is bridged, not moved. Its files are built where they stand, in the clone beside bar-like,
  by Recoil's own build system, and bar-like does not take ownership of what it does not change.
- Only a file that must be changed is copied, into `recoil/` under the path it has in Recoil, and
  the ledger in `recoil/README.md` lists it with the reason. A copy keeps Recoil's style.
- What bar-like puts between Recoil's build and Recoil's code lives in `recoil_seams/`: a launcher
  for the compiler, a header read ahead of every file of Recoil, and the headers that put Recoil's
  code on our Lua.
- The core and the map are ours. Recoil's code reaches them through interfaces that we own, in
  `interfaces/`, such as `ground_t` for the ground. An object of the game, ours or Recoil's, derives
  from `vc::object_t`.
- What is bridged must work with the structure of bar-like: composer objects, Lua, and the layout of
  the last commit.

## The parts

The table measures each part of Recoil at commit 09b138b13b: its size, and how many times its files
include files of other parts of the engine, which is a rough sign of how hard it is to lift out. It
counts direct includes only and so understates the tangle: the data parser, which includes almost
nothing of other parts directly, reaches 260 files and 72,000 lines through its headers, the unit
and the renderer among them. No part lifts out whole. A part is bridged by compiling its files in
place and answering, from our side, the names they need from parts that are not bridged yet.

| Part of Recoil               | Lines  | What it leans on most            | Proposed class       |
|------------------------------|--------|----------------------------------|----------------------|
| Unit, weapon and feature     | 3,755  | little: the Lua parser (5),      | taken                |
| definitions                  |        | objects (4)                      |                      |
| The Lua data parser          | 1,922  | almost nothing                   | taken                |
| Archives and the file system | 9,137  | itself only                      | taken                |
| Model formats                | 2,483  | files (5), textures (3)          | taken                |
| Teams and resources          | 1,337  | little: the game (3), units (3)  | taken                |
| Recoil's API bindings for    | 29,882 | units (37), sim (30), game (29), | taken (decided) and  |
| Lua                          |        | UI (22), map (19)                | moved to Lua 5.4, as |
|                              |        |                                  | far as the parts     |
|                              |        |                                  | they call are taken  |
| The rule switches            | 694    | almost nothing: the Lua parser   | taken (decided)      |
| The text commands            | 5,437  | rendering (27), UI (18), sim     | taken (decided): see |
|                              |        | (17), map (6)                    | below                |
| Compiled unit scripts        | 8,153  | sim (12), Lua (12), effects      | taken, behind        |
|                              |        | (12), projectiles (8), weapons   | interfaces           |
|                              |        | (8)                              |                      |
| Order behaviour              | 8,790  | sim (19), game (17), map (7),    | taken, behind        |
|                              |        | movers (7), weapons (6)          | interfaces           |
| Weapons                      | 5,988  | sim (47), units (32),            | taken, behind        |
|                              |        | projectiles (20), game (14), map | interfaces           |
|                              |        | (13)                             |                      |
| Projectiles                  | 8,410  | effects (38), game (31), sim     | taken for the        |
|                              |        | (28), OpenGL (19)                | simulation half; the |
|                              |        |                                  | drawing half is ours |
| The unit itself              | 6,415  | sim (23), movers (17), map (11), | the main question;   |
|                              |        | game (10)                        | see below            |
| Movers                       | 10,533 | units (35), sim (33), map (18)   | followed, on our map |
| Sight                        | 2,252  | units (4), map (3)               | followed, on our map |
| Path finders                 | 10,227 | sim (28), movers (25), map (14)  | QTPFS alone; it      |
|                              |        |                                  | lives in `recoil/`   |
|                              |        |                                  | to be changed        |
| The map                      | 10,475 | OpenGL (21), game (20), effects  | ours                 |
|                              |        | (15)                             |                      |
| Lua drawing functions        | 12,662 | OpenGL (10), rendering (10),     | ours, emulated on    |
|                              |        | effects (8)                      | our renderer         |
| Network                      | 9,782  | game (21), itself (17)           | not looked at yet    |

The rule switches are one plain record that Recoil fills from the game's `gamedata/modrules.lua`,
and the rest of Recoil reads it in 218 places; it comes whole. The text commands are 188 small
pieces of code, of which BAR sends about 50, behind one dispatcher. The dispatcher and the names of
the commands come whole. The body of each command reaches into the part it commands, so it follows
that part: it comes as it is where that part is taken, and it is written by us, under the same name,
where that part is ours, as with the water, the shadows and the minimap.

## Recoil's unit object

A unit in Recoil is one C++ object of the class `CUnit`, built in four layers, each adding members
to the one before. Together they hold about 180 members.

| Layer          | Members   | What it holds                                                      |
|----------------|-----------|--------------------------------------------------------------------|
| `CObject`      | 6         | This layer holds the lists of which objects must be told when this |
|                |           | one dies, so that no pointer to a dead object is left behind.      |
| `CWorldObject` | about 15  | This layer holds the id, the position, the velocity, the radius,   |
|                |           | the height and the model.                                          |
| `CSolidObject` | about 40  | This layer holds what a unit shares with a tree or a wreck:        |
|                |           | health, mass, team, the heading with three direction vectors, the  |
|                |           | squares of the map it stands on, its shape for collisions, the     |
|                |           | moving pieces of its model, its state as bits (on the ground, in   |
|                |           | water, flying, blocking) and the values that Lua attaches to it.   |
| `CUnit`        | about 120 | This layer holds everything else in one flat list: pointers to the |
|                |           | unit's definition, its mover, its queue of orders, its script and  |
|                |           | its weapons; who transports it and whom it transports; the         |
|                |           | progress of building, capture and paralysis; experience; eight     |
|                |           | radii of sight and how each of 255 teams sees it; thirteen records |
|                |           | of resources; and about thirty switches, such as cloaked, stunned  |
|                |           | and being built.                                                   |

Four classes derive from `CUnit`: the builder, the building, the factory and the extractor. What a
unit does is not in the unit: the mover (six kinds), the queue of orders, the script and the weapons
are objects of their own that the unit points to, and each of them points back to the unit and reads
its members directly. The unit is advanced once per step of the simulation, and more thoroughly
about twice a second.

The four layers are about 5,000 lines. The file of `CUnit` includes 68 other files: mostly of the
simulation, the movers, the orders and the weapons, and a few of drawing (6), the map (3), the UI
(2) and sound (1). 269 of the engine's 1,488 source files name `CUnit`. Units are kept in one array
indexed by id, at most 32,000 of them, and the network protocol sends an id in 16 bits.

Two things in it differ from our own objects. Its position is three 32-bit floats, where ours hold
three doubles; on an infinite map, Recoil's position can only be counted from the corner of BAR's
rectangle, and ours is the place on the whole map. And it carries Recoil's own machinery: the marks
of Recoil's saving system on every member, and float types that check that all machines agree.

## The move to Lua 5.4

bar-like has one Lua, the 5.4 of utils, and Recoil's own Lua 5.1 is not taken. Two Luas had been
decided first, on the belief that moving BAR to Lua 5.4 is expensive; the measurements below say
that most of the move is small and sits in a few central places, and the decision was replaced. The
counts come from throwaway scripts and from a bare Lua 5.4 built from the `minilua.h` of utils.
BAR's own tests were then run on it, which is described in `../recoil_api/README.md`.

| What differs               | Measured                           | What the move takes            |
|----------------------------|------------------------------------|--------------------------------|
| The syntax of BAR's        | 2,798 files; 2 do not compile on   | Nothing.                       |
| scripts                    | 5.4, a test and a template that is |                                |
|                            | not Lua until it is filled in      |                                |
| Recoil's C++ calling the   | 7,847 calls; 37 use what 5.4       | The 37 places are changed, and |
| Lua interface              | removed or renamed (`lua_objlen`   | Recoil's one header of helpers |
|                            | 7, `lua_strlen` 10,                | (`LuaInclude.h`) is written    |
|                            | `LUA_GLOBALSINDEX` 15,             | again for 5.4.                 |
|                            | `lua_setfenv` and `lua_getfenv` 4, |                                |
|                            | `lua_open` 1)                      |                                |
| Functions that 5.4 removed | `setfenv`, `getfenv`,              | One file of Lua gives them     |
| from the language's        | `loadstring`, `unpack`, `math.pow` | back. About 10 uses of         |
| library                    | and about ten more                 | `getfenv` on a caller stay     |
|                            |                                    | inexact.                       |
| A fraction where a whole   | 5.1 cuts the fraction off and 5.4  | One switch when Lua 5.4 is     |
| number is wanted           | raises an error. BAR has 890       | compiled (`LUA_FLOORN2I`)      |
|                            | whole-number conversions in 410    | makes it round down, which was |
|                            | `string.format` calls: 163 get a   | tried and works. It differs    |
|                            | whole number for sure, 15 very     | from 5.1 for negative          |
|                            | likely get a fraction, and 711     | fractions: -3.7 becomes -4,    |
|                            | cannot be told without running     | not -3.                        |
| A fraction type that holds | 5.4 writes `10/2` as `5.0` and 5.1 | Nothing in utils: one of BAR's |
| a whole value              | writes `5`. Recoil hands numbers   | 2,818 passing tests notices    |
|                            | to Lua as fractions in 1,414       | it. When the bindings are      |
|                            | places and as whole numbers in 32  | moved, the helper that hands a |
|                            |                                    | number to Lua can hand a whole |
|                            |                                    | value over as a whole number,  |
|                            |                                    | which Lua 5.4 then writes as   |
|                            |                                    | 5.1 does.                      |
| Recoil's own alterations   | about 30 marked places: exact      | Each is redone on 5.4 or       |
| inside its Lua             | 32-bit floats, its own writing of  | dropped. Most exist so that    |
|                            | numbers, guards for the synced     | all machines agree, which is   |
|                            | half, random numbers, limits on    | the open point of multiplayer. |
|                            | files, accounting of memory        |                                |
| Everything else that       | not measurable before BAR runs:    | It is found by running BAR's   |
| changed between 5.1 and    | the order of `pairs`, stricter     | scripts and its own tests.     |
| 5.4                        | checks in `table.insert` and       |                                |
|                            | `string.gsub`, whole numbers that  |                                |
|                            | wrap around, 64-bit against 32-bit |                                |
|                            | fractions                          |                                |

With one Lua, a source file can include the composer and Recoil's bindings together, which a unit
that derives from `vc::object_t` (below) needs.

## What is built

Recoil's engine without a window is built by Recoil's own build system, from the clone, into
`build/recoil_cmake`, by `make recoil`. A launcher of ours for the compiler puts the Lua and the
composer of bar-like under Recoil's own code. bar-like holds five changed copies of Recoil's files
and one replaced file, all listed in `recoil/README.md`; every other file of Recoil's engine, about
400 of them, is compiled as it stands. `make with-recoil` then links `build/bar-like-recoil` from
our object files, the bridge in `src/recoil/`, and Recoil's object files and libraries, and
`./run.sh --test-bar` runs matches of Beyond All Reason in it.

Recoil's sound and its loading of pictures are in: BAR's music plays. Recoil's library for network
sockets in Lua is compiled from the clone against our Lua. `CObject`, the root of Recoil's units,
features, projectiles, weapons, movers and order queues, derives from `vc::object_t` in the program
that runs.

The map is ours. Recoil's slot for the map is filled by a class of bar-like that asks a `ground_t`
for the heights, and Recoil reads no map file; `../map/README.md` describes it.

The loop is ours. Recoil's application has a function that prepares the engine, runs its loop and
shuts it down; bar-like does not call it. The bridge, in `src/recoil/recoil_composer.cpp`, does the
same in three pieces, start, one step and stop, and the Lua of bar-like calls them:
`scripts/world.lua` starts Recoil, makes one step in every frame, and stops it when the player
leaves. Between two steps the bridge reads Recoil's units, and a script holds each as a handle,
`recoil_unit_t`, with the unit's number, place, team and size. Ctrl-C ends the program in order,
through the same stop.

## What compiles again

All of Recoil takes about 40 minutes to compile on this machine, so what a change costs matters.
Every file of Recoil reads, ahead of its own code, the composer of utils and the one composer type
that Recoil's objects carry, from `includes/bar_like_composer_base.h`. It does not read the other
types of bar-like, which come after that type in the order the ids are counted in.

| What changes                                      | What compiles again                       |
|---------------------------------------------------|-------------------------------------------|
| a file of the bridge, in `src/recoil/`            | that file                                 |
| a changed copy, in `recoil/`                      | that file, or for a header the files that |
|                                                   | read it                                   |
| another composer type of bar-like, such as a map  | our own files and the bridge; nothing of  |
| or the camera                                     | Recoil but the copy of `ReadMap.cpp`      |
| a header of utils, `bar_like_composer_base.h`, or | all of Recoil                             |
| a header of `recoil_seams/` that every file of    |                                           |
| Recoil reads                                      |                                           |

## What Lua 5.4 needed

These are the places where Recoil's code, or a script of BAR, met a difference between Lua 5.1 and
Lua 5.4 while the match was brought up, and what answers each. None of them changed the Lua of
utils.

| Difference                                   | What answers it                                 |
|----------------------------------------------|-------------------------------------------------|
| Opening a library no longer sets its global  | `src/recoil/recoil_lua51.cpp` opens Lua's       |
| name, such as `math`.                        | libraries the way Lua 5.1 does.                 |
| `setfenv`, `getfenv`, `loadstring`,          | The same file gives them back, written in C so  |
| `unpack`, `math.pow` and other functions are | that they work in every script world of Recoil, |
| gone.                                        | also in the ones Recoil takes the debug library |
|                                              | from.                                           |
| Recoil adds `math.tau` to the math library   | The same file adds it.                          |
| of its own Lua, and BAR uses it.             |                                                 |
| `string.gsub` refuses a `%` before a letter  | The same file wraps `string.gsub` and rewrites  |
| in a replacement text; BAR writes `%.lua`.   | such a replacement as Lua 5.1 reads it.         |
| The allocator is told the kind of a new      | The copy of `LuaInclude.h` hands Recoil's       |
| object where Lua 5.1 passed zero. Recoil's   | allocator the zero it expects.                  |
| allocator counts bytes from that number,     |                                                 |
| drifted, and refused memory.                 |                                                 |
| A number is a double or a 64-bit integer; in | The copy of `LuaInclude.h` hands numbers to     |
| Recoil's Lua it is a float or an int, and    | Recoil's code in Recoil's types, and cuts a     |
| Recoil's code relies on those types.         | fraction toward zero as Recoil's Lua does.      |
| A fraction with a whole value is written     | The copy of `LuaInclude.h` hands a whole value  |
| with `.0`. Recoil hands every number to Lua  | to Lua as a whole number.                       |
| as a fraction, ids too.                      |                                                 |
| The private state of Lua is not reachable:   | `recoil_seams/lua51_api.h` and the copy of      |
| the table of globals as an index, whether    | `LuaInclude.h` ask Lua 5.4 through its public   |
| code runs inside Lua, the user value of the  | interface.                                      |
| allocator, the lock.                         |                                                 |

What still fails in a start, as far as the log shows: a font of Recoil's second interface system, a
texture atlas for effects on the ground, and the widgets that need drawing, which has no window of
Recoil's to draw in.

## Open points

- A script holds a unit of Recoil through a handle and not as the unit itself, because Recoil frees
  a unit on its own (see the root object, below). Recoil gives the number of a dead unit to a later
  one, so a handle that is kept can come to stand for another unit.
- When Recoil starts, it moves the program to its own directory, the one it writes in. bar-like
  remembers the directory it was started in and names from there what it reads later; a path of ours
  that is not named so lands in Recoil's directory.
- While a match loads, one step of Recoil lasts many seconds, and the window of bar-like does not
  answer meanwhile.
- Recoil's own code is compiled with switches of Recoil's build that change how a number written in
  the source is read (as a float, not a double), and the headers of utils and of bar-like are read
  under those switches in Recoil's files. A small function written in such a header can so be
  compiled in two ways, and the linker keeps one. Nothing wrong was seen from it; it is not looked
  into.
- The root object runs, and two things about it are not settled. (1) The composer holds an object by
  a counted reference and Recoil frees a unit itself when it dies, so Recoil's allocation of units
  must hand out counted references whose end returns the memory to Recoil's pool. (2) Recoil's unit
  holds its position as floats counted from BAR's rectangle, and our own objects hold doubles, the
  place on the whole map. How the rest of bar-like reads and sets the place of a unit of Recoil is
  not decided.
- Recoil keeps scripts inside the game's directories by replacing the functions through which Lua
  reaches files. Lua 5.4 has no place for that, so the stand-in drops it, and scripts are not kept
  inside yet.
- Recoil altered its Lua in about 30 places, mostly so that all machines agree. Which of them are
  redone for Lua 5.4, and where, is not decided; the Lua of utils is not altered unless BAR is shown
  to need it.
- Recoil lets only the synced half of its Lua change a unit, so that all machines agree. Our own Lua
  calling a unit's functions has no such guard yet.
- Recoil's library for floats that are exact on every machine was switched off in the trials. It is
  switched back on when the engine is built for real, because multiplayer is kept working.
- Lua 5.4 mixes a value that differs from run to run into the hashes of its strings, which can
  change the order in which a script walks a table, and so break the agreement between machines. It
  can be fixed to one value when Lua is compiled, in our makefile. This is not done or tried yet.

## Decisions

- 29-11-2026: Recoil is reused as much as possible.
- 29-11-2026: The architecture is ours, and Recoil is referenced in a controlled manner, so that our
  part and the old engine's part are always known.
- 30-11-2026: bar-like has one Lua, the 5.4 of utils. Recoil's bindings are taken and moved to it,
  and Recoil's own Lua 5.1 is not taken. This replaces a decision of the same day to keep two Luas.
- 30-11-2026: Recoil's text commands and the switches of its rules file are kept from Recoil.
- 30-11-2026: Recoil's licence, the GPL version 2 or later, is accepted for bar-like as a whole.
- 30-11-2026: Recoil is bridged where it stands and copied as little as possible; the rules above
  replace the proposed ones. The directories are `recoil/` and `recoil_seams/`.
- 30-11-2026: Recoil's unit object is used, and the root of Recoil's objects derives from
  `vc::object_t`. A trial showed that it compiles so. `game_object_t`, which stood between the two
  in bar-like, was removed.
- 30-11-2026: Everything, ours and Recoil's, is compiled as C++23.
- 30-11-2026: Recoil's definitions are read into C++ if that is needed.
- 30-11-2026: The whole of Recoil's engine without a window is built in place, so that BAR starts
  early and keeps running while the core and the map are replaced. This replaces the order that
  bridged one part at a time.
- 30-11-2026: The first map BAR starts on is a flat map of ours, behind `ground_t`, with a small
  adapter of ours in Recoil's map slot. Recoil's own blank map is not used.
- 30-11-2026: Multiplayer is kept working from the first start, through Recoil's own network code,
  and is checked by two copies of the game playing each other. Only bar-like plays with bar-like; it
  cannot play with RecoilEngine itself.
- 30-11-2026: BAR's own drawing and interface, the emulation of OpenGL, is given to an agent.
- 30-11-2026: Recoil's sound and its loading of pictures are kept working. They need the libraries
  OpenAL, Ogg, Vorbis and DevIL on the machine. Recoil's build without a window leaves sound out, so
  bar-like links Recoil's real sound library in its place.
- 30-11-2026: The rules of this repository about dated comments, 100 columns and 500 lines do not
  apply inside the directory of taken code. Taken files keep Recoil's style.

## History

- 29-11-2026: The first draft was written after the walk through the Lua API.
- 30-11-2026: The Lua for BAR's scripts, the text commands and the rule switches were decided as
  taken, and the last two were measured and added to the table.
- 30-11-2026: The licence and the style of taken code were decided, and Recoil's unit object was
  described.
- 30-11-2026: The way in which Recoil's unit derives from `vc::object_t` was looked at and recorded
  as an open point.
- 30-11-2026: The cost of moving BAR's scripts and Recoil's bindings to Lua 5.4 was measured.
- 30-11-2026: One Lua was decided, after BAR's own tests were run on Lua 5.4.
- 30-11-2026: The bridge was started: the rules were decided, the data parser was compiled in place,
  and the root object was tried.
- 30-11-2026: Recoil's whole engine without a window was built through its own build system and
  linked into the program, and Beyond All Reason started and ran a match in it.
- 01-12-2026: Recoil's blank map was replaced by the flat map of bar-like, through a class of ours
  in Recoil's map slot.
- 01-12-2026: The frame loop of bar-like took the place of Recoil's own loop, and the scene of
  bar-like drew the flat map and the units of a match.
