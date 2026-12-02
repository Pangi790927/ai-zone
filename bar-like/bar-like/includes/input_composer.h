#ifndef INPUT_COMPOSER_H
#define INPUT_COMPOSER_H

#include "bar_like_composer.h"

/**
 * input_use_script makes the devices of this run the ones of a script, for good: the real
 * keyboard and mouse are not listened to, and nothing moves, holds or hides the real mouse,
 * shapes the real cursor or reads or writes the real clipboard; what would have been done to
 * them is kept instead, for a test to read. The program calls it before a test starts.
 * 01-12-2026
 */
void input_use_script();

/**
 * input_is_scripted answers whether the devices of this run are the ones of a script.
 * 01-12-2026
 */
bool input_is_scripted();

/**
 * input_register_meta gives Lua the window input that the composer of utils does not give: the
 * mouse, the cursor mode, the size of the window and whether it was asked to close; the
 * keyboard and the mouse of a script; and the passing of the input to RecoilEngine.
 * 01-12-2026
 *
 * | Lua function                     | What it answers or does                                 |
 * |----------------------------------|---------------------------------------------------------|
 * | vc.mouse_pos(window)             | It answers {x, y}, the cursor's place in the window,    |
 * |                                  | counted from its top left corner. While the cursor is   |
 * |                                  | disabled the place is not bound to the window's size.   |
 * | vc.mouse_button(window, button)  | It answers vc.GLFW_PRESS or vc.GLFW_RELEASE for a       |
 * |                                  | button such as vc.GLFW_MOUSE_BUTTON_LEFT.               |
 * | vc.set_cursor_mode(window, mode) | It sets the cursor to a mode such as                    |
 * |                                  | vc.GLFW_CURSOR_NORMAL or vc.GLFW_CURSOR_DISABLED. In a  |
 * |                                  | run whose devices are scripted it does nothing.         |
 * | vc.window_size(window)           | It answers {width, height}, the size of the window in   |
 * |                                  | the units vc.mouse_pos counts in.                       |
 * | vc.set_window_size(window, w, h) | It asks for the window to become w wide and h tall.     |
 * | vc.window_should_close(window)   | It answers whether the window was asked to close.       |
 * | vc.input_is_scripted()           | It answers whether the devices of this run are the ones |
 * |                                  | of a script.                                            |
 * | vc.input_script_key(key, down)   | The scripted key, such as vc.GLFW_KEY_W, goes down or   |
 * |                                  | up.                                                     |
 * | vc.input_script_text(text)       | The scripted keyboard types a text of UTF-8.            |
 * | vc.input_script_mouse(x, y)      | The scripted mouse is at a place of the window.         |
 * | vc.input_script_button(button,   | The scripted button, such as                            |
 * |                        down)     | vc.GLFW_MOUSE_BUTTON_LEFT, goes down or up.             |
 * | vc.input_script_wheel(right, up) | The scripted wheel turns by notches.                    |
 * | vc.input_script_focus(focused)   | The window gains or loses the scripted keyboard.        |
 * | vc.input_script_inside(inside)   | The scripted mouse enters or leaves the window.         |
 * | vc.input_script_clipboard(text)  | Another program puts a text into the clipboard of a     |
 * |                                  | scripted run; Recoil learns of it when the window next  |
 * |                                  | gains the keyboard.                                     |
 * | vc.input_to_recoil(window)       | It hands RecoilEngine everything the keyboard, the      |
 * |                                  | mouse and the window did since the last call, real or   |
 * |                                  | scripted, for Recoil to take in at its next step. The   |
 * |                                  | first call starts listening to the real devices.        |
 * | vc.input_serve_recoil(window)    | It does to the window what Recoil last asked its window |
 * |                                  | system for: it moves, holds or confines the mouse,      |
 * |                                  | shows, hides or shapes the cursor and writes the        |
 * |                                  | clipboard. In a run whose devices are scripted it only  |
 * |                                  | keeps what it would have done.                          |
 * | vc.input_window_served()         | It answers what was last done to the window for Recoil, |
 * |                                  | as 13 numbers: whether the cursor is shown, whether the |
 * |                                  | mouse is held for relative motion, whether it is        |
 * |                                  | confined, whether text is wanted, how many times the    |
 * |                                  | mouse was put somewhere and the x and y of the last     |
 * |                                  | time, how many times the cursor got another picture,    |
 * |                                  | the width and height of that picture and the x and y of |
 * |                                  | its hot spot, all 0 for the window system's own arrow,  |
 * |                                  | and how many times the clipboard was written.           |
 * | vc.input_clipboard_served()      | It answers the text Recoil last put into the clipboard. |
 * | vc.input_save_cursor(path)       | It writes the picture the cursor was last given to a    |
 * |                                  | PPM file, laid over grey, and answers whether there was |
 * |                                  | a picture and the file was written.                     |
 *
 * @param vs  The state the functions are registered in.
 *
 * @return 0 on success and a negative value when the registration failed.
 */
int input_register_meta(vc::virt_state_t *vs);

#endif
