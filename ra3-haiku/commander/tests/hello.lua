-- plan: tell what the script sees, to prove the link works; orders nothing
local own, foes = units(), enemies()
say("hello from Lua: " .. #own .. " own units, " .. #mine("building") .. " own buildings, "
    .. #foes .. " enemies in sight, at " .. string.format("%.0f", now()) .. " s")
local m = map()
say("the map is " .. (m.x1 - m.x0) .. " by " .. (m.y1 - m.y0))
for i = 1, 3 do
  wait(1)
  say("tick " .. i .. " at " .. string.format("%.1f", now()) .. " s")
end
