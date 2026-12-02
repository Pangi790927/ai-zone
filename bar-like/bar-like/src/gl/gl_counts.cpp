/**
 * @file gl_counts.cpp
 * This file counts the calls of the OpenGL functions and writes the counts to a file. The
 * counts are the measurement that tells which functions the later stages must draw with first.
 * 01-12-2026
 */

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <numeric>
#include <string>
#include <vector>

#include "gl_layer.h"
#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_pixels.h"
#include "gl_layer/gl_shaded.h"

std::atomic<uint64_t> gl_call_counts[GL_CALL_COUNT];
std::atomic<uint64_t> gl_call_nanos[GL_CALL_COUNT];
thread_local int gl_call_depth = 0;

namespace {

/* The directory the program was started in. It is read before main runs, because RecoilEngine
moves the program to a directory of its own when it starts. 01-12-2026 */
const std::string start_dir = std::filesystem::current_path().string();

/* The calls that came from a thread other than the one that loaded the layer. 01-12-2026 */
std::atomic<uint64_t> other_thread_counts[GL_CALL_COUNT];
std::atomic<bool> layer_loaded = false;
thread_local bool is_loading_thread = false;

/* The counts when the last frame ended, the calls of that frame alone, and how many frames
ended; and the same for the nanoseconds spent inside the functions. 01-12-2026 */
std::vector<uint64_t> counts_at_frame_end(GL_CALL_COUNT, 0);
std::vector<uint64_t> last_frame_counts(GL_CALL_COUNT, 0);
std::vector<uint64_t> nanos_at_frame_end(GL_CALL_COUNT, 0);
std::vector<uint64_t> last_frame_nanos(GL_CALL_COUNT, 0);
uint64_t frames_ended = 0;

/* The counts and the nanoseconds when the stretch that gl_layer_times_mark begins was
begun. 02-12-2026 */
std::vector<uint64_t> counts_at_mark(GL_CALL_COUNT, 0);
std::vector<uint64_t> nanos_at_mark(GL_CALL_COUNT, 0);

/* How many functions the table of the time lists. 01-12-2026 */
const size_t TIME_ROWS = 25;

/* The questions the model could not answer, with how many times each was asked. 01-12-2026 */
std::map<std::pair<std::string, GLenum>, uint64_t> unanswered;

std::vector<uint64_t> read_counts(const std::atomic<uint64_t> *counts) {
    std::vector<uint64_t> read(GL_CALL_COUNT);
    for (int id = 0; id < GL_CALL_COUNT; id++)
        read[id] = counts[id].load(std::memory_order_relaxed);
    return read;
}

/* Answers the word that tells how far the layer goes for a function. 01-12-2026 */
const char *state_of(int id) {
    return gl_fn_infos[id].answered() ? "answered" : "hollow";
}

/* Writes one table of counts, most called first; a function that was never called is left
out. 01-12-2026 */
void write_table(FILE *file, const char *title, const std::vector<uint64_t> &counts) {
    std::vector<int> order;
    for (int id = 0; id < GL_CALL_COUNT; id++) {
        if (counts[id] > 0)
            order.push_back(id);
    }
    std::stable_sort(order.begin(), order.end(),
            [&](int a, int b) { return counts[a] > counts[b]; });

    const uint64_t total = std::accumulate(counts.begin(), counts.end(), uint64_t(0));
    fprintf(file, "\n%s: %llu calls of %zu functions\n", title, (unsigned long long)total,
            order.size());
    for (int id : order) {
        fprintf(file, "%12llu  %-44s %s\n", (unsigned long long)counts[id],
                gl_fn_infos[id].name, state_of(id));
    }
}

/* Writes how long the answers of the layer took, the most costly functions first, each with
its calls. 01-12-2026 */
void write_times(FILE *file, const char *title, const std::vector<uint64_t> &nanos,
        const std::vector<uint64_t> &counts) {
    std::vector<int> order(GL_CALL_COUNT);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(),
            [&](int a, int b) { return nanos[a] > nanos[b]; });
    const uint64_t total = std::accumulate(nanos.begin(), nanos.end(), uint64_t(0));
    fprintf(file, "\nTime inside the answers of the layer, %s: %.3f milliseconds\n", title,
            (double)total * 1e-6);
    for (size_t row = 0; row < TIME_ROWS && nanos[order[row]] > 0; row++) {
        const int id = order[row];
        fprintf(file, "%12.3f ms %10llu calls  %s\n", (double)nanos[id] * 1e-6,
                (unsigned long long)counts[id], gl_fn_infos[id].name);
    }
}

