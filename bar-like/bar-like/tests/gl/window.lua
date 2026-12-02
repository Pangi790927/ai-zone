--- @file window.lua
--- This test checks the picture of OpenGL's window, through the OpenGL layer of bar-like and
--- without a match: the stencil test in it, a clearing of a part of it, opaque colours as
--- OpenGL wrote them, a copy out of it into a texture, the answers to the reading back of
--- pixels, the depth of the scene of bar-like in it, and that the picture takes a new size of
--- the window. Every scene begins as a frame of RecoilEngine does: the window is cleared and
--- then given the scene of bar-like, so the game's own picture is what shows where OpenGL
--- drew nothing after that. The test reads the saved frames. Places are named as OpenGL names
--- them, by column and by row counted from the bottom. 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

local GREEN, CYAN, ORANGE, WHITE = {0, 255, 0}, {0, 255, 255}, {255, 128, 0}, {255, 255, 255}
local MAGENTA, YELLOW = {255, 0, 255}, {255, 255, 0}

--- The size the window is given to see the picture follow it. 01-12-2026
local RESIZED = {1024, 640}

--- Of the cyan square from (250, 250) to (450, 450), only the part where the stencil was set
--- shows, the square from (300, 300) to (400, 400); the magenta one, drawn after the stencil
--- was cleared, shows nowhere. 01-12-2026
local function check_stencil(game, plain)
    local picture = harness.gl_scene(game, "window_stencil")
    harness.gl_pixel_is(picture, 350, 350, CYAN, "inside the square of the stencil")
    harness.gl_pixel_is(picture, 301, 301, CYAN, "the first pixel inside the square")
    harness.gl_pixel_is(picture, 398, 398, CYAN, "the last pixel inside the square")
    for _, at in ipairs({{270, 350}, {430, 350}, {350, 270}, {350, 430}, {298, 298}}) do
        harness.gl_pixel_same(picture, plain, at[1], at[2], "outside the square of the stencil")
    end
    harness.check(game.render.gl_items == 3, "the three draws are replayed, the first without "
            .. "colour: " .. game.render.gl_items)
end

--- The clearing limited to the box from (550, 350) to (650, 450) gives the middle of the
--- orange square the colour the clearing names, magenta, as OpenGL clears its window; beside
--- the square the game's own picture stays. 01-12-2026
local function check_clear_box(game, plain)
    local picture = harness.gl_scene(game, "window_clear_box")
    local kept = {{520, 400}, {680, 400}, {600, 320}, {600, 480}, {548, 348}, {651, 451}}
    for _, at in ipairs(kept) do
        harness.gl_pixel_is(picture, at[1], at[2], ORANGE, "the square outside the cleared box")
    end
    for _, at in ipairs({{600, 400}, {551, 351}, {648, 448}}) do
        harness.gl_pixel_is(picture, at[1], at[2], MAGENTA, "inside the cleared box")
    end
    harness.gl_pixel_same(picture, plain, 450, 400, "left of the square")
end

--- An opaque colour of OpenGL comes out as OpenGL wrote it, to within the one step of
--- rounding that the way through linear light may cost. 01-12-2026
local function check_colours(game)
    local picture = harness.gl_scene(game, "window_colours")
    local colours = {{13, 77, 201}, {250, 128, 3}, {128, 128, 128}, {1, 2, 3}}
    for i, want in ipairs(colours) do
        local r, g, b = harness.gl_pixel(picture, 70 + 50 * i, 620)
        local exact = math.abs(r - want[1]) <= 1 and math.abs(g - want[2]) <= 1
                and math.abs(b - want[3]) <= 1
        harness.check(exact, string.format("opaque colour %d is %d %d %d, want %d %d %d", i, r, g,
                b, want[1], want[2], want[3]))
    end
end

--- The green square at (100, 500) was copied out of the window into a texture, which was drawn
--- at (300, 500). 01-12-2026
local function check_copy(game, plain)
    local picture = harness.gl_scene(game, "window_copy")
    harness.gl_pixel_is(picture, 132, 532, GREEN, "the square drawn into the window")
    harness.gl_pixel_is(picture, 332, 532, GREEN, "the texture copied from the window")
    harness.gl_pixel_is(picture, 301, 501, GREEN, "the first pixel of the copied texture")
    harness.gl_pixel_is(picture, 362, 562, GREEN, "the last pixel of the copied texture")
    harness.gl_pixel_same(picture, plain, 250, 532, "between the square and its copy")
end

--- Answers whether two colours are the same, give or take 2 in each channel. 01-12-2026
local function same_colour(r, g, b, colour)
    return math.abs(r - colour[1]) <= 2 and math.abs(g - colour[2]) <= 2
            and math.abs(b - colour[3]) <= 2
end

--- How near the edge of the drawn ground a place may lie, in world units, before the pixel
--- that shows it is left out as neither ground nor empty. 02-12-2026
local EDGE = 0.4

--- Answers whether the scene drew something at a pixel, named as OpenGL names it: true where
--- the pixel shows the ground or a troop, false where it shows neither, and nil where it
--- shows the ground near its edge. The surface of the ground has the colour of what lies
--- beyond it, so the camera is asked which place of the ground the pixel shows.
--- 02-12-2026
local function scene_drew(game, plain, x, y)
    local width, height = game.input.window_size()
    local grid = game.world.grid()
    local at = game.camera_ctl.cam:ground_point(x + 0.5, height - 1 - y + 0.5, width, height,
            game.world.ground())
    local off = math.max(math.abs(at[1] - grid.x), math.abs(at[2] - grid.z))
    local reach = grid.half_cells * grid.cell
    if at[3] ~= 0 and math.abs(off - reach) <= EDGE then
        return nil
    end
    local r, g, b = harness.gl_pixel(plain, x, y)
    local er, eg, eb = harness.gl_pixel(plain, 5, plain.height - 5)
    return (at[3] ~= 0 and off < reach) or r ~= er or g ~= eg or b ~= eb
