--- @file lua.lua
--- This test checks how the Lua of bar-like treats a fraction where a whole number is wanted:
--- it rounds the fraction down, as the scripts of Beyond All Reason expect, where stock Lua
--- 5.4 raises an error. It needs no match. 02-12-2026

local harness = require("tests.harness")

return function()
    harness.check(_VERSION == "Lua 5.4", "bar-like runs on Lua 5.4")
    local ok, text = pcall(string.format, "%d:%02d", 125 / 60, 125 % 60)
    harness.check(ok and text == "2:05", "a format of whole numbers rounds a fraction down")
    harness.check(pcall(math.random, 1, 9 / 2), "math.random takes a fraction as its limit")
    harness.check(("hello"):sub(1, 5 / 2) == "he", "string.sub takes a fraction as a place")
    return harness.passed()
end
