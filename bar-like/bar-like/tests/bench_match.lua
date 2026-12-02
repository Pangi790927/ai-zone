--- @file bench_match.lua
--- This module is not a test: it measures how long the frames of a match of Beyond All
--- Reason take, for the files of tests/bench/, which `./run.sh --bench` runs. A measurement
--- waits until the match has made a number of steps, gives the window the size and the game
--- the graphics preset the environment asks for, in BL_BENCH_SIZE and BL_BENCH_PRESET, and
--- then times every frame while the match makes a fixed number of further
--- steps, so that two runs time the same stretch of the same match however fast they draw.
--- It prints the mean and the worst time of a frame and the mean of each part of a frame,
--- as lines that begin with `bench`, and saves the last frame as a picture. 02-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local view = require("tests.bar_view")

local bench = {}

--- The seconds a measurement waits at most for the match to reach a step. 02-12-2026
local WAIT = 300

--- The frames the game is given to settle after its preset or its view was changed.
--- 02-12-2026
local SETTLE_FRAMES = 60

--- The angle of view, in degrees, that Recoil's camera has in a match. 02-12-2026
local USUAL_VIEW = "45"

--- The parts of a frame whose time is told, by the name each is printed under, in the order
--- they are printed. 02-12-2026
local PARTS = {"frame", "turn", "in_gl", "draw", "replay", "hand", "wait"}

--- Runs frames until the match has made a number of steps. 02-12-2026
local function wait_for_match(game, steps)
    local deadline = vc.time() + WAIT
    while vc.recoil_frame() < steps and vc.time() < deadline and not game.world.ended() do
        harness.frames(game, 1, 0.016)
    end
    harness.check(vc.recoil_frame() >= steps, "the match made its first " .. steps .. " steps")
end

--- Answers the counts and the times the renderer tells of the last frame, by their names.
--- 02-12-2026
local function frame_stats()
    local stats = {}
    for _, entry in ipairs(vc.gl_draw_stats()) do
        stats[entry[1]] = entry[2]
    end
    return stats
end

--- Gives the game the graphics preset of a name through its chat, as a player types it, and
--- lets the game settle. The preset "default" is what a first start of the game has, so
--- nothing is typed for it; any other name is one the game's own settings know, such as
--- "lowest". 02-12-2026
local function use_preset(game, script, preset)
    if preset == "default" then
        return
    end
    vc.recoil_log_watch("Loading preset")
    view.say(game, script, "/option preset " .. preset)
    harness.frames(game, SETTLE_FRAMES, 0.016)
    harness.check(vc.recoil_log_seen("Loading preset") > 0, "the game loaded the preset")
end

--- Runs one frame and answers the milliseconds each part of it took. 02-12-2026
local function timed_frame(game)
    local before = vc.time()
    harness.frames(game, 1, 0.016)
    local times = game.render.times
    return {
        frame = (vc.time() - before) * 1000,
        turn = game.times.advance * 1000,
        in_gl = frame_stats()["microseconds inside the OpenGL functions"] / 1000,
        draw = game.times.render * 1000,
        replay = times.replay * 1000,
        hand = times.hand * 1000,
        wait = times.wait * 1000,
    }
end

--- Prints the line of the names of the columns, or the line of one measurement; the two are
--- laid out alike. 02-12-2026
local function print_line(scene, preset, frames, units, cells)
    local line = string.format("%-6s %-8s %6s %5s", scene, preset, frames, units)
    for _, cell in ipairs(cells) do
        line = line .. string.format(" %8s", cell)
    end
    print(line)
end

