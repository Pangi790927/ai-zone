--- @file far.lua
--- This test looks at a match of Beyond All Reason from afar and beyond the edges of the
--- map. RecoilEngine's fog fades what is drawn toward one colour by its distance from the
--- eye. The flat map puts its fog beyond everything that is drawn: the test checks that the
--- commander and the ground beside it then keep their colours when the camera is taken
--- high up. It then sets the fog Recoil gives a map that names none, and checks that the
--- ground and the commander on it fade alike, by Recoil's formula. Beyond the edges of the
--- map the game draws a ground of its own, eight mirrored copies of the map: the test
--- looks at the four corners, where three copies meet, and checks that every copy has the
--- shade the game's formula gives for flat ground, so that no border between two copies
--- shows. Last it switches on a part of the game's interface that shows the pictures the
--- game reads the ground from, and checks that those hold the game's own ground beyond an
--- edge of the map too, which the game draws into them when RecoilEngine's ground drawer
--- sends it the event for that. The checks are in tests/bar_far.lua and
--- tests/bar_buffers.lua; the frames are saved under test_run/. In the program without the
--- OpenGL layer the game draws nothing, and the test only checks that the match starts.
--- 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")
local view = require("tests.bar_view")
local buffers = require("tests.bar_buffers")
local far = require("tests.bar_far")

--- The length of a side of the map, in world units. 02-12-2026
local MAP_SIDE = 4096

--- The part of the game's interface the test looks at the work of: the game's own ground
--- beyond the map. 02-12-2026
local RELIED = {"map_edge_extension2.lua"}

--- The heights above the ground the camera is brought under for a near view and taken
--- above for a far one and for a view of a corner of the map. 02-12-2026
local NEAR_HEIGHT, FAR_HEIGHT, CORNER_HEIGHT = 900, 3000, 2600

--- The fog the flat map names, which lies beyond everything that is drawn, and the one
--- Recoil gives a map that names none, each as the parts of the farthest distance drawn at
--- which it begins and ends. 02-12-2026
local MAP_FOG, DEFAULT_FOG = {1.99, 2.0}, {0.1, 1.0}

--- How far the colour of the commander's body may be from what is expected, of 255: seen
--- from afar it is a few pixels, which mix its plates with its shade. 02-12-2026
local UNIT_BOUND = 30

--- Checks the fog from near and from afar, with the commander in the middle of the window.
--- 02-12-2026
local function check_fog(game, script, commander)
    local x, z = commander.x, commander.z
    view.zoom(game, script, x, z, 1, NEAR_HEIGHT)
    local near = {far.look_at_unit(game, view.look(game, script, x, z, {640, 340},
            "bar_far_near"), commander)}
    view.zoom(game, script, x, z, -1, FAR_HEIGHT)
    local clear = {far.look_at_unit(game, view.look(game, script, x, z, {640, 340},
            "bar_far_clear"), commander)}
    far.check_unfogged(near, clear, UNIT_BOUND)

    harness.check(vc.recoil_fog(DEFAULT_FOG[1], DEFAULT_FOG[2]), "Recoil takes a fog")
    harness.frames(game, 10, 0.016)
    local misty = {far.look_at_unit(game, view.shot(game, "bar_far_fogged"), commander)}
    far.check_fogged(game, commander, clear, misty, DEFAULT_FOG, UNIT_BOUND)
    vc.recoil_fog(MAP_FOG[1], MAP_FOG[2])
    harness.frames(game, 10, 0.016)
end

--- Checks the game's own ground at the four corners of the map, each brought to the middle
--- of the window. 02-12-2026
local function check_corners(game, script, commander)
    view.zoom(game, script, commander.x, commander.z, 1, CORNER_HEIGHT)
    local corners = {{"north-west", 0, 0}, {"south-west", 0, MAP_SIDE},
            {"south-east", MAP_SIDE, MAP_SIDE}, {"north-east", MAP_SIDE, 0}}
    for at, corner in ipairs(corners) do
        local picture = view.look(game, script, corner[2], corner[3], {640, 340},
                "bar_far_corner_" .. at)
        far.check_corner(game, picture, corner[2], corner[3], corner[2] > 0 and 1 or -1,
                corner[3] > 0 and 1 or -1, "the " .. corner[1] .. " corner")
    end
end

--- Checks that the pictures the game reads the ground from hold the game's own ground
--- beyond the east edge of the map. The camera is brought down beside the edge, the part
--- of the game's interface that shows those pictures is switched on, and the edge is
--- brought into the part of the window that shows the direction of the ground and then
--- into the one that shows its colour. 02-12-2026
local function check_pictures_beyond(game, script)
    local z = MAP_SIDE / 4
    view.look(game, script, MAP_SIDE - 300, z, {640, 340}, "bar_far_east")
    view.zoom(game, script, MAP_SIDE - 300, z, 1, NEAR_HEIGHT)
    buffers.show(game, script)
    local shade = math.floor(far.MIRROR + 0.5)
    buffers.check_beyond(game, view.look(game, script, MAP_SIDE, z, {1215, 100},
            "bar_far_pictures_direction"), buffers.NORMAL, MAP_SIDE, buffers.UP, buffers.UP,
            "the picture of the ground's direction")
    buffers.check_beyond(game, view.look(game, script, MAP_SIDE, z, {1215, 450},
            "bar_far_pictures_colour"), buffers.COLOUR, MAP_SIDE, {shade, shade, shade},
            buffers.GREY, "the picture of the ground's colour")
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
    check_fog(game, script, commander)
    check_corners(game, script, commander)
    check_pictures_beyond(game, script)
    return harness.passed()
end
