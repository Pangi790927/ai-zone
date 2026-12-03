--- @file bar_ground.lua
--- This module holds the checks a test makes of the ground of bar-like in a saved frame of a
--- match of Beyond All Reason, in the program that has the OpenGL layer. The scene of bar-like
--- draws the ground, a grey surface with a grid of lines on it, from Recoil's view, and its
--- picture is put into OpenGL's picture with its depth; the game draws everything else with
--- OpenGL. The checks tell, from the pixels, that the two are one picture: that the grid
--- lies where Recoil's view puts it, that what the game draws lies where the camera of the
--- scene puts it, and that each hides the other as their depths ask. A place is looked for
--- at the height the ground of the world has there, so the checks hold on any map. Colours
--- are told apart loosely, because the game lays its own light and its own shade over the
--- picture and sharpens it. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

local ground = {}

--- The level of the flat map, and the width of a cell of the grid, in world units.
--- 01-12-2026
ground.LEVEL = 100
local CELL = 64

--- How far the commander of a match builds, in world units; the game draws a green ring of
--- that radius around it. 01-12-2026
local BUILD_REACH = 145

--- The part of the window that the interface of the game leaves free, as {left, top, right,
--- bottom}. 01-12-2026
local FREE = {270, 70, 1130, 610}
ground.FREE = FREE

--- Answers whether a pixel shows a dim line of the grid, which is darker than the ground and
--- a little blue, to within what the game's darkening of unseen ground takes from it. The
--- brighter lines, every eighth, have nearly the lightness of the ground and are not
--- looked for. 02-12-2026
local function is_line(r, g, b)
    return math.abs(r - 34) <= 12 and math.abs(g - 42) <= 12 and math.abs(b - 54) <= 14
end

--- Answers whether a pixel shows the surface of the ground between the lines: a grey
--- without colour, which the game may have darkened where the player sees nothing.
--- 02-12-2026
local function is_surface(r, g, b)
    return r >= 80 and math.abs(r - g) <= 10 and math.abs(b - r) <= 10
end

--- Answers whether a pixel shows the green of the ring the game draws around the commander.
--- 01-12-2026
local function is_ring(r, g, b)
    return g > 140 and g > r + 40 and g > b + 30
end

--- Answers whether a pixel within one pixel of a place of a picture passes a test.
--- 01-12-2026
local function near(picture, x, y, test)
    for dy = -1, 1 do
        for dx = -1, 1 do
            if test(picture.pixel(x + dx, y + dy)) then
                return true
            end
        end
    end
    return false
end

--- height answers how high the ground of the world is at a place. 02-12-2026
function ground.height(game, x, z)
    return game.world.ground():height(x, z)
end

--- world_pixel answers the pixel a place of the world is drawn at through the camera of the
--- scene, or nil when that pixel lies outside the free part of the window. 02-12-2026
--- @param x, z  The place on the plane, in world units.
--- @param y     The height of the place; the height of the ground there when it is left out.
--- @return px, py  The column and the row of the pixel, counted from the top left corner.
function ground.world_pixel(game, x, z, y)
    local width, height = game.input.window_size()
    local place = game.world.camera():project(x, y or ground.height(game, x, z), z, width,
            height)
    local px, py = math.floor(place[1]), math.floor(place[2])
    if place[3] == 0 or px < FREE[1] or px > FREE[3] or py < FREE[2] or py > FREE[4] then
        return nil
    end
    return px, py
end
local world_pixel = ground.world_pixel

--- What tells a line of the grid, the surface of the ground and the game's ring in a
--- pixel, and the search around a pixel, for the checks of tests/bar_slopes.lua.
--- 02-12-2026
ground.is_line, ground.is_surface, ground.is_ring, ground.near = is_line, is_surface, is_ring,
        near

--- wait_for_camera runs frames until Recoil's camera has come to rest: the game moves it by
--- itself when a match begins, and it glides to a new view when a setting changes it. The
--- camera rests when the place of the eye and the pixel of one place of the ground stay the
--- same for 20 frames. 01-12-2026
--- @param game  The game, as a test receives it.
--- @return True when the camera came to rest within 600 frames.
function ground.wait_for_camera(game)
    local cam = game.world.camera()
    local width, height = game.input.window_size()
    local last, still = "", 0
    for _ = 1, 600 do
        harness.frames(game, 1)
        local place = cam:project(2048, ground.height(game, 2048, 2048), 2048, width, height)
        local now = string.format("%.2f %.2f %.2f %.1f %.1f", cam.x, cam.y, cam.z, place[1],
                place[2])
        still = now == last and still + 1 or 0
        last = now
        if still >= 20 then
            return true
        end
    end
    return false
