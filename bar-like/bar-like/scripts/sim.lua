--- @file sim.lua
--- This module advances the simulation, which is everything that happens to the troops. The
--- simulation moves in steps of one fixed length, 30 to a second, however long the drawn frames
--- are, so that the same orders always give the same result. 29-11-2026

local vc = require("virt_composer")
local troops = require("scripts.troops")
local map = require("scripts.map")

local sim = {}

--- The steps the simulation makes in one second, and the seconds one step lasts. 29-11-2026
sim.RATE = 30
sim.STEP = 1 / sim.RATE

--- The number of steps made since the game started. 29-11-2026
sim.frame = 0

--- The time that passed and is not yet made into steps. 29-11-2026
local pending = 0

--- Makes one step of the simulation. 29-11-2026
local function step()
    vc.mover_step(troops.list, sim.STEP, map.ground)
    sim.frame = sim.frame + 1
end

--- advance takes in the time a drawn frame lasted and makes as many whole steps as fit in the
--- time gathered so far. 29-11-2026
--- @param dt  The seconds that passed since the last frame.
function sim.advance(dt)
    pending = pending + dt
    --- The small slack keeps a frame of exactly one step from being held back by rounding.
    --- 29-11-2026
    while pending >= sim.STEP - 1e-9 do
        pending = pending - sim.STEP
        step()
    end
end

return sim
