#include "bar_like_composer.h"

vc::ref_t<flat_map_t> flat_map_t::create(double level) {
    return std::make_shared<flat_map_t>(vc::object_t::Private{type_id_static()}, level);
}

double flat_map_t::height(double, double) {
    return level;
}

int map_register_meta(vc::virt_state_t *vs) {
    vc::register_inheritance<ground_t, flat_map_t>(vs);

    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"flat_map_create", vc::luaw_function_wrapper<flat_map_t::create, double>},
    }));
    return 0;
}
