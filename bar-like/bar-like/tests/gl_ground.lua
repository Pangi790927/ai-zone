--- @file gl_ground.lua
--- This module is not a test: it holds the checks of the ground of bar-like put alone into
--- a target of several pictures, through the OpenGL layer and without a match, which
--- tests/gl/ground.lua makes on the flat map and tests/gl/hills.lua on the map of hills. The
--- scenes of src/gl/gl_test_scenes_ground.cpp fill a target of five pictures of colour and
--- one of depth and show one thing of it over the whole window; a check reads the saved
--- frame at pixels all over the window. For every pixel looked at, the camera tells which
--- place of the ground it shows, if any: there a picture must hold what it was asked to
--- take, and where no ground is drawn it must hold what it was cleared to. Places are named
--- by column and by row counted from the top. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

local checks = {}

--- The pixels between two that are looked at, along both axes. 02-12-2026
local STEP = 16

--- What the pictures of colour were cleared to, as bytes. 02-12-2026
checks.CLEARED = {128, 0, 128}

--- same answers whether two colours are the same, give or take a number in each channel.
--- 02-12-2026
function checks.same(r, g, b, colour, slack)
    return math.abs(r - colour[1]) <= slack and math.abs(g - colour[2]) <= slack
            and math.abs(b - colour[3]) <= slack
end
local same = checks.same

--- Answers whether a place lies in one of the finest pieces the ground was drawn in for the
--- last frame, more than a world unit from its rim. 02-12-2026
local function in_finest_piece(chosen, x, z)
    for at = 1, #chosen, 5 do
        local left, top, side = chosen[at + 1], chosen[at + 2], chosen[at + 3]
        if chosen[at] == 0 and x > left + 1 and x < left + side - 1 and z > top + 1
                and z < top + side - 1 then
            return true
        end
    end
    return false
end

