--- @file play.lua
--- This test plays a match of Beyond All Reason with the scripted keyboard and mouse of the
--- harness, which reach RecoilEngine the way real ones do. Its start script,
--- data/recoil/bar_play.txt, is the one of the flat map with cheating switched on and three
--- small units given to the player beside the commander. The checks are in
--- tests/bar_play.lua; after each of them a frame is saved under test_run/. The keyboard and
--- the mouse reach Recoil through the OpenGL layer, which stands in for Recoil's window
--- system, so in the program without the layer the test only checks that the match starts.
--- 01-12-2026

local vc = require("virt_composer")
local harness = require("tests.harness")
local play = require("tests.bar_play")

return function(game)
    local script = harness.start(game)
    play.start(game, script)
    if not vc.gl_layer_present() then
        return harness.passed()
    end
    play.check_window(game)
    play.check_camera(game, script)
    play.check_middle_button(game, script)
    play.check_selecting(game, script)
    play.check_order(game, script)
    play.check_build(game, script)
    play.check_keys(game, script)
    play.check_text(game, script)
    play.check_rml_menu(game, script)
    play.check_leaving(game, script)
    return harness.passed()
end
