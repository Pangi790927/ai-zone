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

Two maps are in place, and both are stand-ins without edges that store nothing: the flat map, which
has one height everywhere and which the tests run on, and the map of hills, whose ground is a
formula of the place. Beyond All Reason is started on either, through RecoilEngine's engine, on a
rectangle that may lie anywhere on the map: `./run.sh --map hills --place 50000 -20000`. The ground
is drawn in pieces that the map answers, finer near the eye and coarser far from it, and it is drawn
beyond Recoil's rectangle as inside it. The camera of a match goes anywhere on the map and rises to
240,000 world units, which are 15,000 metres. Recoil's simulation still knows only its rectangle.
The structure of the real map is not decided. 03-12-2026

## Where the real map starts

The rest of bar-like asks about the ground only through `ground_t`, in `interfaces/ground.h`. A map
is a type that derives from `ground_t` and answers `height`; the two other questions have answers
built on `height`, which a map replaces where it knows better. The real map starts by taking the
place of the stand-ins, and `ground_t` grows as more has to be asked.

| Question of `ground_t`  | What it asks, and who asks                                        |
|-------------------------|-------------------------------------------------------------------|
| `height(x, z)`          | It asks how high the ground is at a place. It is the exact        |
|                         | question: what stands on the ground stands at this height. The    |
|                         | camera and the tests ask it, and Recoil's cameras ask it for the  |
|                         | ground beyond Recoil's rectangle.                                 |
| `piece(ask, answer)`    | It asks for a square piece of the ground to draw: a corner, a     |
|                         | side and a wished count of cells. The map answers a lattice of    |
|                         | samples, each a height, the direction the ground faces and a      |
|                         | colour, and it chooses the count of cells itself, from 1 to 128,  |
|                         | so it may answer coarser or finer than it was asked. One rule     |
|                         | binds it: in an answer whose step is 8 world units, the width of  |
|                         | a square of Recoil, every height is what `height` answers there.  |
|                         | The drawing of the ground asks it.                                |
| `heights(x, z, count_x, | It asks for the exact heights of a rectangle of points that lie 8 |
| count_z, heights)`      | world units apart, in one call. The bridge asks it once for the   |
|                         | whole rectangle Recoil plays on.                                  |

A map of one's own starts from `src/map/hill_map.cpp`, whose head lists the four steps: the type is
declared in `includes/map_composer.h`, its answers are written in a file under `src/map/`, a
function that makes it is given to Lua in `src/map/map_composer.cpp`, and `scripts/world.lua` names
it in its table `MAPS`, after which `./run.sh --map <name>` starts a match on it. The map of hills
answers `piece` itself for two reasons that a real map will have too: a coarse answer leaves out the
hills that are narrower than two of its steps, and it gives the ground a colour, lighter where it is
higher.

Recoil counts every place from the corner of its rectangle. So the world gives everything a ground
of the type `moved_ground_t`, which answers each question as the map answers it at the place plus
where that corner lies on the map. Recoil, the camera, the drawing and the tests keep Recoil's
coordinates, and the place is added in that one type.

## What is asked of the ground

The user writes the real map and wants it to answer every question about the ground itself, freely,
and coarser where the ground is far from the eye. So the questions were counted, in Recoil's code at
commit 09b138b13b without its own map format and without HAPFS. What the simulation is told must be
exact and the same on every machine; only what is drawn may be coarser. 02-12-2026

