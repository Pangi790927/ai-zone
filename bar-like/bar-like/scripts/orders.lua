--- @file orders.lua
--- This module turns the player's input into orders for the selected things of the world. For
--- now there is one order: a click of the right button on the ground, while the camera is
--- unlocked, sends the selected things there. 01-12-2026

local vc = require("virt_composer")
local input = require("scripts.input")
local world = require("scripts.world")

local orders = {}

--- Answers the list of the selected things. 01-12-2026
local function selected_things()
    local group = {}
    for _, thing in ipairs(world.things()) do
        if thing.selected then
            table.insert(group, thing)
        end
    end
    return group
end

--- update gives the orders that this frame's input asks for. While the camera is locked there
--- is no cursor to point with, so no order is given. 29-11-2026
--- @param cam     The camera the world is drawn from.
--- @param locked  True while the mouse turns the camera.
function orders.update(cam, locked)
    local clicked = input.mouse_pressed(vc.GLFW_MOUSE_BUTTON_RIGHT)
    if locked or not clicked then
        return
    end
    local x, y = input.mouse_pos()
    local width, height = input.window_size()
    local point = cam:ground_point(x, y, width, height, world.ground())
    if point[3] ~= 0 then
        world.move(selected_things(), point[1], point[2])
    end
end

return orders
