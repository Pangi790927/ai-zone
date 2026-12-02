#include "shapes_composer.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

/* A brighter line is drawn every this many cells. 29-11-2026 */
static const int64_t GRID_MAJOR_EVERY = 8;

/* Copies the vertices into the block at dst and answers how many they are. It throws when the
block, cap bytes long, cannot hold them. 29-11-2026 */
static int64_t shapes_store(void *dst, size_t cap, const std::vector<shape_vertex_t> &verts) {
    size_t bytes = verts.size() * sizeof(shape_vertex_t);
    if (!dst || bytes > cap)
        throw vc::except_t(std::format("A shape of {} bytes does not fit in {} bytes", bytes, cap));
    memcpy(dst, verts.data(), bytes);
    return (int64_t)verts.size();
}

/* Adds one line of a single colour to the vertices. 29-11-2026 */
static void shapes_add_line(std::vector<shape_vertex_t> &verts, glm::vec3 a, glm::vec3 b,
        glm::vec3 color)
{
    verts.push_back({{a.x, a.y, a.z}, {color.r, color.g, color.b}});
    verts.push_back({{b.x, b.y, b.z}, {color.r, color.g, color.b}});
}

/* Answers the colour of the grid line number i, counted from the centre: the centre line takes
the axis colour, every GRID_MAJOR_EVERY-th line is brighter and the rest are dim. 29-11-2026 */
static glm::vec3 grid_line_color(int64_t i, glm::vec3 axis_color) {
    if (i == 0)
        return axis_color;
    if (i % GRID_MAJOR_EVERY == 0)
        return glm::vec3(0.48f, 0.50f, 0.56f);
    return glm::vec3(0.26f, 0.28f, 0.32f);
}

/* A square grid on a ground: where its middle is, how many cells it reaches to each side of
the middle, how wide a cell is, and the ground it lies on. The lines of the grid and the
surface under them are made from it, so that both pass through the same points.
02-12-2026 */
struct shapes_grid_t {
    double x, z;
    int64_t half_cells;
    double cell;
    ground_t *ground;

    /* Answers where on the plane the corner lies that is i cells along x and j cells along z
    from the middle. 02-12-2026 */
    glm::dvec2 place(int64_t i, int64_t j) const {
        return {x + (double)i * cell, z + (double)j * cell};
    }

    /* Answers the point of the ground at that corner. 02-12-2026 */
    glm::vec3 corner(int64_t i, int64_t j) const {
        const glm::dvec2 at = place(i, j);
        return {(float)at.x, (float)ground->height(at.x, at.y), (float)at.y};
    }
};

/* Answers the grid Lua describes, and throws when it names no ground. 02-12-2026 */
static shapes_grid_t shapes_grid(const char *caller, double x, double z, int64_t half_cells,
        double cell, const vc::ref_t<ground_t> &ground)
{
    if (!ground)
        throw vc::except_t(std::format("{} was given no ground", caller));
    return {x, z, half_cells, cell, ground.get()};
}

static int64_t grid_mesh(void *dst, size_t cap, double x, double z, int64_t half_cells,
        double cell, vc::ref_t<ground_t> ground)
{
    const shapes_grid_t grid = shapes_grid("grid_mesh", x, z, half_cells, cell, ground);
    std::vector<shape_vertex_t> verts;
    for (int64_t i = -half_cells; i <= half_cells; i++) {
        /* A line is drawn cell by cell, so that it bends with the ground. When i is 0, the line
        along x and the line along z are the two that cross at the centre. 01-12-2026 */
        for (int64_t j = -half_cells; j < half_cells; j++) {
            shapes_add_line(verts, grid.corner(j, i), grid.corner(j + 1, i),
                    grid_line_color(i, {0.80f, 0.25f, 0.25f}));
            shapes_add_line(verts, grid.corner(i, j), grid.corner(i, j + 1),
                    grid_line_color(i, {0.25f, 0.45f, 0.90f}));
        }
    }
    return shapes_store(dst, cap, verts);
}

/* The part of a cell over which the heights of the ground are compared to tell the direction
the ground faces at a place. It is small, so that the direction is the one of the ground
itself and not of the triangles drawn for it. 02-12-2026 */
static const double GROUND_NORMAL_STEP = 1.0 / 16.0;

/* Answers the direction the ground of a grid faces at a corner, as a vector of length 1,
from the heights a small step to each side of it. 02-12-2026 */
static glm::vec3 grid_normal(const shapes_grid_t &grid, int64_t i, int64_t j) {
    const glm::dvec2 at = grid.place(i, j);
    const double step = grid.cell * GROUND_NORMAL_STEP;
    const double along_x = grid.ground->height(at.x + step, at.y)
            - grid.ground->height(at.x - step, at.y);
    const double along_z = grid.ground->height(at.x, at.y + step)
            - grid.ground->height(at.x, at.y - step);
    return glm::vec3(glm::normalize(glm::dvec3(-along_x, 2.0 * step, -along_z)));
}

/* Writes the surface of a grid: two triangles for every cell, whose corners lie on the
ground. Each corner carries the three numbers `carried` answers for it in the place of a
colour. 02-12-2026 */
template <typename carried_t>
static int64_t shapes_store_surface(void *dst, size_t cap, const shapes_grid_t &grid,
        carried_t carried)
{
    static const int64_t CORNERS[6][2] = {{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}};
    std::vector<shape_vertex_t> verts;
    for (int64_t i = -grid.half_cells; i < grid.half_cells; i++) {
        for (int64_t j = -grid.half_cells; j < grid.half_cells; j++) {
            for (const auto &step : CORNERS) {
                const glm::vec3 at = grid.corner(i + step[0], j + step[1]);
                const glm::vec3 with = carried(i + step[0], j + step[1]);
                verts.push_back({{at.x, at.y, at.z}, {with.x, with.y, with.z}});
            }
        }
    }
    return shapes_store(dst, cap, verts);
}