| Question                     | Who asks, and how                                                 |
|------------------------------|-------------------------------------------------------------------|
| The height at a place        | Nearly all of the simulation asks this way, one place or the      |
|                              | footprint of a unit at a time: about 280 calls go through         |
|                              | Recoil's class `CGround`, 60 more read a table directly.          |
| A block of squares at a step | Two readers need many values at once and are the hot ones. Sight  |
|                              | and radar read a disc of thousands of values a unit, which are    |
|                              | means over 2, 4 or more squares. The path finder reads 16 by 16   |
|                              | squares at a time: the highest point, the slope and the kind of   |
|                              | terrain of each. Explosions, the smoothed ground of aircraft and  |
|                              | the textures of the ground read rectangles too, once an event.    |
| The kind of terrain and the  | Movement and building ask for the kind; extractors ask for the    |
| metal at a place             | metal of a few cells together.                                    |
| The lowest and the highest   | Recoil asks it of the whole map in 35 places, two of them in the  |
| ground                       | simulation. A map without edges cannot answer that; a bound for   |
|                              | an area can stand in its place.                                   |
| A change of the ground       | 24 places write heights, for explosions and for the terraforming  |
|                              | of a game's scripts, as a rectangle each. All tell of the change  |
|                              | through one function, `IMapDamage::RecalcArea`, and the path      |
|                              | finder, the blocking map, the features, ground movement and the   |
|                              | drawing listen. The height a place had before any change is asked |
|                              | too.                                                              |
| A piece of surface to draw   | The drawing of bar-like asks for a square piece with a number of  |
|                              | cells, around the camera, and the map answers as finely as it     |
|                              | chooses.                                                          |
| The ground as the player     | Recoil keeps a second copy of the heights and of two tables of    |
| last saw it                  | directions that follows the first only where the player has       |
|                              | sight. About 126 calls of the interface and the drawing read it.  |

Three questions of Recoil do not fit a map without edges as they stand: the lowest and highest
ground of the whole map, every cell of one kind of terrain, which one place asks, and a table of the
whole map in one piece, which the interface of native AIs, saved games and the comparison of
machines ask for. Slopes, directions and where a line meets the ground can be counted from the
heights by default.

## How RecoilEngine gets the map

Recoil keeps its map in one slot, the class `CReadMap`, as grids of heights with edges, and its
simulation, its path finder and the scripts of a game read those grids. Recoil's own maps fill the
slot from a map file. For bar-like the slot is filled by a class of ours, in
`src/recoil/recoil_ground_map.cpp`, which asks a `ground_t` for the heights at the corners of all
squares in one question and reads no map file. Recoil is given a rectangle of the ground, described
by `recoil_map_t` in `includes/recoil_composer.h`: the ground and how many squares the rectangle has
along each side. Any ground can be given.

Recoil also wants a description of the map beside the heights: its name, its gravity, its wind,
where teams start. That is the file `data/recoil/maps/bar_like_flat.sdd/mapinfo.lua`, which Recoil
finds as it finds any map; the one description is told for every map of bar-like.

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
  finder of Recoil, HAPFS, is not wanted in bar-like: it is neither compiled nor linked, the clone
  of Recoil stays as it is, and a game that asks for it runs on QTPFS and is told so in the log of
  the match.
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
- 02-12-2026: The user builds the map and wants to choose freely how it answers each question, with
  far ground drawn at a lower quality. So the drawing asks the map for pieces and takes what the map
  answers, and no part of bar-like keeps a format of the ground of its own.
- 02-12-2026: A piece is answered as samples on a square lattice, not as free triangles. The drawing
  makes the triangles, and splits a cell along the diagonal Recoil splits a square of its heights
  along, so that at the step of 8 units the surface drawn is the surface Recoil's simulation stands
  on.
- 02-12-2026: The pieces are the squares of a tree. A piece of the finest level is 256 units wide, a
  piece of each level above it twice as wide, and each is asked with 32 cells. A piece is replaced
  by its four parts while one of its cells would be drawn wider than 12 pixels. Each piece has a rim
  that hangs two of its steps down, which closes the gaps where pieces of two levels meet.
- 02-12-2026: The description of the map tells Recoil that the map has no plane of water
  (`voidwater`). The part of BAR's interface that draws mirrored copies of the map around it takes
  itself out when it reads that, so the ground of bar-like is what is seen beyond the rectangle. In
  Recoil the switch only concerns the drawing of water.
- 03-12-2026: One world unit of bar-like is one unit of length of Recoil, an elmo, and 16 of them
  are one metre.
- 03-12-2026: The camera of a match goes anywhere on the map. The user wants to zoom out to 15,000
  metres at the most, so the eye rises to 240,000 world units above the ground and no higher. The
  number is written once, as `BAR_LIKE_VIEW_HEIGHT` in `recoil_seams/bar_like_view.h`, and every
  camera of Recoil reads it.
- 03-12-2026: Recoil's cameras live in `recoil/Game/` as copies. They no longer keep the point they
  look at inside the rectangle, and they ask about the ground through
  `recoil_seams/bar_like_view.h`: inside the rectangle the answer is Recoil's own, beyond it the
  answer of `ground_t`.
