--- @file world_own.lua
--- This module is the world of the game of bar-like itself, as scripts/world.lua asks for it:
--- the mock map, the troops and the mock mover. 01-12-2026

local map = require("scripts.map")
local troops = require("scripts.troops")
local sim = require("scripts.sim")

local own = {}

--- The camera starts above the ground and looks down at the origin. 01-12-2026
own.view = {x = 0.0, y = 12.0, z = 18.0, pitch = -0.55, move_speed = 14.0, znear = 0.1,
        zfar = 2000.0}

--- The grid reaches 32 cells to each side of the origin, each cell one unit wide. 01-12-2026
own.grid = {x = 0.0, z = 0.0, half_cells = 32, cell = 1.0}

--- The ground has the colour the picture is cleared to, so that only the grid tells it from
--- what lies beyond it. 02-12-2026
own.ground_colour = nil

function own.init()
    map.init()
    troops.spawn_demo()
end

function own.ground()
    return map.ground
end

function own.things()
    return troops.list
end

--- Every troop is drawn as a box. 01-12-2026
function own.boxes()
    return troops.list
end

--- The player steers this world with the keys and the mouse of bar-like. 01-12-2026
own.has_interface = false

function own.look()
end

--- Every troop has the same size. 01-12-2026
function own.size()
    return troops.width, troops.height
end

function own.advance(dt)
    sim.advance(dt)
end

function own.move(group, x, z)
    troops.move(group, x, z)
end

--- This world goes on until the player leaves. 01-12-2026
function own.ended()
    return false
end

function own.stop()
end

return own
