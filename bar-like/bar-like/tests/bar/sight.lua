--- @file sight.lua
--- This test looks at what the interface of Beyond All Reason paints on the ground of
--- bar-like from the pictures of the ground that RecoilEngine's ground drawer keeps for the
--- game: its depth, the direction it faces and its colour. The game gives every unit lamps:
--- the test checks from three views, two of them after the camera was moved, that the lamp
--- of the commander lights the ground before the commander and no ground far from it. The
--- game darkens, with slanted lines, the ground the player does not see: the test checks
--- from three views that the lines begin where the commander's radar ends, and that
--- nothing is darkened beyond the edges of the map. The game lays a green sheet over what
--- a radar tower would cover while the player chooses where to build one: the test checks
--- that the sheet covers the whole of a near view, that its rings are circles around the
--- tower's place, that it leaves the commander untinted, and, from above the map, that it
--- is the disc of the radar's reach. Last it reads those pictures themselves, through a
--- part of the game's interface that shows them, and checks that they hold the ground
--- alone, also where the commander stands. The checks are in tests/bar_sight.lua,
--- tests/bar_radar.lua and tests/bar_buffers.lua; the frames are saved under test_run/.
--- The test names the parts of the game's interface it relies on and fails by name when
--- the match starts without one of them. In the program without the OpenGL layer the game
--- draws nothing, and the test only checks that the match starts. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")
local view = require("tests.bar_view")
local sight = require("tests.bar_sight")
local radar = require("tests.bar_radar")
local buffers = require("tests.bar_buffers")

--- The length of a side of the map, in world units. 02-12-2026
local MAP_SIDE = 4096

--- The parts of the game's interface the test looks at the work of: the lamps of the units,
--- the darkening of the unseen ground, and what a radar tower would cover. 02-12-2026
local RELIED = {"gfx_deferred_rendering_gl4.lua", "gfx_fog_diaglines_gl4.lua",
        "gui_sensor_ranges_radar_preview.lua"}

--- The place of the window the commander is brought to before a radar tower is placed, the
--- height above the ground the camera is brought under for a near view, and the height it
--- is taken above for a wide view, from where ground beyond the commander's radar is seen.
--- 02-12-2026
local RADAR_AIM = {440, 300}
local NEAR_HEIGHT = 900
local WIDE_HEIGHT = 2600

--- Checks the lamp of the commander from three views: from near, from there after the
--- arrows carried the camera to the side, and from higher up after the wheel took it
--- there. 02-12-2026
local function check_lights(game, script, commander)
    local x, z = commander.x, commander.z
    view.zoom(game, script, x, z, 1, NEAR_HEIGHT)
    sight.check_light(game, view.look(game, script, x, z, {560, 200}, "bar_sight_light_near"),
            commander, "from near")
    sight.check_light(game, view.look(game, script, x, z, {820, 260},
            "bar_sight_light_moved"), commander, "after the camera moved")
    view.zoom(game, script, x, z, -1, NEAR_HEIGHT + 500)
    sight.check_light(game, view.look(game, script, x, z, {640, 260},
            "bar_sight_light_higher"), commander, "from higher up")
end

--- Checks the darkening of the unseen ground from three views of the usual camera, each
--- wide enough to show the ground beyond the commander's radar and beyond two edges of the
--- map: one with the commander in the middle of the window, and two more after the arrows
--- carried the camera on. 02-12-2026
local function check_fog(game, script, commander)
    local x, z = commander.x, commander.z
    view.zoom(game, script, x, z, -1, WIDE_HEIGHT)
    for _, to in ipairs({{"wide", 640, 330}, {"moved", 700, 300}, {"moved_again", 620, 370}}) do
        local picture = view.look(game, script, x, z, {to[2], to[3]}, "bar_sight_fog_" .. to[1])
        sight.check_fog_lines(game, picture, MAP_SIDE, "fog " .. to[1])
    end
end

--- Checks the sheet of a radar tower the player is about to place: from a near view with
--- the tower's place in the middle of the free part of the window and the commander left
--- of it, and from above the map with the place in the middle of the map. Recoil gets its
--- usual camera back afterwards. 02-12-2026
local function check_radar(game, script, commander)
    view.zoom(game, script, commander.x, commander.z, 1, NEAR_HEIGHT)
    local before = view.look(game, script, commander.x, commander.z, RADAR_AIM,
            "bar_sight_radar_before")

    script.inside = true
    local site_x = math.floor(commander.x / 16) * 16 + 320
    local site_z = math.floor(commander.z / 16) * 16 + 48
    radar.choose_radar(game, script, commander, site_x, site_z)
    local near = view.shot(game, "bar_sight_radar_near")
    local width, height = game.input.window_size()
    local body = game.camera_ctl.cam:project(commander.x, commander.y + commander.height / 2,
            commander.z, width, height)
    radar.check_sheet_covers(near, {script.mouse, body})
    radar.check_rings(game, near, site_x, site_z, commander)
    radar.check_unit_untinted(game, before, near, commander)

    view.use_camera(game, view.OVERVIEW_CAMERA)
    radar.point_at(game, script, MAP_SIDE / 2, MAP_SIDE / 2)
    radar.check_disc(game, view.shot(game, "bar_sight_radar_overview"), MAP_SIDE / 2,
            MAP_SIDE / 2, MAP_SIDE)
    view.use_camera(game, view.USUAL_CAMERA)
end

--- Checks the pictures the game reads the ground from themselves, through the part of the
--- game's interface that shows them: the values that are one on all of the ground, and
--- that the direction and the colour of the ground are the ground's also where the
--- commander stands. 02-12-2026
local function check_pictures(game, script, commander)
    local x, z = commander.x, commander.z
    view.zoom(game, script, x, z, 1, NEAR_HEIGHT)
    buffers.show(game, script)
    local picture = view.look(game, script, x, z, {1200, 110}, "bar_sight_pictures_direction")
    buffers.check_values(picture)
    buffers.check_alone(game, picture, buffers.NORMAL, commander,
            "the picture of the ground's direction")
    buffers.check_alone(game, view.look(game, script, x, z, {1200, 460},
            "bar_sight_pictures_colour"), buffers.COLOUR, commander,
            "the picture of the ground's colour")
    buffers.hide(game, script)
end

return function(game)
    local script = harness.start(game)
    script.inside = false
    if vc.gl_layer_present() then
        ground.rely_on(RELIED)
    end
    local commander = view.start(game)
    if not vc.gl_layer_present() or not commander then
        return harness.passed()
    end
    harness.frames(game, 1, 0.016)
    ground.check_relied()
    check_lights(game, script, commander)
    check_fog(game, script, commander)
    check_radar(game, script, commander)
    check_pictures(game, script, commander)
    return harness.passed()
end
