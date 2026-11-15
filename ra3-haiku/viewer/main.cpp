/*! @file main.cpp
 * The viewer: a window that shows, live, the world view the game serves, to check by eye that
 * what the game hands out is what the player sees in the game.
 *
 * Core: viewer.exe [host [port [game folder]]]. Without arguments it connects to 127.0.0.1 at
 * VIEW_CLIENT_DEFAULT_PORT and takes the game's folder from the registry, where Zero Hour's
 * installer wrote it.
 * Detail: one thread and one colib pool. The link to the game and the frames are two coroutines
 * of that pool; the frames' coroutine draws one frame and sleeps a few milliseconds, which is
 * when the link reads. Closing the window stops the pool.
 * @date 14-11-2026 */

#define STB_IMAGE_IMPLEMENTATION

#include "portraits.h"
#include "view_client.h"
#include "view_draw.h"

#include "co_utils.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include <GLFW/glfw3.h>

#include <cstdlib>
#include <filesystem>
#include <string>

#define VIEWER_FRAME_PAUSE_MS   4
#define VIEWER_GAME_KEY         "SOFTWARE\\Electronic Arts\\EA Games\\" \
                                "Command and Conquer Generals Zero Hour"

/* Everything the viewer holds while it runs. 14-11-2026 */
struct viewer_t {
    GLFWwindow *window = nullptr;
    view_client_t client;
    portraits_t portraits;
    view_scene_t scene;
};

/* Answers the folder Zero Hour is installed in, as its installer wrote it into the 32 bit
registry, or an empty text when it is not there. 14-11-2026 */
static std::string game_dir_from_registry() {
    char path[MAX_PATH] = {};
    DWORD size = sizeof(path);
    LSTATUS ret = RegGetValueA(HKEY_LOCAL_MACHINE, VIEWER_GAME_KEY, "installpath",
            RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY, nullptr, path, &size);
    return ret == ERROR_SUCCESS ? std::string(path) : std::string();
}

/* Answers the path of the units' models: unit_models.txt in the folder above the program's,
where the build leaves the program one folder under the sources. 15-11-2026 */
static std::string models_path() {
    char program[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, program, sizeof(program));
    std::filesystem::path sources = std::filesystem::path(program).parent_path().parent_path();
    return (sources / "unit_models.txt").string();
}

static int open_window(viewer_t &viewer) {
    if (!glfwInit())
        return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    viewer.window = glfwCreateWindow(1500, 900, "Zero Hour world view", nullptr, nullptr);
    if (!viewer.window)
        return -1;
    glfwMakeContextCurrent(viewer.window);
    glfwSwapInterval(1);

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(viewer.window, true);
    ImGui_ImplOpenGL3_Init("#version 130");
    return 0;
}

static void close_window(viewer_t &viewer) {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(viewer.window);
    glfwTerminate();
}

static void draw_frame(viewer_t &viewer) {
    glfwPollEvents();
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    view_draw(viewer.client, viewer.portraits, viewer.scene);

    ImGui::Render();
    int width = 0, height = 0;
    glfwGetFramebufferSize(viewer.window, &width, &height);
    glViewport(0, 0, width, height);
    glClearColor(0.08f, 0.08f, 0.08f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(viewer.window);
}

/* Draws frames until the window is closed, then stops the pool. 14-11-2026 */
static co::task_t frames(viewer_t &viewer) {
    while (!glfwWindowShouldClose(viewer.window)) {
        draw_frame(viewer);
        co_await co::sleep_ms(VIEWER_FRAME_PAUSE_MS);
    }
    co_await co::force_stop(0);
    co_return 0;
}

int main(int argc, char const *argv[]) {
    viewer_t viewer;
    if (argc > 1)
        viewer.client.host = argv[1];
    if (argc > 2)
        viewer.client.port = (uint16_t)atoi(argv[2]);
    std::string game_dir = argc > 3 ? argv[3] : game_dir_from_registry();

    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        DBG("WSAStartup failed");
        return -1;
    }
    if (open_window(viewer) < 0) {
        DBG("The window could not be opened");
        return -1;
    }
    int archives = portraits_open(viewer.portraits, game_dir);
    viewer.scene.models.path = models_path();
    DBG("game folder [%s]: %d archives, %d files", game_dir.c_str(), archives,
            (int)viewer.portraits.archives.by_name.size());

    auto pool = co::create_pool();
    pool->sched(CO_REG(view_client_run(viewer.client)));
    pool->sched(CO_REG(frames(viewer)));
    co::run_e ret = pool->run();

    close_window(viewer);
    return ret == co::RUN_OK || ret == co::RUN_STOPPED ? 0 : -1;
}
