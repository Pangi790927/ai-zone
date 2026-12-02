#include "gl_layer.h"
#include "gl_layer/gl_devices.h"
#include "gl_layer/gl_frame.h"

/* These are the functions of the OpenGL layer for a program that was linked without it: the
game of bar-like alone, and the program that has Recoil's flavour without a window, where
Recoil's own do-nothing OpenGL is linked. The program build/bar-like-gl is linked with the
other files of this directory instead of this one. 01-12-2026 */

void gl_layer_frame_end() {
}

void gl_layer_place_scene(const gl_frame_fog_t *) {
}

void gl_layer_place_ground(const gl_frame_ground_t &) {
}

int gl_layer_present() {
    return 0;
}

void gl_layer_set_window_size(int, int) {
}

int gl_layer_test_scene(const char *, int, int) {
    return -1;
}

void gl_layer_test_numbers(const float *, int) {
}

std::vector<gl_frame_t> gl_frames_take() {
    return {};
}

gl_frame_stats_t gl_frame_stats() {
    return {};
}

const char *gl_frame_drop_name(int) {
    return "";
}

uint64_t gl_layer_frame_nanos() {
    return 0;
}

void gl_layer_times_mark() {
}

std::vector<gl_layer_call_time_t> gl_layer_times_since_mark(size_t) {
    return {};
}

int gl_layer_write_counts() {
    return -1;
}

uint64_t gl_layer_pixel_bytes() {
    return 0;
}

void gl_layer_program_counts(uint64_t *linked, uint64_t *translated) {
    *linked = 0;
    *translated = 0;
}

void gl_devices_key(int, bool, bool) {
}

void gl_devices_key_symbol(int, int) {
}

void gl_devices_text(const char *) {
}

void gl_devices_mouse_at(int, int) {
}

void gl_devices_button(int, bool) {
}

void gl_devices_wheel(double, double) {
}

void gl_devices_focus(bool) {
}

void gl_devices_mouse_inside(bool) {
}

void gl_devices_clipboard(const char *) {
}

gl_pointer_wish_t gl_devices_pointer_wish() {
    return {};
}

std::shared_ptr<const gl_cursor_image_t> gl_devices_cursor_wish() {
    return nullptr;
}

uint32_t gl_devices_clipboard_wish(std::string *) {
    return 0;
}
