-- plan: send one soldier into the nearest building that takes a garrison, then bring it out
local soldier, building, best = nil, nil, math.huge
for _, u in ipairs(mine("infantry")) do
  if not u.inside and not u.type:find("AiZone") then
    for _, o in ipairs(objects()) do
      if o.kind == "building" and o.garrison and o.owner == "neutral" then
        local d = distance(u, o)
        if d < best then soldier, building, best = u, o, d end
      end
    end
  end
end
if not soldier then
  say("no free soldier or no building to garrison")
  return
end
say(string.format("%s %d goes into %s %d, %.0f away; ordered %d", soldier.name, soldier.id,
  building.type, building.id, best, enter(soldier, building)))

local function find(id)
  for _, o in ipairs(objects()) do
    if o.id == id then return o end
  end
end

for i = 1, 40 do
  wait(1)
  local s, b = find(soldier.id), find(building.id)
  if s and s.inside == building.id then
    say("after " .. i .. " s the soldier is inside; the building is " .. b.owner .. "'s and holds "
      .. tostring(b.holds))
    say("evacuate ordered: " .. evacuate(b))
    wait(3)
    s, b = find(soldier.id), find(building.id)
    say("3 s later the soldier is " .. (s.inside and "still inside" or "outside")
      .. "; the building is " .. b.owner .. "'s")
    return
  end
end
say("the soldier did not get inside in 40 s")
