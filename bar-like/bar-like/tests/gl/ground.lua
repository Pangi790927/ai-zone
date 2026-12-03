--- @file ground.lua
--- This test checks the ground of bar-like put alone into a target of several pictures,
--- through the OpenGL layer and without a match, the way RecoilEngine's ground drawer fills
--- the pictures a game reads the ground from. The ground is the flat map of the world, seen
--- from near: it has no edges, so it fills the window up to where the farthest ground that
--- is drawn ends, and above that nothing is drawn. For every pixel looked at, the camera
--- tells which place of the ground it shows, if any: there each picture must hold what it
--- was asked to take, and where no ground is seen it must hold what it was cleared to. The
--- depth of the ground must be the very depth the scene left in the window, and near the
--- eye it must give back, through the matrix of the camera, the place of the ground the
--- pixel shows, on the rectangle a match would be played on and beyond it. Last, the scene
--- is put into the window through a fog, which must fade every pixel of the ground by the
--- distance of its place from the eye. The checks that the test of the map of hills makes
--- too are in tests/gl_ground.lua. Places are named by column and by row counted from the
--- top. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local checks = require("tests.gl_ground")

local same = checks.same

--- What the pictures of colour were cleared to, what the three pictures of numbers were
--- given, and the alpha each of the five pictures has on the ground, all as bytes.
--- 02-12-2026
local CLEARED, CLEARED_ALPHA = checks.CLEARED, 191
local VALUE, EMPTY, MISC = {51, 102, 153}, {0, 0, 0}, {255, 128, 64}
local ALPHAS = {255, 255, 255, 0, 128}

--- The length of a side of the rectangle a match would be played on, in world units, how
--- near the ground a place rebuilt from the depth must lie, how near the place the camera
--- names, and up to which distance from the eye the two are asked; flat ground is the
--- same in the pieces of every level. 02-12-2026
local WORLD_BOUNDS = {side = 4096, height = 0.08, way = 0.05, reach = 200, coarse_too = true}

--- The second picture holds the colour of the ground alone, which is the colour the scene
--- shows there, the scene being the ground and nothing else. 02-12-2026
local function check_colour(game, pixels, plain)
    local picture = harness.gl_scene(game, "ground_colour")
    checks.check_pixels(picture, pixels, CLEARED, function(pixel, r, g, b)
        return same(r, g, b, {plain.pixel(pixel.px, pixel.py)}, 2)
    end, "the colour of the ground")
end

--- A picture that takes four numbers holds them wherever the ground is seen. 02-12-2026
local function check_numbers(game, pixels, scene, colour, what)
    checks.check_pixels(harness.gl_scene(game, scene), pixels, CLEARED, function(_, r, g, b)
        return same(r, g, b, colour, 2)
    end, what)
end

--- The alpha of each picture, shown as a grey in one of five upright bands of the window:
--- 1 for the direction and for the colour, and the fourth number of each picture of
--- numbers. Beside the ground every band shows the alpha the pictures were cleared to.
--- 02-12-2026
local function check_alphas(game, pixels)
    local width = game.input.window_size()
    local beside = {CLEARED_ALPHA, CLEARED_ALPHA, CLEARED_ALPHA}
    checks.check_pixels(harness.gl_scene(game, "ground_alphas"), pixels, beside,
            function(pixel, r, g, b)
        local grey = ALPHAS[pixel.px * #ALPHAS // width + 1]
        return same(r, g, b, {grey, grey, grey}, 2)
    end, "the alpha of the five pictures")
end

--- The place the depth of the ground gives back is the ground's, near the eye, and much of
--- the ground checked lies beyond the rectangle a match would be played on. 02-12-2026
local function check_world(game, pixels)
    local checked, outside = checks.check_world(game, pixels, WORLD_BOUNDS)
    harness.check(checked > 1000, "the place the depth gives back is checked on ground near "
            .. "the eye: at " .. checked .. " pixels")
    harness.check(outside > 500, "the ground is drawn beyond the rectangle of a match: at "
            .. outside .. " pixels")
end

--- The colour of the fog of the scene, as bytes, and the distances from the eye at which it
--- begins and ends, in world units; the ground looked at lies on both sides of each.
--- 02-12-2026
local FOG, FOG_START, FOG_END = {255, 128, 0}, 20, 42

--- The test scene puts the scene of bar-like into the window through a fog. Every pixel of
--- the ground has the colour it has without the fog, mixed with the colour of the fog by
--- the distance of its place from the eye, to within 4 of 255: its own colour up to where
--- the fog begins, the colour of the fog from where it ends. Where the scene drew nothing
--- there is no fog. 02-12-2026
local function check_fog(game, pixels, plain)
    local width, height = game.input.window_size()
    local cam = game.world.camera()
    local block = vc.test_numbers:data()
    cam:write_mvp(block, width / height, 0, 0, 0, 1, 1, 1)
    vc.write_f32(block, 64, {cam.x, cam.y, cam.z, FOG_START, FOG_END})
    vc.gl_test_numbers(block, 21)
    local clear, mixed, full = 0, 0, 0
    local er, eg, eb = plain.pixel(5, 5)
    checks.check_pixels(harness.gl_scene(game, "ground_fog"), pixels, {er, eg, eb},
            function(pixel, r, g, b)
        local seen = math.max(0, math.min(1, (FOG_END - pixel.way) / (FOG_END - FOG_START)))
        local pr, pg, pb = plain.pixel(pixel.px, pixel.py)
        clear = clear + (seen == 1 and 1 or 0)
        full = full + (seen == 0 and 1 or 0)
        mixed = mixed + ((seen > 0.2 and seen < 0.8) and 1 or 0)
        return same(r, g, b, {FOG[1] + (pr - FOG[1]) * seen,
                FOG[2] + (pg - FOG[2]) * seen, FOG[3] + (pb - FOG[3]) * seen}, 4)
    end, "the scene seen through a fog")
    harness.check(clear > 100 and mixed > 300 and full > 100, "the ground lies before the "
            .. "fog, in it and beyond it: " .. clear .. ", " .. mixed .. " and " .. full
            .. " pixels")
end

return function(game)
    harness.start(game)
    harness.look_from_near(game)
    local plain = harness.gl_scene(game, "empty")
    local pixels = checks.looked_pixels(game)
    checks.check_normals(game, pixels, true)
    harness.check(checks.stat("pictures of the ground put in") == 1
            and checks.stat("pictures of the scene put in") == 1,
            "a test scene takes the ground in once and the scene once")
    harness.check(checks.stat("aimed at a framebuffer object whose arrangement of "
            .. "attachments is not served") == 0,
            "nothing aimed at the six pictures is left out")
    check_colour(game, pixels, plain)
    check_numbers(game, pixels, "ground_value", VALUE, "a picture of three numbers")
    check_numbers(game, pixels, "ground_empty", EMPTY, "a picture that takes nothing")
    check_numbers(game, pixels, "ground_misc", MISC, "a picture of numbers with an alpha")
    check_alphas(game, pixels)
    checks.check_depth_same(game, pixels)
    check_world(game, pixels)
    check_fog(game, pixels, plain)
    return harness.passed()
end