static int64_t ground_mesh(void *dst, size_t cap, double x, double z, int64_t half_cells,
        double cell, vc::ref_t<ground_t> ground, double r, double g, double b)
{
    const shapes_grid_t grid = shapes_grid("ground_mesh", x, z, half_cells, cell, ground);
    const glm::vec3 colour(r, g, b);
    return shapes_store_surface(dst, cap, grid, [&](int64_t, int64_t) { return colour; });
}

static int64_t ground_normal_mesh(void *dst, size_t cap, double x, double z,
        int64_t half_cells, double cell, vc::ref_t<ground_t> ground)
{
    const shapes_grid_t grid = shapes_grid("ground_normal_mesh", x, z, half_cells, cell,
            ground);
    return shapes_store_surface(dst, cap, grid, [&](int64_t i, int64_t j) {
        return grid_normal(grid, i, j) * 0.5f + 0.5f;
    });
}

/* Adds the two triangles of a four-cornered face, in one shade of grey. 29-11-2026 */
static void shapes_add_quad(std::vector<shape_vertex_t> &verts, glm::vec3 a, glm::vec3 b,
        glm::vec3 c, glm::vec3 d, float shade)
{
    for (glm::vec3 p : {a, b, c, a, c, d})
        verts.push_back({{p.x, p.y, p.z}, {shade, shade, shade}});
}

static int64_t cube_mesh(void *dst, size_t cap) {
    std::vector<shape_vertex_t> verts;
    const float l = -0.5f, h = 0.5f;
    /* Each face has a shade of its own, which is what makes the box read as a solid without any
    lighting; the colour of a troop multiplies it. 29-11-2026 */
    shapes_add_quad(verts, {l, 1, l}, {l, 1, h}, {h, 1, h}, {h, 1, l}, 1.00f);
    shapes_add_quad(verts, {l, 0, l}, {h, 0, l}, {h, 0, h}, {l, 0, h}, 0.35f);
    shapes_add_quad(verts, {l, 0, h}, {h, 0, h}, {h, 1, h}, {l, 1, h}, 0.80f);
    shapes_add_quad(verts, {h, 0, l}, {l, 0, l}, {l, 1, l}, {h, 1, l}, 0.55f);
    shapes_add_quad(verts, {h, 0, h}, {h, 0, l}, {h, 1, l}, {h, 1, h}, 0.68f);
    shapes_add_quad(verts, {l, 0, l}, {l, 0, h}, {l, 1, h}, {l, 1, l}, 0.62f);
    return shapes_store(dst, cap, verts);
}

static int64_t square_mesh(void *dst, size_t cap) {
    std::vector<shape_vertex_t> verts;
    const glm::vec3 white(1.0f);
    shapes_add_line(verts, {0, 0, 0}, {1, 0, 0}, white);
    shapes_add_line(verts, {1, 0, 0}, {1, 1, 0}, white);
    shapes_add_line(verts, {1, 1, 0}, {0, 1, 0}, white);
    shapes_add_line(verts, {0, 1, 0}, {0, 0, 0}, white);
    return shapes_store(dst, cap, verts);
}

static void write_rect_mvp(void *dst, double x0, double y0, double x1, double y1, double width,
        double height)
{
    if (!dst)
        throw vc::except_t("write_rect_mvp needs a place to write to");
    /* The picture spans -1 to 1 on both axes, from its top left corner. 29-11-2026 */
    glm::vec3 from(x0 / width * 2.0 - 1.0, y0 / height * 2.0 - 1.0, 0.0);
    glm::vec3 size((x1 - x0) / width * 2.0, (y1 - y0) / height * 2.0, 1.0);
    glm::mat4 mvp = glm::scale(glm::translate(glm::mat4(1.0f), from), size);
    memcpy(dst, glm::value_ptr(mvp), 16 * sizeof(float));
}

static int64_t shape_vertex_size() {
    return (int64_t)sizeof(shape_vertex_t);
}

int shapes_register_meta(vc::virt_state_t *vs) {
    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"shape_vertex_size", vc::luaw_function_wrapper<shape_vertex_size>},
        {"grid_mesh", vc::luaw_function_wrapper<grid_mesh, void *, size_t, double, double,
                int64_t, double, vc::ref_t<ground_t>>},
        {"ground_mesh", vc::luaw_function_wrapper<ground_mesh, void *, size_t, double, double,
                int64_t, double, vc::ref_t<ground_t>, double, double, double>},
        {"ground_normal_mesh", vc::luaw_function_wrapper<ground_normal_mesh, void *, size_t,
                double, double, int64_t, double, vc::ref_t<ground_t>>},
        {"cube_mesh", vc::luaw_function_wrapper<cube_mesh, void *, size_t>},
        {"square_mesh", vc::luaw_function_wrapper<square_mesh, void *, size_t>},
        {"write_rect_mvp", vc::luaw_function_wrapper<write_rect_mvp, void *, double, double,
                double, double, double, double>},
    }));
    return 0;
}
