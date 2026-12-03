/**
 * @file ground.cpp
 * This file holds the answers ground_t itself gives, each built on `height`, so that a map
 * that answers only heights can be drawn and played on, and the functions through which Lua
 * asks a ground. 02-12-2026
 */

#include "bar_like_composer.h"

#include <glm/glm.hpp>

/* The grey a ground has when its map says nothing about colours: the middle between black
and white, as a screen shows it. 02-12-2026 */
static const uint8_t GROUND_PLAIN_GREY = 128;

/* Answers how many cells along a side the answer of ground_t has for an ask, and throws
when the ask names no piece. 02-12-2026 */
static int ground_piece_cells(const ground_piece_ask_t &ask) {
    if (!(ask.side > 0.0))
        throw vc::except_t(std::format("A piece of the ground needs a side above 0, not {}",
                ask.side));
    return std::clamp(ask.cells, 1, GROUND_PIECE_MOST_CELLS);
}

/* The heights of the lattice of a piece and of one more row of points around it, which the
directions at the rim of the piece are counted from. 02-12-2026 */
struct ground_lattice_t {
    int cells;
    double step;
    std::vector<double> heights;

    /* Answers the height at the point i steps along x and j steps along z from the corner
    of the piece; both run from -1 to cells + 1. 02-12-2026 */
    double at(int i, int j) const {
        return heights[(size_t)(j + 1) * (cells + 3) + (i + 1)];
    }
};

/* Asks a function for the heights of the lattice of a piece. 02-12-2026 */
static ground_lattice_t ground_lattice(const ground_piece_ask_t &ask, int cells,
        const std::function<double(double, double)> &height)
{
    ground_lattice_t lattice{cells, ask.side / cells, {}};
    lattice.heights.reserve((size_t)(cells + 3) * (cells + 3));
    for (int j = -1; j <= cells + 1; j++) {
        for (int i = -1; i <= cells + 1; i++)
            lattice.heights.push_back(height(ask.x + i * lattice.step,
                    ask.z + j * lattice.step));
    }
    return lattice;
}

/* Answers the sample of a point of a lattice: its height, the direction the ground faces
there, from the heights one step to each side, and the plain grey. 02-12-2026 */
static ground_sample_t ground_lattice_sample(const ground_lattice_t &lattice, int i, int j) {
    const glm::dvec3 normal = glm::normalize(glm::dvec3(
            lattice.at(i - 1, j) - lattice.at(i + 1, j), 2.0 * lattice.step,
            lattice.at(i, j - 1) - lattice.at(i, j + 1)));
    ground_sample_t sample;
    sample.height = (float)lattice.at(i, j);
    for (int axis = 0; axis < 3; axis++) {
        sample.normal[axis] = (int8_t)std::lround(normal[axis] * 127.0);
        sample.colour[axis] = GROUND_PLAIN_GREY;
    }
    return sample;
}

void ground_piece_from_heights(const ground_piece_ask_t &ask,
        const std::function<double(double, double)> &height, ground_piece_t *answer)
{
    const int cells = ground_piece_cells(ask);
    const ground_lattice_t lattice = ground_lattice(ask, cells, height);
    answer->cells = cells;
    answer->samples.clear();
    answer->samples.reserve((size_t)(cells + 1) * (cells + 1));
    for (int j = 0; j <= cells; j++) {
        for (int i = 0; i <= cells; i++)
            answer->samples.push_back(ground_lattice_sample(lattice, i, j));
    }
}

void ground_t::piece(const ground_piece_ask_t &ask, ground_piece_t *answer) {
    ground_piece_from_heights(ask, [this](double x, double z) { return height(x, z); },
            answer);
}

void ground_t::heights(double x, double z, int count_x, int count_z, float *heights) {
    for (int j = 0; j < count_z; j++) {
        for (int i = 0; i < count_x; i++)
            *heights++ = (float)height(x + i * GROUND_STEP, z + j * GROUND_STEP);
    }
}

