--- @file targets.lua
--- This test checks the drawing into textures, through the OpenGL layer of bar-like and
--- without a match. Each scene draws into a small texture through a framebuffer object and
--- then draws the texture into the window, and the test reads the saved frame: a shape and the
--- cleared part around it, a texture that keeps what was drawn across frames and gets a blended
--- draw once, frames of OpenGL that pile up, a see-through clearing, depth and stencil in a
--- texture, clearings under a mask, a copy from one texture to another and to the window, and
--- pixels given to a texture that is drawn into. Places are named as OpenGL names them, by
--- column and by row counted from the bottom. 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

local RED, GREEN, BLUE = {255, 0, 0}, {0, 255, 0}, {0, 0, 255}
local YELLOW, DARK_BLUE, GREY = {255, 255, 0}, {0, 0, 128}, {64, 64, 64}

--- The texture of 256 by 128 lies at (100, 100): dark blue, with a yellow square from (32, 32)
--- to (96, 96) of its own pixels and a red one in its upper right corner. 01-12-2026
local function check_shape(game, plain)
    local picture = harness.gl_scene(game, "target_shape")
    harness.gl_pixel_is(picture, 164, 164, YELLOW, "the middle of the square in the texture")
    harness.gl_pixel_is(picture, 132, 132, YELLOW, "the first pixel of the square")
    harness.gl_pixel_is(picture, 195, 195, YELLOW, "the last pixel of the square")
    harness.gl_pixel_is(picture, 131, 131, DARK_BLUE, "just below the square")
    harness.gl_pixel_is(picture, 196, 196, DARK_BLUE, "just above the square")
    harness.gl_pixel_is(picture, 110, 110, DARK_BLUE, "the cleared part of the texture")
    harness.gl_pixel_is(picture, 340, 212, RED, "the upper right corner of the texture")
    harness.gl_pixel_is(picture, 340, 116, DARK_BLUE, "the lower right corner of the texture")
    harness.gl_pixel_same(picture, plain, 90, 150, "left of the texture")
    harness.gl_pixel_same(picture, plain, 200, 240, "above the texture")
    harness.check(game.render.gl_items == 3,
            "two draws into the texture and one into the window are replayed: "
            .. game.render.gl_items)
end

--- The kept texture is made and cleared in one frame of OpenGL, and a grey of 64 is added
--- into it in the next, by a blended draw. Were that frame replayed a second time, the texture
--- would hold 128. The texture, and the picture of the window, keep what they hold through
--- frames of bar-like in which OpenGL finished no frame. 01-12-2026
local function check_keep(game)
    local picture = harness.gl_scene(game, "target_keep_draw")
    harness.gl_pixel_is(picture, 432, 132, {0, 0, 0}, "the texture after it was cleared")
    picture = harness.gl_scene(game, "target_keep_add")
    harness.gl_pixel_is(picture, 432, 132, GREY, "the texture right after the grey was added")
    harness.check(game.render.gl_items == 2,
            "the draw into the kept texture and the showing of it are replayed")

    local path = "test_run/gl_target_keep_idle.ppm"
    harness.frames(game, 3, 0.016, path)
    harness.check(game.render.gl_items == 0,
            "a frame of bar-like without a frame of OpenGL replays nothing")
    harness.gl_pixel_is(harness.read_ppm(path), 432, 132, GREY,
            "the picture of the window in a frame that replays nothing")

    picture = harness.gl_scene(game, "target_keep_show")
    harness.gl_pixel_is(picture, 432, 132, GREY,
            "the texture four frames later, with its one blended draw applied once")
    harness.check(game.render.gl_items == 1, "showing the kept texture is one draw")
end

--- Two frames of OpenGL are finished before bar-like draws one frame: both are replayed, in
--- their order, so the window shows the later one, and the draws of both are counted.
--- 01-12-2026
local function check_piled_frames(game, plain)
    local width, height = game.input.window_size()
    harness.check(vc.gl_test_scene("target_keep_show", width, height), "the first of two frames")
    local picture = harness.gl_scene(game, "window_colours")
    harness.check(game.render.gl_items == 5,
            "one draw of the first frame and four of the second are replayed: "
            .. game.render.gl_items)
    harness.gl_pixel_is(picture, 120, 620, {13, 77, 201}, "the later frame shows")
    harness.gl_pixel_same(picture, plain, 432, 132, "the earlier frame was cleared by the later")
    harness.gl_scene(game, "target_keep_free")
end

--- The texture of 128 by 128 at (600, 100) is see-through but for a green square in its
--- middle. 01-12-2026
local function check_see_through(game, plain)
    local picture = harness.gl_scene(game, "target_see_through")
    harness.gl_pixel_is(picture, 664, 164, GREEN, "the opaque square of the texture")
    harness.gl_pixel_same(picture, plain, 610, 110, "the see-through part of the texture")
    harness.gl_pixel_same(picture, plain, 720, 220, "the see-through upper right of the texture")
