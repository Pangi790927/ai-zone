--- @file bar_radar.lua
--- This module is not a test: it holds checks of tests/bar/sight.lua. While the player
--- chooses where to build a radar tower, the interface of Beyond All Reason lays a green
--- sheet with travelling rings over the ground the tower would cover. It rebuilds the place
--- of the world behind every pixel from the depth of the ground that RecoilEngine's ground
--- drawer keeps for the game, and leaves out the pixels of units through the depth Recoil
--- keeps of them. The checks read saved frames at pixels the camera of the scene names for
--- places of the world. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")
local sight = require("tests.bar_sight")

local radar = {}

--- The short names of what tests/bar_sight.lua knows of the ground and of the commander.
--- 02-12-2026
local on_grid_line, START = sight.on_grid_line, sight.START
local RADAR_REACH = sight.RADAR_REACH

--- How far a radar tower of the game reaches, in world units, and how far apart the rings
--- of its sheet travel. The sheet ends at a circle that the game rounds to its grid of radar
--- cells, 4 world units short of the reach. 02-12-2026
local TOWER_REACH = 2100
local RING_SPACING = 180

--- The pixel of the build menu that holds the radar tower, while the commander is selected.
--- 02-12-2026
local RADAR_CELL = {159, 560}

--- Answers how much greener than red a pixel is, which is what the green sheet adds to a
--- grey ground. 02-12-2026
local function greenness(picture, px, py)
    local r, g = picture.pixel(px, py)
    return g - r
end

--- choose_radar selects the commander, chooses the radar tower in the build menu and rests
--- the mouse over a place of the ground, where the game then shows the tower and what its
--- radar would cover. 02-12-2026
--- @param script     The scripted devices of the test.
--- @param commander  The player's commander.
--- @param x, z       The place of the ground, in world units.
function radar.choose_radar(game, script, commander, x, z)
    local width, height = game.input.window_size()
    local at = game.camera_ctl.cam:project(commander.x, commander.y + commander.height / 2,
            commander.z, width, height)
    harness.click(game, vc.GLFW_MOUSE_BUTTON_LEFT, at[1], at[2])
    local selected = harness.frames_until(game, 10, function()
        return #vc.recoil_selected() == 1
    end)
    harness.check(selected, "a click on the commander selects it")
    local cursors = game.input.window_served().cursor_changes
    harness.click(game, vc.GLFW_MOUSE_BUTTON_LEFT, RADAR_CELL[1], RADAR_CELL[2])
    harness.frames(game, 5, 0.016)
    radar.point_at(game, script, x, z)
    harness.check(game.input.window_served().cursor_changes > cursors,
            "the cursor gets another picture when the radar tower is chosen")
end

--- point_at rests the mouse over a place of the ground and lets the sheet of the chosen
--- radar spread there. 02-12-2026
function radar.point_at(game, script, x, z)
    local width, height = game.input.window_size()
    local at = game.camera_ctl.cam:project(x, ground.LEVEL, z, width, height)
    script.mouse = {math.floor(at[1]) + 0.5, math.floor(at[2]) + 0.5}
    harness.frames(game, 90, 0.016)
end

--- check_sheet_covers checks, in a frame of a view that lies inside the reach of the chosen
--- radar, that the sheet covers the ground everywhere in the view. The free part of the
--- window is looked at every 40 pixels, away from the tower under the mouse and from the
--- commander: nearly every such pixel is greener than red by 14 or more. A sheet cut along
--- edges of the window fails this. 02-12-2026
--- @param picture  The saved frame.
--- @param avoid    A list of pixels, as {x, y}, around which 70 pixels are left out.
function radar.check_sheet_covers(picture, avoid)
    local looked, tinted, first = 0, 0, nil
    for py = ground.FREE[2] + 20, ground.FREE[4] - 20, 40 do
        for px = ground.FREE[1] + 20, ground.FREE[3] - 20, 40 do
            local clear = true
            for _, at in ipairs(avoid) do
                clear = clear and math.max(math.abs(px - at[1]), math.abs(py - at[2])) > 70
            end
            if clear then
                looked = looked + 1
                if greenness(picture, px, py) >= 14 then
                    tinted = tinted + 1
                else
                    first = first or string.format("%d, %d", px, py)
                end
            end
        end
    end
    print(string.format("sight radar: of %d places of the view, %d are covered by the sheet; "
            .. "the first that is not: %s", looked, tinted, first or "none"))
    harness.check(looked >= 150 and tinted >= looked * 0.97, "the sheet of the radar covers "
            .. "the ground everywhere in a view inside its reach: " .. tinted .. " of "
            .. looked .. " places")
