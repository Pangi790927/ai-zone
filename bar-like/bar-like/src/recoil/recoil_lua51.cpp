#include "LuaInclude.h"

#include <cmath>

/* This file is compiled as a file of RecoilEngine is. It makes a Lua state of Recoil look, to
the scripts that run in it, like a state of Lua 5.1, which is what the scripts of a game such as
Beyond All Reason are written for: a library is opened the way Lua 5.1 opens it, and the
functions that Lua 5.4 removed are given back. They are written in C and not in Lua, because
Recoil takes libraries away from some of its states, the debug library among them, and these
must work in every state. 30-11-2026 */

namespace {

/* The name in the registry of the table that remembers the table of globals given by setfenv
to a function that names no global; Lua 5.4 keeps no such table for it. 30-11-2026 */
const char* const GIVEN_ENVS = "bar-like.setfenv";

/* Pushes the table of GIVEN_ENVS, which holds its keys weakly, making it first when it is not
there. 30-11-2026 */
void push_given_envs(lua_State* L) {
    if (luaL_newmetatable(L, GIVEN_ENVS)) {
        lua_pushliteral(L, "k");
        lua_setfield(L, -2, "__mode");
        lua_pushvalue(L, -1);
        lua_setmetatable(L, -2);
    }
}

/* Pushes the function that setfenv or getfenv was asked about: the function itself, or the one
running at a level of the stack, where 1 is the function that called them. Answers false, with
nothing pushed, for level 0, which stands for the whole thread. 30-11-2026 */
bool push_asked_function(lua_State* L, bool level_may_be_left_out) {
    if (lua_isfunction(L, 1)) {
        lua_pushvalue(L, 1);
        return true;
    }
    const int level = level_may_be_left_out ? (int)luaL_optinteger(L, 1, 1)
                                            : (int)(luaL_checkinteger)(L, 1);
    luaL_argcheck(L, level >= 0, 1, "level must be non-negative");
    if (level == 0)
        return false;
    lua_Debug ar;
    if (lua_getstack(L, level, &ar) == 0)
        luaL_argerror(L, 1, "invalid level");
    lua_getinfo(L, "f", &ar);
    if (lua_isnil(L, -1))
        luaL_error(L, "no function environment for tail call at level %d", level);
    return true;
}

/* setfenv(f, table), as in Lua 5.1. 30-11-2026 */
int l_setfenv(lua_State* L) {
    luaL_checktype(L, 2, LUA_TTABLE);
    if (!push_asked_function(L, false)) {
        /* Level 0 changes the globals of the thread: what a chunk loaded from now on sees.
        30-11-2026 */
        lua_pushvalue(L, 2);
        lua_rawseti(L, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
        return 0;
    }
    const int func = lua_gettop(L);
    const int slot = lua_iscfunction(L, func) ? 0 : bl51_env_slot(L, func);
    if (slot != 0) {
        /* The function gets a captured variable of its own for its globals, so that the other
        functions of its chunk, which share the old one, keep theirs. The variable is borrowed
        from a fresh little chunk. 30-11-2026 */
        if (luaL_loadstring(L, "return _ENV") != LUA_OK)
            return lua_error(L);
        lua_pushvalue(L, 2);
        lua_setupvalue(L, -2, 1);
        lua_upvaluejoin(L, func, slot, lua_gettop(L), 1);
        lua_settop(L, func);
    } else if (!lua_iscfunction(L, func)) {
        push_given_envs(L);
        lua_pushvalue(L, func);
        lua_pushvalue(L, 2);
        (lua_rawset)(L, -3);
        lua_settop(L, func);
    }
    return 1;
}

/* getfenv([f]), as in Lua 5.1. 30-11-2026 */
int l_getfenv(lua_State* L) {
    if (!push_asked_function(L, true) || lua_iscfunction(L, -1)) {
        lua_pushglobaltable(L);
        return 1;
    }
    const int func = lua_gettop(L);
    const int slot = bl51_env_slot(L, func);
    if (slot != 0) {
        lua_getupvalue(L, func, slot);
        return 1;
    }
    push_given_envs(L);
    lua_pushvalue(L, func);
    if ((lua_rawget)(L, -2) == LUA_TNIL)
        lua_pushglobaltable(L);
    return 1;
}

/* loadstring(text [, name]), as in Lua 5.1: the chunk is named after its own text when no name
is given. 30-11-2026 */
int l_loadstring(lua_State* L) {
    size_t len = 0;
    const char* text = luaL_checklstring(L, 1, &len);
    const char* name = luaL_optlstring(L, 2, text, nullptr);
    if (luaL_loadbuffer(L, text, len, name) == LUA_OK)
        return 1;
    lua_pushnil(L);
    lua_insert(L, -2);
    return 2;
}

/* unpack(list [, i [, j]]), as in Lua 5.1. 30-11-2026 */
int l_unpack(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua_Integer first = luaL_optinteger(L, 2, 1);
    const lua_Integer last = lua_isnoneornil(L, 3) ? (lua_Integer)lua_rawlen(L, 1)
                                                   : (luaL_checkinteger)(L, 3);
    if (first > last)
        return 0;
    const lua_Integer count = last - first + 1;
    if (count <= 0 || count >= INT_MAX || !lua_checkstack(L, (int)count))
        return luaL_error(L, "too many results to unpack");
    for (lua_Integer i = first; i <= last; i++)
        lua_rawgeti(L, 1, i);
    return (int)count;
}

/* gcinfo(), as in Lua 5.1: the memory in use, in kilobytes. 30-11-2026 */
int l_gcinfo(lua_State* L) {
    lua_pushinteger(L, lua_gc(L, LUA_GCCOUNT, 0));
    return 1;
}

int l_getn(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_pushinteger(L, (lua_Integer)lua_rawlen(L, 1));
    return 1;
}

int l_maxn(lua_State* L) {
    lua_Number max = 0;
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_pushnil(L);
    while (lua_next(L, 1)) {
        lua_settop(L, -2);
        if (lua_type(L, -1) == LUA_TNUMBER)
            max = std::max(max, lua_tonumberx(L, -1, nullptr));
    }
    lua_pushnumber(L, max);
    return 1;
}

/* table.foreach(t, f) and table.foreachi(t, f), as in Lua 5.1: f is called with each key and
value, and the walk stops at the first answer of f that is not nil. 30-11-2026 */
int l_foreach(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_pushnil(L);
    while (lua_next(L, 1)) {
        lua_pushvalue(L, 2);
        lua_pushvalue(L, -3);
        lua_pushvalue(L, -3);
        lua_call(L, 2, 1);
        if (!lua_isnil(L, -1))
            return 1;
        lua_settop(L, -3);
    }
    return 0;
}

int l_foreachi(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const lua_Integer count = (lua_Integer)lua_rawlen(L, 1);
    for (lua_Integer i = 1; i <= count; i++) {
        lua_pushvalue(L, 2);
        lua_pushinteger(L, i);
        lua_rawgeti(L, 1, i);
        lua_call(L, 2, 1);
        if (!lua_isnil(L, -1))
            return 1;
        lua_settop(L, -2);
    }
    return 0;
}

/* The functions of the math library that Lua 5.4 dropped. 30-11-2026 */
lua_Number arg(lua_State* L, int idx) { return (luaL_checknumber)(L, idx); }
int l_pow(lua_State* L)   { lua_pushnumber(L, std::pow(arg(L, 1), arg(L, 2))); return 1; }
int l_atan2(lua_State* L) { lua_pushnumber(L, std::atan2(arg(L, 1), arg(L, 2))); return 1; }
int l_cosh(lua_State* L)  { lua_pushnumber(L, std::cosh(arg(L, 1))); return 1; }
int l_sinh(lua_State* L)  { lua_pushnumber(L, std::sinh(arg(L, 1))); return 1; }
int l_tanh(lua_State* L)  { lua_pushnumber(L, std::tanh(arg(L, 1))); return 1; }
int l_log10(lua_State* L) { lua_pushnumber(L, std::log10(arg(L, 1))); return 1; }
int l_ldexp(lua_State* L) {
    lua_pushnumber(L, std::ldexp(arg(L, 1), (int)(luaL_checkinteger)(L, 2)));
    return 1;
}
int l_frexp(lua_State* L) {
    int exponent = 0;
    lua_pushnumber(L, std::frexp(arg(L, 1), &exponent));
    lua_pushinteger(L, exponent);
    return 2;
}

/* string.gsub as in Lua 5.1 for a replacement given as text. In such a text a `%` before a
character that is neither a digit nor another `%` stands, in Lua 5.1, for that character alone,
so "%.lua" replaces by ".lua"; Lua 5.4 raises an error for it. The text is rewritten into the
form Lua 5.4 accepts and handed to Lua's own gsub, which is the captured value. 30-11-2026 */
int l_gsub(lua_State* L) {
    if (lua_type(L, 3) == LUA_TSTRING) {
        size_t len = 0;
        const char* text = lua_tolstring(L, 3, &len);
        luaL_Buffer fixed;
        luaL_buffinit(L, &fixed);
        for (size_t i = 0; i < len; i++) {
            if (text[i] != '%') {
                luaL_addchar(&fixed, text[i]);
                continue;
            }
            if (++i == len)
                break;
            if (text[i] == '%' || (text[i] >= '0' && text[i] <= '9'))
                luaL_addchar(&fixed, '%');
            luaL_addchar(&fixed, text[i]);
        }
        luaL_pushresult(&fixed);
        lua_replace(L, 3);
    }
    const int args = lua_gettop(L);
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    lua_call(L, args, LUA_MULTRET);
    return lua_gettop(L);
}

/* Sets functions as fields of the table on top of the stack. 30-11-2026 */
void set_fields(lua_State* L, std::initializer_list<std::pair<const char*, lua_CFunction>> list) {
    for (const auto& [name, func] : list) {
        lua_pushcfunction(L, func);
        lua_setfield(L, -2, name);
    }
}

/* Opens a library of Lua under its global name and leaves its table on the stack. 30-11-2026 */
void open_named(lua_State* L, const char* name, lua_CFunction lib) {
    luaL_requiref(L, name, lib, 1);
}

/* The library of basic functions. In Lua 5.1 it also holds the coroutines. 30-11-2026 */
void open_base(lua_State* L) {
    open_named(L, LUA_GNAME, luaopen_base);
    set_fields(L, {
        {"setfenv", l_setfenv}, {"getfenv", l_getfenv}, {"loadstring", l_loadstring},
        {"unpack", l_unpack}, {"gcinfo", l_gcinfo},
    });
    lua_settop(L, -2);
    open_named(L, LUA_COLIBNAME, luaopen_coroutine);
    lua_settop(L, -2);
}

void open_math(lua_State* L) {
    open_named(L, LUA_MATHLIBNAME, luaopen_math);
    set_fields(L, {
        {"pow", l_pow}, {"atan2", l_atan2}, {"cosh", l_cosh}, {"sinh", l_sinh},
        {"tanh", l_tanh}, {"log10", l_log10}, {"ldexp", l_ldexp}, {"frexp", l_frexp},
    });
    lua_getfield(L, -1, "fmod");
    lua_setfield(L, -2, "mod");

    /* math.tau is not of Lua 5.1: Recoil adds it to its own Lua, and the scripts of Beyond All
    Reason use it. It is twice math.pi, counted from Lua's own value. 01-12-2026 */
    lua_getfield(L, -1, "pi");
    const double pi = (lua_tonumberx)(L, -1, nullptr);
    lua_settop(L, -2);
    (lua_pushnumber)(L, pi + pi);
    lua_setfield(L, -2, "tau");
    lua_settop(L, -2);
}

void open_table(lua_State* L) {
    open_named(L, LUA_TABLIBNAME, luaopen_table);
    set_fields(L, {
        {"getn", l_getn}, {"maxn", l_maxn}, {"foreach", l_foreach}, {"foreachi", l_foreachi},
    });
    lua_settop(L, -2);
}

void open_string(lua_State* L) {
    open_named(L, LUA_STRLIBNAME, luaopen_string);
    lua_getfield(L, -1, "gmatch");
    lua_setfield(L, -2, "gfind");
    lua_getfield(L, -1, "gsub");
    lua_pushcclosure(L, l_gsub, 1);
    lua_setfield(L, -2, "gsub");
    lua_settop(L, -2);
}

/* Opens a library that needs nothing added. 30-11-2026 */
void open_plain(lua_State* L, const char* name, lua_CFunction lib) {
    open_named(L, name, lib);
    lua_settop(L, -2);
}

} // namespace

void bl51_open_lib(lua_State* L, lua_CFunction lib) {
    if (lib == luaopen_base)         open_base(L);
    else if (lib == luaopen_math)    open_math(L);
    else if (lib == luaopen_table)   open_table(L);
    else if (lib == luaopen_string)  open_string(L);
    else if (lib == luaopen_io)      open_plain(L, LUA_IOLIBNAME, lib);
    else if (lib == luaopen_os)      open_plain(L, LUA_OSLIBNAME, lib);
    else if (lib == luaopen_debug)   open_plain(L, LUA_DBLIBNAME, lib);
    else if (lib == luaopen_package) open_plain(L, LUA_LOADLIBNAME, lib);
    else {
        /* A library that is not one of Lua's own is opened as Recoil always opened it: its
        function is called and sets what it wants itself. 30-11-2026 */
        lua_pushcfunction(L, lib);
        lua_pcall(L, 0, 0, 0);
    }
}
