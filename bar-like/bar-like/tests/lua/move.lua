--- @file move.lua
--- This test sends a selected squad to a place with a click of the right button and checks that
--- every troop of it slides to rest on its own goal, in the arrangement the squad stood in, and
--- that nothing else moves. It saves a frame from the middle of the trip and one from its end.
--- 29-11-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

local LEFT = vc.GLFW_MOUSE_BUTTON_LEFT
local RIGHT = vc.GLFW_MOUSE_BUTTON_RIGHT

--- Where the squad is sent, in world units. 29-11-2026
local TARGET_X, TARGET_Z = 9.0, 4.0

--- Answers the place of every troop as a list of {x, z}, in the order of the game's list.
--- 29-11-2026
local function places(game)
    local list = {}
    for i, troop in ipairs(game.troops.list) do
        list[i] = {troop.x, troop.z}
    end
    return list
end

--- Answers the middle of the troops of a team as they stood in `before`. 29-11-2026
local function team_middle(game, before, team)
    local x, z, count = 0, 0, 0
    for i, troop in ipairs(game.troops.list) do
        if troop.team == team then
            x, z, count = x + before[i][1], z + before[i][2], count + 1
        end
    end
    return x / count, z / count
end

--- Checks that a place of the window and the point of the ground drawn there answer each other.
--- 29-11-2026
local function check_ground_point(game)
    local cam = game.camera_ctl.cam
    local width, height = game.input.window_size()
    local ground = game.map.ground
    local on_screen = cam:project(TARGET_X, game.map.height(TARGET_X, TARGET_Z), TARGET_Z, width,
            height)
    local point = cam:ground_point(on_screen[1], on_screen[2], width, height, ground)
    harness.check(point[3] == 1, "the target is ground, not sky")
    harness.check(math.abs(point[1] - TARGET_X) < 0.01 and math.abs(point[2] - TARGET_Z) < 0.01,
            "ground_point answers the point that project was given")
    --- Looking up, the middle of the window shows sky. 29-11-2026
    local pitch = cam.pitch
    cam.pitch = 0.3
    harness.check(cam:ground_point(width / 2, height / 2, width, height, ground)[3] == 0,
            "a camera that looks up sees sky in the middle of the window")
    cam.pitch = pitch
    return on_screen[1], on_screen[2]
end

--- Runs steps of the simulation until no troop moves, at most `limit` of them, and answers how
--- many it ran. 29-11-2026
local function run_until_still(game, limit)
    for frame = 1, limit do
        harness.frames(game, 1, game.sim.STEP)
        local moving = 0
        for _, troop in ipairs(game.troops.list) do
            if troop.moving then moving = moving + 1 end
        end
        if moving == 0 then
            return frame
        end
    end
    return limit
end

--- Checks where every troop ended: a troop of the team on its own goal and at rest, any other
--- troop where it was. 29-11-2026
local function check_arrival(game, before, team)
    local mid_x, mid_z = team_middle(game, before, team)
    for i, troop in ipairs(game.troops.list) do
        local want_x, want_z = before[i][1], before[i][2]
        if troop.team == team then
            want_x, want_z = TARGET_X + before[i][1] - mid_x, TARGET_Z + before[i][2] - mid_z
        end
        harness.check(math.abs(troop.x - want_x) < 0.02 and math.abs(troop.z - want_z) < 0.02,
                string.format("troop %d rests at %.2f, %.2f; got %.2f, %.2f", i, want_x, want_z,
                        troop.x, troop.z))
        harness.check(troop.vx == 0 and troop.vz == 0, "troop " .. i .. " is at rest")
    end
end

return function(game)
    local script = harness.start(game)
    local target_sx, target_sy = check_ground_point(game)
    local before = places(game)

    harness.click(game, RIGHT, target_sx, target_sy)
    harness.check(run_until_still(game, 5) == 1, "an order with nothing selected moves nothing")

    local left, top, right, bottom = harness.team_bounds(game, 0)
    harness.drag(game, LEFT, left, top, right, bottom)
    harness.check(game.troops.selected_count() == 9, "the 9 troops of team 0 are selected")
    harness.click(game, RIGHT, target_sx, target_sy)
    harness.check(game.troops.list[1].moving, "the order sets the squad moving")

    local frame_before = game.sim.frame
    harness.frames(game, 30, game.sim.STEP, "test_run/move_midway.ppm")
    harness.check(game.sim.frame == frame_before + 30, "a second of frames is 30 steps")
    local speed = math.sqrt(game.troops.list[1].vx ^ 2 + game.troops.list[1].vz ^ 2)
    harness.check(math.abs(speed - vc.mover_top_speed()) < 0.1,
            string.format("a troop far from its goal travels at top speed: got %.3f", speed))

    local steps = run_until_still(game, 300)
    harness.check(steps < 300, "the squad comes to rest within ten seconds")
    check_arrival(game, before, 0)
    harness.frames(game, 1, game.sim.STEP, "test_run/move_done.ppm")
    return harness.passed()
end
