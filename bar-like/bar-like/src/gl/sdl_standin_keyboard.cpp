/**
 * @file sdl_standin_keyboard.cpp
 * This file stands in for the functions of SDL through which RecoilEngine's windowed flavour
 * reaches the keyboard. The window of bar-like tells it which keys went down and up and what
 * was typed, through the functions of gl_layer/gl_devices.h; the file keeps the state SDL
 * would keep of the keyboard, the keys held, the modifiers and the layout, and makes SDL's
 * events of what it is told. sdl_standin_input.cpp holds the queue of the events and the
 * mouse. 01-12-2026
 */

#include "gl_layer/gl_devices.h"
#include "gl_layer/sdl_standin.h"

#include <algorithm>
#include <cstring>
#include <mutex>

namespace {

/* Recoil reaches SDL from more than one thread while a match loads, so the keyboard is read
and written under this lock. An event is queued while it is held, never the other way
around. 01-12-2026 */
std::mutex keyboard_lock;

/* The keyboard as SDL keeps it: which places are held, which character each place types,
which modifiers are held, and whether text is wanted. SDL wants text from the start on a
desktop. 01-12-2026 */
Uint8 key_state[SDL_NUM_SCANCODES] = {};
SDL_Keycode key_symbols[SDL_NUM_SCANCODES] = {};
bool symbols_ready = false;
Uint16 mod_state = KMOD_NONE;
bool text_wanted = true;

/* Answers the key an American keyboard has at a place, as SDL's key code: the character for
a key that types one, and a code made of the place for any other key. 01-12-2026 */
SDL_Keycode american_symbol(int place) {
    static const char row[] = {'0', '\r', '\x1b', '\b', '\t', ' ', '-', '=', '[', ']', '\\',
            '#', ';', '\'', '`', ',', '.', '/'};
    if (place >= SDL_SCANCODE_A && place <= SDL_SCANCODE_Z)
        return 'a' + (place - SDL_SCANCODE_A);
    if (place >= SDL_SCANCODE_1 && place <= SDL_SCANCODE_9)
        return '1' + (place - SDL_SCANCODE_1);
    if (place >= SDL_SCANCODE_0 && place <= SDL_SCANCODE_SLASH)
        return row[place - SDL_SCANCODE_0];
    if (place == SDL_SCANCODE_DELETE)
        return SDLK_DELETE;
    if (place >= SDL_SCANCODE_CAPSLOCK && place < SDL_NUM_SCANCODES)
        return SDL_SCANCODE_TO_KEYCODE(place);
    return SDLK_UNKNOWN;
}

/* Answers the table of the character each place types, filled as an American keyboard the
first time. 01-12-2026 */
SDL_Keycode *symbols() {
    if (!symbols_ready) {
        for (int place = 0; place < SDL_NUM_SCANCODES; place++)
            key_symbols[place] = american_symbol(place);
        symbols_ready = true;
    }
    return key_symbols;
}

/* Answers the modifier a key stands for, or none. 01-12-2026 */
Uint16 modifier_of(SDL_Keycode symbol) {
    switch (symbol) {
        case SDLK_LCTRL: return KMOD_LCTRL;
        case SDLK_RCTRL: return KMOD_RCTRL;
        case SDLK_LSHIFT: return KMOD_LSHIFT;
        case SDLK_RSHIFT: return KMOD_RSHIFT;
        case SDLK_LALT: return KMOD_LALT;
        case SDLK_RALT: return KMOD_RALT;
        case SDLK_LGUI: return KMOD_LGUI;
        case SDLK_RGUI: return KMOD_RGUI;
        case SDLK_MODE: return KMOD_MODE;
        default: return KMOD_NONE;
    }
}

/* Answers the lock a key switches, or none. 01-12-2026 */
Uint16 lock_of(SDL_Keycode symbol) {
    switch (symbol) {
        case SDLK_NUMLOCKCLEAR: return KMOD_NUM;
        case SDLK_CAPSLOCK: return KMOD_CAPS;
        case SDLK_SCROLLLOCK: return KMOD_SCROLL;
        default: return KMOD_NONE;
    }
}

/* Follows the modifiers through a key that went down or up, as SDL does: a modifier is held
while its key is, and a lock turns over each time its key goes down. 01-12-2026 */
void follow_modifiers(SDL_Keycode symbol, bool down) {
    if (down)
        mod_state = (mod_state ^ lock_of(symbol)) | modifier_of(symbol);
    else
        mod_state &= ~modifier_of(symbol);
}

} // namespace

