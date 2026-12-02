--- @file geometry.lua
--- This test draws with shader programs that have a geometry stage, through the OpenGL layer
--- of bar-like and without a match, and reads the saved frames: points that the geometry
--- stage turns into squares, with a block of values handed from the vertex stage to the
--- geometry stage and another from there to the fragment stage, uniforms read by the
--- geometry stage, and the depth of what the stage emits. Places are named as OpenGL names
--- them, by column and by row counted from the bottom. 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

local RED, GREEN, BLUE, YELLOW, WHITE = {255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0},
        {255, 255, 255}

--- Answers one of the counts the renderer and the layer keep, by its name. 01-12-2026
local function stat(name)
    for _, entry in ipairs(vc.gl_draw_stats()) do
        if entry[1] == name then
            return entry[2]
        end
    end
    return -1
end

--- Checks that the program of the scene just drawn was translated and its draws replayed.
--- 01-12-2026
local function check_translated(draws)
    harness.check(stat("drawn with a shader program that was not translated") == 0,
            "no draw is left out for a program that was not translated")
    harness.check(stat("draws passed over for want of a geometry stage") == 0,
            "the device has a geometry stage")
    harness.check(stat("draws with a shader program replayed") == draws,
            "the draws with the program are replayed: "
            .. stat("draws with a shader program replayed"))
end

--- Each point becomes a square of its own size and colour, and a uniform of the geometry
--- stage halves the last one. 01-12-2026
local function check_squares(game, plain)
    local picture = harness.gl_scene(game, "geometry_squares")
    harness.gl_pixel_is(picture, 130, 130, RED, "the middle of the first square")
    harness.gl_pixel_is(picture, 103, 103, RED, "the lower left corner of the first square")
    harness.gl_pixel_is(picture, 157, 157, RED, "the upper right corner of the first square")
    harness.gl_pixel_same(picture, plain, 165, 130, "beside the first square")
    harness.gl_pixel_is(picture, 255, 105, GREEN, "the lower left corner of the second square")
    harness.gl_pixel_is(picture, 345, 195, GREEN, "the upper right corner of the second square")
    harness.gl_pixel_is(picture, 450, 120, BLUE, "the middle of the third square")
    harness.gl_pixel_same(picture, plain, 475, 120, "beside the third square")
    harness.gl_pixel_is(picture, 130, 300, YELLOW, "the square of the second draw")
    harness.gl_pixel_is(picture, 142, 312, YELLOW, "inside the halved square")
    harness.gl_pixel_same(picture, plain, 150, 320, "where the square would reach unhalved")
    check_translated(2)
end

--- A square emitted nearer than a rectangle shows, and one emitted farther away is hidden.
--- 01-12-2026
local function check_depth(game)
    local picture = harness.gl_scene(game, "geometry_depth")
    harness.gl_pixel_is(picture, 200, 450, RED, "the square nearer than the rectangle")
    harness.gl_pixel_is(picture, 400, 450, WHITE, "the rectangle hides the square behind it")
    harness.gl_pixel_is(picture, 300, 450, WHITE, "the rectangle between the two squares")
    check_translated(1)
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_squares(game, plain)
    check_depth(game)
    return harness.passed()
end
