--- @file bar_far.lua
--- This module is not a test: it holds the checks of tests/bar/far.lua, which looks at a
--- match of Beyond All Reason from afar and beyond the edges of the rectangle RecoilEngine
--- plays on. From afar, RecoilEngine's fog fades what is drawn toward one colour by its
--- distance from the eye, and the ground of bar-like must fade as the units on it do.
--- Beyond the edges of the rectangle the ground of bar-like goes on; the game has a part of
--- its interface that draws mirrored copies of a map there, darker than the map, which is
--- off on the ground of bar-like. The checks read saved frames at pixels the camera of the
--- scene names for places of the world. 02-12-2026

local harness = require("tests.harness")
local ground = require("tests.bar_ground")

local far = {}

--- The colour of the fog of the flat map, as bytes; the map names the one Recoil has by
--- default. The game's shader for units makes a fogged colour half again as light, so a
--- unit fades toward a colour that much lighter than the fog, which is white. 02-12-2026
local FOG = {0.7 * 255, 0.7 * 255, 0.8 * 255}
local UNIT_FOG = {255, 255, 255}

--- The lightness of the ground of the flat map, as a byte, and the lightness the game's
--- mirrored copies of the map would have beyond the edges, were they drawn: the game keeps
--- three tenths of the lightness, and adds half of how much the ground faces the sun, which
--- on flat ground is the height of the sun. Recoil's sun stands at (0, 1, 2) when a map
--- names none. 02-12-2026
local GROUND = 128
local MIRROR = GROUND * 0.3 * (1 + 0.5 * 1 / math.sqrt(5))

--- Answers the mean colour of the pixels within a number of pixels of a place of a
--- picture, as three numbers. 02-12-2026
local function mean_colour(picture, px, py, reach)
    local sum, count = {0, 0, 0}, 0
    for dy = -reach, reach do
        for dx = -reach, reach do
            local r, g, b = picture.pixel(px + dx, py + dy)
            sum[1], sum[2], sum[3], count = sum[1] + r, sum[2] + g, sum[3] + b, count + 1
        end
    end
    return {sum[1] / count, sum[2] / count, sum[3] / count}
end

--- Answers the largest difference between two colours in one channel. 02-12-2026
local function colour_gap(a, b)
    return math.max(math.abs(a[1] - b[1]), math.abs(a[2] - b[2]), math.abs(a[3] - b[3]))
end

--- Answers a colour as text, for the log. 02-12-2026
local function text_of(colour)
    return string.format("%.0f %.0f %.0f", colour[1], colour[2], colour[3])
end

--- Answers how much of its own colour a thing keeps in a fog, by its distance from the
--- eye: all of it up to where the fog begins, none from where the fog ends. 02-12-2026
--- @param fog  The fog, as {start, finish}: parts of the farthest distance the camera draws.
local function seen_through(game, fog, x, y, z)
    local cam = game.world.camera()
    local way = math.sqrt((x - cam.x) ^ 2 + (y - cam.y) ^ 2 + (z - cam.z) ^ 2)
    local start, finish = fog[1] * cam.zfar, fog[2] * cam.zfar
    return math.max(0, math.min(1, (finish - way) / (finish - start)))
end

--- Answers a colour mixed with the colour of a fog. 02-12-2026
local function fogged(colour, fog, seen)
    return {fog[1] + (colour[1] - fog[1]) * seen, fog[2] + (colour[2] - fog[2]) * seen,
            fog[3] + (colour[3] - fog[3]) * seen}
end

--- look_at_unit answers what a saved frame shows of a unit and of the ground beside it: the
--- mean colour of the pixels of the unit's body, a square around the pixel its middle is
--- drawn at that is half as wide as the unit is drawn, and the mean colour of the ground
--- five of its widths to its side, where neither its lamp, nor its name, nor a line of
--- the grid lies. 02-12-2026
--- @return unit, beside  The two colours, each as three numbers.
function far.look_at_unit(game, picture, unit)
    local width, height = game.input.window_size()
    local cam = game.world.camera()
    local middle = cam:project(unit.x, unit.y + unit.height / 2, unit.z, width, height)
    local edge = cam:project(unit.x + unit.radius, unit.y + unit.height / 2, unit.z, width,
            height)
    local reach = math.max(1, math.floor(math.abs(edge[1] - middle[1]) / 2))
    local bx, by = ground.world_pixel(game, unit.x + 5 * unit.radius + 16, unit.z + 8)
    return mean_colour(picture, math.floor(middle[1]), math.floor(middle[2]), reach),
            mean_colour(picture, bx, by, 1)
end

