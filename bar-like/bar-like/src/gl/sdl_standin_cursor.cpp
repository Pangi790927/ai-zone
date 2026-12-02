/**
 * @file sdl_standin_cursor.cpp
 * This file stands in for the functions of SDL through which RecoilEngine's windowed flavour
 * makes pictures of SDL, gives the window system a cursor made of such a picture, and reads
 * and writes the clipboard. The picture Recoil chose for the cursor and the text it put into
 * the clipboard are kept as wishes, which the owner of the window of bar-like reads through
 * gl_layer/gl_devices.h and serves; the text of the clipboard is the one the owner told.
 * sdl_standin_input.cpp holds the keyboard, the mouse and the events. 01-12-2026
 */

#include "gl_layer/gl_devices.h"

#include <cstdlib>
#include <cstring>
#include <mutex>

#include <SDL.h>

/* SDL keeps what a cursor is to itself; this is what the stand-in keeps behind the name: the
picture, which never changes once the cursor is made. 01-12-2026 */
struct SDL_Cursor {
    std::shared_ptr<const gl_cursor_image_t> image;
};

namespace {

/* Recoil reaches SDL from more than one thread while a match loads. 01-12-2026 */
std::mutex cursor_lock;

/* The picture of the cursor Recoil chose last; null stands for the window system's own
arrow. 01-12-2026 */
std::shared_ptr<const gl_cursor_image_t> chosen_image;

/* The text the clipboard of the window system holds, as far as the stand-in was told, and
the text Recoil last put there, with the count of the times it did. 01-12-2026 */
std::string clipboard_text;
std::string clipboard_put;
uint32_t clipboard_puts = 0;

/* Makes a picture of SDL with four bytes to a pixel. Recoil reads and writes only its size
and its pixels. The picture owns its pixels when `pixels` is null, and otherwise looks at the
given ones. 01-12-2026 */
SDL_Surface *make_surface(int width, int height, int depth, int pitch, void *pixels) {
    if (width <= 0 || height <= 0 || depth != 32)
        return nullptr;
    SDL_Surface *surface = static_cast<SDL_Surface *>(calloc(1, sizeof(SDL_Surface)));
    surface->w = width;
    surface->h = height;
    surface->pitch = pixels ? pitch : width * 4;
    surface->pixels = pixels ? pixels : calloc((size_t)height, (size_t)width * 4);
    surface->flags = pixels ? SDL_PREALLOC : 0;
    surface->refcount = 1;
    return surface;
}

/* Copies the pixels of a picture of SDL, row by row, into a picture of a cursor.
01-12-2026 */
std::shared_ptr<const gl_cursor_image_t> copy_image(const SDL_Surface *surface, int hot_x,
        int hot_y) {
    auto image = std::make_shared<gl_cursor_image_t>();
    image->width = surface->w;
    image->height = surface->h;
    image->hot_x = hot_x;
    image->hot_y = hot_y;
    image->rgba.resize((size_t)surface->w * surface->h * 4);
    const size_t row_bytes = (size_t)surface->w * 4;
    for (int row = 0; row < surface->h; row++) {
        const Uint8 *from = static_cast<const Uint8 *>(surface->pixels) + row * surface->pitch;
        memcpy(image->rgba.data() + row * row_bytes, from, row_bytes);
    }
    return image;
}

} // namespace

void gl_devices_clipboard(const char *text) {
    std::lock_guard<std::mutex> guard(cursor_lock);
    clipboard_text = text;
}

std::shared_ptr<const gl_cursor_image_t> gl_devices_cursor_wish() {
    std::lock_guard<std::mutex> guard(cursor_lock);
    return chosen_image;
}

uint32_t gl_devices_clipboard_wish(std::string *text) {
    std::lock_guard<std::mutex> guard(cursor_lock);
    if (clipboard_puts > 0)
        *text = clipboard_put;
    return clipboard_puts;
}

extern "C" {

/* The masks Recoil gives name the bytes of a pixel as red, green, blue and alpha in that
order, which is the order the pictures of a cursor are kept in. 01-12-2026 */
SDL_Surface *SDL_CreateRGBSurface(Uint32, int width, int height, int depth, Uint32, Uint32,
        Uint32, Uint32) {
    return make_surface(width, height, depth, 0, nullptr);
}

SDL_Surface *SDL_CreateRGBSurfaceFrom(void *pixels, int width, int height, int depth,
        int pitch, Uint32, Uint32, Uint32, Uint32) {
    return pixels ? make_surface(width, height, depth, pitch, pixels) : nullptr;
}

void SDL_FreeSurface(SDL_Surface *surface) {
    if (!surface)
        return;
    if (!(surface->flags & SDL_PREALLOC))
        free(surface->pixels);
    free(surface);
}

SDL_Cursor *SDL_CreateColorCursor(SDL_Surface *surface, int hot_x, int hot_y) {
    if (!surface || !surface->pixels)
        return nullptr;
    return new SDL_Cursor{copy_image(surface, hot_x, hot_y)};
}

/* A null cursor asks SDL to draw the cursor again, which changes nothing here. 01-12-2026 */
void SDL_SetCursor(SDL_Cursor *cursor) {
    std::lock_guard<std::mutex> guard(cursor_lock);
    if (cursor)
        chosen_image = cursor->image;
}

/* When the cursor that is shown is freed, SDL goes back to the window system's own arrow.
01-12-2026 */
void SDL_FreeCursor(SDL_Cursor *cursor) {
    std::lock_guard<std::mutex> guard(cursor_lock);
    if (!cursor)
        return;
    if (chosen_image == cursor->image)
        chosen_image.reset();
    delete cursor;
}

/* The caller frees the answer with SDL_free. 01-12-2026 */
char *SDL_GetClipboardText(void) {
    std::lock_guard<std::mutex> guard(cursor_lock);
    return strdup(clipboard_text.c_str());
}

int SDL_SetClipboardText(const char *text) {
    std::lock_guard<std::mutex> guard(cursor_lock);
    clipboard_text = clipboard_put = text ? text : "";
    clipboard_puts++;
    return 0;
}

void SDL_free(void *memory) {
    free(memory);
}

/* Recoil's code for the cursor copies pixels with SDL's own copy of memory. 01-12-2026 */
void *SDL_memcpy(void *to, const void *from, size_t size) {
    return memcpy(to, from, size);
}

} // extern "C"
