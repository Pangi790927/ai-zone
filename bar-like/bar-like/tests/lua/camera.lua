--- @file camera.lua
--- This test holds the movement keys and moves the mouse, and checks that the camera goes where
--- the keys say in both modes, and that the mouse turns it only while it is locked, also while a
--- movement key is held. 29-11-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

--- Holds one key for a second of game time and answers how far the camera went on each axis.
--- 29-11-2026
local function travel(game, script, key)
    local cam = game.camera_ctl.cam
    local x, y, z = cam.x, cam.y, cam.z
    script.keys[key] = true
    harness.frames(game, 10, 0.1)
    script.keys[key] = nil
    return cam.x - x, cam.y - y, cam.z - z
end

--- Checks that each movement key moves the camera one second's worth along its own direction.
--- The camera starts with a yaw of 0, so forward is toward -z and right is toward +x. 29-11-2026
local function check_keys(game, script, mode)
    local speed = game.camera_ctl.move_speed
    local wants = {
        {vc.GLFW_KEY_W, 0, 0, -speed, "W"},
        {vc.GLFW_KEY_S, 0, 0, speed, "S"},
        {vc.GLFW_KEY_D, speed, 0, 0, "D"},
        {vc.GLFW_KEY_A, -speed, 0, 0, "A"},
        {vc.GLFW_KEY_SPACE, 0, speed, 0, "Space"},
        {vc.GLFW_KEY_LEFT_SHIFT, 0, -speed, 0, "Shift"},
    }
    for _, want in ipairs(wants) do
        local dx, dy, dz = travel(game, script, want[1])
        harness.near(dx, want[2], mode .. ": x travelled with " .. want[5])
        harness.near(dy, want[3], mode .. ": y travelled with " .. want[5])
        harness.near(dz, want[4], mode .. ": z travelled with " .. want[5])
    end
end

--- Moves the cursor 100 units to the right over two frames and answers how much the yaw grew.
--- 29-11-2026
local function yaw_after_mouse(game, script)
    local cam = game.camera_ctl.cam
    local yaw = cam.yaw
    harness.frames(game, 1, 0.016)
    script.mouse[1] = script.mouse[1] + 100
    harness.frames(game, 1, 0.016)
    return cam.yaw - yaw
end

--- Holds W and moves the cursor in the same frames, and checks that the camera both travelled
--- and turned. 29-11-2026
local function check_turn_while_moving(game, script)
    local cam = game.camera_ctl.cam
    local yaw, z = cam.yaw, cam.z
    script.keys[vc.GLFW_KEY_W] = true
    for _ = 1, 5 do
        script.mouse[1] = script.mouse[1] + 20
        harness.frames(game, 1, 0.1)
    end
    script.keys[vc.GLFW_KEY_W] = nil
    harness.near(cam.yaw - yaw, 100 * game.camera_ctl.turn_speed,
            "locked: the mouse turns the yaw while W is held")
    harness.check(cam.z < z, "locked: W moves the camera while the mouse turns it")
    --- The yaw goes back, so that the checks after this one start from a yaw of 0. 29-11-2026
    cam.yaw = yaw
end

--- Presses E for one frame, which switches the camera's mode. 29-11-2026
local function press_e(game, script)
    script.keys[vc.GLFW_KEY_E] = true
    harness.frames(game, 1, 0.016)
    script.keys[vc.GLFW_KEY_E] = nil
    harness.frames(game, 1, 0.016)
end

return function(game)
    local script = harness.start(game)
    local ctl = game.camera_ctl

    harness.check(not ctl.locked, "the camera starts unlocked")
    check_keys(game, script, "unlocked")
    harness.near(yaw_after_mouse(game, script), 0, "unlocked: the mouse leaves the yaw alone")

    press_e(game, script)
    harness.check(ctl.locked, "E locks the camera")
    check_keys(game, script, "locked")
    harness.near(yaw_after_mouse(game, script), 100 * ctl.turn_speed,
            "locked: the mouse turns the yaw")
    check_turn_while_moving(game, script)

    press_e(game, script)
    harness.check(not ctl.locked, "E unlocks the camera again")
    return harness.passed()
end
