WHAT HAIKU GETS
===============

Everything the Haiku sergeant is given, at the start of a match and while it runs, as it stands
on 15-11-2026 after two matches lost against the Easy AI. Pangi asked for it: "give me a rundown
of his role and description available ... the things Haiku gets at the start of the match and
during diverse situations". The texts themselves are in the files named here; this page says
when each one reaches the Haiku and shows real pieces from the second match
(`logs/conversation-20261115-025700.txt`).

## 1. The setup

| What                | How it is                                                              |
|---------------------|------------------------------------------------------------------------|
| Model               | `claude-haiku-5-5`, low effort, no tools, one conversation per match   |
| Its role, in a line | "The player builds the base and trains the units; you move the units   |
|                     | and fight with them."                                                  |
| How it acts         | It writes one Lua script. The script runs inside the game, thirty      |
|                     | times a second, until the Haiku replaces it.                           |
| How often it thinks | Every 15 seconds it gets a report and answers in 2 to 10 seconds. At   |
|                     | once when the player writes to it or the game restarts.                |
| What it commands    | Every fighter and its squad leader. Not the dozers, the supply         |
|                     | collectors, the heroes, the lieutenant.                                |
| What it sees        | What the player's side sees through the fog, as lists of text. No map, |
|                     | no terrain, no picture.                                                |
| What it cannot do   | Build, train, upgrade, fire powers, see the money's source, see the    |
|                     | ground (cliffs, bridges, water, roads).                                |

## 2. At the start of a match

It gets three things, in this order.

**The instructions**, `sergeant_prompt.md`, 133 lines. Its parts:

| Part                        | What it holds                                                 |
|-----------------------------|---------------------------------------------------------------|
| Role and standing order     | Four sentences, then the order: "Play defense. Protect the    |
|                             | base and the units; engage enemies that come near the base,   |
|                             | and do not go out to attack the enemy base." It attacked in   |
|                             | the second match because I told it to, as the player.         |
| How you act                 | The answer's shape: a `TELL:` line of at most fifteen words   |
|                             | for the player, then a Lua script or the word `KEEP`          |
| What a script can call      | 18 functions: 6 to read (`objects`, `units`, `mine`,          |
|                             | `enemies`, `distance`, `nearest`), 7 orders (`move`,          |
|                             | `attack_move`, `guard`, `attack`, `stop`, `enter`,            |
|                             | `evacuate`), and `wait`, `say`, `tell`, `now`, `map`          |
| What to know about the game | 14 points. Two are about fighting: "most weapons reach        |
|                             | between 100 and 350" and "idle and guarding units shoot by    |
|                             | themselves". One is about garrisons. The rest are about how   |
|                             | scripts behave and whose units are whose.                     |
| An example                  | A 15-line script: guard the Command Center, attack what comes |
|                             | within 500.                                                   |

**The default opening script**, `default_script.lua`, 63 lines, loaded into the game before the
Haiku has answered anything: fighters guard a point 200 from the Command Center toward the
middle of the map; when an enemy comes within 450 of a building, all of them attack-move to it;
the squad leader stands behind the base; the player is told once per threat.

**The first report**, with the default script quoted under it. This is the whole of it:

```
time 21 s   money 9000   power 0 made, 0 used

map: x from 0 to 2390 (east), y from 0 to 2590 (north)

your buildings (1):
  id 208  Command Center (AirF_AmericaCommandCenter, building)  at 1363,1966  health 5000/5000

your units (1):
  id 210  Civilian (AiZoneSquadLeader, infantry)  at 1425,1925  health 50/50  idle

the player's own units, which your orders pass over (3):
  id 228  Construction Dozer (AirF_AmericaVehicleDozer, vehicle)  at 1340,1880  ...  idle
  id 211  SUV (AiZoneLieutenant, vehicle)  at 1430,1920  health 100/100  idle
  id 209  Construction Dozer (AirF_AmericaVehicleDozer, vehicle)  at 1306,1875  ...  idle

enemies in sight (0):
  none

neutral buildings your infantry can garrison (0):
  none

what your scripts told since the last report:
  nothing

your last script is still running.

The script that is running is the default opening, put there for you so that your units are
not idle. Keep it or replace it:
(the 63 lines of default_script.lua)
```

Nothing else. It is not told which faction it plays, which faction the enemy is, where the
enemy starts, what any unit is good at, or what a good army looks like.

## 3. During the match

Every report has the same seven sections as the first one. What changes with the situation:

