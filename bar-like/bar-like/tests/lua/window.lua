--- @file window.lua
--- This test uses what the other tests replace or skip: the functions that read the real
--- window, the loop the program itself runs, and a change of the window's size, which the
--- swapchain has to follow. It runs without a match and saves the frame drawn after the
--- swapchain followed. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

--- Checks that the functions that read the real window answer what a hidden window that
--- nobody touches must answer. 02-12-2026
local function check_window()
    local size = vc.window_size(vc.window)
    harness.check(size[1] == 1280 and size[2] == 720, "the window has the size of the config")
    harness.check(not vc.window_should_close(vc.window), "nobody asked the window to close")
end

--- Runs the program's own loop with a script that asks the window to close from the sixth
--- time the loop asks about it, and checks that the loop ran five frames and then ended.
--- 02-12-2026
local function check_loop(game, script)
    local asks = 0
    setmetatable(script, {__index = function(_, name)
        if name ~= "close" then
            return nil
        end
        asks = asks + 1
        return asks > 5
    end})
    local started = vc.time()
    game.run_loop()
    setmetatable(script, nil)
    harness.check(asks == 6,
            "the loop ends when the window is asked to close, after five frames: " .. asks)
    harness.check(vc.time() > started, "time passes while the loop runs")
end

--- Makes the window smaller and runs frames until the swapchain has the new size, which it
--- must reach within 60 frames and without a frame failing. 02-12-2026
local function check_resize(game, width, height)
    vc.set_window_size(vc.window, width, height)
    local size
    for _ = 1, 60 do
        harness.frames(game, 1)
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
    check_window()
    local script = harness.start(game)
    check_loop(game, script)

    check_resize(game, 960, 600)
    check_resize(game, 700, 500)
    harness.frames(game, 2, "test_run/window_resized.ppm")
    return harness.passed()
end
