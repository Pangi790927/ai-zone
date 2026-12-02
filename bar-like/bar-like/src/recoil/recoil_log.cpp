/**
 * @file recoil_log.cpp
 * This file lets bar-like watch what RecoilEngine and the game write into Recoil's log. A
 * caller names texts, and the file counts the lines of the log that hold each of them from
 * then on. A test uses it to learn what the game did where Recoil offers no question for
 * it, such as which parts of the game's interface it loaded. It is compiled as a file of
 * RecoilEngine is. 02-12-2026
 */

#include "bar_like_map.h"

#include <cstring>
#include <map>
#include <mutex>

#include "System/Log/Backend.h"

namespace {

/* The texts that are watched, each with the count of the lines that held it; Recoil writes
its log from several threads. 02-12-2026 */
std::map<std::string, int> watched;
std::mutex watched_lock;
bool listening = false;

/* Recoil hands every line of its log to this function. 02-12-2026 */
void on_line(int, const char*, const char* line) {
    const std::lock_guard<std::mutex> held(watched_lock);
    for (auto& [text, lines] : watched)
        lines += std::strstr(line, text.c_str()) != nullptr;
}

} // namespace

void recoil_log_watch(const std::string& text) {
    const std::lock_guard<std::mutex> held(watched_lock);
    watched.emplace(text, 0);
    if (!listening)
        log_backend_registerSink(&on_line);
    listening = true;
}

int recoil_log_seen(const std::string& text) {
    const std::lock_guard<std::mutex> held(watched_lock);
    const auto found = watched.find(text);
    return found == watched.end() ? -1 : found->second;
}