| Situation                  | What the Haiku gets                                            |
|----------------------------|----------------------------------------------------------------|
| Quiet                      | The lists again, 15 seconds later. Each unit is one line: id,  |
|                            | name, type, kind, place, health, and one of `idle`, `moving`,  |
|                            | `attacking`, or `inside <id>`.                                 |
| Enemies in sight           | One line per enemy unit and building, in the same form. No     |
|                            | distance to the base, no direction, no count by type, no word  |
|                            | on what was seen a moment ago and is now out of sight.         |
| Its units are dying        | Nothing says so. A dead unit is a line that is missing from    |
|                            | the list; the Haiku has to compare with the report before.     |
| A building is hit          | Only the building's health number going down.                  |
| Its script said something  | The lines of `say()`, under "what your scripts told".          |
| Its script failed          | The Lua error and its line, then "no script is running."       |
| Its script came to its end | "no script is running."                                        |
| The player writes          | A report at once, ending in "THE PLAYER WRITES TO YOU" and the |
|                            | line. A line written with a squad leader selected carries that |
|                            | officer's id.                                                  |
| The game restarts          | The default script is loaded again over whatever ran, and the  |
|                            | next report says so. The conversation goes on.                 |
| Buildings to garrison      | A list of the neutral ones in sight: id, place, health, and    |
|                            | "garrison for 10".                                             |

A report from the middle of the second match, at 352 seconds, shortened:

```
time 352 s   money 150   power 15 made, 5 used
your buildings (9):   (nine lines)
your units (16):
  id 267  Missile Defender (AirF_AmericaInfantryMissileDefender, infantry)  at 1378,2078
          health 100/100  moving
  id 258  Humvee (AirF_AmericaVehicleHumvee, vehicle)  at 1335,1785  health 240/240  idle
  id 254  Comanche (AirF_AmericaVehicleComanche, aircraft)  at 1368,1826  health 220/220  idle
  (thirteen more)
the player's own units, which your orders pass over (6):   (six lines)
enemies in sight (0):
  none
neutral buildings your infantry can garrison (14):
  id 179  Civilian Building (GermanTownHouse1, building)  at 1200,1293  health 2000/2000
          garrison for 10
  (thirteen more)
what your scripts told since the last report:
  nothing
your last script is still running.
```

And its answer, after 6.7 seconds: a `TELL:` line, "Fifteen fighters are ready, so attacking the
China base in the south as you ordered", and an 82-line script that is the default opening with
one thing added: when 15 fighters exist, every one of them attack-moves to the point I had given
it in words.

## 4. What it does not get, and what that cost

| Missing                               | What happened in the two matches                    |
|---------------------------------------|-----------------------------------------------------|
| Groups. There is one list, `units()`. | Every order went to every fighter. New units walked |
| Nothing names a group, keeps one      | to the front one by one and died alone; I had to    |
| together, or says when one is ready.  | tell it in words to gather first, twice.            |
| What a unit is for: what it kills,    | Four Comanches flew at a Gattling cannon, which is  |
| what kills it, how far it shoots.     | built to kill aircraft, and all four died.          |
| How to use buildings. One paragraph   | It never garrisoned anything in either match, with  |
| says garrisons exist.                 | fourteen empty houses on the enemy's road.          |
| Where the enemy is and where it comes | It knew the enemy base only because I told it the   |
| from: start places, roads, flanks.    | place. It never scouted and never watched a side.   |
| What was lost. No word on deaths.     | It kept attacking while the army shrank from 16 to  |
|                                       | 7, then asked me "retreat or press on?"             |
| Formation and focus: who stands in    | Rangers, Missile Defenders and Humvees arrived      |
| front, what to shoot first.           | strung out by speed, each shooting what was nearest.|
| When to stop: a rule for retreat.     | None until I gave one.                              |
| The `role` field of an object is used | It copied the use from the script, so no harm yet.  |
| by the default script and is not in   |                                                     |
| the list of fields it is given.       |                                                     |
| A library. Every script is written    | Each answer rewrote the same 80 lines with one      |
| whole, from nothing, in six seconds.  | change, and nothing it learned became reusable.     |

What it did well, with this little: it carried out every plain instruction within one report,
it repeated plans back correctly, it asked for units when it had none, it noticed when money
was stuck, and its `TELL` lines were true.

## 5. What I would give it instead

Not written yet: this is the list to mark up.

1. **A library of functions that are already in the game when its script starts**, so that its
   own script is twenty lines of decisions and not ninety lines of plumbing: groups (make,
   fill, count, centre, "is it gathered"), move a group as one body at the speed of its slowest,
   focus fire, retreat when under a share of its strength, garrison the houses on a road and
   empty them, scout with one fast unit and remember what it saw.
2. **Three or four whole scripts to start from**, written on that library: hold the base with
   garrisons; gather then attack as one; harass with fast units; fall back and rebuild.
3. **A page on the units of its faction and the enemy's**: what each is good against, its
   range, its speed, what it must never be sent at.
4. **A report that says what changed**: units lost and killed since the last one, enemies by
   type and direction, the last place each enemy group was seen, the health of the army as one
   number.
5. **A page of doctrine** in Pangi's words: attack in groups, watch the flanks, use the
   buildings.
