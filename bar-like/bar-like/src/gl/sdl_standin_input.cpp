/**
 * @file sdl_standin_input.cpp
 * This file stands in for the functions of SDL through which RecoilEngine's windowed flavour
 * reaches the mouse and the event queue. The window of bar-like tells it what its mouse did
 * and how the window stands, through the functions of gl_layer/gl_devices.h; the file keeps
 * the state SDL would keep of them, makes SDL's events of them, and hands those to Recoil
 * when Recoil asks. What Recoil asks SDL to do to the mouse is kept as a wish for the owner
 * of the window. sdl_standin.cpp holds the window and the display, sdl_standin_keyboard.cpp
 * the keyboard, and sdl_standin_cursor.cpp the cursor, the clipboard and SDL's pictures.
 * 01-12-2026
 */

#include "gl_layer/gl_devices.h"
#include "gl_layer/gl_fixed.h"
#include "gl_layer/sdl_standin.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>

#include <SDL.h>

namespace {

/* Recoil reaches SDL from more than one thread while a match loads, so the mouse and the
window are read and written under one lock, and the queue under another, which is taken
last. 01-12-2026 */
std::mutex devices_lock;
std::mutex events_lock;

/* The events Recoil has not asked for yet, oldest first. 01-12-2026 */
std::deque<SDL_Event> events;

/* Whether the window holds the keyboard and whether the mouse is over it. 01-12-2026 */
bool focused = false;
bool mouse_inside = false;

/* The count of clicks SDL keeps for one button. 01-12-2026 */
struct clicks_t {
    Uint32 last_time = 0;
    int last_x = 0;
    int last_y = 0;
    Uint8 count = 0;
};

/* The mouse as SDL keeps it. `x` and `y` are the place SDL reports; `told_x` and `told_y` are
the place the window last told, from which the way of the next motion is counted. The two
differ while the motion is relative, when SDL's place stays inside the window. 01-12-2026 */
struct mouse_t {
    int x = 0;
    int y = 0;
    int told_x = 0;
    int told_y = 0;
    bool placed = false;
    Uint32 buttons = 0;
    int way_x = 0;      /* The way gone since SDL_GetRelativeMouseState last asked. 01-12-2026 */
    int way_y = 0;
    double wheel_x = 0; /* The parts of a notch of the wheel not yet handed on. 01-12-2026 */
    double wheel_y = 0;
    clicks_t clicks[6];
} mouse;

/* What Recoil last asked of the mouse and the keyboard of its window. 01-12-2026 */
gl_pointer_wish_t wish;

/* Presses of one button count as one more click when they follow within this many
milliseconds and within this many pixels, as in SDL. 01-12-2026 */
const Uint32 DOUBLE_CLICK_TIME = 500;
const int DOUBLE_CLICK_REACH = 32;

/* Answers the milliseconds since the first call, which stand for SDL's ticks. 01-12-2026 */
Uint32 ticks() {
    static const auto start = std::chrono::steady_clock::now();
    const auto passed = std::chrono::steady_clock::now() - start;
    return (Uint32)std::chrono::duration_cast<std::chrono::milliseconds>(passed).count();
}

/* Puts an event at the end of the queue, with the time SDL would give it. 01-12-2026 */
void queue_event(SDL_Event event) {
    std::lock_guard<std::mutex> guard(events_lock);
    event.common.timestamp = ticks();
    events.push_back(event);
}

/* Queues an event of the window, such as the gain of the keyboard. 01-12-2026 */
void queue_window_event(Uint8 what) {
    SDL_Event event = {};
    event.type = SDL_WINDOWEVENT;
    event.window.windowID = 1;
    event.window.event = what;
    queue_event(event);
}

/* Counts a press of a button at the mouse's place into the clicks of that button, and answers
the count. 01-12-2026 */
Uint8 count_click(clicks_t &clicks) {
    const Uint32 now = ticks();
    const bool late = now - clicks.last_time > DOUBLE_CLICK_TIME;
    const bool away = std::abs(mouse.x - clicks.last_x) > DOUBLE_CLICK_REACH
            || std::abs(mouse.y - clicks.last_y) > DOUBLE_CLICK_REACH;
    if (late || away)
        clicks.count = 0;
    clicks.last_time = now;
    clicks.last_x = mouse.x;
    clicks.last_y = mouse.y;
    if (clicks.count < 255)
        clicks.count++;
    return clicks.count;
}

/* Moves the place SDL reports by the way the mouse went. While the motion is relative the
place stays inside the window. 01-12-2026 */
void move_mouse(int x, int y, int way_x, int way_y) {
    if (!wish.relative) {
        mouse.x = x;
        mouse.y = y;
        return;
    }
    int width = 0, height = 0;
    gl_window_size(&width, &height);
    mouse.x = std::clamp(mouse.x + way_x, 0, std::max(width - 1, 0));
    mouse.y = std::clamp(mouse.y + way_y, 0, std::max(height - 1, 0));
}

/* Asks the owner of the window to put the mouse at a place, which is SDL's place from then
on. 01-12-2026 */
void wish_warp(int x, int y) {
    mouse.x = mouse.told_x = x;
    mouse.y = mouse.told_y = y;
    mouse.placed = true;
    wish.warps++;
    wish.warp_x = x;
    wish.warp_y = y;
}

/* Answers whether an event is of one of the kinds from `first` to `last`. 01-12-2026 */
bool in_kinds(const SDL_Event &event, Uint32 first, Uint32 last) {
    return event.type >= first && event.type <= last;
}

/* Takes up to `count` events of the kinds from `first` to `last` out of the queue, oldest
first, writes them to `taken` when it is given, and answers how many there were.
01-12-2026 */
int take_events(SDL_Event *taken, int count, Uint32 first, Uint32 last, bool remove) {
    std::lock_guard<std::mutex> guard(events_lock);
    int found = 0;
    for (auto at = events.begin(); at != events.end() && found < count;) {
        if (!in_kinds(*at, first, last)) {
            ++at;
            continue;
        }
        if (taken)
            taken[found] = *at;
        found++;
        at = remove ? events.erase(at) : at + 1;
    }
    return found;
}

} // namespace

