--- @file scene.lua
--- This test starts a match of Beyond All Reason on the engine of RecoilEngine inside the
--- program and checks what the scene of bar-like shows of it: that the match runs while the
--- frame loop of bar-like drives it, that its two units, the commanders, stand on the flat
--- map where the start script puts them, and that the scene is drawn from Recoil's view. It
--- saves one frame as a picture. In the program that has the OpenGL layer it goes on: it
--- checks that Recoil takes the size of the window of bar-like for its own, lets the match run
--- further, checks that the old-style drawing of Recoil and of the game is replayed into the
--- window's picture and into the textures the game draws its panels into, that the draws made
--- with shader programs, such as the text, are replayed too, that shader programs were
--- translated, that nothing is left out for the pictures it is aimed at and that the game's
--- small map shows the commander and the frame of the view, and saves that frame. It then
--- brings Recoil's camera near the commander and checks, in a second saved frame, that the
--- model the game draws of it appears and stands on the ground of bar-like, and that the ring
--- the game draws around it lies where the camera of the scene puts it. From above the map, in
--- a third saved frame, it checks that the grid of the ground lies where Recoil's view puts
--- it and that the scene and the game's own drawing meet at the edges of the map with one
--- depth; the checks themselves are in tests/bar_ground.lua. Last it checks that Recoil
--- follows the window to another size. 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local ground = require("tests.bar_ground")

--- The steps of the simulation the test waits for, and the seconds it waits at most; loading
--- the match takes the first ten or so of them. 01-12-2026
local STEPS = 90
local WAIT = 240

--- The step at which the frame with the game's own drawing is saved; the interface of the
--- game has come up by then. 01-12-2026
local LATE_STEPS = 150

--- How many steps before the late frame the count of the smaller levels made so far is
--- taken, to see it grow by the late frame. 02-12-2026
local LEVELS_STEPS = 30

--- How many frames the time is measured over, once the late frame is saved. 01-12-2026
local TIMED_FRAMES = 30

--- The angle of view, in degrees, that Recoil's camera is given to look at the commander from
--- close by, and the one it has otherwise. Recoil's camera starts far enough away to show the
--- whole map, where a unit is a few pixels high, and nothing but this setting brings it
--- nearer without the mouse. 01-12-2026
local NEAR_VIEW = "5"
local USUAL_VIEW = "45"

--- The size the window is given to see Recoil follow it. 01-12-2026
local RESIZED = {1024, 640}

--- The names Recoil knows two of its cameras by: the one that looks at the whole map from
--- above, and the one a match of the game is played with. 01-12-2026
local OVERVIEW_CAMERA = "ov"
local USUAL_CAMERA = "spring"

--- The level of the flat map, the length of its sides, and where the start script puts each
--- team. 01-12-2026
local GROUND_LEVEL = ground.LEVEL
local MAP_SIDE = 4096
local STARTS = {[0] = {800, 800}, [1] = {3200, 3200}}

--- Answers the unit of the player's team, which is the first team, or nil when it has none.
--- The match of this test gives each team one unit, its commander. 01-12-2026
local function own_commander(game)
    for _, unit in ipairs(game.world.things()) do
        if unit.team == 0 then
            return unit
        end
    end
    return nil
end

--- Runs frames until the match has made a number of steps. 01-12-2026
local function wait_for_match(game, steps)
    local deadline = vc.time() + WAIT
    while vc.recoil_frame() < steps and vc.time() < deadline and not game.world.ended() do
        harness.frames(game, 1, 0.016)
    end
    harness.check(not game.world.ended(), "the engine goes on")
    harness.check(vc.recoil_frame() >= steps, "the match made its first " .. steps .. " steps")
end

--- Checks that Recoil draws into a view of the size of the window of bar-like. 01-12-2026
local function check_view(game, what)
    local width, height = game.input.window_size()
    local view = vc.recoil_view_size()
    harness.check(view[1] == width and view[2] == height, string.format(
            "%s: Recoil's view is %dx%d and the window is %dx%d", what, view[1], view[2], width,
            height))
