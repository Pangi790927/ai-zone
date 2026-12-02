/**
 * @file main.cpp
 * This file is the entry point of the game. It builds the composer state, loads the config that
 * describes the Vulkan objects and the Lua scripts, and then lets Lua run the game. 29-11-2026
 */

#include <cstdlib>

#include "bar_like_composer.h"
#include "app_composer.h"
#include "gl_draw_composer.h"
#include "input_composer.h"
#include "mover_composer.h"
#include "recoil_composer.h"
#include "shapes_composer.h"
#include "vku_extra_composer.h"

#include "virt_composer_end.h"

/* The config is read relative to the directory the program is started in, which run.sh makes the
project's own. 29-11-2026 */
static const char *CONFIG_PATH = "data/render.yaml";

/* Registers, on a fresh state, the composer of utils and then every feature of bar-like. The game
object goes last, because its members reach only the derived types registered before it.
29-11-2026 */
static int register_all(vc::virt_state_t *vs, const app_options_t *opts) {
    ASSERT_FN(vc::coroutines_register_meta(vs));
    ASSERT_FN(vkc::register_meta(vs));
    ASSERT_FN(vku_extra_register_meta(vs));
    ASSERT_FN(app_register_meta(vs, opts));
    ASSERT_FN(input_register_meta(vs));
    ASSERT_FN(shapes_register_meta(vs));
    ASSERT_FN(mover_register_meta(vs));
    ASSERT_FN(camera_register_meta(vs));
    ASSERT_FN(troop_register_meta(vs));
    ASSERT_FN(map_register_meta(vs));
    ASSERT_FN(ground_register_meta(vs));
    ASSERT_FN(recoil_unit_register_meta(vs));
    ASSERT_FN(gl_draw_register_meta(vs));
    return 0;
}

/**
 * lua_main runs the Lua side of the program as a coroutine and ends when it ends: the global
 * `main` for the game, or the global `test_main` with the test's file for a test. 29-11-2026
 *
 * @return 0 when the script ended cleanly, and for a test also answered true; -1 otherwise.
 */
static co::task_t lua_main(vc::virt_state_t *vs, const app_options_t *opts) {
    auto coro = vc::lua_coro_t::create(vs);
    if (opts->testing)
        ASSERT_COFN(coro->set_call("test_main", opts->test_script));
    else
        ASSERT_COFN(coro->set_call("main"));
    ASSERT_COFN(co_await coro->run());

    if (opts->testing) {
        auto [passed, err] = coro->result<bool>();
        ASSERT_COFN(err);
        ASSERT_COFN(CHK_BOOL(passed));
    }
    co_return 0;
}

/**
 * co_main is the first task of the program. All the high level logic is in Lua, so it only
 * awaits the Lua main and stops the pool with an error when that failed. 29-11-2026
 *
 * @return 0 when the game ended cleanly.
 */
static co::task_t co_main(vc::virt_state_t *vs, const app_options_t *opts) {
    ASSERT_ECOFN(co_await lua_main(vs, opts));
    co_return 0;
}

/**
 * main builds the state, parses the config and runs co_main on the state's coroutine pool until
 * the pool has nothing left to do. 29-11-2026
 *
 * @return 0 when the game, or the test, ended cleanly and a non-zero value otherwise.
 */
int main(int argc, char const *argv[])
{
    app_options_t opts;
    ASSERT_FN(app_parse_args(argc, argv, &opts));

    auto vs = vc::create_state();
    ASSERT_FN(CHK_PTR(vs));
    ASSERT_FN(register_all(vs.get(), &opts));
    /* A test shows no window, and it does not wait for the screen either. Its keyboard and
    its mouse are the ones of its script, so it never touches the real mouse, the real cursor
    or the real clipboard. It has its calls of Vulkan checked, which any other run goes
    without; a test started with BL_VULKAN_UNCHECKED set goes without the checking too, so
    that the time of a frame can be measured as a player has it. 01-12-2026 */
    if (opts.testing) {
        ASSERT_FN(app_hide_windows());
        input_use_script();
        vku_extra_present_unpaced();
        if (!getenv("BL_VULKAN_UNCHECKED"))
            vku_extra_check_calls();
    }
    ASSERT_FN(vc::parse_config(vs.get(), CONFIG_PATH));

    auto pool = vc::luaw_get_pool(vs.get());
    pool->sched(co_main(vs.get(), &opts));
    int ret = pool->run();
    /* A script that failed can leave RecoilEngine running, and the program cannot end in order
    with Recoil's threads alive. Stopping an engine that is not running does nothing.
    01-12-2026 */
    recoil_stop();
    ASSERT_FN(ret);
    return 0;
}
