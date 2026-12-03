/**
 * @file ground_pieces_composer.cpp
 * This file chooses the pieces of the ground a view shows, and records their draws. The
 * pieces are the squares of a tree: a piece of a level is four pieces of the level below it,
 * each half as wide, down to the finest level, and the widest level is the first whose
 * pieces are as wide as the view reaches. A choice walks the tree from the widest pieces
 * around the eye: a piece the view cannot show is left out with everything in it, a piece
 * whose cells would be drawn too wide is replaced by its four parts, and every other piece
 * is chosen. Every piece that is looked at is asked from the ground once and kept, because
 * how high its ground lies tells where it is seen and how near it is. 02-12-2026
 */

#include "ground_pieces_composer/pieces_parts.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

/* How many pieces are kept at most beyond the ones the last choice looked at. 02-12-2026 */
static const size_t KEEP_MOST = 1024;

/* The stages that read the push constants of a piece. 02-12-2026 */
static const VkShaderStageFlags PUSH_STAGES = VK_SHADER_STAGE_VERTEX_BIT
        | VK_SHADER_STAGE_FRAGMENT_BIT;

/* What one choice of pieces works with. 02-12-2026 */
struct pieces_choice_t {
    ground_pieces_parts_t *parts;
    pieces_view_t view;
    double cell_pixels;
    const std::vector<double> &grid;
};

/* Answers the length of a side of a piece of a level. 02-12-2026 */
static double level_side(int level) {
    return std::ldexp(PIECES_FINEST_SIDE, level);
}

/* Answers the lowest level whose pieces are as wide as a view reaches. 02-12-2026 */
static int widest_level(double reach) {
    int level = 0;
    while (level_side(level) < reach)
        level++;
    return level;
}

/* Asks the ground for a piece and puts it on the card. 02-12-2026 */
static pieces_piece_t ask_piece(ground_pieces_parts_t *parts, const pieces_key_t &key) {
    const double side = level_side(key.level);
    ground_piece_t answer;
    parts->ground->piece({(double)key.ix * side, (double)key.iz * side, side, PIECES_CELLS},
            &answer);
    parts->asked++;
    pieces_piece_t piece;
    piece.place = pieces_store_put(&parts->store, answer, side);
    piece.cells = answer.cells;
    piece.lowest = piece.highest = answer.samples.front().height;
    for (const ground_sample_t &sample : answer.samples) {
        piece.lowest = std::min<double>(piece.lowest, sample.height);
        piece.highest = std::max<double>(piece.highest, sample.height);
    }
    return piece;
}

/* Answers the piece of a key, asking the ground for it when it is not kept, and marks it as
looked at by this choice. 02-12-2026 */
static const pieces_piece_t &kept_piece(ground_pieces_parts_t *parts, const pieces_key_t &key) {
    auto found = parts->kept.find(key);
    if (found == parts->kept.end())
        found = parts->kept.emplace(key, ask_piece(parts, key)).first;
    found->second.seen = parts->choices;
    return found->second;
}

/* Answers the box a piece lies in. The ground between two samples may rise above both or
fall below both, so the box reaches one step of the piece above its highest and below its
lowest sample. 02-12-2026 */
static pieces_box_t piece_box(const pieces_key_t &key, const pieces_piece_t &piece) {
    const double side = level_side(key.level);
    const double step = side / piece.cells;
    const double x = (double)key.ix * side;
    const double z = (double)key.iz * side;
    return {{x, piece.lowest - step, z}, {x + side, piece.highest + step, z + side}};
}

/* Answers what the shaders are told for a piece: the matrix of the view with the corner of
the piece put in, and where that corner lies on the grid. 02-12-2026 */
static pieces_push_t piece_push(const pieces_choice_t &choice, const pieces_box_t &box) {
    const glm::dvec3 corner(box.least.x, 0.0, box.least.z);
    const glm::mat4 to_screen(glm::translate(choice.view.to_screen, corner));
    pieces_push_t push;
    memcpy(push.to_screen, glm::value_ptr(to_screen), sizeof(push.to_screen));
    push.grid[0] = (float)(corner.x - choice.grid[0]);
    push.grid[1] = (float)(corner.z - choice.grid[1]);
    push.grid[2] = (float)choice.grid[2];
    push.grid[3] = (float)choice.grid[3];
    return push;
}

/* Looks at a piece and at the pieces it is made of, and chooses the ones the view shows.
02-12-2026 */
static void choose_from(const pieces_choice_t &choice, const pieces_key_t &key) {
    const pieces_piece_t &piece = kept_piece(choice.parts, key);
    const pieces_box_t box = piece_box(key, piece);
    if (!pieces_view_sees(choice.view, box))
        return;
    const double step = level_side(key.level) / piece.cells;
    if (key.level == 0 || pieces_view_pixels(choice.view, box, step) <= choice.cell_pixels) {
        choice.parts->chosen.push_back({key, &piece, piece_push(choice, box)});
        return;
    }
    for (int64_t part_z = 0; part_z < 2; part_z++) {
        for (int64_t part_x = 0; part_x < 2; part_x++)
            choose_from(choice, {key.level - 1, key.ix * 2 + part_x, key.iz * 2 + part_z});
    }
}

