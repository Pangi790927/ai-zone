/**
 * @file sdl_standin.cpp
 * This file stands in for the functions of SDL through which RecoilEngine's windowed flavour
 * reaches its window, its display and its OpenGL context. Recoil gets no window of its own:
 * what it draws goes to the window of bar-like, and the stand-in tells Recoil that its window,
 * and the one display it stands on, have the size of that window. sdl_standin_input.cpp and
 * sdl_standin_cursor.cpp hold the rest of SDL that Recoil calls. Real SDL stays linked for
 * the sound devices only, and these definitions keep every other call from reaching it.
 * 01-12-2026
 */

#include "gl_layer.h"
#include "gl_layer/gl_fixed.h"

#include <SDL.h>
#include <SDL_syswm.h>

namespace {

/* The size Recoil is told its window has: the size of the window of bar-like, which the
program tells the layer. Until it does, the size is the one the window of bar-like opens with
in data/render.yaml. 01-12-2026 */
int window_width = 1280;
int window_height = 720;

/* The one window and the one OpenGL context that Recoil is handed; nothing is behind either.
01-12-2026 */
int window_stand_in;
int context_stand_in;

/* The attributes Recoil asked of its OpenGL context, which it reads back. 01-12-2026 */
const int ATTRIBUTE_COUNT = 64;
int attributes[ATTRIBUTE_COUNT];

void write_rect(SDL_Rect *rect) {
    rect->x = 0;
    rect->y = 0;
    rect->w = window_width;
    rect->h = window_height;
}

/* The display has the size of the window. Its refresh rate is given as unknown, because
Recoil does not show its frames itself: bar-like does. 01-12-2026 */
int write_mode(SDL_DisplayMode *mode) {
    mode->format = SDL_PIXELFORMAT_RGB24;
    mode->w = window_width;
    mode->h = window_height;
    mode->refresh_rate = 0;
    mode->driverdata = nullptr;
    return 0;
}

} // namespace

int gl_layer_present() {
    return 1;
}

void gl_layer_set_window_size(int width, int height) {
    window_width = width;
    window_height = height;
}

void gl_window_size(int *width, int *height) {
    *width = window_width;
    *height = window_height;
}

