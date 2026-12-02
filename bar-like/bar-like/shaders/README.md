shaders
=======

This directory holds the GLSL shaders of the game. `../data/render.yaml` names them, and they are
compiled when the program parses that config at start.

| File             | What it does                                                               |
|------------------|----------------------------------------------------------------------------|
| `shape.vert`     | It places one vertex of a shape on the screen and tints its colour, from a |
|                  | matrix and a tint given as push constants.                                 |
| `shape.frag`     | It paints a shape with the colour its vertices carry, converted from sRGB  |
|                  | to linear light.                                                           |
| `gl_window.vert` | It places the corners of a picture over the whole of its target.           |
| `gl_window.frag` | It shows the picture of OpenGL's window, converted from sRGB to linear     |
|                  | light.                                                                     |
| `gl_scene.frag`  | It puts the picture of the scene of bar-like into a picture of OpenGL: the |
|                  | colour as a screen shows it, faded by Recoil's fog, and the depth.         |
| `gl_ground.frag` | It puts the ground alone into several pictures of OpenGL at once: the way  |
|                  | it faces, its colour, plain values and its depth.                          |
