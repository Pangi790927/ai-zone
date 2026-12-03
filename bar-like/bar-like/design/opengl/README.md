opengl
======

RecoilEngine and the scripts of Beyond All Reason draw with OpenGL, and bar-like draws with Vulkan.
This folder holds the plan by which BAR's own drawing, its units, effects and interface, appears in
the window of bar-like: the OpenGL functions that Recoil calls are implemented by bar-like on its
own Vulkan renderer. No OpenGL driver is used.

## Status

BAR's interface is drawn in our window with its text: the top bar with its numbers, the build menu
with its costs and tabs, the order menu with its labels, the panel of the selected unit with its
figures, the console lines and the music player. Stage 2c is done. Recoil's windowed flavour runs a
match of BAR inside a second program, `build/bar-like-gl`, in which every OpenGL function is ours.
The layer, in `src/gl/`, keeps a model of the OpenGL state, answers what Recoil and BAR ask and
counts every call. Every draw, old-style or with a shader program, into the window or into a
texture, is recorded while Recoil makes its step, with the contents of its buffers and the values of
its program as they stood, and put in a queue. `src/gl_glsl/` translates the GLSL of a program to
SPIR-V when the program is linked. `src/gl_draw/` replays every recorded frame once with Vulkan,
into pictures that persist, and shows the picture of OpenGL's window in every frame. Stage 3 is done
but for what needs the input of stage 4 to be seen. The units are drawn, as BAR draws them, with
their textures, and so are the marks BAR puts at units, the signs on the minimap, and the effects of
a fight: beams, shots, smoke, debris and wrecks. The old style is drawn with programs that the layer
writes itself, with its lighting and its fog. All 199 programs a match links translate. Not seen yet
are the spray of building and a menu BAR builds with RmlUi, because nothing can be ordered or opened
without input. The first run of stage 4 is done: the scene of bar-like is drawn from Recoil's view
into a picture of its own and put into OpenGL's picture of the window, colour and depth, at the
moment Recoil asks for its ground, and that picture is shown as it is. The units stand on our ground
and hide it, and what OpenGL blends over the ground is blended as OpenGL blends. Stage 4 is done:
the mouse and the keys of our window reach BAR, whose own interface moves the camera, selects units,
gives orders, builds and takes typed text; the cursor is the window's own, with the pictures BAR
gives it. Tests play a match this way. The user played a match by hand in the visible window and
found faults of drawing that all came from the ground. The ground drawer of bar-like now does what
Recoil's own does in the pass the player sees: the pictures a game reads the unlit ground from hold
the ground of bar-like, which has a filled surface and Recoil's fog. 02-12-2026 Recoil believes its
window has the size of ours and follows it when it changes. The program reaches no window of
Recoil's and no OpenGL driver, which a check at every link makes sure of. The older program, on
Recoil's flavour without a window, is kept and still passes its test. 01-12-2026

## What a frame is made of

The layer counted a run of about 400 frames: 2.2 million calls of 197 different functions, about
3,700 calls of 108 functions in one late frame. The most called are the switches of state and the
bindings (`glDisable`, `glEnable`, `glBindBuffer`, `glBindVertexArray`, `glBindTexture`,
`glUseProgram`, `glActiveTexture`), and right after them the old style: vertices given one by one,
the matrix stack, and saved state. After stage 3 a late frame replays about 165 items and leaves
none out; over a run about 100 draws are left out, for stippled lines and for a kind of vertex
arrays. A late frame of a calm match takes about 11 ms at 1280x720, with the checking layer of
Vulkan off: 7 ms in Recoil's turn, of which 2 are spent inside the functions of the layer, 1.6 ms in
the replay and 0.8 ms to hand the frame to the card. The card needs about 10 ms for such a frame, in
40 render passes, and draws it while Recoil makes its next turn. A frame of a fight of some 110
units takes about 25 ms: 17 ms in Recoil's turn, 4 of them in the layer, and 6 ms in the replay of
about 710 draws. A test run keeps the checking layer on and pays for it in the replay. The layer
holds 279 MB of pixels at a late frame, and 946 MB at its peak while a match loads.

## Where the seam is

