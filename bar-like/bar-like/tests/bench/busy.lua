--- @file busy.lua
--- This file is not a test of the suites: `./run.sh --bench` runs it to measure the frames
--- of a busy match of Beyond All Reason, the one of data/recoil/bench_busy.txt: two hostile
--- groups of some forty units each are given beside the player's commander, with towers
--- and buildings, and fresh units are given three more times, so that the fight lasts
--- through the measured stretch. Recoil's camera shows the fight from near. 02-12-2026

local bench = require("tests.bench_match")

return function(game)
    return bench.measure(game, {scene = "busy", ready = 250, steps = 300, view = "10"})
end