end

--- Prints what the last frame of OpenGL held and left out and what was replayed, for the log
--- of the test, and answers the counts by their names. 01-12-2026
local function read_frame_stats()
    local stats = {}
    for _, entry in ipairs(vc.gl_draw_stats()) do
        print(string.format("gl frame: %6d  %s", entry[2], entry[1]))
        stats[entry[1]] = entry[2]
    end
    return stats
end

--- Answers how many times the smaller levels of a drawn texture were made since the program
--- started. 02-12-2026
local function levels_made()
    for _, entry in ipairs(vc.gl_draw_stats()) do
        if entry[1] == "makings of smaller levels replayed over the run" then
            return entry[2]
        end
    end
    return 0
end

--- Checks that the late frame leaves nothing out for the pictures it is aimed at: the game's
--- second interface system draws into renderbuffers with several samples, a widget draws into
--- a smaller level of a texture, and depth is copied into a framebuffer object that has depth
--- alone. The smaller levels of drawn textures, such as the ones of the picture of the
--- surroundings that the units mirror, are made once in several frames and with the steps of
--- the match, so a single frame may make none: they are checked over the steps before the
--- late frame. 02-12-2026
--- @param stats         The counts of the late frame, by their names.
--- @param levels_before How many times smaller levels were made up to LEVELS_STEPS steps
---                      before the late frame.
local function check_targets(stats, levels_before)
    for _, reason in ipairs({
        "aimed at a framebuffer object whose arrangement of attachments is not served",
        "aimed at an array, a multisampled texture or another image that is not served",
        "aimed at a framebuffer object of a format that is not served",
        "copies between pictures in a way that is not served",
        "makes mipmaps of a picture of depth",
    }) do
        harness.check(stats[reason] == 0, "the late frame leaves nothing out as: " .. reason
                .. " (" .. stats[reason] .. ")")
    end
    local made = stats["makings of smaller levels replayed over the run"] - levels_before
    harness.check(made > 0, "the " .. LEVELS_STEPS .. " steps before the late frame make the "
            .. "smaller levels of drawn textures: " .. made .. " times")
    harness.check(stats["copies of depth replayed"] > 0, "the late frame copies depth")
    harness.check(stats["bytes of pixels the layer holds"] < 512 * 1024 * 1024,
            "the layer holds few pixels of textures once they are on the card: "
            .. stats["bytes of pixels the layer holds"] .. " bytes")
end

--- Checks the game's small map, which stands in the upper left corner of the window, 228
--- pixels wide and high: the sign of the player's commander is drawn where the commander
--- stands, 800 of the map's 4096 units from its upper left corner, and the white lines of the
--- frame that tells what Recoil's camera sees cross the map. The ground of the small map
--- stays empty, because the flat map has no picture of itself. 01-12-2026
local function check_minimap(picture)
    local SIZE, AT = 228, 800 / 4096
    local sign_x, sign_y = math.floor(SIZE * AT), math.floor(SIZE * AT)
    local sign, lines = 0, 0
    for y = 4, SIZE - 4 do
        for x = 4, SIZE - 4 do
            local r, g, b = picture.pixel(x, y)
            if r > 180 and g > 180 and b > 180 then
                local near = math.abs(x - sign_x) <= 8 and math.abs(y - sign_y) <= 8
                sign = sign + (near and 1 or 0)
                lines = lines + (near and 0 or 1)
            end
        end
    end
    print(string.format("gl minimap: %d light pixels at the commander's sign and %d elsewhere",
            sign, lines))
    harness.check(sign >= 15, "the small map shows the sign of the commander: " .. sign
            .. " light pixels")
    harness.check(lines >= 100, "the small map shows the frame of the view: " .. lines
            .. " light pixels")
end

