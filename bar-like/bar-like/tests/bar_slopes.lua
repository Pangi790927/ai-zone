--- @file bar_slopes.lua
--- This module is not a test: it holds the checks that tests/bar/hills.lua and
--- tests/bar/away.lua make of a match of Beyond All Reason on ground that has slopes. The
--- units of the match stand at the heights the ground of the world answers, the player's
--- commander on ground that leans. From a near view of the commander, the ground that is
--- drawn lies where the camera of the scene puts those heights, to within a pixel: the
--- lines of the grid cross at the pixels the camera names, the lines beside the
--- commander's feet run where it names them, the ring the game lays around the commander
--- is its circle on that ground, and the commander hides the line behind it. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")

local slopes = {}

--- The angle of view, in degrees, that Recoil's camera is given to look at the commander
--- from close by, and the one it has otherwise. 02-12-2026
local NEAR_VIEW, USUAL_VIEW = "5", "45"

--- How much the ground under the commander must rise or fall for a unit of length, at the
--- least, for the commander to stand on a slope. 02-12-2026
local LEANING = 0.1

--- The step of the match from which the near view is looked at, and the frames that are run
--- at most to reach it. When a match begins the game lays a dark mark around a commander,
--- which hides the lines of the grid under it and has faded by this step. 02-12-2026
local SETTLED_STEPS, SETTLE_FRAMES = 450, 4000

--- check_units checks that every unit of the match stands at the height the ground of the
--- world answers for its place, to within half a world unit, and that the ground under the
--- commander leans. 02-12-2026
--- @param commander  The player's commander.
function slopes.check_units(game, commander)
    local map = game.world.ground()
    for _, unit in ipairs(game.world.units()) do
        local height = map:height(unit.x, unit.z)
        print(string.format("slopes: unit %d stands at %.1f, %.2f, %.1f, and the ground there "
                .. "is %.2f high", unit.id, unit.x, unit.y, unit.z, height))
        harness.check(math.abs(unit.y - height) <= 0.5, string.format("unit %d stands on the "
                .. "ground of the world: it is at %.2f and the ground at %.2f", unit.id, unit.y,
                height))
    end
    local x, z = commander.x, commander.z
    local lean = math.max(math.abs(map:height(x + 8, z) - map:height(x - 8, z)),
            math.abs(map:height(x, z + 8) - map:height(x, z - 8))) / 16
    harness.check(lean >= LEANING, string.format("the commander stands on a slope: the "
            .. "ground under it rises by %.2f for a unit of length", lean))
end

--- The width of a cell of the grid of the ground, in world units, and how far around the
--- commander the crossings of its lines are left out, where the commander, its ring and its
--- name hide the ground. 02-12-2026
local CELL, HIDDEN = 64, 120

--- check_crossings checks, in a frame of a near view of the commander, that the ground
--- that is drawn lies at the heights the ground of the world answers. At every crossing of
--- two dim lines of the grid in the view, the pixel the camera of the scene names for the
--- crossing at the height of the ground there shows a line, to within a pixel, and half a
--- cell away the pixel named shows the surface. A ground drawn higher or lower than the
--- map says puts the lines at other pixels. 02-12-2026
--- @param picture    The saved frame, as harness.read_ppm answers it.
--- @param commander  The player's commander.
function slopes.check_crossings(game, picture, commander)
    local first_x = math.floor(commander.x / CELL) * CELL
    local first_z = math.floor(commander.z / CELL) * CELL
    local looked, lines, gaps = 0, 0, 0
    for x = first_x - 8 * CELL, first_x + 8 * CELL, CELL do
        for z = first_z - 8 * CELL, first_z + 8 * CELL, CELL do
            local px, py = ground.world_pixel(game, x, z)
            local gx, gy = ground.world_pixel(game, x + CELL / 2, z + CELL / 2)
            local hidden = math.max(math.abs(x - commander.x), math.abs(z - commander.z))
                    < HIDDEN
            local bright = x % (8 * CELL) == 0 or z % (8 * CELL) == 0
            if px and gx and not hidden and not bright then
                looked = looked + 1
                lines = lines + (ground.near(picture, px, py, ground.is_line) and 1 or 0)
                gaps = gaps + (ground.is_surface(picture.pixel(gx, gy)) and 1 or 0)
            end
        end
    end
    print(string.format("slopes: %d crossings of lines looked at, %d show a line where the "
            .. "height of the ground puts it and %d show the ground beside it", looked, lines,
            gaps))
    harness.check(looked >= 12, "lines of the grid cross inside the view: " .. looked)
    harness.check(lines >= looked - 2, "the ground is drawn at the heights of the ground of "
            .. "the world: " .. lines .. " of " .. looked .. " crossings show a line")
    harness.check(gaps >= looked - 2, "the surface of the ground shows between the lines of "
            .. "the grid: " .. gaps .. " of " .. looked)
