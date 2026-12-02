#ifndef RECOIL_SEAM_LUA51_AUXLIB_H
#define RECOIL_SEAM_LUA51_AUXLIB_H

/**
 * @file lua51_auxlib.h
 * This header gives the four names of the auxiliary library of Lua 5.1 that luasocket, the
 * library for network sockets that RecoilEngine bundles, is written with and that Lua 5.4
 * dropped. With it luasocket compiles from Recoil's clone, unchanged, against the Lua of
 * bar-like. The makefile reads it ahead of each file of luasocket. 30-11-2026
 */

#include "minilua.h"

/* The record of one function to register, and two names that only changed. 30-11-2026 */
typedef luaL_Reg luaL_reg;
#define luaL_putchar(B, c)              luaL_addchar((B), (c))
#define luaL_typerror(L, narg, tname)   luaL_typeerror((L), (narg), (tname))

/**
 * luaI_openlib is the function of that name of Lua 5.1: it registers a list of functions in a
 * table and leaves the table on the stack. With a name, the table is the library of that name,
 * which is made, set as a global and marked as loaded when it is not there yet. Without a name,
 * the table is the one below the upvalues on the stack. 30-11-2026
 *
 * @param L        The state.
 * @param libname  The name of the library, or NULL.
 * @param funcs    The functions, ended by a record without a name.
 * @param nup      How many values on top of the stack every function captures; they are popped.
 */
static inline void luaI_openlib(lua_State *L, const char *libname, const luaL_Reg *funcs,
        int nup)
{
    if (libname != NULL) {
        luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
        if (lua_getfield(L, -1, libname) != LUA_TTABLE) {
            lua_settop(L, -2);
            lua_createtable(L, 0, 0);
            lua_pushvalue(L, -1);
            lua_setfield(L, -3, libname);
            lua_pushvalue(L, -1);
            lua_setglobal(L, libname);
        }
        lua_remove(L, -2);
        lua_insert(L, -(nup + 1));
    }
    luaL_setfuncs(L, funcs, nup);
}
#define luaL_openlib luaI_openlib

#endif
