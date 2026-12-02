#ifndef SHAPES_COMPOSER_H
#define SHAPES_COMPOSER_H

#include "bar_like_composer.h"

/**
 * shape_vertex_t is one corner of a shape as the vertex buffer holds it: a position followed by a
 * colour, 24 bytes together. 29-11-2026
 */
struct shape_vertex_t {
    float pos[3];
    float color[3];
};

/**
 * shapes_register_meta gives Lua the functions that write the vertices of the shapes the
 * ground is drawn with. Each of the three meshes is written into a memory block Lua names,
 * and the function answers how many vertices it wrote; a block too small for the shape
 * raises a Lua error. 02-12-2026
 *
 * | Lua function                               | What it writes                               |
 * |--------------------------------------------|----------------------------------------------|
 * | vc.shape_vertex_size()                     | Nothing; it answers the bytes of one vertex. |
 * | vc.grid_mesh(ptr, cap, x, z, half_cells,   | The lines of a square grid that lies on the  |
 * |              cell, ground)                 | given ground, centred on the place (x, z),   |
 * |                                            | half_cells cells to each side, each cell     |
 * |                                            | `cell` units wide.                           |
 * | vc.ground_mesh(ptr, cap, x, z, half_cells, | The triangles of the surface of the ground   |
 * |                cell, ground, r, g, b)      | under that grid, two for every cell, with    |
 * |                                            | corners where the lines of the grid cross,   |
 * |                                            | all in the colour (r, g, b).                 |
 * | vc.ground_normal_mesh(ptr, cap, x, z,      | The same triangles; in the place of a colour |
 * |                       half_cells, cell,    | each corner carries the direction the ground |
 * |                       ground)              | itself faces there, a vector of length 1     |
 * |                                            | whose three numbers are brought from -1 to 1 |
 * |                                            | into 0 to 1.                                 |
 *
 * `cap` is the size of the block at `ptr`, in bytes.
 *
 * @param vs  The state the functions are registered in.
 *
 * @return 0 on success and a negative value when the registration failed.
 */
int shapes_register_meta(vc::virt_state_t *vs);

#endif
