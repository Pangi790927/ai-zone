--- @file render.lua
--- This module draws a frame. The scene of bar-like is the ground of the world, drawn in
--- pieces around the camera, with a grid painted on it. In the program without the OpenGL
--- layer the scene is drawn straight into the window. In the program with the layer it is
--- drawn into a picture of its own, which the replay of OpenGL's recorded drawing puts into
--- the picture of OpenGL's window where that drawing asks for it, and that picture is then
--- shown, so that what RecoilEngine and the game draw and the scene share one picture and
--- one depth. The ground is drawn into two more pictures there, for the pictures a game
--- reads the ground from. A frame is handed to the card and not waited for: the card draws
--- it while the world makes its next step, and the next frame waits for it before it
--- records anything. The module uses the Vulkan objects that data/render.yaml declares.
--- 02-12-2026

local vc = require("virt_composer")
local world = require("scripts.world")

local render = {}

--- The colour the picture is cleared to, written the way a screen shows it (sRGB).
--- 02-12-2026
local CLEAR_COLOR = {0.07, 0.08, 0.10}

--- How many pixels wide a cell of a piece of the ground may be drawn before a finer piece
--- is taken in its place. A smaller number draws the ground finer and costs more triangles:
--- at 6 the card needs about half a millisecond more for a frame than at 12. 02-12-2026
local CELL_PIXELS = 12

--- The drawer of the ground in pieces, which init makes. 02-12-2026
local pieces = nil

--- True when the swapchain no longer matches its window, as happens when the window changes
--- size, and has to be made again before the next frame. 29-11-2026
local swc_stale = false

--- Answers the linear light of a colour channel written in sRGB, which is what the card clears
--- with; the fragment shader does the same for what it draws. 29-11-2026
local function to_linear(channel)
    if channel <= 0.04045 then
        return channel / 12.92
    end
    return ((channel + 0.055) / 1.055) ^ 2.4
end

--- How many draws of recorded OpenGL drawing the last frame replayed. 01-12-2026
render.gl_items = 0

--- How many seconds the last frame spent replaying recorded OpenGL drawing into the command
--- buffer, how many handing the frame to the card, and how many waiting until the card was
--- done with the frame before or, for a frame that is saved, with the frame itself.
--- 02-12-2026
render.times = {replay = 0, hand = 0, wait = 0}

--- init makes the drawer of the ground and the renderer of recorded OpenGL drawing. It is
--- called once, after the world was made and before the first frame. 02-12-2026
function render.init()
    vc.gl_draw_init(vc.dev, vc.cp, vc.rp,
            {vc.gl_window_vert, vc.gl_window_frag, vc.gl_scene_frag, vc.gl_ground_frag})
    pieces = vc.ground_pieces_create(vc.dev, world.ground())
end

--- ground_pieces answers the drawer of the ground in pieces, which tells what it chose for
--- the last frame. 02-12-2026
function render.ground_pieces()
    return pieces
end

--- Chooses the pieces of the ground the camera sees in a picture of a size, and has the
--- ones that are new asked from the ground and written to the card. The card must be done
--- with the frame before. 02-12-2026
local function choose_ground(cam, width, height)
    local grid = world.grid
    pieces:choose(cam, width / height, height, CELL_PIXELS,
            {grid.x, grid.z, grid.cell, grid.major})
end

--- Records the draws of the ground as the camera sees it, in its colours and with its
--- grid. 02-12-2026
local function draw_ground()
    pieces:draw(vc.cbuff, vc.pl_ground, vc.pl_lay)
end

--- Records the draws of the ground with the direction it faces in the place of its colour.
--- 02-12-2026
local function draw_ground_normals()
    pieces:draw(vc.cbuff, vc.pl_ground_normals, vc.pl_lay)
end

--- Draws the pictures that OpenGL's recorded drawing takes from bar-like, in the program
--- with the OpenGL layer: the scene, the ground alone, and the ground alone with its
--- directions. The scene is the ground and nothing else, so the first two pictures take the
--- same draws. In the program without the layer it draws nothing. 02-12-2026
--- @param clear  The colour the first two pictures are cleared to, as linear light.
local function draw_gl_pictures(clear)
    if not vc.gl_scene_begin(vc.cbuff, "scene", clear[1], clear[2], clear[3]) then
        return
    end
    draw_ground()
    vc.gl_scene_end(vc.cbuff)
    vc.gl_scene_begin(vc.cbuff, "ground", clear[1], clear[2], clear[3])
    draw_ground()
    vc.gl_scene_end(vc.cbuff)
    vc.gl_scene_begin(vc.cbuff, "normals", 0, 0, 0)
    draw_ground_normals()
    vc.gl_scene_end(vc.cbuff)
