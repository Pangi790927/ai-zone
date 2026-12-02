/**
 * @file gl_objects.cpp
 * This file answers the OpenGL functions of the small objects: vertex arrays, queries, sync
 * objects and the names of display lists. No query counts what is drawn, so a query always has
 * its result ready, and a sync object is signalled from the moment it is made. 01-12-2026
 */

#include <chrono>
#include <cstdint>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_shaded.h"

namespace {

void gen_vertex_arrays(GLsizei count, GLuint *names) {
    for (GLsizei i = 0; i < count; i++)
        names[i] = gl_model.vertex_arrays.create();
}

void bind_vertex_array(GLuint name) {
    gl_model.vertex_arrays.objects[name];
    gl_set(GL_VERTEX_ARRAY_BINDING, {(double)name});
}

/* A deleted vertex array that was bound leaves the vertex array 0 bound, the one OpenGL has
from the start. 01-12-2026 */
void delete_vertex_arrays(GLsizei count, const GLuint *names) {
    for (GLsizei i = 0; i < count; i++) {
        if (names[i] != 0 && gl_model.vertex_arrays.objects.erase(names[i])
                && (GLuint)gl_get(GL_VERTEX_ARRAY_BINDING) == names[i])
            gl_set(GL_VERTEX_ARRAY_BINDING, {0});
    }
}

GLboolean is_vertex_array(GLuint name) {
    return name != 0 && gl_model.vertex_arrays.find(name) != nullptr;
}

void gen_queries(GLsizei count, GLuint *names) {
    for (GLsizei i = 0; i < count; i++)
        names[i] = gl_model.queries.create();
}

void delete_queries(GLsizei count, const GLuint *names) {
    for (GLsizei i = 0; i < count; i++)
        gl_model.queries.objects.erase(names[i]);
}

GLboolean is_query(GLuint name) {
    return gl_model.queries.find(name) != nullptr;
}

void query_counter(GLuint name, GLenum target) {
    gl_query_t &query = gl_model.queries.objects[name];
    query.target = target;
    query.result = target == GL_TIMESTAMP ? gl_timestamp() : 0;
}

/* The query that runs for each target, with what stood when it began: the time, the frame of
OpenGL under way and how many items that frame held. 01-12-2026 */
struct running_t {
    GLuint name = 0;
    double began = 0;
    uint64_t frame = 0;
    size_t items = 0;
};
std::unordered_map<GLenum, running_t> running;

void begin_query(GLenum target, GLuint name) {
    running[target] = {name, gl_timestamp(), gl_frames_finished(),
            gl_frame_recording().items.size()};
}

/* Answers how many draws were recorded since a query began. The drawing itself happens
later, so the samples that pass are not known; a frame that was finished meanwhile counts as
one draw. 01-12-2026 */
double draws_since(const running_t &query) {
    const std::vector<gl_frame_item_t> &items = gl_frame_recording().items;
    const bool same_frame = query.frame == gl_frames_finished();
    double draws = same_frame ? 0 : 1;
    for (size_t i = same_frame ? query.items : 0; i < items.size(); i++)
        draws += items[i].kind == GL_FRAME_DRAW;
    return draws;
}

void end_query(GLenum target) {
    const auto found = running.find(target);
    if (found == running.end())
        return;
    gl_query_t &query = gl_model.queries.objects[found->second.name];
    query.target = target;
    if (target == GL_TIME_ELAPSED)
        query.result = gl_timestamp() - found->second.began;
    else if (target == GL_SAMPLES_PASSED)
        query.result = draws_since(found->second);
    else if (target == GL_ANY_SAMPLES_PASSED || target == GL_ANY_SAMPLES_PASSED_CONSERVATIVE)
        query.result = draws_since(found->second) > 0;
    running.erase(found);
}

/* Answers what is asked of a query object in the type the caller wants. 01-12-2026 */
template <typename out_t>
void get_query_object(GLuint name, GLenum pname, out_t *params) {
    const gl_query_t *query = gl_model.queries.find(name);
    if (pname == GL_QUERY_RESULT_AVAILABLE) {
        *params = 1;
    } else if (pname == GL_QUERY_RESULT || pname == GL_QUERY_RESULT_NO_WAIT) {
        *params = query ? (out_t)query->result : 0;
    } else {
        *params = 0;
        gl_note_unanswered("glGetQueryObject", pname);
    }
}

/* A sync object marks a point after which the caller may write what earlier draws read.
01-12-2026 */
GLsync fence_sync(GLenum, GLbitfield) {
    gl_store_note_sync();
    const GLsync sync = reinterpret_cast<GLsync>((uintptr_t)gl_model.next_sync++);
    gl_model.syncs[sync] = true;
    return sync;
}

void delete_sync(GLsync sync) { gl_model.syncs.erase(sync); }
GLboolean is_sync(GLsync sync) { return gl_model.syncs.count(sync) != 0; }

GLenum client_wait_sync(GLsync sync, GLbitfield, GLuint64) {
    gl_store_note_sync();
    return is_sync(sync) ? GL_ALREADY_SIGNALED : GL_WAIT_FAILED;
}

void wait_sync(GLsync, GLbitfield, GLuint64) { gl_store_note_sync(); }

void get_synciv(GLsync sync, GLenum pname, GLsizei size, GLsizei *length, GLint *values) {
    if (length)
        *length = size > 0 ? 1 : 0;
    if (size <= 0)
        return;
    switch (pname) {
        case GL_SYNC_STATUS: values[0] = is_sync(sync) ? GL_SIGNALED : GL_UNSIGNALED; break;
        case GL_OBJECT_TYPE: values[0] = GL_SYNC_FENCE; break;
        case GL_SYNC_CONDITION: values[0] = GL_SYNC_GPU_COMMANDS_COMPLETE; break;
        default:
            values[0] = 0;
            gl_note_unanswered("glGetSynciv", pname);
    }
}

/* Display lists get their names in runs; gl_lists.cpp keeps what is put into a list.
01-12-2026 */
GLuint gen_lists(GLsizei range) {
    const GLuint first = gl_model.next_list;
    gl_model.next_list += range;
    return first;
}

GLboolean is_list(GLuint list) {
    return list != 0 && list < gl_model.next_list;
}

} // namespace

