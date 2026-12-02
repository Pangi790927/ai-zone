#include "bar_like_composer.h"

vc::ref_t<troop_t> troop_t::create(double x, double y, double z, int64_t team) {
    auto ret = std::make_shared<troop_t>(vc::object_t::Private{type_id_static()});
    ret->x = x;
    ret->y = y;
    ret->z = z;
    ret->team = team;
    return ret;
}

void troop_t::set_goal(double x, double z) {
    goal_x = x;
    goal_z = z;
    moving = true;
}

int troop_register_meta(vc::virt_state_t *vs) {
    VC_REGISTER_MEMBER_OBJECT(vs, troop_t, x);
    VC_REGISTER_MEMBER_OBJECT(vs, troop_t, y);
    VC_REGISTER_MEMBER_OBJECT(vs, troop_t, z);
    VC_REGISTER_MEMBER_OBJECT(vs, troop_t, selected);
    VC_REGISTER_MEMBER_OBJECT(vs, troop_t, team);
    VC_REGISTER_MEMBER_OBJECT(vs, troop_t, vx);
    VC_REGISTER_MEMBER_OBJECT(vs, troop_t, vz);
    VC_REGISTER_MEMBER_OBJECT(vs, troop_t, goal_x);
    VC_REGISTER_MEMBER_OBJECT(vs, troop_t, goal_z);
    VC_REGISTER_MEMBER_OBJECT(vs, troop_t, moving);
    VC_REGISTER_MEMBER_FUNCTION(vs, troop_t, set_goal, double, double);

    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"troop_create", vc::luaw_function_wrapper<troop_t::create, double, double, double,
                int64_t>},
    }));
    return 0;
}
