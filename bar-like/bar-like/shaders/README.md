shaders
=======

This directory holds the GLSL shaders of the game. `../data/render.yaml` names them, and they are
compiled when the program parses that config at start.

| File                 | What it does                                                              |
|----------------------|---------------------------------------------------------------------------|
| `ground.vert`        | It places one vertex of a piece of the ground on the screen, from a       |
|                      | matrix given as push constants, and passes on where the vertex lies on    |
|                      | the grid.                                                                 |
| `ground.frag`        | It paints the ground with the colour the map gave it and the lines of the |
|                      | grid over it, converted from sRGB to linear light.                        |
| `ground_normal.frag` | It paints the ground with the direction it faces in the place of a        |
|                      | colour.                                                                   |
| `gl_window.vert`     | It places the corners of a picture over the whole of its target.          |
| `gl_window.frag`     | It shows the picture of OpenGL's window, converted from sRGB to linear    |
|                      | light.                                                                    |
| `gl_scene.frag`      | It puts the picture of the scene of bar-like into a picture of OpenGL:    |
|                      | the colour as a screen shows it, faded by Recoil's fog, and the depth.    |
| `gl_ground.frag`     | It puts the ground alone into several pictures of OpenGL at once: the way |
|                      | it faces, its colour, plain values and its depth.                         |
