#include "app_composer.h"

/* The options of this run, kept for the Lua functions below, which take no state of their own.
29-11-2026 */
static const app_options_t *g_opts = nullptr;

/* Reads a text as a number, and answers whether all of the text was one. 02-12-2026 */
static bool app_parse_number(const char *text, double *number) {
    char *end = nullptr;
    *number = strtod(text, &end);
    return end != text && *end == '\0';
}

/* Reads the words that say where the world lies, `--map <name>` and `--place <x> <z>`, from
the place `at` of the command line on, and moves `at` past what it read. It answers false
when a place is not two numbers. 02-12-2026 */
static bool app_parse_world(int argc, char const *argv[], int *at, app_options_t *opts) {
    if (*at + 1 < argc && std::string(argv[*at]) == "--map") {
        opts->map = argv[*at + 1];
        *at += 2;
    }
    if (*at < argc && std::string(argv[*at]) == "--place") {
        if (*at + 2 >= argc || !app_parse_number(argv[*at + 1], &opts->place_x)
                || !app_parse_number(argv[*at + 2], &opts->place_z))
            return false;
        *at += 3;
    }
    return true;
}

int app_parse_args(int argc, char const *argv[], app_options_t *opts) {
    opts->root = std::filesystem::current_path().string();
    int at = 1;
    if (at + 1 < argc && std::string(argv[at]) == "--test") {
        opts->testing = true;
        opts->test_script = argv[at + 1];
        at += 2;
    }
    const bool placed = app_parse_world(argc, argv, &at, opts);
    if (placed && at < argc && std::string(argv[at]) == "--bar") {
        opts->bar = true;
        opts->recoil_args.assign(argv + at + 1, argv + argc);
        at = argc;
    }
    if (placed && at == argc)
        return 0;
    DBG("Usage: %s [--test <file.lua>] [--map <name>] [--place <x> <z>] "
            "[--bar <arguments of RecoilEngine>]", argv[0]);
    return -1;
}

int app_hide_windows() {
    ASSERT_FN(CHK_BOOL(vku::init() == VK_SUCCESS));
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
    return 0;
}

static bool app_is_testing() {
    return g_opts && g_opts->testing;
}

static std::string app_root() {
    return g_opts ? g_opts->root : std::string();
}

static bool app_wants_bar() {
    return g_opts && g_opts->bar;
}

static std::string app_map() {
    return g_opts ? g_opts->map : std::string();
}

static std::vector<double> app_place() {
    return g_opts ? std::vector<double>{g_opts->place_x, g_opts->place_z}
            : std::vector<double>{0.0, 0.0};
}

static std::vector<std::string> app_recoil_args() {
    return g_opts ? g_opts->recoil_args : std::vector<std::string>{};
}

static std::string app_env(std::string name) {
    const char *value = getenv(name.c_str());
    return value ? value : "";
}

static double app_time() {
    return glfwGetTime();
}

/* Gives the other tasks of the pool one turn. 29-11-2026 */
static co::task_t app_yield_once() {
    co_await co::yield();
    co_return 0;
}

static int app_next_frame(lua_State *L) {
    return vc::lua_await<int>(L, app_yield_once());
}

int app_register_meta(vc::virt_state_t *vs, const app_options_t *opts) {
    g_opts = opts;
    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"app_is_testing", vc::luaw_function_wrapper<app_is_testing>},
        {"app_root", vc::luaw_function_wrapper<app_root>},
        {"app_wants_bar", vc::luaw_function_wrapper<app_wants_bar>},
        {"app_map", vc::luaw_function_wrapper<app_map>},
        {"app_place", vc::luaw_function_wrapper<app_place>},
        {"app_recoil_args", vc::luaw_function_wrapper<app_recoil_args>},
        {"app_env", vc::luaw_function_wrapper<app_env, std::string>},
        {"time", vc::luaw_function_wrapper<app_time>},
        {"next_frame", app_next_frame},
    }));
    return 0;
}
