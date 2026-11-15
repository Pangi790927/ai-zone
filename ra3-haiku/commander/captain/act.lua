-- plan: the dock by the base is empty. Fly the collectors to the dock in the middle of the map,
-- which is out of sight, and put them to work when it comes into view.
local function chinooks()
  local found = {}
  for _, u in ipairs(economy()) do
    if u.type:find("Chinook") then found[#found + 1] = u end
  end
  return found
end
move(chinooks(), 1837, 1330)
for i = 1, 60 do
  wait(1)
  for _, o in ipairs(objects()) do
    if o.type:find("SupplyDock") and distance(o, { x = 1837, y = 1266 }) < 100 then
      say("dock " .. o.id .. " in view after " .. i .. " s; docking " .. dock(chinooks(), o))
      wait(40)
      say("money " .. money())
      return
    end
  end
end
say("the far dock did not come into view")