--- looked_pixels answers the pixels a test looks at: for each its column `px` and row `py`,
--- and either `empty`, when it shows no ground, or the place of the ground it shows, as `x`
--- and `z`, with `way`, how far that place is from the eye, and `finest`, whether the place
--- is drawn in a piece of the finest level. A pixel that lies where the ground ends is left
--- out. A frame must have been drawn from the view. 02-12-2026
function checks.looked_pixels(game)
    local width, height = game.input.window_size()
    local cam, ground = game.world.camera(), game.world.ground()
    local chosen = game.render.ground_pieces():chosen()
    local pixels = {}
    for py = STEP // 2, height - 1, STEP do
        for px = STEP // 2, width - 1, STEP do
            local at = harness.ground_at(game, px, py)
            if at == false then
                pixels[#pixels + 1] = {px = px, py = py, empty = true}
            elseif at then
                local way = math.sqrt((at.x - cam.x) ^ 2 + (ground:height(at.x, at.z)
                        - cam.y) ^ 2 + (at.z - cam.z) ^ 2)
                pixels[#pixels + 1] = {px = px, py = py, x = at.x, z = at.z, way = way,
                        finest = in_finest_piece(chosen, at.x, at.z)}
            end
        end
    end
    return pixels
end

--- check_pixels checks one saved frame at every pixel looked at: `on_ground` answers
--- whether a pixel that shows the ground is right, and a pixel that shows none must have
--- the colour `beside`. It prints and checks how many pixels were wrong. 02-12-2026
function checks.check_pixels(picture, pixels, beside, on_ground, what)
    local grounds, wrong_ground, empties, wrong_empty = 0, 0, 0, 0
    for _, pixel in ipairs(pixels) do
        local r, g, b = picture.pixel(pixel.px, pixel.py)
        if pixel.empty then
            empties = empties + 1
            wrong_empty = wrong_empty + (same(r, g, b, beside, 2) and 0 or 1)
        else
            grounds = grounds + 1
            wrong_ground = wrong_ground + (on_ground(pixel, r, g, b) and 0 or 1)
        end
    end
    print(string.format("gl ground, %s: %d pixels on the ground, %d wrong; %d pixels beside "
            .. "it, %d wrong", what, grounds, wrong_ground, empties, wrong_empty))
    harness.check(grounds > 1000 and empties > 300, what .. ": ground and no ground are both "
            .. "seen: " .. grounds .. " and " .. empties .. " pixels")
    harness.check(wrong_ground == 0, what .. ": " .. wrong_ground .. " pixels on the ground "
            .. "do not hold what the picture was asked to take")
    harness.check(wrong_empty == 0, what .. ": " .. wrong_empty .. " pixels that show no "
            .. "ground do not hold what the picture was cleared to")
end

--- normal_bytes answers the direction the ground faces at a place, as the three bytes a
--- picture keeps it in, from the heights a small step to each side. 02-12-2026
function checks.normal_bytes(ground, x, z)
    local step = 1 / 64
    local nx = ground:height(x - step, z) - ground:height(x + step, z)
    local nz = ground:height(x, z - step) - ground:height(x, z + step)
    local length = math.sqrt(nx * nx + 4 * step * step + nz * nz)
    return {(nx / length + 1) * 127.5, (2 * step / length + 1) * 127.5,
            (nz / length + 1) * 127.5}
end

--- check_normals checks that the first picture holds the direction the ground itself faces,
--- to within 3 of 255, which is less than a degree. On a ground with hills a coarse piece
--- may show a calmer ground than the map has, so there only the pixels are checked whose
--- ground is drawn in a piece of the finest level. 02-12-2026
--- @param coarse_too  True when the pieces of every level are checked, as on flat ground.
--- @return How many of the pixels checked show ground that leans: a direction more than 12
---         of 255 from straight up along x or along z.
function checks.check_normals(game, pixels, coarse_too)
    local ground = game.world.ground()
    local picture = harness.gl_scene(game, "ground_normal")
    local leaning = 0
    checks.check_pixels(picture, pixels, checks.CLEARED, function(pixel, r, g, b)
        if not pixel.finest and not coarse_too then
            return true
        end
        local want = checks.normal_bytes(ground, pixel.x, pixel.z)
        local leans = math.abs(want[1] - 127.5) > 12 or math.abs(want[3] - 127.5) > 12
        leaning = leaning + (leans and 1 or 0)
        return same(r, g, b, want, 3)
    end, "the direction of the ground")
    return leaning
end

--- check_depth_same reads a frame of the test scene that compares the depth of the ground
--- with the depth the scene of bar-like left in the window, pixel by pixel: green where the
--- two are the same number, blue where the scene is nearer, red where the ground is nearer
--- than the scene that holds it, black where both hold nothing. Every pixel of the frame is
--- read. The scene is the ground and nothing else, so the ground is green everywhere, and
--- no pixel is blue or red. 02-12-2026
function checks.check_depth_same(game, pixels)
    local picture = harness.gl_scene(game, "ground_depth_same")
    local green, blue, black, other = 0, 0, 0, 0
    for y = 0, picture.height - 1 do
        for x = 0, picture.width - 1 do
            local r, g, b = picture.pixel(x, y)
            if r < 8 and g > 247 and b < 8 then
                green = green + 1
            elseif r < 8 and g < 8 and b > 247 then
                blue = blue + 1
            elseif r < 8 and g < 8 and b < 8 then
                black = black + 1
            else
                other = other + 1
            end
        end
    end
    print(string.format("gl ground, depth: %d pixels have the depth of the scene, at "
            .. "%d the scene is nearer, %d hold nothing, %d are otherwise", green, blue, black,
            other))
    harness.check(other == 0, "the ground is nowhere nearer than the scene that holds it, "
            .. "and nowhere at another depth: " .. other .. " pixels")
    harness.check(green > 300000, "the depth of the ground is the depth the scene left in "
            .. "the window: at " .. green .. " pixels")
    harness.check(blue == 0, "nothing of the scene stands before the ground: " .. blue
            .. " pixels")
    checks.check_pixels(picture, pixels, {0, 0, 0}, function(_, r, g, b)
        return r < 8 and g > 247 and b < 8
    end, "the depth of the ground")
end

--- Answers the number a byte stands for when it shows a number's part of a stretch of four
--- world units: the one nearest to where the number is expected. 02-12-2026
local function shown_near(byte, expected)
    local off = (byte / 255 * 4 - expected + 2) % 4 - 2
    return expected + off
end

--- check_world reads a frame of the test scene that takes every pixel of the ground back
--- into the world, through the depth of the ground and the matrix the camera drew the
--- scene with, and shows the place. That place lies on the ray of the pixel, whatever the
--- depth is; the check is that it also lies on the ground, to within `bounds.height` world
--- units of height, which leaves one place, and within `bounds.way` world units of the place
--- the camera names for the pixel, when that bound is given. It is made where the ground
--- lies within `bounds.reach` world units of the eye, because the depth tells a far place
--- less finely, and, unless `bounds.coarse_too` is set, only where the ground is drawn in a
--- piece of the finest level, because a coarser piece of a ground with hills is not the
--- ground itself. A byte of the saved frame tells a place to a 64th of a world unit.
--- 02-12-2026
--- @param bounds  A table with `height`, `reach`, `side` and, when wanted, `way` and
---                `coarse_too`.
--- @return How many pixels were checked, and how many of those show ground that lies
---         outside the square from 0 to `bounds.side` world units along x and z.
function checks.check_world(game, pixels, bounds)
    local width, height = game.input.window_size()
    local ground = game.world.ground()
    local worst_height, worst_way, checked, outside = 0, 0, 0, 0
    game.world.camera():write_mvp(vc.test_numbers:data(), width / height, 0, 0, 0, 1, 1, 1)
    vc.gl_test_numbers(vc.test_numbers:data(), 16)
    checks.check_pixels(harness.gl_scene(game, "ground_world"), pixels, checks.CLEARED,
            function(pixel, r, g, b)
        if pixel.way > bounds.reach or not (pixel.finest or bounds.coarse_too) then
            return true
        end
        local x, z = shown_near(r, pixel.x), shown_near(g, pixel.z)
        local above = math.abs(shown_near(b, ground:height(x, z)) - ground:height(x, z))
        local way = math.sqrt((x - pixel.x) ^ 2 + (z - pixel.z) ^ 2)
        worst_height, worst_way = math.max(worst_height, above), math.max(worst_way, way)
        checked = checked + 1
        outside = outside + ((math.min(x, z) < 0 or math.max(x, z) > bounds.side) and 1 or 0)
        return above <= bounds.height and (not bounds.way or way <= bounds.way)
    end, "the place the depth gives back")
    print(string.format("gl ground, the place the depth gives back: at %d pixels, %d of them "
            .. "outside the rectangle of a match, it is at most %.3f world units off the "
            .. "ground and %.3f from the place the camera names", checked, outside,
            worst_height, worst_way))
    return checked, outside
end

--- stat answers one of the counts of the last frame of OpenGL and of its replay.
--- 02-12-2026
function checks.stat(name)
    for _, entry in ipairs(vc.gl_draw_stats()) do
        if entry[1] == name then
            return entry[2]
        end
    end
    return -1
end

return checks