end

--- In the texture at (800, 100), which has depth, the near green rectangle keeps the part it
--- shares with the far blue one; in the one at (950, 100), which has none, the blue one, drawn
--- later, takes it. 01-12-2026
local function check_depth(game)
    local picture = harness.gl_scene(game, "target_depth")
    harness.gl_pixel_is(picture, 820, 164, GREEN, "with depth, the near rectangle alone")
    harness.gl_pixel_is(picture, 864, 164, GREEN, "with depth, where the two overlap")
    harness.gl_pixel_is(picture, 900, 164, BLUE, "with depth, the far rectangle alone")
    harness.gl_pixel_is(picture, 970, 164, GREEN, "without depth, the first rectangle alone")
    harness.gl_pixel_is(picture, 1014, 164, BLUE, "without depth, where the two overlap")
end

--- In the texture at (100, 300) red was drawn where the stencil is 1, the square from (32, 32)
--- to (96, 96), and blue where it is not. 01-12-2026
local function check_stencil(game)
    local picture = harness.gl_scene(game, "target_stencil")
    harness.gl_pixel_is(picture, 164, 364, RED, "inside the square of the stencil")
    harness.gl_pixel_is(picture, 133, 333, RED, "the first pixel inside the square")
    harness.gl_pixel_is(picture, 130, 330, BLUE, "just outside the square")
    harness.gl_pixel_is(picture, 110, 310, BLUE, "outside the square")
    harness.gl_pixel_is(picture, 210, 410, BLUE, "outside the square, above and right")
end

--- The texture at (300, 300) was cleared to blue and then to white through a mask that lets
--- red through, which leaves magenta. The stencil of its square from (32, 32) to (96, 96) was
--- set to 3 and then cleared under a mask of 1, which leaves 2, where yellow was drawn.
--- 01-12-2026
local function check_masked_clear(game)
    local picture = harness.gl_scene(game, "target_masked_clear")
    harness.gl_pixel_is(picture, 364, 364, YELLOW, "where the masked clearing left a stencil of 2")
    harness.gl_pixel_is(picture, 333, 333, YELLOW, "the first pixel of the square")
    harness.gl_pixel_is(picture, 310, 310, {255, 0, 255}, "the colour cleared through a mask")
    harness.gl_pixel_is(picture, 410, 410, {255, 0, 255}, "the colour cleared through a mask, "
            .. "above and right")
end

--- The copied texture at (800, 300) and its stretched copy in the window at (900, 300) are
--- red with a green lower left quarter. 01-12-2026
local function check_blit(game, plain)
    local picture = harness.gl_scene(game, "target_blit")
    harness.gl_pixel_is(picture, 816, 316, GREEN, "the copy between textures, lower left")
    harness.gl_pixel_is(picture, 848, 348, RED, "the copy between textures, upper right")
    harness.gl_pixel_is(picture, 816, 348, RED, "the copy between textures, upper left")
    harness.gl_pixel_is(picture, 930, 330, GREEN, "the stretched copy into the window, lower left")
    harness.gl_pixel_is(picture, 962, 362, GREEN, "the last green pixel of the stretched copy")
    harness.gl_pixel_is(picture, 966, 366, RED, "the stretched copy, beyond the green quarter")
    harness.gl_pixel_is(picture, 1000, 400, RED, "the stretched copy into the window, upper right")
    harness.gl_pixel_same(picture, plain, 880, 350, "between the two copies")
end

--- The texture of 4 by 4 at (1050, 300), 50 pixels to each of its own, was given yellow
--- pixels, got a blue square drawn into its lower left, and then a red pixel in its upper
--- right. 01-12-2026
local function check_upload(game)
    local picture = harness.gl_scene(game, "target_upload")
    harness.gl_pixel_is(picture, 1075, 325, BLUE, "the pixel drawn into the texture")
    harness.gl_pixel_is(picture, 1125, 375, BLUE, "the last pixel drawn into the texture")
    harness.gl_pixel_is(picture, 1175, 325, YELLOW, "a pixel the texture was given before")
    harness.gl_pixel_is(picture, 1075, 475, YELLOW, "another pixel given before")
    harness.gl_pixel_is(picture, 1225, 475, RED, "the pixel given after the drawing")
    harness.gl_pixel_is(picture, 1175, 475, YELLOW, "beside the pixel given after the drawing")
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_shape(game, plain)
    check_keep(game)
    check_piled_frames(game, plain)
    check_see_through(game, plain)
    check_depth(game)
    check_stencil(game)
    check_masked_clear(game)
    check_blit(game, plain)
    check_upload(game)
    return harness.passed()
end
