NOTES
=====

What was learned while building and playing this, kept for the sessions that come after. Pangi
asked for it on 15-11-2026: "note your findings down for future sessions too". Each entry says
when it was learned.

## What this is

Command & Conquer Generals Zero Hour, built from source, with models in command of the units:
a Haiku "sergeant" writes Lua that runs inside the game and orders units; the player builds the
base. Pangi's test of it: Claude sits in the player's seat, builds the economy, and directs the
Haiku only in words, from the Easy AI up to Brutal. The purpose is to find what the Haiku still
lacks. (15-11-2026)

## Where things are

| What                    | Where                                                               |
|-------------------------|---------------------------------------------------------------------|
| The game's sources      | `~/workspace/remote_repos/GeneralsGameCode`, branch `ai-zone`,      |
|                         | nothing committed                                                   |
| Unit scripts in the     | `GeneralsMD/Code/GameEngine/.../GameLogic/UnitScript*.{h,cpp}`,     |
| game                    | `WorldView*.{h,cpp}`, `GameClient/UnitScriptPanel.{h,cpp}`          |
| Build                   | `ra3-haiku/tools/build_game.bat` (vcvarsall amd64_x86, CMake        |
|                         | preset, Ninja); it prints BUILD_OK when the game is built           |
| Start the game          | `ra3-haiku/run_game.ps1` (saves the running match, restarts,        |
|                         | continues it; `-Fresh` starts at the menu)                          |
| The officers' mod       | `ra3-haiku/mod` (packed by `pack_mod.py`, loaded with `-mod`)       |
| The Haiku               | `ra3-haiku/commander/commander.py`; its instructions are            |
|                         | `sergeant_prompt.md`, its opening script `default_script.lua`       |
| The player's seat       | `ra3-haiku/commander/captain/`: `economy.lua` (build order),        |
|                         | `say.lua` (a line to the Haiku), `status.py` (the match at a glance)|
| The viewer              | `ra3-haiku/viewer` (`.\build_win.bat`, `build\viewer.exe`)          |

A script is sent with `python commander.py --script FILE --name NAME --watch SECONDS`. A script
whose name starts with `captain` is the player's: it may build, train, upgrade, sell and write to
the Haiku, and its orders reach economy units only.

## The rules of who commands what (Pangi, 15-11-2026)

| Unit                                     | Player's hand | Captain script | Haiku's script |
|------------------------------------------|---------------|----------------|----------------|
| Economy unit: dozer, supply collector    | yes           | yes            | no             |
| Hero: Burton, Black Lotus, Jarmen Kell   | yes           | yes            | no             |
| Lieutenant (a Sonnet's officer)          | yes           | yes            | no             |
| Squad leader (a Haiku's officer)         | yes           | yes            | yes            |
| Fighter: every other unit that moves     | no            | no             | yes            |
| Building                                 | yes           | yes            | evacuate only  |

A captain script stands for the player, so it commands what the player's hand does. His words:
"you are not allowed to run the army, only haiku is"; "haiku and no officer should be allowed to
controll construct viechle, only player"; "eco units should be not assigned by default"; "only
haiku contolls fighter units"; and of who takes the player's moves: "officers should, all other
units shouldn't (econ and build units excluded, also burton and the 3 other champions are
player's, while only sonnet's are given the right to fire superweapons". The game enforces the
table: the dispatcher drops fighters from a human's command (`AIGroup::removeAnyFighters()`), and
the scripts' orders are filtered by role (`unitScriptRoleOf()` in UnitScript.cpp).

Superweapons are kept for the Sonnets, and so are the general's powers (the A-10 strike, the
paradrop, the spy satellite and the like): Pangi, 15-11-2026, "yes, general powers too". No
script can fire either today. Until a Sonnet exists the player's hand still fires them; that is
how I read his "yes", and he was told so.

The heroes are three: Colonel Burton, Black Lotus, Jarmen Kell ("those 3 only").

## Findings from the first match (lost against the Easy AI, 15-11-2026)

1. **The Haiku took the supply Chinook for a fighter** and put it on guard, so no money came in
   after the first buildings; the army could not be replaced and the base fell. Fixed by the
   roles above. A collector that an attack drove off does not go back to work by itself:
   `economy.lua` sends it back with `dock()`.
2. **The base stood idle for the first eight minutes.** The match was started before the
   player's seat was ready, and my placement check refused every spot (it asked whether the
   ground was seen without naming a builder). Fixed: `can_place()` takes a builder.
3. **The Easy AI attacks early**: four Red Guards at about 6.5 minutes, then two Battlemasters,
   a Gattling tank and Red Guards at about 10 minutes. A base needs fighters and a second
   production building before that.
4. **Vehicles kill infantry by driving over them** (Pangi's tip). Dozers are the player's, so
   crushing with a dozer is the player's move now, by a captain script's `move()`.
5. **The Haiku had nothing to do and nothing running at the start**: its first answer takes
   about ten seconds, and it has no units yet. It now gets `default_script.lua` at once: hold a
   point between the base and the middle of the map, go at what comes near a building, keep
   officers behind the base, tell the player when a threat appears.
6. **The Haiku does not know where the enemy is** until it sees it. I told it the enemy's
   start in words. Still missing: the map's start positions in its report.
7. **The Haiku read my own scripts' notes as its own.** Fixed: it gets its own script's notes
   and the player's lines only.
8. **What worked**: it understood a plan given in words and repeated it back, held when told
   to hold, asked for fighters when the base was hit ("train fighters now"), noticed that money
   was stuck, and used the dozers to crush the Red Guards when told it could.

## What the Haiku still lacks (open)

- The map's start positions, so that it knows where an enemy base can be.
- What its unit types are good against. It gets names and health, not weapons or ranges.
- Special powers, upgrades it could ask for, and the enemy's faction beyond a name.
- A way to say what it needs that a script can read; today it is prose in its TELL line.
- Several Haikus at once, each with its own officer and units; today one Haiku has all.

## Known problems

- **Fog of war**: Pangi saw "something bad happening to the fog of war": black cells on the rim
  of a large clear circle around the base. Black appears when sight is taken from a cell twice
  (`PartitionCell::removeLooker`). Not explained yet. Suspect: the save and reload that every
  restart does. To test: a match played with no restart.
- A restart saves and reloads the match; the Lua scripts are not in the save, so the commander
  loads the default script again and the Haiku starts a new conversation.
- The base Generals target no longer builds from this branch (shared code calls Zero Hour only).
- The chat box in the panel and the minimap pulse were never tried by a person.
- `minilua.h` uses `INT64_MAX` without `<stdint.h>`; `UnitScriptLua.c` includes it itself.
- `tablet.py` on this PC has no `picture` command and cannot read a canvas that holds a
  picture; `ra3-haiku/tools/send_picture.py` and `read_over_picture.py` do both.
