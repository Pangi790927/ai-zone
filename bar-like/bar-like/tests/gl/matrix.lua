--- @file matrix.lua
--- This test checks the matrix stack and the display lists of old-style OpenGL, through the
--- OpenGL layer of bar-like and without a match. It reads the saved frames to check that
--- shapes land at the pixels the matrices put them at, that a pop restores the matrix, and
--- that a list draws again wherever it is called, also from another list. Places are named
--- as OpenGL names them, by column and by row counted from the bottom. 01-12-2026

local harness = require("tests.harness")

local YELLOW, CYAN, MAGENTA = {255, 255, 0}, {0, 255, 255}, {255, 0, 255}
local WHITE, ORANGE = {255, 255, 255}, {255, 128, 0}

local function check_matrix(game, plain)
    local picture = harness.gl_scene(game, "matrix")
    --- A translation to (600, 400) and a scale of 2 by 3 put a square of 50 on the rectangle
    --- from (600, 400) to (700, 550). 01-12-2026
    for _, at in ipairs({{650, 475}, {605, 405}, {695, 545}}) do
        harness.gl_pixel_is(picture, at[1], at[2], YELLOW, "the scaled square")
    end
    harness.gl_pixel_same(picture, plain, 705, 475, "right of the scaled square")
    harness.gl_pixel_same(picture, plain, 650, 555, "above the scaled square")
    --- Inside a push, 100 more to the right, counted before the scale. 01-12-2026
    harness.gl_pixel_is(picture, 810, 415, CYAN, "the square inside the push")
    harness.gl_pixel_same(picture, plain, 810, 435, "above the square inside the push")
    --- After the pop the 100 are gone: the square given at (0, 60) is at (600, 580), and not
    --- at (800, 580). 01-12-2026
    harness.gl_pixel_is(picture, 610, 595, MAGENTA, "the square after the pop")
    harness.gl_pixel_same(picture, plain, 810, 595, "where the square would be without the pop")
    --- A bar of 100 by 20, turned a quarter turn around (1000, 400), stands left of it.
    --- 01-12-2026
    harness.gl_pixel_is(picture, 990, 450, WHITE, "the turned bar")
    harness.gl_pixel_is(picture, 982, 498, WHITE, "the far end of the turned bar")
    harness.gl_pixel_same(picture, plain, 1010, 450, "where the bar lay before the turn")
end

local function check_list(game, plain)
    local picture = harness.gl_scene(game, "list")
    harness.gl_pixel_is(picture, 120, 660, ORANGE, "the list called at 100")
    harness.gl_pixel_is(picture, 220, 660, ORANGE, "the list called again at 200")
    harness.gl_pixel_is(picture, 320, 660, CYAN, "the list called from another list")
    harness.gl_pixel_same(picture, plain, 170, 660, "between two calls of the list")
    harness.gl_pixel_same(picture, plain, 20, 20, "where making the list would have drawn")
    harness.check(game.render.gl_items == 3, "three calls of the list are three items")
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_matrix(game, plain)
    check_list(game, plain)
    return harness.passed()
end