end

--- Answers how light the sheet is at a distance from the middle of a ring, as its rings
--- are drawn: lightest at the middle, and falling off to both sides. 02-12-2026
local function ring_shape(far)
    return (0.5 + 0.5 * math.cos(far / RING_SPACING * 2 * math.pi)) ^ 4.5
end

--- Answers how well the greenness read along a walk agrees with rings whose middles lie a
--- distance and whole spacings from the start: the sum, over the places read, of how far
--- the greenness is above its mean times how far the shape of the rings is above its mean.
--- 02-12-2026
local function ring_agreement(greens, middle)
    local green_mean, shape_mean = 0, 0
    for _, entry in ipairs(greens) do
        green_mean = green_mean + entry.green / #greens
        shape_mean = shape_mean + ring_shape(entry.far - middle) / #greens
    end
    local agreement = 0
    for _, entry in ipairs(greens) do
        agreement = agreement + (entry.green - green_mean)
                * (ring_shape(entry.far - middle) - shape_mean)
    end
    return agreement
end

--- Answers how green the ground is around a pixel, as a part of its lightness, which the
--- darkening of unseen ground does not change. 02-12-2026
local function green_share(picture, px, py)
    local green, light = 0, 0
    for dy = -1, 1 do
        for dx = -1, 1 do
            local r, g, b = picture.pixel(px + dx, py + dy)
            green, light = green + g - r, light + r + g + b
        end
    end
    return green / math.max(light, 1)
end