end

--- Checks every seventh pixel of a rectangle of a picture against what the depth of the scene
--- asks there, and answers how many of those pixels the scene had drawn nothing at. Where it
--- had drawn nothing, the pixel has the colour `over_nothing`; where it had drawn the ground
--- or a troop, the pixel has the colour `over_scene`, or stays as the scene alone has it
--- when that is nil. 02-12-2026
local function check_against_scene(game, picture, plain, box, over_nothing, over_scene, what)
    local nothing, wrong = 0, 0
    for y = box[2] + 3, box[4] - 3, 7 do
        for x = box[1] + 3, box[3] - 3, 7 do
            local drew = scene_drew(game, plain, x, y)
            if drew ~= nil then
                local r, g, b = harness.gl_pixel(picture, x, y)
                local want = not drew and over_nothing or over_scene
                        or {harness.gl_pixel(plain, x, y)}
                nothing = nothing + (drew and 0 or 1)
                wrong = wrong + (same_colour(r, g, b, want) and 0 or 1)
            end
        end
    end
    harness.check(wrong == 0, what .. ": " .. wrong .. " pixels are not as the depth asks")
    return nothing
end

--- The window holds the scene of bar-like with its depth. The cyan rectangle from (370, 320)
--- to (520, 425) is nearer than everything of the scene and hides it all: the blue troops
--- and the ground under them. The yellow rectangle from (570, 210) to (790, 620) lies behind
--- everything the scene draws, so the green and the red troops and the ground with its
--- grid stay as they are in front of it, and it shows only above the far edge of the
--- ground, where the scene drew nothing. A pixel of every such troop is checked by name.
--- 02-12-2026
local function check_ground(game, plain)
    local picture = harness.gl_scene(game, "window_ground")
    local near, far = {370, 320, 520, 425}, {570, 210, 790, 620}
    check_against_scene(game, picture, plain, near, CYAN, CYAN, "the near rectangle")
    local nothing = check_against_scene(game, picture, plain, far, YELLOW, nil,
            "the far rectangle")
    local seen = ((far[3] - far[1]) // 7) * ((far[4] - far[2]) // 7)
    harness.check(nothing > seen // 10 and nothing < seen // 2, "the far rectangle shows in "
            .. "part: " .. nothing .. " of about " .. seen .. " pixels looked at")
    local hidden = 0
    for _, troop in ipairs(game.troops.list) do
        local x, y = harness.troop_place(game, troop)
        x, y = math.floor(x), picture.height - 1 - math.floor(y)
        if x > far[1] and x < far[3] and y > far[2] and y < far[4] then
            harness.gl_pixel_same(picture, plain, x, y, "a troop before the far rectangle")
            local r, g, b = harness.gl_pixel(picture, x, y)
            harness.check(math.max(r, g, b) - math.min(r, g, b) > 60, "the troop before the "
                    .. "far rectangle has the colour of its team")
            hidden = hidden + 1
        end
    end
    harness.check(hidden == 10, "ten troops stand before the far rectangle: " .. hidden)
end

--- The scene draws a green square for each answer that is as the layer says it is.
--- 01-12-2026
local function check_read_back(game)
    local picture = harness.gl_scene(game, "window_read_back")
    harness.gl_pixel_is(picture, 120, 680, GREEN, "glReadPixels answers zeros")
    harness.gl_pixel_is(picture, 170, 680, GREEN,
            "glGetTexImage answers the pixels the layer keeps")
end

--- The white square lies 10 pixels inside the upper right corner of the window. 01-12-2026
local function check_corner(game, what)
    local width, height = game.input.window_size()
    local plain = harness.gl_scene(game, "empty")
    local picture = harness.gl_scene(game, "window_corner")
    harness.check(picture.width == width and picture.height == height,
            what .. ": the saved frame has the size of the window")
    harness.gl_pixel_is(picture, width - 35, height - 35, WHITE, what .. ": inside the square")
    harness.gl_pixel_is(picture, width - 59, height - 59, WHITE,
            what .. ": the first pixel of the square")
    harness.gl_pixel_is(picture, width - 11, height - 11, WHITE,
            what .. ": the last pixel of the square")
    for _, at in ipairs({{width - 5, height - 5}, {width - 65, height - 35},
            {width - 35, height - 65}}) do
        harness.gl_pixel_same(picture, plain, at[1], at[2], what .. ": beside the square")
    end
end

--- Gives the window another size and waits, for a second's worth of frames at most, until
--- the swapchain has it. 01-12-2026
local function resize_window(game)
    vc.set_window_size(vc.window, RESIZED[1], RESIZED[2])
    local size
    for _ = 1, 60 do
        harness.frames(game, 1, 0.016)
        size = vc.swapchain_size(vc.swc)
        if size[1] == RESIZED[1] and size[2] == RESIZED[2] then
            break
        end
    end
    harness.check(size[1] == RESIZED[1] and size[2] == RESIZED[2],
            "the swapchain follows the window")
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_stencil(game, plain)
    check_clear_box(game, plain)
    check_colours(game)
    check_copy(game, plain)
    check_read_back(game)
    check_ground(game, plain)
    check_corner(game, "at the size the window opens with")
    resize_window(game)
    check_corner(game, "after the window changed its size")
    return harness.passed()
end
