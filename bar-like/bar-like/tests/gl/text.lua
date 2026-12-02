--- @file text.lua
--- This test draws glyphs the way RecoilEngine's font renderer draws text, through the OpenGL
--- layer of bar-like and without a match: an atlas of one byte for a texel, the renderer's two
--- shaders, corners and indices streamed into buffers, and blending by the alpha the atlas
--- gives. It reads the saved frame texel by texel. Places are named as OpenGL names them, by
--- column and by row counted from the bottom. 01-12-2026

local harness = require("tests.harness")

local YELLOW, CYAN = {255, 255, 0}, {0, 255, 255}

--- Answers whether the texel in a column and a row of the atlas belongs to the L, whose first
--- column and first row are filled. 01-12-2026
local function in_l(column, row)
    return column == 0 or row == 0
end

--- The glyph at (100, 100) shows the L in yellow, 20 pixels to a texel, and the scene of
--- bar-like elsewhere; the glyph at (300, 100), drawn after the atlas was given anew, shows
--- everything but the L in cyan. 01-12-2026
local function check_glyphs(game, plain)
    local picture = harness.gl_scene(game, "program_text")
    for row = 0, 3 do
        for column = 0, 3 do
            local x, y = 110 + 20 * column, 110 + 20 * row
            local what = string.format("the texel %d, %d of the ", column, row)
            if in_l(column, row) then
                harness.gl_pixel_is(picture, x, y, YELLOW, what .. "first glyph")
                harness.gl_pixel_same(picture, plain, x + 200, y, what .. "second glyph")
            else
                harness.gl_pixel_same(picture, plain, x, y, what .. "first glyph")
                harness.gl_pixel_is(picture, x + 200, y, CYAN, what .. "second glyph")
            end
        end
    end
    harness.gl_pixel_same(picture, plain, 90, 110, "left of the first glyph")
    harness.gl_pixel_same(picture, plain, 190, 110, "right of the first glyph")
    harness.check(game.render.gl_items == 2, "the two glyphs are two replayed draws")
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_glyphs(game, plain)
    return harness.passed()
end
