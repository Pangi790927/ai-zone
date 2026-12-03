--- @file bar_roam_far.lua
--- This module is not a test: it holds the checks tests/bar/roam.lua makes of the camera
--- of a match of Beyond All Reason at places far from the rectangle RecoilEngine plays
--- on. Brought there, the camera stands above the ground of the place it is at and shows
--- that ground, the wheel takes it toward the ground under the mouse, and the picture
--- stays still and whole where RecoilEngine holds a place in coarse steps. The checks read
--- the camera of the scene and saved frames. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")
local view = require("tests.bar_view")
local slopes = require("tests.bar_slopes")
local roam = require("tests.bar_roam")

local far = {}

--- Checks that a place the camera was brought to look at is drawn at the middle of the
--- window, to within a pixel and a half. 02-12-2026
local function check_looked_at(game, place, what)
    local width, height = game.input.window_size()
    local px, py = view.pixel_of(game, place.x, place.z)
    harness.check(math.abs(px - width / 2) <= 1.5 and math.abs(py - height / 2) <= 1.5,
            string.format("%s: the camera looks at the place: it is drawn at %.2f, %.2f",
            what, px, py))
end

--- Counts, in a frame of a near view of a place, the crossings of dim lines of the grid
--- around the place at which a line shows within a pixel of where a height puts the
--- crossing. 02-12-2026
--- @param height  A function that answers the height a crossing is looked for at, from its
---                x and z.
--- @return shown, looked  The crossings that show a line, and the ones looked at.
local function crossings_at(game, picture, place, height)
    local cell = 64
    local first_x = math.floor(place.x / cell) * cell
    local first_z = math.floor(place.z / cell) * cell
    local shown, looked = 0, 0
    for x = first_x - 8 * cell, first_x + 8 * cell, cell do
        for z = first_z - 8 * cell, first_z + 8 * cell, cell do
            local px, py = ground.world_pixel(game, x, z, height(x, z))
            if px and x % (8 * cell) ~= 0 and z % (8 * cell) ~= 0 then
                looked = looked + 1
                shown = shown + (ground.near(picture, px, py, ground.is_line) and 1 or 0)
            end
        end
    end
    return shown, looked
end

--- How far from a place the ground of another part of the map is taken for comparison, in
--- world units. 02-12-2026
local ELSEWHERE = 30000

--- Checks one frame of a near view of a far place: the place is drawn at the middle of the
--- window, the grid of the ground lies where the heights of the map at that place put it,
--- and it does not lie where the heights of another part of the map would put it.
--- 02-12-2026
local function check_ground_there(game, picture, place, what)
    check_looked_at(game, place, what)
    slopes.check_crossings(game, picture, place)
    local shown, looked = crossings_at(game, picture, place, function(x, z)
        return ground.height(game, x + ELSEWHERE, z + ELSEWHERE)
    end)
    print(string.format("roam far, %s: of %d crossings of the grid, %d show a line where "
            .. "the heights of another part of the map would put it", what, looked, shown))
    harness.check(looked >= 12 and shown <= looked / 2, string.format("%s: the ground "
            .. "drawn is the ground of that place and not of another: %d of %d crossings "
            .. "show a line where the heights %d world units away would put it", what, shown,
            looked, ELSEWHERE))
end

--- Answers the nearest place of the rectangle RecoilEngine plays on to a place, as x and z.
--- 02-12-2026
local function edge_place(place, side)
    return math.max(0, math.min(side, place.x)), math.max(0, math.min(side, place.z))
end

--- Answers the least and the greatest of a list of numbers. 02-12-2026
local function range_of(numbers)
    return math.min(table.unpack(numbers)), math.max(table.unpack(numbers))
end

