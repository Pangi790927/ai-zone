#ifndef INPUT_EVENTS_H
#define INPUT_EVENTS_H

#ifndef INPUT_COMPOSER_H
# error "input_events.h is an inner header of the input; include input_composer.h first."
#endif

/**
 * @file input_events.h
 * This inner header of the input declares the events of the keyboard, the mouse and the
 * window, as the files of src/input/ pass them among themselves. An event is kept in the
 * words of GLFW, the window system of the window of bar-like. 01-12-2026
 */

/**
 * input_event_kind_e names what a device did. 01-12-2026
 */
enum input_event_kind_e {
    INPUT_KEY,              /* A key went down, up, or repeats while held. 01-12-2026 */
    INPUT_TEXT,             /* The keyboard typed a character. 01-12-2026 */
    INPUT_MOUSE_AT,         /* The mouse is at a place. 01-12-2026 */
    INPUT_BUTTON,           /* A button of the mouse went down or up. 01-12-2026 */
    INPUT_WHEEL,            /* The wheel of the mouse turned. 01-12-2026 */
    INPUT_FOCUS,            /* The window gained or lost the keyboard. 01-12-2026 */
    INPUT_MOUSE_INSIDE,     /* The mouse entered or left the window. 01-12-2026 */
};

/**
 * input_event_t is one thing a device did. A kind reads only the members named for it.
 * 01-12-2026
 */
struct input_event_t {
    input_event_kind_e kind;
    int      key       = 0;     /* KEY: the key, such as GLFW_KEY_W. 01-12-2026 */
    int      action    = 0;     /* KEY, BUTTON: GLFW_PRESS, GLFW_RELEASE or GLFW_REPEAT.
                                01-12-2026 */
    int      button    = 0;     /* BUTTON: the button, such as GLFW_MOUSE_BUTTON_LEFT. 01-12-2026 */
    unsigned codepoint = 0;     /* TEXT: the Unicode character. 01-12-2026 */
    double   x         = 0;     /* MOUSE_AT: the pixels from the left edge of the window.
                                WHEEL: the notches turned to the right. 01-12-2026 */
    double   y         = 0;     /* MOUSE_AT: the pixels from the upper edge of the window.
                                WHEEL: the notches turned away from the player. 01-12-2026 */
    bool     on        = false; /* FOCUS: the window has the keyboard. MOUSE_INSIDE: the
                                mouse is over the window. 01-12-2026 */
};

/**
 * input_listen starts keeping the events of a window, and keeps, as its first events, how the
 * window stands at that moment: whether it has the keyboard, whether the mouse is over it and
 * where the mouse is. A later call changes nothing. In a run whose devices are scripted the
 * window is never listened to, and the events are the ones the script gives. 01-12-2026
 *
 * @param window  The window.
 */
void input_listen(GLFWwindow *window);

/**
 * input_take_events answers the events kept since the last call, oldest first, and keeps
 * them no longer. 01-12-2026
 */
std::vector<input_event_t> input_take_events();

/**
 * input_key_place answers where a key lies on the keyboard, as the number the USB standard
 * gives that place on its keyboard page: 4 is the key that types A on an American keyboard.
 * 01-12-2026
 *
 * @param key  The key, such as GLFW_KEY_W.
 *
 * @return The place, or 0 for a key that has none.
 */
int input_key_place(int key);

/**
 * input_key_symbols answers which character each key of the real keyboard types alone in the
 * layout the player uses, for the keys that type one. 01-12-2026
 *
 * @return Pairs of the place of a key, as input_key_place counts it, and the Unicode
 *         character it types.
 */
std::vector<std::pair<int, int>> input_key_symbols();

/**
 * input_utf8 writes a Unicode character as UTF-8. 01-12-2026
 */
std::string input_utf8(unsigned codepoint);

/**
 * input_codepoints reads a text of UTF-8 as its Unicode characters. A byte that begins no
 * character is passed over. 01-12-2026
 */
std::vector<unsigned> input_codepoints(const std::string &text);

/**
 * input_events_register_meta gives Lua the scripted keyboard and mouse; see
 * input_register_meta, which calls it. 01-12-2026
 *
 * @return 0 on success and a negative value when the registration failed.
 */
int input_events_register_meta(vc::virt_state_t *vs);

/**
 * input_recoil_register_meta gives Lua the functions that pass the events to RecoilEngine and
 * serve what Recoil asks of the window; see input_register_meta, which calls it. 01-12-2026
 *
 * @return 0 on success and a negative value when the registration failed.
 */
int input_recoil_register_meta(vc::virt_state_t *vs);

#endif
