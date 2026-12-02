recoil seams
============

This directory holds what bar-like puts between RecoilEngine's own build and Recoil's code, so that
Recoil's code is built on the Lua and the composer of bar-like without being copied. These files are
ours and follow the rules of this repository.

| File                       | What it does                                                       |
|----------------------------|--------------------------------------------------------------------|
| `cxx_launcher.sh`          | Recoil's build calls this script in front of the compiler. For a   |
|                            | file of Recoil's own code it reads `recoil_prefix.h` ahead of the  |
|                            | file, puts our directories first among the ones searched for       |
|                            | headers, and compiles the changed copy when `../recoil` holds one. |
|                            | It also takes out the switch with which Recoil's build without a   |
|                            | window turns sound off. A file of a library that Recoil bundles is |
|                            | compiled exactly as Recoil asked.                                  |
| `recoil_prefix.h`          | It is read ahead of every source file of Recoil's own code. It     |
|                            | brings the composer and the Lua 5.4 of bar-like, and it makes the  |
|                            | headers of Recoil's own Lua 5.1 read as empty.                     |
| `lua51_api.h`              | It gives the parts of the C interface of Lua 5.1 that Lua 5.4      |
|                            | removed or renamed, and the functions Recoil added to its own Lua, |
|                            | written on top of Lua 5.4. Two of Recoil's additions are accepted  |
|                            | and dropped: the hash kept beside a string, and the replacement of |
|                            | the functions through which scripts reach files.                   |
| `lua_privileges.h`         | It stands for Recoil's header of that name. Recoil's Lua can load  |
|                            | a chunk as privileged; Lua 5.4 knows no such difference, and the   |
|                            | privilege is dropped.                                              |
| `lua51_auxlib.h`           | It gives the four names of the auxiliary library of Lua 5.1 that   |
|                            | luasocket, the library for network sockets that Recoil bundles, is |
|                            | written with. The makefile reads it ahead of each file of          |
|                            | luasocket.                                                         |
| `check_no_window.sh`       | It fails the link of the program on the OpenGL layer when that     |
|                            | program could reach a window through SDL or an OpenGL driver.      |
| `check_built.sh`           | It tells whether Recoil's build made everything the program of     |
|                            | bar-like is linked with, down to the object files that each        |
|                            | library of Recoil's build is made of. The makefile runs it after   |
|                            | Recoil's build, whose own last step, the linking of Recoil's own   |
|                            | program, always fails for want of a Lua.                           |
| `bar_like_map.h`           | It declares the two functions through which the copy of Recoil's   |
|                            | `ReadMap.cpp` reaches the map of bar-like; they are written in     |
|                            | `../src/recoil/`.                                                  |
| `drop_stale.sh`            | It removes the object files that were compiled before a copy in    |
|                            | `../recoil` was added or edited, from Recoil's build and from the  |
|                            | object files of ours that read Recoil's headers. No build learns   |
|                            | of a new copy by itself, so the makefile runs this ahead of        |
|                            | Recoil's build.                                                    |
| `built_from_originals.sh`, | They print the object files that were compiled from Recoil's       |
| `built_from_originals.awk` | original of a file that `../recoil` holds a copy of, read from the |
|                            | lists of files that the compiler writes beside the object files.   |
|                            | `drop_stale.sh` and `check_copies.sh` both ask them.               |
| `check_copies.sh`          | It fails the link of a program with Recoil in it when one of its   |
|                            | object files was compiled from Recoil's original of a file that    |
|                            | `../recoil` holds a copy of. A file in the clone that names a      |
|                            | header beside it without a directory is given the header in the    |
|                            | clone, and the copy of that header is then safe only when that     |
|                            | file is copied too.                                                |
| `link_args.sh`,            | They print the object files and the libraries of Recoil's build    |
| `link_args.awk`            | that the program of bar-like is linked with: everything Recoil's   |
|                            | own engine without a window would link, without Recoil's main, its |
|                            | Lua 5.1 and its socket library for Lua, and with Recoil's real     |
|                            | sound library in the place of the silent one. For the windowed     |
|                            | flavour they also leave out Recoil's OpenGL loader and its         |
|                            | stand-in for SDL, which the OpenGL layer takes the place of.       |
