/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

/* bar-like: this is a changed copy of rts/lib/lua/include/LuaInclude.h of RecoilEngine, see
 * recoil/README.md. It is changed to sit on Lua 5.4: Lua's private state is no longer read. */

#ifndef SPRING_LUA_INCLUDE
#define SPRING_LUA_INCLUDE

#include <string>
#include <cstring> // strlen
#include <cassert>

#include "LuaUser.h"
#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"
#include "lua51_api.h" // bar-like: the 5.1 interface on Lua 5.4, in place of lstate.h
#include "lib/streflop/streflop_cond.h"
#include "System/Log/ILog.h"
#include "System/BranchPrediction.h"



///////////////////////////////////////////////////////////////////////////
// bar-like: numbers in Recoil's types
//
// Recoil's own Lua counts in floats and ints, and Recoil's code relies on those types where it
// mixes a number from Lua with one of its own, as in std::clamp(lua_tonumber(L, 1), 0.0f, 1.0f).
// Lua 5.4 counts in doubles and 64-bit integers. The functions below ask Lua 5.4 and answer in
// Recoil's types, and the names Recoil's code uses are pointed at them.
//

static inline float bl51r_tonumber(lua_State* L, int idx) { return (float)lua_tonumberx(L, idx, NULL); }
// a fraction is cut toward zero, as the cast in Recoil's own luaconf.h does
static inline int bl51r_tointeger(lua_State* L, int idx) { return (int)lua_tonumberx(L, idx, NULL); }
static inline float bl51r_checknumber(lua_State* L, int idx) { return (float)(luaL_checknumber)(L, idx); }
static inline int bl51r_checkinteger(lua_State* L, int idx) { return (int)(luaL_checknumber)(L, idx); }
static inline float bl51r_optnumber(lua_State* L, int idx, float def) { return (float)(luaL_optnumber)(L, idx, def); }
static inline int bl51r_optinteger(lua_State* L, int idx, int def) { return (int)(luaL_optnumber)(L, idx, def); }
// the form without Recoil's check keeps Lua's own type: its one user, LuaMathExtra.cpp, declares its numbers as lua_Number
static inline lua_Number bl51r_checknumber_lua(lua_State* L, int idx) { return (luaL_checknumber)(L, idx); }
#undef luaL_checknumber_noassert
#define luaL_checknumber_noassert(L, n) bl51r_checknumber_lua((L), (n))

// Recoil hands every number to Lua as a fraction, ids and counts too. Lua 5.1 writes a fraction
// with a whole value without a decimal point, so a script that joins an id into a text gets
// "unit123"; Lua 5.4 would write "unit123.0". A whole value is therefore handed over as a whole
// number, which Lua 5.4 writes as Lua 5.1 does.
static inline void bl51r_pushnumber(lua_State* L, lua_Number n) {
	if (n >= -9007199254740992.0 && n <= 9007199254740992.0) {
		const lua_Integer whole = (lua_Integer)n;
		if ((lua_Number)whole == n) {
			lua_pushinteger(L, whole);
			return;
		}
	}
	(lua_pushnumber)(L, n);
}
#define lua_pushnumber bl51r_pushnumber

#undef lua_tonumber
#undef lua_tointeger
#define lua_tonumber bl51r_tonumber
#define lua_tointeger bl51r_tointeger
#define luaL_checknumber bl51r_checknumber
#define luaL_checkinteger bl51r_checkinteger


///////////////////////////////////////////////////////////////////////////
// A few missing lua_to..., lua_check..., lua_opt...
//

static inline void lua_pushsstring(lua_State* L, const std::string& str)
{
	lua_pushlstring(L, str.data(), str.size());
}


static inline std::string luaL_tosstring(lua_State* L, int index)
{
	size_t len = 0;
	const char* s = lua_tolstring(L, index, &len);
	return std::string(s, len);
}


static inline std::string luaL_checksstring(lua_State* L, int index)
{
	size_t len = 0;
	const char* s = luaL_checklstring(L, index, &len);
	return std::string(s, len);
}


static inline std::string luaL_optsstring(lua_State* L, int index, const std::string& def)
{
	return luaL_opt(L, luaL_checksstring, index, def);
}


static inline bool lua_israwnumber(lua_State* L, int index)
{
	return (lua_type(L, index) == LUA_TNUMBER);
}

static inline bool lua_israwboolean(lua_State* L, int index)
{
	return (lua_type(L, index) == LUA_TBOOLEAN);
}

static inline bool lua_israwstring(lua_State* L, int index)
{
	return (lua_type(L, index) == LUA_TSTRING);
}


