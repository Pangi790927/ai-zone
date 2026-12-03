--- @file harness.lua
--- This module is what a test uses to drive the program: it replaces the keyboard and the
--- mouse with a script, runs frames, reads the pixels of a saved frame, and keeps count of
--- the checks that failed. 02-12-2026

local vc = require("virt_composer")

local harness = {}

--- The checks that failed so far. 29-11-2026
local failures = 0

--- start replaces the keyboard and the mouse with a script in which nothing is held and the
--- cursor is at the window's top left corner. 02-12-2026
--- @param game  The game, as a test receives it.
--- @return The script: `keys` and `buttons` take true for what is held, `mouse` is {x, y};
---         scripts/input.lua tells what else a script may hold.
function harness.start(game)
    game.input.script = {keys = {}, buttons = {}, mouse = {0, 0}}
    return game.input.script
end

--- frames runs frames of the program. 02-12-2026
--- @param game       The game, as a test receives it.
--- @param count      How many frames to run.
--- @param shot_path  When given, the last frame is saved to this path as a PPM picture.
function harness.frames(game, count, shot_path)
    for i = 1, count do
        game.frame(i == count and shot_path or nil)
    end
end

--- frames_until runs frames until a condition holds, at most a number of them. 02-12-2026
--- @param game       The game, as a test receives it.
--- @param most       The most frames that are run.
--- @param condition  A function that answers whether the wait is over; it is asked before
---                   every frame and once after the last.
--- @return True when the condition came to hold.
function harness.frames_until(game, most, condition)
    for _ = 1, most do
        if condition() then
            return true
        end
        harness.frames(game, 1)
    end
    return condition()
end

--- look_from_near puts the camera of a test without a match 12 world units above the ground
--- near the corner of the world where x and z are least, 32 from the edge to its left and
--- 50 from the edge ahead of it, looking at that edge and a little down. The ground has no
--- edges, so the lower two thirds of the window show ground from near, most of it beyond
--- the rectangle RecoilEngine would play on, and the upper third shows what lies above the
--- farthest ground that is drawn. 02-12-2026
--- @param game  The game, as a test receives it.
function harness.look_from_near(game)
    local world = game.world
    local cam = world.camera()
    cam.x, cam.z = 32, 50
    cam.y = world.ground():height(cam.x, cam.z) + 12
    cam.yaw, cam.pitch = 0, -0.25
end

--- How many rows above and below a pixel must show what the pixel shows, ground or none,
--- for ground_at to tell what the pixel shows. 02-12-2026
local SURE_ROWS = 4

--- ground_at answers what a pixel of the window shows of the ground, as the camera of the
--- world tells it: the place of the ground that is drawn there, false where no ground is
--- drawn, and nil where the pixel lies within a few rows of where the ground ends against
--- what lies above it, so that a row more or less would decide. 02-12-2026
--- @param px, py  The column of the pixel, and its row counted from the top.
--- @return A table with the `x` and the `z` of the place, false, or nil.
function harness.ground_at(game, px, py)
    local width, height = game.input.window_size()
    local cam, ground = game.world.camera(), game.world.ground()
    local at = cam:ground_point(px + 0.5, py + 0.5, width, height, ground)
    for _, row in ipairs({py - SURE_ROWS, py + SURE_ROWS}) do
        local other = cam:ground_point(px + 0.5, row + 0.5, width, height, ground)
        if (other[3] ~= 0) ~= (at[3] ~= 0) then
            return nil
        end
    end
    return at[3] ~= 0 and {x = at[1], z = at[2]}
end

--- click presses and releases a mouse button at one place of the window. 29-11-2026
--- @param game    The game, as a test receives it.
--- @param button  A button constant, such as vc.GLFW_MOUSE_BUTTON_LEFT.
--- @param x, y    The place, counted from the window's top left corner.
function harness.click(game, button, x, y)
    local script = game.input.script
    script.mouse = {x, y}
    script.buttons[button] = true
    harness.frames(game, 1)
    script.buttons[button] = nil
    harness.frames(game, 1)
end

