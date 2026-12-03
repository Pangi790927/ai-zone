/**
 * @file pieces_store.cpp
 * This file keeps the pieces of the ground on the card. A piece is a lattice of samples; its
 * surface is two triangles for every cell, split along the diagonal RecoilEngine splits a
 * square of its heights along, from the corner where only x is greater to the corner where
 * only z is greater. Around the surface hangs a rim: every vertex of the border is there a
 * second time, lower, with a strip of triangles between the two. All pieces of one count of
 * cells have the same triangles, so they share their indices, and their vertices lie in
 * buffers of several pieces each, which are written through memory the processor sees.
 * 02-12-2026
 */

#include "ground_pieces_composer/pieces_parts.h"

/* How far the rim of a piece hangs below its border, in steps of the piece. 02-12-2026 */
static const double RIM_STEPS = 2.0;

/* About how many bytes of vertices one buffer holds. 02-12-2026 */
static const size_t CHUNK_BYTES = 2 * 1024 * 1024;

/* Answers the number of the vertex of the surface that the rim hangs from at the place
`along` of one of the four sides of a piece of `cells` cells: the sides where z is least,
where z is most, where x is least and where x is most. 02-12-2026 */
static uint32_t rim_top(int cells, int side, int along) {
    const int row = cells + 1;
    switch (side) {
        case 0: return (uint32_t)along;
        case 1: return (uint32_t)(cells * row + along);
        case 2: return (uint32_t)(along * row);
        default: return (uint32_t)(along * row + cells);
    }
}

/* Answers the indices that draw a piece of a count of cells: the surface, and then the four
strips of the rim. 02-12-2026 */
static std::vector<uint16_t> piece_indices(int cells) {
    const int row = cells + 1;
    std::vector<uint16_t> indices;
    for (int j = 0; j < cells; j++) {
        for (int i = 0; i < cells; i++) {
            const int corner = j * row + i;
            for (int vertex : {corner, corner + 1, corner + row, corner + 1, corner + row + 1,
                    corner + row})
                indices.push_back((uint16_t)vertex);
        }
    }
    for (int side = 0; side < 4; side++) {
        const uint32_t hung = (uint32_t)(row * row + side * row);
        for (int along = 0; along < cells; along++) {
            const uint32_t top = rim_top(cells, side, along);
            const uint32_t next = rim_top(cells, side, along + 1);
            for (uint32_t vertex : {top, next, hung + along, next, hung + along + 1,
                    hung + along})
                indices.push_back((uint16_t)vertex);
        }
    }
    return indices;
}

/* Answers the vertices of a piece: the surface, row by row as the samples come, and then
the lower vertices of the rim, side by side. 02-12-2026 */
static std::vector<pieces_vertex_t> piece_vertices(const ground_piece_t &piece, double side) {
    const int cells = piece.cells;
    const double step = side / cells;
    std::vector<pieces_vertex_t> vertices;
    vertices.reserve((size_t)(cells + 1) * (cells + 5));
    for (int j = 0; j <= cells; j++) {
        for (int i = 0; i <= cells; i++) {
            const ground_sample_t &sample = piece.samples[(size_t)j * (cells + 1) + i];
            pieces_vertex_t vertex{};
            vertex.place[0] = (float)(i * step);
            vertex.place[1] = sample.height;
            vertex.place[2] = (float)(j * step);
            std::copy_n(sample.normal, 3, vertex.normal);
            std::copy_n(sample.colour, 3, vertex.colour);
            vertices.push_back(vertex);
        }
    }
    for (int rim = 0; rim < 4; rim++) {
        for (int along = 0; along <= cells; along++) {
            pieces_vertex_t vertex = vertices[rim_top(cells, rim, along)];
            vertex.place[1] -= (float)(RIM_STEPS * step);
            vertices.push_back(vertex);
        }
    }
    return vertices;
}

/* Makes a buffer the processor writes and the card reads. 02-12-2026 */
static vc::ref_t<vku::buffer_t> make_buffer(const pieces_store_t &store, size_t bytes,
        VkBufferUsageFlags usage)
{
    return vku::buffer_t::create(store.dev, bytes, usage, VK_SHARING_MODE_EXCLUSIVE,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
}

/* Answers the kind of the pieces of a count of cells, and makes it, with its indices on the
card, the first time. 02-12-2026 */
static pieces_kind_t *kind_of(pieces_store_t *store, int cells) {
    pieces_kind_t &kind = store->kinds[cells];
    if (kind.index_buffer)
        return &kind;
    const std::vector<uint16_t> indices = piece_indices(cells);
    const size_t bytes = indices.size() * sizeof(uint16_t);
    kind.cells = cells;
    kind.vertices = (uint32_t)((cells + 1) * (cells + 5));
    kind.indices = (uint32_t)indices.size();
    kind.chunk_pieces = (uint32_t)std::max<size_t>(1,
            CHUNK_BYTES / (kind.vertices * sizeof(pieces_vertex_t)));
    kind.index_buffer = make_buffer(*store, bytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    memcpy(kind.index_buffer->map_data(0, bytes), indices.data(), bytes);
    kind.index_buffer->unmap_data();
    return &kind;
}

/* Answers a place of a kind that no piece lies at, and makes one more buffer of vertices
when there is none. A buffer stays mapped for as long as it lives. 02-12-2026 */
static uint32_t take_place(const pieces_store_t &store, pieces_kind_t *kind) {
    if (kind->free.empty()) {
        const uint32_t first = (uint32_t)kind->chunks.size() * kind->chunk_pieces;
        kind->chunks.push_back(make_buffer(store, (size_t)kind->chunk_pieces * kind->vertices
                * sizeof(pieces_vertex_t), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT));
        kind->chunks.back()->map_data();
        for (uint32_t at = kind->chunk_pieces; at > 0; at--)
            kind->free.push_back(first + at - 1);
    }
    const uint32_t at = kind->free.back();
    kind->free.pop_back();
    return at;
}

pieces_place_t pieces_store_put(pieces_store_t *store, const ground_piece_t &piece,
        double side)
{
    const size_t samples = (size_t)(piece.cells + 1) * (piece.cells + 1);
    if (piece.cells < 1 || piece.cells > GROUND_PIECE_MOST_CELLS
            || piece.samples.size() != samples)
        throw vc::except_t(std::format("The ground answered a piece of {} cells a side with "
                "{} samples; a piece has 1 to {} cells and a sample at every corner of a cell",
                piece.cells, piece.samples.size(), GROUND_PIECE_MOST_CELLS));
    pieces_kind_t *kind = kind_of(store, piece.cells);
    const pieces_place_t place{kind, take_place(*store, kind)};
    const std::vector<pieces_vertex_t> vertices = piece_vertices(piece, side);
    const size_t bytes = vertices.size() * sizeof(pieces_vertex_t);
    auto *chunk = (uint8_t *)kind->chunks[place.at / kind->chunk_pieces]->m_map_ptr;
    memcpy(chunk + (size_t)(place.at % kind->chunk_pieces) * bytes, vertices.data(), bytes);
    return place;
}

void pieces_store_free(const pieces_place_t &place) {
    place.kind->free.push_back(place.at);
}
