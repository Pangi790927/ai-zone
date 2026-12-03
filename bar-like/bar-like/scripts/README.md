scripts
=======

This directory holds the Lua scripts, which carry the high level logic of the game. The config loads
`main.lua`, and `main.lua` requires the others as `scripts.<name>`.

| File         | What it does                                                                  |
|--------------|-------------------------------------------------------------------------------|
| `main.lua`   | It holds the main coroutine and the frame function, and it runs a test when   |
|              | the program is started with one.                                              |
| `input.lua`  | It takes in what the window received, or what a test scripted for the         |
|              | keyboard and the mouse, hands it to RecoilEngine and serves on the window     |
|              | what Recoil asks of it.                                                       |
| `world.lua`  | It is the world the scene shows: the ground, the camera and the match of      |
|              | Beyond All Reason. It lists the maps by name and makes the one the command    |
|              | line names, at the place it names. It starts RecoilEngine when the program    |
|              | was started with a match, steps it once a frame, reads its units and brings   |
|              | the camera to Recoil's view. It tells Recoil the size of the window, turns    |
|              | Recoil's sound off in a test, and says the colour and the grid of the ground. |
| `render.lua` | It draws a frame: the ground with its grid, in pieces chosen for the view of  |
|              | the camera. With the OpenGL layer the scene goes into a picture of its own,   |
|              | OpenGL's recorded frames are replayed, and the picture of OpenGL's window is  |
|              | shown. It hands the frame to the card without waiting; the next frame waits   |
|              | before it records.                                                            |
