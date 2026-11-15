for _, o in ipairs(mine()) do
  if o.kind == "building" or o.type:find("Chinook") or o.type:find("Dozer") then
    local p = production(o)
    local q = {}
    for _, e in ipairs(p.queue) do q[#q + 1] = e.type .. string.format(" %.0f%%", e.percent) end
    say(string.format("%s %d at %.0f,%.0f hp %.0f%s%s%s", o.type, o.id, o.x, o.y, o.health,
      p.construction and string.format(" built %.0f%%", p.construction) or "", o.moving and " moving" or "",
      #q > 0 and (" queue: " .. table.concat(q, ", ")) or ""))
  end
end
for _, o in ipairs(objects()) do
  if o.owner == "neutral" and (o.type:find("Supply") or o.type:find("Oil")) then
    say("neutral " .. o.type .. " " .. o.id .. " at " .. math.floor(o.x) .. "," .. math.floor(o.y))
  end
end