--- drag holds a mouse button from one place of the window to another. 29-11-2026
--- @param game       The game, as a test receives it.
--- @param button     A button constant, such as vc.GLFW_MOUSE_BUTTON_LEFT.
--- @param x0, y0     Where the button goes down.
--- @param x1, y1     Where it is released.
--- @param shot_path  When given, the frame before the release is saved to this path.
function harness.drag(game, button, x0, y0, x1, y1, shot_path)
    local script = game.input.script
    script.mouse = {x0, y0}
    script.buttons[button] = true
    harness.frames(game, 1)
    script.mouse = {x1, y1}
    harness.frames(game, 2, shot_path)
    script.buttons[button] = nil
    harness.frames(game, 1)
end

--- check counts a failure and prints what failed when the condition does not hold. 29-11-2026
--- @param condition  What must hold.
--- @param what       The words printed when it does not.
function harness.check(condition, what)
    if not condition then
        failures = failures + 1
        print("CHECK FAILED: " .. what)
    end
end

--- read_ppm reads a picture that a frame was saved to. 01-12-2026
--- @param path  The PPM file.
--- @return The picture: a table with `width`, `height`, and the function `pixel(x, y)`, which
---         answers the red, green and blue, each from 0 to 255, of the pixel x columns from
---         the left edge and y rows from the top edge.
function harness.read_ppm(path)
    local loaded = vc.load_ppm(path)
    local width, height, data = loaded[1], loaded[2], loaded[3]
    return {
        width = width,
        height = height,
        pixel = function(x, y)
            local at = (y * width + x) * 3 + 1
            return data:byte(at, at + 2)
        end,
    }
end

--- gl_scene draws one of the test scenes of the OpenGL layer, runs one frame, which shows
--- OpenGL's window with the scene of bar-like in it and the test scene drawn over that, and
--- saves and reads that frame. The program must have the layer. 02-12-2026
--- @param game  The game, as a test receives it.
--- @param name  The name of the scene, such as "triangle".
--- @return The picture of the frame, as read_ppm answers it.
function harness.gl_scene(game, name)
    local width, height = game.input.window_size()
    harness.check(vc.gl_test_scene(name, width, height),
            "the OpenGL layer draws the scene " .. name)
    local path = "test_run/gl_" .. name .. ".ppm"
    harness.frames(game, 1, path)
    return harness.read_ppm(path)
end

--- gl_pixel answers the colour of a pixel of a picture, named as OpenGL names it: by its
--- column and by its row counted from the bottom edge. 01-12-2026
function harness.gl_pixel(picture, x, y)
    return picture.pixel(x, picture.height - 1 - y)
end

--- gl_pixel_is checks that a pixel, named as OpenGL names it, has a colour, give or take 2 in
--- each channel. 01-12-2026
--- @param picture  The picture, as read_ppm answers it.
--- @param x, y     The column, and the row counted from the bottom edge.
--- @param color    The colour as {red, green, blue}, each from 0 to 255.
--- @param what     The words printed when the pixel has another colour.
function harness.gl_pixel_is(picture, x, y, color, what)
    local r, g, b = harness.gl_pixel(picture, x, y)
    local same = math.abs(r - color[1]) <= 2 and math.abs(g - color[2]) <= 2
            and math.abs(b - color[3]) <= 2
    harness.check(same, string.format("%s: the pixel %d, %d is %d %d %d, want %d %d %d", what, x,
            y, r, g, b, color[1], color[2], color[3]))
end

--- gl_pixel_same checks that a pixel, named as OpenGL names it, is the same in two pictures.
--- A test uses it to show that a test scene left a place of the scene of bar-like alone.
--- 02-12-2026
function harness.gl_pixel_same(picture, other, x, y, what)
    local r, g, b = harness.gl_pixel(picture, x, y)
    local r2, g2, b2 = harness.gl_pixel(other, x, y)
    harness.check(r == r2 and g == g2 and b == b2, string.format(
            "%s: the pixel %d, %d is %d %d %d, and %d %d %d without the scene", what, x, y, r, g,
            b, r2, g2, b2))
end

--- passed answers whether every check so far held. 29-11-2026
function harness.passed()
    return failures == 0
end

return harness
