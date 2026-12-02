--- @file window.lua
--- This test uses what the other tests replace or skip: the real mouse and window functions, the
--- loop the game itself runs, and a change of the window's size, which the swapchain has to
--- follow. It saves the frame drawn after the swapchain followed. 29-11-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

--- Checks that the functions that read the real window answer what a hidden window that nobody
--- touches must answer, and that the cursor mode can be set both ways. 29-11-2026
local function check_devices()
    local pos = vc.mouse_pos(vc.window)
    harness.check(type(pos[1]) == "number" and type(pos[2]) == "number",
            "mouse_pos answers two numbers")
    harness.check(vc.mouse_button(vc.window, vc.GLFW_MOUSE_BUTTON_LEFT) == vc.GLFW_RELEASE,
            "the left button of a hidden window is not held")
    local size = vc.window_size(vc.window)
    harness.check(size[1] == 1280 and size[2] == 720, "the window has the size of the config")
    harness.check(not vc.window_should_close(vc.window), "nobody asked the window to close")
    vc.set_cursor_mode(vc.window, vc.GLFW_CURSOR_DISABLED)
    vc.set_cursor_mode(vc.window, vc.GLFW_CURSOR_NORMAL)
end

--- Runs the game's own loop with a script that holds Escape from the sixth time the loop asks
--- about it, and checks that the loop ran five frames and then ended. 29-11-2026
local function check_loop(game, script)
    local asks = 0
    setmetatable(script.keys, {__index = function(_, key)
        if key ~= vc.GLFW_KEY_ESCAPE then
            return nil
        end
        asks = asks + 1
        return asks > 5
    end})
    local started = vc.time()
    game.run_loop()
    setmetatable(script.keys, nil)
    harness.check(asks == 6, "the loop ends when Escape is held, after five frames")
    harness.check(vc.time() > started, "time passes while the loop runs")
end

--- Makes the window smaller and runs frames until the swapchain has the new size, which it
--- must reach within a second's worth of frames and without a frame failing. 29-11-2026
local function check_resize(game, width, height)
    vc.set_window_size(vc.window, width, height)
    local size
    for _ = 1, 60 do
        harness.frames(game, 1, 0.016)
        size = vc.swapchain_size(vc.swc)
        if size[1] == width and size[2] == height then
            break
        end
    end
    harness.check(size[1] == width and size[2] == height,
            string.format("the swapchain follows the window to %dx%d, got %dx%d", width, height,
                    size[1], size[2]))
end

return function(game)
    check_devices()
    local script = harness.start(game)
    check_loop(game, script)

    check_resize(game, 960, 600)
    check_resize(game, 700, 500)
    harness.frames(game, 2, 0.016, "test_run/window_resized.ppm")
    return harness.passed()
end
