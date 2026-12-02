/**
 * @file input_events.cpp
 * This file keeps what the keyboard, the mouse and the window of bar-like did, as a queue of
 * events, until the game takes them. The events come from GLFW, which calls the functions
 * below for the window that is listened to, or from a test's script, which calls the same
 * functions through Lua. 01-12-2026
 */

#include "input_composer.h"
#include "input_composer/input_events.h"

#include <deque>

namespace {

/* The events not taken yet, oldest first. 01-12-2026 */
std::deque<input_event_t> g_events;

/* True once the devices of this run are the ones of a script. 01-12-2026 */
bool g_scripted = false;

/* The window that is listened to, or null while none is. 01-12-2026 */
GLFWwindow *g_listened = nullptr;

/* These are the functions GLFW calls for the window that is listened to; a script calls them
without a window. Each keeps what it was told as one event. 01-12-2026 */
void on_key(GLFWwindow *, int key, int, int action, int) {
    input_event_t event{INPUT_KEY};
    event.key = key;
    event.action = action;
    g_events.push_back(event);
}

void on_char(GLFWwindow *, unsigned codepoint) {
    input_event_t event{INPUT_TEXT};
    event.codepoint = codepoint;
    g_events.push_back(event);
}

void on_mouse_at(GLFWwindow *, double x, double y) {
    input_event_t event{INPUT_MOUSE_AT};
    event.x = x;
    event.y = y;
    g_events.push_back(event);
}

void on_button(GLFWwindow *, int button, int action, int) {
    input_event_t event{INPUT_BUTTON};
    event.button = button;
    event.action = action;
    g_events.push_back(event);
}

void on_wheel(GLFWwindow *, double right, double up) {
    input_event_t event{INPUT_WHEEL};
    event.x = right;
    event.y = up;
    g_events.push_back(event);
}

void on_focus(GLFWwindow *, int focused) {
    input_event_t event{INPUT_FOCUS};
    event.on = focused != 0;
    g_events.push_back(event);
}

void on_mouse_inside(GLFWwindow *, int inside) {
    input_event_t event{INPUT_MOUSE_INSIDE};
    event.on = inside != 0;
    g_events.push_back(event);
}

/* Keeps how a window stands now as its first events. 01-12-2026 */
void keep_standing(GLFWwindow *window) {
    on_focus(window, glfwGetWindowAttrib(window, GLFW_FOCUSED));
    const int inside = glfwGetWindowAttrib(window, GLFW_HOVERED);
    on_mouse_inside(window, inside);
    if (inside) {
        double x = 0, y = 0;
        glfwGetCursorPos(window, &x, &y);
        on_mouse_at(window, x, y);
    }
}

/* The functions below are what a script does to its keyboard and its mouse. 01-12-2026 */
void script_key(int64_t key, bool down) {
    on_key(nullptr, (int)key, 0, down ? GLFW_PRESS : GLFW_RELEASE, 0);
}

void script_text(std::string text) {
    for (unsigned codepoint : input_codepoints(text))
        on_char(nullptr, codepoint);
}

void script_mouse(double x, double y) {
    on_mouse_at(nullptr, x, y);
}

void script_button(int64_t button, bool down) {
    on_button(nullptr, (int)button, down ? GLFW_PRESS : GLFW_RELEASE, 0);
}

void script_wheel(double right, double up) {
    on_wheel(nullptr, right, up);
}

void script_focus(bool focused) {
    on_focus(nullptr, focused);
}

void script_inside(bool inside) {
    on_mouse_inside(nullptr, inside);
}

} // namespace

void input_use_script() {
    g_scripted = true;
}

bool input_is_scripted() {
    return g_scripted;
}

void input_listen(GLFWwindow *window) {
    if (g_scripted || g_listened)
        return;
    g_listened = window;
    glfwSetKeyCallback(window, on_key);
    glfwSetCharCallback(window, on_char);
    glfwSetCursorPosCallback(window, on_mouse_at);
    glfwSetMouseButtonCallback(window, on_button);
    glfwSetScrollCallback(window, on_wheel);
    glfwSetWindowFocusCallback(window, on_focus);
    glfwSetCursorEnterCallback(window, on_mouse_inside);
    keep_standing(window);
}

std::vector<input_event_t> input_take_events() {
    std::vector<input_event_t> taken(g_events.begin(), g_events.end());
    g_events.clear();
    return taken;
}

std::string input_utf8(unsigned codepoint) {
    std::string text;
    if (codepoint < 0x80) {
        text += (char)codepoint;
    } else if (codepoint < 0x800) {
        text += (char)(0xC0 | (codepoint >> 6));
        text += (char)(0x80 | (codepoint & 0x3F));
    } else if (codepoint < 0x10000) {
        text += (char)(0xE0 | (codepoint >> 12));
        text += (char)(0x80 | ((codepoint >> 6) & 0x3F));
        text += (char)(0x80 | (codepoint & 0x3F));
    } else {
        text += (char)(0xF0 | (codepoint >> 18));
        text += (char)(0x80 | ((codepoint >> 12) & 0x3F));
        text += (char)(0x80 | ((codepoint >> 6) & 0x3F));
        text += (char)(0x80 | (codepoint & 0x3F));
    }
    return text;
}

std::vector<unsigned> input_codepoints(const std::string &text) {
    std::vector<unsigned> codepoints;
    for (size_t at = 0; at < text.size();) {
        const unsigned char first = text[at];
        /* The first byte tells how many bytes follow it. 01-12-2026 */
        const int more = first < 0x80 ? 0 : (first >> 5) == 0x6 ? 1 : (first >> 4) == 0xE ? 2
                : (first >> 3) == 0x1E ? 3 : -1;
        if (more < 0 || at + more >= text.size()) {
            at++;
            continue;
        }
        unsigned codepoint = more == 0 ? first : first & (0x3F >> more);
        for (int i = 1; i <= more; i++)
            codepoint = (codepoint << 6) | (text[at + i] & 0x3F);
        codepoints.push_back(codepoint);
        at += more + 1;
    }
    return codepoints;
}

int input_events_register_meta(vc::virt_state_t *vs) {
    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"input_is_scripted", vc::luaw_function_wrapper<input_is_scripted>},
        {"input_script_key", vc::luaw_function_wrapper<script_key, int64_t, bool>},
        {"input_script_text", vc::luaw_function_wrapper<script_text, std::string>},
        {"input_script_mouse", vc::luaw_function_wrapper<script_mouse, double, double>},
        {"input_script_button", vc::luaw_function_wrapper<script_button, int64_t, bool>},
        {"input_script_wheel", vc::luaw_function_wrapper<script_wheel, double, double>},
        {"input_script_focus", vc::luaw_function_wrapper<script_focus, bool>},
        {"input_script_inside", vc::luaw_function_wrapper<script_inside, bool>},
    }));
    return 0;
}