Recoil's code reaches OpenGL in one way: every function is a pointer that a small library, glad,
fills when the program starts. bar-like defines those pointers itself and fills them with its own
functions, so no file of Recoil changes for it. The functions through which BAR's Lua draws are thin
wrappers of Recoil over the same pointers, so they are covered by the same layer.

Recoil has two flavours. The one bar-like used so far is the flavour without a window, in which
Recoil compiles out its textures, its text and much else, and tells BAR's scripts not to draw. The
emulation needs the windowed flavour, built by Recoil's own build system as the other one is.

## What was measured

| What                                                | How much                                 |
|-----------------------------------------------------|------------------------------------------|
| OpenGL functions that Recoil's own code names       | 305, at 4,871 places in 135 files        |
| of those, the old style that Vulkan has no          | 72 functions, at 1,558 places            |
| counterpart for: drawing vertex by vertex, the      |                                          |
| matrix stack, stored drawings, saved state, drawing |                                          |
| without a shader                                    |                                          |
| Drawing functions that BAR's Lua names              | 134, in 262 of its 1,134 files           |
| Shaders that BAR carries                            | 296 sources, 26,087 lines; 79 are files  |
|                                                     | and 217 are written inside Lua           |
| Shaders of Recoil's own content                     | 58 sources, and 20 programs in the older |
|                                                     | assembly form                            |
| BAR's shaders by dialect                            | 121 are of version 420, 53 of 330, 29 of |
|                                                     | 430, 39 are written in a compatibility   |
|                                                     | dialect, 19 are older than 140, and 35   |
|                                                     | name no version                          |

BAR draws its units itself, from Lua, with the functions of OpenGL 4: many units in one draw call,
and blocks of data shared with the shaders. Its interface, the bars and the menus, is drawn almost
only in the old style, without shaders. Text is drawn by Recoil's font code. BAR's newer screens use
a second interface system, RmlUi, whose library carries a Vulkan renderer of its own.

## How shaders reach Vulkan

The translator that bar-like already links, glslang, was tried on every shader that could be read
whole, 292 of BAR and 57 of Recoil. It turns 130 of BAR's and 10 of Recoil's into the form Vulkan
takes as they stand. After a trial rewrite of the old names, 177 and 46 translate. The other 114 of
BAR's sources are put together while the game runs and could not be tried. The dialects it refuses
outright are the compatibility ones and those older than version 140; they need the rewrite first.
That a shader translates does not yet show that it draws the right picture.

Since stage 2c the translation is built, in `src/gl_glsl/`. The preprocessor of glslang runs over a
source first. A rewrite then gives the old names their new ones, turns the state that old shaders
read, such as the matrices, into values the layer fills in at each draw, and writes a location or a
binding on every input, output, sampler and block. glslang compiles the result and gathers the loose
values of a program into one block, whose layout it reports; the layer answers what a program is
asked from that report. A tail added to every shader turns OpenGL's depth into Vulkan's and does the
alpha test. A geometry stage is translated the same way, and the state of the old style that a
shader may read, such as the lights, is given to it as values. In a match all 199 programs
translate.

## Stages

| Stage | What it reaches                                                | State            |
|-------|----------------------------------------------------------------|------------------|
| 1     | Recoil's windowed flavour runs inside the program against a    | done             |
|       | hollow layer: every OpenGL function is ours, queries are       |                  |
|       | answered, nothing is drawn, and every call is counted.         |                  |
| 2a    | The old-style drawing appears in our window: vertices given    | done             |
|       | one by one, the matrix stack, stored drawings and textures,    |                  |
|       | drawn without a shader into the window itself. The layer       |                  |
|       | records these draws while Recoil makes its step, and our frame |                  |
|       | replays them over our scene. Tests draw known shapes through   |                  |
|       | the layer and read the pixels.                                 |                  |
| 2b    | Drawing into textures, which BAR's panels use. OpenGL's        | done             |
|       | picture of the window is a target of our own, laid over our    |                  |
|       | scene, with a stencil buffer and OpenGL's own way of blending. |                  |
|       | Every recorded frame is replayed exactly once.                 |                  |
| 2c    | Shader programs and the draws from buffers: the sources are    | done             |
|       | translated, the values given to a program and the contents of  |                  |
|       | buffers are kept as they stood at each draw, and text appears, |                  |
|       | which Recoil draws through a shader.                           |                  |
| 3     | All that is left of the drawing: BAR's own shaders in breadth, | done             |
|       | the units, which BAR draws itself, the effects, the content of |                  |
|       | the minimap and the menus BAR builds with RmlUi.               |                  |
| 4     | One camera and one picture for our scene and BAR's, with one   | done, untried by |
|       | depth, and the mouse and the keys reaching BAR's interface.    | hand             |

