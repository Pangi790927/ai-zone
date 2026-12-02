--- @file selection.lua
--- This test selects troops with a scripted mouse: one by a click, a squad by a dragged
--- rectangle, and more with Control held. It saves two frames as pictures under test_run/, one
--- in the middle of the drag and one after it. 29-11-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

local LEFT = vc.GLFW_MOUSE_BUTTON_LEFT

--- Answers how many troops of a team are selected. 29-11-2026
local function selected_in_team(game, team)
    local count = 0
    for _, troop in ipairs(game.troops.list) do
        if troop.team == team and troop.selected then count = count + 1 end
    end
    return count
end

return function(game)
    local script = harness.start(game)
    local troops = game.troops
    harness.check(#troops.list == 23, "the game starts with 23 troops")
    harness.check(troops.selected_count() == 0, "no troop starts selected")

    local first = troops.list[1]
    local first_x, first_y = harness.troop_place(game, first)
    harness.click(game, LEFT, first_x, first_y)
    harness.check(first.selected, "a click on a troop selects it")
    harness.check(troops.selected_count() == 1, "a click selects one troop only")

    harness.click(game, LEFT, 5, 5)
    harness.check(troops.selected_count() == 0, "a click on empty ground clears the selection")

    local left, top, right, bottom = harness.team_bounds(game, 1)
    harness.drag(game, LEFT, left, top, right, bottom, "test_run/selection_drag.ppm")
    harness.check(selected_in_team(game, 1) == 8, "a rectangle around team 1 selects its 8")
    harness.check(troops.selected_count() == 8, "the rectangle selects nothing else")

    script.keys[vc.GLFW_KEY_LEFT_CONTROL] = true
    harness.click(game, LEFT, first_x, first_y)
    script.keys[vc.GLFW_KEY_LEFT_CONTROL] = nil
    harness.check(troops.selected_count() == 9, "a click with Control adds to the selection")

    harness.frames(game, 1, 0.016, "test_run/selection_done.ppm")
    return harness.passed()
end
