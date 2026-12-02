--- @file render.lua
--- This module draws a frame of the game. The scene is the ground, a surface with a grid on
--- it, the boxes the world asks for and the selection rectangle. In a program without the
--- OpenGL layer the scene is drawn straight into the window. In the program with the layer
--- it is drawn into a picture of its own, which the replay of OpenGL's recorded drawing puts
--- into the picture of OpenGL's window where that drawing asks for it, and that picture is
--- then shown, so that what RecoilEngine and the game draw and the scene share one picture
--- and one depth. The ground is drawn alone into two more pictures there, for the pictures a
--- game reads the ground from. A frame is handed to the card and not waited for: the card
--- draws it while the world makes its next step, and the next frame waits for it before it
--- records anything. The module uses the Vulkan objects that data/render.yaml declares.
--- 02-12-2026

local vc = require("virt_composer")
local world = require("scripts.world")
local troops = require("scripts.troops")

local render = {}

--- The colour the picture is cleared to, and the colour of the selection rectangle, both
--- written the way a screen shows them (sRGB). 29-11-2026
local CLEAR_COLOR = {0.07, 0.08, 0.10}
local RECT_COLOR = {0.4, 1.0, 0.5}

--- The part of its distance from the eye by which a line of the grid is drawn nearer than
--- the surface of the ground it lies on, so that the surface does not hide it. 02-12-2026
local GRID_NEARER = 0.01

--- The push constants of a draw are a matrix of 64 bytes and then a tint of 16. 29-11-2026
local PUSH_TINT_OFFSET = 64
local PUSH_SIZE = 80

--- Where each shape sits in the vertex buffer: name -> {offset = bytes, count = vertices}.
--- 29-11-2026
local meshes = {}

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

--- Writes one shape into the staging block, copies it to the card after the shapes already
--- there, and remembers where it went. `fill` is the function that writes the shape. 29-11-2026
local function upload_mesh(name, next_offset, fill)
    local staging = vc.mesh_staging
    local count = fill(staging:data(), staging:size())
    local bytes = count * vc.shape_vertex_size()
    vc.copy_from_cpu_to_gpu(vc.cp, vc.mesh_vbuff, staging:data(), bytes, next_offset)
    meshes[name] = {offset = next_offset, count = count}
    return next_offset + bytes
end

--- How many draws of recorded OpenGL drawing the last frame replayed. 01-12-2026
render.gl_items = 0

--- How many seconds the last frame spent replaying recorded OpenGL drawing into the command
--- buffer, how many handing the frame to the card, and how many waiting until the card was
--- done with the frame before or, for a frame that is saved, with the frame itself.
--- 02-12-2026
render.times = {replay = 0, hand = 0, wait = 0}

--- init copies the shapes the game draws to the card and makes the renderer of recorded OpenGL
--- drawing. It is called once, after the world was made and before the first frame.
--- 01-12-2026
function render.init()
    vc.gl_draw_init(vc.dev, vc.cp, vc.rp,
            {vc.gl_window_vert, vc.gl_window_frag, vc.gl_scene_frag, vc.gl_ground_frag})
    local offset = 0
    local grid = world.grid()
    local fill = world.ground_colour() or CLEAR_COLOR
    offset = upload_mesh("grid", offset, function(ptr, cap)
        return vc.grid_mesh(ptr, cap, grid.x, grid.z, grid.half_cells, grid.cell,
                world.ground())
    end)
    offset = upload_mesh("ground", offset, function(ptr, cap)
        return vc.ground_mesh(ptr, cap, grid.x, grid.z, grid.half_cells, grid.cell,
                world.ground(), fill[1], fill[2], fill[3])
    end)
    offset = upload_mesh("ground_normals", offset, function(ptr, cap)
        return vc.ground_normal_mesh(ptr, cap, grid.x, grid.z, grid.half_cells, grid.cell,
                world.ground())
    end)
    offset = upload_mesh("cube", offset, vc.cube_mesh)
    offset = upload_mesh("square", offset, vc.square_mesh)
end

--- Records the draw of one shape with the matrix already written in the push block and the
--- given tint. 29-11-2026
local function draw_mesh(pipeline, name, tint)
    local mesh = meshes[name]
    local push = vc.push_data:data()
    vc.write_f32(push, PUSH_TINT_OFFSET, {tint[1], tint[2], tint[3], 1.0})
    vc.cbuff:push_consts(vc.pl_lay, vc.VK_SHADER_STAGE_VERTEX_BIT, 0, PUSH_SIZE, push)
    vc.cbuff:bind_vert_buffs(0, {{vc.mesh_vbuff, mesh.offset}})
    vc.cbuff:draw(pipeline, mesh.count)
