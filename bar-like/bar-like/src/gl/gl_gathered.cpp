/**
 * @file gl_gathered.cpp
 * This file keeps the vertices that draws from the arrays of the old style read. Such a draw
 * has its vertices gathered one by one, which costs far more than the draw itself, and a
 * game draws the same small meshes this way in every frame: the pieces of a wreck, a
 * missile. So what was gathered is kept under everything it was read from: the numbers of
 * the draw, where each array lies and how its values are laid out, the current values that
 * stand in for an array that is switched off, and the stamp of every buffer that was read,
 * which is another one after every write. A draw that reads the same bytes the same way
 * again is given the vertices that are kept. 02-12-2026
 */

#include <cstring>
#include <string>
#include <unordered_map>

#include "gl_layer/gl_shaded.h"

namespace {

/* The most vertices that are kept; when more were gathered, all are dropped and the keeping
begins anew. 02-12-2026 */
const size_t MOST_KEPT = 1024 * 1024;

std::unordered_map<std::string, std::vector<gl_frame_vertex_t>> kept;
size_t kept_vertices = 0;

/* The vertices of the last draw whose vertices may not be kept. 02-12-2026 */
std::vector<gl_frame_vertex_t> unkept;

void append(std::string *key, const void *bytes, size_t size) {
    key->append(static_cast<const char *>(bytes), size);
}

/* Appends what the bytes of a buffer are known by. It answers false for a buffer whose
bytes may not be kept: memory of the caller, which is no buffer, and a store that is mapped
for writing, which changes without a call. 02-12-2026 */
bool append_buffer(std::string *key, GLuint name) {
    const gl_buffer_t *buffer = gl_model.buffers.find(name);
    if (!buffer || (buffer->mapped && (buffer->map_access & GL_MAP_WRITE_BIT)))
        return false;
    append(key, &buffer->stamp, sizeof(buffer->stamp));
    return true;
}

/* Appends where an array lies and how its values are laid out; an array that is switched
off adds that alone. 02-12-2026 */
bool append_source(std::string *key, const gl_vertex_source_t &source) {
    const uint64_t words[] = {source.enabled, (uint64_t)source.size, source.type,
            source.normalized, (uint64_t)source.stride, source.pointer};
    append(key, words, source.enabled ? sizeof(words) : sizeof(words[0]));
    return !source.enabled || append_buffer(key, source.buffer);
}

/* Writes the key the vertices of a draw are kept under. It answers false for a draw whose
vertices may not be kept. 02-12-2026 */
bool key_of(const gl_draw_call_t &call, std::string *key) {
    const gl_vertex_array_t &array = *gl_bound_vertex_array();
    const uint64_t numbers[] = {(uint64_t)call.first, (uint64_t)call.count, call.index_type,
            reinterpret_cast<uint64_t>(call.indices), (uint64_t)call.base_vertex};
    append(key, numbers, sizeof(numbers));
    if (call.index_type != 0 && !append_buffer(key, array.element_buffer))
        return false;
    /* A current value counts only where it stands in for an array. 02-12-2026 */
    float current[11] = {};
    if (!array.old_color.enabled)
        gl_read(GL_CURRENT_COLOR, current, 4);
    if (!array.old_texcoord[0].enabled)
        gl_read(GL_CURRENT_TEXTURE_COORDS, current + 4, 4);
    if (!array.old_normal.enabled)
        gl_read(GL_CURRENT_NORMAL, current + 8, 3);
    append(key, current, sizeof(current));
    return append_source(key, array.old_vertex) && append_source(key, array.old_color)
            && append_source(key, array.old_texcoord[0]) && append_source(key, array.old_normal);
}

} // namespace

const std::vector<gl_frame_vertex_t> *gl_vertices_gathered(const gl_draw_call_t &call) {
    std::string key;
    if (!key_of(call, &key)) {
        unkept.clear();
        return gl_vertices_gather(call, &unkept) ? &unkept : nullptr;
    }
    const auto found = kept.find(key);
    if (found != kept.end())
        return &found->second;
    std::vector<gl_frame_vertex_t> vertices;
    if (!gl_vertices_gather(call, &vertices))
        return nullptr;
    if (kept_vertices > MOST_KEPT) {
        kept.clear();
        kept_vertices = 0;
    }
    kept_vertices += vertices.size();
    return &(kept[key] = std::move(vertices));
}
