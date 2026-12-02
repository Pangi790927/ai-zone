--- @file mapinfo.lua
--- This file describes the flat map of bar-like to RecoilEngine, in the form Recoil reads the
--- description of any map. The directory it stands in is a map archive for Recoil, and it
--- holds nothing else: the heights come from the ground of bar-like, through
--- src/recoil/recoil_ground_map.cpp, and not from a file. A key that is not written here keeps
--- the value Recoil gives it by default. Recoil asks for every key in lower case. 01-12-2026

local mapinfo = {
    --- The name a start script asks for the map by. 01-12-2026
    name        = "bar-like flat",
    description = "The flat map of bar-like",
    author      = "bar-like",

    --- These three make the directory a map for Recoil's scan of archives. Recoil wants the
    --- name of the map's file of heights; no file of this name exists, and nothing opens it.
    --- 01-12-2026
    modtype     = 3,
    depend      = {"Map Helper v1"},
    mapfile     = "maps/bar_like_flat.ground",

    --- Explosions do not dig into the ground, so the ground stays the plane that bar-like
    --- says it is. 01-12-2026
    notdeformable = true,

    --- The fog begins and ends beyond the farthest distance Recoil draws to, so nothing is
    --- seen through it; the maps the game generates itself give these values. Without them
    --- Recoil's fog begins at a tenth of that distance, and everything seen from afar turns
    --- pale. 02-12-2026
    atmosphere = {
        fogstart = 1.99,
        fogend   = 2.0,
        fogcolor = {0.7, 0.7, 0.8},
    },

    --- The places two teams start at when a start script leaves the choice to the map.
    --- 01-12-2026
    teams = {
        [0] = {startpos = {x = 800, z = 800}},
        [1] = {startpos = {x = 3200, z = 3200}},
    },
}

return mapinfo
