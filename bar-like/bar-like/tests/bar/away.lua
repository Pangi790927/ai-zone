--- @file away.lua
--- This test starts a match of Beyond All Reason on a part of the map of hills that lies far
--- from the map's origin, as the file away.world beside this one says. RecoilEngine counts
--- every place from the corner of the rectangle it plays on, wherever that rectangle lies on
--- the map. The test checks that the ground of the world is the ground of that part: a
--- map of hills made anew answers, at the place of a unit counted from the map's origin,
--- the height the unit stands at, and another height where the rectangle would lie at the
--- origin. From a near view the ground that is drawn is the ground of that part too: the
--- grid, the game's ring and the commander's feet lie where its heights put them. The
--- checks are in tests/bar_slopes.lua and tests/bar_ground.lua; the frames are saved under
--- test_run/. In the program without the OpenGL layer the game draws nothing, and the test
--- checks only where the units stand. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local view = require("tests.bar_view")
local slopes = require("tests.bar_slopes")

--- How far the ground of the part and the ground at the origin must differ in height under
--- the commander, in world units, for the two to be told apart. 02-12-2026
local APART = 20

--- Checks that the units stand on the part of the map the command line names, asked from a
--- map made anew, and that this is not the height of the part at the map's origin.
--- 02-12-2026
local function check_part(game, commander)
    local place = vc.app_place()
    local map = vc.hill_map_create()
    harness.check(math.abs(place[1]) + math.abs(place[2]) > 10000, string.format("the match "
            .. "is played away from the origin of the map: at %g, %g", place[1], place[2]))
    for _, unit in ipairs(game.world.units()) do
        local there = map:height(unit.x + place[1], unit.z + place[2])
        harness.check(math.abs(unit.y - there) <= 0.5, string.format("unit %d stands on the "
                .. "ground of the part of the map the match is played on: it is at %.2f and "
                .. "the map there at %.2f", unit.id, unit.y, there))
    end
    local at_origin = map:height(commander.x, commander.z)
    print(string.format("away: the commander stands at %.2f; the map is %.2f high at its "
            .. "place counted from the map's origin", commander.y, at_origin))
    harness.check(math.abs(commander.y - at_origin) >= APART, string.format("the part of the "
            .. "map differs from the part at the origin: %.2f and %.2f", commander.y,
            at_origin))
end

return function(game)
    harness.start(game).inside = false
    local commander = view.start(game)
    if not commander then
        return harness.passed()
    end
    check_part(game, commander)
    slopes.check_units(game, commander)
    if vc.gl_layer_present() then
        slopes.check_near_view(game, commander, "bar_away_near")
    end
    return harness.passed()
end
