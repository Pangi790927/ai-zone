/**
 * @file recoil_input.cpp
 * This file is the part of the bridge through which the keyboard, the mouse and the window of
 * bar-like reach RecoilEngine. Recoil takes its input from SDL, and the OpenGL layer of
 * bar-like stands in for SDL, so what a device did is handed to that stand-in, which keeps
 * the state Recoil asks SDL for and gives Recoil the events at its next step. What Recoil
 * asked SDL to do with the mouse, the cursor and the clipboard is read back from the
 * stand-in. The file also chooses who shows the cursor and reads the player's selection. It
 * is compiled as a file of RecoilEngine is. 01-12-2026
 */

#include "bar_like_map.h"
#include "gl_layer.h"
#include "gl_layer/gl_devices.h"

#include <algorithm>
#include <cmath>

#include "Game/Game.h"
#include "Game/SelectedUnitsHandler.h"
#include "Game/UI/MouseHandler.h"
#include "System/Config/ConfigHandler.h"

int recoil_input(const recoil_input_t& event) {
    switch (event.kind) {
        case RECOIL_INPUT_KEY:
            gl_devices_key(event.key, event.on, event.repeat);
            break;
        case RECOIL_INPUT_KEY_SYMBOL:
            gl_devices_key_symbol(event.key, event.symbol);
            break;
        case RECOIL_INPUT_TEXT:
            gl_devices_text(event.text.c_str());
            break;
        case RECOIL_INPUT_MOUSE_AT:
            gl_devices_mouse_at((int)std::floor(event.x), (int)std::floor(event.y));
            break;
        case RECOIL_INPUT_BUTTON:
            gl_devices_button(event.button, event.on);
            break;
        case RECOIL_INPUT_WHEEL:
            gl_devices_wheel(event.x, event.y);
            break;
        case RECOIL_INPUT_FOCUS:
            gl_devices_focus(event.on);
            break;
        case RECOIL_INPUT_MOUSE_INSIDE:
            gl_devices_mouse_inside(event.on);
            break;
        case RECOIL_INPUT_CLIPBOARD:
            gl_devices_clipboard(event.text.c_str());
            break;
    }
    return 0;
}

void recoil_window_asks(recoil_window_asks_t* asks) {
    const gl_pointer_wish_t pointer = gl_devices_pointer_wish();
    asks->cursor_shown = pointer.shown;
    asks->relative = pointer.relative;
    asks->confined = pointer.confined;
    asks->text_input = pointer.text_input;
    asks->warps = pointer.warps;
    asks->warp_x = pointer.warp_x;
    asks->warp_y = pointer.warp_y;

    const std::shared_ptr<const gl_cursor_image_t> image = gl_devices_cursor_wish();
    /* The pixels are handed on as they are kept: the pointer shares the picture. 01-12-2026 */
    asks->cursor_rgba = image
            ? std::shared_ptr<const std::vector<uint8_t>>(image, &image->rgba) : nullptr;
    asks->cursor_width = image ? image->width : 0;
    asks->cursor_height = image ? image->height : 0;
    asks->cursor_hot_x = image ? image->hot_x : 0;
    asks->cursor_hot_y = image ? image->hot_y : 0;

    asks->clipboard_puts = gl_devices_clipboard_wish(&asks->clipboard);
}

int recoil_use_window_cursor(bool wanted) {
    if (mouse == nullptr || configHandler == nullptr)
        return -1;
    configHandler->SetString("HardwareCursor", wanted ? "1" : "0", true);
    mouse->ToggleHwCursor(wanted);
    return 0;
}

void recoil_read_selection(std::vector<int>* ids) {
    ids->clear();
    if (game == nullptr || !game->IsDoneLoading())
        return;
    ids->assign(selectedUnitsHandler.selectedUnits.begin(),
            selectedUnitsHandler.selectedUnits.end());
    std::sort(ids->begin(), ids->end());
}
