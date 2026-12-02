--- @file bar_play.lua
--- This module is not a test: it holds the checks of tests/bar/play.lua, which plays a match
--- of Beyond All Reason with the scripted keyboard and mouse of the harness. Each check does
--- what a player would do, with keys, the mouse and the wheel, reads from RecoilEngine what
--- came of it, and saves a frame. 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")
local view = require("tests.bar_view")

local play = {}

--- The seconds the test waits at most for the match to reach a step, and the step at which
--- the interface of the game has come up and the given units are there. 01-12-2026
local WAIT = 240
local READY_STEPS = 120

--- The place of the window the commander is brought to before the mouse is used, which the
--- interface of the game leaves free, and the height above the ground that Recoil's camera is
--- brought under with the wheel, from where a unit is some dozen pixels tall. 01-12-2026
local AIM = {560, 330}
local NEAR_HEIGHT = 900

--- The player's commander and the three units the start script gives beside it; start
--- finds them. 01-12-2026
local commander = nil
local given = {}

--- Runs one frame and saves it under a name. 01-12-2026
local function shot(game, name)
    harness.frames(game, 1, 0.016, vc.app_root() .. "/test_run/bar_play_" .. name .. ".ppm")
end

--- Finds the units of the player's team when the match begins: the commander, which is the
--- tallest of them, and the given ones. 01-12-2026
local function find_own_units(game)
    local own = {}
    for _, unit in ipairs(game.world.things()) do
        if unit.team == 0 then
            own[#own + 1] = unit
        end
    end
    table.sort(own, function(a, b) return a.height > b.height end)
    commander = table.remove(own, 1)
    given = own
end

--- Answers the pixel of the window a place of the world is drawn at. 01-12-2026
--- @param y  The height of the place; the level of the ground when it is left out.
local function pixel_of(game, x, z, y)
    local width, height = game.input.window_size()
    local at = game.camera_ctl.cam:project(x, y or ground.LEVEL, z, width, height)
    return at[1], at[2]
end

--- Answers the pixel the middle of a unit is drawn at. 01-12-2026
local function unit_pixel(game, unit)
    return pixel_of(game, unit.x, unit.z, unit.y + unit.height / 2)
end

--- Answers the place of the ground that is drawn at a pixel, as x and z. 01-12-2026
local function ground_under(game, px, py)
    local width, height = game.input.window_size()
    local at = game.camera_ctl.cam:ground_point(px, py, width, height, game.world.ground())
    return at[1], at[2]
end

--- Answers whether the selection of the match is exactly the given units. 01-12-2026
local function selection_is(units)
    local selected = vc.recoil_selected()
    if #selected ~= #units then
        return false
    end
    local wanted = {}
    for _, unit in ipairs(units) do
        wanted[unit.id] = true
    end
    for _, id in ipairs(selected) do
        if not wanted[id] then
            return false
        end
    end
    return true
end

--- The short name of the wait of the harness. 02-12-2026
local frames_until = harness.frames_until

--- Runs frames until the match keeps up with the clock again. Recoil's simulation follows
--- the clock, so after a frame that took long, such as one that was saved, the next ones
--- make many steps at once, and a click made then would seem to the game to be held long.
--- 01-12-2026
local function settle(game)
    local last = vc.recoil_frame()
    frames_until(game, 30, function()
        local steps = vc.recoil_frame() - last
        last = vc.recoil_frame()
        return steps > 0 and steps <= 2
    end)
end

--- Brings the middle of a unit to the aimed place of the window with the arrow keys, and
--- answers whether it came there. 02-12-2026
local function aim_camera(game, script, unit)
    return ground.aim_camera(game, script, AIM, function()
        return unit_pixel(game, unit)
    end)
end

--- start waits until the match runs and its interface is up, with the mouse resting over
--- the middle of the window. 01-12-2026
function play.start(game, script)
    script.mouse = {AIM[1], AIM[2]}
    local deadline = vc.time() + WAIT
    while vc.recoil_frame() < READY_STEPS and vc.time() < deadline and not game.world.ended() do
        harness.frames(game, 1, 0.016)
    end
    harness.check(vc.recoil_frame() >= READY_STEPS, "the match made its first steps")
    find_own_units(game)
    harness.check(commander ~= nil and #given == 3, "the player has a commander and three "
            .. "given units")
    harness.check(ground.wait_for_camera(game), "Recoil's camera rests when the match begins")
end

--- Prints what was last done to the window for Recoil, and answers it. 01-12-2026
local function window_served(game, what)
    local served = game.input.window_served()
    print(string.format("play window, %s: cursor shown %d, relative %d, confined %d, text "
            .. "wanted %d, warps %d to %d, %d, cursor pictures %d, the last %dx%d with its hot "
            .. "spot at %d, %d", what, served.cursor_shown, served.relative, served.confined,
            served.text_input, served.warps, served.warp_x, served.warp_y,
            served.cursor_changes, served.cursor_width, served.cursor_height,
            served.cursor_hot_x, served.cursor_hot_y))
    return served
end

--- Saves the picture the cursor of the window was last given, under a name. 01-12-2026
local function cursor_shot(name)
    harness.check(vc.input_save_cursor(vc.app_root() .. "/test_run/bar_play_cursor_" .. name
            .. ".ppm"), "the cursor has a picture that can be saved: " .. name)
end

--- check_window checks that the devices of a test are scripted, so that nothing Recoil asks
--- of its window reaches the real mouse, and that what Recoil asked was taken note of: the
--- game keeps the mouse inside its window, and the cursor is the one of the window, shown,
--- with a picture Recoil gave for it. 01-12-2026
function play.check_window(game)
    harness.check(vc.input_is_scripted(), "the devices of a test run are scripted")
    local served = window_served(game, "at the start")
    harness.check(served.confined == 1, "the game asked for the mouse to stay in its window")
    harness.check(served.cursor_shown == 1, "the cursor of the window is shown")
    harness.check(served.cursor_width >= 16 and served.cursor_height >= 16,
            "Recoil gave the window a picture for its cursor")
    cursor_shot("start")
end

--- check_middle_button checks what Recoil asks of its window when the middle button is
--- clicked, which makes the mouse scroll the camera: the cursor is hidden and the mouse is
--- held, and its way then moves Recoil's camera. A second click gives the mouse back: the
--- cursor is shown again and the mouse is put in the middle of the window, where a script's
--- mouse then is. 01-12-2026
function play.check_middle_button(game, script)
    local cam = game.camera_ctl.cam
    local width, height = game.input.window_size()
    local warps = game.input.window_served().warps
    settle(game)
    harness.click(game, vc.GLFW_MOUSE_BUTTON_MIDDLE, AIM[1] + 200, AIM[2] - 100)
    local held = window_served(game, "after a middle click")
    harness.check(held.relative == 1 and held.cursor_shown == 0,
            "a middle click makes Recoil hold the mouse and hide the cursor")

    local x = cam.x
    for step = 1, 10 do
        script.mouse = {AIM[1] + 200 + step * 8, AIM[2] - 100}
        harness.frames(game, 1, 0.016)
    end
    ground.wait_for_camera(game)
    print(string.format("play middle button: the held mouse took the eye from x %.0f to %.0f",
            x, cam.x))
    harness.check(math.abs(cam.x - x) > 20, "the way of the held mouse moves Recoil's camera")

    settle(game)
    harness.click(game, vc.GLFW_MOUSE_BUTTON_MIDDLE, script.mouse[1], script.mouse[2])
    local free = window_served(game, "after a second middle click")
    harness.check(free.relative == 0 and free.cursor_shown == 1,
            "a second middle click frees the mouse and shows the cursor")
    harness.check(free.warps > warps and free.warp_x == width // 2
            and free.warp_y == height // 2, "Recoil asks for the mouse to be put in the "
            .. "middle of its window")
    harness.check(script.mouse[1] == free.warp_x and script.mouse[2] == free.warp_y,
            "the mouse of the script is where Recoil asked for it to be put")
    harness.check(aim_camera(game, script, commander), "the arrows bring the commander back "
            .. "after the mouse scrolled the camera")
end

--- check_camera checks that the keys and the wheel move Recoil's camera: holding the up
--- arrow carries it forward over the map, holding the left arrow carries it left, and the
--- wheel brings it down toward the ground. The arrows then bring the commander to the aimed
--- place of the window. 01-12-2026
function play.check_camera(game, script)
    local cam = game.camera_ctl.cam
    local x, y, z = cam.x, cam.y, cam.z
    script.keys[vc.GLFW_KEY_UP] = true
    harness.frames(game, 20, 0.016)
    script.keys[vc.GLFW_KEY_UP] = nil
    harness.check(ground.wait_for_camera(game), "the camera rests after the up arrow")
    print(string.format("play camera: the up arrow took the eye from z %.0f to %.0f", z, cam.z))
    harness.check(cam.z < z - 100 and math.abs(cam.x - x) < 1,
            "holding the up arrow moves Recoil's camera forward")

    x, z = cam.x, cam.z
    script.keys[vc.GLFW_KEY_LEFT] = true
    harness.frames(game, 20, 0.016)
    script.keys[vc.GLFW_KEY_LEFT] = nil
    harness.check(ground.wait_for_camera(game), "the camera rests after the left arrow")
    print(string.format("play camera: the left arrow took the eye from x %.0f to %.0f", x,
            cam.x))
    harness.check(cam.x < x - 100 and math.abs(cam.z - z) < 1,
            "holding the left arrow moves Recoil's camera to the left")

    harness.check(aim_camera(game, script, commander), "the arrows bring the commander to "
            .. "the middle of the window")
    y = cam.y
    for _ = 1, 24 do
        if cam.y < ground.LEVEL + NEAR_HEIGHT then
            break
        end
        script.mouse = {unit_pixel(game, commander)}
        script.wheel = 1
        harness.frames(game, 4, 0.016)
    end
    harness.check(ground.wait_for_camera(game), "the camera rests after the wheel")
    print(string.format("play camera: the wheel took the eye from the height %.0f to %.0f", y,
            cam.y))
    harness.check(cam.y < ground.LEVEL + NEAR_HEIGHT + 200,
            "the wheel brings Recoil's camera near the ground")
    harness.check(aim_camera(game, script, commander), "the arrows bring the commander back "
            .. "to the middle of the window")
    shot(game, "camera")
end

--- check_selecting checks that the left button selects as the game's interface selects: a
--- click on empty ground leaves nothing selected, a click on the commander selects it alone,
--- and a rectangle dragged around the three given units selects those three. 01-12-2026
function play.check_selecting(game, script)
    local px, py = unit_pixel(game, commander)

    harness.click(game, vc.GLFW_MOUSE_BUTTON_LEFT, px - 150, py - 60)
    harness.check(frames_until(game, 10, function() return selection_is({}) end),
            "a click on empty ground leaves nothing selected: " .. #vc.recoil_selected())

    harness.click(game, vc.GLFW_MOUSE_BUTTON_LEFT, px, py)
    harness.check(frames_until(game, 10, function() return selection_is({commander}) end),
            "a click on the commander selects it alone: " .. #vc.recoil_selected())
    shot(game, "selected")

    local left, top, right, bottom = math.huge, math.huge, -math.huge, -math.huge
    for _, unit in ipairs(given) do
        local ux, uy = unit_pixel(game, unit)
        left, top = math.min(left, ux), math.min(top, uy)
        right, bottom = math.max(right, ux), math.max(bottom, uy)
    end
    harness.drag(game, vc.GLFW_MOUSE_BUTTON_LEFT, left - 25, top - 25, right + 25, bottom + 25,
            vc.app_root() .. "/test_run/bar_play_rectangle.ppm")
    harness.check(frames_until(game, 10, function() return selection_is(given) end),
            "a dragged rectangle selects the three units inside it: " .. #vc.recoil_selected())
    shot(game, "rectangle_selected")
end

--- check_order checks that the right button gives an order through the game's interface:
--- with the commander selected, a right click on a place of the ground makes it walk
--- there. 01-12-2026
function play.check_order(game, script)
    local px, py = unit_pixel(game, commander)
    harness.click(game, vc.GLFW_MOUSE_BUTTON_LEFT, px, py)
    harness.check(frames_until(game, 10, function() return selection_is({commander}) end),
            "the commander is selected before the order")

    local goal_px, goal_py = pixel_of(game, commander.x + 90, commander.z - 45)
    local goal_x, goal_z = ground_under(game, goal_px, goal_py)
    harness.click(game, vc.GLFW_MOUSE_BUTTON_RIGHT, goal_px, goal_py)
    harness.check(frames_until(game, 10, function() return commander.orders > 0 end),
            "a right click on the ground gives the commander an order")
    shot(game, "ordered")
    local function away()
        return math.sqrt((commander.x - goal_x) ^ 2 + (commander.z - goal_z) ^ 2)
    end
    local start = away()
    local arrived = frames_until(game, 900, function()
        return away() < 10 and commander.orders == 0
    end)
    print(string.format("play order: the commander was %.0f world units from the place and "
            .. "came within %.1f of it", start, away()))
    harness.check(start > 60, "the place of the order is away from the commander")
    harness.check(arrived, "the commander walks to the place of the right click")
    shot(game, "arrived")
end

--- check_build checks that the interface of the game hears the mouse: a click on the first
--- building of the build menu and then a click on the ground makes the commander build
--- there, so that a unit under construction appears at that place. 01-12-2026
function play.check_build(game, script)
    local before = #game.world.things()
    local cursors = game.input.window_served().cursor_changes
    harness.click(game, vc.GLFW_MOUSE_BUTTON_LEFT, 32, 436)
    harness.frames(game, 5, 0.016)

    local site_x, site_z = commander.x - 80, commander.z + 40
    local site_px, site_py = pixel_of(game, site_x, site_z)
    script.mouse = {site_px, site_py}
    harness.frames(game, 3, 0.016)
    shot(game, "build_chosen")
    harness.check(window_served(game, "with a building chosen").cursor_changes > cursors,
            "the cursor of the window gets another picture when a building is chosen")
    cursor_shot("build")
    harness.click(game, vc.GLFW_MOUSE_BUTTON_LEFT, site_px, site_py)

    local built = nil
    frames_until(game, 300, function()
        for _, unit in ipairs(game.world.things()) do
            if unit.being_built then
                built = unit
            end
        end
        return built ~= nil
    end)
    harness.check(built ~= nil, "a unit under construction appears after the build menu and "
            .. "the ground were clicked: the match has " .. #game.world.things() .. " units, "
            .. "it had " .. before)
    if built then
        local off = math.sqrt((built.x - site_x) ^ 2 + (built.z - site_z) ^ 2)
        print(string.format("play build: the unit under construction stands %.1f world units "
                .. "from the clicked place", off))
        harness.check(off < 24, "the unit under construction stands at the clicked place")
    end
    harness.frames(game, 25, 0.016)
    shot(game, "building")
end

--- check_keys checks keys that are bound to commands of the game. The stop key empties the
--- orders of the commander, which is building. Control with E selects every unit of the
--- player. 01-12-2026
function play.check_keys(game, script)
    harness.check(commander.orders > 0, "the commander has an order while it builds")
    script.keys[vc.GLFW_KEY_G] = true
    harness.frames(game, 2, 0.016)
    script.keys[vc.GLFW_KEY_G] = nil
    harness.check(frames_until(game, 20, function() return commander.orders == 0 end),
            "the stop key empties the orders of the commander: " .. commander.orders)

    script.keys[vc.GLFW_KEY_LEFT_CONTROL] = true
    script.keys[vc.GLFW_KEY_E] = true
    harness.frames(game, 2, 0.016)
    script.keys[vc.GLFW_KEY_LEFT_CONTROL] = nil
    script.keys[vc.GLFW_KEY_E] = nil
    local all = frames_until(game, 20, function() return #vc.recoil_selected() >= 4 end)
    harness.check(all, "Control with E selects every unit of the player: "
            .. #vc.recoil_selected())
    shot(game, "keys")
end

--- Types a line into the chat of the game and sends it; a frame is saved under a name once
--- the line is typed, when one is given. 02-12-2026
local function say(game, script, line, shot_name)
    view.say(game, script, line, shot_name and function() shot(game, shot_name) end)
end

--- check_text checks that typed text arrives: a line typed into the chat of the game is
--- shown by its console, and a command typed there, which gives the player one more unit,
--- takes effect. 01-12-2026
function play.check_text(game, script)
    say(game, script, "hello from the keyboard of bar-like", "typing")
    shot(game, "said")
    local before = #game.world.things()
    say(game, script, "/give 1 armpw 0 @700,100,700")
    local given = frames_until(game, 60, function() return #game.world.things() > before end)
    harness.check(given, "a command typed into the chat takes effect: the match has "
            .. #game.world.things() .. " units, it had " .. before)
    shot(game, "typed_command")
end

--- Answers how many pixels of a part of the window differ between two saved frames, and how
--- many pixels the part has. 01-12-2026
local function changed_pixels(before, after, left, top, right, bottom)
    local changed = 0
    for y = top, bottom do
        for x = left, right do
            local r, g, b = before.pixel(x, y)
            local r2, g2, b2 = after.pixel(x, y)
            if math.abs(r - r2) + math.abs(g - g2) + math.abs(b - b2) > 30 then
                changed = changed + 1
            end
        end
    end
    return changed, (right - left + 1) * (bottom - top + 1)
end

--- check_rml_menu opens a menu the game builds with its second interface system, RmlUi. A
--- command typed into the chat switches on the game's browser of effects, whose window
--- comes up folded to its title bar in the upper left corner of the window. A click on
--- the button of the title bar that unfolds it must reach RmlUi: the body of the window
--- then covers what was drawn below the title bar. Both frames are saved. The browser is
--- switched off again, because the game keeps for its next match which of its parts were
--- on. 01-12-2026
function play.check_rml_menu(game, script)
    local root = vc.app_root() .. "/test_run/bar_play_rml_"
    say(game, script, "/luaui enablewidget CEG Effects Browser")
    harness.frames(game, 30, 0.016, root .. "folded.ppm")
    harness.click(game, vc.GLFW_MOUSE_BUTTON_LEFT, 163, 12)
    --- The mouse goes back to the middle at once, because near an edge of the window it
    --- scrolls the camera. 01-12-2026
    script.mouse = {AIM[1], AIM[2]}
    harness.frames(game, 30, 0.016, root .. "open.ppm")
    local changed, of = changed_pixels(harness.read_ppm(root .. "folded.ppm"),
            harness.read_ppm(root .. "open.ppm"), 10, 40, 180, 220)
    print(string.format("play rml menu: %d of %d pixels below the title bar changed when the "
            .. "window was unfolded", changed, of))
    harness.check(changed > of * 0.5, "a click on a button of the RmlUi window unfolds it")

    say(game, script, "/luaui disablewidget CEG Effects Browser")
    harness.frames(game, 30, 0.016, root .. "closed.ppm")
    changed, of = changed_pixels(harness.read_ppm(root .. "open.ppm"),
            harness.read_ppm(root .. "closed.ppm"), 10, 40, 180, 220)
    harness.check(changed > of * 0.5, "the RmlUi window is gone once its part of the game is "
            .. "switched off")
end

--- check_leaving checks the two ways a match ends in order. The loop of the game ends at
--- once when the window was asked to close. Control and Shift with Escape is bound to the
--- game's own quit, after which Recoil ends and the loop of the game would end with it.
--- 01-12-2026
function play.check_leaving(game, script)
    script.close = true
    local started = vc.recoil_frame()
    game.run_loop()
    harness.check(vc.recoil_frame() == started and not game.world.ended(),
            "the loop of the game ends when the window is asked to close")
    script.close = nil

    script.keys[vc.GLFW_KEY_LEFT_CONTROL] = true
    script.keys[vc.GLFW_KEY_LEFT_SHIFT] = true
    script.keys[vc.GLFW_KEY_ESCAPE] = true
    harness.frames(game, 2, 0.016)
    script.keys = {}
    harness.check(frames_until(game, 30, function() return game.world.ended() end),
            "the game's own quit, Control and Shift with Escape, ends Recoil")
end

return play
