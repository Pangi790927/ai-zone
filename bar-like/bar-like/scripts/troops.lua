--- @file troops.lua
--- This module holds the troops of the game. For now they are a few squads of small boxes that
--- stand on the ground, there to be selected and sent to a place. 30-11-2026

local vc = require("virt_composer")
local map = require("scripts.map")

local troops = {}

--- Every troop of the game, in the order they were made. 29-11-2026
troops.list = {}

--- The size of a troop's box, in world units. 29-11-2026
troops.width = 0.6
troops.height = 1.0

--- The colour of each team, by team number, and the colour of a selected troop. 29-11-2026
troops.team_colors = {
    [0] = {0.25, 0.45, 0.95},
    [1] = {0.90, 0.30, 0.25},
    [2] = {0.30, 0.75, 0.40},
}
troops.selected_color = {1.0, 0.85, 0.2}

--- Makes a squad of rows x cols troops of one team, centred on (cx, cz), `gap` units apart.
--- 29-11-2026
local function spawn_squad(team, cx, cz, rows, cols, gap)
    for row = 0, rows - 1 do
        for col = 0, cols - 1 do
            local x = cx + (col - (cols - 1) / 2) * gap
            local z = cz + (row - (rows - 1) / 2) * gap
            table.insert(troops.list, vc.troop_create(x, map.height(x, z), z, team))
        end
    end
end

--- spawn_demo makes the three squads the game starts with. 29-11-2026
function troops.spawn_demo()
    spawn_squad(0, -7.0, -2.0, 3, 3, 1.5)
    spawn_squad(1, 6.0, -5.0, 2, 4, 1.5)
    spawn_squad(2, 1.0, 5.0, 2, 3, 2.0)
end

--- move sends troops to a place on the ground. They keep the arrangement they stand in: the
--- middle of the group goes to the place, and each troop keeps its offset from the middle.
--- 29-11-2026
--- @param group  A list of troops.
--- @param x, z   The place, in world units.
function troops.move(group, x, z)
    if #group == 0 then
        return
    end
    local mid_x, mid_z = 0, 0
    for _, troop in ipairs(group) do
        mid_x, mid_z = mid_x + troop.x, mid_z + troop.z
    end
    mid_x, mid_z = mid_x / #group, mid_z / #group
    for _, troop in ipairs(group) do
        troop:set_goal(x + troop.x - mid_x, z + troop.z - mid_z)
    end
end

--- color answers the colour a troop is drawn with: the selection colour when it is selected and
--- its team's colour otherwise. 29-11-2026
--- @param troop  A troop of the list.
--- @return A table {r, g, b}.
function troops.color(troop)
    if troop.selected then
        return troops.selected_color
    end
    return troops.team_colors[troop.team] or {0.7, 0.7, 0.7}
end

--- selected_count answers how many troops are selected. 29-11-2026
function troops.selected_count()
    local count = 0
    for _, troop in ipairs(troops.list) do
        if troop.selected then count = count + 1 end
    end
    return count
end

return troops