--- check_far brings the camera to places far from the rectangle RecoilEngine plays on, as
--- a script of the game would, and checks each view: the place is drawn at the middle of
--- the window, and the grid of the ground lies where the heights of the map at that place
--- put it, to within a pixel, and not where the heights of another part of the map would.
--- The camera keeps its distance and its tilt from place to place, so the eye stands
--- equally high above the ground of every place, to within a world unit, while those
--- grounds differ in height and differ from the ground at the nearest edge of the
--- rectangle. A frame of every place is saved. 02-12-2026
--- @param places  The places, each a table with `x`, `z` and `name`.
--- @param side    The length of a side of the rectangle, in world units.
--- @param name    The name the frames are saved under, without ending.
function far.check_far(game, script, places, side, name)
    local cam = game.world.camera()
    local above, above_edge, heights = {}, {}, {}
    script.inside = false
    for at, place in ipairs(places) do
        harness.check(vc.recoil_look_at(place.x, place.z), "Recoil takes a place to look at")
        harness.check(ground.wait_for_camera(game), "the camera rests at " .. place.name)
        local picture = view.shot(game, name .. "_" .. at)
        check_ground_there(game, picture, place, place.name)
        heights[at] = ground.height(game, place.x, place.z)
        above[at] = cam.y - heights[at]
        above_edge[at] = cam.y - ground.height(game, edge_place(place, side))
        print(string.format("roam far, %s: the eye is at %.2f, %.2f, %.2f and draws from "
                .. "%.1f to %.0f; the ground at %.0f, %.0f is %.2f high, so the eye stands "
                .. "%.2f above it, and %.2f above the ground at the nearest edge of the "
                .. "rectangle", place.name, cam.x, cam.y, cam.z, cam.znear, cam.zfar,
                place.x, place.z, heights[at], above[at], above_edge[at]))
    end
    local low, high = range_of(above)
    local edge_low, edge_high = range_of(above_edge)
    local ground_low, ground_high = range_of(heights)
    harness.check(high - low <= 1, string.format("far from the rectangle the eye stands "
            .. "equally high above the ground of every place: from %.2f to %.2f world units",
            low, high))
    harness.check(ground_high - ground_low >= 40 and edge_high - edge_low >= 40,
            string.format("the places tell the ground of one from another: their grounds "
            .. "lie from %.1f to %.1f high, and above the nearest edge of the rectangle the "
            .. "eye would stand from %.1f to %.1f", ground_low, ground_high, edge_low,
            edge_high))
end

--- How much of the way to the ground under the mouse one notch of the wheel takes the eye:
--- RecoilEngine's wheel speed of 25 and its zoom of 0.007 for a unit of speed. 02-12-2026
local NOTCH = 25 * 0.007

--- Answers the place near a place whose ground differs most in height from the ground at
--- the place itself, among the places up to 500 world units away along x and z that are
--- drawn in the free part of the window, as x and z. 02-12-2026
local function steepest_near(game, place)
    local level = ground.height(game, place.x, place.z)
    local best_x, best_z, most = place.x, place.z, -1
    for dx = -500, 500, 50 do
        for dz = -500, 500, 50 do
            local x, z = place.x + dx, place.z + dz
            local gap = math.abs(ground.height(game, x, z) - level)
            if ground.world_pixel(game, x, z) and gap > most then
                best_x, best_z, most = x, z, gap
            end
        end
    end
    return best_x, best_z
end

