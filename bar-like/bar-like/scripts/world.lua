--- @file world.lua
--- This module is the world the scene shows: the flat map of bar-like, the camera the scene is
--- drawn from, and the match of Beyond All Reason that RecoilEngine, linked into the program,
--- plays on that map. It starts the match when the program was started with one, lets Recoil
--- make one turn of its loop for every drawn frame, reads Recoil's units and brings the camera
--- to the view Recoil draws its world from. The game draws its units and has an interface of
--- its own, so the scene of bar-like draws the ground alone, and the keyboard and the mouse
--- are handed to Recoil. A program that was started without a match shows the ground from
--- where init puts the camera, and nothing happens in its world; the tests that need no match
--- run that way. 02-12-2026

local vc = require("virt_composer")
local input = require("scripts.input")

local world = {}

--- The map is flat, this many world units above the height at which Recoil puts the surface of
--- water. Recoil plays on a rectangle of it that has this many squares along each side; a
--- square is 8 world units wide. 01-12-2026
local GROUND_LEVEL = 100
local MAP_SQUARES = 512
local SQUARE = 8
local MAP_SIDE = MAP_SQUARES * SQUARE

--- Until Recoil has drawn a world, the camera stands beyond one edge of the rectangle, high
--- enough to see all of it: `x`, `y`, `z` and `pitch` place it, and `znear` and `zfar` are the
--- nearest and the farthest distance that is drawn. 02-12-2026
local VIEW = {x = MAP_SIDE / 2, y = GROUND_LEVEL + 2400, z = MAP_SIDE / 2 + 2900, pitch = -0.75,
        znear = 2.0, zfar = 30000.0}

--- grid is the grid that is drawn on the ground: `x` and `z` of its centre, `half_cells`, how
--- many cells it reaches to each side, and `cell`, how wide a cell is. It covers the rectangle
--- Recoil plays on, with a line every 8 squares. 02-12-2026
world.grid = {x = MAP_SIDE / 2, z = MAP_SIDE / 2, half_cells = MAP_SQUARES / 16, cell = 8 * SQUARE}

--- ground_colour is the colour the surface of the ground is filled with, as {red, green,
--- blue}, each from 0 to 1 and written the way a screen shows it: one plain grey, the middle
--- between black and white. Recoil is told the colour too, and gives it wherever the game asks
--- for a picture of the ground, such as the one its small map shows, so that what the game
--- draws with that picture matches the ground the scene draws. 02-12-2026
world.ground_colour = {128 / 255, 128 / 255, 128 / 255}

local ground = nil
local camera = nil
local units = {}

--- True once a match was started, and true once Recoil ended it. 02-12-2026
local started = false
local ended = false

--- The size of the window that Recoil was last told. 01-12-2026
local told_width, told_height = 0, 0

--- Tells the OpenGL layer the size of the window when it is not the size told last, and
--- answers whether it told. Recoil believes its own window has the size the layer was told.
--- 01-12-2026
local function tell_window_size()
    local size = vc.window_size(vc.window)
    if size[1] == told_width and size[2] == told_height then
        return false
    end
    --- A window without any area, such as a minimised one, keeps the size told before.
    --- 01-12-2026
    if size[1] == 0 or size[2] == 0 then
        return false
    end
    told_width, told_height = size[1], size[2]
    vc.gl_window_size(told_width, told_height)
    return true
end

--- Answers a camera that stands and looks as VIEW says. 02-12-2026
local function make_camera()
    local cam = vc.camera_create()
    cam.x, cam.y, cam.z = VIEW.x, VIEW.y, VIEW.z
    cam.pitch = VIEW.pitch
    cam.znear, cam.zfar = VIEW.znear, VIEW.zfar
    return cam
end

--- Starts RecoilEngine with the command line the program was given for it, on the rectangle
--- of the ground. 02-12-2026
local function start_match()
    tell_window_size()
    if not vc.recoil_start(vc.app_recoil_args(), ground, MAP_SQUARES, MAP_SQUARES,
            world.ground_colour) then
        error("RecoilEngine did not start")
    end
    --- The player sees one cursor: the one of the window, which follows the mouse however
    --- long a frame takes, in the shapes the game gives Recoil for it. 01-12-2026
    if not vc.recoil_window_cursor(true) then
        error("RecoilEngine did not take the cursor of the window")
    end
    --- A test makes no sound: Recoil's master volume is zero for the run, and the volume the
    --- player chose stays in Recoil's settings file. 01-12-2026
    if vc.app_is_testing() and not vc.recoil_setting("snd_volmaster", "0") then
        error("RecoilEngine did not take the setting that silences a test")
    end
    started = true
end

--- init makes the ground and the camera, and starts the match when the program was started
--- with one. It is called once, before anything else of this module. 02-12-2026
function world.init()
    ground = vc.flat_map_create(GROUND_LEVEL)
    camera = make_camera()
    if vc.app_wants_bar() then
        start_match()
    end
end

--- ground answers the ground of the world, as the functions of the engine take it.
--- 02-12-2026
function world.ground()
    return ground
end

--- camera answers the camera the scene is drawn from. Once Recoil has drawn a world, every
--- advance brings it to the view Recoil last drew from; without a match it stays where it is
--- put. 02-12-2026
function world.camera()
    return camera
end

--- units answers the handles of the units of the match that were alive at the last advance.
--- The list is another one after every advance, so it is asked for where it is used and not
--- kept. 02-12-2026
function world.units()
    return units
end

--- advance lets the match make one turn of Recoil's loop, which is one drawn frame of the
--- game. Recoil keeps its own time, 30 steps of the simulation to a second. While the match
--- loads, one call lasts many seconds. Without a match the call does nothing. 02-12-2026
function world.advance()
    if not started then
        return
    end
    --- A window that changed its size, and what the keyboard and the mouse did since the
    --- last frame, are told to Recoil before the step, as its own window system would tell
    --- them. What Recoil asked of the window during the step is done after it. 01-12-2026
    if tell_window_size() then
        vc.recoil_window_resized()
    end
    input.give_recoil()
    if not vc.recoil_step() then
        ended = true
    end
    input.serve_recoil()
    units = vc.recoil_units()
    --- While Recoil has not drawn a world, as when the match loads, the camera stays where
    --- it was. 02-12-2026
    vc.recoil_camera(camera)
end

--- ended answers whether the match came to an end by itself, so that the program has to stop.
--- 02-12-2026
function world.ended()
    return ended
end

--- stop shuts RecoilEngine down. It is called once, after the last frame. 02-12-2026
function world.stop()
    vc.recoil_stop()
end

return world
