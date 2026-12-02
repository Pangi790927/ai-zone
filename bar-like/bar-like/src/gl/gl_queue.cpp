/**
 * @file gl_queue.cpp
 * This file keeps the frames of recorded drawing between OpenGL and the renderer. The calls
 * of OpenGL fill the frame under way; glSwapBuffers, through the stand-in for SDL, finishes
 * it and puts it in the queue; and the renderer takes the whole queue when it draws a frame of
 * bar-like. RecoilEngine may finish several frames, or none, between two frames of bar-like,
 * and every finished frame is handed over once. The file also counts what each frame held and
 * what was left out of it, for the last finished frame and for the whole run. 01-12-2026
 */

#include <algorithm>
#include <utility>

#include "gl_layer/gl_shaded.h"

namespace {

const char *const DROP_NAMES[GL_FRAME_DROP_COUNT] = {
    "drawn with a program of the assembly kind",
    "drawn with a shader program that was not translated",
    "drawn with a program that samples a kind of texture that is not served",
    "drawn with a program whose vertices, indices or blocks are not served",
    "drawn from vertex arrays that fixed function is not fed from",
    "needs texturing beyond one 2D texture",
    "needs a logic operation or clip planes",
    "has a primitive or a polygon mode that is not handled",
    "aimed at a framebuffer object whose arrangement of attachments is not served",
    "aimed at an array, a multisampled texture or another image that is not served",
    "aimed at a framebuffer object of a format that is not served",
    "aimed at a framebuffer object that is not complete",
    "samples the texture it draws into",
    "copies between pictures in a way that is not served",
    "reads pixels back that the layer does not hold, answered with zeros",
    "makes mipmaps of a picture of depth",
};

/* The frame that the calls of OpenGL are filling, with its counts, and the frames that were
finished and not yet taken. 01-12-2026 */
gl_frame_t recording;
gl_frame_stats_t recording_stats;
std::vector<gl_frame_t> finished;
uint64_t frames_finished = 0;

/* The counts of the last finished frame, the sums over the run, and the most frames that
waited in the queue at once. 01-12-2026 */
gl_frame_stats_t last_stats;
gl_frame_stats_t run_stats;
size_t most_waiting = 0;

void add_to_run(const gl_frame_stats_t &stats) {
    run_stats.items += stats.items;
    run_stats.vertices += stats.vertices;
    run_stats.program_draws += stats.program_draws;
    run_stats.store_writes += stats.store_writes;
    run_stats.store_bytes += stats.store_bytes;
    run_stats.white_textures += stats.white_textures;
    run_stats.unserved_draws += stats.unserved_draws;
    run_stats.incomplete_textures += stats.incomplete_textures;
    for (int reason = 0; reason < GL_FRAME_DROP_COUNT; reason++)
        run_stats.dropped[reason] += stats.dropped[reason];
}

void write_count(FILE *file, uint64_t last, uint64_t run, const char *what) {
    fprintf(file, "%12llu %12llu  %s\n", (unsigned long long)last, (unsigned long long)run,
            what);
}

} // namespace

gl_frame_t &gl_frame_recording() {
    return recording;
}

gl_frame_stats_t &gl_frame_recording_stats() {
    return recording_stats;
}

void gl_record_drop(gl_frame_drop_t reason) {
    recording_stats.dropped[reason]++;
}

uint64_t gl_frames_finished() {
    return frames_finished;
}

void gl_frame_swap() {
    gl_store_note_sync();
    recording.serial = ++frames_finished;
    recording.window = gl_window_surface();
    recording_stats.items = recording.items.size();
    last_stats = recording_stats;
    add_to_run(last_stats);
    finished.push_back(std::move(recording));
    most_waiting = std::max(most_waiting, finished.size());
    recording = gl_frame_t();
    recording_stats = gl_frame_stats_t();
}

std::vector<gl_frame_t> gl_frames_take() {
    return std::exchange(finished, {});
}

gl_frame_stats_t gl_frame_stats() {
    return last_stats;
}

const char *gl_frame_drop_name(int reason) {
    return reason >= 0 && reason < GL_FRAME_DROP_COUNT ? DROP_NAMES[reason] : "";
}

void gl_record_write_report(FILE *file) {
    fprintf(file, "\nWhat OpenGL recorded and left out, in the last frame it finished and over"
            "\nthe %llu frames of the run; at most %zu frames waited for the renderer at once\n",
            (unsigned long long)frames_finished, most_waiting);
    write_count(file, last_stats.items, run_stats.items, "items recorded");
    write_count(file, last_stats.vertices, run_stats.vertices,
            "vertices recorded of primitives given vertex by vertex");
    write_count(file, last_stats.program_draws, run_stats.program_draws,
            "items drawn with a shader program of the caller of OpenGL");
    write_count(file, last_stats.store_writes, run_stats.store_writes,
            "items that write into a store on the card");
    write_count(file, last_stats.store_bytes, run_stats.store_bytes,
            "bytes written into stores on the card");
    write_count(file, last_stats.white_textures, run_stats.white_textures,
            "items whose texture could not be read");
    write_count(file, last_stats.incomplete_textures, run_stats.incomplete_textures,
            "items whose texture lacks drawing that was left out");
    write_count(file, last_stats.unserved_draws, run_stats.unserved_draws,
            "draws among what was left out for the framebuffer object it was aimed at");
    for (int reason = 0; reason < GL_FRAME_DROP_COUNT; reason++) {
        fprintf(file, "%12llu %12llu  left out: %s\n",
                (unsigned long long)last_stats.dropped[reason],
                (unsigned long long)run_stats.dropped[reason], DROP_NAMES[reason]);
    }
}
