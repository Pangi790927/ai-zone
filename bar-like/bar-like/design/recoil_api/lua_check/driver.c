/**
 * @file driver.c
 * This program is a bare Lua interpreter for measurements. It is built against stock Lua 5.1
 * (with LUA51 defined) or against the unmodified minilua.h of utils, which is Lua 5.4. It runs
 * the script named by its first argument, gives it the arguments as the table `arg`, and adds
 * the few file system functions that BAR's tests ask of the `lfs` module. 30-11-2026
 */
#ifdef LUA51
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#else
#define LUA_IMPL
#include "minilua.h"
#endif
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>

/** mode_of answers "directory", "file" or "other" for a path, or NULL when nothing is
 * there. 30-11-2026 */
static const char *mode_of(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) return NULL;
    return S_ISDIR(st.st_mode) ? "directory" : S_ISREG(st.st_mode) ? "file" : "other";
}

/** lfs_attributes is `lfs.attributes(path [, name])`: it answers the mode, the size and the
 * time of the last change of a path, as a table or as the one value named. 30-11-2026 */
static int lfs_attributes(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
    const char *mode = mode_of(path);
    struct stat st;
    if (!mode) {
        lua_pushnil(L);
        lua_pushfstring(L, "cannot obtain information from '%s'", path);
        return 2;
    }
    stat(path, &st);
    if (lua_isstring(L, 2)) {
        const char *want = lua_tostring(L, 2);
        if (!strcmp(want, "mode")) lua_pushstring(L, mode);
        else if (!strcmp(want, "size")) lua_pushnumber(L, (lua_Number)st.st_size);
        else if (!strcmp(want, "modification")) lua_pushnumber(L, (lua_Number)st.st_mtime);
        else lua_pushnil(L);
        return 1;
    }
    lua_newtable(L);
    lua_pushstring(L, mode); lua_setfield(L, -2, "mode");
    lua_pushnumber(L, (lua_Number)st.st_size); lua_setfield(L, -2, "size");
    lua_pushnumber(L, (lua_Number)st.st_mtime); lua_setfield(L, -2, "modification");
    return 1;
}

/** dir_next answers the next name of the listing that lfs_dir started. 30-11-2026 */
static int dir_next(lua_State *L) {
    int i = (int)lua_tonumber(L, lua_upvalueindex(2)) + 1;
    lua_pushnumber(L, i); lua_replace(L, lua_upvalueindex(2));
    lua_rawgeti(L, lua_upvalueindex(1), i);
    return 1;
}

/** lfs_dir is `lfs.dir(path)`: it answers an iterator over the names in a directory.
 * 30-11-2026 */
static int lfs_dir(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
    DIR *d = opendir(path);
    struct dirent *e;
    int n = 0;
    if (!d) return luaL_error(L, "cannot open %s", path);
    lua_newtable(L);
    while ((e = readdir(d))) { lua_pushstring(L, e->d_name); lua_rawseti(L, -2, ++n); }
    closedir(d);
    lua_pushnumber(L, 0);
    lua_pushcclosure(L, dir_next, 2);
    return 1;
}

/** lfs_currentdir is `lfs.currentdir()`: it answers the directory the program runs in.
 * 30-11-2026 */
static int lfs_currentdir(lua_State *L) {
    char buf[4096];
    lua_pushstring(L, getcwd(buf, sizeof buf));
    return 1;
}

/** main runs the script named by the first argument and answers 1 when the script fails.
 * 30-11-2026 */
int main(int argc, char **argv) {
    int i;
    lua_State *L = luaL_newstate();
    luaL_openlibs(L);
    lua_getglobal(L, "package"); lua_getfield(L, -1, "loaded");
    lua_newtable(L);
    lua_pushcfunction(L, lfs_attributes); lua_setfield(L, -2, "attributes");
    lua_pushcfunction(L, lfs_dir); lua_setfield(L, -2, "dir");
    lua_pushcfunction(L, lfs_currentdir); lua_setfield(L, -2, "currentdir");
    lua_setfield(L, -2, "lfs");
    lua_pop(L, 2);
    lua_newtable(L);
    for (i = 1; i < argc; i++) { lua_pushstring(L, argv[i]); lua_rawseti(L, -2, i - 1); }
    lua_setglobal(L, "arg");
    if (luaL_dofile(L, argv[1])) { fprintf(stderr, "%s\n", lua_tostring(L, -1)); return 1; }
    return 0;
}
