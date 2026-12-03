#ifndef APP_COMPOSER_H
#define APP_COMPOSER_H

#include "bar_like_composer.h"

/**
 * app_options_t holds what the command line asked of the program. 29-11-2026
 */
struct app_options_t {
    bool        testing = false;    /* True when the program runs a test and shows no window. */
    std::string test_script;        /* The Lua file of the test to run, when testing. */
    std::string root;               /* The directory the program was started in, which holds
                                    its scripts and its data. RecoilEngine moves the program
                                    to a directory of its own when it starts, so what is read
                                    later is named from here. 01-12-2026 */
    std::string map = "flat";       /* The name of the map the world is made on; the world
                                    knows the names. 02-12-2026 */
    double      place_x = 0;        /* Where on the map the world lies: the x of the corner
                                    of the rectangle RecoilEngine plays on, in world units
                                    of the map. 02-12-2026 */
    double      place_z = 0;        /* The z of that corner. 02-12-2026 */
    bool        bar = false;        /* True when the program was started with a match of
                                    Beyond All Reason, which the engine of RecoilEngine
                                    inside the program plays. 02-12-2026 */
    std::vector<std::string> recoil_args;   /* The command line Recoil receives, without the
                                            program's name. 30-11-2026 */
};

/**
 * app_parse_args reads the command line into the options. Its words come in this order, and
 * each may be left out: `--test <file.lua>` makes the program run that test; `--map <name>`
 * names the map the world is made on, which is the flat one otherwise; `--place <x> <z>` puts
 * the world at that place of the map, which is the map's origin otherwise; `--bar`, which
 * comes last, starts a match of Beyond All Reason, and everything after it is the command
 * line that RecoilEngine receives. Without `--bar` no match is started and the program shows
 * the ground alone, which is how the tests that need no match run. 02-12-2026
 *
 * @param argc, argv  The command line as main received it.
 * @param opts        Where the options are written.
 *
 * @return 0 on success and -1 on an argument it does not know or a place that is not two
 *         numbers, after printing the usage.
 */
int app_parse_args(int argc, char const *argv[], app_options_t *opts);

/**
 * app_hide_windows makes every window created after it invisible. A test calls it before the
 * config is parsed, so that a test run never shows a window and never takes the focus.
 * 29-11-2026
 *
 * @return 0 on success and -1 when the window system could not be started.
 */
int app_hide_windows();

/**
 * app_register_meta gives Lua what it needs to know about the run it is part of. 29-11-2026
 *
 * | Lua function         | What it answers or does                                                |
 * |----------------------|------------------------------------------------------------------------|
 * | vc.app_is_testing()  | It answers whether the program runs a test.                            |
 * | vc.app_root()        | It answers the directory the program was started in.                   |
 * | vc.app_wants_bar()   | It answers whether the program was started with a match of Beyond All  |
 * |                      | Reason. 02-12-2026                                                     |
 * | vc.app_map()         | It answers the name of the map the world is to be made on. 02-12-2026  |
 * | vc.app_place()       | It answers {x, z}, the place of the map the world is to lie at.        |
 * |                      | 02-12-2026                                                             |
 * | vc.app_recoil_args() | It answers the command line for RecoilEngine, as a list of texts.      |
 * | vc.app_env(name)     | It answers the value of a variable of the environment the program was  |
 * |                      | started in, or the empty text when there is none. 02-12-2026           |
 * | vc.time()            | It answers the seconds that passed since the window system started.    |
 * | vc.next_frame()      | It lets every other task of the program run and then returns. Only a   |
 * |                      | script that the program drives as a coroutine may call it.             |
 *
 * @param vs    The state the functions are registered in.
 * @param opts  The options of this run; they must outlive the state.
 *
 * @return 0 on success and a negative value when the registration failed.
 */
int app_register_meta(vc::virt_state_t *vs, const app_options_t *opts);

#endif