end

--- The parts of the game's interface the test relies on, by the names of their files.
--- 02-12-2026
local relied = {}

--- rely_on names the parts of the game's interface a test relies on, and tells the game
--- that the player was greeted before: a player the game has not met gets lines of text
--- over the middle of the window. It is called before the first frame of the test, while
--- the match has not loaded its interface yet. 02-12-2026
--- @param files  The names of the files of the parts, such as "gfx_ssao.lua".
function ground.rely_on(files)
    relied = files
    vc.recoil_setting("WelcomeMessagePlayed", "1")
    for _, file in ipairs(files) do
        vc.recoil_log_watch("<" .. file .. ">")
        vc.recoil_log_watch("Removed:  LuaUI/Widgets/" .. file)
    end
end

--- check_relied checks, once the match runs, that the game loaded every part rely_on named
--- and took none of them out again, and that RecoilEngine's ground drawer fills the
--- pictures the game reads the ground from. A match that starts with a part switched off
--- in its stored settings fails here, by name, and not in the checks of what the part
--- paints. 02-12-2026
function ground.check_relied()
    for _, file in ipairs(relied) do
        harness.check(vc.recoil_log_seen("<" .. file .. ">") > 0, "the test relies on the "
                .. "part " .. file .. " of the game's interface, and the match did not load "
                .. "it: it is switched off in the settings the match started with")
        harness.check(vc.recoil_log_seen("Removed:  LuaUI/Widgets/" .. file) == 0, "the "
                .. "test relies on the part " .. file .. " of the game's interface, and the "
                .. "game took it out again")
    end
    local filled = 0
    for _, entry in ipairs(vc.gl_draw_stats()) do
        filled = entry[1] == "pictures of the ground put in" and entry[2] or filled
    end
    harness.check(filled == 1, "the test relies on the pictures the game reads the ground "
            .. "from, and the last frame filled them " .. filled .. " times: the settings "
            .. "AllowDeferredMapRendering or AllowDrawMapDeferredEvents are off")
end

--- aim_camera holds the arrow keys that bring a place toward a place of the window, until
--- it is within 40 pixels of it, and lets the camera come to rest. A place that is drawn
--- right of where it is wanted asks for the camera to go right, and one drawn below it for
--- the camera to go back. 02-12-2026
--- @param script  The scripted devices of the test.
--- @param aim     The place of the window, as {x, y}.
--- @param pixel   A function that answers the pixel the place is drawn at now, as x and y.
--- @return True when the place came there within 400 frames.
function ground.aim_camera(game, script, aim, pixel)
    local arrows = {vc.GLFW_KEY_LEFT, vc.GLFW_KEY_RIGHT, vc.GLFW_KEY_UP, vc.GLFW_KEY_DOWN}
    local aimed = harness.frames_until(game, 400, function()
        local px, py = pixel()
        script.keys[vc.GLFW_KEY_RIGHT] = px > aim[1] + 40 or nil
        script.keys[vc.GLFW_KEY_LEFT] = px < aim[1] - 40 or nil
        script.keys[vc.GLFW_KEY_DOWN] = py > aim[2] + 40 or nil
        script.keys[vc.GLFW_KEY_UP] = py < aim[2] - 40 or nil
        for _, key in ipairs(arrows) do
            if script.keys[key] then
                return false
            end
        end
        return true
    end)
    ground.wait_for_camera(game)
    return aimed
end

--- Answers whether a line of the grid at a distance along x or z is one of the brighter
--- ones, which the checks leave out. 02-12-2026
local function is_bright_line(at)
    return at % (8 * CELL) == 0
end

--- Looks at crossings of dim lines of the grid, each named by its x and z, and answers how
--- many lie in the view, at how many the pixel the camera of the scene names shows a line,
--- and at how many the surface of the ground shows half a cell away. 02-12-2026
local function count_crossings(game, picture, crossings)
    local looked, lines, gaps = 0, 0, 0
    for _, at in ipairs(crossings) do
        local px, py = world_pixel(game, at[1], at[2])
        local gx, gy = world_pixel(game, at[1] + CELL / 2, at[2] + CELL / 2)
        if px and gx then
            looked = looked + 1
            lines = lines + (near(picture, px, py, is_line) and 1 or 0)
            gaps = gaps + (is_surface(picture.pixel(gx, gy)) and 1 or 0)
        end
    end
    return looked, lines, gaps
end

