map
===

The map is the centre of bar-like, and it is our own: its structure is not the one of RecoilEngine.
Two targets shape it.

## Targets

- Infinite maps. This is one of the principal targets of the whole project, and it is what makes our
  map very different from the game's.
- Diverse objects on the map, such as houses and vegetation of many kinds. This is the second
  target, and how far it goes is still to be seen.

## Status

One map is in place, and it is a stand-in: the flat map, which has one height everywhere, no edges,
and stores nothing. Beyond All Reason is started on it, through RecoilEngine's engine. The mock map
of low hills went with the small game of bar-like on 02-12-2026, and with it the only ground that
had slopes: the directions the ground faces are now checked on flat ground alone. The structure of
the real map is not decided. 02-12-2026

## Where the real map starts

The rest of bar-like asks about the ground only through `ground_t`, in `interfaces/ground.h`, which
for now has one question: how high the ground is at a place. A map is a type that derives from
`ground_t`. The stand-in is `flat_map_t`, in `includes/map_composer.h` and
`src/map/map_composer.cpp`, and `scripts/world.lua` makes it. The real map starts by taking its
place there, and `ground_t` grows as more has to be asked.

## How RecoilEngine gets the map

Recoil keeps its map in one slot, the class `CReadMap`, as grids of heights with edges, and its
simulation, its path finder and the scripts of a game read those grids. Recoil's own maps fill the
slot from a map file. For bar-like the slot is filled by a class of ours, in
`src/recoil/recoil_ground_map.cpp`, which asks a `ground_t` for the height at every corner of every
square and reads no map file. Recoil is given a rectangle of the ground, described by `recoil_map_t`
in `includes/recoil_composer.h`: the ground and how many squares the rectangle has along each side.
Any ground can be given; the flat map is the one given now.

Recoil also wants a description of the map beside the heights: its name, its gravity, its wind,
where teams start. That is the file `data/recoil/maps/bar_like_flat.sdd/mapinfo.lua`, which Recoil
finds as it finds any map.

| Recoil asks its map for                      | What ours answers                                |
|----------------------------------------------|--------------------------------------------------|
| the heights                                  | They are asked from the ground once, when the    |
|                                              | map is loaded.                                   |
| slopes, the directions the ground faces, and | Recoil's own code counts them from the heights,  |
| heights at coarser steps                     | as it does for its own maps.                     |
| where metal lies                             | There is none anywhere.                          |
| the kind of terrain at a place               | Every place is of the first kind.                |
| trees, rocks and wrecks that the map places  | There are none.                                  |
| the textures of the ground and the object    | The heights, the directions the ground faces and |
| that draws it                                | its light are given as textures and kept up to   |
|                                              | date; where a picture of the ground is asked, a  |
|                                              | plain grey is given. The object draws nothing of |
|                                              | its own: it tells the OpenGL layer where the     |
|                                              | ground of bar-like belongs in Recoil's frame.    |
| which parts of the map the camera sees       | All of it is answered as seen.                   |

## Decisions

- 29-11-2026: The map has a structure of our own, built on our terms so that it stays under our
  control. An earlier attempt found that the engine is practically the map, and that made the map
  hard to expand; bar-like is again built around the map, but around one that is ours.
- 29-11-2026: The structure itself is decided later.
- 29-11-2026: Recoil's map functions are not the design of our map. They become a layer over it (see
  `../recoil_api/README.md`).
- 29-11-2026: The objects that stand on the map are of our own design too. Recoil's features (trees,
  rocks, wrecks) are one use of them, not their model.
- 30-11-2026: BAR plays on a finite rectangle of our map, because its Lua assumes a map with edges:
  its code reads the map's size (`Game.mapSizeX`, `Game.mapSizeZ`) in 146 files. The rectangle is
  the largest we can give BAR, and it can lie anywhere on our map. The decision of 02-12-2026 below
  replaces this one.
- 30-11-2026: BAR's scripts walk the whole map square by square in 50 places, and their cost grows
  with the rectangle's area. Those places are patched, so that they do not bound the rectangle.
- 30-11-2026: While Recoil's code is bridged, the map stays ours, and a mock stands in its place so
  that it is plain where the real map starts.
- 30-11-2026: The first map BAR starts on is a flat map of ours, with a small adapter of ours in
  Recoil's map slot. Recoil's own blank map is not used.
- 02-12-2026: Recoil's path finder of the kind named QTPFS, the only one BAR runs on, and Recoil's
  sight and radar will be changed by bar-like, so they live in `recoil/` as copies. The other path
  finder of Recoil, HAPFS, is not wanted in bar-like.
- 02-12-2026: BAR is no longer to believe that it plays on a rectangle. The map BAR runs on is to
  have no limit of size, as the map of bar-like has none. This replaces the decision of 30-11-2026
  that BAR plays on a finite rectangle. BAR's scripts that read the size of the map are to be
  changed for it.
- 02-12-2026: The code of Recoil that keeps places inside the edges of the map goes.
- 02-12-2026: The parts of Recoil that keep a table over the whole map are to keep their data in
  pieces that are made where something is. Beside the path finder and sight and radar they are the
  tables of the heights and what is counted from them, the map of what blocks each square, the grid
  that finds what is near a place, the smoothed ground that aircraft fly over, and the map of metal.
