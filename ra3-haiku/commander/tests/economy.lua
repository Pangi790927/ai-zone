-- plan: show what the player's economy offers, to prove a captain's script can read and use it
local made, used = power()
say("money " .. money() .. ", power " .. made .. " made and " .. used .. " used")

local function describe(o)
  local lines = {}
  for _, option in ipairs(options(o)) do
    local mark = option.can and "can" or ("cannot: " .. (option.why or (option.done and "done" or "?")))
    lines[#lines + 1] = option.what .. " " .. option.type .. " " .. option.cost .. " (" .. mark .. ")"
  end
  return table.concat(lines, "; ")
end

local dozer
for _, o in ipairs(mine()) do
  if o.type:find("Dozer") then dozer = dozer or o end
  if o.kind == "building" then
    local p = production(o)
    local busy = {}
    for _, q in ipairs(p.queue) do busy[#busy + 1] = q.type .. string.format(" %.0f%%", q.percent) end
    say(o.name .. " " .. o.id .. (p.construction and string.format(" (%.0f%% built)", p.construction) or "")
      .. (#busy > 0 and (" making " .. table.concat(busy, ", ")) or "") .. ": " .. describe(o))
  end
end
if dozer then say("Dozer " .. dozer.id .. ": " .. describe(dozer)) end

local ok, why = pcall(move, mine("infantry"), 0, 0)
say("a captain's script that orders units: " .. tostring(ok) .. ", " .. tostring(why))
