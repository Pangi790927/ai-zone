--- @file stores.lua
--- This test draws with storage blocks of half a mebibyte, through the OpenGL layer of
--- bar-like and without a match, and reads the saved frames. A block that large is not handed
--- to the renderer whole: the renderer keeps a buffer for it on the card, and the layer
--- records a write for every part that changed, in order with the draws. The test checks that
--- each draw reads what the buffer of OpenGL held when the draw was made, however the buffer
--- was written, that an earlier draw of the same frame keeps what it read, and that only the
--- changed parts are written. Places are named as OpenGL names them, by column and by row
--- counted from the bottom. 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

local RED, GREEN, BLUE = {255, 0, 0}, {0, 255, 0}, {0, 0, 255}
local YELLOW, CYAN, MAGENTA = {255, 255, 0}, {0, 255, 255}, {255, 0, 255}

--- The bytes of the block of the scenes, and of one piece the layer writes at least.
--- 01-12-2026
local STORE_BYTES = 32768 * 16
local PIECE = 4096

--- Answers one of the counts the renderer and the layer keep, by its name. 01-12-2026
local function stat(name)
    for _, entry in ipairs(vc.gl_draw_stats()) do
        if entry[1] == name then
            return entry[2]
        end
    end
    return -1
end

--- Checks the squares of a row: the one number `i`, counted from 1, lies at 100 * i and is 60
--- pixels wide. 01-12-2026
local function check_row(picture, plain, y, colours, what)
    for i, colour in ipairs(colours) do
        harness.gl_pixel_is(picture, 100 * i + 30, y + 30, colour, what[i])
        harness.gl_pixel_same(picture, plain, 100 * i + 80, y + 30, "beside the square " .. i)
    end
end

--- The block is written through calls between the draws. The first draw brings all of it to
--- the card, and so does the one after the buffer was given anew; each other one writes the
--- one piece that changed, and the last one two, the piece copied from and the piece copied
--- to. 01-12-2026
local function check_writes(game, plain)
    local picture = harness.gl_scene(game, "store_writes")
    check_row(picture, plain, 100, {RED, GREEN, BLUE, YELLOW, CYAN, MAGENTA}, {
        "an entry written by a call",
        "the entry written again, and the first square keeps its colour",
        "the entry written through a mapping that was closed",
        "the buffer given anew",
        "the last entry of the block",
        "an entry copied from another place of the buffer",
    })
    harness.check(game.render.gl_items == 6, "the six squares are replayed")
    harness.check(stat("store_writes") == 7, "a write is recorded for every run of changed "
            .. "pieces: " .. stat("store_writes"))
    harness.check(stat("store_bytes") == 2 * STORE_BYTES + 5 * PIECE,
            "the block is written whole twice and otherwise piece by piece: "
            .. stat("store_bytes"))
    harness.check(stat("writes into stores replayed") == 7, "the seven writes are replayed")
    harness.check(stat("draws passed over for the place of a block in its store") == 0,
            "no draw is passed over for the place of its block")
end

--- The block stays mapped while it is drawn from. 01-12-2026
local function check_mapped(game, plain)
    local picture = harness.gl_scene(game, "store_mapped")
    check_row(picture, plain, 300, {RED, GREEN, BLUE, BLUE, YELLOW, CYAN}, {
        "the entry as it was written before the first draw",
        "the entry written before a sync object was asked for",
        "the entry written before the buffer was bound again",
        "the entry written with nothing between two draws, which is not seen",
        "the entry seen after the wait for the sync object",
        "the entry written and flushed",
    })
    harness.check(stat("store_writes") == 5, "the draw that sees no change records no write: "
            .. stat("store_writes"))
    harness.check(stat("store_bytes") == STORE_BYTES + 4 * PIECE,
            "the block is written whole once and four times by one piece: "
            .. stat("store_bytes"))
end

--- Three parts of one buffer are bound one after the other to the binding point 0, and
--- another buffer is then bound to the target itself, which leaves the point as it is.
--- 01-12-2026
local function check_ranges(game, plain)
    local picture = harness.gl_scene(game, "store_ranges")
    check_row(picture, plain, 500, {RED, GREEN, BLUE}, {
        "the first part of the buffer",
        "the second part of the buffer",
        "the third part of the buffer",
    })
    harness.check(stat("store_bytes") == 3 * STORE_BYTES,
            "each part is written when it is first read: " .. stat("store_bytes"))
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_writes(game, plain)
    check_mapped(game, plain)
    check_ranges(game, plain)
    return harness.passed()
end
