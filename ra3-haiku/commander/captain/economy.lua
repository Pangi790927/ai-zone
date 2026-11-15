-- plan: build the base in the order of BUILDINGS, and keep the factories making the UNITS
-- This is the player's part, run as the script "captain": it builds and trains and never orders
-- a unit. The places are the ones Pangi built at in his own match on this map. 15-11-2026

-- type, how many are wanted, where about, and how many fighters there must be first
local BUILDINGS = {
  { "AmericaPowerPlant", 1, 1567, 1970, 0 },
  { "AmericaBarracks", 1, 1435, 2063, 0 },
  { "AmericaSupplyCenter", 1, 1689, 2182, 0 },
  { "AmericaWarFactory", 1, 1487, 1885, 0 },
  { "AmericaPowerPlant", 2, 1600, 2060, 6 },
  { "AmericaAirfield", 1, 1280, 2100, 8 },
  { "AmericaStrategyCenter", 1, 1574, 1771, 12 },
  { "AmericaPowerPlant", 3, 1640, 1960, 12 },
}

-- the factory, the unit, how many of the unit are kept alive, and whether money is saved for it
-- before the units after it are trained; the first come first. The
-- Air Force general has no tanks, and the Comanches of the first try died to one Gattling
-- cannon, so the army is Missile Defenders against armour, Rangers and Humvees against infantry.
local UNITS = {
  { "CommandCenter", "VehicleDozer", 2 },
  { "SupplyCenter", "AFG_AmericaVehicleChinook", 5, true },
  { "Barracks", "InfantryMissileDefender", 24 },
  { "Barracks", "InfantryRanger", 10 },
  { "WarFactory", "VehicleHumvee", 14 },
}

-- the building, the upgrade, and how many fighters there must be first
local UPGRADES = {
  { "WarFactory", "Upgrade_AmericaTOWMissile", 10 },
  { "StrategyCenter", "Upgrade_AmericaSupplyLines", 10 },
}

local job = {}          -- by dozer id: the place of the building it was sent to work on
local reported = 0

local function fighters()
  local n = 0
  for _, o in ipairs(mine()) do
    if o.role == "fighter" then n = n + 1 end
  end
  return n
end

