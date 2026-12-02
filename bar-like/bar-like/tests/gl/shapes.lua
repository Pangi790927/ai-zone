--- @file shapes.lua
--- This test draws plain shapes with the old style of OpenGL, through the OpenGL layer of
--- bar-like and without a match, and reads the saved frames to check that each shape appears
--- at the pixels OpenGL puts it at, over the game's own picture: a triangle, a square given as
--- a quad, a rectangle, a line loop, stippled lines, and squares that culling keeps or leaves
--- out. Places are named as OpenGL names them, by column and by row counted from the bottom.
--- 01-12-2026

local harness = require("tests.harness")

local RED, GREEN, BLUE = {255, 0, 0}, {0, 255, 0}, {0, 0, 255}
local WHITE, ORANGE = {255, 255, 255}, {255, 128, 0}

--- The red triangle has its right angle at (100, 100) and legs of 200 pixels. 01-12-2026
local function check_triangle(game, plain)
    local picture = harness.gl_scene(game, "triangle")
    for _, at in ipairs({{150, 150}, {110, 110}, {280, 110}, {110, 280}}) do
        harness.gl_pixel_is(picture, at[1], at[2], RED, "inside the triangle")
    end
    harness.gl_pixel_same(picture, plain, 250, 250, "beyond the long side of the triangle")
    harness.gl_pixel_same(picture, plain, 90, 150, "left of the triangle")
    harness.check(game.render.gl_items == 1, "the triangle is one replayed item")
end

--- The green square reaches from (400, 100) to (600, 300), the blue rectangle from (650, 100)
--- to (700, 300). 01-12-2026
local function check_quads(game, plain)
    local picture = harness.gl_scene(game, "quads")
    for _, at in ipairs({{500, 200}, {410, 290}, {590, 110}, {410, 110}, {590, 290}}) do
        harness.gl_pixel_is(picture, at[1], at[2], GREEN, "inside the square")
    end
    harness.gl_pixel_is(picture, 675, 200, BLUE, "inside the rectangle")
    harness.gl_pixel_same(picture, plain, 625, 200, "between the square and the rectangle")
    harness.gl_pixel_same(picture, plain, 500, 320, "above the square")
end

--- The white loop runs around the square from (1000, 500) to (1100, 600). 01-12-2026
local function check_line_loop(game, plain)
    local picture = harness.gl_scene(game, "line_loop")
    harness.gl_pixel_is(picture, 1050, 500, WHITE, "on the lower side of the loop")
    harness.gl_pixel_is(picture, 1100, 550, WHITE, "on the right side of the loop")
    harness.gl_pixel_is(picture, 1050, 600, WHITE, "on the upper side of the loop")
    harness.gl_pixel_is(picture, 1000, 550, WHITE, "on the side that closes the loop")
    harness.gl_pixel_same(picture, plain, 1050, 550, "inside the loop")
end

--- The white line draws 8 pixels and leaves 8 out from x = 100 on; the yellow one leaves 4
--- out and draws 4; the cyan strip of two lines of 12 pixels draws 8, leaves 8 out and
--- draws 8, across the place where its lines meet. 01-12-2026
local function check_stipple(game, plain)
    local picture = harness.gl_scene(game, "stipple")
    for _, x in ipairs({103, 119, 135, 407}) do
        harness.gl_pixel_is(picture, x, 300, WHITE, "in a dash of the white line")
        harness.gl_pixel_same(picture, plain, x + 8, 300, "in a gap of the white line")
    end
    for _, x in ipairs({105, 113, 401}) do
        harness.gl_pixel_is(picture, x, 340, {255, 255, 0}, "in a dash of the yellow line")
        harness.gl_pixel_same(picture, plain, x - 4, 340, "in a gap of the yellow line")
    end
    harness.gl_pixel_is(picture, 104, 380, {0, 255, 255}, "in the first dash of the strip")
    harness.gl_pixel_same(picture, plain, 110, 380, "in the gap, on the strip's first line")
    harness.gl_pixel_same(picture, plain, 114, 380, "in the gap, on the strip's second line")
    harness.gl_pixel_is(picture, 120, 380, {0, 255, 255}, "in the second dash of the strip")
end

--- Of the three orange squares at x = 900, the middle one is a back face. 01-12-2026
local function check_cull(game, plain)
    local picture = harness.gl_scene(game, "cull")
    harness.gl_pixel_is(picture, 925, 425, ORANGE, "the face that turns counter-clockwise")
    harness.gl_pixel_same(picture, plain, 925, 485, "the back face")
    harness.gl_pixel_is(picture, 925, 545, ORANGE, "the face of the declared front")
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    harness.check(game.render.gl_items == 0, "an empty scene replays no item")
    check_triangle(game, plain)
    check_quads(game, plain)
    check_line_loop(game, plain)
    check_stipple(game, plain)
    check_cull(game, plain)
    return harness.passed()
end
