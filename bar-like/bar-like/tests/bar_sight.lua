--- @file bar_sight.lua
--- This module is not a test: it holds checks of tests/bar/sight.lua, which looks at what
--- parts of the interface of Beyond All Reason paint on the ground of bar-like. They
--- rebuild the place of the world behind every pixel from the depth of the ground that
--- RecoilEngine's ground drawer keeps for the game, so what they paint lies right only when
--- that depth is the ground's own. One gives every unit lamps, whose light falls on the
--- ground before the unit. Another darkens, with slanted lines, the ground the player
--- neither sees nor has under radar. The checks read saved frames at pixels the camera of
--- the scene names for places of the world. The checks of what a radar tower would cover
--- are in tests/bar_radar.lua. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")

local sight = {}

--- Where the start script puts the player's commander, how far it sees and how far its
--- radar reaches, in world units. 02-12-2026
sight.START = {x = 800, z = 800}
sight.RADAR_REACH = 700
local START, RADAR_REACH = sight.START, sight.RADAR_REACH

--- How far from the commander the test looks at the ground inside the reach of its radar
--- and beyond it, in world units. The game darkens what neither sight nor radar covers, in
--- cells of 64 world units whose borders it smooths, and the player has no other unit.
--- 02-12-2026
local COVERED, UNCOVERED = RADAR_REACH - 110, RADAR_REACH + 150

--- Half the side of the patch of ground that is looked at around such a middle, and the step
--- between the places looked at, in world units. The lines of the darkening repeat every 36
--- world units, so a patch holds a line and a gap between two lines. 02-12-2026
local PATCH_HALF, PATCH_STEP = 24, 4

--- How far the widest lamp of the commander reaches, in world units: a cone from its head
--- that points the way the commander faces and a little down. A commander faces toward
--- growing z when a match begins. 02-12-2026
sight.LAMP_REACH = 250
local LAMP_REACH = sight.LAMP_REACH

--- The width of a cell of the grid of the ground, in world units. 02-12-2026
local CELL = 64

--- on_grid_line answers whether a place lies within 6 world units of a line of the grid of
--- the ground, where a pixel may show the line and not the surface. 02-12-2026
function sight.on_grid_line(x, z)
    return (x + 6) % CELL < 12 or (z + 6) % CELL < 12
end
local on_grid_line = sight.on_grid_line

--- Answers the mean lightness of the pixels around the one a place of the ground is drawn
--- at, or nil when the place lies outside the free part of the window or within 6 world
--- units of a line of the grid. 02-12-2026
local function ground_light(game, picture, x, z)
    local px, py = ground.world_pixel(game, x, z)
    if not px or on_grid_line(x, z) then
        return nil
    end
    local sum = 0
    for dy = -1, 1 do
        for dx = -1, 1 do
            local r, g, b = picture.pixel(px + dx, py + dy)
            sum = sum + (r + g + b) / 3
        end
    end
    return sum / 9
end

--- Answers the middle of the cell of the grid a coordinate lies in. 02-12-2026
local function cell_middle(at)
    return math.floor(at / CELL) * CELL + CELL / 2
end