void gl_devices_mouse_at(int x, int y) {
    std::lock_guard<std::mutex> guard(devices_lock);
    const int way_x = mouse.placed ? x - mouse.told_x : 0;
    const int way_y = mouse.placed ? y - mouse.told_y : 0;
    /* The first place is told to Recoil as it is; later ones only when the mouse moved.
    01-12-2026 */
    if (mouse.placed && way_x == 0 && way_y == 0)
        return;
    if (!mouse.placed) {
        mouse.x = x;
        mouse.y = y;
    }
    mouse.placed = true;
    mouse.told_x = x;
    mouse.told_y = y;
    move_mouse(x, y, way_x, way_y);
    mouse.way_x += way_x;
    mouse.way_y += way_y;

    SDL_Event event = {};
    event.type = SDL_MOUSEMOTION;
    event.motion.windowID = 1;
    event.motion.state = mouse.buttons;
    event.motion.x = mouse.x;
    event.motion.y = mouse.y;
    event.motion.xrel = way_x;
    event.motion.yrel = way_y;
    queue_event(event);
}

void gl_devices_button(int button, bool down) {
    std::lock_guard<std::mutex> guard(devices_lock);
    if (button < 1 || button > 5)
        return;
    const Uint32 bit = SDL_BUTTON(button);
    /* A button that is told to be as it already is tells SDL nothing. 01-12-2026 */
    if (((mouse.buttons & bit) != 0) == down)
        return;
    mouse.buttons = down ? (mouse.buttons | bit) : (mouse.buttons & ~bit);
    clicks_t &clicks = mouse.clicks[button];

    SDL_Event event = {};
    event.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    event.button.windowID = 1;
    event.button.button = (Uint8)button;
    event.button.state = down ? SDL_PRESSED : SDL_RELEASED;
    event.button.clicks = down ? count_click(clicks) : clicks.count;
    event.button.x = mouse.x;
    event.button.y = mouse.y;
    queue_event(event);
}

void gl_devices_wheel(double right, double up) {
    std::lock_guard<std::mutex> guard(devices_lock);
    mouse.wheel_x += right;
    mouse.wheel_y += up;
    const int notches_x = (int)mouse.wheel_x;
    const int notches_y = (int)mouse.wheel_y;
    if (notches_x == 0 && notches_y == 0)
        return;
    mouse.wheel_x -= notches_x;
    mouse.wheel_y -= notches_y;

    SDL_Event event = {};
    event.type = SDL_MOUSEWHEEL;
    event.wheel.windowID = 1;
    event.wheel.x = notches_x;
    event.wheel.y = notches_y;
    event.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
#if SDL_VERSION_ATLEAST(2, 0, 18)
    event.wheel.preciseX = (float)right;
    event.wheel.preciseY = (float)up;
#endif
    queue_event(event);
}

void gl_devices_focus(bool now_focused) {
    std::lock_guard<std::mutex> guard(devices_lock);
    if (focused == now_focused)
        return;
    focused = now_focused;
    queue_window_event(focused ? SDL_WINDOWEVENT_FOCUS_GAINED : SDL_WINDOWEVENT_FOCUS_LOST);
}

