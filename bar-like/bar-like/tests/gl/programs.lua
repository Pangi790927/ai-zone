--- @file programs.lua
--- This test draws with shader programs, through the OpenGL layer of bar-like and without a
--- match, and reads the saved frames: triangles from a vertex buffer with a uniform colour and
--- a uniform matrix, draws with indices, a base vertex, instances and numbers that lie in a
--- buffer, textures through samplers, uniform and storage blocks, buffers and uniforms that
--- are written again between two draws, a draw kept in a display list, a shader in the old
--- dialect, depth against old-style draws, a program that draws into a texture of four
--- channels and into one of red alone, programs that cannot be translated, and the answers
--- the layer gives about a program. Places are named as OpenGL names them, by column and by
--- row counted from the bottom. 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")

local RED, GREEN, BLUE = {255, 0, 0}, {0, 255, 0}, {0, 0, 255}
local YELLOW, CYAN, MAGENTA, WHITE = {255, 255, 0}, {0, 255, 255}, {255, 0, 255}, {255, 255, 255}
local DARK_BLUE = {0, 0, 128}

--- Answers one of the counts the renderer and the layer keep, by its name. 01-12-2026
local function stat(name)
    for _, entry in ipairs(vc.gl_draw_stats()) do
        if entry[1] == name then
            return entry[2]
        end
    end
    return -1
end

--- The triangle at (100, 100) has yellow corners and the one at (400, 100) cyan ones; the
--- uniform colour halves the green of both. 01-12-2026
local function check_triangle(game, plain)
    local picture = harness.gl_scene(game, "program_triangle")
    for _, at in ipairs({{150, 150}, {110, 110}, {280, 110}, {110, 280}}) do
        harness.gl_pixel_is(picture, at[1], at[2], {255, 128, 0}, "inside the first triangle")
    end
    harness.gl_pixel_is(picture, 450, 150, {0, 128, 255}, "inside the second triangle")
    harness.gl_pixel_same(picture, plain, 250, 250, "beyond the long side of the triangle")
    harness.gl_pixel_same(picture, plain, 350, 150, "between the two triangles")
    harness.check(game.render.gl_items == 1, "the two triangles are one replayed draw")
    harness.check(stat("draws with a shader program replayed") == 1,
            "the draw with a program is replayed")
end

--- A magenta square drawn with indices, a green one with a base vertex, a yellow one given as
--- GL_QUADS and a white line loop with indices of one byte. 01-12-2026
local function check_indexed(game, plain)
    local picture = harness.gl_scene(game, "program_indexed")
    harness.gl_pixel_is(picture, 800, 200, MAGENTA, "the square drawn with indices")
    harness.gl_pixel_is(picture, 710, 290, MAGENTA, "the second triangle of that square")
    harness.gl_pixel_is(picture, 1050, 200, GREEN, "the square drawn with a base vertex")
    harness.gl_pixel_same(picture, plain, 925, 200, "between the two squares")
    harness.gl_pixel_is(picture, 150, 450, YELLOW, "the square given as a quad")
    harness.gl_pixel_is(picture, 110, 490, YELLOW, "the upper left of the quad")
    harness.gl_pixel_is(picture, 350, 400, WHITE, "on the lower side of the loop")
    harness.gl_pixel_is(picture, 400, 450, WHITE, "on the right side of the loop")
    harness.gl_pixel_is(picture, 300, 450, WHITE, "on the side that closes the loop")
    harness.gl_pixel_same(picture, plain, 350, 450, "inside the loop")
end

--- Two squares drawn by one call whose draws lie in a buffer, the second with a base vertex.
--- 01-12-2026
local function check_indirect(game, plain)
    local picture = harness.gl_scene(game, "program_indirect")
    harness.gl_pixel_is(picture, 200, 200, MAGENTA, "the first draw of the buffer")
    harness.gl_pixel_is(picture, 500, 200, GREEN, "the second draw, with its base vertex")
    harness.gl_pixel_same(picture, plain, 350, 200, "between the two squares")
    harness.check(game.render.gl_items == 2, "the call is replayed as two draws")
end

