recoil
======

This directory holds the files of RecoilEngine that bar-like had to change, as copies under the
paths they have in Recoil's `rts/`. Everything else of Recoil is built where it stands, in the clone
at `../../RecoilEngine`, by Recoil's own build system, and is not copied: bar-like owns only what it
changes. When Recoil's build compiles a file that has a copy here, it is given the copy instead (see
`../recoil_seams/README.md`). The rules of this repository about dated comments, 100 columns and 500
lines do not apply here; a copy keeps Recoil's style, and each change in it is marked with
`bar-like:`.

## Ledger

Every file is from RecoilEngine at commit 09b138b13b, under GPL version 2 or later.

| File                                   | Lines changed | Why it is here                          |
|----------------------------------------|---------------|-----------------------------------------|
| `lib/lua/include/LuaInclude.h`         | about 80      | Recoil's helpers for Lua read the       |
|                                        |               | private state of Lua 5.1. The copy asks |
|                                        |               | Lua 5.4 through its public interface    |
|                                        |               | instead, and hands numbers to Recoil's  |
|                                        |               | code as floats and ints, the types      |
|                                        |               | Recoil's own Lua counts in. It also     |
|                                        |               | opens Lua's libraries through the       |
|                                        |               | bridge and corrects what the allocator  |
|                                        |               | is told.                                |
| `System/Object.h`                      | 6             | `CObject`, the root of Recoil's units,  |
|                                        |               | features, projectiles, weapons, movers  |
|                                        |               | and order queues, derives from          |
|                                        |               | `vc::object_t` in the copy, so that     |
|                                        |               | each of them is an object of the        |
|                                        |               | composer.                               |
| `System/Object.cpp`                    | 1             | The constructor of `CObject` also       |
|                                        |               | builds the composer's object it now     |
|                                        |               | derives from.                           |
| `Map/ReadMap.cpp`                      | 5             | Recoil makes its map in one place,      |
|                                        |               | always from a map file. The copy first  |
|                                        |               | asks bar-like for its map and reads a   |
|                                        |               | file only when bar-like gave none.      |
| `System/SpringApp.h`                   | 5             | Recoil's application prepares, runs its |
|                                        |               | loop and shuts down in one function. In |
|                                        |               | the copy the pieces of that function    |
|                                        |               | can be called from outside, so that the |
|                                        |               | bridge runs them one step at a time     |
|                                        |               | from the frame loop of bar-like.        |
| `Game/UI/HwMouseCursor.cpp`            | 3             | Recoil chooses its kind of hardware     |
|                                        |               | cursor by asking SDL for the window of  |
|                                        |               | the window system, which it does not    |
|                                        |               | have here. The copy chooses the kind    |
|                                        |               | that gives SDL a picture, which         |
|                                        |               | bar-like shows as its window's cursor.  |
| `Rendering/Env/IGroundDecalDrawer.cpp` | 7             | Recoil's decal drawer reads Recoil's    |
|                                        |               | own kind of map through that map's      |
|                                        |               | ground drawer and uses it without a     |
|                                        |               | check. The copy keeps decals off when   |
|                                        |               | the ground drawer is not Recoil's own,  |
|                                        |               | as on the ground of bar-like.           |
| `System/creg/SerializeLuaState.cpp`    | all           | This file is not a copy; it takes the   |
|                                        |               | place of Recoil's. Recoil's writes a    |
|                                        |               | whole Lua state into a saved game by    |
|                                        |               | reading the private structures of Lua   |
|                                        |               | 5.1. Ours keeps the names of its        |
|                                        |               | functions and does nothing, until       |
|                                        |               | bar-like saves in its own way.          |
