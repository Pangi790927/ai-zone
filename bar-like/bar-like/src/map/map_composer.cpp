/**
 * @file map_composer.cpp
 * This file holds the flat map, the ground that is another ground seen from a place on it,
 * and what makes the maps usable from Lua. The map of hills is in hill_map.cpp. 02-12-2026
 */

#include "bar_like_composer.h"

vc::ref_t<flat_map_t> flat_map_t::create(double level) {
    return std::make_shared<flat_map_t>(vc::object_t::Private{type_id_static()}, level);
}

double flat_map_t::height(double, double) {
    return level;
}

vc::ref_t<moved_ground_t> moved_ground_t::create(vc::ref_t<ground_t> ground, double x,
        double z)
{
    if (!ground)
        throw vc::except_t("moved_ground_create was given no ground");
    return std::make_shared<moved_ground_t>(vc::object_t::Private{type_id_static()}, ground, x,
            z);
}

double moved_ground_t::height(double at_x, double at_z) {
    return ground->height(at_x + x, at_z + z);
}

void moved_ground_t::piece(const ground_piece_ask_t &ask, ground_piece_t *answer) {
    ground->piece({ask.x + x, ask.z + z, ask.side, ask.cells}, answer);
}

void moved_ground_t::heights(double at_x, double at_z, int count_x, int count_z,
        float *heights)
{
    ground->heights(at_x + x, at_z + z, count_x, count_z, heights);
}

int map_register_meta(vc::virt_state_t *vs) {
    vc::register_inheritance<ground_t, flat_map_t>(vs);
    vc::register_inheritance<ground_t, hill_map_t>(vs);
    vc::register_inheritance<ground_t, moved_ground_t>(vs);

    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"flat_map_create", vc::luaw_function_wrapper<flat_map_t::create, double>},
        {"hill_map_create", vc::luaw_function_wrapper<hill_map_t::create>},
        {"moved_ground_create", vc::luaw_function_wrapper<moved_ground_t::create,
                vc::ref_t<ground_t>, double, double>},
    }));
    return 0;
}
