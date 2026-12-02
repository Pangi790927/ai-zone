--- @file bar_buffers.lua
--- This module is not a test: it holds checks of tests/bar/sight.lua and tests/bar/far.lua
--- that read the pictures RecoilEngine's ground drawer keeps of the unlit ground: the
--- direction it faces, its colour, the light it mirrors, the light it gives off and a
--- picture for the scripts of a game. Beyond All Reason has a part of its interface, off by
--- default, that shows these pictures: once switched on, it draws over the right half of
--- the window, and every pixel there shows the same pixel of one of the pictures, by the
--- part of the window it lies in. The checks switch that part on, save a frame and read
--- it. 02-12-2026

local harness = require("tests.harness")
local view = require("tests.bar_view")

local buffers = {}

--- The name of the part of the game's interface that shows the pictures. 02-12-2026
local SHOWER = "Deferred Buffer visualizer"

--- The parts of a window of 1280 by 720 pixels in which that part shows a picture of the
--- ground, each as {left, top, right, bottom}. The bar at the top of the window and the
--- panel in its lower right corner cover the edges of some, so each is taken a little
--- smaller than it is drawn. 02-12-2026
buffers.NORMAL = {1124, 30, 1276, 176}
buffers.COLOUR = {1124, 364, 1276, 536}
local MIRRORED, GIVEN_OFF, SPARE = {964, 30, 1116, 176}, {964, 184, 1116, 356},
        {804, 364, 956, 536}

--- What the pictures hold on flat ground, as bytes: the direction straight up, the plain
--- grey of the ground, and nothing where a picture is empty. 02-12-2026
local UP, GREY, NOTHING = {128, 255, 128}, {128, 128, 128}, {0, 0, 0}

--- Answers whether a pixel has a colour, give or take 3 in each channel. 02-12-2026
local function is_colour(picture, px, py, colour)
    local r, g, b = picture.pixel(px, py)
    return math.abs(r - colour[1]) <= 3 and math.abs(g - colour[2]) <= 3
            and math.abs(b - colour[3]) <= 3
end

--- show switches the part that shows the pictures on, and hide switches it off again.
--- 02-12-2026
function buffers.show(game, script)
    view.say(game, script, "/luaui enablewidget " .. SHOWER)
end

function buffers.hide(game, script)
    view.say(game, script, "/luaui disablewidget " .. SHOWER)
end

--- Answers how many pixels of a part of the window, taken every 4 pixels, have a colour,
--- and how many were looked at. 02-12-2026
local function count_colour(picture, part, colour)
    local same, looked = 0, 0
    for py = part[2], part[4], 4 do
        for px = part[1], part[3], 4 do
            looked = looked + 1
            same = same + (is_colour(picture, px, py, colour) and 1 or 0)
        end
    end
    return same, looked
end

--- check_values checks, in a frame that shows the pictures over flat ground of the map,
--- the three pictures that hold one value on all of the ground. The light the ground
--- mirrors is the one Recoil's light has for the ground at that moment, which the game
--- changes as it likes: every pixel looked at has the value of the first. The light the
--- ground gives off and the picture kept for scripts hold nothing. 02-12-2026
function buffers.check_values(picture)
    local first = {picture.pixel(MIRRORED[1], MIRRORED[2])}
    for _, held in ipairs({{MIRRORED, first, "the light the ground mirrors"},
            {GIVEN_OFF, NOTHING, "the light the ground gives off"},
            {SPARE, NOTHING, "the picture kept for scripts"}}) do
        local same, looked = count_colour(picture, held[1], held[2])
        print(string.format("buffers: %s is %d %d %d at %d of %d pixels", held[3],
                held[2][1], held[2][2], held[2][3], same, looked))
        harness.check(same == looked, held[3] .. " has one value on all of the ground: at "
                .. same .. " of " .. looked .. " pixels")
    end
end

--- check_alone checks that a picture of the ground holds the ground alone. The frame shows
--- a unit inside the part of the window that shows the picture: on the body of the unit,
--- within 4 pixels of its middle, the picture holds what the ground under it has, a colour
--- of the list `ground`, and not the unit. 02-12-2026
--- @param part    buffers.NORMAL or buffers.COLOUR.
--- @param unit    The unit.
--- @param what    The words that name the picture in the log.
function buffers.check_alone(game, picture, part, unit, what)
    local width, height = game.input.window_size()
    local at = game.camera_ctl.cam:project(unit.x, unit.y + unit.height / 2, unit.z, width,
            height)
    local px, py = math.floor(at[1]), math.floor(at[2])
    local inside = px > part[1] + 6 and px < part[3] - 6 and py > part[2] + 6
            and py < part[4] - 6
    harness.check(inside, "the unit stands inside the part of the window that shows " .. what)
    if not inside then
        return
    end
    local ground = part == buffers.NORMAL and {UP} or {GREY, {66, 71, 82}, {122, 128, 143}}
    local same, looked = 0, 0
    for dy = -4, 4, 2 do
        for dx = -4, 4, 2 do
            looked = looked + 1
            for _, colour in ipairs(ground) do
                same = same + (is_colour(picture, px + dx, py + dy, colour) and 1 or 0)
            end
        end
    end
    print(string.format("buffers: %s holds the ground at %d of %d pixels of the unit's body",
            what, same, looked))
    harness.check(same == looked, what .. " holds the ground alone where a unit stands: "
            .. "at " .. same .. " of " .. looked .. " pixels")
end

--- Answers whether most of a small patch of the window around a pixel has a colour. A single
--- pixel will not do for the ground of the map: a line of its grid may lie on it, wherever
--- the camera came to rest. 02-12-2026
local function patch_is(picture, px, py, colour)
    local same, looked = count_colour(picture, {px - 8, py - 8, px + 8, py + 8}, colour)
    return 2 * same > looked
end

--- check_beyond checks, in a frame that shows the east edge of the map inside a part of the
--- window that shows a picture of the ground, that the game's own ground beyond the edge
--- is in that picture too, as the game draws it there when RecoilEngine's ground drawer
--- tells it to. In the middle row of the part, the test finds the column at which the map
--- ends: around 20 pixels before it the picture holds the value `inside`, and around 40
--- pixels after it the value `beyond`. 02-12-2026
--- @param part    buffers.NORMAL or buffers.COLOUR.
--- @param side    The length of a side of the map, in world units.
--- @param beyond  What the game's own ground has in the picture, as three bytes.
--- @param inside  What the ground of the map has in it.
--- @param what    The words that name the picture in the log.
function buffers.check_beyond(game, picture, part, side, beyond, inside, what)
    local width, height = game.input.window_size()
    local row, edge = (part[2] + part[4]) // 2, nil
    for column = part[1], part[3] do
        local at = game.camera_ctl.cam:ground_point(column + 0.5, row + 0.5, width, height,
                game.world.ground())
        if at[3] ~= 0 and at[1] > side then
            edge = column
            break
        end
    end
    local shown = edge ~= nil and edge - 30 > part[1] and edge + 50 < part[3]
    harness.check(shown, "the east edge of the map is shown inside " .. what)
    if not shown then
        return
    end
    local r, g, b = picture.pixel(edge + 40, row)
    print(string.format("buffers: beyond the edge of the map %s holds %d %d %d", what, r, g, b))
    harness.check(patch_is(picture, edge + 40, row, beyond), what .. " holds the game's "
            .. "own ground beyond the edge of the map: " .. r .. " " .. g .. " " .. b)
    harness.check(patch_is(picture, edge - 20, row, inside), what .. " holds the ground "
            .. "of the map inside the edge")
end

buffers.UP, buffers.GREY = UP, GREY

return buffers