--- check_unfogged checks that a fog that begins beyond everything that is drawn changes
--- nothing: from afar the ground beside the unit has the colour it has from near, to within
--- 3 of 255, and the body of the unit keeps its colour to within `bound`. 02-12-2026
--- @param near, afar  What far.look_at_unit answered from near and from afar, each as
---                    {unit, beside}.
function far.check_unfogged(near, afar, bound)
    print(string.format("far: without fog the unit is %s from near and %s from afar; the "
            .. "ground beside it is %s and %s", text_of(near[1]), text_of(afar[1]),
            text_of(near[2]), text_of(afar[2])))
    harness.check(colour_gap(near[2], afar[2]) <= 3, "the ground keeps its colour from "
            .. "afar when the fog lies beyond it: " .. text_of(near[2]) .. " and "
            .. text_of(afar[2]))
    harness.check(colour_gap(near[1], afar[1]) <= bound, "the unit keeps its colour from "
            .. "afar when the fog lies beyond it: " .. text_of(near[1]) .. " and "
            .. text_of(afar[1]))
end

--- check_fogged checks, in a frame taken from afar with a fog between the eye and the
--- unit, that the ground and the unit on it fade by the same distance, each by its
--- formula. The ground beside the unit has its own colour mixed with the colour of the
--- fog by its distance from the eye, to within 4 of 255, as the shader of Recoil's own
--- ground mixes it. The body of the unit has the colour it has without fog from the same
--- view, mixed by the same share with the lighter colour the game's shader for units
--- fades toward, to within `bound`. 02-12-2026
--- @param clear   What far.look_at_unit answered from the same view without fog.
--- @param misty   What it answered with the fog.
--- @param fog     The fog, as {start, finish}.
function far.check_fogged(game, unit, clear, misty, fog, bound)
    local seen = seen_through(game, fog, unit.x, unit.y, unit.z)
    local want_ground = fogged(clear[2], FOG, seen)
    local want_unit = fogged(clear[1], UNIT_FOG, seen)
    print(string.format("far: the fog leaves %.2f of a colour at the unit; the ground beside "
            .. "it is %s, the formula gives %s; the unit is %s, the formula gives %s", seen,
            text_of(misty[2]), text_of(want_ground), text_of(misty[1]), text_of(want_unit)))
    harness.check(seen > 0.3 and seen < 0.8, string.format("the unit stands inside the fog: "
            .. "%.2f of its colour is left", seen))
    harness.check(colour_gap(misty[2], want_ground) <= 4, "the ground is fogged by the "
            .. "formula of Recoil's fog: it is " .. text_of(misty[2]) .. ", the formula gives "
            .. text_of(want_ground))
    harness.check(colour_gap(misty[1], want_unit) <= bound, "the unit is fogged by the "
            .. "same share as the ground: it is " .. text_of(misty[1]) .. ", the formula "
            .. "gives " .. text_of(want_unit))
end

--- Answers the lightness of the ground at a place beyond the rectangle, or nil when the
--- place lies outside the free part of the window. 02-12-2026
local function light_beyond(game, picture, x, z)
    local px, py = ground.world_pixel(game, x, z)
    if not px then
        return nil
    end
    local colour = mean_colour(picture, px, py, 1)
    return (colour[1] + colour[2] + colour[3]) / 3
end

--- check_corner checks the ground beyond the edges of the rectangle RecoilEngine plays on,
--- around one corner of it, in a frame that shows the corner. Beyond a corner three parts
--- of the plane meet: one beyond each of the two edges and one beyond both. The test looks
--- at both sides of each of the two borders between them, 150 world units from the corner
--- and 40 from the border, which is 22 world units or more from every line of the grid. On
--- the flat map every such place has the lightness of the ground itself, to within 3 of
--- 255: the ground of bar-like is drawn there, the game darkens nothing of it, and the
--- game's mirrored copies of the map, which would be far darker, are not drawn over it.
--- 02-12-2026
--- @param picture  The saved frame.
--- @param x, z     The corner, in world units.
--- @param out_x    1 when the rectangle ends toward growing x at this corner, and -1
---                 otherwise.
--- @param out_z    The same along z.
--- @param what     The words that name the corner in the log.
function far.check_corner(game, picture, x, z, out_x, out_z, what)
    local borders = {
        {x + out_x * 150, z + out_z * 40, x + out_x * 150, z - out_z * 40},
        {x + out_x * 40, z + out_z * 150, x - out_x * 40, z + out_z * 150},
    }
    for at, border in ipairs(borders) do
        local corner_side = light_beyond(game, picture, border[1], border[2])
        local edge_side = light_beyond(game, picture, border[3], border[4])
        harness.check(corner_side ~= nil and edge_side ~= nil, what .. ": both sides of "
                .. "border " .. at .. " lie in the view")
        if corner_side and edge_side then
            print(string.format("far beyond, %s: at border %d the ground is %.1f and %.1f "
                    .. "light; the ground itself is %d, and mirrored copies would be %.1f",
                    what, at, corner_side, edge_side, GROUND, MIRROR))
            harness.check(math.abs(corner_side - GROUND) <= 3 and math.abs(edge_side - GROUND)
                    <= 3, string.format("%s: beyond the edges at border %d the ground of "
                    .. "bar-like is drawn, as light as the ground itself, %d: %.1f and %.1f",
                    what, at, GROUND, corner_side, edge_side))
        end
    end
end

return far
