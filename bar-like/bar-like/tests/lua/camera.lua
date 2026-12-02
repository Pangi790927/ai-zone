--- @file camera.lua
--- This test checks the matrices of the camera on the ground of the world, without a match:
--- a place of the window and the point of the ground drawn there answer each other, and a
--- camera that looks up sees sky. 02-12-2026

local harness = require("tests.harness")

--- Where the point of the ground that is looked for lies from the camera, in world units:
--- to its right and ahead of it. 02-12-2026
local RIGHT, AHEAD = 9.0, 14.0

return function(game)
    harness.look_from_near(game)
    local cam, ground = game.world.camera(), game.world.ground()
    local width, height = game.input.window_size()
    local x, z = cam.x + RIGHT, cam.z - AHEAD
    local on_screen = cam:project(x, ground:height(x, z), z, width, height)
    local point = cam:ground_point(on_screen[1], on_screen[2], width, height, ground)
    harness.check(point[3] == 1, "the target is ground, not sky")
    harness.check(math.abs(point[1] - x) < 0.01 and math.abs(point[2] - z) < 0.01,
            string.format("ground_point answers the point that project was given: %.4f, %.4f "
                    .. "for %.4f, %.4f", point[1], point[2], x, z))
    cam.pitch = 0.3
    harness.check(cam:ground_point(width / 2, height / 2, width, height, ground)[3] == 0,
            "a camera that looks up sees sky in the middle of the window")
    return harness.passed()
end
