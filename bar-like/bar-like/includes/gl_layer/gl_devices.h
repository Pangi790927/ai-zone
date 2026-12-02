#ifndef GL_DEVICES_H
#define GL_DEVICES_H

/**
 * @file gl_devices.h
 * This header declares how the window of bar-like stands behind the keyboard and the mouse of
 * SDL. RecoilEngine reaches its devices through SDL, and the OpenGL layer stands in for SDL:
 * what the window received is told to the stand-in with the functions below, which keeps the
 * state SDL would keep and hands the events to Recoil when Recoil asks SDL for them. What
 * Recoil asks SDL to do to the mouse, the cursor and the clipboard is kept as wishes, which
 * the owner of the window reads and serves. Every value is a plain one: the stand-in knows
 * neither the window nor its window system. In a program that was linked without the layer
 * the functions do nothing and no wish is ever made. 01-12-2026
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/**
 * gl_devices_key tells that a key went down or up. Recoil receives it as SDL's key event, with
 * the character the key types and the modifier keys that are held, and finds the key held or
 * not when it asks SDL for the state of the keyboard. 01-12-2026
 *
 * @param place   Where the key lies on the keyboard, as the number the USB standard gives
 *                that place on its keyboard page, which is also SDL's scancode: 4 is the key
 *                that types A on an American keyboard.
 * @param down    True when the key went down and false when it went up.
 * @param repeat  True when the key is held and the keyboard repeats it.
 */
void gl_devices_key(int place, bool down, bool repeat);

/**
 * gl_devices_key_symbol tells which character the key at a place types in the layout of the
 * keyboard. Until it is told, a key counts as the one an American keyboard has at its place.
 * Recoil is told that the layout changed when a telling changes a key. 01-12-2026
 *
 * @param place   The place of the key, as gl_devices_key takes it.
 * @param symbol  The Unicode character the key types alone, in lower case.
 */
void gl_devices_key_symbol(int place, int symbol);

/**
 * gl_devices_text tells that the keyboard typed text. Recoil receives it as SDL's text event
 * while it has asked SDL for text; otherwise the text is dropped. 01-12-2026
 *
 * @param text  The text, in UTF-8; it is handed on in pieces of at most 31 bytes.
 */
void gl_devices_text(const char *text);

/**
 * gl_devices_mouse_at tells where the mouse is. Recoil receives a motion event with the way
 * the mouse went since the place told before. While Recoil has asked for relative motion the
 * place SDL reports stays inside the window and only the way counts. 01-12-2026
 *
 * @param x, y  The place in the window, in pixels from its upper left corner. It may lie
 *              outside the window.
 */
void gl_devices_mouse_at(int x, int y);

/**
 * gl_devices_button tells that a button of the mouse went down or up, at the place the mouse
 * was last told to be. Recoil receives it with the count of clicks SDL would give: presses of
 * one button that follow each other within half a second at one place count up. 01-12-2026
 *
 * @param button  1 for the left button, 2 for the middle one, 3 for the right one, 4 and 5
 *                for the two at the side.
 * @param down    True when the button went down and false when it went up.
 */
void gl_devices_button(int button, bool down);

/**
 * gl_devices_wheel tells that the wheel of the mouse turned. Recoil receives whole notches;
 * parts of a notch are kept until they make a whole one. 01-12-2026
 *
 * @param right, up  The notches turned to the right and away from the player.
 */
void gl_devices_wheel(double right, double up);

/**
 * gl_devices_focus tells that the window gained or lost the keyboard. 01-12-2026
 *
 * @param focused  True when the keys now go to the window.
 */
void gl_devices_focus(bool focused);

/**
 * gl_devices_mouse_inside tells that the mouse entered or left the window. 01-12-2026
 *
 * @param inside  True when the mouse is now over the window.
 */
void gl_devices_mouse_inside(bool inside);

/**
 * gl_devices_clipboard tells the text the clipboard of the window system holds, which is what
 * Recoil gets when it asks SDL for the clipboard. 01-12-2026
 *
 * @param text  The text, in UTF-8.
 */
void gl_devices_clipboard(const char *text);

/**
 * gl_pointer_wish_t is what Recoil last asked SDL to do with the mouse and the keyboard of
 * its window. 01-12-2026
 */
struct gl_pointer_wish_t {
    bool shown = true;          /* The cursor is to be seen over the window. 01-12-2026 */
    bool relative = false;      /* The mouse is to be held and hidden, and only the way it
                                goes is to be reported. 01-12-2026 */
    bool confined = false;      /* The mouse is to stay inside the window. 01-12-2026 */
    bool text_input = true;     /* Typed text is wanted. 01-12-2026 */
    uint32_t warps = 0;         /* How many times the mouse was asked to be put somewhere.
                                01-12-2026 */
    int warp_x = 0;             /* Where the last of those asked it to be put: the pixels
                                from the left edge of the window. 01-12-2026 */
    int warp_y = 0;             /* The pixels from the upper edge of the window. 01-12-2026 */
};

/**
 * gl_devices_pointer_wish answers what Recoil last asked of the mouse and the keyboard of its
 * window. 01-12-2026
 */
gl_pointer_wish_t gl_devices_pointer_wish();

/**
 * gl_cursor_image_t is a picture Recoil gave SDL to show as the cursor. 01-12-2026
 */
struct gl_cursor_image_t {
    int width = 0;              /* The size of the picture, in pixels. 01-12-2026 */
    int height = 0;
    int hot_x = 0;              /* The pixel of the picture that lies at the mouse's place:
                                its column from the left edge of the picture. 01-12-2026 */
    int hot_y = 0;              /* Its row from the upper edge of the picture. 01-12-2026 */
    std::vector<uint8_t> rgba;  /* Four bytes for every pixel, red first, row by row from the
                                top; the colours are not multiplied by the alpha. 01-12-2026 */
};

/**
 * gl_devices_cursor_wish answers the picture Recoil last asked SDL to show as the cursor.
 * A picture never changes once it was answered, so two answers are the same picture exactly
 * when they are the same pointer. 01-12-2026
 *
 * @return The picture, or nullptr when the cursor is to be the window system's own arrow.
 */
std::shared_ptr<const gl_cursor_image_t> gl_devices_cursor_wish();

/**
 * gl_devices_clipboard_wish answers the text Recoil last asked SDL to put into the clipboard
 * of the window system. 01-12-2026
 *
 * @param text  Where the text is written, in UTF-8; it is left alone while Recoil never
 *              asked.
 *
 * @return How many times Recoil asked so far.
 */
uint32_t gl_devices_clipboard_wish(std::string *text);

#endif
