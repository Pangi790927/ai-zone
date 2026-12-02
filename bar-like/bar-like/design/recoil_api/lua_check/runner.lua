--- @file runner.lua
--- This script runs one of BAR's test files the way busted does, as far as BAR's tests use
--- busted, and appends one line per test to a results file: outcome, file, name of the test,
--- start of the failure. It runs unchanged on Lua 5.1 and on Lua 5.4. 30-11-2026
---
--- Usage, from BAR's directory:
---   <lua> runner.lua <this directory> <directory of luassert and say> <spec file> <results>

local kit, rocks, spec_file, results_path = arg[1], arg[2], arg[3], arg[4]

if _VERSION ~= "Lua 5.1" then dofile(kit .. "/compat54.lua") end

package.path = table.concat({
    "./?.lua", "./?/init.lua", "common/?.lua", "common/?/init.lua",
    "common/luaUtilities/?.lua", "common/luaUtilities/?/init.lua",
    "luarules/?.lua", "luarules/?/init.lua", "luaui/?.lua", "luaui/?/init.lua",
    "spec/?.lua", "spec/?/init.lua",
    rocks .. "/?.lua", rocks .. "/?/init.lua",
}, ";")

local results = assert(io.open(results_path, "a"))

--- Appends the outcome of one test to the results file. 30-11-2026
local function report(outcome, name, message)
    message = tostring(message or ""):gsub("[\r\n\t]+", " | ")
    results:write(outcome, "\t", spec_file, "\t", name, "\t", message:sub(1, 400), "\n")
    results:flush()
end

--- Answers an error as one text, whichever form the error was raised in. 30-11-2026
local function describe_error(err)
    if type(err) == "table" then err = err.message or tostring(err) end
    return tostring(err)
end

--- Calls a function and answers true with its results, or false with the error as text.
--- 30-11-2026
local function guarded(fn, ...)
    local args, n = { ... }, select("#", ...)
    return xpcall(function() return fn((unpack or table.unpack)(args, 1, n)) end, describe_error)
end

--- The tree of describe blocks of the file. Each node keeps its hooks and its children in the
--- order the file gave them. 30-11-2026
local function new_node(name, parent)
    return { name = name, parent = parent, children = {}, before = {}, after = {},
             setup = {}, teardown = {} }
end
local root = new_node("", nil)
local current = root
local finalizers

--- Answers the name of a test with the names of the describe blocks around it. 30-11-2026
local function full_name(node, leaf)
    local parts = { leaf }
    while node and node.parent do
        table.insert(parts, 1, node.name)
        node = node.parent
    end
    return table.concat(parts, " ")
end

--- The functions below are the ones busted gives a test file. 30-11-2026
function describe(name, fn)
    local node = new_node(name, current)
    table.insert(current.children, node)
    local previous = current
    current = node
    local ok, err = guarded(fn)
    current = previous
    if not ok then node.broken = err end
end
context, insulate, expose = describe, describe, describe

function it(name, fn) table.insert(current.children, { test = name, fn = fn }) end
test, spec = it, it
function pending(name) table.insert(current.children, { test = name, skipped = true }) end
function before_each(fn) table.insert(current.before, fn) end
function after_each(fn) table.insert(current.after, fn) end
function setup(fn) table.insert(current.setup, fn) end
function teardown(fn) table.insert(current.teardown, fn) end
lazy_setup, strict_setup, lazy_teardown, strict_teardown = setup, setup, teardown, teardown
function finally(fn) table.insert(finalizers, fn) end

--- Answers a node and the nodes around it, outermost first. 30-11-2026
local function chain(node)
    local nodes = {}
    while node do
        table.insert(nodes, 1, node)
        node = node.parent
    end
    return nodes
end

--- The tests named, one per line, in the file that SKIP_TESTS points to are not run. They are
--- the ones found to never end, and they are reported as HANG. 30-11-2026
local never_end = {}
if os.getenv("SKIP_TESTS") then
    for line in io.lines(os.getenv("SKIP_TESTS")) do never_end[line] = true end
end

--- Runs one test with the hooks of every describe block around it. 30-11-2026
local function run_test(node, child)
    local name = full_name(node, child.test)
    if never_end[name] then return report("HANG", name) end
    if child.skipped or not child.fn then return report("SKIP", name) end
    local nodes, failure = chain(node), nil
    finalizers = {}
    for _, n in ipairs(nodes) do
        for _, fn in ipairs(n.before) do
            local ok, err = guarded(fn)
            if not ok then failure = failure or ("before_each: " .. err) end
        end
    end
    if not failure then
        local ok, err = guarded(child.fn)
        if not ok then failure = err end
    end
    for _, fn in ipairs(finalizers) do guarded(fn) end
    for i = #nodes, 1, -1 do
        for _, fn in ipairs(nodes[i].after) do
            local ok, err = guarded(fn)
            if not ok then failure = failure or ("after_each: " .. err) end
        end
    end
    report(failure and "FAIL" or "PASS", name, failure)
end

--- Runs the tests and the describe blocks of a node, in the order the file gave them.
--- 30-11-2026
local function run_node(node)
    if node.broken then report("FAIL", full_name(node, "(describe block)"), node.broken) end
    local setup_failure
    for _, fn in ipairs(node.setup) do
        local ok, err = guarded(fn)
        if not ok then setup_failure = setup_failure or err end
    end
    for _, child in ipairs(node.children) do
        if child.test then
            if setup_failure then
                report("FAIL", full_name(node, child.test), "setup: " .. setup_failure)
            else
                run_test(node, child)
            end
        else
            run_node(child)
        end
    end
    for _, fn in ipairs(node.teardown) do guarded(fn) end
end

--- luassert gives BAR's tests their assert, as busted does. 30-11-2026
assert = require("luassert")
spy, stub, mock, match = require("luassert.spy"), require("luassert.stub"),
    require("luassert.mock"), require("luassert.match")

--- BAR's helper answers a function that asks busted to call it when a file starts. 30-11-2026
local subscribers = {}
local fake_busted = {
    subscribe = function(channel, fn)
        table.insert(subscribers, { channel = table.concat(channel, " "), fn = fn })
    end,
}
local ok, helper = guarded(dofile, "spec/spec_helper.lua")
if not ok then
    report("FAIL", "(spec_helper)", helper)
    os.exit(0)
end
if type(helper) == "function" then helper(fake_busted) end
for _, s in ipairs(subscribers) do
    if s.channel == "file start" then s.fn() end
end

local chunk, load_error = loadfile(spec_file)
if not chunk then
    report("FAIL", "(file does not compile)", load_error)
    os.exit(0)
end
local loaded, run_error = guarded(chunk)
if not loaded then report("FAIL", "(file body)", run_error) end
run_node(root)
results:close()
