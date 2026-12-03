--- @file roam.lua
--- This test takes the camera of a match of Beyond All Reason everywhere on the map of
--- hills, as the file roam.world beside this one says. The map has no edges, and the camera
--- is not held inside the rectangle RecoilEngine plays on. With the scripted keys and mouse
--- alone, as a player has them, the camera leaves the rectangle past two of its edges,
--- zooms, turns and tilts out there, and comes back to the commander. The wheel then takes
--- it up to the greatest height of bar-like, 240,000 world units, and no higher; from
--- there the ground fills the window without a hole and without flicker, and the wheel
--- brings the camera down again, to where it draws from and to the distances it always
--- had. It does not jump where it crosses an edge of the rectangle. Brought to places
--- 20,000 and 200,000 world units from the rectangle, in four directions, it stands above
--- the ground of each place and shows that ground, the picture stays still and whole at
--- the farthest of them, and the wheel zooms toward the ground under the mouse out there.
--- The other cameras a player can choose go there and rise as high too. The checks are in
--- tests/bar_roam.lua and tests/bar_roam_far.lua; the frames are saved under test_run/.
--- The keyboard and the mouse reach Recoil through the OpenGL layer, and in the program
--- without the layer the game draws nothing, so there the test only checks that the match
--- starts. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")
local view = require("tests.bar_view")
local roam = require("tests.bar_roam")
local far = require("tests.bar_roam_far")

--- The length of a side of the rectangle RecoilEngine plays on, in world units. 02-12-2026
local MAP_SIDE = 4096

--- The places the camera is brought to, counted as Recoil counts a place, from the corner
--- of the rectangle: 20,000 world units beyond its east and its west edge, and 200,000
--- beyond its north edge, beyond its south-east corner and beyond its north-west corner.
--- Three of them have a negative x or z. 02-12-2026
local PLACES = {
    {name = "20,000 units east", x = MAP_SIDE + 20000, z = 1800},
    {name = "20,000 units west", x = -20000, z = 2600},
    {name = "200,000 units north", x = 2200, z = -200000},
    {name = "200,000 units south-east", x = MAP_SIDE + 200000, z = MAP_SIDE + 200000},
    {name = "200,000 units north-west", x = -200000, z = -200000},
}

return function(game)
    local script = harness.start(game)
    script.inside = false
    if vc.gl_layer_present() then
        ground.rely_on({})
    end
    local commander = view.start(game)
    if not vc.gl_layer_present() or not commander then
        return harness.passed()
    end
    harness.check(ground.wait_for_camera(game), "Recoil's camera rests when the match begins")
    roam.check_keys(game, script, commander, "bar_roam_keys")
    roam.check_highest(game, script, commander, "bar_roam_highest")
    roam.check_reach_near(game, MAP_SIDE)
    far.check_edge(game, MAP_SIDE)
    far.check_far(game, script, PLACES, MAP_SIDE, "bar_roam_far")
    far.check_steady(game, script, PLACES[#PLACES], "bar_roam_steady")
    harness.check(vc.recoil_look_at(PLACES[1].x, PLACES[1].z), "Recoil takes a place to look at")
    harness.check(ground.wait_for_camera(game), "the camera rests at " .. PLACES[1].name)
    far.check_zoom_to_mouse(game, script, PLACES[1])
    far.check_overview(game, script, MAP_SIDE)
    far.check_other_cameras(game, script, PLACES[2])
    return harness.passed()
end