--- Lets the match run on, and checks that the old-style drawing of Recoil and of the game is
--- replayed, into the window and into textures, in the frame of bar-like that is saved. Every
--- old-style draw that is aimed at a framebuffer object is replayed: none is left out for the
--- framebuffer it is aimed at, and none for sampling the texture it draws into. What is still
--- left out for its framebuffer object are clearings and draws with shader programs, of the
--- framebuffers that are not served: the multisampled one of the game's second interface
--- system, and one that draws into a smaller level of a texture. The draws made with shader
--- programs are replayed as well: the text of Recoil's font renderer is among them, and so
--- are the ones whose program has a geometry stage, with which the game draws its marks at
--- units. The log of the test tells how many programs were linked, translated and not
--- translated. 01-12-2026
local function check_replay(game)
    wait_for_match(game, LATE_STEPS - LEVELS_STEPS)
    local levels_before = levels_made()
    wait_for_match(game, LATE_STEPS)
    harness.frames(game, 1, 0.016, vc.app_root() .. "/test_run/bar_gl_frame.ppm")
    harness.check(game.render.gl_items > 0,
            "a late frame replays draws of OpenGL: it replayed " .. game.render.gl_items)
    local stats = read_frame_stats()
    harness.check(stats["draws replayed into the window"] > 0,
            "the late frame replays draws into the window")
    harness.check(stats["draws replayed into textures over the run"] > 0,
            "draws into textures were replayed by the late frame")
    harness.check(stats["unserved_draws"] == 0,
            "no old-style draw is left out for the framebuffer object it is aimed at")
    harness.check(stats["samples the texture it draws into"] == 0,
            "no old-style draw samples the texture it draws into")
    harness.check(stats["draws with a shader program replayed"] > 0,
            "the late frame replays draws made with shader programs: it replayed "
            .. stats["draws with a shader program replayed"])
    harness.check(stats["draws passed over for the format of their vertices over the run"] == 0,
            "no draw is passed over for the format of its vertices")
    harness.check(stats["programs not translated"] == 0,
            "the shader programs of the match are translated: " .. stats["programs translated"]
            .. " of " .. stats["programs linked"])
    harness.check(stats["draws passed over for want of a geometry stage over the run"] == 0,
            "no draw is passed over for want of a geometry stage")
    harness.check(stats["drawn with a program that samples a kind of texture that is not "
            .. "served"] == 0, "no draw is left out for the kind of a sampler")
    harness.check(stats["drawn with a program whose vertices, indices or blocks are not "
            .. "served"] == 0, "no draw is left out for its vertices, indices or blocks")
    check_targets(stats, levels_before)
    harness.check(stats["pictures of the scene put in"] == 1,
            "the late frame takes the scene of bar-like in once: "
            .. stats["pictures of the scene put in"])
    check_minimap(harness.read_ppm(vc.app_root() .. "/test_run/bar_gl_frame.ppm"))
end

--- Counts, in the middle of a saved frame, the pixels that differ from the ground around
--- them, and among those the ones that are light all through and the ones that are a
--- light blue; the two are told apart by how blue they are. 02-12-2026
local function count_model_pixels(picture)
    local middle_x, middle_y = picture.width // 2, picture.height // 2
    local left, top = middle_x - 80, middle_y - 80
    local ground_r, ground_g, ground_b = picture.pixel(left, top)
    local other, light, blue = 0, 0, 0
    for y = top, top + 139 do
        for x = left, left + 159 do
            local r, g, b = picture.pixel(x, y)
            if math.abs(r - ground_r) > 30 or math.abs(g - ground_g) > 30
                    or math.abs(b - ground_b) > 30 then
                other = other + 1
                if b > 200 and b <= r + 40 then
                    light = light + 1
                elseif b > 200 then
                    blue = blue + 1
                end
            end
        end
    end
    return other, light, blue
end

