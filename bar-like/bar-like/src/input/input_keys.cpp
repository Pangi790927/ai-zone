/**
 * @file input_keys.cpp
 * This file tells where a key of GLFW lies on the keyboard, in the numbers of the USB
 * standard, and which character the keys of the real keyboard type in the player's layout.
 * 01-12-2026
 */

#include "input_composer.h"
#include "input_composer/input_events.h"

namespace {

/* A run of keys of GLFW that follow each other, and the place of the first of them; the
places of the others follow it. 01-12-2026 */
struct key_run_t {
    int first_key;
    int last_key;
    int first_place;
};

/* Every key GLFW names, by runs. The places are the usage numbers of the keyboard page of
the USB standard for human interface devices. 01-12-2026 */
const key_run_t KEY_RUNS[] = {
    {GLFW_KEY_A, GLFW_KEY_Z, 4},
    {GLFW_KEY_1, GLFW_KEY_9, 30},
    {GLFW_KEY_0, GLFW_KEY_0, 39},
    {GLFW_KEY_ENTER, GLFW_KEY_ENTER, 40},
    {GLFW_KEY_ESCAPE, GLFW_KEY_ESCAPE, 41},
    {GLFW_KEY_BACKSPACE, GLFW_KEY_BACKSPACE, 42},
    {GLFW_KEY_TAB, GLFW_KEY_TAB, 43},
    {GLFW_KEY_SPACE, GLFW_KEY_SPACE, 44},
    {GLFW_KEY_MINUS, GLFW_KEY_MINUS, 45},
    {GLFW_KEY_EQUAL, GLFW_KEY_EQUAL, 46},
    {GLFW_KEY_LEFT_BRACKET, GLFW_KEY_LEFT_BRACKET, 47},
    {GLFW_KEY_RIGHT_BRACKET, GLFW_KEY_RIGHT_BRACKET, 48},
    {GLFW_KEY_BACKSLASH, GLFW_KEY_BACKSLASH, 49},
    {GLFW_KEY_WORLD_2, GLFW_KEY_WORLD_2, 50},
    {GLFW_KEY_SEMICOLON, GLFW_KEY_SEMICOLON, 51},
    {GLFW_KEY_APOSTROPHE, GLFW_KEY_APOSTROPHE, 52},
    {GLFW_KEY_GRAVE_ACCENT, GLFW_KEY_GRAVE_ACCENT, 53},
    {GLFW_KEY_COMMA, GLFW_KEY_COMMA, 54},
    {GLFW_KEY_PERIOD, GLFW_KEY_PERIOD, 55},
    {GLFW_KEY_SLASH, GLFW_KEY_SLASH, 56},
    {GLFW_KEY_CAPS_LOCK, GLFW_KEY_CAPS_LOCK, 57},
    {GLFW_KEY_F1, GLFW_KEY_F12, 58},
    {GLFW_KEY_PRINT_SCREEN, GLFW_KEY_PRINT_SCREEN, 70},
    {GLFW_KEY_SCROLL_LOCK, GLFW_KEY_SCROLL_LOCK, 71},
    {GLFW_KEY_PAUSE, GLFW_KEY_PAUSE, 72},
    {GLFW_KEY_INSERT, GLFW_KEY_INSERT, 73},
    {GLFW_KEY_HOME, GLFW_KEY_HOME, 74},
    {GLFW_KEY_PAGE_UP, GLFW_KEY_PAGE_UP, 75},
    {GLFW_KEY_DELETE, GLFW_KEY_DELETE, 76},
    {GLFW_KEY_END, GLFW_KEY_END, 77},
    {GLFW_KEY_PAGE_DOWN, GLFW_KEY_PAGE_DOWN, 78},
    {GLFW_KEY_RIGHT, GLFW_KEY_RIGHT, 79},
    {GLFW_KEY_LEFT, GLFW_KEY_LEFT, 80},
    {GLFW_KEY_DOWN, GLFW_KEY_DOWN, 81},
    {GLFW_KEY_UP, GLFW_KEY_UP, 82},
    {GLFW_KEY_NUM_LOCK, GLFW_KEY_NUM_LOCK, 83},
    {GLFW_KEY_KP_DIVIDE, GLFW_KEY_KP_ENTER, 84},
    {GLFW_KEY_KP_1, GLFW_KEY_KP_9, 89},
    {GLFW_KEY_KP_0, GLFW_KEY_KP_0, 98},
    {GLFW_KEY_KP_DECIMAL, GLFW_KEY_KP_DECIMAL, 99},
    {GLFW_KEY_WORLD_1, GLFW_KEY_WORLD_1, 100},
    {GLFW_KEY_MENU, GLFW_KEY_MENU, 101},
    {GLFW_KEY_KP_EQUAL, GLFW_KEY_KP_EQUAL, 103},
    {GLFW_KEY_F13, GLFW_KEY_F24, 104},
    {GLFW_KEY_LEFT_CONTROL, GLFW_KEY_LEFT_CONTROL, 224},
    {GLFW_KEY_LEFT_SHIFT, GLFW_KEY_LEFT_SHIFT, 225},
    {GLFW_KEY_LEFT_ALT, GLFW_KEY_LEFT_SUPER, 226},
    {GLFW_KEY_RIGHT_CONTROL, GLFW_KEY_RIGHT_CONTROL, 228},
    {GLFW_KEY_RIGHT_SHIFT, GLFW_KEY_RIGHT_SHIFT, 229},
    {GLFW_KEY_RIGHT_ALT, GLFW_KEY_RIGHT_SUPER, 230},
};

/* The keys that type a character lie between these two, and the two keys GLFW names for
keyboards of other countries are added to them. 01-12-2026 */
const int FIRST_TYPING_KEY = GLFW_KEY_SPACE + 1;
const int LAST_TYPING_KEY = GLFW_KEY_GRAVE_ACCENT;

} // namespace

int input_key_place(int key) {
    for (const key_run_t &run : KEY_RUNS) {
        if (key >= run.first_key && key <= run.last_key)
            return run.first_place + (key - run.first_key);
    }
    return 0;
}

std::vector<std::pair<int, int>> input_key_symbols() {
    std::vector<std::pair<int, int>> symbols;
    auto add_key = [&symbols](int key) {
        const int place = input_key_place(key);
        const char *name = place ? glfwGetKeyName(key, 0) : nullptr;
        const std::vector<unsigned> typed = input_codepoints(name ? name : "");
        if (typed.size() == 1)
            symbols.push_back({place, (int)typed[0]});
    };
    for (int key = FIRST_TYPING_KEY; key <= LAST_TYPING_KEY; key++)
        add_key(key);
    add_key(GLFW_KEY_WORLD_1);
    add_key(GLFW_KEY_WORLD_2);
    return symbols;
}
