interfaces
==========

This directory holds the interfaces that objects of different features share. The whole project
knows them, and features communicate with each other through them. An interface may or may not be
reachable from Lua.

| File       | What it declares                                                               |
|------------|--------------------------------------------------------------------------------|
| `ground.h` | `ground_t` is what the rest of bar-like asks about the ground: the height at a |
|            | place, a square piece of the ground as samples to draw, and a block of exact   |
|            | heights for the simulation. A map derives from it and answers the height; the  |
|            | two other questions are answered from the height until the map answers them    |
|            | itself. Nothing else learns which map answers. `ground_line_meets` answers     |
|            | where a straight line first goes under a ground.                               |