--- Lets Recoil's camera look at the commander through a narrow angle of view, saves that
--- frame, and checks that the model of the commander, which the game draws itself with its
--- own shader program, stands in the middle of the window: an area of some thousand pixels
--- that are not ground, with the light plates and the blue stripes of its texture. It checks
--- that the commander stands on the ground of bar-like and that the game's ring around it
--- lies where the camera of the scene puts it. The model reads the store of the transforms
--- of all units, which is kept on the card and written in parts, so the store is checked to
--- be written in small parts once the match runs. 01-12-2026
local function check_units(game)
    vc.recoil_setting("CamSpringFOV", NEAR_VIEW)
    local path = vc.app_root() .. "/test_run/bar_gl_units.ppm"
    local after_path = vc.app_root() .. "/test_run/bar_gl_units_after.ppm"
    --- Recoil's camera glides to the near view by the clock, however many frames are
    --- drawn meanwhile, so the frames are saved once it rests. 02-12-2026
    harness.check(ground.wait_for_camera(game), "Recoil's camera comes to rest at the near view")
    harness.frames(game, 1, 0.016, path)
    harness.frames(game, 1, 0.016, after_path)
    local picture = harness.read_ppm(path)
    local own = own_commander(game)
    harness.check(own ~= nil, "the player has a commander")
    if own then
        ground.check_ring(game, picture, harness.read_ppm(after_path), own)
        ground.check_standing(game, picture, own)
    end
    local other, light, blue = count_model_pixels(picture)
    print(string.format("gl units: %d pixels in the middle differ from the ground, %d of "
            .. "them light and %d blue", other, light, blue))
    harness.check(other > 1500, "the model of the commander covers the middle of the window: "
            .. other .. " pixels differ from the ground")
    harness.check(blue > 100 and light + blue > 300, "the model shows its texture: " .. light
            .. " light pixels and " .. blue .. " light blue ones")
    local stats = read_frame_stats()
    harness.check(stats["writes into stores replayed over the run"] > 0,
            "writes into the stores of large blocks were replayed")
    harness.check(stats["store_bytes"] < 1024 * 1024,
            "a frame of the match writes the stores in small parts: " .. stats["store_bytes"]
            .. " bytes")
    harness.check(stats["draws passed over for the place of a block in its store over the run"]
            == 0, "no draw is passed over for the place of a block in its store")
    vc.recoil_setting("CamSpringFOV", USUAL_VIEW)
    harness.frames(game, 2, 0.016)
end

--- Gives Recoil the camera that looks at the whole map from above, which stands at one place
--- whatever the game did with the usual camera, and saves that frame. It checks that the
--- grid of the ground of bar-like is drawn in it where Recoil's view puts it, and, at the
--- edges of the map, that the scene of bar-like and the game's own drawing agree on where a
--- place is and on what lies before what. Recoil gets its usual camera back afterwards.
--- 01-12-2026
local function check_overview(game)
    vc.recoil_setting("CamModeName", OVERVIEW_CAMERA)
    harness.check(ground.wait_for_camera(game), "Recoil's camera comes to rest above the map")
    local path = vc.app_root() .. "/test_run/bar_gl_overview.ppm"
    harness.frames(game, 1, 0.016, path)
    local picture = harness.read_ppm(path)
    ground.check_grid(game, picture, MAP_SIDE)
    ground.check_map_edge(game, picture, MAP_SIDE)
    vc.recoil_setting("CamModeName", USUAL_CAMERA)
    harness.check(ground.wait_for_camera(game), "Recoil's camera comes back to rest")
end

