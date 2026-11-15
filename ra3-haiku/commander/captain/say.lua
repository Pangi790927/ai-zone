write("Retreat now. Bring every fighter back to a point 300 south of our Command Center and hold there. New units stay there too: nobody walks south alone. Attack again only when 14 or more fighters stand together, and then all move as one group.")
for _, o in ipairs(economy()) do
  say(string.format("%s %d at %.0f,%.0f %s", o.type, o.id, o.x, o.y, o.moving and "moving" or "still"))
end
for _, o in ipairs(objects()) do
  if o.type:find("SupplyDock") or o.type:find("SupplyPile") or o.type:find("SupplyWarehouse") then
    say(o.owner .. " " .. o.type .. " " .. o.id .. " at " .. math.floor(o.x) .. "," .. math.floor(o.y))
  end
end
