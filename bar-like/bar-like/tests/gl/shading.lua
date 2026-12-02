--- @file shading.lua
--- This test checks what fixed function shades with, drawn through the OpenGL layer of
--- bar-like and read from the saved frames: squares lit by one light with a material, whose
--- brightness follows their normals, the modelview matrix and the matrix the light was given
--- under; white and textured squares in the three kinds of fog; and a shader program that
--- reads a light and the material by their old names. Places are named as OpenGL names them,
--- by column and by row counted from the bottom. 01-12-2026

local harness = require("tests.harness")

--- The squares of the scene `lit` and the share of the material's colour, (255, 128, 64),
--- that each shows. 01-12-2026
local function check_lit(game, plain)
    local picture = harness.gl_scene(game, "lit")
    harness.gl_pixel_is(picture, 150, 150, {255, 128, 64}, "a normal that faces the light")
    harness.gl_pixel_is(picture, 300, 150, {204, 102, 51}, "a normal that leans away")
    harness.gl_pixel_is(picture, 450, 150, {128, 64, 32}, "a normal the modelview turned")
    harness.gl_pixel_same(picture, plain, 450, 185, "above the square the modelview turned")
    harness.gl_pixel_is(picture, 600, 150, {204, 102, 51}, "a light given under a matrix")
    harness.gl_pixel_is(picture, 750, 150, {0, 204, 0}, "a material that follows the colour")
end

--- The squares of the scene `fog`, white in a blue fog, and a red textured one.
--- 01-12-2026
local function check_fog(game)
    local picture = harness.gl_scene(game, "fog")
    harness.gl_pixel_is(picture, 150, 350, {191, 191, 255}, "linear fog a quarter in")
    harness.gl_pixel_is(picture, 300, 350, {128, 128, 255}, "linear fog half way in")
    harness.gl_pixel_is(picture, 450, 350, {94, 94, 255}, "fog that grows by a power")
    harness.gl_pixel_is(picture, 600, 350, {199, 199, 255}, "fog of the squared power")
    harness.gl_pixel_is(picture, 750, 350, {128, 0, 128}, "a textured square in linear fog")
end

--- The square of the scene `program_lights`. 01-12-2026
local function check_program_lights(game)
    local picture = harness.gl_scene(game, "program_lights")
    harness.gl_pixel_is(picture, 150, 550, {204, 102, 64}, "a program that reads a light")
    local stats = {}
    for _, entry in ipairs(require("virt_composer").gl_draw_stats()) do
        stats[entry[1]] = entry[2]
    end
    harness.check(stats["programs not translated"] == 0,
            "the program that reads a light is translated")
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_lit(game, plain)
    check_fog(game)
    check_program_lights(game)
    return harness.passed()
end