end

--- Records the draws of the ground as the camera sees it: its surface, and over it the
--- lines of its grid, a little nearer to the eye. 02-12-2026
local function draw_ground(cam, aspect)
    local push = vc.push_data:data()
    cam:write_mvp(push, aspect, 0, 0, 0, 1, 1, 1)
    draw_mesh(vc.pl_tris, "ground", {1, 1, 1})
    cam:write_nearer_mvp(push, aspect, GRID_NEARER)
    draw_mesh(vc.pl_lines, "grid", {1, 1, 1})
end

--- Records the draw of the surface of the ground with the direction it faces in the place
--- of its colour. 02-12-2026
local function draw_ground_normals(cam, aspect)
    cam:write_mvp(vc.push_data:data(), aspect, 0, 0, 0, 1, 1, 1)
    draw_mesh(vc.pl_tris, "ground_normals", {1, 1, 1})
end

--- Records the draws of the ground and of every box the world asks for, as the camera sees
--- them. A box has the colour of its thing's team or of the selection. 02-12-2026
local function draw_world(cam, aspect)
    local push = vc.push_data:data()
    draw_ground(cam, aspect)
    for _, thing in ipairs(world.boxes()) do
        local wide, tall = world.size(thing)
        cam:write_mvp(push, aspect, thing.x, thing.y, thing.z, wide, tall, wide)
        draw_mesh(vc.pl_tris, "cube", troops.color(thing))
    end
end

--- Records the draw of the selection rectangle, given as {left, top, right, bottom}. 29-11-2026
local function draw_rect(rect, width, height)
    vc.write_rect_mvp(vc.push_data:data(), rect[1], rect[2], rect[3], rect[4], width, height)
    draw_mesh(vc.pl_lines, "square", RECT_COLOR)
end

--- Records the draws of the scene into the render pass that is open: the world, and the
--- selection rectangle when there is one. 01-12-2026
local function draw_scene(cam, rect, width, height)
    draw_world(cam, width / height)
    if rect then
        draw_rect(rect, width, height)
    end
end

--- Draws the pictures that OpenGL's recorded drawing takes from bar-like, in the program
--- with the OpenGL layer: the whole scene, the ground alone, and the ground alone with its
--- directions. In a program without the layer it draws nothing. 02-12-2026
--- @param clear  The colour the first two pictures are cleared to, as linear light.
local function draw_gl_pictures(cam, rect, width, height, clear)
    if not vc.gl_scene_begin(vc.cbuff, "scene", clear[1], clear[2], clear[3]) then
        return
    end
    draw_scene(cam, rect, width, height)
    vc.gl_scene_end(vc.cbuff)
    vc.gl_scene_begin(vc.cbuff, "ground", clear[1], clear[2], clear[3])
    draw_ground(cam, width / height)
    vc.gl_scene_end(vc.cbuff)
    vc.gl_scene_begin(vc.cbuff, "normals", 0, 0, 0)
    draw_ground_normals(cam, width / height)
    vc.gl_scene_end(vc.cbuff)
end

--- Makes the swapchain again, at the size the window has now, when it was found stale.
--- 29-11-2026
local function refresh_swapchain()
    if swc_stale then
        vc.device_wait_handle(vc.dev)
        vc.swapchain_rebuild(vc.swc, vc.rp, {vc.pl_lines, vc.pl_tris}, vc.fbs)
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
--- @param rect       The selection rectangle as {left, top, right, bottom}, or nil for none.
--- @param shot_path  When given, the frame is also saved to this path as a PPM picture.
function render.frame(cam, rect, shot_path)
    local size = vc.window_size(vc.window)
    local width, height = size[1], size[2]
    --- A window without any area, such as a minimised one, has nothing to draw on. 29-11-2026
    if width == 0 or height == 0 then
        return
    end
    render.times.wait = 0
    await_card()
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
    draw_gl_pictures(cam, rect, width, height, clear)
    --- What OpenGL recorded goes into pictures of its own, in render passes of their own, so
    --- it is replayed before the render pass of the swapchain begins. 01-12-2026
    local before = vc.time()
    render.gl_items = vc.gl_replay(vc.cbuff)
    render.times.replay = vc.time() - before
    vc.begin_rpass_clear(vc.cbuff, vc.fbs, img, clear[1], clear[2], clear[3])
    --- The window shows the picture of OpenGL's window, which holds the scene. Where there is
    --- no such picture, the scene is drawn into the window itself. 01-12-2026
    if not vc.gl_window_draw(vc.cbuff) then
        draw_scene(cam, rect, width, height)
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
