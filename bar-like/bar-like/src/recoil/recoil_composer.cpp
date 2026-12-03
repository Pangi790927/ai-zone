/**
 * @file recoil_composer.cpp
 * This file starts, steps and stops RecoilEngine's application for bar-like, and reads its
 * units. Together its three first functions do what the `Run` of Recoil's SpringApp does, cut
 * into pieces, so that the loop is the one of bar-like and not Recoil's. It is compiled as a
 * file of RecoilEngine is, with Recoil's own switches, because it reads Recoil's headers.
 * 01-12-2026
 */

#include "bar_like_map.h"
#include "bar_like_view.h"
#include "gl_layer.h"

#include <clocale>
#include <csignal>
#include <memory>

#include "Game/Camera/CameraController.h"
#include "Game/CameraHandler.h"
#include "Game/Game.h"
#include "Game/GameSetup.h"
#include "Game/GlobalUnsynced.h"
#include "Rendering/Env/ISky.h"
#include "Rendering/GlobalRendering.h"
#include "Sim/Misc/GlobalSynced.h"
#include "Sim/Units/CommandAI/CommandAI.h"
#include "Sim/Units/Unit.h"
#include "Sim/Units/UnitHandler.h"
#include "System/Config/ConfigHandler.h"
#include "System/Input/InputHandler.h"
#include "System/LoadSave/LoadSaveHandler.h"
#include "System/Log/ILog.h"
#include "System/Platform/CrashHandler.h"
#include "System/Platform/Threading.h"
#include "System/Platform/Watchdog.h"
#include "System/Platform/errorhandler.h"
#include "System/SpringApp.h"
#include "System/SpringExitCode.h"

namespace {

/* Recoil's application, and the command line it was made with, which it keeps pointing into.
01-12-2026 */
std::unique_ptr<SpringApp> app;
std::vector<std::string> arg_texts;
std::vector<char*> arg_pointers;

/* Set when the player presses Ctrl-C. Recoil's own answer to Ctrl-C asks its window system to
quit, which the build without a window does not pass on, and then forces the exit; ours lets
the next step end the loop instead, so that Recoil is shut down in order. 01-12-2026 */
volatile std::sig_atomic_t interrupted = 0;

void on_interrupt(int) {
    interrupted = 1;
}

/* Keeps the command line, with the program's name ahead of the arguments. 01-12-2026 */
void keep_args(const std::vector<std::string>& args) {
    arg_texts.assign(1, "bar-like");
    arg_texts.insert(arg_texts.end(), args.begin(), args.end());
    arg_pointers.clear();
    for (std::string& text : arg_texts)
        arg_pointers.push_back(text.data());
}

/* Reports an error that another thread of Recoil left behind, as `Run` does after its loop.
01-12-2026 */
void report_thread_error() {
    const Threading::Error* error = Threading::GetThreadErrorC();
    if (error->Empty())
        return;
    Threading::Error shown;
    strncat(shown.caption, error->caption, sizeof(shown.caption) - 1);
    strncat(shown.message, "[thread::error::run] ", sizeof(shown.message) - 1);
    strncat(shown.message, error->message, sizeof(shown.message) - 1);
    ErrorMessageBox(shown.message, shown.caption, error->flags);
}

} // namespace

int recoil_start(const std::vector<std::string>& args, const recoil_map_t& map) {
    /* Recoil reads numbers from text with the functions of C, which follow the locale.
    30-11-2026 */
    setlocale(LC_ALL, "C");

    Threading::DetectCores();
    Threading::SetMainThread();

    bar_like_give_map(map);
    keep_args(args);
    app = std::make_unique<SpringApp>((int)arg_pointers.size(), arg_pointers.data());

    CrashHandler::Install();
    std::signal(SIGINT, on_interrupt);

    try {
        if ((gu->globalQuit = !app->Init() || gu->globalQuit))
            spring::exitCode = spring::EXIT_CODE_NOINIT;
    } CATCH_SPRING_ERRORS
    return gu->globalQuit ? -1 : 0;
}

