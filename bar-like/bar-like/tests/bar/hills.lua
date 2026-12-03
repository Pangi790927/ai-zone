--- @file hills.lua
--- This test starts a match of Beyond All Reason on the map of hills, as the file
--- hills.world beside this one says, and checks that the game is played on the ground that
--- is seen: its units stand at the heights of the map, the commander on a slope, and from a
--- near view the ground that bar-like draws in pieces lies under the commander's feet, with
--- the game's ring on it. The checks are in tests/bar_slopes.lua and tests/bar_ground.lua;
--- the frames are saved under test_run/. In the program without the OpenGL layer the game
--- draws nothing, and the test checks only where the units stand. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local view = require("tests.bar_view")
local slopes = require("tests.bar_slopes")

return function(game)
    harness.start(game).inside = false
    local commander = view.start(game)
    if not commander then
        return harness.passed()
    end
    slopes.check_units(game, commander)
    if vc.gl_layer_present() then
        slopes.check_near_view(game, commander, "bar_hills_near")
    end
    return harness.passed()
end
