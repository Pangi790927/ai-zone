--- @file effects.lua
--- This test starts a match of Beyond All Reason in which units fight, so that the effects
--- the game draws of a fight can be looked at: shots, hits, explosions and what is left of a
--- unit. Its start script, data/recoil/bar_effects.txt, is the one of the flat map with one
--- option of the game added: a list of console commands the game itself runs at given steps,
--- which switches cheating on and gives each of the two hostile teams four small combat units
--- beside the first commander. The test checks that the units are there and that some of them
--- are destroyed, and saves two frames of the fight from a near view. In the program that has
--- the OpenGL layer it also checks that the frames replay draws, that nothing is left out
--- for the pictures a draw is aimed at, and that the fight is drawn on the ground of
--- bar-like, whose grid lies under it; and it prints what the last frame of OpenGL held and
--- left out. 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")

--- The seconds the test waits at most for the match to reach a step. 01-12-2026
local WAIT = 300

--- The step by which the units were given, the one at which the fight is under way, and the
--- one by which some units were destroyed. 01-12-2026
local GIVEN_STEPS, FIGHT_STEPS, LATE_STEPS = 70, 150, 420

--- The angle of view, in degrees, through which Recoil's camera shows the fight beside the
--- commander from close by, and the one it has otherwise. 01-12-2026
local NEAR_VIEW = "9"
local USUAL_VIEW = "45"

--- Runs frames until the match has made a number of steps. 01-12-2026
local function wait_for_match(game, steps)
    local deadline = vc.time() + WAIT
    while vc.recoil_frame() < steps and vc.time() < deadline and not game.world.ended() do
        harness.frames(game, 1, 0.016)
    end
    harness.check(not game.world.ended(), "the engine goes on")
    harness.check(vc.recoil_frame() >= steps, "the match made its first " .. steps .. " steps")
end

--- Prints what the last frame of OpenGL held and left out and what was replayed, for the log
--- of the test, and answers the counts by their names. 01-12-2026
local function read_frame_stats(what)
    local stats = {}
    for _, entry in ipairs(vc.gl_draw_stats()) do
        if entry[2] ~= 0 then
            print(string.format("gl %s: %6d  %s", what, entry[2], entry[1]))
        end
        stats[entry[1]] = entry[2]
    end
    return stats
end

--- Where the start script puts the first team, which is where the fight is. 01-12-2026
local FIGHT = {x = 800, z = 800}

--- Saves a frame of the fight and, in the program with the OpenGL layer, checks what the
--- frame replayed and that the grid of the ground of bar-like lies under the fight.
--- 01-12-2026
local function save_frame(game, name)
    local path = vc.app_root() .. "/test_run/" .. name .. ".ppm"
    harness.frames(game, 1, 0.016, path)
    if not vc.gl_layer_present() then
        return
    end
    local stats = read_frame_stats(name)
    harness.check(stats["draws replayed into the window"] > 0, name .. " replays draws")
    harness.check(stats["pictures of the scene put in"] == 1, name .. " takes the scene of "
            .. "bar-like in once")
    ground.check_cells(game, harness.read_ppm(path), FIGHT)
    for _, reason in ipairs({
        "aimed at a framebuffer object whose arrangement of attachments is not served",
        "aimed at an array, a multisampled texture or another image that is not served",
        "aimed at a framebuffer object of a format that is not served",
        "drawn with a shader program that was not translated",
    }) do
        harness.check(stats[reason] == 0, name .. " leaves nothing out as: " .. reason)
    end
end

return function(game)
    --- The mouse of this test stays outside the window, so that it scrolls no camera and
    --- points at nothing. 01-12-2026
    harness.start(game).inside = false
    wait_for_match(game, GIVEN_STEPS)
    local given = #game.world.things()
    harness.check(given == 10, "the match has two commanders and eight given units: it has "
            .. given)
    if vc.gl_layer_present() then
        vc.recoil_setting("CamSpringFOV", NEAR_VIEW)
    end
    wait_for_match(game, FIGHT_STEPS)
    save_frame(game, "bar_gl_effects_fight")
    wait_for_match(game, LATE_STEPS)
    save_frame(game, "bar_gl_effects_late")
    local left = #game.world.things()
    print(string.format("effects: %d units were given and %d are left", given, left))
    harness.check(left < given, "some units were destroyed in the fight: " .. left .. " of "
            .. given .. " are left")
    --- The game keeps the view of a match for the next one, so the usual view is given back.
    --- 01-12-2026
    if vc.gl_layer_present() then
        vc.recoil_setting("CamSpringFOV", USUAL_VIEW)
        harness.frames(game, 2, 0.016)
    end
    return harness.passed()
end