- 03-12-2026: The view is drawn as far as its farthest corner meets level ground, between 2 and 4
  times the height of the eye, and to 960,000 units at the most. Recoil drew to 2 heights and to
  32,768 units at the most. The near distance stays a thousandth of the far one, and at least 4
  units.
- 03-12-2026: The matrix of the view is made at the origin and then moved to the eye. Recoil made it
  from the eye and a point one unit ahead, which a 32-bit float holds too coarsely far from the
  origin: at 200,000 units the place looked at was drawn 4 pixels off the middle of the window.
- 03-12-2026: Where the camera rests on Recoil's smoothed ground, which ends at the rectangle, the
  lift of that ground over the real one fades out over 512 units beyond the edge, so the eye does
  not jump there.

## What BAR's scripts assume of the map

The scripts of Beyond All Reason at commit e2a10fff were read for everything that assumes a map with
edges. 02-12-2026

- 149 files name the size of the map: 77 are always loaded in a match, 32 are tools, 15 belong to
  AIs and to the modes against the computer, 4 to missions and 21 to tests.
- 43 loops walk the whole map, 12 of them in files a match always loads. One file, `gui_pip.lua`,
  holds 190 of the 474 lines that name the size.
- 40 files copy the size when they load. So the walks and the textures have to be changed before the
  number they are told changes.
- 61 files make or read a texture that covers the whole map; each would become a window on the part
  of the map that is shown.
- 37 files ask whether the map has water, or for its lowest and highest ground.
- One rule of the game, `unit_prevent_aircraft_hax.lua`, destroys units that move far outside the
  map.
- Six things have no meaning on a map without edges and need a decision each: what the small map
  shows when it is zoomed out fully, the areas teams start in, where metal lies, the area in which
  the simulation places things at random, the map's water and its extremes, and the textures of the
  whole map.

## The satellite commander

The user's thought of 02-12-2026 answers what BAR is told the map is. A drone, the satellite
commander, is no troop: it says what counts as the map. It stays at a distance above the ground,
about 4096 world units, and the map, for everything that asks for one, is what lies inside a sphere
around it, on the ground about three by three of today's rectangle, 12,288 units across. Moving the
drone moves the view. The small map, the game's textures of the whole map and the limits of the
camera would all be that window, and because the drone is a unit of the simulation every machine
knows where it is. A window of that size is affordable by the measurements below. It cannot be had
by moving Recoil's rectangle, which would change the coordinates of every unit; it needs Recoil's
tables kept in pieces first.

- 02-12-2026: Each player has one drone of their own. The user plans several drones a player later,
  each with a game of its own; that is not built for now.
- 02-12-2026: The player moves the drone as any unit is moved, by selecting it and ordering a move.
- 02-12-2026: The camera is not held by the sphere: it may go anywhere on the map. The game is seen
  only inside the sphere of the drone. This replaces the first wording, in which moving the drone
  was the way to move the view.
- 02-12-2026: The drone is built in steps. First the camera is freed from Recoil's rectangle and the
  drone becomes a unit of the match whose sphere bounds what is shown of the game, while Recoil's
  simulation stays in its rectangle. Then the simulation is made to run anywhere. Last, BAR is told
  the window of the drone as its map.
- 02-12-2026: The world keeps running outside every sphere. So the simulation needs its tables
  wherever a unit is, and a sphere bounds what its player is shown, not what is simulated.
- 02-12-2026: The drone cannot be touched: nothing attacks it and nothing destroys it.
- Whether a player can order units that lie outside the sphere, and what the player is told of them,
  is not said yet.
- Whether the ground outside the sphere is drawn is not said in so many words. It is taken that it
  is, since the user builds the map and wants to go anywhere with the camera.
- The heights of the drone and of its sphere were said before the scale was. 4096 world units are
  256 metres and a disc of 12,288 units is 768 metres across; seen from the greatest height of the
  camera, 15,000 metres, the disc is a small spot. The numbers are taken as world units, because the
  user tied the disc to three times today's rectangle.

Recoil's and BAR's code was read for the first step, and nothing of it was run. 02-12-2026

