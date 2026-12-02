--- @file texture.lua
--- This test draws two textured squares with the old style of OpenGL, through the OpenGL layer
--- of bar-like and without a match, and reads the saved frame to check that every pixel of the
--- two small textures lands where OpenGL puts it, unfiltered: the first row of a texture's
--- image is its lower row. The second texture is given as three bytes a pixel in rows without
--- padding, and one of its pixels is replaced after it was made. A second frame shows two
--- textures given in the compressed formats DXT1 and DXT5. 01-12-2026

local harness = require("tests.harness")

--- Each square is 200 pixels wide and shows a texture of two by two pixels, so each pixel of
--- the texture covers a quarter of 100 by 100. The checks read the middle of every quarter.
--- 01-12-2026
local function check_square(picture, left, colors, what)
    local places = {{50, 50}, {150, 50}, {50, 150}, {150, 150}}
    local names = {"lower left", "lower right", "upper left", "upper right"}
    for i, place in ipairs(places) do
        harness.gl_pixel_is(picture, left + place[1], 100 + place[2], colors[i],
                what .. ", " .. names[i])
    end
end

--- Each compressed texture is four by four pixels on a square of 200, so a row of the texture
--- is a band of 50. The DXT1 one has red and blue bands; the DXT5 one is green and opaque in
--- its lower half and see-through in its upper half. 01-12-2026
local function check_compressed(game, plain)
    local picture = harness.gl_scene(game, "compressed")
    local bands = {{255, 0, 0}, {0, 0, 255}, {255, 0, 0}, {0, 0, 255}}
    for i, color in ipairs(bands) do
        harness.gl_pixel_is(picture, 200, 100 + i * 50 - 25, color, "band " .. i .. " of DXT1")
    end
    harness.gl_pixel_is(picture, 500, 125, {0, 255, 0}, "the lowest row of DXT5")
    harness.gl_pixel_is(picture, 500, 175, {0, 255, 0}, "the second row of DXT5")
    harness.gl_pixel_same(picture, plain, 500, 225, "the see-through third row of DXT5")
    harness.gl_pixel_same(picture, plain, 500, 275, "the see-through top row of DXT5")
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_compressed(game, plain)
    local picture = harness.gl_scene(game, "textured")
    check_square(picture, 700, {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}},
            "the texture of four bytes a pixel")
    check_square(picture, 950, {{255, 255, 0}, {0, 255, 255}, {255, 0, 255}, {0, 0, 0}},
            "the texture of three bytes a pixel")
    --- Nearest filtering keeps the colours apart right up to the line between two pixels of
    --- the texture. 01-12-2026
    harness.gl_pixel_is(picture, 798, 150, {255, 0, 0}, "left of the middle line")
    harness.gl_pixel_is(picture, 802, 150, {0, 255, 0}, "right of the middle line")
    harness.gl_pixel_same(picture, plain, 925, 200, "between the two squares")
    return harness.passed()
end