--- check_zoom_to_mouse checks, at a place far from the rectangle the camera rests at, that
--- one notch of the wheel takes the eye toward the point of the ground under the mouse:
--- the eye moves 0.175 of the way to that point, to within 0.002 of the way. The mouse
--- rests over ground that lies higher or lower than the ground at the middle of the
--- window, so a camera that took the ground under the mouse for level with the middle
--- would move a different part of the way: the test checks that this difference is 0.006
--- of the way or more. A notch the other way
--- takes the camera up again afterwards. 02-12-2026
--- @param script  The scripted devices of the test.
--- @param place   The place the camera looks at, a table with `x` and `z`.
function far.check_zoom_to_mouse(game, script, place)
    local cam = game.world.camera()
    local x, z = steepest_near(game, place)
    local y = ground.height(game, x, z)
    local ex, ey, ez = cam.x, cam.y, cam.z
    local way = math.sqrt((x - ex) ^ 2 + (y - ey) ^ 2 + (z - ez) ^ 2)
    script.inside = true
    script.mouse = {ground.world_pixel(game, x, z)}
    harness.frames(game, 3)
    script.wheel = 1
    harness.frames(game, 4)
    ground.wait_for_camera(game)

    local part = ((cam.x - ex) * (x - ex) + (cam.y - ey) * (y - ey) + (cam.z - ez) * (z - ez))
            / (way * way)
    local miss = math.sqrt((cam.x - ex - NOTCH * (x - ex)) ^ 2
            + (cam.y - ey - NOTCH * (y - ey)) ^ 2 + (cam.z - ez - NOTCH * (z - ez)) ^ 2)
    local level = ground.height(game, place.x, place.z)
    local on_level = NOTCH * (ey - level) / (ey - y)
    print(string.format("roam zoom: the mouse rests over %.0f, %.0f, where the ground is "
            .. "%.1f high and %.1f at the middle of the window; a notch took the eye %.4f of "
            .. "the %.0f world units to that point and left it %.2f from where %.3f of the "
            .. "way lies; on level ground it would have gone %.4f of the way", x, z, y,
            level, part, way, miss, NOTCH, on_level))
    harness.check(math.abs(on_level - NOTCH) >= 0.006, string.format("the ground under the "
            .. "mouse lies apart from the ground at the middle of the window: %.1f and %.1f",
            y, level))
    harness.check(miss <= 0.002 * way, string.format("a notch of the wheel takes the eye "
            .. "%.3f of the way to the ground under the mouse: it is %.2f world units from "
            .. "that point of the way, of %.0f", NOTCH, miss, way))
    script.wheel = -1
    harness.frames(game, 4)
    script.inside = false
    ground.wait_for_camera(game)
end

--- check_steady checks the picture at a place so far from the rectangle that RecoilEngine
--- holds the place of the eye in steps of 1/64 of a world unit. While the camera rests,
--- two frames in a row are the same picture, to within a hundredth of the pixels. When
--- Ctrl and the wheel tilt the view and tilt it back, the camera still looks at the place,
--- to within a pixel and a half: a direction held in steps of 1/64 would miss it by
--- several pixels. While the right arrow carries the camera, the grid of the ground still
--- lies where the heights of the map put it, to within a pixel, in a frame of the move.
--- The frames are saved. 02-12-2026
--- @param script  The scripted devices of the test.
--- @param place   The place the camera rests at, a table with `x` and `z`.
--- @param name    The name the frames are saved under, without ending.
function far.check_steady(game, script, place, name)
    local cam = game.world.camera()
    local first = view.shot(game, name .. "_rest_1")
    local second = view.shot(game, name .. "_rest_2")
    local changed, pixels = roam.pixels_changed(first, second)
    print(string.format("roam steady: of %d pixels, %d differ between two frames of the "
            .. "resting camera at %.0f, %.0f", pixels, changed, place.x, place.z))
    harness.check(changed <= pixels / 100, "the picture stands still while the camera rests "
            .. "far from the rectangle: " .. changed .. " of " .. pixels .. " pixels differ")

    roam.tilt_view(game, script, -1, 2)
    check_looked_at(game, place, "after the view was tilted at the far place")
    roam.tilt_view(game, script, 1, 2)
    check_looked_at(game, place, "after the view was tilted back at the far place")

    local x, z = cam.x, cam.z
    script.keys[vc.GLFW_KEY_RIGHT] = true
    harness.frames(game, 6)
    local moving = view.shot(game, name .. "_move_1")
    local now = {x = place.x + cam.x - x, z = place.z + cam.z - z}
    print(string.format("roam steady: the right arrow carried the eye %.2f world units in "
            .. "seven frames", cam.x - x))
    harness.check(cam.x - x > 5, "the right arrow carries the camera far from the rectangle")
    slopes.check_crossings(game, moving, now)
    view.shot(game, name .. "_move_2")
    script.keys[vc.GLFW_KEY_RIGHT] = nil
    script.inside = false
    ground.wait_for_camera(game)
