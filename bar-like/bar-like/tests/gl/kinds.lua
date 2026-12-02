--- @file kinds.lua
--- This test draws with textures of other kinds than one 2D image of colour, through the
--- OpenGL layer of bar-like and without a match, and reads the saved frames: the six faces of
--- a cube, the slices of a 3D texture, a texture whose smaller levels the renderer makes, and
--- a texture of depth that was drawn into, read as depth and through a sampler that compares
--- a value with it, as a shadow map is read. It also draws into other targets than one 2D
--- texture: into the faces of a cube, and into two textures at once. Places are named as
--- OpenGL names them, by column and by row counted from the bottom. 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

local RED, GREEN, BLUE = {255, 0, 0}, {0, 255, 0}, {0, 0, 255}
local YELLOW, CYAN, MAGENTA = {255, 255, 0}, {0, 255, 255}, {255, 0, 255}
local BLACK, WHITE, GREY, QUARTER = {0, 0, 0}, {255, 255, 255}, {128, 128, 128}, {64, 64, 64}

--- Answers one of the counts the renderer and the layer keep, by its name. 01-12-2026
local function stat(name)
    for _, entry in ipairs(vc.gl_draw_stats()) do
        if entry[1] == name then
            return entry[2]
        end
    end
    return -1
end

--- Checks that nothing of the scene just drawn was left out for the kind of a sampler.
--- 01-12-2026
local function check_served(what)
    harness.check(stat("drawn with a program that samples a kind of texture that is not served")
            == 0, what .. ": no draw is left out for the kind of its sampler")
end

--- Each face of the cube has a colour of its own, and a cube sampler without a cube reads
--- black. 01-12-2026
local function check_cube(game, plain)
    local picture = harness.gl_scene(game, "kind_cube")
    local faces = {RED, GREEN, BLUE, YELLOW, CYAN, MAGENTA}
    local names = {"+x", "-x", "+y", "-y", "+z", "-z"}
    for i, colour in ipairs(faces) do
        harness.gl_pixel_is(picture, 100 * i + 30, 130, colour, "the face toward " .. names[i])
    end
    harness.gl_pixel_is(picture, 730, 130, BLACK, "a cube sampler without a cube")
    harness.gl_pixel_same(picture, plain, 180, 130, "between two squares")
    harness.check(game.render.gl_items == 7, "the seven squares are replayed")
    check_served("the cube")
end

--- Each slice of the 3D texture has a colour of its own. 01-12-2026
local function check_solid(game)
    local picture = harness.gl_scene(game, "kind_solid")
    harness.gl_pixel_is(picture, 130, 230, RED, "the first slice")
    harness.gl_pixel_is(picture, 230, 230, GREEN, "the second slice")
    check_served("the 3D texture")
end

--- Answers whether a pixel is black or white. 01-12-2026
local function is_extreme(picture, x, y)
    local r, g, b = harness.gl_pixel(picture, x, y)
    return (r <= 2 and g <= 2 and b <= 2) or (r >= 253 and g >= 253 and b >= 253)
end

--- Without smaller levels a chessboard drawn a little smaller stays black and white; with
--- them, and a filter that reads the level that fits, it runs to grey, for a shader program
--- and for fixed function alike. 01-12-2026
local function check_levels(game)
    local picture = harness.gl_scene(game, "kind_levels")
    local extreme = 0
    for step = 0, 9 do
        if is_extreme(picture, 105 + 5 * step, 305 + 5 * step) then
            extreme = extreme + 1
        end
    end
    harness.check(extreme == 10, "without smaller levels every pixel is black or white: "
            .. extreme .. " of 10")
    for step = 0, 4 do
        local at = 10 + 10 * step
        harness.gl_pixel_is(picture, 200 + at, 300 + at, GREY,
                "the smaller level read by a shader program")
        harness.gl_pixel_is(picture, 300 + at, 300 + at, GREY,
                "the smaller level read by fixed function")
    end
end

--- The left half of the texture of depth holds a quarter and the right half the farthest
--- depth. 01-12-2026
local function check_depth(game)
    local picture = harness.gl_scene(game, "kind_depth")
    harness.gl_pixel_is(picture, 115, 430, QUARTER, "the depth drawn into the left half")
    harness.gl_pixel_is(picture, 145, 430, WHITE, "the farthest depth of the right half")
    harness.gl_pixel_is(picture, 215, 430, BLACK, "a half lies behind the left half")
    harness.gl_pixel_is(picture, 245, 430, WHITE, "a half lies before the right half")
    harness.gl_pixel_is(picture, 315, 430, WHITE, "an eighth lies before the left half")
    harness.gl_pixel_is(picture, 345, 430, WHITE, "an eighth lies before the right half")
    harness.gl_pixel_is(picture, 430, 430, WHITE, "a comparing sampler without a texture")
    harness.check(game.render.gl_items == 5, "the draw into the target and the four squares "
            .. "are replayed: " .. game.render.gl_items)
    check_served("the texture of depth")
end

--- Answers the count of what the last frame left out for the framebuffer object it was
--- aimed at. 01-12-2026
local function left_out_for_target()
    return stat("aimed at a framebuffer object whose arrangement of attachments is not served")
            + stat("aimed at an array, a multisampled texture or another image that is "
                    .. "not served")
end

--- The faces of a cube are cleared and drawn into one by one, and read back through a cube
--- sampler. 01-12-2026
local function check_cube_target(game)
    local picture = harness.gl_scene(game, "kind_cube_target")
    local faces = {RED, GREEN, BLUE, YELLOW, CYAN, MAGENTA}
    local names = {"+x", "-x", "+y", "-y", "+z", "-z"}
    for i, colour in ipairs(faces) do
        harness.gl_pixel_is(picture, 100 * i + 30, 530, colour,
                "the face toward " .. names[i] .. " that was drawn into")
    end
    harness.check(left_out_for_target() == 0, "nothing aimed at a face of the cube is left out")
end

--- Two textures are drawn into at once. 01-12-2026
local function check_two_targets(game)
    local picture = harness.gl_scene(game, "kind_two_targets")
    harness.gl_pixel_is(picture, 110, 630, RED, "the first output in the first texture")
    harness.gl_pixel_is(picture, 210, 630, GREEN, "the second output in the second texture")
    harness.gl_pixel_is(picture, 130, 630, BLUE, "the first texture where nothing was drawn")
    harness.gl_pixel_is(picture, 230, 630, BLUE, "the second texture where nothing was drawn")
    harness.gl_pixel_is(picture, 150, 630, YELLOW, "the one output of the second program")
    harness.gl_pixel_is(picture, 250, 630, BLUE,
            "the second texture, for which that program has no output")
    harness.check(left_out_for_target() == 0, "nothing aimed at the two textures is left out")
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_cube(game, plain)
    check_solid(game)
    check_levels(game)
    check_depth(game)
    check_cube_target(game)
    check_two_targets(game)
    return harness.passed()
end
