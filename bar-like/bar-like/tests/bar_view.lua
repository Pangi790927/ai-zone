--- @file bar_view.lua
--- This module is not a test: it holds what the tests that look at a match of Beyond All
--- Reason from several views share: waiting for the match, finding the player's commander,
--- bringing RecoilEngine's camera somewhere with the wheel and the arrow keys, as a player
--- does, typing into the chat of the game, and saving frames. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")

local view = {}

--- The seconds a test waits at most for the match to reach a step, and the step at which
--- the interface of the game has come up. 02-12-2026
local WAIT = 240
local READY_STEPS = 150

--- The names Recoil knows two of its cameras by: the one that looks at the whole map from
--- above, and the one a match of the game is played with. 02-12-2026
view.OVERVIEW_CAMERA = "ov"
view.USUAL_CAMERA = "spring"

--- start waits until the match runs and its interface is up, and answers the unit of the
--- player's team that is tallest, which is its commander; nil when the player has no unit.
--- 02-12-2026
function view.start(game)
    local deadline = vc.time() + WAIT
    while vc.recoil_frame() < READY_STEPS and vc.time() < deadline and not game.world.ended() do
        harness.frames(game, 1)
    end
    harness.check(vc.recoil_frame() >= READY_STEPS, "the match made its first steps")
    local commander = nil
    for _, unit in ipairs(game.world.units()) do
        if unit.team == 0 and (not commander or unit.height > commander.height) then
            commander = unit
        end
    end
    harness.check(commander ~= nil, "the player has a commander")
    return commander
end

--- shot runs one frame, saves it under test_run/ and answers the picture. 02-12-2026
--- @param name  The name of the file, without its ending.
function view.shot(game, name)
    local path = vc.app_root() .. "/test_run/" .. name .. ".ppm"
    harness.frames(game, 1, path)
    return harness.read_ppm(path)
end

--- Presses and releases a key, a frame for each. 02-12-2026
local function tap(game, script, key)
    script.keys[key] = true
    harness.frames(game, 1)
    script.keys[key] = nil
    harness.frames(game, 1)
end

--- say opens the chat of the game with Enter, types a line and sends it with Enter. A line
--- that begins with a slash is a command to the game or to Recoil. 02-12-2026
--- @param script  The scripted devices of the test.
--- @param line    The line.
--- @param typed   When given, a function that is called once the line is typed and not
---                yet sent.
function view.say(game, script, line, typed)
    tap(game, script, vc.GLFW_KEY_ENTER)
    harness.frames(game, 3)
    script.text = line
    harness.frames(game, 3)
    if typed then
        typed()
    end
    tap(game, script, vc.GLFW_KEY_ENTER)
    harness.frames(game, 5)
end

--- use_camera gives Recoil one of its cameras and lets it come to rest. 02-12-2026
--- @param name  view.OVERVIEW_CAMERA or view.USUAL_CAMERA.
function view.use_camera(game, name)
    vc.recoil_setting("CamModeName", name)
    harness.check(ground.wait_for_camera(game), "Recoil's camera " .. name .. " comes to rest")
end

--- pixel_of answers the pixel of the window a place of the ground is drawn at, as x and y.
--- 02-12-2026
function view.pixel_of(game, x, z)
    local width, height = game.input.window_size()
    local at = game.world.camera():project(x, ground.height(game, x, z), z, width, height)
    return at[1], at[2]
end

--- zoom turns the wheel, with the mouse over a place of the ground, until the camera is
--- below or above a height over the ground of that place, and lets it come to rest.
--- 02-12-2026
--- @param script  The scripted devices of the test.
--- @param x, z    The place the mouse rests over, in world units.
--- @param notch   1 to bring the camera down and -1 to take it up.
--- @param level   The height over the ground, in world units.
function view.zoom(game, script, x, z, notch, level)
    local cam = game.world.camera()
    local under = ground.height(game, x, z)
    script.inside = true
    for _ = 1, 60 do
        if (cam.y - under - level) * notch < 0 then
            break
        end
        script.mouse = {view.pixel_of(game, x, z)}
        script.wheel = notch
        harness.frames(game, 4)
    end
    ground.wait_for_camera(game)
    print(string.format("view: the eye stands %.0f world units above the ground",
            cam.y - under))
end

--- look brings a place of the ground to a place of the window with the arrow keys, takes
--- the mouse out of the window, so that it points at nothing, lets the picture settle and
--- saves the frame. The place comes to within 40 pixels of where it is wanted, also at an
--- edge of the rectangle Recoil plays on and beyond it; the checks ask the camera where
--- things are drawn. 02-12-2026
--- @param x, z  The place, in world units.
--- @param aim   The place of the window, as {x, y}.
--- @param name  The name the frame is saved under, as for view.shot.
--- @return The picture of the frame.
function view.look(game, script, x, z, aim, name)
    ground.aim_camera(game, script, aim, function()
        return view.pixel_of(game, x, z)
    end)
    script.inside = false
    harness.frames(game, 30)
    return view.shot(game, name)
end

return view