## Decisions

- 29-11-2026: The OpenGL functions that BAR's Lua draws with are emulated on our renderer.
- 01-12-2026: The emulation is our own implementation of the OpenGL functions on our Vulkan
  renderer. Using an OpenGL driver and showing its picture in our window was considered and turned
  down; it is not to be proposed again.
- 01-12-2026: The work goes to agents, one stage at a time, and each stage is checked before the
  next is started.
- 01-12-2026: The layer is two halves. `src/gl/` knows OpenGL and no Vulkan; `src/gl_draw/` knows
  Vulkan and no OpenGL. The first hands the second a recorded frame, declared in
  `includes/gl_layer/gl_frame.h`.
- 01-12-2026: The pipelines made and kept by state are written in bar-like, with raw Vulkan, in
  `src/gl_draw/`. Utils was not changed.
- 01-12-2026: Drawing into textures comes before shaders, because more of BAR's interface waits on
  it.
- 01-12-2026: OpenGL's window is a picture of our own, in the values OpenGL wrote, so that OpenGL's
  draws blend among themselves as OpenGL blends. Its alpha holds how much of our scene a pixel
  covers, not what OpenGL's alpha factors say: a draw without blending covers fully, an additive
  draw covers nothing more, and a draw blended with one minus its alpha covers by its alpha.
- 01-12-2026: Every picture keeps OpenGL's lowest row first; only the laying over the scene turns it
  upright.
- 01-12-2026: A framebuffer object is reported complete by OpenGL's own rule, also when the layer
  does not serve it, so that Recoil and BAR take the paths they take on a driver.
- 01-12-2026: Copies between pictures, pixels given to a drawn texture and clears under a mask are
  recorded as draws of a textured rectangle.
- 01-12-2026: A test run presents its frames without waiting for the screen.
- 01-12-2026: A program is always reported as compiled and linked, also when it could not be
  translated, because its source is right for a driver and BAR's widgets remove themselves for good
  on a failure. Its draws are left out and counted, and the reason is logged.
- 01-12-2026: A draw holds the bytes of its buffers and the values of its program as versions that
  never change and are shared between draws; a write makes a new version only when a draw holds the
  old one.
- 01-12-2026: A large block of storage has one buffer on the card for each buffer of OpenGL. A write
  to it is an item of the frame and is replayed in order with the draws, in pieces of 4096 bytes. A
  store that is mapped for good and written without a call is compared with what the card holds at
  the first draw after a bind, a sync, a flush or a swap.
- 01-12-2026: Pixels given to a texture are sent to the card inside the command buffer of the frame.
  The smaller levels of a given texture are made by the card.
- 01-12-2026: The old style is drawn with programs that the layer writes in GLSL from the state that
  matters and keeps by that state; they go through the translator as any program does.
- 01-12-2026: A picture gets the format OpenGL named where the card can draw into it, and 8 bits
  otherwise. A multisampled target is served with one sample.
- 01-12-2026: Compressed textures go to the card as they are, and the renderer takes the bytes of a
  texture away once the card has them.
- 01-12-2026: A query for the samples that passed answers the number of draws recorded inside it, so
  that what BAR gates on it shows.
- 01-12-2026: The checking layer of Vulkan is on in a test run only.
- 01-12-2026: In the world of BAR the camera is Recoil's: the mouse and the keys go to BAR, whose
  own interface moves the camera, selects and gives orders, and the scene of bar-like is drawn from
  Recoil's view.
- 01-12-2026: The scene of bar-like is drawn by its own renderer into a picture of its own, and is
  put into OpenGL's picture, colour and depth, at the moment Recoil asks for its ground.
- 01-12-2026: The bridge keeps Recoil's camera as it is when the ground is asked for, and the camera
  of bar-like sees through it. Every depth picture of OpenGL holds floats, as the depth of the scene
  does, so that the depth is copied without loss.