static inline int lua_checkgeti(lua_State* L, int idx, int n)
{
	lua_rawgeti(L, idx, n);
	if (lua_isnoneornil(L, -1)) {
		lua_pop(L, 1);
		return 0;
	}
	return 1;
}


static inline int lua_toint(lua_State* L, int idx)
{
	return (int)lua_tointeger(L, idx);
}


static inline float lua_tofloat(lua_State* L, int idx)
{
	const float n = lua_tonumber(L, idx);
#if defined(REPORT_LUANAN)
	// Note:
	// luaL_argerror must be called from inside of lua, else it calls exit()
	// so it can't be used in LuaParser::Get...() and similar
	if unlikely(math::isinf(n)) luaL_argerror(L, idx, "number expected, got +-Inf (check your code for div0)");
	if unlikely(math::isnan(n)) luaL_argerror(L, idx, "number expected, got +-NaN (check your code for div0)");
#endif
	return n;
}


static inline float luaL_checkfloat(lua_State* L, int idx)
{
	return (float)luaL_checknumber(L, idx);
}


static inline float luaL_optfloat(lua_State* L, int idx, float def)
{
	return (float)luaL_optnumber(L, idx, def);
}


static inline bool luaL_checkboolean(lua_State* L, int idx)
{
	luaL_checktype(L, idx, LUA_TBOOLEAN);
	return lua_toboolean(L, idx);
}


static inline bool luaL_optboolean(lua_State* L, int idx, bool def)
{
	return luaL_opt(L, luaL_checkboolean, idx, def);
}



///////////////////////////////////////////////////////////////////////////
// A few custom safety wrappers
//

#undef lua_pop
static inline void lua_pop(lua_State* L, const int args)
{
	assert(args > 0); // prevent lua_pop(L, -1) which is wrong, args is _count_ and not index (use lua_remove for that)
	lua_settop(L, -(args)-1); // from lua.h!
}


template<typename T>
static inline T luaL_SpringOpt(lua_State* L, int idx, const T def, T(*lua_optFoo)(lua_State*, int, const T), T(*lua_toFoo)(lua_State*, int), int typeFoo, const char* caller)
{
	if (bl51_inside_lua(L)) // bar-like: was L->errorJmp
		return (*lua_optFoo)(L, idx, def);

	T ret = (*lua_toFoo)(L, idx);
	if (ret || (lua_type(L, idx) == typeFoo))
		return ret;

	if (!lua_isnoneornil(L, idx))
		LOG_L(L_WARNING, "[%s] wrong type for return argument %d in \"%s::%s\" (%s expected, got %s)", __func__, lua_absindex(L, idx), spring_lua_get_handle_name(L), caller, lua_typename(L, typeFoo), luaL_typename(L, idx));

	return def;
}


static inline std::string luaL_SpringOptString(lua_State* L, int idx, const std::string& def, std::string(*lua_optFoo)(lua_State*, int, const std::string&), std::string(*lua_toFoo)(lua_State*, int), int typeFoo, const char* caller)
{
	if (bl51_inside_lua(L)) // bar-like: was L->errorJmp
		return (*lua_optFoo)(L, idx, def);

	std::string ret = (*lua_toFoo)(L, idx);
	if (!ret.empty() || (lua_type(L, idx) == typeFoo))
		return ret;

	if (!lua_isnoneornil(L, idx))
		LOG_L(L_WARNING, "[%s(def=%s)] wrong type for return argument %d in \"%s::%s\" (%s expected, got %s)", __func__, def.c_str(), lua_absindex(L, idx), spring_lua_get_handle_name(L), caller, lua_typename(L, typeFoo), luaL_typename(L, idx));

	return def;
}


static inline const char* luaL_SpringOptCString(lua_State* L, int idx, const char* def, size_t* len, const char*(*lua_optFoo)(lua_State*, int, const char*, size_t*), const char*(*lua_toFoo)(lua_State*, int, size_t*), int typeFoo, const char* caller)
{
	if (bl51_inside_lua(L)) // bar-like: was L->errorJmp
		return (*lua_optFoo)(L, idx, def, len);

	const char* ret = (*lua_toFoo)(L, idx, len);
	if (ret || (lua_type(L, idx) == typeFoo))
		return ret;

	if (!lua_isnoneornil(L, idx))
		LOG_L(L_WARNING, "[%s(def=%s)] wrong type for return argument %d in \"%s::%s\" (%s expected, got %s)", __func__, def, lua_absindex(L, idx), spring_lua_get_handle_name(L), caller, lua_typename(L, typeFoo), luaL_typename(L, idx));

	if (len != nullptr)
		*len = strlen(def);

	return def;
}