--- Three instances of a square, each lifted by its number, and a fourth draw that begins at
--- the third instance. 01-12-2026
local function check_instanced(game, plain)
    local picture = harness.gl_scene(game, "program_instanced")
    harness.gl_pixel_is(picture, 125, 425, RED, "the first instance")
    harness.gl_pixel_is(picture, 225, 485, GREEN, "the second instance, lifted once")
    harness.gl_pixel_is(picture, 325, 545, BLUE, "the third instance, lifted twice")
    harness.gl_pixel_same(picture, plain, 225, 425, "where the second instance would be unlifted")
    harness.gl_pixel_is(picture, 625, 425, BLUE, "the draw that begins at the third instance")
    harness.gl_pixel_same(picture, plain, 625, 545, "that draw is not lifted")
end

--- Six squares, each from the bytes its buffer held and the uniform colour its program had
--- when it was drawn. 01-12-2026
local function check_versions(game, plain)
    local picture = harness.gl_scene(game, "program_versions")
    local colours = {RED, GREEN, BLUE, YELLOW, CYAN, MAGENTA}
    local how = {"given whole", "written in part", "given whole again", "written through a mapping",
            "written into a lasting mapping and flushed", "written into a lasting mapping"}
    for i, colour in ipairs(colours) do
        harness.gl_pixel_is(picture, 30 + 100 * i, 130, colour,
                "the square of the buffer " .. how[i])
        harness.gl_pixel_same(picture, plain, 80 + 100 * i, 130, "right of square " .. i)
    end
    harness.check(game.render.gl_items == 6, "each of the six draws is replayed")
end

--- The texture of four colours times the colour (255, 128, 255), through two samplers and
--- through an array of two. 01-12-2026
local function check_textures(game)
    local picture = harness.gl_scene(game, "program_textures")
    for _, x in ipairs({100, 400}) do
        harness.gl_pixel_is(picture, x + 50, 150, RED, "the lower left texel")
        harness.gl_pixel_is(picture, x + 150, 150, {0, 128, 0}, "the lower right texel")
        harness.gl_pixel_is(picture, x + 50, 250, BLUE, "the upper left texel")
        harness.gl_pixel_is(picture, x + 150, 250, {255, 128, 255}, "the upper right texel")
    end
end

--- Two draws of one square, between which the buffer behind a uniform block is written again.
--- 01-12-2026
local function check_block(game, plain)
    local picture = harness.gl_scene(game, "program_block")
    harness.gl_pixel_is(picture, 150, 450, {128, 255, 0}, "the square of the first draw")
    harness.gl_pixel_is(picture, 350, 450, RED, "the square of the second draw")
    harness.gl_pixel_is(picture, 195, 495, {128, 255, 0}, "the scale of the second block")
    harness.gl_pixel_same(picture, plain, 250, 450, "between the two squares")
    harness.gl_pixel_same(picture, plain, 205, 450, "just right of the first square")
end

--- The texture of four colours drawn three times through the names of the compatibility
--- profile. 01-12-2026
local function check_old_names(game)
    local picture = harness.gl_scene(game, "program_old_names")
    harness.gl_pixel_is(picture, 150, 450, RED, "vertex by vertex, lower left")
    harness.gl_pixel_is(picture, 250, 450, GREEN, "vertex by vertex, lower right")
    harness.gl_pixel_is(picture, 150, 550, {0, 0, 128}, "vertex by vertex, upper left")
    harness.gl_pixel_is(picture, 250, 550, {255, 255, 128}, "vertex by vertex, upper right")
    for _, x in ipairs({400, 700}) do
        local how = x == 400 and "from old arrays with a shader" or "from old arrays without"
        harness.gl_pixel_is(picture, x + 50, 450, RED, how .. ", lower left")
        harness.gl_pixel_is(picture, x + 150, 450, GREEN, how .. ", lower right")
        harness.gl_pixel_is(picture, x + 50, 550, BLUE, how .. ", upper left")
        harness.gl_pixel_is(picture, x + 150, 550, WHITE, how .. ", upper right")
    end
end

