recoil
======

This directory holds the files of RecoilEngine that bar-like owns, as copies under the paths they
have in Recoil's `rts/`. Some are here because bar-like had to change them. The others are the parts
of Recoil that bar-like has decided to change, the path finder of the kind named QTPFS and sight and
radar; they are here whole and, until that work begins, exactly as Recoil has them. Everything else
of Recoil is built where it stands, in the clone at `../../RecoilEngine`, by Recoil's own build
system, and is not copied. When Recoil's build compiles a file that has a copy here, it is given the
copy instead (see `../recoil_seams/README.md`). A header is copied together with every file of
Recoil that names it without a directory from the directory it stands in, because such a file is
given the header beside it in the clone and never the copy; the makefile refuses to link a program
in which that happened. The rules of this repository about dated comments, 100 columns and 500 lines
do not apply here; a copy keeps Recoil's style, and each change in it is marked with `bar-like:`.

## Ledger

Every file is from RecoilEngine at commit 09b138b13b, under GPL version 2 or later.

| File                                    | Lines changed | Why it is here                         |
|-----------------------------------------|---------------|----------------------------------------|
| `lib/lua/include/LuaInclude.h`          | about 80      | Recoil's helpers for Lua read the      |
|                                         |               | private state of Lua 5.1. The copy     |
|                                         |               | asks Lua 5.4 through its public        |
|                                         |               | interface instead, and hands numbers   |
|                                         |               | to Recoil's code as floats and ints,   |
|                                         |               | the types Recoil's own Lua counts in.  |
|                                         |               | It also opens Lua's libraries through  |
|                                         |               | the bridge and corrects what the       |
|                                         |               | allocator is told.                     |
| `System/Object.h`                       | 6             | `CObject`, the root of Recoil's units, |
|                                         |               | features, projectiles, weapons, movers |
|                                         |               | and order queues, derives from         |
|                                         |               | `vc::object_t` in the copy, so that    |
|                                         |               | each of them is an object of the       |
|                                         |               | composer.                              |
| `System/Object.cpp`                     | 1             | The constructor of `CObject` also      |
|                                         |               | builds the composer's object it now    |
|                                         |               | derives from.                          |
| `Map/ReadMap.cpp`                       | 5             | Recoil makes its map in one place,     |
|                                         |               | always from a map file. The copy first |
|                                         |               | asks bar-like for its map and reads a  |
|                                         |               | file only when bar-like gave none.     |
| `System/SpringApp.h`                    | 5             | Recoil's application prepares, runs    |
|                                         |               | its loop and shuts down in one         |
|                                         |               | function. In the copy the pieces of    |
|                                         |               | that function can be called from       |
|                                         |               | outside, so that the bridge runs them  |
|                                         |               | one step at a time from the frame loop |
|                                         |               | of bar-like.                           |
| `Game/UI/HwMouseCursor.cpp`             | 3             | Recoil chooses its kind of hardware    |
|                                         |               | cursor by asking SDL for the window of |
|                                         |               | the window system, which it does not   |
|                                         |               | have here. The copy chooses the kind   |
|                                         |               | that gives SDL a picture, which        |
|                                         |               | bar-like shows as its window's cursor. |
| `Rendering/Env/IGroundDecalDrawer.cpp`  | 7             | Recoil's decal drawer reads Recoil's   |
|                                         |               | own kind of map through that map's     |
|                                         |               | ground drawer and uses it without a    |
|                                         |               | check. The copy keeps decals off when  |
|                                         |               | the ground drawer is not Recoil's own, |
|                                         |               | as on the ground of bar-like.          |
| `System/creg/SerializeLuaState.cpp`     | all           | This file is not a copy; it takes the  |
|                                         |               | place of Recoil's. Recoil's writes a   |
|                                         |               | whole Lua state into a saved game by   |
|                                         |               | reading the private structures of Lua  |
|                                         |               | 5.1. Ours keeps the names of its       |
|                                         |               | functions and does nothing, until      |
|                                         |               | bar-like saves in its own way.         |
| `Sim/Path/QTPFS/`, all 34 files of it   | none          | This is Recoil's path finder of the    |
|                                         |               | kind named QTPFS, which Beyond All     |
|                                         |               | Reason runs on. bar-like will change   |
|                                         |               | it, and until then every file is as    |
|                                         |               | Recoil has it. The whole directory is  |
|                                         |               | here because its files name each other |
|                                         |               | without a directory, so each reads the |
|                                         |               | copy beside it.                        |
| `Sim/Path/PFSTypes.h`                   | 1             | This header names the kinds of path    |
|                                         |               | finder a game can ask for with its     |
|                                         |               | rule `pathFinderSystem`. The copy      |
|                                         |               | names QTPFS and none; the number 0     |
|                                         |               | names no path finder in bar-like.      |
| `Sim/Path/IPathManager.h`               | none          | This header declares what a path       |
|                                         |               | finder answers, and it names           |
|                                         |               | `PFSTypes.h` from its own directory.   |
|                                         |               | Read in the clone it would be given    |
|                                         |               | Recoil's header and not our copy, so   |
|                                         |               | it stands here beside the copy.        |
| `Sim/Path/IPathManager.cpp`             | 2             | This file makes the path finder, and   |
|                                         |               | it names `IPathManager.h` and          |
|                                         |               | `QTPFS/PathManager.h` from its own     |
|                                         |               | directory, so it stands here beside    |
|                                         |               | the copies. The copy makes QTPFS or no |
|                                         |               | path finder, and it reads and makes no |
|                                         |               | other.                                 |
| `Sim/Misc/ModInfo.cpp`                  | 7             | This file reads the rules of a game.   |
|                                         |               | In the copy a game that names no path  |
|                                         |               | finder runs on QTPFS, and a game that  |
|                                         |               | asks for one that bar-like does not    |
|                                         |               | have is told so in the log of the      |
|                                         |               | match and runs on QTPFS too.           |
| `Game/UI/GameInfo.cpp`                  | 1             | The window with the facts of a match   |
|                                         |               | shows the name of the path finder. The |
|                                         |               | copy has no name for a path finder     |
|                                         |               | that bar-like does not have.           |
| `Game/UI/ProfileDrawer.cpp`             | 1             | The debug text of a frame shows the    |
|                                         |               | short name of the path finder beside   |
|                                         |               | its queued updates. The copy has no    |
|                                         |               | such line for a path finder that       |
|                                         |               | bar-like does not have.                |
| `Rendering/IPathDrawer.cpp`             | 3             | This file makes the drawer of the path |
|                                         |               | overlay. The copy makes the drawer of  |
|                                         |               | QTPFS, or the empty drawer when there  |
|                                         |               | is no path finder, and it reads and    |
|                                         |               | makes no other.                        |
| `Game/Camera.cpp`                       | 29            | This file counts how far the view is   |
|                                         |               | drawn and makes its matrix. The copy   |
|                                         |               | draws as far as the farthest corner of |
|                                         |               | the view meets level ground, to        |
|                                         |               | 960,000 units at the most where Recoil |
|                                         |               | stopped at 32,768, counts the reach    |
|                                         |               | beyond the rectangle from the nearest  |
|                                         |               | place of its edge, and makes the       |
|                                         |               | matrix at the origin before it moves   |
|                                         |               | it to the eye.                         |
| `Game/Camera/CameraController.cpp`      | 5             | This file finds where a camera's line  |
|                                         |               | of sight meets the ground. The copy    |
|                                         |               | asks the ground the player sees, which |
|                                         |               | has no edges, and follows the line     |
|                                         |               | over 960,000 units.                    |
| `Game/Camera/SpringController.cpp`      | 22            | This is the camera BAR plays on. The   |
|                                         |               | copy no longer keeps the point it      |
|                                         |               | looks at inside the rectangle, asks    |
|                                         |               | the ground the player sees, zooms out  |
|                                         |               | to the greatest height of bar-like,    |
|                                         |               | and lets the lift of the smoothed      |
|                                         |               | ground fade out beyond the edge.       |
| `Game/Camera/OverheadController.cpp`    | 8             | This is the overhead camera. The copy  |
|                                         |               | does not keep it inside the rectangle, |
|                                         |               | asks the ground the player sees and    |
|                                         |               | rises to the greatest height; its zoom |
|                                         |               | to the whole map still shows the       |
|                                         |               | rectangle.                             |
| `Game/Camera/RotOverheadController.cpp` | 6             | This is the overhead camera that       |
|                                         |               | turns. The copy does not keep it       |
|                                         |               | inside the rectangle, asks the ground  |
|                                         |               | the player sees, and stops the eye at  |
|                                         |               | the greatest height above the ground,  |
|                                         |               | not at 9000.                           |
| `Game/Camera/FPSController.cpp`         | 5             | This is the first-person camera. The   |
|                                         |               | copy is changed as the turning         |
|                                         |               | overhead camera is.                    |
| `Game/Camera/FreeController.cpp`        | 11            | This is the free camera. The copy asks |
|                                         |               | the ground the player sees for its     |
|                                         |               | height and its facing and stops the    |
|                                         |               | eye at the greatest height. It was not |
|                                         |               | run.                                   |
| `Game/Camera/OverviewController.cpp`    | 3             | This is the camera that shows the      |
|                                         |               | whole rectangle. When it hands over,   |
|                                         |               | the copy finds the place under the     |
|                                         |               | mouse beyond the rectangle too.        |
| `Sim/Units/UnitHandler.cpp`             | 1             | Recoil's file reads a header of a path |
|                                         |               | finder that bar-like does not have and |
|                                         |               | uses nothing of it. The copy does not  |
|                                         |               | read it.                               |
| `Sim/Misc/LosHandler.h`,                | none          | This is Recoil's sight and radar: what |
| `Sim/Misc/LosHandler.cpp`               |               | each team sees on the ground and in    |
|                                         |               | the air, what its radar, sonar and     |
|                                         |               | seismic sensors reach, and what is     |
|                                         |               | jammed. bar-like will change it, and   |
|                                         |               | until then both files are as Recoil    |
|                                         |               | has them.                              |
| `Sim/Misc/LosMap.h`,                    | none          | A map of this kind counts, for each    |
| `Sim/Misc/LosMap.cpp`                   |               | square, how many units have it in      |
|                                         |               | sight, and sight and radar are kept in |
|                                         |               | such maps. The two files change        |
|                                         |               | together with the two above and are as |
|                                         |               | Recoil has them until then.            |
