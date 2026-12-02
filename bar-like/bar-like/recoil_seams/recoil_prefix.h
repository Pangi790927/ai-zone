#ifndef RECOIL_PREFIX_H
#define RECOIL_PREFIX_H

/**
 * @file recoil_prefix.h
 * This header is read ahead of every source file of RecoilEngine's own code when bar-like
 * builds it. It brings the composer and the Lua of bar-like, and it makes the headers of
 * Recoil's own Lua 5.1 empty, so that Recoil's code meets our Lua 5.4 wherever it asks for Lua.
 * 01-12-2026
 */

/* The composer, up to the one type that Recoil's objects carry. The types of the game of
bar-like come after it in our own source files, so both sides agree on the ids of the types
they share, and a change to the game's types does not reach Recoil's files. 01-12-2026 */
#include "vulkan_compat.h"
#include "bar_like_composer_base.h"

/* These are the guards of the headers of Recoil's Lua: lua.h, lualib.h, lauxlib.h and
luaconf.h. With them set, a file that includes one of those headers reads nothing, and what it
needs was already declared by the Lua of utils above. 30-11-2026 */
#define lua_h
#define lualib_h
#define lauxlib_h
#define lconfig_h

#include "lua51_api.h"

/* The same for Recoil's header of privileged loading, which ours answers. 30-11-2026 */
#define lua_privileges_h
#include "lua_privileges.h"

/* Recoil keeps a file of settings for sol2, the library its second interface system binds Lua
with, and that file states that Lua is 5.1. Its guard is set so that the file reads as empty,
and its other settings are repeated here. 30-11-2026 */
#define SOL_SINGLE_CONFIG_HPP
#define SOL_USING_CXX_LUA 1
#define SOL_ALL_SAFETIES_ON 1
#define SOL_NO_CHECK_NUMBER_PRECISION 1

#endif