-- the player's buildings that are not finished yet
local function unfinished()
  local found = {}
  for _, b in ipairs(mine("building")) do
    if production(b).construction then found[#found + 1] = b end
  end
  return found
end

local function count(pattern, kind)
  local n = 0
  for _, o in ipairs(mine(kind)) do
    if o.type:find(pattern, 1, true) then n = n + 1 end
  end
  return n
end

local function option_of(maker, pattern, what)
  for _, option in ipairs(options(maker)) do
    if option.what == what and option.type:find(pattern, 1, true) then return option end
  end
end

-- a dozer is at work while an unfinished building stands at the place it was sent to; such a
-- dozer is never given another building, or the one it is on would be left unfinished
local function at_work(dozer, sites)
  local place = job[dozer.id]
  if not place then return false end
  for _, b in ipairs(sites) do
    if distance(place, b) < 90 then return true end
  end
  -- the building appears when the order is carried out, a moment after it is given
  return now() - place.at < 5
end

local function free_dozer(sites)
  for _, u in ipairs(economy()) do
    if u.type:find("Dozer", 1, true) and not at_work(u, sites) then return u end
  end
end

-- sends a free dozer to each unfinished building that no dozer is at work on
local function finish_buildings(sites)
  for _, b in ipairs(sites) do
    local taken = false
    for _, u in ipairs(economy()) do
      if job[u.id] and distance(job[u.id], b) < 90 and at_work(u, sites) then taken = true end
    end
    local dozer = not taken and free_dozer(sites)
    if dozer then
      resume(dozer, b)
      job[dozer.id] = { x = b.x, y = b.y, at = now() }
      say("dozer " .. dozer.id .. " goes on with the unfinished " .. b.name)
    end
  end
end

-- sends back to work a supply collector that stands idle away from the supplies: one that an
-- attack drove off does not go back by itself
local idle_since = {}
local function keep_collecting()
  local docks, centers = {}, {}
  for _, o in ipairs(objects()) do
    if o.owner == "neutral" and o.type:find("SupplyDock", 1, true) then docks[#docks + 1] = o end
    if o.owner == "self" and o.type:find("SupplyCenter", 1, true) then centers[#centers + 1] = o end
  end
  if #docks == 0 or #centers == 0 then return end
  for _, u in ipairs(economy()) do
    if not u.type:find("Dozer", 1, true) then
      local dock, to_dock = nearest(docks, u)
      local _, to_center = nearest(centers, u)
      if u.moving or to_dock < 150 or to_center < 150 then
        idle_since[u.id] = nil
      else
        idle_since[u.id] = idle_since[u.id] or now()
        if now() - idle_since[u.id] > 10 then
          dock(u, dock)
          idle_since[u.id] = nil
          say("collector " .. u.id .. " was idle away from the supplies and is sent back")
        end
      end
    end
  end
end

-- has the dozer build the type at the nearest place to x, y that takes it, tried on rings
-- around it; answers the place, or nil and the last reason
local function build_near(dozer, type, x, y)
  local ok, why = build(dozer, type, x, y)
  if ok then return x, y end
  for radius = 40, 360, 40 do
    for step = 0, 11 do
      local a = step * math.pi / 6
      local px, py = x + radius * math.cos(a), y + radius * math.sin(a)
      ok, why = build(dozer, type, px, py)
      if ok then return px, py end
    end
  end
  return nil, why
end

local function next_building()
  local have = fighters()
  for _, wanted in ipairs(BUILDINGS) do
    if count(wanted[1], "building") < wanted[2] and have >= wanted[5] then return wanted end
  end
end

local function build_next(sites)
  local wanted, dozer = next_building(), free_dozer(sites)
  if not wanted or not dozer then return wanted end
  local option = option_of(dozer, wanted[1], "build")
  if not option or not option.can then return wanted end
  -- the place it was built at, or nil and the reason
  local x, y = build_near(dozer, option.type, wanted[3], wanted[4])
  if x then
    job[dozer.id] = { x = x, y = y, at = now() }
    say(string.format("dozer %d builds %s near %d, %d", dozer.id, option.type, wanted[3],
      wanted[4]))
  else
    say("could not build " .. option.type .. ": " .. tostring(y))
  end
  return wanted
end

-- buys the upgrades that are due and not made yet
local function buy_upgrades()
  local have = fighters()
  for _, rule in ipairs(UPGRADES) do
    for _, b in ipairs(mine("building")) do
      local option = have >= rule[3] and b.type:find(rule[1], 1, true) and option_of(b, rule[2], "upgrade")
      if option and option.can and upgrade(b, option.type) then say("bought " .. option.type) end
    end
  end
end

-- trains what the factories lack, while money is left over what the next building costs
local function train_units(reserve)
  for _, rule in ipairs(UNITS) do
    for _, factory in ipairs(mine("building")) do
      local p = factory.type:find(rule[1], 1, true) and production(factory)
      if p and not p.construction and #p.queue < 2 and count(rule[2]) + #p.queue < rule[3] then
        local option = option_of(factory, rule[2], "train")
        if option and option.can and money() - option.cost >= reserve then
          train(factory, option.type)
        elseif option and rule[4] then
          return   -- money is saved for this one before anything after it is trained
        end
      end
    end
  end
end

while true do
  local sites = unfinished()
  finish_buildings(sites)
  local wanted = build_next(sites)
  local dozer = wanted and free_dozer(sites)
  local option = dozer and option_of(dozer, wanted[1], "build")
  -- the first fighters come before any saving for the next building
  train_units(option and fighters() >= 6 and option.cost or 0)
  keep_collecting()
  buy_upgrades()

  if now() - reported > 30 then
    reported = now()
    local made, used = power()
    say(string.format("money %d, power %d/%d, buildings %d (%d unfinished), fighters %d, next %s",
      money(), made, used, #mine("building"), #sites,
      fighters(), wanted and wanted[1] or "nothing"))
  end
  wait(2)
end