--- Answers the lightness of the ground around a unit, with the angle of each place, for the
--- places that can be looked at. The places are those a ring of a radius around the unit
--- has every 15 degrees, each moved to the middle of the cell of the grid it lies in, which
--- is at most 46 world units away. There the lines of the grid are as far as they can be:
--- the game sharpens its picture, which leaves a lighter rim beside a dark line, and seen
--- from high up that rim reaches several world units. 02-12-2026
local function ring_light(game, picture, unit, radius)
    local lights = {}
    for turn = 0, 23 do
        local angle = turn * math.pi / 12
        local light = ground_light(game, picture,
                cell_middle(unit.x + radius * math.cos(angle)),
                cell_middle(unit.z + radius * math.sin(angle)))
        if light then
            lights[#lights + 1] = {degrees = turn * 15, light = light}
        end
    end
    return lights
end

--- Answers the middle one of the lightnesses of a list ring_light answered. 02-12-2026
local function median_light(lights)
    local sorted = {}
    for _, entry in ipairs(lights) do
        sorted[#sorted + 1] = entry.light
    end
    table.sort(sorted)
    return sorted[(#sorted + 1) // 2]
end

--- check_light checks, in a saved frame, that the lamp of the commander lights the ground
--- where the commander stands and points, and nowhere else. The ground 340 and 400 world
--- units from the commander, beyond the reach of its lamps, has one lightness all around
--- it, to within 4 of 255, also on the side the lamp points to: light painted there lies on
--- no ground the lamp reaches. Before the commander, from 100 to 220 world units along the
--- way it faces, the ground is lighter than that by 6 or more at its lightest place. Beside
--- and behind it at 190 world units the ground has the lightness of the ground far away.
--- 02-12-2026
--- @param picture  The saved frame, as harness.read_ppm answers it.
--- @param unit     The player's commander.
--- @param what     The words that name the view in the log.
function sight.check_light(game, picture, unit, what)
    local far = ring_light(game, picture, unit, LAMP_REACH + 90)
    for _, entry in ipairs(ring_light(game, picture, unit, LAMP_REACH + 150)) do
        far[#far + 1] = entry
    end
    harness.check(#far >= 16, what .. ": the ground beyond the reach of the lamp lies in the "
            .. "view at " .. #far .. " places")
    if #far == 0 then
        return
    end
    local unlit, off, worst = median_light(far), 0, 0
    for _, entry in ipairs(far) do
        local over = math.abs(entry.light - unlit)
        off, worst = off + (over > 4 and 1 or 0), math.max(worst, over)
        if over > 4 then
            print(string.format("sight light, %s: the ground toward %d degrees has the "
                    .. "lightness %.1f", what, entry.degrees, entry.light))
        end
    end
    local lit = -math.huge
    for ahead = 100, 220, 10 do
        local light = ground_light(game, picture, unit.x, unit.z + ahead)
        lit = light and math.max(lit, light - unlit) or lit
    end
    local beside = 0
    for _, entry in ipairs(ring_light(game, picture, unit, 190)) do
        if entry.degrees < 45 or entry.degrees > 135 then
            beside = math.max(beside, math.abs(entry.light - unlit))
        end
    end
    print(string.format("sight light, %s: the ground far from the commander has the lightness "
            .. "%.1f at %d places, at most %.1f off; before the commander it is lighter by "
            .. "%.1f, beside and behind it by %.1f at most", what, unlit, #far, worst, lit,
            beside))
    harness.check(off == 0, what .. ": no light is painted on the ground beyond the reach of "
            .. "the lamp: " .. off .. " of " .. #far .. " places differ")
    harness.check(lit >= 6, string.format("%s: the lamp lights the ground before the "
            .. "commander: lighter by %.1f", what, lit))
    harness.check(beside <= 4, string.format("%s: the lamp lights no ground beside or behind "
            .. "the commander: off by %.1f", what, beside))
end

--- Answers the lightness most of a list of lightnesses have, as a whole number.
--- 02-12-2026
local function common_light(lights)
    local counts, best = {}, nil
    for _, light in ipairs(lights) do
        local whole = math.floor(light + 0.5)
        counts[whole] = (counts[whole] or 0) + 1
        best = (best and counts[best] >= counts[whole]) and best or whole
    end
    return best
end

--- Answers what the pixels a patch of the ground around a place is drawn at tell: the share
--- of them that is darker by 8 or more than most pixels of the patch are, and their mean
--- lightness. The lines of the darkening leave gaps of plain ground between them, so the
--- lightness most pixels have is the one of the ground. It answers nil when a part of the
--- patch lies outside the free part of the window. 02-12-2026
local function patch_light(game, picture, x, z)
    local lights, sum = {}, 0
    for dz = -PATCH_HALF, PATCH_HALF, PATCH_STEP do
        for dx = -PATCH_HALF, PATCH_HALF, PATCH_STEP do
            local px, py = ground.world_pixel(game, x + dx, z + dz)
            if not px then
                return nil
            end
            local r, g, b = picture.pixel(px, py)
            lights[#lights + 1] = (r + g + b) / 3
            sum = sum + lights[#lights]
        end
    end
    local light, dark = common_light(lights), 0
    for _, each in ipairs(lights) do
        dark = dark + (each <= light - 8 and 1 or 0)
    end
    return dark / #lights, sum / #lights
end

--- Looks at the patches around a list of places and answers how many lay in the view, how
--- many of those show lines, with a quarter or more of their pixels darkened, how many are
--- even, with a twentieth at most, and the mean lightness of all of them. A ring the game
--- draws may cross a patch; it is thin and lighter than the ground, and changes neither
--- count. 02-12-2026
local function patches(game, picture, places, what)
    local looked, lined, even, light = 0, 0, 0, 0
    for _, place in ipairs(places) do
        local dark, mean = patch_light(game, picture, place[1], place[2])
        if dark then
            print(string.format("sight fog, %s: of the patch at %d, %d, %.0f hundredths are "
                    .. "darkened; its mean lightness is %.1f", what, place[1], place[2],
                    dark * 100, mean))
            looked, light = looked + 1, light + mean
            lined = lined + (dark >= 0.25 and 1 or 0)
            even = even + (dark <= 0.05 and 1 or 0)
        end
    end
    return looked, lined, even, looked > 0 and light / looked or 0
end

--- Answers the middle of the cell of the grid of the ground that holds a place.
--- 02-12-2026
local function cell_middle(x, z)
    return math.floor(x / CELL) * CELL + CELL / 2, math.floor(z / CELL) * CELL + CELL / 2
end

--- Answers the middles of the cells that lie at a distance from the commander's start in
--- 12 directions, apart into the ones on the map and the ones beyond its edges; a cell that
--- touches an edge, from inside or from outside, is left out. 02-12-2026
local function ring_places(far, side)
    local on_map, beyond = {}, {}
    for turn = 0, 11 do
        local x, z = cell_middle(START.x + far * math.cos(turn * math.pi / 6),
                START.z + far * math.sin(turn * math.pi / 6))
        local out = math.max(-x, -z, x - side, z - side)
        if out < -CELL then
            on_map[#on_map + 1] = {x, z}
        elseif out > CELL then
            beyond[#beyond + 1] = {x, z}
        end
    end
    return on_map, beyond
end

--- check_fog_lines checks, in a saved frame, that the darkening of the ground the player
--- does not see lies where the commander's radar ends in the world, and nowhere else.
--- Patches of ground 590 world units from the commander, inside the reach of its radar,
--- are even: no line crosses them. Patches 850 world units from it, beyond that reach,
--- show the lines where they lie on the map, and are darker in the mean than the patches
--- inside. Beyond the edges of the map, 850 and 1150 world units from the commander, where
--- the game draws a ground of its own, nothing is darkened. At least three patches of each
--- kind must lie in the view. 02-12-2026
--- @param picture  The saved frame, as harness.read_ppm answers it.
--- @param side     The length of a side of the map, in world units.
--- @param what     The words that name the view in the log.
function sight.check_fog_lines(game, picture, side, what)
    local uncovered, off_map = ring_places(UNCOVERED, side)
    for _, place in ipairs(select(2, ring_places(UNCOVERED + 300, side))) do
        off_map[#off_map + 1] = place
    end
    local seen, seen_lined, seen_even, seen_light = patches(game, picture,
            ring_places(COVERED, side), what .. ", under radar")
    local unseen, unseen_lined, _, unseen_light = patches(game, picture, uncovered, what
            .. ", beyond radar")
    local beyond, _, beyond_even = patches(game, picture, off_map, what .. ", off the map")
    print(string.format("sight fog, %s: %d patches under radar, %d of them even; %d patches "
            .. "beyond it, %d of them with lines; mean lightness %.1f and %.1f; %d patches "
            .. "off the map, %d of them even", what, seen, seen_even, unseen, unseen_lined,
            seen_light, unseen_light, beyond, beyond_even))
    harness.check(seen >= 3 and unseen >= 3 and beyond >= 3, what .. ": patches under radar, "
            .. "beyond it and off the map lie in the view: " .. seen .. ", " .. unseen
            .. " and " .. beyond)
    harness.check(seen_even == seen and seen_lined == 0, what .. ": the ground under the "
            .. "commander's radar is not darkened: " .. seen_even .. " of " .. seen
            .. " patches are even")
    harness.check(unseen_lined == unseen, what .. ": the ground beyond sight and radar is "
            .. "darkened with lines: " .. unseen_lined .. " of " .. unseen .. " patches")
    harness.check(unseen_light < seen_light - 2, string.format("%s: the ground beyond radar "
            .. "is darker than the ground under it: %.1f and %.1f", what, unseen_light,
            seen_light))
    harness.check(beyond_even == beyond, what .. ": nothing is darkened beyond the edges of "
            .. "the map: " .. beyond_even .. " of " .. beyond .. " patches are even")
end

return sight
