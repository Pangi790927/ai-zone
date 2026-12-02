/**
 * @file gl_list_draws.cpp
 * This file keeps a draw from arrays that is made while a display list is open. OpenGL puts
 * such a draw into the list with its vertices as they stand at that moment, and draws them,
 * each time the list is called, with the program, the textures and the rest of the state of
 * that later moment. The layer keeps the vertices and the indices the draw reads in a vertex
 * array and in buffers of the model that belong to the list alone, and a call of the list
 * draws from them. RecoilEngine's text is drawn this way when a game writes it into a
 * list. 01-12-2026
 */

#include <algorithm>
#include <cstring>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_shaded.h"

namespace {

/* The names of the vertex arrays and of the buffers of kept draws whose lists are gone. They
are taken out of the model the next time a draw is kept; the two lists themselves are never
freed, so that a list that goes when the program ends finds them. 01-12-2026 */
std::vector<GLuint> &gone_arrays() {
    static auto *names = new std::vector<GLuint>();
    return *names;
}

std::vector<GLuint> &gone_buffers() {
    static auto *names = new std::vector<GLuint>();
    return *names;
}

/* A draw kept in a list: the vertex array made for it, the buffers its arrays and its
indices lie in, and the call that draws from them. 01-12-2026 */
struct kept_draw_t {
    GLuint array = 0;
    std::vector<GLuint> buffers;
    gl_draw_call_t call;

    ~kept_draw_t() {
        gone_arrays().push_back(array);
        gone_buffers().insert(gone_buffers().end(), buffers.begin(), buffers.end());
    }
};

/* Takes what kept draws left behind out of the model. 01-12-2026 */
void clear_gone() {
    for (GLuint array : gone_arrays())
        gl_model.vertex_arrays.objects.erase(array);
    for (GLuint buffer : gone_buffers())
        gl_model.buffers.objects.erase(buffer);
    gone_arrays().clear();
    gone_buffers().clear();
}

/* Makes a buffer of the model that holds a copy of some bytes, and answers its name.
01-12-2026 */
GLuint buffer_of(const void *bytes, size_t size, kept_draw_t *kept) {
    const GLuint name = gl_model.buffers.create();
    const auto *from = static_cast<const unsigned char *>(bytes);
    gl_model.buffers.find(name)->data.assign(from, from + size);
    kept->buffers.push_back(name);
    return name;
}

/* Moves one array of a vertex array into a buffer of its own that holds the values of the
vertices from `low` to `high` alone, so that the vertex `low` becomes the vertex 0. An array
that is switched off stays as it is. It answers false for an array that cannot be read or
that gives one value for a whole instance. 01-12-2026 */
bool keep_source(gl_vertex_source_t *source, size_t low, size_t high, kept_draw_t *kept) {
    if (!source->enabled)
        return true;
    size_t each = 0, stride = 0;
    if (source->divisor != 0 || !gl_vertex_source_bytes(*source, &each, &stride))
        return false;
    const size_t begin = source->pointer + low * stride;
    const size_t size = (high - low) * stride + each;
    const gl_buffer_t *buffer = gl_model.buffers.find(source->buffer);
    if (buffer ? begin + size > buffer->data.size() : source->pointer == 0)
        return false;
    const void *bytes = buffer ? static_cast<const void *>(buffer->data.data() + begin)
            : reinterpret_cast<const void *>(begin);
    source->buffer = buffer_of(bytes, size, kept);
    source->pointer = 0;
    return true;
}

/* Moves every array of a vertex array into buffers of the kept draw. 01-12-2026 */
bool keep_sources(gl_vertex_array_t *array, size_t low, size_t high, kept_draw_t *kept) {
    bool whole = keep_source(&array->old_vertex, low, high, kept)
            && keep_source(&array->old_normal, low, high, kept)
            && keep_source(&array->old_color, low, high, kept);
    for (gl_vertex_source_t &source : array->old_texcoord)
        whole = whole && keep_source(&source, low, high, kept);
    for (gl_vertex_source_t &source : array->attributes)
        whole = whole && keep_source(&source, low, high, kept);
    return whole;
}

/* Reads which vertices a call draws: the lowest and the highest, and, for a call with
indices, the indices counted from the lowest. A call whose indices cannot be read, or in
which an index may end a strip, is not kept. 01-12-2026 */
bool read_vertices(const gl_draw_call_t &call, size_t *low, size_t *high,
        std::vector<uint32_t> *indices) {
    if (call.index_type == 0) {
        *low = (size_t)call.first;
        *high = (size_t)call.first + call.count - 1;
        return call.first >= 0;
    }
    const bool restarts = gl_enabled(GL_PRIMITIVE_RESTART)
            || gl_enabled(GL_PRIMITIVE_RESTART_FIXED_INDEX);
    if (restarts || !gl_indices_read(call, indices))
        return false;
    const auto [least, most] = std::minmax_element(indices->begin(), indices->end());
    const int64_t lowest = (int64_t)*least + call.base_vertex;
    if (lowest < 0)
        return false;
    *low = (size_t)lowest;
    *high = (size_t)((int64_t)*most + call.base_vertex);
    const uint32_t from = *least;
    for (uint32_t &index : *indices)
        index -= from;
    return true;
}

/* Makes the kept form of a draw from the vertex array that is bound, or answers null for a
draw that cannot be kept. 01-12-2026 */
std::shared_ptr<kept_draw_t> keep(const gl_draw_call_t &call) {
    const gl_vertex_array_t *bound = gl_bound_vertex_array();
    size_t low = 0, high = 0;
    std::vector<uint32_t> indices;
    if (!bound || call.instances != 1 || call.base_instance != 0
            || !read_vertices(call, &low, &high, &indices))
        return nullptr;
    auto kept = std::make_shared<kept_draw_t>();
    gl_vertex_array_t array = *bound;
    if (!keep_sources(&array, low, high, kept.get()))
        return nullptr;
    kept->call = call;
    kept->call.first = 0;
    kept->call.base_vertex = 0;
    kept->call.indices = nullptr;
    array.element_buffer = 0;
    if (call.index_type != 0) {
        kept->call.index_type = GL_UNSIGNED_INT;
        array.element_buffer = buffer_of(indices.data(), indices.size() * sizeof(uint32_t),
                kept.get());
    }
    kept->array = gl_model.vertex_arrays.create();
    *gl_model.vertex_arrays.find(kept->array) = array;
    return kept;
}

} // namespace

bool gl_list_keep_draw(const gl_draw_call_t &call, void (*draw)(const gl_draw_call_t &)) {
    clear_gone();
    const std::shared_ptr<kept_draw_t> kept = keep(call);
    if (!kept)
        return false;
    gl_list_record([kept, draw] {
        const double bound = gl_get(GL_VERTEX_ARRAY_BINDING);
        gl_set(GL_VERTEX_ARRAY_BINDING, {(double)kept->array});
        draw(kept->call);
        gl_set(GL_VERTEX_ARRAY_BINDING, {bound});
    });
    return true;
}
