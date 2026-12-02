--- @file world_bar.lua
--- This module is the world of Beyond All Reason, as scripts/world.lua asks for it. The match
--- runs on the engine of RecoilEngine that is linked into the program: this module starts it on
--- the flat map of bar-like, lets it make one turn of its loop for every drawn frame, and
--- reads its units, which are the things of this world. The game draws its units and has an
--- interface of its own, so the scene of bar-like draws the ground alone, from the view
--- Recoil draws its world from, and the keyboard and the mouse are handed to Recoil.
--- 01-12-2026

local vc = require("virt_composer")
local input = require("scripts.input")

local bar = {}

--- The map is flat, this many world units above the height at which Recoil puts the surface of
--- water. Recoil plays on a rectangle of it that has this many squares along each side; a
--- square is 8 world units wide. 01-12-2026
local GROUND_LEVEL = 100
local MAP_SQUARES = 512
local SQUARE = 8
local MAP_SIDE = MAP_SQUARES * SQUARE

--- Until Recoil has drawn a world, the camera stands beyond one edge of the rectangle, high
--- enough to see all of it. 01-12-2026
bar.view = {x = MAP_SIDE / 2, y = GROUND_LEVEL + 2400, z = MAP_SIDE / 2 + 2900, pitch = -0.75,
        move_speed = 1200.0, znear = 2.0, zfar = 30000.0}

--- The grid covers the rectangle, with a line every 8 squares. 01-12-2026
bar.grid = {x = MAP_SIDE / 2, z = MAP_SIDE / 2, half_cells = MAP_SQUARES / 16, cell = 8 * SQUARE}

--- The ground is one plain grey, the middle between black and white. Recoil is told the
--- colour too, and gives it wherever the game asks for a picture of the ground, such as the
--- one its small map shows, so that what the game draws with that picture matches the ground
--- the scene draws. 02-12-2026
bar.ground_colour = {128 / 255, 128 / 255, 128 / 255}

local ground = nil
local units = {}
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

function bar.init()
    ground = vc.flat_map_create(GROUND_LEVEL)
    tell_window_size()
    if not vc.recoil_start(vc.app_recoil_args(), ground, MAP_SQUARES, MAP_SQUARES,
            bar.ground_colour) then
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
end

function bar.ground()
    return ground
end

function bar.things()
    return units
end

--- The game draws its units itself, so the scene draws no box for them. 01-12-2026
function bar.boxes()
    return {}
end

--- The interface of the game moves the camera, selects and gives orders. 01-12-2026
bar.has_interface = true

--- The scene is drawn from the view Recoil last drew its world from. While Recoil has not
--- drawn a world, as when a match loads, the camera stays where it was. 01-12-2026
function bar.look(cam)
    vc.recoil_camera(cam)
end

--- The box around a unit is as wide as the reach Recoil counts around it, and as tall as the
--- unit. 01-12-2026
function bar.size(unit)
    return 2 * unit.radius, unit.height
end

--- Recoil keeps its own time, 30 steps of the simulation to a second, so the length of the
--- drawn frame is not used. While the match loads, one call lasts many seconds. 01-12-2026
function bar.advance()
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
end

--- The player gives orders through the interface of the game, so the scene gives none.
--- 01-12-2026
function bar.move()
end

function bar.ended()
    return ended
end

function bar.stop()
    vc.recoil_stop()
end

return bar
