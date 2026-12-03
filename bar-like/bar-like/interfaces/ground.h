#ifndef BAR_LIKE_GROUND_H
#define BAR_LIKE_GROUND_H

#ifndef BAR_LIKE_COMPOSER_H
# error "ground.h registers a composer type; include bar_like_composer.h instead."
#endif

VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_GROUND);

/* The step of the exact heights, in world units: the width of a square of RecoilEngine, whose
simulation keeps one height at every corner of a square. 02-12-2026 */
inline constexpr double GROUND_STEP = 8.0;

/* The most cells along a side that an answered piece of the ground may have. 02-12-2026 */
inline constexpr int GROUND_PIECE_MOST_CELLS = 128;

/**
 * ground_piece_ask_t names a square piece of the ground and says how finely the asker would
 * like to have it. 02-12-2026
 */
struct ground_piece_ask_t {
    double x = 0;       /* The corner of the piece where x and z are least, in world units.
                        02-12-2026 */
    double z = 0;
    double side = 0;    /* The length of a side of the piece, in world units. 02-12-2026 */
    int cells = 0;      /* How many cells along a side the asker would like. 02-12-2026 */
};

/**
 * ground_sample_t is what the ground is like at one point, in 12 bytes. 02-12-2026
 */
struct ground_sample_t {
    float height;       /* The y of the ground at the point, in world units. 02-12-2026 */
    int8_t normal[3];   /* The direction the ground faces at the point: x, y and z of a vector
                        of length 1, each multiplied by 127. 02-12-2026 */
    uint8_t colour[3];  /* The colour of the ground at the point: red, green and blue, as a
                        screen shows them. 02-12-2026 */
};

/**
 * ground_piece_t is a square piece of the ground as a lattice of samples. The map chooses how
 * many cells the lattice has, whatever was asked for: fewer for a coarser answer, more for a
 * finer one. 02-12-2026
 */
struct ground_piece_t {
    /* How many cells the lattice has along a side: at least 1 and at most
    GROUND_PIECE_MOST_CELLS. A cell is `side / cells` wide, which is the step of the answer.
    02-12-2026 */
    int cells = 0;

    /* The samples, (cells + 1) along each side, row by row: sample number
    `j * (cells + 1) + i` stands at (x + i * step, z + j * step) of the piece asked for.
    02-12-2026 */
    std::vector<ground_sample_t> samples;
};

/**
 * ground_t is what the rest of bar-like asks about the ground. Every part that needs the
 * ground, such as the camera, the drawing of the ground and the bridge that gives RecoilEngine
 * its map, asks through this interface and never learns which map answers. A map is a type
 * that derives from it and answers `height`; the other questions have answers built on
 * `height`, which a map replaces when it has better ones. 02-12-2026
 *
 * The ground has no edges: any x and z may be asked about. The same question has the same
 * answer for as long as the ground is not changed.
 */
struct ground_t : public vc::object_t {
    ground_t(vc::object_t::Private priv) : vc::object_t(priv) {}
    virtual ~ground_t() {}

    virtual vc::object_type_e type_id() const override { return BL_TYPE_GROUND; }
    static vc::object_type_e type_id_static() { return BL_TYPE_GROUND; }

    /**
     * height answers how high the ground is at a place. It is the exact question: what stands
     * on the ground stands at this height. 30-11-2026
     *
     * @param x, z  The place, in world units.
     *
     * @return The y of the ground there, in world units.
     */
    virtual double height(double x, double z) = 0;

    /**
     * piece answers a square piece of the ground for drawing, as a lattice of samples. The
     * map is free in how finely it answers and in what a coarse answer shows of the ground.
     * One rule binds it: in an answer whose step is GROUND_STEP, the height of every sample
     * is what `height` answers at the sample's point, as a float. 02-12-2026
     *
     * The answer of ground_t itself has as many cells as were asked for, between 1 and
     * GROUND_PIECE_MOST_CELLS. It takes every height from `height`, counts the direction
     * the ground faces from the heights one step of the lattice to each side, and gives the
     * ground one grey.
     *
     * @param ask     The piece, and how many cells along a side the asker would like.
     * @param answer  Where the answer is written; what it held before is dropped.
     */
    virtual void piece(const ground_piece_ask_t &ask, ground_piece_t *answer);

