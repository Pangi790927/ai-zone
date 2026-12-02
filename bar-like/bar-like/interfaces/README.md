interfaces
==========

This directory holds the interfaces that objects of different features share. The whole project
knows them, and features communicate with each other through them. An interface may or may not be
reachable from Lua.

| File       | What it declares                                                             |
|------------|------------------------------------------------------------------------------|
| `ground.h` | `ground_t` is what the rest of the game asks about the ground. A map derives |
|            | from it, and nothing else learns which map answers.                          |
