--- @file blend.lua
--- This test checks the state a draw of old-style OpenGL depends on, through the OpenGL layer
--- of bar-like and without a match: blending by alpha, the scissor box, and the depth test with
--- the clearing of the depth. It reads the saved frames. Places are named as OpenGL names them,
--- by column and by row counted from the bottom. 01-12-2026

local harness = require("tests.harness")

--- A red square of half opacity lies over the right half of a blue one. Both are drawn by
--- OpenGL into the picture of its window, which keeps the numbers OpenGL wrote, so the two mix
--- as OpenGL mixes them: half of 255 red and half of 255 blue, which is 128 of each to within
--- rounding. The scene of bar-like is in that picture too, as the numbers a screen shows, so
--- where the red square lies over it the mix is OpenGL's as well: half of 255 red and half of
--- what the scene has there. That is checked along two rows of the square, which cross what
--- lies beyond the ground, the ground and lines of its grid. 02-12-2026
local function check_blend(game, plain)
    local picture = harness.gl_scene(game, "blend")
    harness.gl_pixel_is(picture, 150, 500, {0, 0, 255}, "the blue square alone")
    harness.gl_pixel_is(picture, 250, 500, {128, 0, 128}, "red of half opacity over blue")
    harness.gl_pixel_same(picture, plain, 450, 500, "right of the two squares")
    for _, y in ipairs({590, 470}) do
        for x = 305, 395, 3 do
            local pr, pg, pb = harness.gl_pixel(plain, x, y)
            harness.gl_pixel_is(picture, x, y, {(255 + pr) / 2, pg / 2, pb / 2},
                    "red of half opacity over the scene of bar-like")
        end
    end
end

--- Of the square from (450, 350) to (650, 550), the scissor box shows the part from (500, 400)
--- to (550, 450). 01-12-2026
local function check_scissor(game, plain)
    local picture = harness.gl_scene(game, "scissor")
    local color = {51, 102, 153}
    for _, at in ipairs({{525, 425}, {501, 401}, {548, 448}}) do
        harness.gl_pixel_is(picture, at[1], at[2], color, "inside the scissor box")
    end
    for _, at in ipairs({{470, 370}, {560, 425}, {525, 460}, {490, 425}, {525, 390}}) do
        harness.gl_pixel_same(picture, plain, at[1], at[2], "inside the square, outside the box")
    end
end

--- The green square is nearer than the blue one that is drawn after it, and the yellow
--- rectangle drawn before both, nearer still, was followed by a clearing of the depth.
--- 01-12-2026
local function check_depth(game)
    local picture = harness.gl_scene(game, "depth")
    harness.gl_pixel_is(picture, 725, 450, {0, 255, 0}, "the near square alone")
    harness.gl_pixel_is(picture, 775, 450, {0, 255, 0}, "the near square over the far one")
    harness.gl_pixel_is(picture, 825, 450, {0, 0, 255}, "the far square alone")
    harness.gl_pixel_is(picture, 775, 510, {255, 255, 0}, "the rectangle before the clearing")
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_blend(game, plain)
    check_scissor(game, plain)
    check_depth(game)
    return harness.passed()
end