--- Answers how far from a place the middle of a ring lies along a direction, as a distance
--- below the spacing of the rings, or nil when the walk leaves the free part of the
--- window. The greenness of the sheet is read along one spacing from 100 world units on,
--- away from the lines of the grid and from the body of a unit; the answer is the distance
--- with which the rings agree best with what was read. 02-12-2026
local function ring_at(game, picture, x, z, angle, unit)
    local greens = {}
    for far = 100, 100 + RING_SPACING, 2 do
        local wx, wz = x + far * math.cos(angle), z + far * math.sin(angle)
        local px, py = ground.world_pixel(game, wx, wz)
        if not px then
            return nil
        end
        local from_unit = math.sqrt((wx - unit.x) ^ 2 + (wz - unit.z) ^ 2)
        if not on_grid_line(wx, wz) and from_unit > 2 * unit.radius then
            greens[#greens + 1] = {far = far, green = green_share(picture, px, py)}
        end
    end
    local best, best_middle = -math.huge, nil
    for middle = 0, RING_SPACING - 2, 2 do
        local agreement = ring_agreement(greens, middle)
        if agreement > best then
            best, best_middle = agreement, middle
        end
    end
    return best_middle
end

--- Answers how far two distances are apart when each is known only up to the spacing of the
--- rings. 02-12-2026
local function ring_gap(a, b)
    local gap = math.abs(a - b) % RING_SPACING
    return math.min(gap, RING_SPACING - gap)
end

--- Answers how many of a list of distances lie within 20 world units of one of them, each
--- known only up to the spacing of the rings, for the one that has most of the others near
--- it. 02-12-2026
local function most_agreeing(distances)
    local most = 0
    for _, middle in ipairs(distances) do
        local near = 0
        for _, other in ipairs(distances) do
            near = near + (ring_gap(middle, other) <= 20 and 1 or 0)
        end
        most = math.max(most, near)
    end
    return most
end

--- check_rings checks, in a frame of a near view, that the rings of the sheet are circles
--- around the place of the ground the radar would stand on. Along 12 directions from that
--- place the test finds how far out the middle of a ring lies. In at least 8 directions the
--- walk stays in the view, and all those distances but two at most agree to within 20
--- world units, a ninth of the way from one ring to the next; a ring the game draws around
--- a unit may disturb a walk. Rings around another place, or rings that do not lie on the
--- ground, are met nearer on one side and farther on the other. 02-12-2026
--- @param picture  The saved frame.
--- @param x, z     The place the mouse rests over, in world units.
--- @param unit     The player's commander, on whose body the walks read nothing.
function radar.check_rings(game, picture, x, z, unit)
    local distances = {}
    for turn = 0, 11 do
        local far = ring_at(game, picture, x, z, turn * math.pi / 6 + 0.1, unit)
        if far then
            distances[#distances + 1] = far
            print(string.format("sight radar: toward %d degrees the middle of a ring lies "
                    .. "%d world units from the radar's place, give or take whole rings",
                    turn * 30 + 6, far))
        end
    end
    local agreeing = most_agreeing(distances)
    harness.check(#distances >= 8, "the rings are met in most directions: " .. #distances
            .. " of 12")
    harness.check(agreeing >= #distances - 2, "the rings of the sheet are circles around the "
            .. "radar's place on the ground: " .. agreeing .. " of " .. #distances
            .. " distances agree")
end

--- Answers the mean greenness of the pixels within 3 pixels of a place of a picture.
--- 02-12-2026
local function mean_greenness(picture, px, py)
    local sum = 0
    for dy = -3, 3 do
        for dx = -3, 3 do
            sum = sum + greenness(picture, px + dx, py + dy)
        end
    end
    return sum / 49
end

--- check_unit_untinted checks that the sheet lies on the ground and not on a unit that
--- stands before it. The body of the commander has the same colours in the frame with the
--- sheet as in the frame before the radar was chosen, while the ground beside it has
--- turned green. 02-12-2026
--- @param before, picture  The frame saved before the radar was chosen, and the one with
---                         the sheet, from one view.
--- @param commander        The player's commander.
function radar.check_unit_untinted(game, before, picture, commander)
    local width, height = game.input.window_size()
    local at = game.camera_ctl.cam:project(commander.x, commander.y + commander.height / 2,
            commander.z, width, height)
    local px, py = math.floor(at[1]), math.floor(at[2])
    local body = mean_greenness(picture, px, py) - mean_greenness(before, px, py)
    local beside = mean_greenness(picture, px + 90, py) - mean_greenness(before, px + 90, py)
    print(string.format("sight radar: the sheet makes the body of the commander greener by "
            .. "%.1f and the ground beside it by %.1f", body, beside))
    harness.check(beside >= 14, string.format("the ground beside the commander is under the "
            .. "sheet: greener by %.1f", beside))
    harness.check(math.abs(body) <= 7, string.format("the commander, which stands before the "
            .. "ground, is not tinted by the sheet: greener by %.1f", body))
end

--- Answers whether a place of the map may be covered by the commander's own radar, which
--- the game shows in a paler green beside the sheet of the chosen radar. 02-12-2026
local function near_commander(x, z)
    return math.sqrt((x - START.x) ^ 2 + (z - START.z) ^ 2) < RADAR_REACH + 100
end

--- Answers whether a pixel of a picture, or one beside it, is greener than red by 14 or
--- more. 02-12-2026
local function is_green(picture, px, py)
    for dy = -1, 1 do
        for dx = -1, 1 do
            if greenness(picture, px + dx, py + dy) >= 14 then
                return true
            end
        end
    end
    return false
end

--- check_disc checks, in a frame taken from above the whole map, that the sheet is the disc
--- of the radar's reach around the place the mouse rests over. Along 24 directions from
--- that place the test looks at the ground 100 world units inside the reach and 100 beyond
--- it, where that lies on the map, in the view and away from the commander's own radar:
--- every place inside is green, and no place beyond is. 02-12-2026
--- @param picture  The saved frame.
--- @param x, z     The place the mouse rests over, in world units.
--- @param side     The length of a side of the map, in world units.
function radar.check_disc(game, picture, x, z, side)
    local inside, inside_green, beyond, beyond_green = 0, 0, 0, 0
    for turn = 0, 23 do
        local angle = math.rad(turn * 15 + 7)
        for _, far in ipairs({TOWER_REACH - 100, TOWER_REACH + 100}) do
            local wx, wz = x + far * math.cos(angle), z + far * math.sin(angle)
            local on_map = wx > 16 and wz > 16 and wx < side - 16 and wz < side - 16
            local px, py = ground.world_pixel(game, wx, wz)
            if on_map and px and not near_commander(wx, wz) then
                local green = is_green(picture, px, py)
                print(string.format("sight radar: %d world units toward %d degrees the "
                        .. "ground is %s", far, turn * 15 + 7, green and "green" or "not green"))
                if far < TOWER_REACH then
                    inside, inside_green = inside + 1, inside_green + (green and 1 or 0)
                else
                    beyond, beyond_green = beyond + 1, beyond_green + (green and 1 or 0)
                end
            end
        end
    end
    harness.check(inside >= 10 and beyond >= 4, "places inside and beyond the radar's reach "
            .. "lie in the view: " .. inside .. " and " .. beyond)
    harness.check(inside_green == inside, "the sheet reaches the radar's range in every "
            .. "direction: " .. inside_green .. " of " .. inside .. " places are green")
    harness.check(beyond_green == 0, "the sheet ends at the radar's range: " .. beyond_green
            .. " of " .. beyond .. " places beyond it are green")
end
return radar
