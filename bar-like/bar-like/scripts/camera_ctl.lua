--- @file camera_ctl.lua
--- This module moves the camera from the player's input. W, A, S and D move it level with the
--- ground, Space raises it and Shift lowers it, in both of its modes. E switches the mode: while
--- locked the cursor is hidden and the mouse turns the camera, as in a creative-mode game; while
--- unlocked the cursor is free and the camera keeps the direction it had, as in a strategy game.
--- 29-11-2026

local vc = require("virt_composer")
local input = require("scripts.input")

local camera_ctl = {}

--- The camera the game is drawn from; init makes it. 29-11-2026
camera_ctl.cam = nil

--- True while the mouse turns the camera. 29-11-2026
camera_ctl.locked = false

--- The world units the camera moves in one second; init sets it for the world that is shown.
--- 01-12-2026
camera_ctl.move_speed = 0.0

--- The radians the camera turns for one unit of mouse travel. 29-11-2026
camera_ctl.turn_speed = 0.0025

--- Where the cursor was at the last frame, while locked; nil right after locking, so that the
--- first frame does not turn by the jump the cursor makes. 29-11-2026
local last_mouse = nil

--- init makes the camera and places it as the world asks. 01-12-2026
--- @param view  Where the camera starts and how it moves; see world.view.
function camera_ctl.init(view)
    local cam = vc.camera_create()
    cam.x, cam.y, cam.z = view.x, view.y, view.z
    cam.pitch = view.pitch
    cam.znear, cam.zfar = view.znear, view.zfar
    camera_ctl.move_speed = view.move_speed
    camera_ctl.cam = cam
    camera_ctl.set_locked(false)
end

--- set_locked switches between the two modes. 29-11-2026
--- @param locked  True for the mode where the mouse turns the camera.
function camera_ctl.set_locked(locked)
    camera_ctl.locked = locked
    last_mouse = nil
    input.set_cursor_locked(locked)
end

--- Answers 1 when the first key is held, -1 when the second is, and 0 for both or none.
--- 29-11-2026
local function axis(positive_key, negative_key)
    local value = 0
    if input.key_down(positive_key) then value = value + 1 end
    if input.key_down(negative_key) then value = value - 1 end
    return value
end

--- Moves the camera by what the movement keys ask for dt seconds. 29-11-2026
local function update_position(dt)
    local forward = axis(vc.GLFW_KEY_W, vc.GLFW_KEY_S)
    local right = axis(vc.GLFW_KEY_D, vc.GLFW_KEY_A)
    local up = axis(vc.GLFW_KEY_SPACE, vc.GLFW_KEY_LEFT_SHIFT)
    --- A diagonal is as fast as a straight line. 29-11-2026
    if forward ~= 0 and right ~= 0 then
        forward, right = forward * 0.7071, right * 0.7071
    end
    local step = camera_ctl.move_speed * dt
    camera_ctl.cam:move(forward * step, right * step, up * step)
end

--- Turns the camera by how far the mouse travelled since the last frame. 29-11-2026
local function update_direction()
    local x, y = input.mouse_pos()
    if last_mouse then
        local speed = camera_ctl.turn_speed
        camera_ctl.cam:turn((x - last_mouse[1]) * speed, (last_mouse[2] - y) * speed)
    end
    last_mouse = {x, y}
end

--- update applies one frame of input to the camera. 29-11-2026
--- @param dt  The seconds that passed since the last frame.
function camera_ctl.update(dt)
    if input.key_pressed(vc.GLFW_KEY_E) then
        camera_ctl.set_locked(not camera_ctl.locked)
    end
    update_position(dt)
    if camera_ctl.locked then
        update_direction()
    end
end

return camera_ctl