- The drone can be added without a change to BAR's clone, as an archive of ours that Recoil loads
  over the game, a mutator: `data/recoil/games/bar_like.sdd`, named in the start script beside the
  game. A file of ours wins over BAR's file of the same path, so the archive can also hold the
  changes to BAR's scripts. It is not tried and not decided.
- BAR's own satellite, `units/other/armsat.lua`, is the model of the unit: it flies, hovers at a
  height that has no cap, blocks nothing and cannot be captured or reclaimed. A rule of ours spawns
  it, takes all damage from it and keeps it out of the count that ends a match.
- Recoil drops an order to move to a place outside its rectangle, and a rule of BAR destroys a
  mobile unit 1800 units beyond the edge. So the drone moves inside the rectangle until the
  simulation runs anywhere.
- A click selects the drone only from a camera above it, so a key selects it too.
- The picture can be cut at the sphere in three ways: one pass after the world is drawn that
  rebuilds each pixel's place from the depth, a test for every object before it is drawn, or a test
  in every fragment shader. The first is taken for the first version. It judges what writes no depth
  by the surface behind it, and what BAR draws after the world, such as icons, bars of health and
  lines of orders, escapes it.
- With the sphere at its size the disc on the ground covers the whole rectangle of today, so nothing
  of a match is cut until the simulation runs beyond the rectangle.

## Open points

- The rectangle Recoil is given is 512 squares, 4096 units, a side, which is written in
  `scripts/world.lua`. Its size is not decided. Where the rectangle lies on the map is said on the
  command line.
- The place of the ground under the mouse, which orders, selection and BAR's scripts ask Recoil for,
  is still found on Recoil's tables and ends at the rectangle. This is read from the code and not
  run.
- Two of Recoil's cameras are slow to bring high: the wheel of the first-person camera moves 25
  units a notch, and that camera and the turning overhead camera pan at one speed at any height.
  BAR's default camera multiplies its distance by 1.175 a notch, about 35 notches from 900 units to
  the greatest height.
- BAR's `common/camera_math.lua` keeps a scripted flight of the camera inside the map and below 9000
  units when it hands the view back; it acts only then.
- Recoil's free camera was changed and not run; it is off by default. That the mouse at an edge of
  the window scrolls the view out of the rectangle was seen and has no check.
- A line of sight of the camera is walked in strides that grow with its length, so it can step over
  a hill narrower than the 256th part of the distance walked.
- From the greatest height the map of hills is one flat grey, because a coarse piece leaves out the
  hills that are narrower than two of its steps.
- The pieces of the ground are asked on a lattice that starts at the corner of Recoil's rectangle,
  not at the origin of the map. A map that stores its ground in tiles is asked along its own tiles
  only when the place of the rectangle is a multiple of the width of the widest piece.
- All pieces a view needs and does not have are asked in the same frame, and nothing is drawn in the
  place of a piece that is not there yet. A map that answers slowly holds the frame up.
- A map cannot tell that its ground changed, so a piece that was asked once is kept as it was
  answered.
- How high and how low the ground of a coarse piece lies is taken from its samples, widened by one
  of its steps. A peak that is narrower than a step of a coarse piece may be left out of the view,
  or drawn too coarsely, from afar.
- A line of the grid that lies on the crest of a hill, seen against farther ground, loses about half
  its pixels there. The lines of the two centres never fade with distance.
- The small map of BAR and the picture of the ground Recoil gives a game are one grey, while the map
  of hills gives its pieces greys by height. The description Recoil is told keeps the name of the
  flat map for every map.
- The pieces lie in buffers the processor writes directly, which was run on one card only, an
  integrated one.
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
- Recoil sets no limit of its own on the rectangle, apart from 65,535 squares a side in its path
  finder. Recoil's code and Recoil's Lua hold a position in a 32-bit float: a position that is
  131,072 world units from the rectangle's corner is held in steps of 1/64 of a unit, and the steps
  double with each doubling of the distance.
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
  small map and the areas teams start in mean on a map without edges.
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
- 02-12-2026: HAPFS was taken out of both programs: 471 of its symbols were in each before and none
  is after. What Recoil asks of its ground was counted, as the list of questions the map of the user
  is to answer.