void gl_devices_mouse_inside(bool inside) {
    std::lock_guard<std::mutex> guard(devices_lock);
    if (mouse_inside == inside)
        return;
    mouse_inside = inside;
    queue_window_event(inside ? SDL_WINDOWEVENT_ENTER : SDL_WINDOWEVENT_LEAVE);
}

gl_pointer_wish_t gl_devices_pointer_wish() {
    const bool text_wanted = sdl_standin_text_wanted();
    std::lock_guard<std::mutex> guard(devices_lock);
    wish.text_input = text_wanted;
    return wish;
}

void sdl_standin_queue(SDL_Event event) {
    queue_event(event);
}

bool sdl_standin_waits(Uint32 kind) {
    return take_events(nullptr, 1, kind, kind, false) > 0;
}

extern "C" {

int SDL_PollEvent(SDL_Event *event) {
    std::lock_guard<std::mutex> guard(events_lock);
    if (events.empty())
        return 0;
    if (event) {
        *event = events.front();
        events.pop_front();
    }
    return 1;
}

int SDL_PushEvent(SDL_Event *event) {
    queue_event(*event);
    return 1;
}

/* The window tells its events between two steps of Recoil, so there is nothing to fetch
when Recoil asks SDL to look for more. 01-12-2026 */
void SDL_PumpEvents(void) {}

int SDL_PeepEvents(SDL_Event *taken, int count, SDL_eventaction action, Uint32 first,
        Uint32 last) {
    if (action == SDL_ADDEVENT) {
        for (int i = 0; i < count; i++)
            queue_event(taken[i]);
        return count;
    }
    return take_events(taken, count, first, last, action == SDL_GETEVENT);
}

Uint32 SDL_GetMouseState(int *x, int *y) {
    std::lock_guard<std::mutex> guard(devices_lock);
    if (x)
        *x = mouse.x;
    if (y)
        *y = mouse.y;
    return mouse.buttons;
}

Uint32 SDL_GetRelativeMouseState(int *x, int *y) {
    std::lock_guard<std::mutex> guard(devices_lock);
    if (x)
        *x = mouse.way_x;
    if (y)
        *y = mouse.way_y;
    mouse.way_x = 0;
    mouse.way_y = 0;
    return mouse.buttons;
}

/* While the motion is relative the mouse of the window system stays where it is, and only
SDL's place changes, as in SDL. 01-12-2026 */
void SDL_WarpMouseInWindow(SDL_Window *, int x, int y) {
    std::lock_guard<std::mutex> guard(devices_lock);
    if (wish.relative) {
        mouse.x = x;
        mouse.y = y;
        return;
    }
    wish_warp(x, y);
}

/* When the relative motion ends, SDL puts the mouse of the window system where its own place
came to be. 01-12-2026 */
int SDL_SetRelativeMouseMode(SDL_bool enabled) {
    std::lock_guard<std::mutex> guard(devices_lock);
    const bool relative = enabled == SDL_TRUE;
    if (wish.relative == relative)
        return 0;
    wish.relative = relative;
    if (!relative)
        wish_warp(mouse.x, mouse.y);
    return 0;
}

SDL_bool SDL_GetRelativeMouseMode(void) {
    std::lock_guard<std::mutex> guard(devices_lock);
    return wish.relative ? SDL_TRUE : SDL_FALSE;
}

/* The window system goes on telling a window where the mouse is while a button that went
down over it is held, which is all a capture asks for. 01-12-2026 */
int SDL_CaptureMouse(SDL_bool) { return 0; }

int SDL_ShowCursor(int toggle) {
    std::lock_guard<std::mutex> guard(devices_lock);
    if (toggle != SDL_QUERY)
        wish.shown = toggle == SDL_ENABLE;
    return wish.shown ? SDL_ENABLE : SDL_DISABLE;
}

void SDL_SetWindowGrab(SDL_Window *, SDL_bool grabbed) {
    std::lock_guard<std::mutex> guard(devices_lock);
    wish.confined = grabbed == SDL_TRUE;
}

SDL_bool SDL_GetWindowGrab(SDL_Window *) {
    std::lock_guard<std::mutex> guard(devices_lock);
    return wish.confined ? SDL_TRUE : SDL_FALSE;
}

/* The window is said to be shown and neither minimised nor maximised, and to hold the
keyboard and the mouse when the window of bar-like does. 01-12-2026 */
Uint32 SDL_GetWindowFlags(SDL_Window *) {
    std::lock_guard<std::mutex> guard(devices_lock);
    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
    flags |= focused ? SDL_WINDOW_INPUT_FOCUS : 0;
    flags |= mouse_inside ? SDL_WINDOW_MOUSE_FOCUS : 0;
    flags |= wish.confined ? SDL_WINDOW_MOUSE_GRABBED : 0;
    return flags;
}

} // extern "C"