- 02-12-2026: bar-like is only ever a program with Recoil in it, and for now it runs BAR. The small
  game of bar-like's own is given up.

## Open points

- The rectangle Recoil is given starts at the origin of the ground, one unit of length of Recoil is
  one world unit of bar-like, and the rectangle is 512 squares, 4096 units, a side. These three are
  what was simplest for the first start; the level and the size are written in `scripts/world.lua`;
  none of them is decided.
- The heights are handed to Recoil once. What Recoil's simulation changes afterwards stays in
  Recoil's grids, and the ground of bar-like does not learn of it. So that the two cannot disagree
  for now, the description of the flat map tells Recoil that explosions do not dig into the ground;
  BAR on its own maps has craters.
- The ground says nothing about metal, so the flat map has none, and a metal extractor of BAR has
  nowhere to stand. Where metal lies is a question `ground_t` does not have yet.
- Recoil is told that its camera sees the whole map, because the camera that decides what is seen
  will be the one of bar-like. The callers stay right, and they lose time on a large map.
- BAR's rectangle was measured up to 4096 squares, 32,768 world units, a side, on a flat map with
  two commanders. Each square costs about 255 bytes of memory beside the 6.3 GB the game takes
  anyway, and about 4 seconds of loading for a million squares: 16,384 units a side take 7.3 GB and
  34 seconds, 32,768 take 10.5 GB and 87 seconds. A frame of a calm match takes 12 ms at 4096 units
  a side, 16 ms at 16,384 and 42 ms at 32,768, so something walks the whole rectangle in every
  frame; what does is not found. At 65,536 units a side the same rates give about 23 GB, which this
  machine does not have.
- Recoil sets no limit of its own on the rectangle, apart from 65,535 squares a side in one of its
  path finders. Recoil's code and Recoil's Lua hold a position in a 32-bit float: a position that is
  131,072 world units from the rectangle's corner is held in steps of 1/64 of a unit, and the steps
  double with each doubling of the distance.
- The surface of the ground is one mesh in a buffer of 2 MB, and it takes 590 KB on a rectangle of
  512 squares a side. At the same density of the grid it does not fit from 1024 squares a side on. A
  large map needs its surface drawn in pieces around the camera.
- Recoil reads the heights from tables that are filled once. The user asked whether the tables can
  be replaced by an object that asks the map of bar-like at every read, so that bar-like answers
  itself. Recoil reads them in about 80 places of 30 files, through a dozen functions of
  `ReadMap.h`; a change there recompiles all of Recoil, and the cost of a call for every read is not
  measured. It is not decided.
- The patches to BAR's scripts change code that is neither ours nor Recoil's. Where they are kept,
  and how they follow BAR as it changes, is not decided.
- How a place is held far from the origin is not decided. Recoil holds it in three 32-bit floats, in
  the type it also holds directions, speeds and colours in. The user's thought is a whole number for
  a large tile and a 32-bit float for the place inside it; the other way is a 64-bit float. Either
  needs a type of its own for places first, apart from Recoil's `float3`. A 64-bit float keeps the
  precision a place has today on a map of 4096 units out to about two trillion units, and Recoil's
  library for equal results on every machine, streflop, has the functions for 64-bit floats too;
  nothing of it was tried.
- What BAR's scripts are told when they ask for the size of the map is not decided, nor what the
  small map, the limits of the camera and the areas teams start in mean on a map without edges.
- Whether a piece of a table is ever let go again, and what happens to units far from every player,
  is not decided.
- The ground changes during play (craters, terraforming), and with multiplayer every machine must
  change it the same way.
- Path finding is tied to the size of the map and is of particular interest. Recoil's path finder
  prepares data for the whole of a finite map, which an infinite map cannot do. It lives in
  `recoil/` to be changed for that.

## Where RecoilEngine keeps its map

| Path under `../../../RecoilEngine` | What it is                                                |
|------------------------------------|-----------------------------------------------------------|
| `rts/Map/`                         | This directory holds the map code that does not depend on |
|                                    | the map format: reading, ground queries, metal map, map   |
|                                    | damage and map info.                                      |
| `rts/Map/SMF/`                     | This directory holds the SMF map format (`SMFFormat.h`,   |
|                                    | `SMFMapFile.*`, `SMFReadMap.*`) and the drawing of the    |
|                                    | ground.                                                   |

These two rows only say where to start reading. They come from the file names, not from a study of
the code.

## History

- 29-11-2026: The folder was created from the request that started the project.
- 29-11-2026: The targets and the decision that the map is our own were recorded.
- 30-11-2026: The finite rectangle for BAR was decided: the largest we can give it.
- 30-11-2026: The walks of BAR's scripts over the whole map were decided as patched.
- 30-11-2026: The ground interface and the mock map were written.
- 01-12-2026: The flat map and the class that puts a ground of bar-like into Recoil's map slot were
  written, and Beyond All Reason ran a match on them.
- 02-12-2026: The ground is drawn as a filled surface under its grid lines. The flat map names its
  fog, the one the map template of Beyond All Reason names, which begins just before the far end of
  the view; without it Recoil's default fog made units pale from afar.
- 02-12-2026: The user asked how large the map can be. BAR's rectangle was measured up to 32,768
  units a side, and the parts of Recoil that expect a map with edges were listed. The user decided
  that BAR's map is to have no limit either, that the edges go, and that path finding and sight and
  radar live in bar-like to be changed for it.