end

--- Makes the swapchain again, at the size the window has now, when it was found stale.
--- 29-11-2026
local function refresh_swapchain()
    if swc_stale then
        vc.device_wait_handle(vc.dev)
        vc.swapchain_rebuild(vc.swc, vc.rp, {vc.pl_ground, vc.pl_ground_normals}, vc.fbs)
        swc_stale = false
    end
end

--- Takes the next picture to draw on. It answers nil when the swapchain had none to give, which
--- the next frame mends by making the swapchain again. 29-11-2026
local function acquire_image()
    local got = vc.acquire_image(vc.swc, vc.img_sem)
    if got[2] ~= 0 then
        swc_stale = true
    end
    if got[1] < 0 then
        return nil
    end
    return got[1]
end

--- True from the moment a frame is handed to the card until the card was waited for.
--- 02-12-2026
local card_busy = false

--- Waits until the card is done with the frame that was handed to it last, when it was not
--- waited for yet. Nothing the card draws that frame with may be written, made again or
--- let go before. 02-12-2026
local function await_card()
    if not card_busy then
        return
    end
    local before = vc.time()
    vc.wait_fences({vc.fence}, true, -1)
    vc.reset_fences({vc.fence})
    card_busy = false
    render.times.wait = vc.time() - before
end

--- Sends the recorded frame to the card and shows it. The card is not waited for: it draws
--- the frame while the world makes its next step, and the next frame waits for it before
--- it records anything. 02-12-2026
local function submit_and_present(img)
    local before = vc.time()
    vc.submit_cmdbuff({{vc.img_sem, vc.VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT}},
            vc.cbuff, vc.fence, {vc.draw_sem})
    card_busy = true
    if vc.present_image(vc.swc, {vc.draw_sem}, img) then
        swc_stale = true
    end
    render.times.hand = vc.time() - before
end

--- frame draws one frame and shows it. 29-11-2026
--- @param cam        The camera the world is drawn from.
--- @param shot_path  When given, the frame is also saved to this path as a PPM picture.
function render.frame(cam, shot_path)
    local size = vc.window_size(vc.window)
    local width, height = size[1], size[2]
    --- A window without any area, such as a minimised one, has nothing to draw on. 29-11-2026
    if width == 0 or height == 0 then
        return
    end
    render.times.wait = 0
    await_card()
    --- The pieces are written to the card while it draws nothing. 02-12-2026
    choose_ground(cam, width, height)
    refresh_swapchain()
    local img = acquire_image()
    if not img then
        return
    end
    local clear = {to_linear(CLEAR_COLOR[1]), to_linear(CLEAR_COLOR[2]),
            to_linear(CLEAR_COLOR[3])}
    vc.cbuff:begin(vc.VK_COMMAND_BUFFER_USAGE_NONE)
    vc.cbuff:set_line_width(1.0)
    --- In the program with the OpenGL layer the scene goes into the pictures that OpenGL's
    --- drawing takes it from. 02-12-2026
    draw_gl_pictures(clear)
    --- What OpenGL recorded goes into pictures of its own, in render passes of their own, so
    --- it is replayed before the render pass of the swapchain begins. 01-12-2026
    local before = vc.time()
    render.gl_items = vc.gl_replay(vc.cbuff)
    render.times.replay = vc.time() - before
    vc.begin_rpass_clear(vc.cbuff, vc.fbs, img, clear[1], clear[2], clear[3])
    --- The window shows the picture of OpenGL's window, which holds the scene. Where there is
    --- no such picture, the scene is drawn into the window itself. 01-12-2026
    if not vc.gl_window_draw(vc.cbuff) then
        draw_ground()
    end
    vc.cbuff:end_rpass()
    if shot_path then
        vc.cbuff:copy_swc_img_to_buff(vc.swc, img, vc.shot_buff)
    end
    --- The composer binds the command buffer's `end` under this name, since `end` is a word of
    --- the Lua language. 29-11-2026
    vc.cbuff:end_begin()

    submit_and_present(img)
    --- A saved frame is read back from the card, so it is waited for at once. 02-12-2026
    if shot_path then
        await_card()
        vc.save_ppm(shot_path, vc.swc, vc.shot_buff)
    end
end

--- stop lets go of what init made beyond the objects of the config. It is called once, after
--- the last frame, when the device is idle. 01-12-2026
function render.stop()
    vc.gl_draw_stop()
end

return render