- 01-12-2026: The alpha of the window no longer holds coverage, and a clear of the window's colour
  is OpenGL's own again. A frame in which the ground was not asked for shows what OpenGL left, as a
  loading screen does.
- 01-12-2026: A scene of a test begins as a frame of Recoil does: a clear, then the ground.
- 02-12-2026: An event travels from GLFW to Recoil in plain values: the input code of bar-like
  queues what the window received, the bridge hands it on, and the stand-in for SDL keeps SDL's
  state and gives Recoil SDL's events at its next step. A test's scripted keyboard and mouse go the
  same way.
- 02-12-2026: What Recoil asks of the window, such as moving the mouse, hiding the cursor or a
  cursor picture, is recorded by the stand-in and served on the window of bar-like after the step.
  In a test run nothing of it touches the real devices.
- 02-12-2026: The cursor is the real cursor of the window, set from the picture Recoil gives SDL.
- 02-12-2026: Closing the window ends the match at once and in order, without BAR's question. In the
  world of BAR the Escape key belongs to BAR.
- 02-12-2026: A draw from buffers made while a stored drawing is open is kept in it with its
  vertices, as OpenGL keeps it.
- 02-12-2026: The ground of bar-like has a filled surface under its grid lines. Its colour is a
  plain grey, set in `scripts/world.lua`, which is also the map's `$minimap`.
- 02-12-2026: The ground drawer of bar-like does what Recoil's own drawer does in the pass the
  player sees. It keeps Recoil's pictures of the unlit ground, clears them in every frame and has
  the ground of bar-like put into them: depth, the way the ground faces, its colour and plain values
  for the rest. It sends the events of the ground under Recoil's conditions and follows the settings
  and the switches of Lua.
- 02-12-2026: The ground stays the scene of bar-like, drawn by its own pipelines. The frame has two
  kinds of placed item: the scene into the target that is bound, faded by Recoil's fog, and the
  ground alone into several pictures at once.
- 02-12-2026: The tests on a match run in directories of their own and start on BAR's default
  settings. A test that needs a part of BAR's interface names it and fails by name when it is not
  there.
- 02-12-2026: A frame is handed to the card and not waited for. The card draws it while Recoil makes
  its next turn, and the next frame waits for it before it records anything; a frame that a test
  saves is waited for at once. Nothing touches the card between two frames: the layer only records
  while Recoil runs.
- 02-12-2026: A buffer of indices keeps the lowest and the highest index of each run of indices a
  draw read from it, until the buffer is written. Before, every draw read all its indices again,
  which took two fifths of Recoil's turn in a fight.
- 02-12-2026: The vertices gathered for a draw from the arrays of the old style are kept, under
  everything they were read from, and a draw that reads the same bytes the same way gets them again.
  At most about a million vertices are kept.
- 02-12-2026: The arrays of one draw that lie in one buffer, a vertex after the other, share one
  version of its bytes, where each array had a copy of its own. The draws of one call that makes
  several draws share what the first of them read of the state.
- 02-12-2026: No option was added for the frame rate, and no draw or feature was taken away.
  `./run.sh --bench` is the measure: the same 300 steps of the same match in every run.
- 01-12-2026: Fresh agents do the work, one run after another; the notes and the code carry the
  state between them.
- 01-12-2026: The stages are not split further. All that is left after stage 2c fits in two stages,
  3 and 4.

## Open points

- The estimate for the whole job is a guess: 6,000 to 10,000 lines for stage 2, and 25,000 to 40,000
  for everything BAR's scripts reach.
- `./run.sh --bar` was played by hand for an hour and a half and ended in order. Whether another
  keyboard layout, the clipboard and the mouse kept inside the window work was not reported.
- A pale beam lies before each unit. It is the lamp BAR gives a unit: it turns with the unit, on the
  code of before the ground's pictures were served as well as after. It was not compared with BAR on
  Recoil, and no test tells a wrong lamp from a right one.
- One of the faults found by hand, the lamp, is shown gone by frames only: its check passes on the
  code of before the fix too. The seam between the copies of the map BAR mirrors around it and the
  contour painted outside the map cannot appear any more, since the copies are not drawn.
