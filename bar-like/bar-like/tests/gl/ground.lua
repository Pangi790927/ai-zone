--- @file ground.lua
--- This test checks the ground of bar-like put alone into a target of several pictures,
--- through the OpenGL layer and without a match, the way RecoilEngine's ground drawer fills
--- the pictures a game reads the ground from. The scenes of
--- src/gl/gl_test_scenes_ground.cpp fill a target of five pictures of colour and one of
--- depth and show one thing of it over the whole window; the test reads every saved frame
--- at pixels all over the window. The ground is the mock map, which has slopes, so the
--- directions the ground faces are checked on a slope. For every pixel looked at, the
--- camera tells which place of the ground it shows, if any: there each picture must hold
--- what it was asked to take, and where no ground is seen it must hold what it was cleared
--- to. The depth of the ground must be the very depth the whole scene left in the window,
--- and it must give back, through the matrix of the camera, the place of the ground the
--- pixel shows. Last, the whole scene is put into the window through a fog, which must
--- fade every pixel of the ground by the distance of its place from the eye. Places are
--- named by column and by row counted from the top. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

--- The pixels between two that are looked at, along both axes. 02-12-2026
local STEP = 16

--- How near the edge of the drawn ground a place may lie, in world units, before the pixel
--- that shows it is left out as neither ground nor empty. 02-12-2026
local EDGE = 0.4

--- What the pictures of colour were cleared to, what the three pictures of numbers were
--- given, and the alpha each of the five pictures has on the ground, all as bytes.
--- 02-12-2026
local CLEARED, CLEARED_ALPHA = {128, 0, 128}, 191
local VALUE, EMPTY, MISC = {51, 102, 153}, {0, 0, 0}, {255, 128, 64}
local ALPHAS = {255, 255, 255, 0, 128}

--- Answers whether two colours are the same, give or take a number in each channel.
--- 02-12-2026
local function same(r, g, b, colour, slack)
    return math.abs(r - colour[1]) <= slack and math.abs(g - colour[2]) <= slack
            and math.abs(b - colour[3]) <= slack
end