end

--- check_edge checks that the camera does not jump where it crosses an edge of the
--- rectangle RecoilEngine plays on. Inside the rectangle the usual camera of the game
--- rests on a smoothed ground, which RecoilEngine keeps for its aircraft and which ends at
--- the edge. At ten places along the east edge the camera is brought to look at the
--- ground 2 world units inside the edge and 2 beyond it: the eye stands equally high above
--- the ground of the two, to within a world unit, while 600 world units beyond the edge it
--- stands lower by what the smoothed ground lifted it, which is 5 world units or more at
--- one of the places at least. 02-12-2026
--- @param side  The length of a side of the rectangle, in world units.
function far.check_edge(game, side)
    local cam = game.world.camera()
    local jump, lift = 0, 0
    for z = 248, side - 248, 400 do
        local function over(x)
            vc.recoil_look_at(x, z)
            harness.frames(game, 3)
            return cam.y - ground.height(game, x, z)
        end
        local inside, outside, away = over(side - 2), over(side + 2), over(side + 600)
        jump = math.max(jump, math.abs(outside - inside))
        lift = math.max(lift, math.abs(inside - away))
    end
    print(string.format("roam edge: across the east edge of the rectangle the eye's height "
            .. "above the ground changes by %.2f world units at the most; the smoothed "
            .. "ground lifts the eye by up to %.2f at the edge", jump, lift))
    harness.check(jump <= 1, string.format("the camera does not jump where it crosses the "
            .. "edge of the rectangle: its height above the ground changes by %.2f", jump))
    harness.check(lift >= 5, string.format("the smoothed ground lifts the camera at the "
            .. "edge, so that a jump there would show: by %.2f world units", lift))
end

--- The other cameras of RecoilEngine a player can choose in the game's settings, by the
--- names Recoil knows them by, each with whether it looks at a point of the ground, as the
--- usual camera does, or stands at the place it is brought to; and the notches of the
--- wheel that take any of them from near the ground past its limit. 02-12-2026
local OTHER_CAMERAS = {{name = "ta", looks_at = true}, {name = "rot"}, {name = "fps"}}
local RISE_NOTCHES = 60

--- Checks that a camera other than the usual one, brought to a far place, is there and
--- stands above the ground of that place, and that the left arrow moves it there.
--- 02-12-2026
local function check_camera_there(game, script, camera, place)
    local cam = game.world.camera()
    harness.check(vc.recoil_look_at(place.x, place.z), "Recoil takes a place to look at")
    harness.check(ground.wait_for_camera(game), "the camera " .. camera.name .. " rests")
    if camera.looks_at then
        check_looked_at(game, place, "the camera " .. camera.name)
    else
        harness.check(math.abs(cam.x - place.x) <= 1 and math.abs(cam.z - place.z) <= 1,
                string.format("the camera %s stands at the far place: its eye is at %.1f, "
                .. "%.1f", camera.name, cam.x, cam.z))
    end
    local over = cam.y - ground.height(game, cam.x, cam.z)
    local x, z = cam.x, cam.z
    script.keys[vc.GLFW_KEY_LEFT] = true
    local moved = harness.frames_until(game, 600, function()
        return math.abs(cam.x - x) + math.abs(cam.z - z) > 50
    end)
    script.keys[vc.GLFW_KEY_LEFT] = nil
    ground.wait_for_camera(game)
    print(string.format("roam cameras: the camera %s has its eye at %.1f, %.1f, %.1f world "
            .. "units above the ground under it, and the left arrow took it to %.1f, %.1f",
            camera.name, x, z, over, cam.x, cam.z))
    harness.check(over >= 4.5, string.format("the eye of the camera %s stands above the "
            .. "ground of the far place: %.1f world units", camera.name, over))
    harness.check(moved, "the left arrow moves the camera " .. camera.name .. " far from "
            .. "the rectangle")
