--- @file map.lua
--- This test checks the mock map: that the ground is not flat, that it has no edges, that it
--- does not jump, and that the troops stand on it before and after they travel. It also checks
--- that the flat map has one height everywhere. It saves one frame as a picture. 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

--- The places the grounds are asked about: near, far, and very far from the origin. 01-12-2026
local PLACES = {{0, 0}, {-250, 310}, {1e7, -3e7}, {-9e11, 4e11}}

--- Checks that a flat map answers its level at every place. 01-12-2026
local function check_flat_map()
    local flat = vc.flat_map_create(100)
    for _, place in ipairs(PLACES) do
        harness.check(flat:height(place[1], place[2]) == 100,
                string.format("the flat map is at its level at %g, %g", place[1], place[2]))
    end
end

--- Checks that the ground answers sensibly around one place: within the height the mock keeps
--- to, and without a jump between two near points. 30-11-2026
local function check_ground_at(map, x, z)
    local here, near = map.height(x, z), map.height(x + 0.01, z + 0.01)
    harness.check(here == here and math.abs(here) <= 1.7,
            string.format("the ground at %g, %g is within the mock's hills: got %s", x, z, here))
    harness.check(math.abs(near - here) < 0.01,
            string.format("the ground does not jump near %g, %g", x, z))
end

--- Checks that every troop stands on the ground. 30-11-2026
local function check_troops_on_ground(game, when)
    for i, troop in ipairs(game.troops.list) do
        harness.check(math.abs(troop.y - game.map.height(troop.x, troop.z)) < 1e-9,
                "troop " .. i .. " stands on the ground " .. when)
    end
end

return function(game)
    harness.start(game)
    local map = game.map
    harness.check(math.abs(map.height(0, 0) - map.height(20, -10)) > 0.5, "the ground is not flat")
    for _, place in ipairs(PLACES) do
        check_ground_at(map, place[1], place[2])
    end
    check_flat_map()

    check_troops_on_ground(game, "at the start")
    local troop = game.troops.list[1]
    local start_y = troop.y
    troop:set_goal(troop.x + 12, troop.z + 7)
    harness.frames(game, 150, game.sim.STEP)
    harness.check(not troop.moving, "the troop arrives")
    harness.check(math.abs(troop.y - start_y) > 0.05, "the troop ends at another height")
    check_troops_on_ground(game, "after the trip")

    harness.frames(game, 1, game.sim.STEP, "test_run/map.ppm")
    return harness.passed()
end