#define luaL_optboolean(L,idx,def)     (luaL_SpringOpt<bool>(L,idx,def,::luaL_optboolean,lua_toboolean,LUA_TBOOLEAN,__FUNCTION__))
// bar-like: was luaL_SpringOpt<lua_Number>; in Lua 5.4 lua_Number is a double, and the two functions passed here work in floats
#define luaL_optfloat(L,idx,def)       ((float)luaL_SpringOpt<float>(L,idx,def,::luaL_optfloat,lua_tofloat,LUA_TNUMBER,__FUNCTION__))
// bar-like: the three below were luaL_SpringOpt<lua_Integer> and <lua_Number> over Lua's own functions; they are in Recoil's types now
#define luaL_optinteger(L,idx,def)     (luaL_SpringOpt<int>(L,idx,def,bl51r_optinteger,lua_tointeger,LUA_TNUMBER,__FUNCTION__))
#define luaL_optlstring(L,idx,def,len) (luaL_SpringOptCString(L,idx,def,len,::luaL_optlstring,lua_tolstring,LUA_TSTRING,__FUNCTION__))
#define luaL_optnumber(L,idx,def)      (luaL_SpringOpt<float>(L,idx,def,bl51r_optnumber,lua_tonumber,LUA_TNUMBER,__FUNCTION__))

#define luaL_optsstring(L,idx,def)     (luaL_SpringOptString(L,idx,def,::luaL_optsstring,luaL_tosstring,LUA_TSTRING,__FUNCTION__))

// bar-like: Lua 5.4 has no luaL_optint, so this is defined without asking whether it exists
#undef luaL_optint
#define luaL_optint(L,idx,def) ((int)luaL_SpringOpt<int>(L,idx,def,bl51r_optinteger,lua_tointeger,LUA_TNUMBER,__FUNCTION__))
#ifdef luaL_optstring
	#undef luaL_optstring
	#define luaL_optstring(L,idx,def) (luaL_SpringOptCString(L,idx,def,NULL,::luaL_optlstring,lua_tolstring,LUA_TSTRING,__FUNCTION__))
#endif



///////////////////////////////////////////////////////////////////////////
// State creation & destruction
//

struct luaContextData;

static inline luaContextData* GetLuaContextData(const lua_State* L)
{
	// bar-like: was G(L)->ud
	void* ud = nullptr;
	lua_getallocf(const_cast<lua_State*>(L), &ud);
	return reinterpret_cast<luaContextData*>(ud);
}

// bar-like: when Lua 5.4 asks for memory for a new object it passes the kind of the object as
// the old size, where Lua 5.1 passed zero. Recoil's allocator counts bytes from the old size, so
// it is given the zero it expects.
static inline void* bl51r_alloc(void* ud, void* ptr, size_t osize, size_t nsize) {
	return spring_lua_alloc(ud, ptr, (ptr == nullptr) ? 0 : osize, nsize);
}

static inline lua_State* LUA_OPEN(luaContextData* lcd) {
	return lua_newstate(bl51r_alloc, lcd); // we want to use our own memory allocator
}

static inline void LUA_CLOSE(lua_State** L) {
	assert((*L) != NULL); lua_close(*L); *L = NULL;
}


static inline void LUA_UNLOAD_LIB(lua_State* L, std::string libname) {
	luaL_findtable(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE, 1); // bar-like: was "_LOADED"
	lua_pushsstring(L, libname);
	lua_pushnil(L);
	lua_rawset(L, -3);

	lua_pushnil(L); lua_setglobal(L, libname.c_str());
}


// bar-like: was a call of the library's function. In Lua 5.1 that call also sets the global
// name of the library; in Lua 5.4 it does not. bl51_open_lib, in src/recoil/recoil_lua51.cpp of
// bar-like, opens a library the way Lua 5.1 does and gives back the functions 5.4 removed.
void bl51_open_lib(lua_State* L, lua_CFunction lib);
#define LUA_OPEN_LIB(L, lib) bl51_open_lib((L), (lib));

#ifdef USING_CREG
#  define SPRING_LUA_OPEN_LIB(L, lib) \
	LUA_OPEN_LIB(L, lib); \
	creg::RegisterCFunction(#lib, lib);
#else
#  define SPRING_LUA_OPEN_LIB(L, lib) LUA_OPEN_LIB(L, lib)
#endif


#endif // SPRING_LUA_INCLUDE