--- A bar of a program at the depth between a near and a far square of fixed function.
--- 01-12-2026
local function check_depth(game)
    local picture = harness.gl_scene(game, "program_depth")
    harness.gl_pixel_is(picture, 150, 150, GREEN, "the near square hides the bar drawn after it")
    harness.gl_pixel_is(picture, 300, 150, RED, "the bar hides the far square drawn before it")
    harness.gl_pixel_is(picture, 225, 150, RED, "the bar alone")
    harness.gl_pixel_is(picture, 300, 110, BLUE, "the far square beside the bar")
    harness.gl_pixel_is(picture, 550, 150, RED, "the bar hides the far square drawn after it")
    harness.gl_pixel_is(picture, 550, 110, BLUE, "the far square beside the bar")
    harness.gl_pixel_is(picture, 700, 150, GREEN, "the near square drawn after the bar hides it")
end

--- A texture that a program drew a yellow triangle into, shown by fixed function and by a
--- program. 01-12-2026
local function check_target(game, plain)
    local picture = harness.gl_scene(game, "program_target")
    for _, x in ipairs({100, 500}) do
        harness.gl_pixel_is(picture, x + 32, 132, YELLOW, "the triangle in the texture")
        harness.gl_pixel_is(picture, x + 10, 340, YELLOW, "the upper corner of the triangle")
        harness.gl_pixel_is(picture, x + 240, 340, DARK_BLUE, "the cleared part of the texture")
        harness.gl_pixel_is(picture, x + 140, 232, DARK_BLUE, "just beyond the long side")
    end
    harness.gl_pixel_same(picture, plain, 430, 200, "between the two showings")
end

--- The same into a texture that holds red alone: the yellow triangle is red there, and the
--- dark blue around it black. 01-12-2026
local function check_target_red(game, plain)
    local picture = harness.gl_scene(game, "program_target_red")
    for _, x in ipairs({100, 500}) do
        harness.gl_pixel_is(picture, x + 32, 132, RED, "the triangle in the texture of red")
        harness.gl_pixel_is(picture, x + 240, 340, {0, 0, 0}, "the cleared part of that texture")
    end
    harness.gl_pixel_same(picture, plain, 430, 200, "between the two showings")
end

--- Two programs that are not translated draw nothing, and are counted. 01-12-2026
local function check_untranslated(game, plain)
    local picture = harness.gl_scene(game, "program_untranslated")
    harness.gl_pixel_same(picture, plain, 150, 150, "the program with a tessellation shader")
    harness.gl_pixel_same(picture, plain, 350, 150, "the program that does not compile")
    harness.gl_pixel_same(picture, plain, 550, 150, "both programs report that they linked")
    harness.check(stat("drawn with a shader program that was not translated") == 2,
            "the two draws are counted as left out")
    harness.check(stat("programs not translated") == 2, "the two programs are counted")
    harness.check(game.render.gl_items == 0, "nothing of the scene is replayed")
end

--- A draw from buffers that was put into a display list is drawn each time the list is
--- called, with the vertices the buffer held when the list was made, green ones, and with
--- the matrix and the colour of the moment of the call. The red vertices the buffer was
--- given afterwards are drawn nowhere. 01-12-2026
local function check_listed(game, plain)
    local picture = harness.gl_scene(game, "program_listed")
    harness.gl_pixel_is(picture, 150, 450, GREEN, "the kept draw, where the list was made")
    harness.gl_pixel_is(picture, 110, 490, GREEN, "the second triangle of the kept draw")
    harness.gl_pixel_is(picture, 350, 450, {0, 128, 0}, "the kept draw, moved and darker")
    harness.gl_pixel_same(picture, plain, 250, 450, "between the two calls of the list")
    harness.gl_pixel_same(picture, plain, 750, 450, "where the buffer's later square lies")
    harness.check(game.render.gl_items == 2, "the two calls of the list are two replayed "
            .. "draws: " .. game.render.gl_items)
end

local function check_answers(game)
    local picture = harness.gl_scene(game, "program_answers")
    harness.gl_pixel_is(picture, 150, 150, GREEN, "every answer about the program is right")
end

return function(game)
    harness.start(game)
    local plain = harness.gl_scene(game, "empty")
    check_triangle(game, plain)
    check_indexed(game, plain)
    check_indirect(game, plain)
    check_instanced(game, plain)
    check_versions(game, plain)
    check_listed(game, plain)
    check_textures(game)
    check_block(game, plain)
    check_old_names(game)
    check_depth(game)
    check_target(game, plain)
    check_target_red(game, plain)
    check_untranslated(game, plain)
    check_answers(game)
    return harness.passed()
end
