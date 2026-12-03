--- @file map.lua
--- This test checks the maps and the questions of the ground, without drawing. The flat map
--- has one height everywhere, however far from the origin it is asked. The map of hills
--- answers fixed heights, written here as they were first counted, so that a machine that
--- counts another height fails; it has slopes, and it stays above the height of water. On
--- both maps, and on a ground that is a map seen from a far place of it, the questions
--- built on `height` agree with it: a piece whose step is the step of the exact heights has
--- the height of the map at every sample, as a float, a block of exact heights has it at
--- every point, and the direction of a sample is the one the heights around it give. A
--- piece has as many cells as were asked for, between 1 and the most a piece may have. A
--- coarse piece of the hills is calmer than the hills are. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

--- The places the flat map is asked about: near, far, and very far from the origin.
--- 02-12-2026
local PLACES = {{0, 0}, {-250, 310}, {1e7, -3e7}, {-9e11, 4e11}}

--- Places of the map of hills with the heights it has there. 02-12-2026
local HILLS = {
    {0, 0, 84.524094358967062}, {800, 800, 248.56181863737854},
    {3200, 3200, 276.25617289182549}, {1e7, -3e7, 150.95912961565398},
    {-9e11, 4e11, 270.41772832521167},
}

--- The step of the exact heights, the cells a piece of that step has along a side here, and
--- the most cells a piece may have. 02-12-2026
local STEP, CELLS, MOST_CELLS = 8, 32, 128

--- Where a far part of a map lies that a ground is moved to. 02-12-2026
local FAR = {x = 5000000 + 24, z = -7000000 - 40}

--- Answers a number as a 32-bit float holds it. 02-12-2026
local function as_float(number)
    return (string.unpack("f", string.pack("f", number)))
end

