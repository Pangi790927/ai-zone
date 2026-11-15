-- plan: never wait, to prove the game keeps running and the script is only slowed down
local turns, started = 0, now()
while now() - started < 3 do turns = turns + 1 end
say("ran " .. turns .. " turns of a loop without a wait in " .. (now() - started) .. " s")
