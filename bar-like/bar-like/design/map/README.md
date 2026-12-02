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

Two maps are in place, and both are stand-ins. The mock map is low rolling hills given by a formula;
the game of bar-like itself runs on it: the grid is drawn on it, the troops stand on it, and a click
finds the point of it under the cursor. The flat map has one height everywhere; Beyond All Reason is
started on it, through RecoilEngine's engine. Neither has edges or stores anything. The structure of
the real map is not decided. 01-12-2026

## Where the real map starts

The rest of the game asks about the ground only through `ground_t`, in `interfaces/ground.h`, which
for now has one question: how high the ground is at a place. A map is a type that derives from
`ground_t`. The two stand-ins are `mock_map_t` and `flat_map_t`, in `includes/map_composer.h` and
`src/map/map_composer.cpp`. `scripts/map.lua` makes the mock for the game of bar-like, and
`scripts/world_bar.lua` makes the flat one for RecoilEngine. The real map starts by taking their
place there, and `ground_t` grows as the game needs to ask more.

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
  the largest we can give BAR, and it can lie anywhere on our map.
- 30-11-2026: BAR's scripts walk the whole map square by square in 50 places, and their cost grows
  with the rectangle's area. Those places are patched, so that they do not bound the rectangle.
- 30-11-2026: While Recoil's code is bridged, the map stays ours, and a mock stands in its place so
  that it is plain where the real map starts.
- 30-11-2026: The first map BAR starts on is a flat map of ours, with a small adapter of ours in
  Recoil's map slot. Recoil's own blank map is not used.

## Open points

- The rectangle Recoil is given starts at the origin of the ground, one unit of length of Recoil is
  one world unit of bar-like, and the rectangle is 512 squares, 4096 units, a side. These three are
  what was simplest for the first start; the level and the size are written in
  `scripts/world_bar.lua`; none of them is decided.
- The heights are handed to Recoil once. What Recoil's simulation changes afterwards stays in
  Recoil's grids, and the ground of bar-like does not learn of it. So that the two cannot disagree
  for now, the description of the flat map tells Recoil that explosions do not dig into the ground;
  BAR on its own maps has craters.
- The ground says nothing about metal, so the flat map has none, and a metal extractor of BAR has
  nowhere to stand. Where metal lies is a question `ground_t` does not have yet.
- Recoil is told that its camera sees the whole map, because the camera that decides what is seen
  will be the one of bar-like. The callers stay right, and they lose time on a large map.
- How large BAR's rectangle can be is not measured. Recoil sets no limit of its own, apart from
  65,535 squares a side in one of its path finders. What bounds it is that Recoil's code and
  Recoil's Lua hold a position in a 32-bit float: a position that is 131,072 world units from the
  rectangle's corner is held in steps of 1/64 of a unit, and the steps double with each doubling of
  the distance.
- The patches to BAR's scripts change code that is neither ours nor Recoil's. Where they are kept,
  and how they follow BAR as it changes, is not decided.
- The ground changes during play (craters, terraforming), and with multiplayer every machine must
  change it the same way.
- Path finding is tied to the size of the map and is of particular interest. Recoil's two path
  finders both prepare data for the whole of a finite map, which an infinite map cannot do. A mock
  mover stands in its place for now (see `../scene/README.md`).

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