- A dark mark with spikes lies around the commander in the first seconds of a match and fades. Which
  part of BAR draws it is not known.
- On this machine, on battery and in a hidden window of 1280x720, a fight of some 110 units shows
  about 39 frames a second with BAR's settings, where it showed 12, and 58 with its lowest, where it
  showed 20; a calm match shows about 90, where it showed 28. At 1920x1200 the fight shows 31 and
  the calm match 41. The visible window was not measured after the change. With the ground drawn in
  pieces the fight shows 40 and the calm match 96 on the default settings, on the flat map and on
  the hills alike; on the lowest preset they show 57 and between 100 and 116. The pieces cost the
  card up to half a millisecond a frame, and the mirrored copies BAR no longer draws save about as
  much on the default settings.
- Recoil's turn and the replay share one thread, so a frame takes the sum of the two. On two threads
  it would take the longer of them, about 19 ms in place of 25 in a fight. It needs Recoil stepped
  on a thread of its own, the bridge read between steps, and the pixels of textures kept unchanged
  once a recorded frame holds them.
- At 1920x1200 the card is the limit in a calm scene: the replay cannot record the next frame while
  the card draws the last, because both use one command buffer and one set of shared buffers.
- BAR's setting for waiting for the screen is not served: the SDL stand-in drops the wish. The
  visible window always waits for the screen, and the tests never do.
- BAR smooths its picture of what the player sees by the count of drawn frames, so the shade of the
  unseen ground differs by a few levels of 255 with the frame rate.
- Some tests count frames where the game counts time, and the camera of a match rests at a slightly
  different place in every run. Three checks failed for it now and then once the frames came faster,
  and were mended: one looked in a single frame for work Recoil does once in several frames, one
  read a single pixel on which a line of the grid may lie, and one read the ground so near a line
  that the lighter rim BAR's sharpening leaves beside it was caught. Others of the kind may remain.
- One line of `data/recoil/bench_busy.txt` is 501 columns wide: it is one value of the start script,
  the list of commands that give the units.
- While a match loads, about 15 seconds, the window shows nothing and does not answer. Recoil can
  load on a thread of its own, which passed one trial; the frame of bar-like would have to hold
  Recoil's lock while it takes the recorded frames.
- A hidden cursor cannot also be kept inside the window; hidden wins. The motion of the mouse while
  the camera is turned is the smoothed one of the window system. Recoil is not told when the window
  is made small or hidden.
- BAR keeps its view and its switched-on widgets between two runs of `./run.sh --bar` in its run
  directory.
- In the world of BAR the ground has the colours its map gives it, with its grid, and it goes on
  beyond the rectangle Recoil plays on. What BAR paints on the ground from Recoil's tables, such as
  the darkening of ground that is not seen, ends at the edge of the rectangle.
- Of the passes Recoil asks of its ground drawer, the one the player sees is served, with its
  deferred part. The shadow pass and the three passes for reflections get no ground, so the ground
  casts and receives no shadow; each needs the scene drawn again from another camera. The ground is
  not shaded by the sun and carries no overlay of sight.
- The depth of the ground in Recoil's pictures equals the depth in the window pixel by pixel, and a
  place of the world rebuilt from it lies within 0.03 of the ground's height; this is checked on
  scenes of the layer's own.
- Of the old style, clip planes, logic operations, texture functions other than two, and one kind of
  vertex arrays are left out. Stippled lines drawn with a program stay whole. Its lighting is
  counted at the vertices and for one side.
- Multisampled textures are not served; multisampled targets are drawn with one sample, so their
  edges are not smoothed.
- A store mapped for good shows a write only after a bind, a sync, a flush or a swap.
- The driver of this machine clears the wrong face of a cube; the layer draws a rectangle instead.
- Nothing was compared with a picture of BAR on Recoil yet.
- Pixels read back from a picture are answered as zeros, because the drawing happens later than the
  call. The match did not read any.
- While a match loads, Recoil finishes about 8,500 frames inside one step; all are replayed in the
  next frame of ours.
- While the window has no area nothing is replayed, and the queue grows.
- A texture whose pixels are given again after a draw was recorded, and before it is replayed, is
  drawn with the newer pixels.
