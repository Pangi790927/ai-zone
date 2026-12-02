#include "input_composer.h"
#include "input_composer/input_events.h"

/* Answers the GLFW window behind the composer's window object, and throws on a null one.
29-11-2026 */
static GLFWwindow *input_glfw_window(vc::ref_t<vku::window_t> window) {
    if (!window)
        throw vc::except_t("The window parameter can't be null");
    return window->get_window();
}

static std::vector<double> mouse_pos(vc::ref_t<vku::window_t> window) {
    double x = 0, y = 0;
    glfwGetCursorPos(input_glfw_window(window), &x, &y);
    return {x, y};
}

static int64_t mouse_button(vc::ref_t<vku::window_t> window, int64_t button) {
    return glfwGetMouseButton(input_glfw_window(window), (int)button);
}

/* The real cursor is left alone in a run whose devices are scripted. 01-12-2026 */
static void set_cursor_mode(vc::ref_t<vku::window_t> window, int64_t mode) {
    if (!input_is_scripted())
        glfwSetInputMode(input_glfw_window(window), GLFW_CURSOR, (int)mode);
}

static std::vector<int64_t> window_size(vc::ref_t<vku::window_t> window) {
    int w = 0, h = 0;
    glfwGetWindowSize(input_glfw_window(window), &w, &h);
    return {w, h};
}

static void set_window_size(vc::ref_t<vku::window_t> window, int64_t width, int64_t height) {
    glfwSetWindowSize(input_glfw_window(window), (int)width, (int)height);
}

static bool window_should_close(vc::ref_t<vku::window_t> window) {
    return glfwWindowShouldClose(input_glfw_window(window)) != 0;
}

int input_register_meta(vc::virt_state_t *vs) {
    using window_p = vc::ref_t<vku::window_t>;
    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"mouse_pos", vc::luaw_function_wrapper<mouse_pos, window_p>},
        {"mouse_button", vc::luaw_function_wrapper<mouse_button, window_p, int64_t>},
        {"set_cursor_mode", vc::luaw_function_wrapper<set_cursor_mode, window_p, int64_t>},
        {"window_size", vc::luaw_function_wrapper<window_size, window_p>},
        {"set_window_size", vc::luaw_function_wrapper<set_window_size, window_p, int64_t,
                int64_t>},
        {"window_should_close", vc::luaw_function_wrapper<window_should_close, window_p>},
    }));
    ASSERT_FN(input_events_register_meta(vs));
    ASSERT_FN(input_recoil_register_meta(vs));
    return 0;
}
