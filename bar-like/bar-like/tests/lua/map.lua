--- @file map.lua
--- This test checks that the flat map has one height everywhere, however far from the origin
--- it is asked. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

--- The places the map is asked about: near, far, and very far from the origin. 02-12-2026
local PLACES = {{0, 0}, {-250, 310}, {1e7, -3e7}, {-9e11, 4e11}}

return function()
    local flat = vc.flat_map_create(100)
    for _, place in ipairs(PLACES) do
        harness.check(flat:height(place[1], place[2]) == 100,
                string.format("the flat map is at its level at %g, %g", place[1], place[2]))
    end
    return harness.passed()
end