void gl_devices_key(int place, bool down, bool repeat) {
    std::lock_guard<std::mutex> guard(keyboard_lock);
    if (place <= 0 || place >= SDL_NUM_SCANCODES)
        return;
    /* A key that goes up without being held tells SDL nothing. 01-12-2026 */
    if (!down && !key_state[place])
        return;
    const SDL_Keycode symbol = symbols()[place];
    SDL_Event event = {};
    event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    event.key.windowID = 1;
    event.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    event.key.repeat = down && (repeat || key_state[place]);
    key_state[place] = down;
    follow_modifiers(symbol, down);
    event.key.keysym.scancode = (SDL_Scancode)place;
    event.key.keysym.sym = symbol;
    event.key.keysym.mod = mod_state;
    sdl_standin_queue(event);
}

void gl_devices_key_symbol(int place, int symbol) {
    std::lock_guard<std::mutex> guard(keyboard_lock);
    if (place <= 0 || place >= SDL_NUM_SCANCODES || symbols()[place] == symbol)
        return;
    key_symbols[place] = symbol;
    /* One event tells Recoil of a new layout, however many keys changed. 01-12-2026 */
    if (!sdl_standin_waits(SDL_KEYMAPCHANGED)) {
        SDL_Event event = {};
        event.type = SDL_KEYMAPCHANGED;
        sdl_standin_queue(event);
    }
}

void gl_devices_text(const char *text) {
    std::lock_guard<std::mutex> guard(keyboard_lock);
    if (!text_wanted)
        return;
    const size_t room = sizeof(SDL_TextInputEvent::text) - 1;
    size_t length = strlen(text);
    while (length > 0) {
        /* A piece ends before a character of UTF-8, never inside one. 01-12-2026 */
        size_t piece = std::min(length, room);
        while (piece < length && piece > 0 && (text[piece] & 0xC0) == 0x80)
            piece--;
        SDL_Event event = {};
        event.type = SDL_TEXTINPUT;
        event.text.windowID = 1;
        memcpy(event.text.text, text, piece);
        sdl_standin_queue(event);
        text += piece;
        length -= piece;
    }
}

bool sdl_standin_text_wanted() {
    std::lock_guard<std::mutex> guard(keyboard_lock);
    return text_wanted;
}

extern "C" {

const Uint8 *SDL_GetKeyboardState(int *count) {
    if (count)
        *count = SDL_NUM_SCANCODES;
    return key_state;
}

SDL_Keymod SDL_GetModState(void) {
    std::lock_guard<std::mutex> guard(keyboard_lock);
    return (SDL_Keymod)mod_state;
}

void SDL_SetModState(SDL_Keymod state) {
    std::lock_guard<std::mutex> guard(keyboard_lock);
    mod_state = (Uint16)state;
}

SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode place) {
    std::lock_guard<std::mutex> guard(keyboard_lock);
    if (place <= SDL_SCANCODE_UNKNOWN || place >= SDL_NUM_SCANCODES)
        return SDLK_UNKNOWN;
    return symbols()[place];
}

SDL_Scancode SDL_GetScancodeFromKey(SDL_Keycode symbol) {
    std::lock_guard<std::mutex> guard(keyboard_lock);
    const SDL_Keycode *table = symbols();
    for (int place = 1; place < SDL_NUM_SCANCODES; place++) {
        if (table[place] == symbol && symbol != SDLK_UNKNOWN)
            return (SDL_Scancode)place;
    }
    return SDL_SCANCODE_UNKNOWN;
}

void SDL_StartTextInput(void) {
    std::lock_guard<std::mutex> guard(keyboard_lock);
    text_wanted = true;
}

void SDL_StopTextInput(void) {
    std::lock_guard<std::mutex> guard(keyboard_lock);
    text_wanted = false;
}

#if SDL_VERSION_ATLEAST(2, 24, 0)
void SDL_SetTextInputRect(const SDL_Rect *) {}
#else
void SDL_SetTextInputRect(SDL_Rect *) {}
#endif

} // extern "C"
