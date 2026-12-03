/**
 * @file hill_map.cpp
 * This file is the map of hills, and the example a map of one's own starts from. A map is a
 * type that derives from ground_t (interfaces/ground.h) and answers `height`; it may also
 * answer `piece` and `heights` itself, where it knows better than to be asked point by
 * point. A new map takes four steps: its type is declared in includes/map_composer.h, with
 * a composer type of its own; its answers are written in a file beside this one; a function
 * that makes it is given to Lua in map_register_meta, in map_composer.cpp; and
 * scripts/world.lua names it among its maps, after which `./run.sh --map <name>` starts a
 * match on it. 02-12-2026
 *
 * The hills are waves of three widths laid over each other. A wave has a number between -1
 * and 1 at every point of a square lattice as wide as the wave, which is made from the two
 * whole numbers that name the point and from nothing else, and between the points the
 * numbers are joined smoothly. Only whole numbers and the sums, products and quotients of
 * 64-bit floats are used, so every machine counts the same height.
 */

#include "bar_like_composer.h"

namespace {

/* One wave of the hills: how wide one of its hills is and how far it rises and falls, in
world units. 02-12-2026 */
struct hill_wave_t {
    double width;
    double rise;
};

/* The height the hills rise and fall around, and the three waves, the widest first. The
narrowest is many steps of the exact heights wide, so that an answer of that step shows all
of them. 02-12-2026 */
const double HILL_LEVEL = 200.0;
const hill_wave_t HILL_WAVES[] = {{1400.0, 110.0}, {450.0, 28.0}, {160.0, 5.0}};

/* How far the ground can lie from HILL_LEVEL: the rises of all waves together. 02-12-2026 */
const double HILL_REACH = 143.0;

/* The lightness of the lowest and of the highest ground, as a screen shows it, from 0 to
255. 02-12-2026 */
const double HILL_DARK = 96.0;
const double HILL_LIGHT = 160.0;

/* Answers the number between -1 and 1 that a wave has at a point of its lattice. The point
is named by two whole numbers, given as floats; farther than 9e18 points from the origin
every point has the number of the last one. 02-12-2026 */
double lattice_number(double i, double j, uint64_t wave) {
    const uint64_t column = (uint64_t)(int64_t)std::clamp(i, -9.0e18, 9.0e18);
    const uint64_t row = (uint64_t)(int64_t)std::clamp(j, -9.0e18, 9.0e18);
    uint64_t mixed = column * 0x9E3779B97F4A7C15ull + row * 0xC2B2AE3D27D4EB4Full + wave;
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9ull;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBull;
    mixed ^= mixed >> 31;
    return (double)(mixed >> 11) / 4503599627370496.0 - 1.0;
}

/* Answers how far along the way from one point of a lattice to the next a place counts,
from 0 to 1: it leaves a point and arrives at the next without slope or bend, so that the
hills are smooth across the points. 02-12-2026 */
double eased(double part) {
    return part * part * part * (part * (part * 6.0 - 15.0) + 10.0);
}

/* Answers the number that lies a part of the way from one number to another. 02-12-2026 */
double joined(double from, double to, double part) {
    return from + (to - from) * part;
}

/* Answers how far one wave lifts the ground at a place, in world units. 02-12-2026 */
double wave_height(const hill_wave_t &wave, uint64_t number, double x, double z) {
    const double u = x / wave.width;
    const double v = z / wave.width;
    const double i = std::floor(u);
    const double j = std::floor(v);
    const double along = eased(u - i);
    const double near = joined(lattice_number(i, j, number),
            lattice_number(i + 1.0, j, number), along);
    const double far = joined(lattice_number(i, j + 1.0, number),
            lattice_number(i + 1.0, j + 1.0, number), along);
    return wave.rise * joined(near, far, eased(v - j));
}

/* Answers the height of the hills at a place as an answer of a step shows it. A wave
counts in full when it is four steps wide or wider, and not at all when it is two steps
wide or narrower; at the step of the exact heights and below, every wave counts in full.
02-12-2026 */
double hills_height(double x, double z, double step) {
    double height = HILL_LEVEL;
    uint64_t number = 0;
    for (const hill_wave_t &wave : HILL_WAVES) {
        const double share = std::clamp(wave.width / (2.0 * step) - 1.0, 0.0, 1.0);
        if (share > 0.0)
            height += share * wave_height(wave, number, x, z);
        number++;
    }
    return height;
}

/* Answers the lightness of ground at a height, from 0 to 255. 02-12-2026 */
uint8_t hill_lightness(double height) {
    const double part = (height - (HILL_LEVEL - HILL_REACH)) / (2.0 * HILL_REACH);
    return (uint8_t)std::lround(joined(HILL_DARK, HILL_LIGHT, std::clamp(part, 0.0, 1.0)));
}

} // namespace

vc::ref_t<hill_map_t> hill_map_t::create() {
    return std::make_shared<hill_map_t>(vc::object_t::Private{type_id_static()});
}

double hill_map_t::height(double x, double z) {
    return hills_height(x, z, GROUND_STEP);
}

void hill_map_t::piece(const ground_piece_ask_t &ask, ground_piece_t *answer) {
    const double step = ask.side / std::clamp(ask.cells, 1, GROUND_PIECE_MOST_CELLS);
    ground_piece_from_heights(ask, [step](double x, double z) {
        return hills_height(x, z, std::max(step, GROUND_STEP));
    }, answer);
    for (ground_sample_t &sample : answer->samples) {
        const uint8_t lightness = hill_lightness(sample.height);
        std::fill(sample.colour, sample.colour + 3, lightness);
    }
}
