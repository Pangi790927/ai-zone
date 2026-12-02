#include "bar_like_composer.h"
#include "recoil_composer.h"

/* These are the functions of the bridge for a program that was linked without RecoilEngine.
The program that has Recoil in it is linked with the other files of this directory instead of
this one. 01-12-2026 */

int recoil_start(const std::vector<std::string> &, const recoil_map_t &) {
    DBG("This program was built without RecoilEngine; build it with `make with-recoil`.");
    return -1;
}

int recoil_step() {
    return -1;
}

int recoil_stop() {
    return -1;
}

int recoil_set_setting(const std::string &, const std::string &) {
    return -1;
}

void recoil_log_watch(const std::string &) {
}

int recoil_log_seen(const std::string &) {
    return -1;
}

int recoil_set_fog(double, double) {
    return -1;
}

int recoil_window_resized() {
    return -1;
}

void recoil_view_size(int *width, int *height) {
    *width = 0;
    *height = 0;
}

int recoil_frame() {
    return -1;
}

int recoil_read_camera(recoil_camera_t *) {
    return -1;
}

void recoil_read_units(std::vector<recoil_unit_state_t> *units) {
    units->clear();
}

int recoil_input(const recoil_input_t &) {
    return -1;
}

void recoil_window_asks(recoil_window_asks_t *asks) {
    *asks = recoil_window_asks_t();
}

int recoil_use_window_cursor(bool) {
    return -1;
}

void recoil_read_selection(std::vector<int> *ids) {
    ids->clear();
}