extern "C" {

int SDL_Init(Uint32) { return 0; }
int SDL_InitSubSystem(Uint32) { return 0; }
void SDL_QuitSubSystem(Uint32) {}
void SDL_Quit(void) {}
const char *SDL_GetError(void) { return "bar-like stands in for SDL"; }
SDL_bool SDL_SetHint(const char *, const char *) { return SDL_TRUE; }
void SDL_GetVersion(SDL_version *version) { SDL_VERSION(version); }
const char *SDL_GetCurrentVideoDriver(void) { return "bar-like"; }
void SDL_EnableScreenSaver(void) {}
void SDL_DisableScreenSaver(void) {}

SDL_Window *SDL_CreateWindow(const char *, int, int, int, int, Uint32) {
    return reinterpret_cast<SDL_Window *>(&window_stand_in);
}

void SDL_DestroyWindow(SDL_Window *) {}
void SDL_ShowWindow(SDL_Window *) {}
void SDL_MinimizeWindow(SDL_Window *) {}
void SDL_MaximizeWindow(SDL_Window *) {}
void SDL_RestoreWindow(SDL_Window *) {}
void SDL_SetWindowTitle(SDL_Window *, const char *) {}
void SDL_SetWindowIcon(SDL_Window *, SDL_Surface *) {}
void SDL_SetWindowMinimumSize(SDL_Window *, int, int) {}
void SDL_SetWindowPosition(SDL_Window *, int, int) {}
void SDL_SetWindowBordered(SDL_Window *, SDL_bool) {}
int SDL_SetWindowFullscreen(SDL_Window *, Uint32) { return 0; }
Uint32 SDL_GetWindowPixelFormat(SDL_Window *) { return SDL_PIXELFORMAT_RGB24; }
const char *SDL_GetPixelFormatName(Uint32) { return "SDL_PIXELFORMAT_RGB24"; }
int SDL_GetWindowDisplayIndex(SDL_Window *) { return 0; }

/* The window belongs to bar-like, so Recoil cannot give it another size; it reads the size
back and gets the real one. 01-12-2026 */
void SDL_SetWindowSize(SDL_Window *, int, int) {}

void SDL_GetWindowSize(SDL_Window *, int *width, int *height) {
    if (width)
        *width = window_width;
    if (height)
        *height = window_height;
}

void SDL_GetWindowPosition(SDL_Window *, int *x, int *y) {
    if (x)
        *x = 0;
    if (y)
        *y = 0;
}

int SDL_GetWindowBordersSize(SDL_Window *, int *top, int *left, int *bottom, int *right) {
    for (int *side : {top, left, bottom, right}) {
        if (side)
            *side = 0;
    }
    return 0;
}

/* The mouse is over Recoil's one window or over none. 01-12-2026 */
SDL_Window *SDL_GetMouseFocus(void) {
    const bool inside = (SDL_GetWindowFlags(nullptr) & SDL_WINDOW_MOUSE_FOCUS) != 0;
    return inside ? reinterpret_cast<SDL_Window *>(&window_stand_in) : nullptr;
}

/* There is no window of a window system behind Recoil's window. Recoil asks this before every
call it makes to X11 directly, and makes none when the answer is no. 01-12-2026 */
SDL_bool SDL_GetWindowWMInfo(SDL_Window *, SDL_SysWMinfo *) {
    return SDL_FALSE;
}

int SDL_GetNumVideoDisplays(void) { return 1; }
int SDL_GetNumDisplayModes(int) { return 1; }
const char *SDL_GetDisplayName(int) { return "bar-like"; }
int SDL_GetDesktopDisplayMode(int, SDL_DisplayMode *mode) { return write_mode(mode); }
int SDL_GetCurrentDisplayMode(int, SDL_DisplayMode *mode) { return write_mode(mode); }
int SDL_GetWindowDisplayMode(SDL_Window *, SDL_DisplayMode *mode) { return write_mode(mode); }
int SDL_GetDisplayMode(int, int, SDL_DisplayMode *mode) { return write_mode(mode); }

int SDL_GetDisplayBounds(int, SDL_Rect *rect) {
    if (!rect)
        return -1;
    write_rect(rect);
    return 0;
}

int SDL_GetDisplayUsableBounds(int display, SDL_Rect *rect) {
    return SDL_GetDisplayBounds(display, rect);
}

/* Writes the rectangle two rectangles share, and answers whether they share one. 01-12-2026 */
SDL_bool SDL_IntersectRect(const SDL_Rect *a, const SDL_Rect *b, SDL_Rect *result) {
    if (!a || !b || !result)
        return SDL_FALSE;
    const int left = SDL_max(a->x, b->x), right = SDL_min(a->x + a->w, b->x + b->w);
    const int top = SDL_max(a->y, b->y), bottom = SDL_min(a->y + a->h, b->y + b->h);
    *result = {left, top, right - left, bottom - top};
    return right > left && bottom > top ? SDL_TRUE : SDL_FALSE;
}

int SDL_GL_SetAttribute(SDL_GLattr attribute, int value) {
    if (attribute >= 0 && attribute < ATTRIBUTE_COUNT)
        attributes[attribute] = value;
    return 0;
}

int SDL_GL_GetAttribute(SDL_GLattr attribute, int *value) {
    *value = attribute >= 0 && attribute < ATTRIBUTE_COUNT ? attributes[attribute] : 0;
    return 0;
}

SDL_GLContext SDL_GL_CreateContext(SDL_Window *) { return &context_stand_in; }
void SDL_GL_DeleteContext(SDL_GLContext) {}
int SDL_GL_MakeCurrent(SDL_Window *, SDL_GLContext) { return 0; }
int SDL_GL_GetSwapInterval(void) { return 0; }
int SDL_GL_SetSwapInterval(int) { return 0; }

/* Recoil swaps its buffers when it has drawn a frame; the frame is then handed to the
renderer of bar-like, which shows it. 01-12-2026 */
void SDL_GL_SwapWindow(SDL_Window *) {
    gl_frame_swap();
}

} // extern "C"
