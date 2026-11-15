-- plan: move the two officers a little and report where they get, to prove orders work
local function officers()
  local found = {}
  for _, u in ipairs(units()) do
    if u.type:find("AiZone") then found[#found + 1] = u end
  end
  return found
end
local start = officers()
for _, o in ipairs(start) do say(o.type .. " " .. o.id .. " starts at " .. o.x .. ", " .. o.y) end
say("ordered: " .. move(start, start[1].x + 80, start[1].y - 60))
say("an enemy id is passed over: " .. move({ 999999 }, 0, 0))
for i = 1, 4 do
  wait(1.5)
  for _, o in ipairs(officers()) do
    say(string.format("%s %d at %.0f, %.0f%s", o.type, o.id, o.x, o.y, o.moving and " moving" or ""))
  end
end
error("a deliberate error, to see how one is told")
