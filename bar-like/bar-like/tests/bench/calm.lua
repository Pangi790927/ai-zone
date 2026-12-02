--- @file calm.lua
--- This file is not a test of the suites: `./run.sh --bench` runs it to measure the frames
--- of a calm match of Beyond All Reason, the one of data/recoil/bar_flat.txt, in which two
--- commanders stand on the flat map and Recoil's camera shows the whole map. 02-12-2026

local bench = require("tests.bench_match")

return function(game)
    return bench.measure(game, {scene = "calm", ready = 250, steps = 300})
end
