--- @file input.lua
--- This module answers what the keyboard, the mouse and the window are doing. Every other script
--- asks it instead of asking the window, so that a test can replace the real devices with a
--- script of its own. 29-11-2026

local vc = require("virt_composer")

local input = {}

--- When this is a table, it replaces the keyboard and the mouse: `keys` and `buttons` hold true
--- for what is held down, and `mouse` holds the cursor as {x, y}. A world with an interface of
--- its own also reads these of it: `text`, a text the keyboard types, and `wheel`, the
--- notches the wheel turns away from the player, both of which are taken out once they are
--- handed on; `focused` and `inside`, which are false while the window is without the
--- keyboard or the mouse is not over it; and `close`, which is true once the window was asked
--- to close. A test sets it; the game leaves it nil. 01-12-2026
input.script = nil

--- The state each key had when key_pressed last asked about it, and the same for the mouse
--- buttons and mouse_pressed. 29-11-2026
local was_down = {}
local button_was_down = {}

--- poll takes in the events the window received since the last call. It is called once at the
--- start of every frame. 29-11-2026
function input.poll()
    vc.glfw_pool_events()
end

--- key_down answers whether a key is held down. 29-11-2026
--- @param key  A key constant, such as vc.GLFW_KEY_W.
--- @return true while the key is held.
function input.key_down(key)
    if input.script then
        return input.script.keys[key] == true
    end
    return vc.get_key(vc.window, key) == vc.GLFW_PRESS
end

--- key_pressed answers whether a key went down since the last time it was asked about. It is
--- meant to be asked once per frame for a key. 29-11-2026
--- @param key  A key constant, such as vc.GLFW_KEY_E.
--- @return true on the first call after the key went down, false until it is released and
---         pressed again.
function input.key_pressed(key)
    local down = input.key_down(key)
    local pressed = down and not was_down[key]
    was_down[key] = down
    return pressed
end

--- mouse_pos answers where the cursor is in the window. 29-11-2026
--- @return x, y  The place of the cursor, counted from the window's top left corner.
function input.mouse_pos()
    if input.script then
        return input.script.mouse[1], input.script.mouse[2]
    end
    local pos = vc.mouse_pos(vc.window)
    return pos[1], pos[2]
end

--- mouse_down answers whether a mouse button is held down. 29-11-2026
--- @param button  A button constant, such as vc.GLFW_MOUSE_BUTTON_LEFT.
--- @return true while the button is held.
function input.mouse_down(button)
    if input.script then
        return input.script.buttons[button] == true
    end
    return vc.mouse_button(vc.window, button) == vc.GLFW_PRESS
end

--- mouse_pressed answers whether a mouse button went down since the last time it was asked
--- about. It is meant to be asked once per frame for a button. 29-11-2026
--- @param button  A button constant, such as vc.GLFW_MOUSE_BUTTON_RIGHT.
--- @return true on the first call after the button went down, false until it is released and
---         pressed again.
function input.mouse_pressed(button)
    local down = input.mouse_down(button)
    local pressed = down and not button_was_down[button]
    button_was_down[button] = down
    return pressed
end

--- set_cursor_locked hides the cursor and frees it from the window's edges, or gives it back.
--- A test's script has no cursor, so nothing happens then. 29-11-2026
--- @param locked  True to lock the cursor, false to give it back.
function input.set_cursor_locked(locked)
    if input.script then
        return
    end
    vc.set_cursor_mode(vc.window, locked and vc.GLFW_CURSOR_DISABLED or vc.GLFW_CURSOR_NORMAL)
end

--- The keys that change what another key means. A script that presses one of them together
--- with another key presses it first and lets it go last. 01-12-2026
local MODIFIER_KEYS = {
    [vc.GLFW_KEY_LEFT_SHIFT] = true, [vc.GLFW_KEY_RIGHT_SHIFT] = true,
    [vc.GLFW_KEY_LEFT_CONTROL] = true, [vc.GLFW_KEY_RIGHT_CONTROL] = true,
    [vc.GLFW_KEY_LEFT_ALT] = true, [vc.GLFW_KEY_RIGHT_ALT] = true,
    [vc.GLFW_KEY_LEFT_SUPER] = true, [vc.GLFW_KEY_RIGHT_SUPER] = true,
}

--- The script as it stood when its changes were last told to the window: what was held, where
--- the mouse was, and how the window stood. 01-12-2026
local told = {keys = {}, buttons = {}, mouse = nil, focused = false, inside = false}

