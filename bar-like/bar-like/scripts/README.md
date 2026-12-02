scripts
=======

This directory holds the Lua scripts, which carry the high level logic of the game. The config loads
`main.lua`, and `main.lua` requires the others as `scripts.<name>`.

| File             | What it does                                                                  |
|------------------|-------------------------------------------------------------------------------|
| `main.lua`       | It holds the main coroutine and the frame function, and it runs a test when   |
|                  | the program is started with one.                                              |
| `input.lua`      | It answers what the keyboard, the mouse and the window are doing, from the    |
|                  | real devices or from a test's script, and hands them to RecoilEngine in the   |
|                  | world of BAR.                                                                 |
| `world.lua`      | It is what the scene asks about the world it shows: the ground, the things on |
|                  | it, the passing of time and the sending of things. It answers from one of the |
|                  | two worlds below.                                                             |
| `world_own.lua`  | It is the world of the game of bar-like itself: the mock map, the troops and  |
|                  | the mock mover, from the three files below.                                   |
| `world_bar.lua`  | It is the world of Beyond All Reason: it starts RecoilEngine's engine on the  |
|                  | flat map, steps it once a frame and reads its units. It tells Recoil the size |
|                  | of the window, and in a test it turns Recoil's sound off. It says the colour  |
|                  | of the ground in this world.                                                  |
| `map.lua`        | It holds the mock map and answers the height of the ground.                   |
| `troops.lua`     | It holds the troops, makes the squads the game starts with and sends a group  |
|                  | of them to a place.                                                           |
| `sim.lua`        | It advances the simulation of the troops in steps of a fixed length, 30 to a  |
|                  | second.                                                                       |
| `camera_ctl.lua` | It moves the camera from the input and switches its two modes.                |
| `selection.lua`  | It selects things of the world with a click or a dragged rectangle.           |
| `orders.lua`     | It turns a click of the right button into a move order for the selected       |
|                  | things.                                                                       |
| `render.lua`     | It draws a frame: the ground with its grid, the boxes the world asks for and  |
|                  | the selection rectangle. With the OpenGL layer the scene goes into a picture  |
|                  | of its own, OpenGL's recorded frames are replayed, and the picture of         |
|                  | OpenGL's window is shown. It hands the frame to the card without waiting; the |
|                  | next frame waits before it records.                                           |
