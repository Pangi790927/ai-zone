--- @file bar_roam.lua
--- This module is not a test: it holds checks of tests/bar/roam.lua, which takes the camera
--- of a match of Beyond All Reason beyond the rectangle RecoilEngine plays on and up to
--- the greatest height of bar-like. The map has no edges and its ground is drawn
--- everywhere, so the camera goes everywhere: with the keys and the mouse alone it leaves
--- the rectangle, zooms, turns and tilts out there and comes back; the wheel takes it up
--- to 240,000 world units and no higher, from where the ground fills the window, and
--- brings it down again; and near the ground it draws from and to the distances
--- RecoilEngine has always given it. The checks of the camera far from the rectangle are
--- in tests/bar_roam_far.lua. The checks read the camera of the scene and saved frames.
--- 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")
local view = require("tests.bar_view")

local roam = {}

--- How far beyond an edge of the rectangle the keys carry the eye, in world units, and the
--- most frames a key is held for one leg of the way. 02-12-2026
local BEYOND = 3000
local LEG_FRAMES = 6000

--- The height above the ground the wheel brings the eye under for a near view, from where a
--- cell of the grid is some fifty pixels wide. 02-12-2026
roam.NEAR_HEIGHT = 900

--- focus answers the place of the ground that is drawn at the middle of the window, as x
--- and z. 02-12-2026
function roam.focus(game)
    local width, height = game.input.window_size()
    local at = game.world.camera():ground_point(width / 2, height / 2, width, height,
            game.world.ground())
    return at[1], at[2]
end

--- Answers the way the camera looks, from the eye to the ground at the middle of the
--- window: how far it is turned, in radians, 0 toward falling z and growing toward growing
--- x, and how far it dips under the level, in radians. 02-12-2026
local function looking(game)
    local cam = game.world.camera()
    local x, z = roam.focus(game)
    local dx, dy, dz = x - cam.x, ground.height(game, x, z) - cam.y, z - cam.z
    return math.atan(dx, -dz), math.atan(-dy, math.sqrt(dx * dx + dz * dz))
end

--- Answers the least turn that leads from one angle to another, in radians. 02-12-2026
local function turned(from, to)
    return (to - from + math.pi) % (2 * math.pi) - math.pi
end

--- Holds keys until a condition holds, for a number of frames at most, lets the camera come
--- to rest and answers whether the condition holds then. 02-12-2026
local function hold_until(game, script, keys, condition)
    for _, key in ipairs(keys) do
        script.keys[key] = true
    end
    harness.frames_until(game, LEG_FRAMES, condition)
    for _, key in ipairs(keys) do
        script.keys[key] = nil
    end
    ground.wait_for_camera(game)
    return condition()
end

--- Checks that the arrow keys carry the eye past the west edge and then past the north
--- edge of the rectangle, by thousands of world units each. 02-12-2026
local function check_panning_out(game, script)
    local cam = game.world.camera()
    local x, z = cam.x, cam.z
    local west = hold_until(game, script, {vc.GLFW_KEY_LEFT}, function()
        return cam.x < -BEYOND
    end)
    print(string.format("roam keys: the left arrow took the eye from x %.0f to %.0f", x, cam.x))
    harness.check(west, string.format("the left arrow carries the eye %d world units past "
            .. "the west edge of the rectangle: it is at x %.0f", BEYOND, cam.x))
    local north = hold_until(game, script, {vc.GLFW_KEY_UP}, function()
        return cam.z < -BEYOND
    end)
    print(string.format("roam keys: the up arrow took the eye from z %.0f to %.0f", z, cam.z))
    harness.check(north, string.format("the up arrow carries the eye %d world units past "
            .. "the north edge of the rectangle: it is at z %.0f", BEYOND, cam.z))
end

--- Checks that the wheel brings the eye down toward the ground under the mouse, beyond the
--- rectangle, and that the eye then stands above the ground of that place. 02-12-2026
local function check_zooming_out_there(game, script)
    local cam = game.world.camera()
    local x, z = roam.focus(game)
    local before = cam.y - ground.height(game, x, z)
    view.zoom(game, script, x, z, 1, roam.NEAR_HEIGHT)
    local now = cam.y - ground.height(game, x, z)
    print(string.format("roam keys: beyond the rectangle the wheel took the eye from %.0f to "
            .. "%.0f world units above the ground at %.0f, %.0f", before, now, x, z))
    harness.check(now < roam.NEAR_HEIGHT and now > 100, string.format("the wheel brings the "
            .. "eye near the ground beyond the rectangle: %.0f world units above it", now))
end

