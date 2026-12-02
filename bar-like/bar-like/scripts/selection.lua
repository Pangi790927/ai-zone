--- @file selection.lua
--- This module selects the things of the world with the mouse while the camera is unlocked.
--- Pressing the left button and dragging draws a rectangle, and releasing it selects the things
--- inside; a press and release in one place selects the thing under the cursor. Holding Control
--- adds to the selection instead of replacing it. 01-12-2026

local vc = require("virt_composer")
local input = require("scripts.input")
local world = require("scripts.world")

local selection = {}

--- The rectangle being dragged, as {x0, y0, x1, y1} from where the button went down to where the
--- cursor is, or nil when no drag is going on. 29-11-2026
selection.drag = nil

--- A drag that stays within this many units of its start counts as a click. 29-11-2026
local CLICK_SLACK = 4

--- A click selects a thing when it lands within this many units of it, however far and small
--- the thing is drawn. 29-11-2026
local MIN_PICK_RADIUS = 10

--- Answers where the middle of a thing is drawn, and how far around it a click still counts, or
--- nil when the thing is behind the camera. 01-12-2026
local function thing_on_screen(cam, thing, width, height)
    local _, tall = world.size(thing)
    local base = cam:project(thing.x, thing.y, thing.z, width, height)
    local top = cam:project(thing.x, thing.y + tall, thing.z, width, height)
    if base[3] == 0 or top[3] == 0 then
        return nil
    end
    local radius = math.max(MIN_PICK_RADIUS, math.abs(base[2] - top[2]) * 0.75)
    return (base[1] + top[1]) / 2, (base[2] + top[2]) / 2, radius
end

--- Answers the thing drawn nearest to the place (x, y), if one is near enough to count.
--- 01-12-2026
local function thing_at(cam, x, y, width, height)
    local best, best_dist = nil, math.huge
    for _, thing in ipairs(world.things()) do
        local sx, sy, radius = thing_on_screen(cam, thing, width, height)
        if sx then
            local dist = math.sqrt((sx - x) ^ 2 + (sy - y) ^ 2)
            if dist <= radius and dist < best_dist then
                best, best_dist = thing, dist
            end
        end
    end
    return best
end

--- Selects the things whose middle is drawn inside the rectangle. 01-12-2026
local function select_in_rect(cam, rect, width, height)
    for _, thing in ipairs(world.things()) do
        local sx, sy = thing_on_screen(cam, thing, width, height)
        if sx and sx >= rect[1] and sx <= rect[3] and sy >= rect[2] and sy <= rect[4] then
            thing.selected = true
        end
    end
end

--- rect answers the rectangle being dragged with its corners in order, or nil when there is no
--- drag. 29-11-2026
--- @return A table {left, top, right, bottom}, or nil.
function selection.rect()
    local drag = selection.drag
    if not drag then
        return nil
    end
    return {
        math.min(drag[1], drag[3]), math.min(drag[2], drag[4]),
        math.max(drag[1], drag[3]), math.max(drag[2], drag[4]),
    }
end

--- Ends the drag and selects what it asked for. 29-11-2026
local function finish_drag(cam)
    local rect = selection.rect()
    local width, height = input.window_size()
    if not input.key_down(vc.GLFW_KEY_LEFT_CONTROL) then
        for _, thing in ipairs(world.things()) do
            thing.selected = false
        end
    end
    if rect[3] - rect[1] <= CLICK_SLACK and rect[4] - rect[2] <= CLICK_SLACK then
        local thing = thing_at(cam, selection.drag[3], selection.drag[4], width, height)
        if thing then
            thing.selected = true
        end
    else
        select_in_rect(cam, rect, width, height)
    end
    selection.drag = nil
end

--- update follows the mouse for one frame. While the camera is locked there is no cursor to
--- select with, so a drag in progress is dropped. 29-11-2026
--- @param cam     The camera the world is drawn from.
--- @param locked  True while the mouse turns the camera.
function selection.update(cam, locked)
    if locked then
        selection.drag = nil
        return
    end
    local x, y = input.mouse_pos()
    if input.mouse_down(vc.GLFW_MOUSE_BUTTON_LEFT) then
        if selection.drag then
            selection.drag[3], selection.drag[4] = x, y
        else
            selection.drag = {x, y, x, y}
        end
    elseif selection.drag then
        finish_drag(cam)
    end
end

return selection
