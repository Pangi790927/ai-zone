/* bar-like: this file takes the place of rts/System/creg/SerializeLuaState.cpp of RecoilEngine,
 * see recoil/README.md. It is not a copy. Recoil's file writes a whole Lua state into a saved
 * game by reading the private structures of Lua 5.1, which the Lua 5.4 of bar-like does not
 * have. Saving is to be done in bar-like's own way later, so the functions below keep their
 * names and do nothing, and the two that would save say so in the log. 30-11-2026 */

#include "System/creg/SerializeLuaState.h"

#include "System/Log/ILog.h"

namespace creg {

void SerializeLuaState(creg::ISerializer*, lua_State**)
{
	LOG_L(L_ERROR, "[creg::%s] bar-like does not save or load a Lua state yet", __func__);
}

void SerializeLuaThread(creg::ISerializer*, lua_State**)
{
	LOG_L(L_ERROR, "[creg::%s] bar-like does not save or load a Lua thread yet", __func__);
}

/* Recoil keeps the names of the C functions it gave to Lua, to find them again when a saved
 * state is loaded. Nothing is loaded here, so nothing is kept. */
void RegisterCFunction(const char*, lua_CFunction) {}
void AutoRegisterCFunctions(const std::string&, lua_State*) {}
void UnregisterAllCFunctions() {}
void CopyLuaContext(lua_State*) {}

}
