--- @file map.lua
--- This module holds the map of the game. For now the map is a mock, low rolling hills without
--- edges, that stands where the real map will be. Every other script asks it for the ground.
--- 30-11-2026

local vc = require("virt_composer")

local map = {}

--- The ground of the game, as the functions of the engine take it. It is nil until init ran.
--- 30-11-2026
map.ground = nil

--- init makes the map. It is called once, before anything that stands on the ground is made.
--- 30-11-2026
function map.init()
    map.ground = vc.map_create()
end

--- height answers how high the ground is at a place. 30-11-2026
--- @param x, z  The place, in world units.
--- @return The y of the ground there.
function map.height(x, z)
    return map.ground:height(x, z)
end

return map