--- Answers, in rising order, the names that are true in one table and not in another.
--- 01-12-2026
local function only_in(held, other)
    local names = {}
    for name, down in pairs(held) do
        if down == true and other[name] ~= true then
            names[#names + 1] = name
        end
    end
    table.sort(names)
    return names
end

--- Tells the window which keys of the script went down and up since the last telling. Of
--- the keys that go down the modifiers go first, and of the ones that go up they go last.
--- 01-12-2026
local function tell_keys(keys)
    local pressed, released = only_in(keys, told.keys), only_in(told.keys, keys)
    for _, first in ipairs({true, false}) do
        for _, key in ipairs(pressed) do
            if (MODIFIER_KEYS[key] == true) == first then
                vc.input_script_key(key, true)
                told.keys[key] = true
            end
        end
    end
    for _, last in ipairs({false, true}) do
        for _, key in ipairs(released) do
            if (MODIFIER_KEYS[key] == true) == last then
                vc.input_script_key(key, false)
                told.keys[key] = nil
            end
        end
    end
end

--- Tells the window where the mouse of the script is and which of its buttons went down and
--- up since the last telling. The mouse is at its new place before a button changes.
--- 01-12-2026
local function tell_mouse(script)
    local x, y = script.mouse[1], script.mouse[2]
    if not told.mouse or told.mouse[1] ~= x or told.mouse[2] ~= y then
        vc.input_script_mouse(x, y)
        told.mouse = {x, y}
    end
    for _, button in ipairs(only_in(script.buttons, told.buttons)) do
        vc.input_script_button(button, true)
        told.buttons[button] = true
    end
    for _, button in ipairs(only_in(told.buttons, script.buttons)) do
        vc.input_script_button(button, false)
        told.buttons[button] = nil
    end
end

--- Tells the window everything the script changed since the last telling, as its devices
--- would: first how the window stands, then the mouse, the keys, the typed text and the
--- wheel. 01-12-2026
local function tell_script(script)
    local focused, inside = script.focused ~= false, script.inside ~= false
    if focused ~= told.focused then
        vc.input_script_focus(focused)
        told.focused = focused
    end
    if inside ~= told.inside then
        vc.input_script_inside(inside)
        told.inside = inside
    end
    if inside then
        tell_mouse(script)
    end
    tell_keys(script.keys)
    if script.text then
        vc.input_script_text(script.text)
        script.text = nil
    end
    if script.wheel then
        vc.input_script_wheel(0, script.wheel)
        script.wheel = nil
    end
end

--- give_recoil hands RecoilEngine everything the keyboard, the mouse and the window did since
--- the last call, the real ones or the ones of a test's script, the way Recoil's own window
--- system would. Recoil takes it in at its next step. 01-12-2026
function input.give_recoil()
    if input.script then
        tell_script(input.script)
    end
    vc.input_to_recoil(vc.window)
end

--- The names of the numbers vc.input_window_served answers, in their order. 01-12-2026
local SERVED_NAMES = {"cursor_shown", "relative", "confined", "text_input", "warps", "warp_x",
        "warp_y", "cursor_changes", "cursor_width", "cursor_height", "cursor_hot_x",
        "cursor_hot_y", "clipboard_puts"}

--- window_served answers what was last done to the window for RecoilEngine. 01-12-2026
--- @return A table: `cursor_shown`, `relative`, `confined` and `text_input` are 1 or 0 for
---         a cursor that is seen, a mouse that is held for relative motion, a mouse that is
---         kept inside the window and typed text being wanted; `warps` counts the times
---         the mouse was put somewhere, and `warp_x` and `warp_y` are the place of the last
---         time; `cursor_changes` counts the times the cursor got another picture, and
---         `cursor_width`, `cursor_height`, `cursor_hot_x` and `cursor_hot_y` describe that
---         picture, all 0 for the window system's own arrow; `clipboard_puts` counts the
---         times the clipboard was written, and `clipboard` is the text last put there.
function input.window_served()
    local served = {clipboard = vc.input_clipboard_served()}
    for at, value in ipairs(vc.input_window_served()) do
        served[SERVED_NAMES[at]] = value
    end
    return served
end

--- serve_recoil does to the window what RecoilEngine asked its window system for since the
--- last call: it puts the mouse somewhere, holds it or keeps it inside the window, shows,
--- hides or shapes the cursor, and writes the clipboard. A test's script has no real mouse:
--- its mouse is put where Recoil asked, and the rest is only kept for window_served to
--- answer. 01-12-2026
function input.serve_recoil()
    local warps = input.script and input.window_served().warps
    vc.input_serve_recoil(vc.window)
    if input.script then
        local served = input.window_served()
        if served.warps ~= warps then
            input.script.mouse = {served.warp_x, served.warp_y}
        end
    end
end

--- window_size answers the size of the window, in the units mouse_pos counts in. 29-11-2026
--- @return width, height
function input.window_size()
    local size = vc.window_size(vc.window)
    return size[1], size[2]
end

--- window_closed answers whether the window was asked to close. 01-12-2026
function input.window_closed()
    if input.script then
        return input.script.close == true
    end
    return vc.window_should_close(vc.window)
end

--- should_close answers whether the player asked to leave, by closing the window or by pressing
--- Escape. 01-12-2026
function input.should_close()
    return input.window_closed() or input.key_down(vc.GLFW_KEY_ESCAPE)
end

return input