end

--- Checks that the wheel takes a camera other than the usual one up to the greatest
--- height and no higher: its eye then stands 240,000 world units above the ground under
--- it, or that far from the point it looks at, to within a hundredth, and three notches
--- more leave it there. A camera whose wheel moves it by a fixed length a notch is left
--- out. 02-12-2026
local function check_camera_rises(game, script, camera)
    local cam = game.world.camera()
    local function risen()
        local x, z = cam.x, cam.z
        if camera.looks_at then
            x, z = roam.focus(game)
        end
        local y = ground.height(game, x, z)
        return math.sqrt((x - cam.x) ^ 2 + (y - cam.y) ^ 2 + (z - cam.z) ^ 2)
    end
    roam.turn_wheel(game, script, -1, RISE_NOTCHES)
    local top = risen()
    roam.turn_wheel(game, script, -1, 3)
    print(string.format("roam cameras: the wheel took the eye of the camera %s %.0f world "
            .. "units up, and three notches more left it %.0f up", camera.name, top, risen()))
    local most = roam.MOST_HEIGHT
    harness.check(math.abs(top - most) <= most / 100 and math.abs(risen() - top) <= 1,
            string.format("the camera %s rises to %d world units and no higher: %.0f, and "
            .. "%.0f after three notches more", camera.name, most, top, risen()))
    script.inside = false
end

--- check_other_cameras checks the cameras of RecoilEngine a player can choose beside the
--- usual one: the one that looks down along the map, the one that turns freely over it
--- and the one that flies. Each is brought to a place far from the rectangle RecoilEngine
--- plays on, is there, stands above the ground of that place, and is moved by the left
--- arrow. The wheel takes the first two up to 240,000 world units and no higher; the
--- wheel of the third moves it 25 world units a notch and is not turned that far. The
--- usual camera is given back afterwards. 02-12-2026
--- @param script  The scripted devices of the test.
--- @param place   The far place, a table with `x` and `z`.
function far.check_other_cameras(game, script, place)
    for _, camera in ipairs(OTHER_CAMERAS) do
        view.use_camera(game, camera.name)
        check_camera_there(game, script, camera, place)
        if camera.name ~= "fps" then
            check_camera_rises(game, script, camera)
        end
    end
    view.use_camera(game, view.USUAL_CAMERA)
end

--- check_overview checks that the camera that shows the whole rectangle from above hands
--- the view on to the place the mouse points at, also when that place lies beyond the
--- rectangle: with the mouse over the ground 300 world units beyond the east edge, the
--- usual camera is given back, and it then looks at that place, to within 60 world units:
--- so near the edge the smoothed ground still lifts the point it looks at a little.
--- 02-12-2026
--- @param script  The scripted devices of the test.
--- @param side    The length of a side of the rectangle, in world units.
function far.check_overview(game, script, side)
    local width, height = game.input.window_size()
    local x, z = side + 300, side / 2
    view.use_camera(game, view.OVERVIEW_CAMERA)
    local px, py = view.pixel_of(game, x, z)
    harness.check(px > 0 and px < width and py > 0 and py < height, string.format("the view "
            .. "from above shows ground beyond the east edge: the place is drawn at %.0f, "
            .. "%.0f", px, py))
    script.inside = true
    script.mouse = {math.floor(px), math.floor(py)}
    harness.frames(game, 3)
    view.use_camera(game, view.USUAL_CAMERA)
    script.inside = false
    local at_x, at_z = roam.focus(game)
    print(string.format("roam overview: the mouse pointed at %.0f, %.0f from above, and the "
            .. "usual camera then looks at %.0f, %.0f", x, z, at_x, at_z))
    harness.check(math.abs(at_x - x) <= 60 and math.abs(at_z - z) <= 60, string.format("the "
            .. "view from above hands on to the place the mouse points at beyond the "
            .. "rectangle: the camera looks at %.0f, %.0f", at_x, at_z))
end

return far
