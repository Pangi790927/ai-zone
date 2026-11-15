-- plan: default opening. Fighters hold a point between the base and the middle of the map and
-- go at whatever comes near one of our buildings; the squad leader stays behind the base.
local RADIUS = 450        -- an enemy this near one of our buildings is a threat
local ordered = {}        -- by unit id: what it was last told
local told_of = nil       -- the id of the threat the player was last told of

local function base()
  local buildings = mine("building")
  for _, b in ipairs(buildings) do
    if b.type:find("CommandCenter", 1, true) then return b, buildings end
  end
  return buildings[1], buildings
end

-- the enemy nearest to any of our buildings, when it is within RADIUS of one
local function threat_to(buildings)
  local worst, worst_distance = nil, RADIUS
  for _, e in ipairs(enemies()) do
    if e.kind ~= "building" then
      local _, d = nearest(buildings, e)
      if d and d < worst_distance then worst, worst_distance = e, d end
    end
  end
  return worst
end

local function order(u, want, give)
  if ordered[u.id] ~= want then
    give()
    ordered[u.id] = want
  end
end

while true do
  local home, buildings = base()
  if home then
    local m = map()
    local cx, cy = (m.x0 + m.x1) / 2 - home.x, (m.y0 + m.y1) / 2 - home.y
    local length = math.max(1, math.sqrt(cx * cx + cy * cy))
    local rally_x, rally_y = home.x + 200 * cx / length, home.y + 200 * cy / length
    local back_x, back_y = home.x - 130 * cx / length, home.y - 130 * cy / length
    local threat = threat_to(buildings)

    if threat and told_of ~= threat.id then
      told_of = threat.id
      tell(string.format("Enemy %s near the base at %.0f, %.0f: the fighters engage.", threat.name,
        threat.x, threat.y))
    end

    for _, u in ipairs(units()) do
      if u.role == "squad_leader" then
        order(u, "back", function() move(u, back_x, back_y) end)
      elseif not u.inside then
        if threat then
          order(u, "attack " .. threat.id, function() attack_move(u, threat.x, threat.y) end)
        else
          order(u, "hold", function() guard(u, rally_x, rally_y) end)
        end
      end
    end
  end
  wait(1)
end
