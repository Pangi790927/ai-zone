"""
@file api_scan.py
This script lists every documented Lua function of RecoilEngine with the engine file it comes
from, the section the engine's own comments put it in, and how many times the game code of
Beyond All Reason names it. Both projects are read from their clones beside bar-like. 29-11-2026

Run it as `python3 api_scan.py` for one line per section, or as `python3 api_scan.py --tsv` for
one line per function (file, section, name, count), separated by tabs.
"""

import collections
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CLONES = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
ENGINE_LUA = os.path.join(CLONES, "RecoilEngine", "rts", "Lua")
GAME = os.path.join(CLONES, "Beyond-All-Reason")

# The engine files whose documentation comments describe functions that Lua can call. 29-11-2026
ENGINE_FILES = [
    "LuaSyncedRead", "LuaSyncedCtrl", "LuaUnsyncedRead", "LuaUnsyncedCtrl", "LuaSyncedMoveCtrl",
    "LuaPathFinder", "LuaMetalMap", "LuaOpenGL", "LuaShaders", "LuaFBOs", "LuaRBOs", "LuaVBO",
    "LuaVBOImpl", "LuaVAO", "LuaVAOImpl", "LuaFonts", "LuaTextures", "LuaVFS", "LuaUnitScript",
    "LuaHandleSynced", "LuaHandle", "LuaUI", "LuaInterCall", "LuaRulesParams",
]

# The folders of the game that hold no game code: the clone's own tools and documentation, and
# the definitions of units and weapons, which are data. 29-11-2026
SKIPPED_ANYWHERE = {".git", "recoil-lua-library", "types", "spec", "tools", "doc"}
SKIPPED_AT_TOP = {"units", "weapons", "features", "language", "unitbasedefs"}

# The tables through which the game's Lua reaches the engine. 29-11-2026
TABLES = ("SpringSynced", "SpringUnsynced", "SpringShared", "Spring", "gl", "VFS", "Script")
NAME_USE = re.compile(r"\b(%s)\.([A-Za-z_][A-Za-z0-9_]*)" % "|".join(TABLES))


def game_lua_files():
    """Yields the path of every Lua file of the game's code. 29-11-2026"""
    for folder, subfolders, names in os.walk(GAME):
        subfolders[:] = [s for s in subfolders if s not in SKIPPED_ANYWHERE]
        if os.path.relpath(folder, GAME).split(os.sep)[0] in SKIPPED_AT_TOP:
            continue
        for name in names:
            if name.endswith(".lua"):
                yield os.path.join(folder, name)


def count_uses():
    """Returns how many times the game's code names each function, as `Table.Name` -> count.
    The three split Spring tables count as `Spring`. 29-11-2026"""
    uses = collections.Counter()
    for path in game_lua_files():
        with open(path, errors="replace") as source:
            for table, name in NAME_USE.findall(source.read()):
                table = "Spring" if table.startswith("Spring") else table
                uses[table + "." + name] += 1
    return uses


def documented_functions(uses):
    """Returns one (file, section, name, count) row for each function the engine documents, in
    the order the engine's files give them. 29-11-2026"""
    rows, seen = [], set()
    for engine_file in ENGINE_FILES:
        path = os.path.join(ENGINE_LUA, engine_file + ".cpp")
        if not os.path.exists(path):
            continue
        section = "-"
        with open(path, errors="replace") as source:
            for line in source:
                found = re.search(r"@section\s+(\S+)", line)
                if found:
                    section = found.group(1)
                found = re.search(r"@function\s+([A-Za-z_.:]+)", line)
                if found and (engine_file, found.group(1)) not in seen:
                    seen.add((engine_file, found.group(1)))
                    rows.append((engine_file, section, found.group(1), uses[found.group(1)]))
    return rows


def print_sections(rows):
    """Prints, for each section, how many functions it has and how many the game uses.
    29-11-2026"""
    sections = collections.OrderedDict()
    for engine_file, section, _, count in rows:
        totals = sections.setdefault((engine_file, section), [0, 0])
        totals[0] += 1
        totals[1] += count > 0
    for (engine_file, section), (total, used) in sections.items():
        print("%-18s %-26s %3d functions, %3d used" % (engine_file, section, total, used))
    print("total %d functions, %d used" % (len(rows), sum(1 for row in rows if row[3] > 0)))


def main():
    rows = documented_functions(count_uses())
    if "--tsv" in sys.argv:
        for row in rows:
            print("\t".join(str(cell) for cell in row))
    else:
        print_sections(rows)


if __name__ == "__main__":
    main()