    /**
     * heights answers the exact heights of a rectangle of points that lie GROUND_STEP apart,
     * in one call: each is what `height` answers at its point, as a float. The simulation
     * takes its heights this way. 02-12-2026
     *
     * @param x, z     The point of the rectangle where x and z are least, in world units.
     * @param count_x  How many points the rectangle has along x.
     * @param count_z  How many points it has along z.
     * @param heights  Where the `count_x * count_z` heights are written, row by row: number
     *                 `j * count_x + i` belongs to (x + i * GROUND_STEP, z + j * GROUND_STEP).
     */
    virtual void heights(double x, double z, int count_x, int count_z, float *heights);
};

/**
 * ground_piece_from_heights answers a square piece of the ground from a function that answers
 * heights: it takes the height of every sample from the function, counts the direction the
 * ground faces from the heights one step of the lattice to each side, and gives the ground
 * one grey. A map whose ground is a formula answers `piece` with it. 02-12-2026
 *
 * @param ask     The piece. The answer has as many cells along a side as it asks for,
 *                between 1 and GROUND_PIECE_MOST_CELLS.
 * @param height  The function; it is given the x and the z of a place and answers the y of
 *                the ground there.
 * @param answer  Where the answer is written; what it held before is dropped.
 */
void ground_piece_from_heights(const ground_piece_ask_t &ask,
        const std::function<double(double, double)> &height, ground_piece_t *answer);

/**
 * ground_point_t is a point of the world, in world units: x and z span the ground and y
 * points up. 02-12-2026
 */
struct ground_point_t {
    double x = 0;
    double y = 0;
    double z = 0;
};

/**
 * ground_line_meets answers where a straight line first goes under a ground. The line is
 * walked from its start in strides of half its height above the ground. A stride is never
 * shorter than `least_stride`, nor than `widening` times the length walked so far, so
 * ground that rises above the line and falls under it again within one stride is stepped
 * over. 02-12-2026
 *
 * @param ground        The ground.
 * @param from          Where the line starts.
 * @param to            Where it ends.
 * @param least_stride  The shortest stride, in world units; it is above 0.
 * @param widening      How much of the length walked so far a stride is at the least; 0
 *                      keeps the shortest stride the same all along the line, and a part
 *                      above 0 keeps the count of strides small on a long line that runs
 *                      close over the ground.
 *
 * @return The part of the way from `from` to `to` at which the line meets the ground, from
 *         0 to 1, or -1 when the line starts under the ground or ends before it meets it.
 */
double ground_line_meets(ground_t &ground, const ground_point_t &from,
        const ground_point_t &to, double least_stride, double widening);

/**
 * ground_register_meta makes the questions of the ground callable from Lua on every ground. A
 * map shows them only if its own register_meta ran before this one, so this registration
 * comes after the map's. 02-12-2026
 *
 * | Lua function                     | What it answers                                       |
 * |----------------------------------|-------------------------------------------------------|
 * | ground:height(x, z)              | The y of the ground at a place.                       |
 * | vc.ground_piece(ground, x, z,    | The piece of the ground asked for, as a list of       |
 * |                 side, cells)     | numbers: how many cells the answer has along a side,  |
 * |                                  | and then seven numbers for every sample: its height,  |
 * |                                  | x, y and z of the direction the ground faces, as a    |
 * |                                  | vector of length 1, and red, green and blue from 0 to |
 * |                                  | 255.                                                  |
 * | vc.ground_heights(ground, x, z,  | The exact heights of a rectangle of points that lie   |
 * |                   count_x,       | GROUND_STEP apart, as a list, row by row.             |
 * |                   count_z)       |                                                       |
 *
 * @param vs  The state the functions are registered in.
 *
 * @return 0 on success and a negative value when a registration failed.
 */
int ground_register_meta(vc::virt_state_t *vs);

#endif
