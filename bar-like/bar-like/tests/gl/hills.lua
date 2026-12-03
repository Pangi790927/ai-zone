--- @file hills.lua
--- This test checks the ground of bar-like drawn in pieces on a map that has slopes, through
--- the OpenGL layer and without a match. The world is the map of hills, as the file
--- hills.world beside this one says, seen from a little above the ground toward where z is
--- least, so that near ground, far ground and what lies above the farthest ground are in
--- the window, and most of the ground seen lies beyond the rectangle a match would be
--- played on. The test checks that the ground is drawn in pieces of several levels, the
--- finest near the eye. Where the ground is drawn in a piece of the finest level, the
--- surface that is drawn lies at the height the map answers for the place: the depth of the
--- ground gives the place back. The picture of the directions shows the slopes of the map
--- there. From that view and from four more, turned and higher up, no pixel below the upper
--- end of the ground shows what the picture was cleared to, so the pieces of different
--- levels leave no hole where they meet. Further frames from the same view ask the map for
--- no piece again. The checks it shares with the test of the flat ground are in
--- tests/gl_ground.lua; the frames are saved under test_run/. 02-12-2026

local harness = require("tests.harness")
local checks = require("tests.gl_ground")

--- Where the eye stands, how far above the ground, how far it looks down, in radians, and
--- how far it draws, in world units. 02-12-2026
local EYE = {x = 300, z = 100, above = 40, pitch = -0.2, zfar = 8000}

--- The length of a side of the rectangle a match would be played on, in world units, how
--- near the ground a place rebuilt from the depth must lie, and up to which distance from
--- the eye that is asked. The triangles of the finest pieces lie within 0.03 world units of
--- these hills, the depth tells a place at that distance to 0.02, and a byte of the saved
--- frame to 0.016. 02-12-2026
local WORLD_BOUNDS = {side = 4096, height = 0.1, reach = 200}

--- What the picture is cleared to where nothing is drawn, as bytes. 02-12-2026
local CLEAR = {18, 20, 26}

--- The views the ground is looked at from for holes: how far the camera is turned, in
--- radians, how far above the ground it stands and how far it looks down. The first is
--- the view of EYE. 02-12-2026
local TURNS = {{yaw = 0, above = EYE.above, pitch = EYE.pitch},
        {yaw = 1.3, above = 150, pitch = -0.12}, {yaw = 2.6, above = 400, pitch = -0.2},
        {yaw = 4.0, above = 900, pitch = -0.3}, {yaw = 5.2, above = 2000, pitch = -0.5}}

--- Puts the camera of the world where EYE says. 02-12-2026
local function look(game)
    local cam = game.world.camera()
    cam.x, cam.z = EYE.x, EYE.z
    cam.y = game.world.ground():height(cam.x, cam.z) + EYE.above
    cam.yaw, cam.pitch, cam.zfar = 0, EYE.pitch, EYE.zfar
end

--- Checks that the last frame drew the ground in pieces of four levels or more, that the
--- finest are the pieces nearest to the eye, and that a piece is twice as wide at each
--- level. 02-12-2026
local function check_levels(game)
    local cam = game.world.camera()
    local chosen = game.render.ground_pieces():chosen()
    local counts, nearest, levels = {}, {}, 0
    for at = 1, #chosen, 5 do
        local level, side = chosen[at], chosen[at + 3]
        local away = math.sqrt((chosen[at + 1] + side / 2 - cam.x) ^ 2
                + (chosen[at + 2] + side / 2 - cam.z) ^ 2)
        levels = levels + (counts[level] and 0 or 1)
        counts[level] = (counts[level] or 0) + 1
        nearest[level] = math.min(nearest[level] or math.huge, away)
        harness.check(side == 256 * 2 ^ level and chosen[at + 4] == 32, string.format(
                "a piece of level %d is %g wide and has %d cells a side", level, side,
                chosen[at + 4]))
    end
    for level = 0, 12 do
        if counts[level] then
            print(string.format("gl hills: %d pieces of level %d, the nearest %.0f world "
                    .. "units from the eye", counts[level], level, nearest[level]))
        end
        harness.check(not counts[level] or level == 0 or (nearest[level - 1] or math.huge)
                < nearest[level], "the pieces of level " .. level .. " lie farther from the "
                .. "eye than the ones of the level below")
    end
    harness.check(levels >= 4 and counts[0], "the ground is drawn in pieces of several "
            .. "levels, the finest among them: " .. levels .. " levels")
end

--- Answers how many pixels of a frame show the ground and how many show a hole in it. The
--- ground is a surface over all of the plane, so in every column of the window the pixels
--- that show nothing are the ones above the highest pixel that shows ground; a pixel of
--- the colour the picture was cleared to below a pixel of ground is a hole. 02-12-2026
local function count_holes(picture)
    local holes, ground = 0, 0
    for x = 0, picture.width - 1 do
        local below_ground = false
        for y = 0, picture.height - 1 do
            local r, g, b = picture.pixel(x, y)
            local cleared = checks.same(r, g, b, CLEAR, 6)
            below_ground = below_ground or not cleared
            holes = holes + ((below_ground and cleared) and 1 or 0)
            ground = ground + (cleared and 0 or 1)
        end
    end
    return ground, holes
end

--- Checks that no pixel shows a hole in the ground where pieces of different levels meet,
--- in frames from the views of TURNS, which look across many such places. The camera is
--- left at the first view. 02-12-2026
local function check_whole(game)
    local cam = game.world.camera()
    for at = #TURNS, 1, -1 do
        local turn = TURNS[at]
        look(game)
        cam.y = cam.y - EYE.above + turn.above
        cam.yaw, cam.pitch = turn.yaw, turn.pitch
        local ground, holes = count_holes(harness.gl_scene(game, "empty"))
        print(string.format("gl hills: turned by %.1f and %d above the ground, %d pixels show "
                .. "the ground and %d show a hole in it", turn.yaw, turn.above, ground, holes))
        harness.check(ground > 300000, "the ground fills much of the window: " .. ground
                .. " pixels")
        harness.check(holes == 0, "no pixel shows a hole where pieces of the ground meet: "
                .. holes)
    end
end

--- Checks the place the depth of the ground gives back, on the finest pieces near the eye.
--- 02-12-2026
local function check_world(game, pixels)
    local checked, outside = checks.check_world(game, pixels, WORLD_BOUNDS)
    harness.check(checked > 300, "the surface that is drawn is compared with the heights of "
            .. "the map on the finest pieces: at " .. checked .. " pixels")
    harness.check(outside > 100, "the ground is drawn beyond the rectangle of a match: at "
            .. outside .. " pixels")
end

return function(game)
    harness.start(game)
    check_whole(game)
    local asked = game.render.ground_pieces():asked()
    check_levels(game)
    local pixels = checks.looked_pixels(game)
    local leaning = checks.check_normals(game, pixels)
    print("gl hills: " .. leaning .. " of the pixels whose direction was checked show ground "
            .. "that leans")
    harness.check(leaning > 200, "the picture of the directions is checked on slopes: "
            .. leaning .. " pixels show ground that leans")
    checks.check_depth_same(game, pixels)
    check_world(game, pixels)
    harness.check(game.render.ground_pieces():asked() == asked, "frames from the same view "
            .. "ask the map for no piece again")
    return harness.passed()
end
