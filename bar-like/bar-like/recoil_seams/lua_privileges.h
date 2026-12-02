#ifndef RECOIL_SEAM_LUA_PRIVILEGES_H
#define RECOIL_SEAM_LUA_PRIVILEGES_H

/**
 * @file lua_privileges.h
 * This header stands for the one of that name of RecoilEngine's own Lua. Recoil's Lua can load
 * a chunk as privileged or not, and Lua 5.4 knows no such difference, so both functions below
 * load the chunk as any other and the privilege is dropped. 30-11-2026
 */

#include "minilua.h"

/** luaL_loadbuffer_privileged loads a chunk from memory, as luaL_loadbuffer. 30-11-2026 */
static inline int luaL_loadbuffer_privileged(lua_State *L, const char *buff, size_t sz,
        const char *name, bool)
{
    return luaL_loadbuffer(L, buff, sz, name);
}

/** lua_load_privileged loads a chunk from a reader, as lua_load. 30-11-2026 */
static inline int lua_load_privileged(lua_State *L, lua_Reader reader, void *dt,
        const char *chunkname)
{
    return lua_load(L, reader, dt, chunkname, NULL);
}

#endif