double gl_timestamp() {
    static const auto start = std::chrono::steady_clock::now();
    return (double)std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - start).count();
}

void gl_install_objects() {
    gl_timestamp();
    gl_model.vertex_arrays.objects[0];
    GL_ANSWER(GenVertexArrays, gen_vertex_arrays);
    GL_ANSWER(BindVertexArray, bind_vertex_array);
    GL_ANSWER(DeleteVertexArrays, delete_vertex_arrays);
    GL_ANSWER(IsVertexArray, is_vertex_array);
    GL_ANSWER(GenQueries, gen_queries);
    GL_ANSWER(DeleteQueries, delete_queries);
    GL_ANSWER(IsQuery, is_query);
    GL_ANSWER(QueryCounter, query_counter);
    GL_ANSWER(BeginQuery, begin_query);
    GL_ANSWER(EndQuery, end_query);
    GL_ANSWER(GetQueryObjectiv, get_query_object<GLint>);
    GL_ANSWER(GetQueryObjectuiv, get_query_object<GLuint>);
    GL_ANSWER(GetQueryObjecti64v, get_query_object<GLint64>);
    GL_ANSWER(GetQueryObjectui64v, get_query_object<GLuint64>);
    GL_ANSWER(FenceSync, fence_sync);
    GL_ANSWER(DeleteSync, delete_sync);
    GL_ANSWER(IsSync, is_sync);
    GL_ANSWER(ClientWaitSync, client_wait_sync);
    GL_ANSWER(WaitSync, wait_sync);
    GL_ANSWER(Finish, gl_store_note_sync);
    GL_ANSWER(Flush, gl_store_note_sync);
    GL_ANSWER(GetSynciv, get_synciv);
    GL_ANSWER(GenLists, gen_lists);
    GL_ANSWER(IsList, is_list);
}
