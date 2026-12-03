#include "bar_like_composer.h"
#include "recoil_composer.h"

#include <map>

/* This file is compiled as a file of bar-like is, and reaches RecoilEngine only through the
functions of recoil_composer.h. 01-12-2026 */

/* The handle of every unit that was alive at the last reading, by the unit's number. Recoil
gives the number of a dead unit to a later one, so a handle that is still held can come to
stand for another unit; a unit that died and one that took its number between two readings are
not told apart. 01-12-2026 */
static std::map<int64_t, vc::ref_t<recoil_unit_t>> g_handles;

vc::ref_t<recoil_unit_t> recoil_unit_t::create() {
    return std::make_shared<recoil_unit_t>(vc::object_t::Private{type_id_static()});
}

static bool recoil_start_lua(std::vector<std::string> args, vc::ref_t<ground_t> ground,
        int64_t squares_x, int64_t squares_z, std::vector<double> colour)
{
    if (colour.size() != 3)
        throw vc::except_t("recoil_start needs the colour of the ground as three numbers");
    recoil_map_t map;
    map.ground = ground;
    map.squares_x = (int)squares_x;
    map.squares_z = (int)squares_z;
    std::copy(colour.begin(), colour.end(), map.colour);
    return recoil_start(args, map) == 0;
}

static bool recoil_step_lua() {
    return recoil_step() == 1;
}

static int64_t recoil_stop_lua() {
    g_handles.clear();
    return recoil_stop();
}

static bool recoil_setting_lua(std::string key, std::string value) {
    return recoil_set_setting(key, value) == 0;
}

static void recoil_log_watch_lua(std::string text) {
    recoil_log_watch(text);
}

static int64_t recoil_log_seen_lua(std::string text) {
    return recoil_log_seen(text);
}

static bool recoil_fog_lua(double start, double end) {
    return recoil_set_fog(start, end) == 0;
}

static bool recoil_look_at_lua(double x, double z) {
    return recoil_look_at(x, z) == 0;
}

static int64_t recoil_frame_lua() {
    return recoil_frame();
}

static bool recoil_window_resized_lua() {
    return recoil_window_resized() == 0;
}

static std::vector<int64_t> recoil_view_size_lua() {
    int width = 0, height = 0;
    recoil_view_size(&width, &height);
    return {width, height};
}

/* Makes a camera of bar-like see through the view Recoil last drew its world from, and
writes where that eye stands and how far it draws. 01-12-2026 */
static bool recoil_camera_lua(vc::ref_t<camera_t> cam) {
    if (!cam)
        throw vc::except_t("recoil_camera needs a camera");
    recoil_camera_t view;
    if (recoil_read_camera(&view) != 0)
        return false;
    cam->see_through(view.view_projection, view.depth_symmetric);
    cam->x = view.x;
    cam->y = view.y;
    cam->z = view.z;
    cam->znear = view.znear;
    cam->zfar = view.zfar;
    return true;
}

/* Writes what was read of a unit into its handle. 01-12-2026 */
static void refresh_handle(recoil_unit_t &handle, const recoil_unit_state_t &state) {
    handle.id = state.id;
    handle.team = state.team;
    handle.x = state.x;
    handle.y = state.y;
    handle.z = state.z;
    handle.radius = state.radius;
    handle.height = state.height;
    handle.being_built = state.being_built;
    handle.orders = state.orders;
    handle.alive = true;
}

static std::vector<vc::ref_t<recoil_unit_t>> recoil_units_lua() {
    static std::vector<recoil_unit_state_t> states;
    recoil_read_units(&states);

    for (auto &[id, handle] : g_handles)
        handle->alive = false;

    std::vector<vc::ref_t<recoil_unit_t>> units;
    for (const auto &state : states) {
        auto &handle = g_handles[state.id];
        if (!handle)
            handle = recoil_unit_t::create();
        refresh_handle(*handle, state);
        units.push_back(handle);
    }
    std::erase_if(g_handles, [](const auto &entry) { return !entry.second->alive; });
    return units;
}

static bool recoil_window_cursor_lua(bool wanted) {
    return recoil_use_window_cursor(wanted) == 0;
}

static std::vector<int64_t> recoil_selected_lua() {
    std::vector<int> ids;
    recoil_read_selection(&ids);
    return std::vector<int64_t>(ids.begin(), ids.end());
}

int recoil_unit_register_meta(vc::virt_state_t *vs) {
    VC_REGISTER_MEMBER_OBJECT(vs, recoil_unit_t, id);
    VC_REGISTER_MEMBER_OBJECT(vs, recoil_unit_t, team);
    VC_REGISTER_MEMBER_OBJECT(vs, recoil_unit_t, x);
    VC_REGISTER_MEMBER_OBJECT(vs, recoil_unit_t, y);
    VC_REGISTER_MEMBER_OBJECT(vs, recoil_unit_t, z);
    VC_REGISTER_MEMBER_OBJECT(vs, recoil_unit_t, radius);
    VC_REGISTER_MEMBER_OBJECT(vs, recoil_unit_t, height);
    VC_REGISTER_MEMBER_OBJECT(vs, recoil_unit_t, alive);
    VC_REGISTER_MEMBER_OBJECT(vs, recoil_unit_t, being_built);
    VC_REGISTER_MEMBER_OBJECT(vs, recoil_unit_t, orders);

    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"recoil_start", vc::luaw_function_wrapper<recoil_start_lua, std::vector<std::string>,
                vc::ref_t<ground_t>, int64_t, int64_t, std::vector<double>>},
        {"recoil_step", vc::luaw_function_wrapper<recoil_step_lua>},
        {"recoil_stop", vc::luaw_function_wrapper<recoil_stop_lua>},
        {"recoil_setting", vc::luaw_function_wrapper<recoil_setting_lua, std::string,
                std::string>},
        {"recoil_fog", vc::luaw_function_wrapper<recoil_fog_lua, double, double>},
        {"recoil_look_at", vc::luaw_function_wrapper<recoil_look_at_lua, double, double>},
        {"recoil_log_watch", vc::luaw_function_wrapper<recoil_log_watch_lua, std::string>},
        {"recoil_log_seen", vc::luaw_function_wrapper<recoil_log_seen_lua, std::string>},
        {"recoil_frame", vc::luaw_function_wrapper<recoil_frame_lua>},
        {"recoil_window_resized", vc::luaw_function_wrapper<recoil_window_resized_lua>},
        {"recoil_view_size", vc::luaw_function_wrapper<recoil_view_size_lua>},
        {"recoil_camera", vc::luaw_function_wrapper<recoil_camera_lua, vc::ref_t<camera_t>>},
        {"recoil_units", vc::luaw_function_wrapper<recoil_units_lua>},
        {"recoil_selected", vc::luaw_function_wrapper<recoil_selected_lua>},
        {"recoil_window_cursor", vc::luaw_function_wrapper<recoil_window_cursor_lua, bool>},
    }));
    return 0;
}
