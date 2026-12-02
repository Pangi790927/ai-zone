#ifndef RECOIL_SEAM_LUA51_API_H
#define RECOIL_SEAM_LUA51_API_H

/**
 * @file lua51_api.h
 * This header gives the code bridged from RecoilEngine the parts of the C interface of Lua 5.1
 * that Lua 5.4 removed or renamed, written on top of the interface of Lua 5.4. Recoil's code
 * then compiles against the Lua of bar-like without being changed. 30-11-2026
 */

#include <cstdio>

#include "minilua.h"

/* The names below only changed between the two versions. 30-11-2026 */
#define lua_objlen(L, idx)          lua_rawlen((L), (idx))
#define lua_strlen(L, idx)          lua_rawlen((L), (idx))
#define lua_open()                  luaL_newstate()
#define lua_equal(L, a, b)          lua_compare((L), (a), (b), LUA_OPEQ)
#define lua_lessthan(L, a, b)       lua_compare((L), (a), (b), LUA_OPLT)
#define luaL_checkint(L, n)         ((int)luaL_checkinteger((L), (n)))
#define luaL_checklong(L, n)        ((long)luaL_checkinteger((L), (n)))

/* In Lua 5.4 lua_tointeger and lua_tonumber are macros, and Recoil's code passes them around
as functions. The two below are functions with the same answers, under the same names.
30-11-2026 */

/** bl51_tointeger answers the value at idx as a whole number, as lua_tointeger. 30-11-2026 */
static inline lua_Integer bl51_tointeger(lua_State *L, int idx) {
    return lua_tointegerx(L, idx, NULL);
}

/** bl51_tonumber answers the value at idx as a number, as lua_tonumber. 30-11-2026 */
static inline lua_Number bl51_tonumber(lua_State *L, int idx) {
    return lua_tonumberx(L, idx, NULL);
}
#undef lua_tointeger
#undef lua_tonumber
#define lua_tointeger bl51_tointeger
#define lua_tonumber bl51_tonumber

/* Recoil's Lua takes a lock of the engine around its own work, and Recoil's code takes the
same lock by these two names when it must keep a Lua state to itself. The Lua of utils takes no
lock of its own, so here the names only take and give back the engine's lock, which Recoil's
LuaUser.h declares. 30-11-2026 */
#define lua_lock(L)   LuaMutexLock(L)
#define lua_unlock(L) LuaMutexUnlock(L)

/* Recoil's Lua has a luaL_checknumber that skips a check Recoil added to its own. Lua 5.4 has
only the plain one. 30-11-2026 */
#define luaL_checknumber_noassert(L, n) luaL_checknumber((L), (n))

/**
 * bl51_toboolean is lua_toboolean with the answer as a bool, which is how Recoil's own Lua
 * declares it and what Recoil's code passes around as a function. 30-11-2026
 */
static inline bool bl51_toboolean(lua_State *L, int idx) {
    return (lua_toboolean)(L, idx) != 0;
}
#define lua_toboolean bl51_toboolean

/* Recoil's Lua keeps the hash of a string beside it, so that a string known when the program
is compiled is not hashed again at every use. Lua 5.4 offers no way to hand a hash in, so the
hash is ignored and the string is pushed as any other. 30-11-2026 */
typedef unsigned int lua_Hash;

/** lua_calchash answers the hash of a string, which nothing reads; see above. 30-11-2026 */
static inline lua_Hash lua_calchash(const char *, size_t) {
    return 0;
}

/** lua_pushhstring pushes a string whose hash was worked out before; see above. 30-11-2026 */
static inline void lua_pushhstring(lua_State *L, lua_Hash, const char *s, size_t len) {
    lua_pushlstring(L, s, len);
}

/* Recoil's Lua lets the engine replace the functions through which the io and os libraries
reach files and other programs, and the engine uses that to keep scripts inside the game's own
directories. Lua 5.4 has no such places, so the functions below accept the replacements and
drop them: scripts are NOT kept inside the game's directories yet. 30-11-2026 */
typedef FILE *(*lua_Func_fopen)(lua_State *L, const char *path, const char *mode);
typedef FILE *(*lua_Func_popen)(lua_State *L, const char *command, const char *type);
typedef int (*lua_Func_pclose)(lua_State *L, FILE *stream);
typedef int (*lua_Func_system)(lua_State *L, const char *command);
typedef int (*lua_Func_remove)(lua_State *L, const char *pathname);
typedef int (*lua_Func_rename)(lua_State *L, const char *oldpath, const char *newpath);
static inline void lua_set_fopen(lua_State *, lua_Func_fopen) {}
static inline void lua_set_popen(lua_State *, lua_Func_popen, lua_Func_pclose) {}
static inline void lua_set_system(lua_State *, lua_Func_system) {}
static inline void lua_set_remove(lua_State *, lua_Func_remove) {}
static inline void lua_set_rename(lua_State *, lua_Func_rename) {}

/**
 * LUA_GLOBALSINDEX is, in Lua 5.1, the place of the table of globals among the indices that
 * every function of the interface accepts. Lua 5.4 has no such place, so this value is one that
 * no real index takes, and the functions below, which stand in for the ones Recoil gives it
 * to, recognise it. 30-11-2026
 */
#define LUA_GLOBALSINDEX (LUA_REGISTRYINDEX - 100000)

/**
 * bl51_rawset is lua_rawset that also takes LUA_GLOBALSINDEX: it stores the value on top of the
 * stack under the key below it, in the table at idx, and pops both. 30-11-2026
 */
static inline void bl51_rawset(lua_State *L, int idx) {
    if (idx != LUA_GLOBALSINDEX)
        return lua_rawset(L, idx);
    lua_pushglobaltable(L);
    lua_insert(L, -3);
    lua_rawset(L, -3);
    lua_settop(L, -2);
}

