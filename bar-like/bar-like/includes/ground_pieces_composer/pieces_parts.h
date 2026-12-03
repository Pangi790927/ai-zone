#ifndef GROUND_PIECES_PARTS_H
#define GROUND_PIECES_PARTS_H

/**
 * @file pieces_parts.h
 * This inner header of the drawer of the ground in pieces declares what its source files
 * share: the view the pieces are chosen for, the store that keeps pieces on the card, and
 * what the drawer keeps. It is read only by the files of src/ground_pieces/. 02-12-2026
 */

#include "bar_like_composer.h"

#include <map>

#include <glm/glm.hpp>

/* How many cells along a side the ground is asked for in every piece, and the length of a
side of a piece of the finest level, at which such cells are GROUND_STEP wide. 02-12-2026 */
inline constexpr int PIECES_CELLS = 32;
inline constexpr double PIECES_FINEST_SIDE = PIECES_CELLS * GROUND_STEP;

/**
 * pieces_vertex_t is one vertex of a piece as the card holds it, 20 bytes: its place, with x
 * and z counted from the corner of the piece, the direction the ground faces, each number
 * multiplied by 127, and the colour of the ground. The fourth byte of each of the last two
 * is not read. 02-12-2026
 */
struct pieces_vertex_t {
    float place[3];
    int8_t normal[4];
    uint8_t colour[4];
};

/**
 * pieces_push_t is what the shaders are told for one piece, 80 bytes: the matrix that takes
 * a vertex of the piece to the screen, column by column, and four numbers of the grid: the
 * x and the z of the corner of the piece counted from the two centre lines of the grid, the
 * width of a cell of the grid, and how many cells lie between two brighter lines.
 * 02-12-2026
 */
struct pieces_push_t {
    float to_screen[16];
    float grid[4];
};

/**
 * pieces_box_t is a box whose sides lie along the axes: the corner where x, y and z are
 * least, and the one where they are most. 02-12-2026
 */
struct pieces_box_t {
    glm::dvec3 least;
    glm::dvec3 most;
};

/**
 * pieces_view_t is what the choice of pieces needs of a view. 02-12-2026
 */
struct pieces_view_t {
    glm::dmat4 to_screen;   /* It takes a place of the world to the clip space bar-like draws
                            in. 02-12-2026 */
    glm::dvec4 sides[6];    /* The six sides of what the view shows; a place is inside when
                            every one of them, multiplied with the place, is 0 or more.
                            02-12-2026 */
    glm::dvec3 eye;         /* Where the eye stands. 02-12-2026 */
    double reach;           /* The farthest distance the view draws to. 02-12-2026 */
    double pixels;          /* How many pixels a length of 1 covers at the distance 1 from
                            the eye; in a view without perspective, at any distance. 02-12-2026 */
    bool perspective;       /* True when things are drawn smaller the farther they are.
                            02-12-2026 */
};

/**
 * pieces_view answers the view of a camera for a picture. 02-12-2026
 *
 * @param cam     The camera.
 * @param aspect  The width of the picture divided by its height.
 * @param rows    The height of the picture, in pixels.
 */
pieces_view_t pieces_view(camera_t &cam, double aspect, double rows);

/**
 * pieces_view_sees answers whether a view may show a part of a box. It answers true for
 * every box of which a part is shown, and for some boxes near the rim of the view of which
 * none is. 02-12-2026
 */
bool pieces_view_sees(const pieces_view_t &view, const pieces_box_t &box);

/**
 * pieces_view_pixels answers how many pixels wide a view draws a length that lies across
 * the line of sight at the point of a box that is nearest to the eye. With the eye inside
 * the box the answer is endlessly large. 02-12-2026
 */
double pieces_view_pixels(const pieces_view_t &view, const pieces_box_t &box, double length);

/**
 * pieces_kind_t holds what the pieces of one count of cells share on the card: their
 * indices, and the buffers their vertices lie in, each of which holds a fixed number of
 * pieces one after the other. 02-12-2026
 */
struct pieces_kind_t {
    int cells = 0;
    uint32_t vertices = 0;      /* How many vertices a piece has. 02-12-2026 */
    uint32_t indices = 0;       /* How many indices draw a piece. 02-12-2026 */
    uint32_t chunk_pieces = 0;  /* How many pieces one buffer of vertices holds. 02-12-2026 */
    vc::ref_t<vku::buffer_t> index_buffer;
    std::vector<vc::ref_t<vku::buffer_t>> chunks;
    std::vector<uint32_t> free; /* The places no piece lies at: the number of the buffer
                                multiplied by chunk_pieces, plus the place inside it. 02-12-2026 */
};

/**
 * pieces_place_t tells where a piece lies on the card: its kind, and its place among the
 * pieces of that kind, numbered as pieces_kind_t::free numbers them. 02-12-2026
 */
struct pieces_place_t {
    pieces_kind_t *kind = nullptr;
    uint32_t at = 0;
};

/**
 * pieces_store_t keeps pieces on the card, by their count of cells. 02-12-2026
 */
struct pieces_store_t {
    vc::ref_t<vku::device_t> dev;
    std::map<int, pieces_kind_t> kinds;
};

/**
 * pieces_store_put writes a piece to the card and answers where it lies. The card must not
 * be drawing with the store at that moment. It throws when the piece has a count of cells
 * that ground_t does not allow, or another number of samples than that count asks for.
 * 02-12-2026
 *
 * @param store  The store.
 * @param piece  The piece, as the ground answered it.
 * @param side   The length of a side of the piece, in world units.
 */
pieces_place_t pieces_store_put(pieces_store_t *store, const ground_piece_t &piece,
        double side);

/**
 * pieces_store_free lets go of the place of a piece, which the next piece of its kind may
 * take. 02-12-2026
 */
void pieces_store_free(const pieces_place_t &place);

/**
 * pieces_key_t names a piece: its level, which is 0 for the finest pieces and one more for
 * each doubling of the side, and the whole numbers that say how many sides of its level its
 * corner lies from the origin of the ground along x and along z. 02-12-2026
 */
struct pieces_key_t {
    int level = 0;
    int64_t ix = 0;
    int64_t iz = 0;

    auto operator<=>(const pieces_key_t &) const = default;
};

/**
 * pieces_piece_t is a piece the drawer keeps. 02-12-2026
 */
struct pieces_piece_t {
    pieces_place_t place;   /* Where it lies on the card. 02-12-2026 */
    int cells = 0;          /* How many cells the ground answered along a side. 02-12-2026 */
    double lowest = 0;      /* The lowest and the highest of its samples. 02-12-2026 */
    double highest = 0;
    uint64_t seen = 0;      /* The number of the last choice that looked at it. 02-12-2026 */
};

/**
 * pieces_chosen_t is a piece that was chosen for a view, with what the shaders are told for
 * it. 02-12-2026
 */
struct pieces_chosen_t {
    pieces_key_t key;
    const pieces_piece_t *piece;
    pieces_push_t push;
};

/**
 * ground_pieces_parts_t is what a ground_pieces_t keeps. 02-12-2026
 */
struct ground_pieces_parts_t {
    vc::ref_t<ground_t> ground;
    pieces_store_t store;
    std::map<pieces_key_t, pieces_piece_t> kept;
    std::vector<pieces_chosen_t> chosen;
    uint64_t choices = 0;   /* How many times pieces were chosen. 02-12-2026 */
    int64_t asked = 0;      /* How many pieces the ground was asked for. 02-12-2026 */
};

#endif