--- tilt_view turns the wheel a number of notches while Ctrl is held, with the mouse over
--- the middle of the window, which tilts the camera by an eighth of a radian a notch, and
--- lets the camera come to rest. 02-12-2026
--- @param script   The scripted devices of the test.
--- @param notch    1 to make the camera look more steeply down and -1 to raise its look.
--- @param notches  How many notches the wheel is turned.
function roam.tilt_view(game, script, notch, notches)
    local width, height = game.input.window_size()
    script.inside = true
    script.mouse = {width // 2, height // 2}
    script.keys[vc.GLFW_KEY_LEFT_CONTROL] = true
    for _ = 1, notches do
        script.wheel = notch
        harness.frames(game, 4)
    end
    script.keys[vc.GLFW_KEY_LEFT_CONTROL] = nil
    ground.wait_for_camera(game)
end

--- Checks that the keys turn the camera beyond the rectangle and that the wheel tilts it:
--- Alt with the right arrow turns it by more than half a radian, and Ctrl with the wheel
--- changes how far it dips by more than a tenth of a radian. It answers the turn and the
--- dip the camera had before. 02-12-2026
local function check_turning_out_there(game, script)
    local turn, dip = looking(game)
    hold_until(game, script, {vc.GLFW_KEY_LEFT_ALT, vc.GLFW_KEY_RIGHT}, function()
        return math.abs(turned(turn, (looking(game)))) > 0.6
    end)
    local now = looking(game)
    print(string.format("roam keys: Alt and the right arrow turned the camera from %.2f to "
            .. "%.2f radians", turn, now))
    harness.check(math.abs(turned(turn, now)) > 0.5, string.format("Alt and the right arrow "
            .. "turn the camera beyond the rectangle: by %.2f radians", turned(turn, now)))

    roam.tilt_view(game, script, -1, 2)
    local _, tilted = looking(game)
    print(string.format("roam keys: Ctrl and the wheel tilted the camera from %.2f to %.2f "
            .. "radians under the level", dip, tilted))
    harness.check(math.abs(tilted - dip) > 0.1, string.format("Ctrl and the wheel tilt the "
            .. "camera beyond the rectangle: by %.2f radians", tilted - dip))
    return turn, dip
end

--- Checks that the keys bring the camera back: Ctrl with the wheel tilts it back to the
--- dip it had, Alt with the left arrow turns it back to the turn it had, the right and the
--- down arrow carry the eye back over the rectangle, and the arrows then bring the
--- commander to the middle of the window. 02-12-2026
local function check_coming_back(game, script, commander, turn, dip)
    local cam = game.world.camera()
    roam.tilt_view(game, script, 1, 2)
    local _, tilted = looking(game)
    harness.check(math.abs(tilted - dip) < 0.03, string.format("Ctrl and the wheel tilt the "
            .. "camera back: it dips %.2f radians and dipped %.2f", tilted, dip))
    local straight = hold_until(game, script, {vc.GLFW_KEY_LEFT_ALT, vc.GLFW_KEY_LEFT},
            function()
        return math.abs(turned(turn, (looking(game)))) < 0.05
    end)
    harness.check(straight, string.format("Alt and the left arrow turn the camera back: it "
            .. "is %.2f radians from where it was", turned(turn, (looking(game)))))
    local east = hold_until(game, script, {vc.GLFW_KEY_RIGHT}, function()
        return cam.x > 500
    end)
    local south = hold_until(game, script, {vc.GLFW_KEY_DOWN}, function()
        return cam.z > 500
    end)
    print(string.format("roam keys: the right and the down arrow brought the eye back to "
            .. "%.0f, %.0f", cam.x, cam.z))
    harness.check(east and south, string.format("the arrows carry the eye back over the "
            .. "rectangle: it is at %.0f, %.0f", cam.x, cam.z))
    harness.check(ground.aim_camera(game, script, {640, 340}, function()
        return view.pixel_of(game, commander.x, commander.z)
    end), "the arrows bring the commander to the middle of the window after the way back")
end

--- check_keys checks that a player's keys and mouse alone take the camera out of the
--- rectangle RecoilEngine plays on and back: the arrows carry the eye thousands of world
--- units past the west and the north edge, the wheel zooms there, Alt with an arrow turns
--- and Ctrl with the wheel tilts there, and the same keys bring the camera back to the
--- commander. A frame is saved out there and one after the way back. 02-12-2026
--- @param script     The scripted devices of the test.
--- @param commander  The player's commander.
--- @param name       The name the frames are saved under, without ending.
function roam.check_keys(game, script, commander, name)
    --- A mouse at an edge of the window would scroll the camera by itself. 02-12-2026
    local width, height = game.input.window_size()
    script.mouse = {width // 2, height // 2}
    script.inside = true
    check_panning_out(game, script)
    check_zooming_out_there(game, script)
    local turn, dip = check_turning_out_there(game, script)
    view.shot(game, name .. "_out")
    check_coming_back(game, script, commander, turn, dip)
    view.shot(game, name .. "_back")
end

--- pixels_changed answers how many pixels of the part of the window that the interface of
--- the game leaves free differ between two pictures by more than 8 of 255 in a channel,
--- and how many pixels that part has. 02-12-2026
function roam.pixels_changed(picture, other)
    local free, changed = ground.FREE, 0
    for py = free[2], free[4] do
        for px = free[1], free[3] do
            local r, g, b = picture.pixel(px, py)
            local r2, g2, b2 = other.pixel(px, py)
            if math.max(math.abs(r - r2), math.abs(g - g2), math.abs(b - b2)) > 8 then
                changed = changed + 1
            end
        end
    end
    return changed, (free[3] - free[1] + 1) * (free[4] - free[2] + 1)
end

--- The greatest height above the ground a camera of bar-like rises to, in world units:
--- 15,000 metres, at 16 world units to a metre. The camera a match is played with zooms by
--- its distance from the point it looks at, and takes it as its greatest distance.
--- 02-12-2026
roam.MOST_HEIGHT = 240000

--- turn_wheel turns the wheel a number of notches, with the mouse over the middle of the
--- window, and lets the camera come to rest. 02-12-2026
--- @param script   The scripted devices of the test.
--- @param notch    1 for a notch away from the player and -1 for one toward the player.
--- @param notches  How many notches the wheel is turned.
function roam.turn_wheel(game, script, notch, notches)
    local width, height = game.input.window_size()
    script.inside = true
    script.mouse = {width // 2, height // 2}
    for _ = 1, notches do
        script.wheel = notch
        harness.frames(game, 4)
    end
    ground.wait_for_camera(game)
end

--- Answers how far the eye is from the ground at the middle of the window, and how high it
--- stands above that ground. 02-12-2026
local function eye_away(game)
    local cam = game.world.camera()
    local x, z = roam.focus(game)
    local y = ground.height(game, x, z)
    return math.sqrt((x - cam.x) ^ 2 + (y - cam.y) ^ 2 + (z - cam.z) ^ 2), cam.y - y
end

--- Answers how many of the four corners of the window show ground, as the camera of the
--- scene tells it, and at how many places of a lattice of 20 pixels over the part of the
--- window that the interface of the game leaves free a frame shows the ground of
--- bar-like, as shown and looked at. 02-12-2026
local function ground_seen(game, picture)
    local width, height = game.input.window_size()
    local corners = 0
    for _, at in ipairs({{2, 6}, {width - 3, 6}, {2, height - 7}, {width - 3, height - 7}}) do
        corners = corners + (harness.ground_at(game, at[1], at[2]) and 1 or 0)
    end
    local free, shown, looked = ground.FREE, 0, 0
    for py = free[2], free[4], 20 do
        for px = free[1], free[3], 20 do
            looked = looked + 1
            shown = shown + ((ground.is_surface(picture.pixel(px, py))
                    or ground.near(picture, px, py, ground.is_line)) and 1 or 0)
        end
    end
    return corners, shown, looked
end

--- Runs frames and answers how many milliseconds one took on average. 02-12-2026
local function frame_time(game, frames)
    local before = vc.time()
    harness.frames(game, frames)
    return (vc.time() - before) * 1000 / frames
end

--- Checks the frames at the greatest height: the ground fills the window, without a hole
--- and without flicker from one frame to the next, and it is drawn in few pieces. The
--- mouse is taken out of the window first, so that it points at nothing. 02-12-2026
local function check_ground_from_highest(game, script, name)
    script.inside = false
    harness.frames(game, 30)
    local first = view.shot(game, name)
    local second = view.shot(game, name .. "_after")
    local corners, shown, looked = ground_seen(game, first)
    local changed, pixels = roam.pixels_changed(first, second)
    local pieces = #game.render.ground_pieces():chosen() // 5
    print(string.format("roam highest: %d of 4 corners of the window show ground; of %d "
            .. "places of the free part of the window, %d show the ground; %d of %d pixels "
            .. "differ between two frames; the ground is drawn in %d pieces", corners, looked,
            shown, changed, pixels, pieces))
    harness.check(corners == 4, "from the greatest height the ground reaches every corner "
            .. "of the window: " .. corners .. " of 4")
    --- The rectangle of the match is some fifteen pixels wide from here, and what the game
    --- draws on it may cover a few places of the lattice. 02-12-2026
    harness.check(shown >= looked - 4, "from the greatest height the frame shows ground "
            .. "without a hole: at " .. shown .. " of " .. looked .. " places")
    harness.check(changed <= pixels / 1000, "the picture does not flicker at the greatest "
            .. "height: " .. changed .. " of " .. pixels .. " pixels differ between two frames")
    harness.check(pieces >= 4 and pieces <= 300, "the ground is drawn in a sane count of "
            .. "pieces from the greatest height: " .. pieces)
end

--- check_highest checks how high the camera rises and that it comes down again. The wheel
--- takes the eye away from the point it looks at until it is 240,000 world units from it,
--- to within a hundredth, and three notches more take it no farther and no higher. From
--- there the frame shows ground at every corner of the window and all over the part the
--- interface of the game leaves free, two frames in a row are the same picture, and the
--- ground is drawn in a few dozen pieces; the same holds after Ctrl and the wheel tilted
--- the view toward the horizon. The wheel then brings the eye back to a near view of the
--- commander. The time a frame takes at the greatest height and before the rise is
--- printed, and the frames are saved. 02-12-2026
--- @param script     The scripted devices of the test.
--- @param commander  The player's commander.
--- @param name       The name the frames are saved under, without ending.
function roam.check_highest(game, script, commander, name)
    local cam = game.world.camera()
    local low_time = frame_time(game, 60)
    local low_pieces = #game.render.ground_pieces():chosen() // 5
    roam.turn_wheel(game, script, -1, 50)
    local away, over = eye_away(game)
    local top = cam.y
    roam.turn_wheel(game, script, -1, 3)
    local away_after, over_after = eye_away(game)
    print(string.format("roam highest: the wheel took the eye %.0f world units from the "
            .. "point it looks at, %.0f above the ground there, and three notches more "
            .. "left it %.0f away and %.0f above; it draws from %.0f to %.0f", away, over,
            away_after, over_after, cam.znear, cam.zfar))
    harness.check(math.abs(away - roam.MOST_HEIGHT) <= roam.MOST_HEIGHT / 100, string.format("the "
            .. "wheel takes the camera %d world units from the point it looks at: it is "
            .. "%.0f away", roam.MOST_HEIGHT, away))
    harness.check(math.abs(cam.y - top) < 1 and over_after <= roam.MOST_HEIGHT + 1, string.format(
            "the camera does not rise above its limit: the eye stood at %.0f and stands at "
            .. "%.0f after three notches more, %.0f above the ground", top, cam.y, over_after))
    check_ground_from_highest(game, script, name)
    local high_time = frame_time(game, 60)
    print(string.format("roam highest: a frame takes %.2f ms at the greatest height, with "
            .. "%d pieces of the ground, and took %.2f ms before the rise, with %d", high_time,
            #game.render.ground_pieces():chosen() // 5, low_time, low_pieces))
    --- A view that is tilted toward the horizon looks farther than straight down.
    --- 02-12-2026
    roam.tilt_view(game, script, -1, 2)
    check_ground_from_highest(game, script, name .. "_tilted")
    roam.tilt_view(game, script, 1, 2)

    view.zoom(game, script, commander.x, commander.z, 1, roam.NEAR_HEIGHT)
    local near = cam.y - ground.height(game, commander.x, commander.z)
    harness.check(near < roam.NEAR_HEIGHT and near > 100, string.format("the wheel brings "
            .. "the camera down from the greatest height to the ground: the eye stands %.0f "
            .. "world units above the commander's ground", near))
end

--- check_reach_near checks that near the ground, inside the rectangle, the camera draws
--- from and to the distances RecoilEngine has always given it: the farthest is the
--- distance from the eye's place to the farthest corner of the rectangle, once for a view
--- straight ahead and twice for one straight down, and the nearest is a thousandth of it,
--- and 4 world units at the least. Each is that to within a two hundredth. The precision
--- of the depth near the ground follows from the two. 02-12-2026
--- @param side  The length of a side of the rectangle, in world units.
function roam.check_reach_near(game, side)
    local cam = game.world.camera()
    local _, dip = looking(game)
    local last = side - 1
    local x, z = math.max(0, math.min(last, cam.x)), math.max(0, math.min(last, cam.z))
    local far = (1 + math.sin(dip)) * math.sqrt(math.max(x, last - x) ^ 2
            + math.max(z, last - z) ^ 2)
    local near = math.max(4, far / 1000)
    print(string.format("roam reach: near the ground the camera draws from %.3f to %.1f; "
            .. "RecoilEngine's rule gives %.3f and %.1f", cam.znear, cam.zfar, near, far))
    harness.check(math.abs(cam.zfar - far) <= far / 200 and math.abs(cam.znear - near)
            <= near / 200, string.format("near the ground the camera draws from and to the "
            .. "distances it always had: %.3f to %.1f, and the rule gives %.3f to %.1f",
            cam.znear, cam.zfar, near, far))
end

return roam
