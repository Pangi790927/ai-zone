--- @file compat54.lua
--- This file gives a script written for Lua 5.1 the functions that Lua 5.4 removed. It is a
--- first draft, loaded once before any script of the game, and it does nothing on Lua 5.1.
--- 30-11-2026

if _VERSION == "Lua 5.1" then return end

local debug = debug

--- Answers which captured variable of a function is its table of globals, or nil when the
--- function names no global and so has none. 30-11-2026
local function env_slot(f)
    local i = 1
    while true do
        local name = debug.getupvalue(f, i)
        if name == "_ENV" then return i end
        if not name then return nil end
        i = i + 1
    end
end

--- Answers the function that runs at a level of the stack, counted as Lua 5.1 counts for
--- setfenv and getfenv: 1 is the function that called them. 30-11-2026
local function function_at(level)
    local info = debug.getinfo(level + 2, "f")
    if not info then error("invalid level", 3) end
    return info.func
end

--- The tables of globals given by setfenv to functions that name no global. Lua 5.4 keeps no
--- table for such a function, so the answer for getfenv is remembered here. 30-11-2026
local given = setmetatable({}, { __mode = "k" })

--- setfenv gives a function the table in which it looks up its globals. 30-11-2026
--- @param f    A function, or a level of the stack as Lua 5.1 counts it.
--- @param env  The table of globals.
--- @return f, as given.
function setfenv(f, env)
    local target = type(f) == "number" and function_at(f) or f
    local slot = env_slot(target)
    if slot then
        debug.upvaluejoin(target, slot, function() return env end, 1)
    else
        given[target] = env
    end
    return f
end

--- getfenv answers the table in which a function looks up its globals. For a function that
--- names no global and was never given a table by setfenv, it answers the table of all
--- globals, where Lua 5.1 answers the table of the function that created it. 30-11-2026
--- @param f  A function, or a level of the stack as Lua 5.1 counts it; 1 when left out.
--- @return The table of globals.
function getfenv(f)
    if f == 0 then return _G end
    local target = (f == nil or type(f) == "number") and function_at(f or 1) or f
    local slot = env_slot(target)
    if slot then
        local _, env = debug.getupvalue(target, slot)
        return env
    end
    return given[target] or _G
end

--- loadstring compiles a text of Lua into a function, as `load` does in Lua 5.4. 30-11-2026
--- @param text  The source text.
--- @param name  The name the chunk reports in errors.
--- @return The function, or nil and the error.
function loadstring(text, name)
    return load(text, name)
end

--- The names below are the ones Lua 5.1 has for what Lua 5.4 keeps elsewhere or dropped.
--- 30-11-2026
unpack = table.unpack
package.loaders = package.searchers

function table.getn(t) return #t end

function table.maxn(t)
    local max = 0
    for key in pairs(t) do
        if type(key) == "number" and key > max then max = key end
    end
    return max
end

function math.pow(x, y) return x ^ y end
function math.atan2(y, x) return math.atan(y, x) end
function math.log10(x) return math.log(x, 10) end
function math.cosh(x) return (math.exp(x) + math.exp(-x)) / 2 end
function math.sinh(x) return (math.exp(x) - math.exp(-x)) / 2 end
function math.tanh(x)
    local a, b = math.exp(x), math.exp(-x)
    return (a - b) / (a + b)
end
function math.ldexp(m, e) return m * 2.0 ^ e end
math.mod = math.fmod
string.gfind = string.gmatch