end

--- How far along a line of the grid, on each side of the commander, the ground beside the
--- commander is looked at: from 60 to 100 world units from it. 02-12-2026
local BESIDE = {60, 100}

--- Answers how many of the places of a stretch of a line of the grid show the line within a
--- pixel, and how many lay in the view. The places are taken every 2 world units; `place`
--- answers the x and the z of the one a number of world units along the line. 02-12-2026
local function line_shown(game, picture, place, from, to)
    local shown, looked = 0, 0
    for along = from, to, 2 do
        local px, py = ground.world_pixel(game, place(along))
        if px then
            looked = looked + 1
            shown = shown + (ground.near(picture, px, py, ground.is_line) and 1 or 0)
        end
    end
    return shown, looked
end

--- check_beside checks, in a frame of a near view of the commander, that the ground beside
--- the commander's feet is drawn at the heights of the ground of the world, which is where
--- the commander stands. The four lines of the grid around the commander, one before it,
--- one behind it and one to each side, are looked at on both sides of the commander: all
--- but five places of them at most show the line within a pixel of where the camera of the
--- scene puts the height of the ground. A ground drawn a world unit and a half too high,
--- which is two pixels in this view, fails here. 02-12-2026
--- @param picture    The saved frame, as harness.read_ppm answers it.
--- @param commander  The player's commander.
function slopes.check_beside(game, picture, commander)
    local line_x = math.floor(commander.x / CELL) * CELL
    local line_z = math.floor(commander.z / CELL) * CELL
    local shown, looked = 0, 0
    for _, line in ipairs({
        function(along) return commander.x + along, line_z end,
        function(along) return commander.x + along, line_z + CELL end,
        function(along) return line_x, commander.z + along end,
        function(along) return line_x + CELL, commander.z + along end,
    }) do
        for _, side in ipairs({-1, 1}) do
            local on, of = line_shown(game, picture, function(along)
                return line(side * along)
            end, BESIDE[1], BESIDE[2])
            shown, looked = shown + on, looked + of
        end
    end
    print(string.format("slopes: of %d places on the lines of the grid beside the commander, "
            .. "%d show the line within a pixel of where the height of the ground puts it",
            looked, shown))
    harness.check(looked >= 100, "the lines of the grid around the commander lie in the view: "
            .. looked .. " places")
    harness.check(shown >= looked - 5, "the ground beside the commander's feet is drawn at "
            .. "the height the commander stands at: " .. shown .. " of " .. looked
            .. " places show the line")
end

--- check_near_view waits until the ground around the commander is clear of what the game
--- lays there when a match begins, gives Recoil's camera a narrow angle of view, which
--- shows the commander from close by, saves two frames and checks them: the grid of the
--- ground lies where the camera of the scene puts the heights of the ground, around the
--- commander and beside its feet, the ring of the commander lies on that ground, and the
--- commander hides the line of the grid behind it. Recoil gets its usual angle of view back
--- afterwards. 02-12-2026
--- @param commander  The player's commander.
--- @param name       The name the frames are saved under, without ending.
function slopes.check_near_view(game, commander, name)
    harness.check(harness.frames_until(game, SETTLE_FRAMES, function()
        return vc.recoil_frame() >= SETTLED_STEPS
    end), "the match reaches the step at which the ground around the commander is clear")
    vc.recoil_setting("CamSpringFOV", NEAR_VIEW)
    harness.check(ground.wait_for_camera(game), "Recoil's camera comes to rest at the near view")
    local path = vc.app_root() .. "/test_run/" .. name .. ".ppm"
    local after_path = vc.app_root() .. "/test_run/" .. name .. "_after.ppm"
    harness.frames(game, 1, path)
    harness.frames(game, 1, after_path)
    local picture = harness.read_ppm(path)
    slopes.check_crossings(game, picture, commander)
    slopes.check_beside(game, picture, commander)
    ground.check_ring(game, picture, harness.read_ppm(after_path), commander)
    ground.check_standing(game, picture, commander, true)
    vc.recoil_setting("CamSpringFOV", USUAL_VIEW)
    harness.check(ground.wait_for_camera(game), "Recoil's camera comes back to rest")
end

return slopes
