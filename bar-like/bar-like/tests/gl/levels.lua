--- @file levels.lua
--- This test checks what a match asked of pictures beyond drawing into their first level,
--- through the OpenGL layer of bar-like and without a match: the smaller levels of a texture
--- that was drawn into are made from its first level, also when its picture existed before, a
--- smaller level is drawn into, depth is copied from one framebuffer object to another, a
--- framebuffer object of depth alone is copied and drawn into, a framebuffer object of
--- renderbuffers with several samples is drawn into and copied to the window, the size of an
--- old-style point follows its distance, a query of samples tells whether something was
--- drawn, and a buffer is filled with one value. Places are named as OpenGL names them, by
--- column and by row counted from the bottom. 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

local RED, GREEN, BLUE = {255, 0, 0}, {0, 255, 0}, {0, 0, 255}
local YELLOW, DARK_BLUE, WHITE = {255, 255, 0}, {0, 0, 128}, {255, 255, 255}

--- Answers one of the counts the renderer and the layer keep, by its name. 01-12-2026
local function stat(name)
    for _, entry in ipairs(vc.gl_draw_stats()) do
        if entry[1] == name then
            return entry[2]
        end
    end
end

--- A texture that is red on the left and blue on the right gets its smaller levels one
--- frame after its picture was made without them. 01-12-2026
local function check_levels(game)
    local picture = harness.gl_scene(game, "levels_before")
    harness.gl_pixel_is(picture, 120, 150, RED, "the left half before the levels are made")
    harness.gl_pixel_is(picture, 180, 150, BLUE, "the right half before the levels are made")
    picture = harness.gl_scene(game, "levels_after")
    harness.gl_pixel_is(picture, 300, 150, {128, 0, 128}, "the smallest level is the mean")
    harness.gl_pixel_is(picture, 420, 150, RED, "the first level keeps its left half")
    harness.gl_pixel_is(picture, 480, 150, BLUE, "the first level keeps its right half")
    harness.gl_pixel_is(picture, 600, 150, {128, 128, 0}, "the levels made a second time")
    harness.check(stat("makings of smaller levels replayed") == 2,
            "the smaller levels are made twice in the frame")
    harness.check(stat("makes mipmaps of a picture of depth") == 0,
            "no making of smaller levels is left out")
end

--- The two levels of a texture are drawn into apart. 01-12-2026
local function check_level_target(game)
    local picture = harness.gl_scene(game, "level_target")
    harness.gl_pixel_is(picture, 150, 300, RED, "the first level")
    harness.gl_pixel_is(picture, 300, 300, GREEN, "the second level, which was drawn into")
end

--- The depth of one framebuffer object, near on its left half, is copied to another.
--- 01-12-2026
local function check_depth_copy(game)
    local picture = harness.gl_scene(game, "depth_copy")
    harness.gl_pixel_is(picture, 425, 300, RED, "the copied depth hides the draw on the left")
    harness.gl_pixel_is(picture, 475, 300, BLUE, "the draw shows where the depth is far")
    harness.check(stat("copies of depth replayed") == 1, "one copy of depth is replayed")
    harness.check(stat("copies between pictures in a way that is not served") == 0,
            "the copy of depth is not left out")
end

--- A framebuffer object of depth alone takes a copy of depth and a draw. 01-12-2026
local function check_depth_alone(game)
    local picture = harness.gl_scene(game, "depth_alone")
    harness.gl_pixel_is(picture, 125, 450, {64, 64, 64}, "the depth that was copied in")
    harness.gl_pixel_is(picture, 162, 450, WHITE, "the farthest depth, where nothing is")
    harness.gl_pixel_is(picture, 190, 450, {128, 128, 128}, "the depth that was drawn")
    harness.check(stat("aimed at a framebuffer object whose arrangement of attachments is "
            .. "not served") == 0, "a framebuffer object of depth alone is served")
end

--- Renderbuffers with two samples are drawn into and copied to the window. 01-12-2026
local function check_samples(game, plain)
    local picture = harness.gl_scene(game, "samples")
    harness.gl_pixel_is(picture, 560, 280, YELLOW, "the left half that was drawn")
    harness.gl_pixel_is(picture, 600, 280, DARK_BLUE, "the right half that was cleared")
    harness.gl_pixel_same(picture, plain, 620, 280, "right of what was copied")
end

--- A point of the size 40, and one whose size the distance halves. 01-12-2026
local function check_points(game, plain)
    local picture = harness.gl_scene(game, "points")
    harness.gl_pixel_is(picture, 150 + 17, 450, WHITE, "inside the point of 40")
    harness.gl_pixel_same(picture, plain, 150 + 23, 450, "beside the point of 40")
    harness.gl_pixel_is(picture, 300 + 7, 450, WHITE, "inside the halved point")
    harness.gl_pixel_same(picture, plain, 300 + 13, 450, "beside the halved point")
end

--- The answers of a query of samples and of a filled buffer. 01-12-2026
local function check_answers(game)
    local picture = harness.gl_scene(game, "state_answers")
    harness.gl_pixel_is(picture, 525, 425, GREEN, "a query of samples tells of a draw")
    harness.gl_pixel_is(picture, 625, 425, GREEN, "a buffer is filled with one value")
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_levels(game)
    check_level_target(game)
    check_depth_copy(game)
    check_depth_alone(game)
    check_samples(game, plain)
    check_points(game, plain)
    check_answers(game)
    return harness.passed()
end
