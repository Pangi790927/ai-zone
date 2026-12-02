--- @file world.lua
--- This module is what the scene asks about the world it shows: the ground, the things that
--- stand on it, how time passes in it and how its things are sent somewhere. One of two worlds
--- answers. The game of bar-like itself is scripts/world_own.lua; Beyond All Reason, played on
--- the engine of RecoilEngine inside the program, is scripts/world_bar.lua, and it is the one
--- used when the program was started with --bar. 01-12-2026
---
--- A thing is whatever stands in a world: a troop of bar-like, or a unit of RecoilEngine. The
--- scene reads `x`, `y`, `z` and `team` of a thing and reads and writes `selected`.

local vc = require("virt_composer")

local world = {}

--- The world that answers; init chooses it. 01-12-2026
local active = nil

--- init chooses the world and makes it: its ground and the things it starts with. It is called
--- once, before anything else of this module. 01-12-2026
function world.init()
    if vc.app_wants_bar() then
        active = require("scripts.world_bar")
    else
        active = require("scripts.world_own")
    end
    active.init()
end

--- ground answers the ground of the world, as the functions of the engine take it. 01-12-2026
function world.ground()
    return active.ground()
end

--- ground_colour answers the colour the surface of the ground is filled with, as {red,
--- green, blue}, each from 0 to 1 and written the way a screen shows it, or nil for a world
--- whose ground has the colour the picture is cleared to. 02-12-2026
function world.ground_colour()
    return active.ground_colour
end

--- things answers the list of the things that stand in the world now. The list can be another
--- one after every advance, so it is asked for where it is used and not kept. 01-12-2026
function world.things()
    return active.things()
end

--- boxes answers the list of the things the scene draws, each as a box. A world that draws
--- its things itself answers none. The list can be another one after every advance.
--- 01-12-2026
function world.boxes()
    return active.boxes()
end

--- has_interface answers whether the world has an interface of its own, which moves the
--- camera, selects and gives orders. The keys and the mouse of bar-like then steer nothing in
--- it, and the scene is drawn from the camera that look places. 01-12-2026
function world.has_interface()
    return active.has_interface
end

--- look lets the world place the camera the scene is drawn from. A world with an interface of
--- its own makes the camera see what its own view sees, once it has a view; any other world
--- leaves the camera where the player put it. It is called after advance, for the frame that
--- is drawn next. 01-12-2026
--- @param cam  The camera the scene is drawn from.
function world.look(cam)
    active.look(cam)
end

--- size answers how large a thing is. 01-12-2026
--- @param thing  A thing of the list.
--- @return width, height  The sides of the box around it, in world units; the box is as deep
---         as it is wide.
function world.size(thing)
    return active.size(thing)
end

--- advance lets the time of one drawn frame pass in the world. 01-12-2026
--- @param dt  The seconds that passed since the last frame.
function world.advance(dt)
    active.advance(dt)
end

--- move sends things to a place on the ground. 01-12-2026
--- @param group  A list of things.
--- @param x, z   The place, in world units.
function world.move(group, x, z)
    active.move(group, x, z)
end

--- ended answers whether the world came to an end by itself, so that the game has to stop.
--- 01-12-2026
function world.ended()
    return active.ended()
end

--- stop shuts the world down. It is called once, after the last frame. 01-12-2026
function world.stop()
    active.stop()
end

--- view answers where the camera starts and how it moves in this world: a table with `x`, `y`,
--- `z` and `pitch` of the camera, `move_speed` in world units a second, and `znear` and `zfar`,
--- the nearest and the farthest distance that is drawn. 01-12-2026
function world.view()
    return active.view
end

--- grid answers the grid that is drawn on the ground: a table with `x` and `z` of its centre,
--- `half_cells`, how many cells it reaches to each side, and `cell`, how wide a cell is.
--- 01-12-2026
function world.grid()
    return active.grid
end

return world
