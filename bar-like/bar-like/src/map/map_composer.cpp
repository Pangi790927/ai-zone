#include "bar_like_composer.h"

vc::ref_t<mock_map_t> mock_map_t::create() {
    return std::make_shared<mock_map_t>(vc::object_t::Private{type_id_static()});
}

double mock_map_t::height(double x, double z) {
    /* Three waves of different lengths and directions, so that the hills do not repeat in a way
    the eye catches. The sum stays within 1.7 units of zero. 30-11-2026 */
    return 0.9 * std::sin(0.11 * x + 0.3) * std::cos(0.09 * z)
         + 0.5 * std::sin(0.23 * z + 1.1)
         + 0.3 * std::sin(0.31 * (x + z));
}

vc::ref_t<flat_map_t> flat_map_t::create(double level) {
    return std::make_shared<flat_map_t>(vc::object_t::Private{type_id_static()}, level);
}

double flat_map_t::height(double, double) {
    return level;
}

int map_register_meta(vc::virt_state_t *vs) {
    vc::register_inheritance<ground_t, mock_map_t>(vs);
    vc::register_inheritance<ground_t, flat_map_t>(vs);

    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"map_create", vc::luaw_function_wrapper<mock_map_t::create>},
        {"flat_map_create", vc::luaw_function_wrapper<flat_map_t::create, double>},
    }));
    return 0;
}