/* Lets go of the pieces that were looked at longest ago, until no more than KEEP_MOST are
kept beyond the ones the last choice looked at. 02-12-2026 */
static void drop_unseen(ground_pieces_parts_t *parts) {
    std::vector<std::pair<uint64_t, pieces_key_t>> unseen;
    for (const auto &[key, piece] : parts->kept) {
        if (piece.seen != parts->choices)
            unseen.push_back({piece.seen, key});
    }
    if (unseen.size() <= KEEP_MOST)
        return;
    std::sort(unseen.begin(), unseen.end());
    for (size_t at = 0; at < unseen.size() - KEEP_MOST; at++) {
        const auto found = parts->kept.find(unseen[at].second);
        pieces_store_free(found->second.place);
        parts->kept.erase(found);
    }
}

ground_pieces_t::ground_pieces_t(vc::object_t::Private priv) : vc::object_t(priv),
        parts(std::make_unique<ground_pieces_parts_t>()) {}

ground_pieces_t::~ground_pieces_t() {}

vc::ref_t<ground_pieces_t> ground_pieces_t::create(vc::ref_t<vku::device_t> dev,
        vc::ref_t<ground_t> ground)
{
    if (!dev || !ground)
        throw vc::except_t("ground_pieces_create needs a device and a ground");
    auto pieces = std::make_shared<ground_pieces_t>(vc::object_t::Private{type_id_static()});
    pieces->parts->ground = ground;
    pieces->parts->store.dev = dev;
    return pieces;
}

int64_t ground_pieces_t::choose(vc::ref_t<camera_t> cam, double aspect, double rows,
        double cell_pixels, std::vector<double> grid)
{
    if (!cam || grid.size() != 4 || !(cell_pixels > 0.0))
        throw vc::except_t("choose needs a camera, a width of a cell in pixels above 0 and "
                "the four numbers of the grid");
    parts->choices++;
    parts->chosen.clear();
    const pieces_choice_t choice{parts.get(), pieces_view(*cam, aspect, rows), cell_pixels,
            grid};
    const int level = widest_level(choice.view.reach);
    const double side = level_side(level);
    const glm::dvec3 &eye = choice.view.eye;
    const double reach = choice.view.reach;
    for (auto iz = (int64_t)std::floor((eye.z - reach) / side); (double)iz * side < eye.z + reach;
            iz++) {
        for (auto ix = (int64_t)std::floor((eye.x - reach) / side);
                (double)ix * side < eye.x + reach; ix++)
            choose_from(choice, {level, ix, iz});
    }
    drop_unseen(parts.get());
    return (int64_t)parts->chosen.size();
}

void ground_pieces_t::draw(vc::ref_t<vku::cmdbuff_t> cbuff, vc::ref_t<vku::pipeline_t> pipeline,
        vc::ref_t<vku::pipeline_layout_t> layout)
{
    if (!cbuff || !pipeline || !layout)
        throw vc::except_t("draw needs a command buffer, a pipeline and its layout");
    cbuff->bind_pipeline(pipeline);
    const pieces_kind_t *kind = nullptr;
    uint32_t chunk = 0;
    for (const pieces_chosen_t &chosen : parts->chosen) {
        const pieces_place_t &place = chosen.piece->place;
        const uint32_t in_chunk = place.at / place.kind->chunk_pieces;
        if (place.kind != kind)
            cbuff->bind_idx_buff(place.kind->index_buffer, 0, VK_INDEX_TYPE_UINT16);
        if (place.kind != kind || in_chunk != chunk)
            cbuff->bind_vert_buffs(0, {{place.kind->chunks[in_chunk], 0}});
        kind = place.kind;
        chunk = in_chunk;
        cbuff->push_consts(layout, PUSH_STAGES, 0, sizeof(chosen.push), &chosen.push);
        cbuff->draw_idx_inst(kind->indices, 1, 0,
                (int32_t)((place.at % kind->chunk_pieces) * kind->vertices), 0);
    }
}

std::vector<double> ground_pieces_t::chosen() {
    std::vector<double> numbers;
    for (const pieces_chosen_t &chosen : parts->chosen) {
        const double side = level_side(chosen.key.level);
        numbers.insert(numbers.end(), {(double)chosen.key.level, (double)chosen.key.ix * side,
                (double)chosen.key.iz * side, side, (double)chosen.piece->cells});
    }
    return numbers;
}

int64_t ground_pieces_t::asked() {
    return parts->asked;
}

int ground_pieces_register_meta(vc::virt_state_t *vs) {
    VC_REGISTER_MEMBER_FUNCTION(vs, ground_pieces_t, choose, vc::ref_t<camera_t>, double,
            double, double, std::vector<double>);
    VC_REGISTER_MEMBER_FUNCTION(vs, ground_pieces_t, draw, vc::ref_t<vku::cmdbuff_t>,
            vc::ref_t<vku::pipeline_t>, vc::ref_t<vku::pipeline_layout_t>);
    VC_REGISTER_MEMBER_FUNCTION(vs, ground_pieces_t, chosen);
    VC_REGISTER_MEMBER_FUNCTION(vs, ground_pieces_t, asked);

    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"ground_pieces_create", vc::luaw_function_wrapper<ground_pieces_t::create,
                vc::ref_t<vku::device_t>, vc::ref_t<ground_t>>},
    }));
    return 0;
}
