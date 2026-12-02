--- @file main.lua
--- This script holds the main coroutine of the program. The program loads it from
--- data/render.yaml and then runs `main`, or `test_main` for a test, as a coroutine on the
--- composer's pool. 02-12-2026

local vc = require("virt_composer")

--- Scripts are looked for from the directory the program was started in, wherever the program
--- stands later: RecoilEngine moves it to a directory of its own. 01-12-2026
package.path = vc.app_root() .. "/?.lua;" .. package.path

local input = require("scripts.input")
local world = require("scripts.world")
local render = require("scripts.render")

--- game gathers the modules of the program and its frame function, which is what a test
--- receives. 02-12-2026
local game = {
    input = input,
    world = world,
    render = render,
}

--- Prepares everything the first frame needs. 01-12-2026
local function init()
    world.init()
    render.init()
end

--- times tells how many seconds the last frame spent letting the world advance, which for a
--- match is one turn of RecoilEngine's loop, and how many drawing. 02-12-2026
game.times = {advance = 0, render = 0}

--- frame runs one frame: it takes the input in, lets the world advance, and draws the scene
--- from the camera of the world. 02-12-2026
--- @param shot_path  When given, the frame is also saved to this path as a PPM picture.
function game.frame(shot_path)
    input.poll()
    local before = vc.time()
    world.advance()
    local between = vc.time()
    render.frame(world.camera(), shot_path)
    game.times.advance = between - before
    game.times.render = vc.time() - between
end

--- run_loop runs frames until the window is asked to close or the match ends. The keys belong
--- to the interface of the game, Escape among them, so only closing the window leaves. After
--- each frame it lets the other tasks of the program have their turn. 02-12-2026
function game.run_loop()
    while not input.window_closed() and not world.ended() do
        game.frame()
        vc.next_frame()
    end
end

--- main runs the program until the player leaves. 29-11-2026
function main()
    init()
    --- The world is shut down also when the loop failed, and the failure is passed on after.
    --- 01-12-2026
    local ok, err = pcall(game.run_loop)
    world.stop()
    vc.device_wait_handle(vc.dev)
    render.stop()
    if not ok then
        error(err, 0)
    end
end

--- test_main runs one test. The test's file returns a function that receives `game`, drives it
--- through game.input.script and game.frame, and returns true when what it checked held.
--- 29-11-2026
--- @param path  The Lua file of the test.
--- @return true when the test passed.
function test_main(path)
    local chunk, err = loadfile(path)
    if not chunk then
        print("FAIL: " .. tostring(err))
        return false
    end
    init()
    local ok, result = pcall(function() return chunk()(game) end)
    world.stop()
    vc.device_wait_handle(vc.dev)
    render.stop()
    if not ok then
        print("FAIL: " .. tostring(result))
    end
    local passed = ok and result == true
    print((passed and "PASS: " or "FAIL: ") .. path)
    return passed
end