/** bl51_settable is lua_settable that also takes LUA_GLOBALSINDEX. 30-11-2026 */
static inline void bl51_settable(lua_State *L, int idx) {
    if (idx != LUA_GLOBALSINDEX)
        return lua_settable(L, idx);
    lua_pushglobaltable(L);
    lua_insert(L, -3);
    lua_settable(L, -3);
    lua_settop(L, -2);
}

/**
 * bl51_gettable is lua_gettable that also takes LUA_GLOBALSINDEX: it replaces the key on top of
 * the stack by the value the table at idx holds under it. 30-11-2026
 *
 * @return The type of the value, as lua_gettable answers it.
 */
static inline int bl51_gettable(lua_State *L, int idx) {
    if (idx != LUA_GLOBALSINDEX)
        return lua_gettable(L, idx);
    lua_pushglobaltable(L);
    lua_insert(L, -2);
    int type = lua_gettable(L, -2);
    lua_remove(L, -2);
    return type;
}

/** bl51_rawget is lua_rawget that also takes LUA_GLOBALSINDEX. 30-11-2026 */
static inline int bl51_rawget(lua_State *L, int idx) {
    if (idx != LUA_GLOBALSINDEX)
        return lua_rawget(L, idx);
    lua_pushglobaltable(L);
    lua_insert(L, -2);
    int type = lua_rawget(L, -2);
    lua_remove(L, -2);
    return type;
}

/** bl51_pushvalue is lua_pushvalue that also takes LUA_GLOBALSINDEX. 30-11-2026 */
static inline void bl51_pushvalue(lua_State *L, int idx) {
    if (idx != LUA_GLOBALSINDEX)
        return lua_pushvalue(L, idx);
    lua_pushglobaltable(L);
}

/** bl51_getfield is lua_getfield that also takes LUA_GLOBALSINDEX. 30-11-2026 */
static inline int bl51_getfield(lua_State *L, int idx, const char *key) {
    if (idx != LUA_GLOBALSINDEX)
        return lua_getfield(L, idx, key);
    return lua_getglobal(L, key);
}

/** bl51_setfield is lua_setfield that also takes LUA_GLOBALSINDEX. 30-11-2026 */
static inline void bl51_setfield(lua_State *L, int idx, const char *key) {
    if (idx != LUA_GLOBALSINDEX)
        return lua_setfield(L, idx, key);
    lua_setglobal(L, key);
}

#define lua_rawset(L, idx)          bl51_rawset((L), (idx))
#define lua_settable(L, idx)        bl51_settable((L), (idx))
#define lua_gettable(L, idx)        bl51_gettable((L), (idx))
#define lua_rawget(L, idx)          bl51_rawget((L), (idx))
#define lua_pushvalue(L, idx)       bl51_pushvalue((L), (idx))
#define lua_getfield(L, idx, key)   bl51_getfield((L), (idx), (key))
#define lua_setfield(L, idx, key)   bl51_setfield((L), (idx), (key))

/**
 * bl51_env_slot answers which captured variable of the function at idx is its table of
 * globals, or 0 when the function names no global and so has none. 30-11-2026
 */
static inline int bl51_env_slot(lua_State *L, int idx) {
    for (int i = 1;; i++) {
        const char *name = lua_getupvalue(L, idx, i);
        if (!name)
            return 0;
        lua_settop(L, -2);
        if (name[0] == '_' && name[1] == 'E' && name[2] == 'N' && name[3] == 'V' && !name[4])
            return i;
    }
}

/**
 * lua_setfenv is the function of that name of Lua 5.1: it pops a table from the stack and makes
 * it the table of globals of the function at idx. 30-11-2026
 *
 * @return 1 when the table was set, and 0 when the value at idx is not a function that looks
 *         its globals up anywhere, in which case the table is only popped.
 */
static inline int lua_setfenv(lua_State *L, int idx) {
    idx = lua_absindex(L, idx);
    int slot = lua_isfunction(L, idx) ? bl51_env_slot(L, idx) : 0;
    if (slot == 0) {
        lua_settop(L, -2);
        return 0;
    }
    lua_setupvalue(L, idx, slot);
    return 1;
}

/**
 * lua_getfenv is the function of that name of Lua 5.1: it pushes the table of globals of the
 * function at idx, or the table of all globals when the function has none of its own.
 * 30-11-2026
 */
static inline void lua_getfenv(lua_State *L, int idx) {
    idx = lua_absindex(L, idx);
    int slot = lua_isfunction(L, idx) ? bl51_env_slot(L, idx) : 0;
    if (slot == 0)
        lua_pushglobaltable(L);
    else
        lua_getupvalue(L, idx, slot);
}

/**
 * luaL_findtable is the function of that name of Lua 5.1, for the one use Recoil makes of it:
 * it pushes the table that the table at idx holds under a name, making it first when it is not
 * there. 30-11-2026
 *
 * @return NULL, as Lua 5.1 answers when nothing was in the way.
 */
static inline const char *luaL_findtable(lua_State *L, int idx, const char *name, int) {
    luaL_getsubtable(L, idx, name);
    return NULL;
}

/**
 * bl51_inside_lua answers whether the code that asks runs inside a function that Lua called,
 * where an error can be raised, and not from the program around Lua. It stands in for the
 * question Recoil asks of Lua 5.1's own state, `L->errorJmp`. 30-11-2026
 */
static inline bool bl51_inside_lua(lua_State *L) {
    lua_Debug ar;
    return lua_getstack(L, 0, &ar) != 0;
}

#endif