- The layer keeps a copy of the pixels of every texture that is not drawn into, because any of them
  may later be drawn in the old style. Only the first level of a texture is kept.
- A stored drawing runs the calls that take a pointer, such as `glTexImage2D`, at once instead of
  storing them, which differs from OpenGL.
- Recoil's frame has no ground: bar-like gives Recoil a ground drawer that draws nothing, and the
  ground is drawn by our scene. BAR's effects that read Recoil's ground textures get nothing yet.
- Recoil's own ground decals are off on our map, because they read Recoil's own kind of map. BAR's
  decal widget is a separate thing and loads.
- The layer does not report how much video memory there is, which BAR reads in 14 places.

## History

- 01-12-2026: The job was measured by an agent, the way was confirmed as our own implementation, and
  stage 1 was started.
- 01-12-2026: Stage 1 was reached. Recoil's windowed flavour compiled under our seams without an
  error. Two places of Recoil used our ground drawer as if it were Recoil's own and crashed; one is
  answered in the bridge and one by a changed copy.
- 01-12-2026: Stage 2a was reached. Recoil's stand-in for SDL was replaced by ours, which answers
  the size of our window and passes a change of it on. The two extensions for programs written in
  assembly are no longer reported, so Recoil does not try that path. Compressed textures are
  unpacked by the layer. No file of Recoil was changed.
- 01-12-2026: Stage 2b was reached. The frame of a match shows BAR's panels, its build menu and its
  order menu. The tests of `lua/` take 12 seconds with the screen asleep, where they took seven
  minutes.
- 01-12-2026: Stage 2c was reached. Text is readable everywhere in BAR's interface. Recoil deletes a
  shader right after attaching it; the layer now keeps it until it is detached.
- 01-12-2026: The first run of stage 3 drew the units. A binding point number 0 had been taken for
  the plain binding of a buffer, which gave the units' shader the wrong store.
- 01-12-2026: The second run of stage 3 brought the lighting and fog of the old style, wide colours,
  the last targets, and a test with a fight. `shaders/gl_fixed.*` went away.
- 01-12-2026: The first run of stage 4 made one picture of the scene and of OpenGL's drawing, from
  Recoil's camera. A late frame of bar-like takes 21 ms where it took 33, because nothing is drawn
  twice any more.
- 02-12-2026: The second run of stage 4 brought the mouse and the keys to BAR and the heights of the
  map as a texture, which put BAR's rings on the ground. A test plays a match: it moves the camera,
  selects, orders a walk, builds a wind turbine, types a line of chat and opens a window made with
  RmlUi. The suites take 12, 77 and 250 seconds.
- 02-12-2026: The user played a match by hand and reported a cut-off sheet when a radar is picked,
  units white from afar, a seam in the ground around the map, a contour like a stain, and the beam
  before each unit. The sheet, the seam and the contour had one cause: the ground drawer answered
  Recoil's pictures of the unlit ground with no texture, so BAR's shaders read whatever texture was
  left bound and placed their paint from it. The white units came from Recoil's default fog on a map
  that named none. The beam is BAR's own lamp. The ground got a surface, the drawer got Recoil's
  deferred pass, the map got its fog and the ground Recoil's fog. The suites take 9, 124 and 427
  seconds.
- 02-12-2026: The frame rate was raised about threefold without taking a draw away. A bench was
  written first. It showed that two fifths of Recoil's turn in a fight went into reading all indices
  of every draw again, and that the processor and the card waited for each other. The indices'
  ranges are kept, the frame is no longer waited for, and old-style vertices and versions of buffers
  are shared. The saved frames of the layer's own tests are equal byte for byte before and after.
  The suites take 9, 123 and 383 seconds.
- 02-12-2026: The ground of bar-like is drawn in pieces asked from the map, on a map of hills as on
  the flat one and beyond Recoil's rectangle as inside it. BAR's mirrored copies of the map are off.
  The tests grew to 7 on a match in the older program and to 27 in the program with the layer; the
  two suites take 168 and 514 seconds.
- 03-12-2026: The camera of a match goes anywhere on the map and rises to 240,000 units. A frame
  from that height takes no longer than one from near the ground. One test was added, 8 on a match
  in the older program and 28 in the program with the layer; the two suites take 192 and 611
  seconds.