void write_unanswered(FILE *file) {
    fprintf(file, "\nQuestions the model could not answer: %zu\n", unanswered.size());
    for (const auto &[question, count] : unanswered) {
        fprintf(file, "%12llu  %s 0x%04X\n", (unsigned long long)count, question.first.c_str(),
                question.second);
    }
}

} // namespace

void gl_mark_loading_thread() {
    is_loading_thread = true;
    layer_loaded = true;
}

void gl_note_thread(int id) {
    if (!is_loading_thread && layer_loaded.load(std::memory_order_relaxed))
        other_thread_counts[id].fetch_add(1, std::memory_order_relaxed);
}

void gl_note_unanswered(const char *question, GLenum pname) {
    unanswered[{question, pname}]++;
}

void gl_layer_frame_end() {
    const std::vector<uint64_t> now = read_counts(gl_call_counts);
    for (int id = 0; id < GL_CALL_COUNT; id++)
        last_frame_counts[id] = now[id] - counts_at_frame_end[id];
    counts_at_frame_end = now;
    const std::vector<uint64_t> nanos = read_counts(gl_call_nanos);
    for (int id = 0; id < GL_CALL_COUNT; id++)
        last_frame_nanos[id] = nanos[id] - nanos_at_frame_end[id];
    nanos_at_frame_end = nanos;
    frames_ended++;
    gl_pixels_frame_end();
    gl_targets_frame_end();
}

uint64_t gl_layer_frame_nanos() {
    return std::accumulate(last_frame_nanos.begin(), last_frame_nanos.end(), uint64_t(0));
}

void gl_layer_times_mark() {
    counts_at_mark = read_counts(gl_call_counts);
    nanos_at_mark = read_counts(gl_call_nanos);
}

std::vector<gl_layer_call_time_t> gl_layer_times_since_mark(size_t most) {
    const std::vector<uint64_t> counts = read_counts(gl_call_counts);
    const std::vector<uint64_t> nanos = read_counts(gl_call_nanos);
    std::vector<gl_layer_call_time_t> times;
    for (int id = 0; id < GL_CALL_COUNT; id++) {
        if (nanos[id] > nanos_at_mark[id])
            times.push_back({gl_fn_infos[id].name, counts[id] - counts_at_mark[id],
                    nanos[id] - nanos_at_mark[id]});
    }
    std::stable_sort(times.begin(), times.end(), [](const auto &a, const auto &b) {
        return a.nanos > b.nanos;
    });
    times.resize(std::min(most, times.size()));
    return times;
}

int gl_layer_write_counts() {
    std::error_code ignored;
    std::filesystem::create_directories(start_dir + "/test_run", ignored);
    FILE *file = fopen((start_dir + "/test_run/gl_calls.txt").c_str(), "w");
    if (!file)
        return -1;

    fprintf(file, "The calls of OpenGL functions that the layer of bar-like counted.\n");
    fprintf(file, "A function marked `answered` has an answer written in src/gl/; a function\n");
    fprintf(file, "marked `hollow` did nothing and returned a zero value.\n");
    fprintf(file, "Frames ended: %llu\n", (unsigned long long)frames_ended);

    write_table(file, "Over the whole run", read_counts(gl_call_counts));
    write_table(file, "In the last frame that ended", last_frame_counts);
    write_times(file, "over the whole run", read_counts(gl_call_nanos),
            read_counts(gl_call_counts));
    write_times(file, "in the last frame that ended", last_frame_nanos, last_frame_counts);
    write_table(file, "From threads other than the one that loaded the layer",
            read_counts(other_thread_counts));
    write_unanswered(file);
    gl_record_write_report(file);
    gl_programs_write_report(file);
    gl_targets_write_report(file);
    gl_pixels_write_report(file);
    return fclose(file) == 0 ? 0 : -1;
}