/* Answers how far the point a part of the way along a line is above a ground; under the
ground the answer is negative. The line starts at `from` and `way` leads to its end.
02-12-2026 */
static double ground_line_above(ground_t &ground, const glm::dvec3 &from,
        const glm::dvec3 &way, double part)
{
    const glm::dvec3 at = from + way * part;
    return at.y - ground.height(at.x, at.z);
}

/* Narrows the stretch of a line between a part that is above a ground and a part that is
under it down to the part where the line meets the ground. 02-12-2026 */
static double ground_line_narrowed(ground_t &ground, const glm::dvec3 &from,
        const glm::dvec3 &way, double above, double below)
{
    for (int i = 0; i < 48; i++) {
        const double mid = (above + below) / 2.0;
        if (ground_line_above(ground, from, way, mid) > 0.0)
            above = mid;
        else
            below = mid;
    }
    return (above + below) / 2.0;
}

double ground_line_meets(ground_t &ground, const ground_point_t &from,
        const ground_point_t &to, double least_stride, double widening)
{
    if (!(least_stride > 0.0) || !(widening >= 0.0))
        throw vc::except_t(std::format("A line is walked in strides above 0 that widen by a "
                "part that is not negative, not {} and {}", least_stride, widening));
    const glm::dvec3 start(from.x, from.y, from.z);
    const glm::dvec3 way = glm::dvec3(to.x, to.y, to.z) - start;
    const double length = glm::length(way);
    double gap = ground_line_above(ground, start, way, 0.0);
    if (!(length > 0.0) || gap <= 0.0)
        return -1.0;
    for (double part = 0.0; part < 1.0;) {
        const double stride = std::max({least_stride, gap / 2.0, widening * part * length});
        const double next = std::min(1.0, part + stride / length);
        /* A line so long that a stride no longer moves along it is given up. 02-12-2026 */
        if (!(next > part))
            return -1.0;
        gap = ground_line_above(ground, start, way, next);
        if (gap <= 0.0)
            return ground_line_narrowed(ground, start, way, part, next);
        part = next;
    }
    return -1.0;
}

/* Throws when Lua named no ground. 02-12-2026 */
static ground_t &ground_given(const vc::ref_t<ground_t> &ground, const char *caller) {
    if (!ground)
        throw vc::except_t(std::format("{} was given no ground", caller));
    return *ground;
}

static std::vector<double> ground_piece_lua(vc::ref_t<ground_t> ground, double x, double z,
        double side, int64_t cells)
{
    ground_piece_t piece;
    ground_given(ground, "ground_piece").piece({x, z, side, (int)cells}, &piece);
    std::vector<double> numbers = {(double)piece.cells};
    for (const ground_sample_t &sample : piece.samples) {
        numbers.push_back(sample.height);
        for (int8_t part : sample.normal)
            numbers.push_back(part / 127.0);
        for (uint8_t part : sample.colour)
            numbers.push_back(part);
    }
    return numbers;
}

static std::vector<double> ground_heights_lua(vc::ref_t<ground_t> ground, double x, double z,
        int64_t count_x, int64_t count_z)
{
    if (count_x < 0 || count_z < 0)
        throw vc::except_t("ground_heights needs counts of points that are not negative");
    std::vector<float> heights((size_t)(count_x * count_z));
    ground_given(ground, "ground_heights").heights(x, z, (int)count_x, (int)count_z,
            heights.data());
    return std::vector<double>(heights.begin(), heights.end());
}

int ground_register_meta(vc::virt_state_t *vs) {
    VC_REGISTER_MEMBER_FUNCTION(vs, ground_t, height, double, double);
    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"ground_piece", vc::luaw_function_wrapper<ground_piece_lua, vc::ref_t<ground_t>,
                double, double, double, int64_t>},
        {"ground_heights", vc::luaw_function_wrapper<ground_heights_lua, vc::ref_t<ground_t>,
                double, double, int64_t, int64_t>},
    }));
    return 0;
}