--- Answers the pixels the test looks at: for each its column and row, and either the place
--- of the ground it shows, as `x` and `z`, or `empty` when it shows no ground. A pixel that
--- shows the ground near its edge is left out. 02-12-2026
local function looked_pixels(game)
    local width, height = game.input.window_size()
    local cam, ground, grid = game.camera_ctl.cam, game.world.ground(), game.world.grid()
    local reach = grid.half_cells * grid.cell
    local pixels = {}
    for py = STEP // 2, height - 1, STEP do
        for px = STEP // 2, width - 1, STEP do
            local at = cam:ground_point(px + 0.5, py + 0.5, width, height, ground)
            local off = math.max(math.abs(at[1] - grid.x), math.abs(at[2] - grid.z))
            if at[3] == 0 or off > reach + EDGE then
                pixels[#pixels + 1] = {px = px, py = py, empty = true}
            elseif off < reach - EDGE then
                pixels[#pixels + 1] = {px = px, py = py, x = at[1], z = at[2]}
            end
        end
    end
    return pixels
end

--- Checks one saved frame at every pixel looked at: `on_ground` answers whether a pixel
--- that shows the ground is right, and a pixel that shows none must have the colour
--- `beside`. It prints and checks how many pixels were wrong. 02-12-2026
local function check_pixels(picture, pixels, beside, on_ground, what)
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

--- Answers the direction the ground faces at a place, as the three bytes a picture keeps it
--- in, from the heights a small step to each side. 02-12-2026
local function normal_bytes(ground, x, z)
    local step = 1 / 64
    local nx = ground:height(x - step, z) - ground:height(x + step, z)
    local nz = ground:height(x, z - step) - ground:height(x, z + step)
    local length = math.sqrt(nx * nx + 4 * step * step + nz * nz)
    return {(nx / length + 1) * 127.5, (2 * step / length + 1) * 127.5,
            (nz / length + 1) * 127.5}
end

--- The first picture holds the direction the ground itself faces, on its slopes as on its
--- level parts, to within 3 of 255, which is less than a degree. The test also checks that
--- the ground looked at is in fact sloped. 02-12-2026
local function check_normals(game, pixels)
    local ground = game.world.ground()
    local leaning = 0
    local picture = harness.gl_scene(game, "ground_normal")
    check_pixels(picture, pixels, CLEARED, function(pixel, r, g, b)
        local want = normal_bytes(ground, pixel.x, pixel.z)
        leaning = leaning + ((math.abs(want[1] - 127.5) > 12) and 1 or 0)
        return same(r, g, b, want, 3)
    end, "the direction of the ground")
    harness.check(leaning > 300, "the ground looked at has slopes: " .. leaning
            .. " pixels show ground that leans along x")
end

--- The second picture holds the colour of the ground alone. Where the whole scene shows the
--- ground, the two agree; where the whole scene shows a troop, the picture of the ground
--- shows what lies under the troop instead. 02-12-2026
local function check_colour(game, pixels, plain)
    local picture = harness.gl_scene(game, "ground_colour")
    local hidden = {}
    for _, troop in ipairs(game.troops.list) do
        local x, y = harness.troop_place(game, troop)
        x, y = math.floor(x), math.floor(y)
        local r, g, b = picture.pixel(x, y)
        local pr, pg, pb = plain.pixel(x, y)
        hidden[#hidden + 1] = math.abs(r - pr) + math.abs(g - pg) + math.abs(b - pb) > 90
                and math.max(r, g, b) - math.min(r, g, b) < 60
    end
    local without = 0
    for _, is_ground in ipairs(hidden) do
        without = without + (is_ground and 1 or 0)
    end
    harness.check(#hidden >= 18 and without == #hidden, "the picture of the ground shows the "
            .. "ground where a troop stands: at " .. without .. " of " .. #hidden .. " troops")
    local troops = 0
    check_pixels(picture, pixels, CLEARED, function(pixel, r, g, b)
        local pr, pg, pb = plain.pixel(pixel.px, pixel.py)
        local troop = math.max(pr, pg, pb) - math.min(pr, pg, pb) >= 60
        troops = troops + (troop and 1 or 0)
        return troop or same(r, g, b, {pr, pg, pb}, 2)
    end, "the colour of the ground")
    harness.check(troops < 200, "few of the pixels looked at show a troop or a coloured "
            .. "line: " .. troops)
end

--- A picture that takes four numbers holds them wherever the ground is seen. 02-12-2026
local function check_numbers(game, pixels, scene, colour, what)
    check_pixels(harness.gl_scene(game, scene), pixels, CLEARED, function(_, r, g, b)
        return same(r, g, b, colour, 2)
    end, what)
end

--- The alpha of each picture, shown as a grey in one of five upright bands of the window:
--- 1 for the direction and for the colour, and the fourth number of each picture of
--- numbers. Beside the ground every band shows the alpha the pictures were cleared to.
--- 02-12-2026
local function check_alphas(game, pixels)
    local width = game.input.window_size()
    local beside = {CLEARED_ALPHA, CLEARED_ALPHA, CLEARED_ALPHA}
    check_pixels(harness.gl_scene(game, "ground_alphas"), pixels, beside,
            function(pixel, r, g, b)
        local grey = ALPHAS[pixel.px * #ALPHAS // width + 1]
        return same(r, g, b, {grey, grey, grey}, 2)
    end, "the alpha of the five pictures")
end

--- The scene compares the depth of the ground with the depth the whole scene left in the
--- window, pixel by pixel: green where the two are the same number, blue where the scene is
--- nearer, red where the ground is nearer than the scene that holds it, black where both
--- hold nothing. Every pixel of the frame is read. None is red; the ground is green but
--- where a troop stands before it, which is blue. 02-12-2026
local function check_depth_same(game, pixels)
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
    print(string.format("gl ground, depth: %d pixels have the depth of the whole scene, at "
            .. "%d the scene is nearer, %d hold nothing, %d are otherwise", green, blue, black,
            other))
    harness.check(other == 0, "the ground is nowhere nearer than the scene that holds it, "
            .. "and nowhere at another depth: " .. other .. " pixels")
    harness.check(green > 300000, "the depth of the ground is the depth the whole scene "
            .. "left in the window: at " .. green .. " pixels")
    harness.check(blue > 2000 and blue < 40000, "only the troops stand before the ground: "
            .. blue .. " pixels")
    check_pixels(picture, pixels, {0, 0, 0}, function(_, r, g, b)
        return r < 8 and (g > 247) ~= (b > 247)
    end, "the depth of the ground")
end

--- Answers the number a byte stands for when it shows a number's part of a stretch of four
--- world units: the one nearest to where the number is expected. 02-12-2026
local function shown_near(byte, expected)
    local off = (byte / 255 * 4 - expected + 2) % 4 - 2
    return expected + off
end

--- The scene takes every pixel of the ground back into the world, through the depth of the
--- ground and the matrix the camera drew the scene with, and shows the place. That place
--- lies on the ray of the pixel, whatever the depth is; the test checks that it also lies
--- on the ground, to within 0.08 world units of height, which leaves one place. It is
--- within half a world unit of the place the camera names for the pixel: the two differ
--- because the drawn ground is flat inside a cell, which shifts a place along a ray that
--- skims the ground. 02-12-2026
local function check_world(game, pixels)
    local width, height = game.input.window_size()
    local ground = game.world.ground()
    local worst_height, worst_way = 0, 0
    game.camera_ctl.cam:write_mvp(vc.push_data:data(), width / height, 0, 0, 0, 1, 1, 1)
    vc.gl_test_numbers(vc.push_data:data(), 16)
    check_pixels(harness.gl_scene(game, "ground_world"), pixels, CLEARED,
            function(pixel, r, g, b)
        local x, z = shown_near(r, pixel.x), shown_near(g, pixel.z)
        local above = math.abs(shown_near(b, ground:height(x, z)) - ground:height(x, z))
        local way = math.sqrt((x - pixel.x) ^ 2 + (z - pixel.z) ^ 2)
        worst_height, worst_way = math.max(worst_height, above), math.max(worst_way, way)
        return above <= 0.08 and way <= 0.5
    end, "the place the depth gives back")
    print(string.format("gl ground, the place the depth gives back: at most %.3f world units "
            .. "off the ground and %.3f from the place the camera names", worst_height,
            worst_way))
end

--- The colour of the fog of the scene, as bytes, and the distances from the eye at which it
--- begins and ends, in world units; the ground looked at lies on both sides of each.
--- 02-12-2026
local FOG, FOG_START, FOG_END = {255, 128, 0}, 20, 42

--- The scene puts the whole scene into the window through a fog. Every pixel of the ground
--- has the colour it has without the fog, mixed with the colour of the fog by the distance
--- of its place from the eye, to within 4 of 255: its own colour up to where the fog
--- begins, the colour of the fog from where it ends. Where the scene drew nothing there is
--- no fog. 02-12-2026
local function check_fog(game, pixels, plain)
    local width, height = game.input.window_size()
    local cam, ground = game.camera_ctl.cam, game.world.ground()
    --- The block the meshes were staged in is free once they are on the card. 02-12-2026
    local block = vc.mesh_staging:data()
    cam:write_mvp(block, width / height, 0, 0, 0, 1, 1, 1)
    vc.write_f32(block, 64, {cam.x, cam.y, cam.z, FOG_START, FOG_END})
    vc.gl_test_numbers(block, 21)
    local clear, mixed, full = 0, 0, 0
    local er, eg, eb = plain.pixel(5, 5)
    check_pixels(harness.gl_scene(game, "ground_fog"), pixels, {er, eg, eb},
            function(pixel, r, g, b)
        local way = math.sqrt((pixel.x - cam.x) ^ 2 + (ground:height(pixel.x, pixel.z)
                - cam.y) ^ 2 + (pixel.z - cam.z) ^ 2)
        local seen = math.max(0, math.min(1, (FOG_END - way) / (FOG_END - FOG_START)))
        local pr, pg, pb = plain.pixel(pixel.px, pixel.py)
        clear = clear + (seen == 1 and 1 or 0)
        full = full + (seen == 0 and 1 or 0)
        mixed = mixed + ((seen > 0.2 and seen < 0.8) and 1 or 0)
        --- A troop stands above the ground, nearer to the eye than the ground behind it,
        --- so its pixels are left out. 02-12-2026
        local troop = math.max(pr, pg, pb) - math.min(pr, pg, pb) >= 60
        return troop or same(r, g, b, {FOG[1] + (pr - FOG[1]) * seen,
                FOG[2] + (pg - FOG[2]) * seen, FOG[3] + (pb - FOG[3]) * seen}, 4)
    end, "the scene seen through a fog")
    harness.check(clear > 100 and mixed > 300 and full > 100, "the ground lies before the "
            .. "fog, in it and beyond it: " .. clear .. ", " .. mixed .. " and " .. full
            .. " pixels")
end

--- Answers one of the counts of the last frame of OpenGL and of its replay. 02-12-2026
local function stat(name)
    for _, entry in ipairs(vc.gl_draw_stats()) do
        if entry[1] == name then
            return entry[2]
        end
    end
    return -1
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    local pixels = looked_pixels(game)
    check_normals(game, pixels)
    harness.check(stat("pictures of the ground put in") == 1 and stat("pictures of the scene "
            .. "put in") == 1, "a scene takes the ground in once and the whole scene once")
    harness.check(stat("aimed at a framebuffer object whose arrangement of attachments is "
            .. "not served") == 0, "nothing aimed at the six pictures is left out")
    check_colour(game, pixels, plain)
    check_numbers(game, pixels, "ground_value", VALUE, "a picture of three numbers")
    check_numbers(game, pixels, "ground_empty", EMPTY, "a picture that takes nothing")
    check_numbers(game, pixels, "ground_misc", MISC, "a picture of numbers with an alpha")
    check_alphas(game, pixels)
    check_depth_same(game, pixels)
    check_world(game, pixels)
    check_fog(game, pixels, plain)
    return harness.passed()
end