--- check_grid checks that the grid of the ground of bar-like is drawn in Recoil's view, in
--- a frame taken from above the map. At crossings of two dim lines, one in every 512 world
--- units along x and z, the pixel the camera of the scene names for the place shows a line,
--- and half a cell of the grid away from the crossing it shows the surface of the ground. A
--- ring or a name the game draws may hide one or two. 02-12-2026
--- @param picture  The saved frame, as harness.read_ppm answers it.
--- @param side     The length of a side of the map, in world units.
function ground.check_grid(game, picture, side)
    local crossings = {}
    for x = 3 * CELL, side - CELL, 8 * CELL do
        for z = 3 * CELL, side - CELL, 8 * CELL do
            crossings[#crossings + 1] = {x, z}
        end
    end
    local looked, lines, gaps = count_crossings(game, picture, crossings)
    print(string.format("gl grid: %d crossings of lines looked at, %d show a line and %d show "
            .. "the ground beside it", looked, lines, gaps))
    harness.check(looked >= 12, "lines of the grid cross inside the view: " .. looked)
    harness.check(lines >= looked * 0.95, "nearly every crossing of the grid is drawn where "
            .. "Recoil's view puts it: " .. lines .. " of " .. looked)
    harness.check(gaps >= looked - 1, "the surface of the ground shows between the lines of "
            .. "the grid: " .. gaps .. " of " .. looked)
end

--- check_cells checks, in a frame of a near view, that the ground of bar-like lies under
--- what the game draws around a place. It looks at the crossings of the dim lines of the
--- grid that lie more than 320 world units from the place along x or z, where the game
--- draws little: at nearly every one the pixel the camera of the scene names shows a line,
--- and half a cell away it shows the surface of the ground. A few may be hidden by a ring
--- or by smoke. 02-12-2026
--- @param picture  The saved frame, as harness.read_ppm answers it.
--- @param unit     The place, a table with `x` and `z` in world units, such as a unit.
function ground.check_cells(game, picture, unit)
    local first_x = math.floor(unit.x / CELL) * CELL
    local first_z = math.floor(unit.z / CELL) * CELL
    local crossings = {}
    for x = first_x - 12 * CELL, first_x + 12 * CELL, CELL do
        for z = first_z - 12 * CELL, first_z + 12 * CELL, CELL do
            local away = math.max(math.abs(x - unit.x), math.abs(z - unit.z)) > 320
            if away and not is_bright_line(x) and not is_bright_line(z) then
                crossings[#crossings + 1] = {x, z}
            end
        end
    end
    local looked, lines, gaps = count_crossings(game, picture, crossings)
    print(string.format("gl cells: %d crossings of lines looked at, %d show a line and %d show "
            .. "the ground beside it", looked, lines, gaps))
    harness.check(looked >= 12, "lines of the grid cross inside the view: " .. looked)
    harness.check(lines >= looked * 0.9, "the grid lies where Recoil's view puts it: "
            .. lines .. " of " .. looked .. " crossings show a line")
    harness.check(gaps >= looked * 0.8, "the surface of the ground shows between the lines "
            .. "of the grid: " .. gaps .. " of " .. looked)
end

--- Answers how many of the places looked at along a walk outward from an edge of the
--- rectangle, from 40 to 200 world units beyond it, show the ground of bar-like, its
--- surface or a line of its grid, and how many places were looked at. 02-12-2026
--- @param place  A function that answers the x and the z of the place a number of world units
---               inside the edge.
local function ground_beyond(game, picture, place)
    local shown, looked = 0, 0
    for outside = 40, 200, 40 do
        local x, z = place(-outside)
        local px, py = world_pixel(game, x, z)
        if px then
            local r, g, b = picture.pixel(px, py)
            looked = looked + 1
            shown = shown + ((is_surface(r, g, b) or near(picture, px, py, is_line)) and 1 or 0)
        end
    end
    return shown, looked
end

--- Answers whether a dim line of the grid that runs up to an edge of the rectangle runs on
--- across it: 18 world units inside the edge and 18 beyond it, the pixel the camera of the
--- scene names shows the line. It answers nil where either place lies outside the free part
--- of the window. 02-12-2026
--- @param place  A function that answers the x and the z of the place a number of world units
---               inside the edge, on the line.
local function line_crosses_edge(game, picture, place)
    local in_x, in_y = world_pixel(game, place(18))
    local out_x, out_y = world_pixel(game, place(-18))
    if not in_x or not out_x then
        return nil
    end
    return near(picture, in_x, in_y, is_line) and near(picture, out_x, out_y, is_line)
end

--- check_beyond_edges checks, in a frame taken from above the map, that the ground of
--- bar-like goes on beyond the edges of the rectangle RecoilEngine plays on, the square from
--- 0 to `side` world units, as one ground with the ground inside. Every dim line of the
--- grid that runs up to an edge shows 18 world units inside the edge, which is three
--- pixels, and 18 beyond it, where the camera of the scene puts it: that fails when the
--- ground ends at the edge, when the picture of the scene is shifted against the camera of
--- the scene, and when something the game draws lies over the ground there. Farther out,
--- up to 200 world units beyond the edge, every place looked at shows the surface of the
--- ground or a line of its grid. 02-12-2026
--- @param picture  The saved frame, as harness.read_ppm answers it.
--- @param side     The length of a side of the rectangle, in world units.
function ground.check_beyond_edges(game, picture, side)
    local edges = {
        function(along, inside) return along, inside end,
        function(along, inside) return along, side - inside end,
        function(along, inside) return inside, along end,
        function(along, inside) return side - inside, along end,
    }
    local looked, right, shown, shown_of = 0, 0, 0, 0
    for _, edge in ipairs(edges) do
        for along = CELL * 3, side - CELL * 2, CELL * 4 do
            local function place(inside)
                return edge(along, inside)
            end
            local crosses = line_crosses_edge(game, picture, place)
            if crosses ~= nil and not is_bright_line(along) then
                looked = looked + 1
                right = right + (crosses and 1 or 0)
            end
            --- The places beside the line are looked at half a cell along the edge from it.
            --- 02-12-2026
            local beyond, of = ground_beyond(game, picture, function(inside)
                return edge(along + CELL / 2, inside)
            end)
            shown, shown_of = shown + beyond, shown_of + of
        end
    end
    print(string.format("gl beyond the edges: of %d lines of the grid that run up to an edge "
            .. "of the rectangle, %d run on across it; of %d places beyond the edges, %d show "
            .. "the ground of bar-like", looked, right, shown_of, shown))
    harness.check(looked >= 8, "the edges of the rectangle lie inside the view: " .. looked)
    harness.check(right == looked, "the grid of the ground runs on across the edges of the "
            .. "rectangle, where the camera of the scene puts it: " .. right .. " of " .. looked
            .. " lines")
    harness.check(shown_of >= 20 and shown == shown_of, "the ground of bar-like is drawn "
            .. "beyond the edges of the rectangle: at " .. shown .. " of " .. shown_of
            .. " places")
end

--- Answers, for the 360 directions around the commander, the pixels the camera of the scene
--- names for the places on the ground that lie in that direction at the commander's reach,
--- give or take 5 world units. A direction whose places lie under the interface of the
--- game is left out. 01-12-2026
local function reach_pixels(game, unit)
    local directions = {}
    for degree = 0, 359 do
        local angle, pixels = math.rad(degree), {}
        for reach = BUILD_REACH - 5, BUILD_REACH + 5 do
            local px, py = world_pixel(game, unit.x + reach * math.cos(angle),
                    unit.z + reach * math.sin(angle))
            pixels[#pixels + 1] = px and {px, py} or nil
        end
        if #pixels == 11 then
            directions[#directions + 1] = pixels
        end
    end
    return directions
end

--- Answers in how many of a list of directions the green ring shows at one of the pixels,
--- within a pixel. 01-12-2026
local function ring_shown(picture, directions)
    local shown = 0
    for _, pixels in ipairs(directions) do
        for _, at in ipairs(pixels) do
            if near(picture, at[1], at[2], is_ring) then
                shown = shown + 1
                break
            end
        end
    end
    return shown
end

--- check_ring checks that the green ring the game draws around the commander is the circle
--- of the commander's reach around the place Recoil names for the commander, lying on the
--- ground of bar-like, as the camera of the scene sees it. The game's shader reads the
--- height to lay the ring at from the texture of the map's heights. From the pixel of the
--- place under the commander the test walks outward in eight directions until it meets the
--- ring, asks the camera of the scene which place of the ground is drawn at the pixel, and
--- measures how far that place is from the commander. The ring is met in at least six
--- directions, the others being under the interface of the game, and every distance is the
--- reach to within 4 world units, which is the width of the ring and a pixel more: that
--- fails when the camera of the scene is another one or is turned over, and when the ring
--- lies at another height than the ground, which from this view shifts it by many pixels.
--- The ring lies on the ground where the lines of the grid lie, so the test also checks
--- that it is drawn whole there and stays as it is from one frame to the next: nearly all
--- of the 360 directions around the commander show the ring, in this frame and in the one
--- after it. 01-12-2026
--- @param picture  The saved frame, as harness.read_ppm answers it.
--- @param after    The frame saved right after it, from the same view.
--- @param unit     The player's commander.
function ground.check_ring(game, picture, after, unit)
    local cam = game.world.camera()
    local width, height = game.input.window_size()
    local base = cam:project(unit.x, ground.height(game, unit.x, unit.z), unit.z, width,
            height)
    local least, most, found = math.huge, 0, 0
    for turn = 0, 7 do
        local dx, dy = math.cos(turn * math.pi / 4), math.sin(turn * math.pi / 4)
        for step = 60, 400 do
            local px, py = math.floor(base[1] + dx * step), math.floor(base[2] + dy * step)
            if px < FREE[1] or px > FREE[3] or py < FREE[2] or py > FREE[4] then
                break
            end
            if is_ring(picture.pixel(px, py)) then
                local at = cam:ground_point(px + 0.5, py + 0.5, width, height,
                        game.world.ground())
                local far = math.sqrt((at[1] - unit.x) ^ 2 + (at[2] - unit.z) ^ 2)
                least, most, found = math.min(least, far), math.max(most, far), found + 1
                break
            end
        end
    end
    print(string.format("gl ring: the green ring is met in %d of 8 directions, between %.1f "
            .. "and %.1f world units from the commander", found, least, most))
    harness.check(found >= 6, "the ring around the commander is met in most directions: "
            .. found .. " of 8")
    harness.check(least >= BUILD_REACH - 4 and most <= BUILD_REACH + 4, string.format(
            "the ring is the circle of the commander's reach on the ground, through the "
            .. "camera of the scene: from %.1f to %.1f world units", least, most))

    local pixels = reach_pixels(game, unit)
    local first, second = ring_shown(picture, pixels), ring_shown(after, pixels)
    print(string.format("gl ring: of %d directions around the commander the ring shows in "
            .. "%d, and in %d in the next frame", #pixels, first, second))
    harness.check(#pixels >= 180 and first >= #pixels * 0.95, "the ring is drawn whole "
            .. "where it lies on the ground: " .. first .. " of " .. #pixels .. " directions")
    harness.check(math.abs(first - second) <= 2, "the ring stays as it is from one frame to "
            .. "the next: " .. first .. " and " .. second .. " directions")
end

--- Answers how many of the places of a stretch of a line of the grid, taken every 2 world
--- units along x at one z, show the line: at the very pixel the camera names, or, with
--- `around`, within a pixel of it. 02-12-2026
local function line_pixels(game, picture, z, from_x, to_x, around)
    local shown, looked = 0, 0
    for x = from_x, to_x, 2 do
        local px, py = world_pixel(game, x, z)
        if px then
            local seen = around and near(picture, px, py, is_line)
                    or is_line(picture.pixel(px, py))
            looked = looked + 1
            shown = shown + (seen and 1 or 0)
        end
    end
    return shown, looked
end

--- check_standing checks, in a frame of a near view, that the commander stands on the ground
--- of bar-like. The line of the grid behind the commander, as the camera looks, runs behind
--- its body: beside the commander the line is seen, and where the body stands before it the
--- pixels show the body and not the line. That fails when the depth the scene left in
--- OpenGL's picture is nearer than the commander, and it fails when the grid is not in the
--- picture at all. 02-12-2026
--- @param picture  The saved frame, as harness.read_ppm answers it.
--- @param unit     The player's commander.
--- @param leaning  True on ground that leans, where the line runs aslant through the
---                 picture: beside the commander it is then looked for within a pixel of
---                 the pixel the camera names.
function ground.check_standing(game, picture, unit, leaning)
    local behind = math.floor(unit.z / CELL) * CELL
    local left, left_of = line_pixels(game, picture, behind, unit.x - 100, unit.x - 60, leaning)
    local right, right_of = line_pixels(game, picture, behind, unit.x + 60, unit.x + 100,
            leaning)
    local over, over_of = line_pixels(game, picture, behind, unit.x - 12, unit.x + 12)
    print(string.format("gl standing: the line behind the commander shows at %d of %d places "
            .. "left of it, %d of %d right of it and %d of %d where its body is", left,
            left_of, right, right_of, over, over_of))
    harness.check(left_of >= 15 and left >= left_of - 3 and right >= right_of - 3,
            "the line of the grid behind the commander is seen beside it")
    harness.check(over_of >= 10 and over <= 1, "the body of the commander hides the line of "
            .. "the grid behind it: the line shows at " .. over .. " of " .. over_of
            .. " places")
end

return ground
