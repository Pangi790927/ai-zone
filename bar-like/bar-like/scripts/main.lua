--- @file main.lua
--- This script holds the main coroutine of the game. The program loads it from data/render.yaml
--- and then runs `main`, or `test_main` for a test, as a coroutine on the composer's pool.
--- 29-11-2026

local vc = require("virt_composer")

--- Scripts are looked for from the directory the program was started in, wherever the program
--- stands later: RecoilEngine moves it to a directory of its own. 01-12-2026
package.path = vc.app_root() .. "/?.lua;" .. package.path

local input = require("scripts.input")
local map = require("scripts.map")
local world = require("scripts.world")
local camera_ctl = require("scripts.camera_ctl")
local troops = require("scripts.troops")
local selection = require("scripts.selection")
local orders = require("scripts.orders")
local sim = require("scripts.sim")
local render = require("scripts.render")

--- The longest step of time one frame may take in, in seconds; a longer pause, such as a window
--- being dragged, does not make the camera jump. 29-11-2026
local MAX_FRAME_TIME = 0.1

--- game gathers the modules of the game and its frame function, which is what a test receives.
--- 29-11-2026
local game = {
    input = input,
    world = world,
    map = map,
    camera_ctl = camera_ctl,
    troops = troops,
    selection = selection,
    orders = orders,
    sim = sim,
    render = render,
}

--- Prepares everything the first frame needs. 01-12-2026
local function init()
    world.init()
    render.init()
    camera_ctl.init(world.view())
end

--- times tells how many seconds the last frame spent letting time pass in the world, which
--- for a match is one turn of RecoilEngine's loop, and how many drawing. 01-12-2026
game.times = {advance = 0, render = 0}

--- Moves the camera, follows the selection and gives the orders that the keys and the mouse
--- ask for. 01-12-2026
local function steer(dt)
    camera_ctl.update(dt)
    selection.update(camera_ctl.cam, camera_ctl.locked)
    orders.update(camera_ctl.cam, camera_ctl.locked)
end

--- frame runs one frame of the game: it takes the input in, steers by it unless the world has
--- an interface of its own, lets time pass in the world, lets the world place the camera,
--- and draws. 01-12-2026
--- @param dt         The seconds that passed since the last frame.
--- @param shot_path  When given, the frame is also saved to this path as a PPM picture.
function game.frame(dt, shot_path)
    input.poll()
    if not world.has_interface() then
        steer(dt)
    end
    local before = vc.time()
    world.advance(dt)
    world.look(camera_ctl.cam)
    local between = vc.time()
    render.frame(camera_ctl.cam, selection.rect(), shot_path)
    game.times.advance = between - before
    game.times.render = vc.time() - between
end

--- Answers whether the player asked to leave. In a world with an interface of its own the
--- keys belong to that interface, Escape among them, and only closing the window leaves.
--- 01-12-2026
local function player_leaves()
    if world.has_interface() then
        return input.window_closed()
    end
    return input.should_close()
end

--- run_loop runs frames until the player leaves or the world ends. After each frame it lets the
--- other tasks of the program have their turn. 01-12-2026
function game.run_loop()
    local last = vc.time()
    while not player_leaves() and not world.ended() do
        local now = vc.time()
        game.frame(math.min(now - last, MAX_FRAME_TIME))
        last = now
        vc.next_frame()
    end
end

--- main runs the game until the player leaves. 29-11-2026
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