--- Prints what was measured: the frames a second, the mean and the worst time of a frame
--- and the mean of each part, in milliseconds. 02-12-2026
local function report(scene, preset, frames, units, sums, worst)
    local head, cells = {"fps", "worst"}, {string.format("%.1f", 1000 * frames / sums.frame),
            string.format("%.1f", worst)}
    for _, part in ipairs(PARTS) do
        head[#head + 1] = part
        cells[#cells + 1] = string.format("%.2f", sums[part] / frames)
    end
    print_line("bench-head scene", "preset", "frames", "units", head)
    print_line("bench-row  " .. scene, preset, tostring(frames), tostring(units), cells)
end

--- Prints the mean of every count the renderer keeps of a frame, over the measured frames.
--- 02-12-2026
local function report_counts(counts, frames)
    local names = {}
    for name in pairs(counts) do
        names[#names + 1] = name
    end
    table.sort(names)
    for _, name in ipairs(names) do
        if counts[name] ~= 0 then
            print(string.format("bench-count %12.2f  %s", counts[name] / frames, name))
        end
    end
end

--- Prints the OpenGL functions that took the most time since the measuring began, with
--- the calls and the milliseconds of each in a mean frame. 02-12-2026
local function report_calls(frames)
    for _, row in ipairs(vc.gl_call_times()) do
        print(string.format("bench-call %9.3f ms %9.1f calls  %s", row[3] / 1000 / frames,
                row[2] / frames, row[1]))
    end
end

--- Adds the counts of the last frame to their sums; the counts kept over the whole run are
--- left out. 02-12-2026
local function add_counts(counts)
    for name, value in pairs(frame_stats()) do
        if not name:find("over the run$") then
            counts[name] = (counts[name] or 0) + value
        end
    end
end

--- Gives the window the size the environment asks for in BL_BENCH_SIZE, as a width, an x
--- and a height, and waits until the swapchain and Recoil have followed. It answers false
--- when no size is asked for, and the window keeps the size it opened with. 02-12-2026
local function use_size(game)
    local width, height = vc.app_env("BL_BENCH_SIZE"):match("^(%d+)x(%d+)$")
    if not width then
        return false
    end
    width, height = tonumber(width), tonumber(height)
    vc.set_window_size(vc.window, width, height)
    local followed = harness.frames_until(game, 120, function()
        return vc.swapchain_size(vc.swc)[1] == width and vc.recoil_view_size()[1] == width
    end)
    harness.check(followed, "the swapchain and Recoil follow the window to its new size")
    return true
end

--- measure times the frames of a stretch of a match and prints what it found. The buffer a
--- frame is saved through holds a frame of the size the window opens with, so no frame is
--- saved when another size was asked for. 02-12-2026
--- @param game  The game, as a test receives it.
--- @param what  A table: `scene` is the name the measurement is printed under, `ready` the
---              step of the match at which the measuring begins, `steps` how many steps of
---              the match it lasts, and `view` the angle of view of Recoil's camera in
---              degrees, as a text, or nil for the usual one.
--- @return True when the match ran through the stretch.
function bench.measure(game, what)
    local script = harness.start(game)
    script.inside = false
    local preset = vc.app_env("BL_BENCH_PRESET")
    if preset == "" then
        preset = "default"
    end
    view.start(game)
    local resized = use_size(game)
    use_preset(game, script, preset)
    vc.recoil_setting("CamSpringFOV", what.view or USUAL_VIEW)
    wait_for_match(game, what.ready)
    local sums, counts, worst, frames = {}, {}, 0, 0
    local last = what.ready + what.steps
    vc.gl_call_times_mark()
    while vc.recoil_frame() < last and not game.world.ended() do
        local times = timed_frame(game)
        for _, part in ipairs(PARTS) do
            sums[part] = (sums[part] or 0) + times[part]
        end
        worst = math.max(worst, times.frame)
        frames = frames + 1
        add_counts(counts)
    end
    harness.check(vc.recoil_frame() >= last, "the match ran through the measured stretch")
    if not resized then
        view.shot(game, "bench_" .. what.scene .. "_" .. preset)
    end
    report(what.scene, preset, frames, #game.world.things(), sums, worst)
    report_counts(counts, frames)
    report_calls(frames)
    vc.recoil_setting("CamSpringFOV", USUAL_VIEW)
    harness.frames(game, 2, 0.016)
    return harness.passed()
end

return bench
