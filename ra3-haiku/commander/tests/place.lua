-- plan: tell why a power plant cannot be placed at a few spots
for _, p in ipairs({ {1567, 1970}, {1450, 2000}, {1500, 1900}, {1363, 1850}, {1300, 2050} }) do
  local ok, why = can_place("AirF_AmericaPowerPlant", p[1], p[2])
  say(p[1] .. ", " .. p[2] .. ": " .. tostring(ok) .. " " .. tostring(why))
end
for _, u in ipairs(units()) do say(u.type .. " " .. u.id .. " at " .. math.floor(u.x) .. ", " .. math.floor(u.y)) end
for _, e in ipairs(enemies()) do say("enemy " .. e.type .. " at " .. math.floor(e.x) .. ", " .. math.floor(e.y)) end
