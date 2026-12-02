/**
 * @file input_recoil.cpp
 * This file stands between the window of bar-like and RecoilEngine. It hands Recoil what the
 * keyboard, the mouse and the window did, in the plain values of the bridge, and it does to
 * the window what Recoil asked its window system for: moving, holding and confining the
 * mouse, showing, hiding and shaping the cursor, and writing the clipboard. In a run whose
 * devices are scripted none of that reaches the real window; it is only kept, for a test to
 * read. 01-12-2026
 */

#include "input_composer.h"
#include "input_composer/input_events.h"
#include "recoil_composer.h"

#include <map>

namespace {

/* What was last done to the window for Recoil. In a run whose devices are scripted it is
what would have been done. 01-12-2026 */
struct served_t {
    recoil_window_asks_t asks;      /* The wishes that were served last. 01-12-2026 */
    int64_t cursor_changes = 0;     /* How many times the cursor got another picture. 01-12-2026 */
    std::string clipboard;          /* The text of the clipboard of a scripted run. 01-12-2026 */
} g_served;

/* A cursor of GLFW made from a picture Recoil gave, and the picture, which is kept so that
its address stays its name. 01-12-2026 */
struct shaped_cursor_t {
    std::shared_ptr<const std::vector<uint8_t>> rgba;
    GLFWcursor *cursor = nullptr;
};
std::map<const void *, shaped_cursor_t> g_cursors;

GLFWwindow *glfw_window(vc::ref_t<vku::window_t> window) {
    if (!window)
        throw vc::except_t("The window parameter can't be null");
    return window->get_window();
}

/* Answers the number the bridge gives a button of the mouse. 01-12-2026 */
int bridge_button(int button) {
    switch (button) {
        case GLFW_MOUSE_BUTTON_LEFT: return 1;
        case GLFW_MOUSE_BUTTON_MIDDLE: return 2;
        case GLFW_MOUSE_BUTTON_RIGHT: return 3;
        default: return button + 1;
    }
}

/* Answers the text of the clipboard: the real one, or the one of a scripted run.
01-12-2026 */
std::string read_clipboard(GLFWwindow *window) {
    if (input_is_scripted())
        return g_served.clipboard;
    const char *text = glfwGetClipboardString(window);
    return text ? text : "";
}

/* Tells Recoil what a window that gained the keyboard brings with it: the layout of the real
keyboard, which the player may have changed meanwhile, and the text of the clipboard, which
another program may have written. A scripted keyboard is an American one. 01-12-2026 */
void give_layout_and_clipboard(GLFWwindow *window) {
    if (!input_is_scripted()) {
        for (const auto &[place, symbol] : input_key_symbols()) {
            recoil_input_t told{RECOIL_INPUT_KEY_SYMBOL};
            told.key = place;
            told.symbol = symbol;
            recoil_input(told);
        }
    }
    recoil_input_t told{RECOIL_INPUT_CLIPBOARD};
    told.text = read_clipboard(window);
    recoil_input(told);
}

/* Hands one event to Recoil in the values of the bridge. A key GLFW has no name for is not
handed on. 01-12-2026 */
void give_event(GLFWwindow *window, const input_event_t &event) {
    recoil_input_t told{};
    switch (event.kind) {
        case INPUT_KEY:
            told.kind = RECOIL_INPUT_KEY;
            told.key = input_key_place(event.key);
            told.on = event.action != GLFW_RELEASE;
            told.repeat = event.action == GLFW_REPEAT;
            if (told.key == 0)
                return;
            break;
        case INPUT_TEXT:
            told.kind = RECOIL_INPUT_TEXT;
            told.text = input_utf8(event.codepoint);
            break;
        case INPUT_MOUSE_AT:
            told.kind = RECOIL_INPUT_MOUSE_AT;
            told.x = event.x;
            told.y = event.y;
            break;
        case INPUT_BUTTON:
            told.kind = RECOIL_INPUT_BUTTON;
            told.button = bridge_button(event.button);
            told.on = event.action != GLFW_RELEASE;
            break;
        case INPUT_WHEEL:
            told.kind = RECOIL_INPUT_WHEEL;
            told.x = event.x;
            told.y = event.y;
            break;
        case INPUT_FOCUS:
            if (event.on)
                give_layout_and_clipboard(window);
            told.kind = RECOIL_INPUT_FOCUS;
            told.on = event.on;
            break;
        case INPUT_MOUSE_INSIDE:
            told.kind = RECOIL_INPUT_MOUSE_INSIDE;
            told.on = event.on;
            break;
    }
    recoil_input(told);
}

void input_to_recoil(vc::ref_t<vku::window_t> window) {
    GLFWwindow *glfw = glfw_window(window);
    input_listen(glfw);
    for (const input_event_t &event : input_take_events())
        give_event(glfw, event);
}

/* Answers the mode of GLFW's cursor that comes nearest to what Recoil asked. GLFW cannot
both hide the cursor and keep it inside the window, so a hidden cursor is not confined.
01-12-2026 */
int cursor_mode(const recoil_window_asks_t &asks) {
    if (asks.relative)
        return GLFW_CURSOR_DISABLED;
    if (!asks.cursor_shown)
        return GLFW_CURSOR_HIDDEN;
    return asks.confined ? GLFW_CURSOR_CAPTURED : GLFW_CURSOR_NORMAL;
}

/* Answers the cursor of GLFW for a picture Recoil gave, made the first time the picture is
asked for; null stands for the window system's own arrow. Cursors whose picture Recoil has
let go of are destroyed. 01-12-2026 */
GLFWcursor *shaped_cursor(const recoil_window_asks_t &asks) {
    std::erase_if(g_cursors, [&asks](auto &entry) {
        if (entry.second.rgba.use_count() > 1 || entry.second.rgba == asks.cursor_rgba)
            return false;
        glfwDestroyCursor(entry.second.cursor);
        return true;
    });
    if (!asks.cursor_rgba)
        return nullptr;
    shaped_cursor_t &shaped = g_cursors[asks.cursor_rgba.get()];
    if (!shaped.cursor) {
        GLFWimage image{asks.cursor_width, asks.cursor_height,
                const_cast<unsigned char *>(asks.cursor_rgba->data())};
        shaped.rgba = asks.cursor_rgba;
        shaped.cursor = glfwCreateCursor(&image, asks.cursor_hot_x, asks.cursor_hot_y);
    }
    return shaped.cursor;
}

/* Does to the real window what changed between the wishes served last and the new ones.
01-12-2026 */
void serve_window(GLFWwindow *window, const recoil_window_asks_t &was,
        const recoil_window_asks_t &asks) {
    if (cursor_mode(asks) != cursor_mode(was))
        glfwSetInputMode(window, GLFW_CURSOR, cursor_mode(asks));
    if (asks.cursor_rgba != was.cursor_rgba)
        glfwSetCursor(window, shaped_cursor(asks));
    if (asks.warps != was.warps && !asks.relative)
        glfwSetCursorPos(window, asks.warp_x, asks.warp_y);
    if (asks.clipboard_puts != was.clipboard_puts)
        glfwSetClipboardString(window, asks.clipboard.c_str());
}

/* The real mouse, the real cursor and the real clipboard are touched here and nowhere else
for Recoil, and never in a run whose devices are scripted. 01-12-2026 */
void input_serve_recoil(vc::ref_t<vku::window_t> window) {
    recoil_window_asks_t asks;
    recoil_window_asks(&asks);
    if (!input_is_scripted())
        serve_window(glfw_window(window), g_served.asks, asks);
    else if (asks.clipboard_puts != g_served.asks.clipboard_puts)
        g_served.clipboard = asks.clipboard;
    g_served.cursor_changes += asks.cursor_rgba != g_served.asks.cursor_rgba;
    g_served.asks = asks;
}

std::vector<int64_t> input_window_served() {
    const recoil_window_asks_t &asks = g_served.asks;
    return {asks.cursor_shown, asks.relative, asks.confined, asks.text_input, asks.warps,
            asks.warp_x, asks.warp_y, g_served.cursor_changes, asks.cursor_width,
            asks.cursor_height, asks.cursor_hot_x, asks.cursor_hot_y, asks.clipboard_puts};
}

std::string input_clipboard_served() {
    return g_served.asks.clipboard;
}

/* Writes the picture the cursor was last given to a file, as a PPM picture, laid over grey
by its alpha, and answers whether there was a picture and the file was written. 01-12-2026 */
bool input_save_cursor(std::string path) {
    const recoil_window_asks_t &asks = g_served.asks;
    FILE *file = asks.cursor_rgba ? fopen(path.c_str(), "wb") : nullptr;
    if (!file)
        return false;
    fprintf(file, "P6\n%d %d\n255\n", asks.cursor_width, asks.cursor_height);
    const std::vector<uint8_t> &rgba = *asks.cursor_rgba;
    for (size_t at = 0; at + 3 < rgba.size(); at += 4) {
        const int alpha = rgba[at + 3];
        for (int channel = 0; channel < 3; channel++)
            fputc((rgba[at + channel] * alpha + 128 * (255 - alpha)) / 255, file);
    }
    return fclose(file) == 0;
}

/* Puts a text into the clipboard of a scripted run, as another program would; Recoil learns
of it when the window next gains the keyboard. 01-12-2026 */
void input_script_clipboard(std::string text) {
    g_served.clipboard = text;
}

} // namespace

int input_recoil_register_meta(vc::virt_state_t *vs) {
    using window_p = vc::ref_t<vku::window_t>;
    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"input_to_recoil", vc::luaw_function_wrapper<input_to_recoil, window_p>},
        {"input_serve_recoil", vc::luaw_function_wrapper<input_serve_recoil, window_p>},
        {"input_window_served", vc::luaw_function_wrapper<input_window_served>},
        {"input_clipboard_served", vc::luaw_function_wrapper<input_clipboard_served>},
        {"input_script_clipboard", vc::luaw_function_wrapper<input_script_clipboard,
                std::string>},
        {"input_save_cursor", vc::luaw_function_wrapper<input_save_cursor, std::string>},
    }));
    return 0;
}