--- Runs some frames of the match and prints where the time of a frame went, as the mean of
--- each part in milliseconds, for the log of the test: the turn of Recoil's loop and the part
--- of it spent inside the OpenGL functions of the layer, the drawing of the frame of bar-like,
--- and of that the replay, with its steps, and the wait for the card. 01-12-2026
local function print_times(game)
    local names, sums = {}, {}
    local function add(name, milliseconds)
        if not sums[name] then
            names[#names + 1] = name
            sums[name] = 0
        end
        sums[name] = sums[name] + milliseconds
    end
    for _ = 1, TIMED_FRAMES do
        harness.frames(game, 1, 0.016)
        add("one turn of Recoil's loop", game.times.advance * 1000)
        add("drawing the frame of bar-like", game.times.render * 1000)
        add("the replay of OpenGL's frames", game.render.times.replay * 1000)
        add("handing the frame to the card", game.render.times.hand * 1000)
        add("waiting for the card", game.render.times.wait * 1000)
        for _, entry in ipairs(vc.gl_draw_stats()) do
            if entry[1]:find("^microseconds") and not entry[1]:find("over the run$") then
                add(entry[1]:gsub("^microseconds ", ""), entry[2] / 1000)
            end
        end
    end
    for _, name in ipairs(names) do
        print(string.format("gl time: %9.3f ms  %s", sums[name] / TIMED_FRAMES, name))
    end
end

--- Gives the window another size and checks that the swapchain and Recoil follow it within a
--- second's worth of frames, and that items are replayed at the new size. 01-12-2026
local function check_resize(game)
    vc.set_window_size(vc.window, RESIZED[1], RESIZED[2])
    local view, size
    for _ = 1, 60 do
        harness.frames(game, 1, 0.016)
        view, size = vc.recoil_view_size(), vc.swapchain_size(vc.swc)
        if view[1] == RESIZED[1] and size[1] == RESIZED[1] then
            break
        end
    end
    harness.check(size[1] == RESIZED[1] and size[2] == RESIZED[2],
            "the swapchain follows the window")
    check_view(game, "after the window changed its size")
    harness.frames(game, 30, 0.016, vc.app_root() .. "/test_run/bar_gl_resized.ppm")
    harness.check(game.render.gl_items > 0, "items of OpenGL are replayed at the new size")
end

--- Checks that a unit stands on the ground near the start of its team. 01-12-2026
local function check_unit(unit)
    local start = STARTS[unit.team]
    harness.check(start ~= nil, "unit " .. unit.id .. " belongs to one of the two teams")
    if not start then
        return
    end
    harness.check(unit.alive, "unit " .. unit.id .. " is alive")
    harness.check(math.abs(unit.y - GROUND_LEVEL) < 1,
            string.format("unit %d stands on the flat map: its y is %s", unit.id, unit.y))
    harness.check(math.abs(unit.x - start[1]) < 150 and math.abs(unit.z - start[2]) < 150,
            string.format("unit %d is near its team's start: it is at %s, %s", unit.id, unit.x,
                    unit.z))
    harness.check(unit.radius > 1 and unit.height > 1, "unit " .. unit.id .. " has a size")
end

--- Checks that the scene is drawn from the view Recoil draws its world from, and that this
--- view shows the player's commander inside the window. 01-12-2026
local function check_camera(game, unit)
    local cam = game.camera_ctl.cam
    harness.check(cam.given_view, "the camera of the scene sees through Recoil's view")
    local width, height = game.input.window_size()
    local place = cam:project(unit.x, unit.y, unit.z, width, height)
    harness.check(place[3] ~= 0 and place[1] > 0 and place[1] < width and place[2] > 0
            and place[2] < height, "Recoil's view shows the commander inside the window")
end

return function(game)
    --- The mouse of this test stays outside the window, so that it scrolls no camera and
    --- points at nothing. 01-12-2026
    harness.start(game).inside = false
    wait_for_match(game, STEPS)

    local units = game.world.things()
    harness.check(#units == 2, "the match has two units: it has " .. #units)
    for _, unit in ipairs(units) do
        check_unit(unit)
    end
    local own = own_commander(game)
    if own then
        check_camera(game, own)
    end
    harness.frames(game, 1, 0.016, vc.app_root() .. "/test_run/bar_scene.ppm")
    if vc.gl_layer_present() then
        --- The game keeps the view of a match for the next one, so the usual view is asked
        --- for, whatever a match before left. 01-12-2026
        vc.recoil_setting("CamSpringFOV", USUAL_VIEW)
        check_view(game, "from the start")
        check_replay(game)
        print_times(game)
        check_units(game)
        check_overview(game)
        check_resize(game)
    end
    return harness.passed()
end