int recoil_step() {
    if (!app)
        return -1;
    try {
        if (interrupted)
            gu->globalQuit = true;
        if (gu->globalQuit)
            return 0;

        Watchdog::ClearTimer(WDT_MAIN);
        input.PushEvents();
        /* A save that was asked for is written between two steps. 01-12-2026 */
        ILoadSaveHandler::CreateSave(std::move(globalSaveFileData));

        if (gu->globalReload)
            app->Reload(gameSetup->reloadScript);
        else
            gu->globalQuit = (!app->Update() || gu->globalQuit);
    } CATCH_SPRING_ERRORS
    /* One turn of Recoil's loop draws one frame, so the OpenGL calls it made are the calls of
    one frame. 01-12-2026 */
    gl_layer_frame_end();
    return gu->globalQuit ? 0 : 1;
}

int recoil_stop() {
    if (!app)
        return -1;
    report_thread_error();
    try {
        SpringApp::Kill(true);
    } CATCH_SPRING_ERRORS
    /* Recoil made its last OpenGL calls while it shut down. In the program without the OpenGL
    layer of bar-like there are no counts to write, and the call does nothing. 01-12-2026 */
    gl_layer_write_counts();

    const Threading::Error* error = Threading::GetThreadErrorC();
    if (!error->Empty())
        LOG_L(L_ERROR, "[bar-like] a thread of Recoil failed while it shut down: %s",
                error->message);

    CrashHandler::Remove();
    app.reset();
    return spring::exitCode;
}

int recoil_set_setting(const std::string& key, const std::string& value) {
    if (!app || configHandler == nullptr)
        return -1;
    /* The third argument puts the value over the settings read from the file, where it is
    never saved. 01-12-2026 */
    configHandler->SetString(key, value, true);
    LOG("[bar-like] the setting %s is %s for this run", key.c_str(),
            configHandler->GetString(key).c_str());
    return 0;
}

int recoil_set_fog(double start, double end) {
    const auto& sky = ISky::GetSky();
    if (!app || sky == nullptr)
        return -1;
    /* These are what Spring.SetAtmosphere changes for the same two numbers. 02-12-2026 */
    sky->fogStart = (float)start;
    sky->fogEnd = (float)end;
    sky->SetUpdated();
    return 0;
}

int recoil_look_at(double x, double z) {
    if (!app || game == nullptr || !game->IsDoneLoading() || camHandler == nullptr)
        return -1;
    /* These are what Spring.SetCameraTarget does for a place and no time on the way.
    02-12-2026 */
    const float3 place((float)x, bar_like_view_height((float)x, (float)z), (float)z);
    camHandler->GetCurrentController().SetPos(place);
    camHandler->CameraTransition(0.0f);
    return 0;
}

int recoil_window_resized() {
    if (!app)
        return -1;
    /* This is the event SDL sends when a window got another size. Recoil's handler of it
    reads the size anew, through the stand-in for SDL of the OpenGL layer. 01-12-2026 */
    SDL_Event event = {};
    event.type = SDL_WINDOWEVENT;
    event.window.event = SDL_WINDOWEVENT_SIZE_CHANGED;
    try {
        input.PushEvent(event);
    } CATCH_SPRING_ERRORS
    return 0;
}

void recoil_view_size(int *width, int *height) {
    *width = app && globalRendering ? globalRendering->viewSizeX : 0;
    *height = app && globalRendering ? globalRendering->viewSizeY : 0;
}

int recoil_frame() {
    if (!app || game == nullptr || !game->IsDoneLoading())
        return -1;
    return gs->frameNum;
}

void recoil_read_units(std::vector<recoil_unit_state_t>* units) {
    units->clear();
    if (!app || game == nullptr || !game->IsDoneLoading())
        return;
    for (const CUnit* unit : unitHandler.GetActiveUnits()) {
        units->push_back({unit->id, unit->team, unit->pos.x, unit->pos.y, unit->pos.z,
                unit->radius, unit->height, unit->beingBuilt,
                (int)unit->commandAI->commandQue.size()});
    }
}
