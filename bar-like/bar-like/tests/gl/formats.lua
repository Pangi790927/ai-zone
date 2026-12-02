--- @file formats.lua
--- This test checks the formats that keep more than a byte for a channel, or numbers beyond
--- 0 to 1, through the OpenGL layer of bar-like and without a match. A value above 1 that one
--- program writes into a texture of floats is still there when a second program reads it, a
--- texture of 16 or of 10 bits keeps steps finer than a byte has, and a texture that is given
--- floats or numbers of 16 bits hands them to a program as they are. It also checks that a
--- compressed texture is sampled at the smaller level it was given, and that a texture can be
--- given pixels after the layer handed the ones it had to the card. Places are named as
--- OpenGL names them, by column and by row counted from the bottom. 01-12-2026

local harness = require("tests.harness")

--- The squares of the scene `wide_targets`, at y = 100. 01-12-2026
local function check_targets(game)
    local picture = harness.gl_scene(game, "wide_targets")
    harness.gl_pixel_is(picture, 150, 150, {128, 255, 32}, "floats of 16 bits, added twice")
    harness.gl_pixel_is(picture, 300, 150, {191, 191, 191}, "packed floats above 1")
    harness.gl_pixel_is(picture, 450, 150, {128, 0, 0}, "half a step of a byte in 16 bits")
    harness.gl_pixel_is(picture, 600, 150, {191, 0, 0}, "one float of 16 bits above 1")
    harness.gl_pixel_is(picture, 750, 150, {128, 0, 0}, "half a step of 10 bits")
end

--- The squares of the scene `wide_pixels`, at y = 300. 01-12-2026
local function check_pixels(game)
    local picture = harness.gl_scene(game, "wide_pixels")
    harness.gl_pixel_is(picture, 150, 350, {191, 0, 0}, "one float of 32 bits above 1")
    harness.gl_pixel_is(picture, 300, 350, {128, 255, 32}, "four floats above 1")
    harness.gl_pixel_is(picture, 450, 350, {127, 0, 0}, "an eighth of a step in 16 bits")
end

--- The two levels of a compressed texture, as they were given. 01-12-2026
local function check_block_levels(game)
    local picture = harness.gl_scene(game, "block_levels")
    harness.gl_pixel_is(picture, 150, 500, {255, 0, 0}, "the first level of the blocks")
    harness.gl_pixel_is(picture, 300, 500, {0, 0, 255}, "the second level that was given")
end

--- Answers one of the counts the renderer and the layer keep, by its name. 01-12-2026
local function stat(name)
    for _, entry in ipairs(require("virt_composer").gl_draw_stats()) do
        if entry[1] == name then
            return entry[2]
        end
    end
end

--- A texture whose pixels went to the card is given one pixel anew. 01-12-2026
local function check_taken(game)
    local picture = harness.gl_scene(game, "taken_before")
    harness.gl_pixel_is(picture, 425, 475, {255, 0, 0}, "the texture as it was given")
    harness.gl_pixel_is(picture, 475, 525, {255, 255, 255}, "its upper right pixel")
    harness.check(stat("bytes of pixels the layer holds") == 0,
            "the layer holds no pixels of a texture that is on the card: it holds "
            .. stat("bytes of pixels the layer holds") .. " bytes")
    picture = harness.gl_scene(game, "taken_after")
    harness.gl_pixel_is(picture, 425, 475, {255, 0, 0}, "the lower left pixel is kept")
    harness.gl_pixel_is(picture, 475, 475, {0, 255, 0}, "the lower right pixel is kept")
    harness.gl_pixel_is(picture, 425, 525, {0, 0, 255}, "the upper left pixel is kept")
    harness.gl_pixel_is(picture, 475, 525, {0, 0, 0}, "the pixel that was given anew")
end

return function(game)
    harness.start(game)
    check_targets(game)
    check_pixels(game)
    check_block_levels(game)
    check_taken(game)
    return harness.passed()
end