--- Answers the piece of a ground as a table: `cells`, and `sample(i, j)`, which answers the
--- height, the three numbers of the direction and the three of the colour of the sample i
--- steps along x and j steps along z from the corner. 02-12-2026
local function piece_of(ground, x, z, side, cells)
    local numbers = vc.ground_piece(ground, x, z, side, cells)
    local answered = numbers[1]
    return {
        cells = answered,
        count = (#numbers - 1) / 7,
        sample = function(i, j)
            local at = 1 + (j * (answered + 1) + i) * 7
            return table.unpack(numbers, at + 1, at + 7)
        end,
    }
end

--- Checks that the flat map has its level at every place. 02-12-2026
local function check_flat(flat)
    for _, place in ipairs(PLACES) do
        harness.check(flat:height(place[1], place[2]) == 100,
                string.format("the flat map is at its level at %g, %g", place[1], place[2]))
    end
end

--- Checks the heights of the map of hills: the ones written above, to a millionth of a
--- world unit, that the ground leans, and that it stays between the heights the map
--- names. 02-12-2026
local function check_hills(hills)
    for _, place in ipairs(HILLS) do
        local height = hills:height(place[1], place[2])
        harness.check(math.abs(height - place[3]) < 1e-6, string.format("the hills are "
                .. "%.9f high at %g, %g: %.9f", place[3], place[1], place[2], height))
    end
    local lowest, highest, steepest = math.huge, -math.huge, 0
    for x = -6000, 6000, 97 do
        for z = -6000, 6000, 89 do
            local height = hills:height(x, z)
            lowest, highest = math.min(lowest, height), math.max(highest, height)
            steepest = math.max(steepest, math.abs(hills:height(x + 8, z) - height) / 8)
        end
    end
    print(string.format("map: the hills lie between %.1f and %.1f, and rise by up to %.2f "
            .. "for a unit of length", lowest, highest, steepest))
    harness.check(lowest > 57 and highest < 343, "the hills stay between the heights the map "
            .. "names")
    harness.check(highest - lowest > 150 and steepest > 0.2 and steepest < 0.7,
            "the hills rise and fall, and no slope is a wall")
end

--- Checks, around a place of a ground, that a piece of the step of the exact heights has
--- the height of the ground at every sample, as a float, and directions that the heights
--- give, and that a block of exact heights has the height of the ground at every point.
--- 02-12-2026
local function check_exact(ground, x, z, what)
    local piece = piece_of(ground, x, z, CELLS * STEP, CELLS)
    harness.check(piece.cells == CELLS and piece.count == (CELLS + 1) ^ 2, what .. ": a piece "
            .. "has the cells asked for and a sample at every corner of a cell")
    local block = vc.ground_heights(ground, x, z, CELLS + 1, CELLS + 1)
    local wrong_piece, wrong_block, wrong_way = 0, 0, 0
    for j = 0, CELLS do
        for i = 0, CELLS do
            local px, pz = x + i * STEP, z + j * STEP
            local want = as_float(ground:height(px, pz))
            local height, nx, ny, nz = piece.sample(i, j)
            local lean_x = (ground:height(px - STEP, pz) - ground:height(px + STEP, pz))
                    / (2 * STEP)
            local lean_z = (ground:height(px, pz - STEP) - ground:height(px, pz + STEP))
                    / (2 * STEP)
            local length = math.sqrt(lean_x ^ 2 + 1 + lean_z ^ 2)
            wrong_piece = wrong_piece + (height == want and 0 or 1)
            wrong_block = wrong_block + (block[j * (CELLS + 1) + i + 1] == want and 0 or 1)
            wrong_way = wrong_way + ((math.abs(nx - lean_x / length) < 0.01
                    and math.abs(ny - 1 / length) < 0.01
                    and math.abs(nz - lean_z / length) < 0.01) and 0 or 1)
        end
    end
    harness.check(wrong_piece == 0, what .. ": a piece of the step of the exact heights has "
            .. "the height of the ground at every sample: " .. wrong_piece .. " differ")
    harness.check(wrong_block == 0, what .. ": a block of exact heights has the height of "
            .. "the ground at every point: " .. wrong_block .. " differ")
    harness.check(wrong_way == 0, what .. ": the samples of a piece face the way the heights "
            .. "around them give: " .. wrong_way .. " differ")
end

--- Checks that a ground answers a piece with the cells asked for, between 1 and the most
--- a piece may have. 02-12-2026
local function check_cells(ground, what)
    for _, ask in ipairs({{0, 1}, {1, 1}, {5, 5}, {MOST_CELLS, MOST_CELLS},
            {4 * MOST_CELLS, MOST_CELLS}}) do
        local piece = piece_of(ground, 100, 200, 4096, ask[1])
        harness.check(piece.cells == ask[2] and piece.count == (ask[2] + 1) ^ 2, string.format(
                "%s: asked for %d cells, a piece has %d, and a sample at every corner", what,
                ask[1], piece.cells))
    end
end

--- Checks that a ground that is a map seen from a place answers as the map does that far
--- on: heights, pieces and blocks. 02-12-2026
local function check_moved(map, what)
    local moved = vc.moved_ground_create(map, FAR.x, FAR.z)
    local wrong = 0
    for _, place in ipairs({{0, 0}, {813, 2047}, {-300, 5000}}) do
        wrong = wrong + (moved:height(place[1], place[2])
                == map:height(place[1] + FAR.x, place[2] + FAR.z) and 0 or 1)
    end
    local near = vc.ground_piece(moved, 512, 256, 1024, 16)
    local far = vc.ground_piece(map, 512 + FAR.x, 256 + FAR.z, 1024, 16)
    for at = 1, #far do
        wrong = wrong + (near[at] == far[at] and 0 or 1)
    end
    harness.check(#near == #far and wrong == 0, what .. ": a ground seen from a far place of "
            .. "a map answers as the map does there: " .. wrong .. " numbers differ")
    check_exact(moved, 768, -256, what .. ", seen from a far place")
end

--- Checks that a coarse piece of the hills shows a calmer ground than the hills have: a
--- piece whose cells are wider than the widest hill lies at the height the hills rise and
--- fall around, 200, where the hills themselves lie far from it. 02-12-2026
local function check_calm(hills)
    local piece = piece_of(hills, -65536, -65536, 131072, CELLS)
    local calm, wild = 0, 0
    for j = 0, CELLS do
        for i = 0, CELLS do
            calm = math.max(calm, math.abs(piece.sample(i, j) - 200))
            wild = math.max(wild, math.abs(hills:height(-65536 + i * 4096, -65536 + j * 4096)
                    - 200))
        end
    end
    print(string.format("map: a piece of the hills with cells of 4096 world units lies "
            .. "within %.1f of their middle height, and the hills at its samples within %.1f",
            calm, wild))
    harness.check(calm <= 0.001 and wild > 100, "a piece of the hills whose cells are wider "
            .. "than every hill is level, where the hills are not")
end

return function()
    local flat, hills = vc.flat_map_create(100), vc.hill_map_create()
    check_flat(flat)
    check_hills(hills)
    for _, map in ipairs({{flat, "the flat map"}, {hills, "the hills"}}) do
        check_exact(map[1], 0, 0, map[2])
        check_exact(map[1], -2048, 1e6, map[2] .. " far from the origin")
        check_cells(map[1], map[2])
        check_moved(map[1], map[2])
    end
    check_calm(hills)
    return harness.passed()
end
