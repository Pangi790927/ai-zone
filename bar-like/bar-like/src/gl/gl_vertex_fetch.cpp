/**
 * @file gl_vertex_fetch.cpp
 * This file reads the vertices of a draw that takes them from arrays. For a draw with a
 * shader program it works out which vertices and instances the draw fetches, gives every
 * vertex input of the program a version of the bytes of its array for just those, counted
 * from the first one fetched, and gives the draw its indices: the ones of the bound buffer
 * as they are, or a list of its own where the kind of primitive has to be cut into
 * triangles or lines, where the indices are single bytes, or where they lie in memory of
 * the caller. For a draw from the arrays of the old style it gathers the vertices one by
 * one, so that the draw is recorded as if they had been given between glBegin and glEnd.
 * 01-12-2026
 */

#include <algorithm>
#include <cstring>

#include "gl_layer/gl_shaded.h"

namespace {

/* A run of vertex bytes begins a multiple of this many bytes into its version, so that the
numbers in it stay aligned. 01-12-2026 */
const size_t VERTEX_STEP = 4;

const uint32_t NO_INDEX = 0xFFFFFFFFu;

size_t index_size(GLenum type) {
    switch (type) {
        case GL_UNSIGNED_BYTE: return 1;
        case GL_UNSIGNED_SHORT: return 2;
        case GL_UNSIGNED_INT: return 4;
    }
    return 0;
}

gl_buffer_t *element_buffer() {
    const gl_vertex_array_t *array = gl_bound_vertex_array();
    return array ? gl_model.buffers.find(array->element_buffer) : nullptr;
}

/* Answers the index that ends a strip and begins another, or false when no index does.
01-12-2026 */
bool restart_index(GLenum index_type, uint32_t *index) {
    const uint32_t largest = (uint32_t)((1ull << (8 * index_size(index_type))) - 1);
    if (gl_enabled(GL_PRIMITIVE_RESTART_FIXED_INDEX))
        *index = largest;
    else if (gl_enabled(GL_PRIMITIVE_RESTART))
        *index = (uint32_t)gl_get(GL_PRIMITIVE_RESTART_INDEX) & largest;
    else
        return false;
    return true;
}

/* Answers the kind of primitive the renderer draws a primitive of OpenGL as it is, or false
for one that has to be cut up. 01-12-2026 */
bool native_topology(GLenum mode, uint8_t *topology) {
    switch (mode) {
        case GL_POINTS: *topology = GL_FRAME_POINTS; return true;
        case GL_LINES: *topology = GL_FRAME_LINES; return true;
        case GL_LINE_STRIP: *topology = GL_FRAME_LINE_STRIP; return true;
        case GL_TRIANGLES: *topology = GL_FRAME_TRIANGLES; return true;
        case GL_TRIANGLE_STRIP: *topology = GL_FRAME_TRIANGLE_STRIP; return true;
        case GL_TRIANGLE_FAN: *topology = GL_FRAME_TRIANGLE_FAN; return true;
    }
    return false;
}

bool is_strip(uint8_t topology) {
    return topology == GL_FRAME_LINE_STRIP || topology == GL_FRAME_TRIANGLE_STRIP
            || topology == GL_FRAME_TRIANGLE_FAN;
}

/* Cuts a primitive of `count` vertices into triangles, lines or points, and answers which of
the vertices, numbered from 0, each corner is. It lets gl_assemble do the cutting, on
vertices that carry their own number. 01-12-2026 */
bool cut(GLenum mode, size_t count, std::vector<uint32_t> *corners, uint8_t *topology) {
    std::vector<gl_frame_vertex_t> numbered(count), out;
    for (size_t i = 0; i < count; i++)
        numbered[i].pos[0] = (float)i;
    if (!gl_assemble(mode, (GLenum)gl_get(GL_POLYGON_MODE), false, numbered, &out, topology))
        return false;
    corners->resize(out.size());
    for (size_t i = 0; i < out.size(); i++)
        (*corners)[i] = (uint32_t)out[i].pos[0];
    return true;
}

/* What a call fetches, and the indices the layer makes for it itself. 01-12-2026 */
struct fetch_t {
    /* The indices of the call; empty without, and until they are read. 02-12-2026 */
    std::vector<uint32_t> given;
    std::vector<uint32_t> made;   /* The indices the layer makes; empty for none. 01-12-2026 */
    uint32_t low = 0, high = 0;   /* The lowest and the highest index fetched. 01-12-2026 */
    bool restarts = false;        /* True when an index among them ends a strip. 01-12-2026 */
    uint32_t restart = NO_INDEX;
};

/* Answers where the buffer of indices keeps what the run of a call fetches, or nullptr when
that may not be kept: without a buffer the indices lie in memory of the caller, and a store
that is mapped for writing changes without a call. What was kept before the last write to
the store is dropped. 02-12-2026 */
gl_index_range_t *kept_range(const gl_draw_call_t &call, bool can_restart, uint32_t restart) {
    gl_buffer_t *buffer = element_buffer();
    if (!buffer || (buffer->mapped && (buffer->map_access & GL_MAP_WRITE_BIT)))
        return nullptr;
    if (buffer->ranges_writes != buffer->writes) {
        buffer->ranges.clear();
        buffer->ranges_writes = buffer->writes;
    }
    return &buffer->ranges[{reinterpret_cast<size_t>(call.indices), (uint32_t)call.count,
            call.index_type, can_restart ? restart : (uint64_t)NO_INDEX + 1}];
}

/* Answers what some indices fetch. 02-12-2026 */
gl_index_range_t scan_range(const std::vector<uint32_t> &indices, bool can_restart,
        uint32_t restart) {
    gl_index_range_t range;
    range.known = true;
    for (uint32_t index : indices) {
        if (can_restart && index == restart) {
            range.restarts = true;
            continue;
        }
        range.low = std::min(range.low, index);
        range.high = std::max(range.high, index);
    }
    return range;
}

/* Finds the lowest and the highest index a call fetches. The indices themselves are read
only when the buffer of indices does not keep what their run fetches. 02-12-2026 */
bool read_range(const gl_draw_call_t &call, fetch_t *fetch) {
    if (call.index_type == 0) {
        fetch->low = (uint32_t)call.first;
        fetch->high = (uint32_t)call.first + (uint32_t)call.count - 1;
        return true;
    }
    const bool can_restart = restart_index(call.index_type, &fetch->restart);
    gl_index_range_t *kept = kept_range(call, can_restart, fetch->restart);
    gl_index_range_t range = kept ? *kept : gl_index_range_t();
    if (!range.known) {
        if (!gl_indices_read(call, &fetch->given))
            return false;
        range = scan_range(fetch->given, can_restart, fetch->restart);
        if (kept)
            *kept = range;
    }
    fetch->low = range.low;
    fetch->high = range.high;
    fetch->restarts = range.restarts;
    return fetch->low != NO_INDEX;
}

/* Answers the indices of a call with indices, and reads them when read_range did not have
to. 02-12-2026 */
const std::vector<uint32_t> &given_of(const gl_draw_call_t &call, fetch_t *fetch) {
    if (fetch->given.empty())
        gl_indices_read(call, &fetch->given);
    return fetch->given;
}

/* Decides the kind of primitive of a call and makes the indices of the layer's own where
the call's cannot be used as they lie in their buffer. 01-12-2026 */
gl_frame_drop_t shape_indices(const gl_draw_call_t &call, fetch_t *fetch, uint8_t *topology,
        bool *restart) {
    const bool indexed = call.index_type != 0;
    const bool filled = call.mode == GL_TRIANGLES || call.mode == GL_TRIANGLE_STRIP
            || call.mode == GL_TRIANGLE_FAN;
    const bool native = native_topology(call.mode, topology)
            && (!filled || (GLenum)gl_get(GL_POLYGON_MODE) == GL_FILL);
    if (!native) {
        std::vector<uint32_t> corners;
        if (fetch->restarts || !cut(call.mode, (size_t)call.count, &corners, topology))
            return GL_FRAME_DROP_PRIMITIVE;
        for (uint32_t corner : corners)
            fetch->made.push_back(indexed ? given_of(call, fetch)[corner] : corner);
        return GL_FRAME_DROP_COUNT;
    }
    if (fetch->restarts && !is_strip(*topology))
        return GL_FRAME_DROP_PRIMITIVE;
    *restart = fetch->restarts;
    const uint32_t largest = (uint32_t)((1ull << (8 * index_size(call.index_type))) - 1);
    const bool as_they_lie = indexed && element_buffer() && call.index_type != GL_UNSIGNED_BYTE
            && (!fetch->restarts || fetch->restart == largest);
    if (indexed && !as_they_lie) {
        for (uint32_t index : given_of(call, fetch))
            fetch->made.push_back(fetch->restarts && index == fetch->restart ? NO_INDEX : index);
    }
    return GL_FRAME_DROP_COUNT;
}

/* Gives the draw its indices. 01-12-2026 */
bool feed_indices(const gl_draw_call_t &call, const fetch_t &fetch,
        gl_frame_program_draw_t *draw) {
    draw->count = (uint32_t)call.count;
    if (!fetch.made.empty()) {
        const size_t bytes = fetch.made.size() * sizeof(uint32_t);
        draw->count = (uint32_t)fetch.made.size();
        draw->index_bytes = sizeof(uint32_t);
        draw->indices = {gl_bytes_new(fetch.made.data(), bytes), 0, (uint32_t)bytes};
    } else if (call.index_type != 0) {
        const size_t each = index_size(call.index_type);
        draw->index_bytes = (uint8_t)each;
        draw->indices = gl_buffer_span(element_buffer(), reinterpret_cast<size_t>(call.indices),
                each * (size_t)call.count, each);
        return draw->indices.bytes != nullptr;
    }
    return true;
}

/* How the numbers of an array are stored, by the type OpenGL names. 01-12-2026 */
bool stored_as(GLenum type, uint8_t *number, size_t *bytes) {
    switch (type) {
        case GL_FLOAT: *number = GL_FRAME_F32; *bytes = 4; return true;
        case GL_HALF_FLOAT: *number = GL_FRAME_F16; *bytes = 2; return true;
        case GL_BYTE: *number = GL_FRAME_I8; *bytes = 1; return true;
        case GL_UNSIGNED_BYTE: *number = GL_FRAME_U8; *bytes = 1; return true;
        case GL_SHORT: *number = GL_FRAME_I16; *bytes = 2; return true;
        case GL_UNSIGNED_SHORT: *number = GL_FRAME_U16; *bytes = 2; return true;
        case GL_INT: *number = GL_FRAME_I32; *bytes = 4; return true;
        case GL_UNSIGNED_INT: *number = GL_FRAME_U32; *bytes = 4; return true;
    }
    return false;
}

/* Answers the stored kind of the same width with the sign the shader reads. 01-12-2026 */
uint8_t with_sign_of(uint8_t number, uint8_t wanted) {
    const bool is_unsigned = wanted == GL_FRAME_U32;
    switch (number) {
        case GL_FRAME_I8: case GL_FRAME_U8: return is_unsigned ? GL_FRAME_U8 : GL_FRAME_I8;
        case GL_FRAME_I16: case GL_FRAME_U16: return is_unsigned ? GL_FRAME_U16 : GL_FRAME_I16;
    }
    return is_unsigned ? GL_FRAME_U32 : GL_FRAME_I32;
}

/* Which vertices and which instances a draw fetches. 01-12-2026 */
struct range_t {
    size_t first_vertex, vertices, first_instance, instances;
};

/* Feeds one location of the program from one array. It answers false for an array the
renderer cannot read the way the shader wants: whole numbers where the shader reads floats
that were not asked to be converted, a divisor above 1, a kind of number that is not stored.
01-12-2026 */
bool feed_array(const gl_vertex_source_t &source, int location, uint8_t wanted,
        const range_t &range, gl_frame_program_draw_t *draw) {
    gl_frame_attribute_t attribute;
    size_t bytes = 0;
    if (!stored_as(source.type, &attribute.number, &bytes) || source.divisor > 1
            || source.size < 1 || source.size > 4)
        return false;
    const bool stored_float = attribute.number == GL_FRAME_F32 || attribute.number == GL_FRAME_F16;
    const bool wide = attribute.number == GL_FRAME_I32 || attribute.number == GL_FRAME_U32;
    if (wanted != GL_FRAME_F32) {
        if (!source.integer || stored_float)
            return false;
        attribute.number = with_sign_of(attribute.number, wanted);
        attribute.reading = GL_FRAME_READ_INTEGER;
    } else if (source.integer || (wide && !stored_float)) {
        return false;
    } else {
        attribute.reading = source.normalized && !stored_float ? GL_FRAME_READ_NORMALIZED
                : GL_FRAME_READ_FLOAT;
    }
    const size_t each = (size_t)source.size * bytes;
    const size_t stride = source.stride > 0 ? (size_t)source.stride : each;
    const size_t first = source.divisor ? range.first_instance : range.first_vertex;
    const size_t count = source.divisor ? range.instances : range.vertices;
    const size_t begin = source.pointer + first * stride;
    const size_t length = (count - 1) * stride + each;
    /* The arrays of a draw often lie in one buffer, a vertex after the other, and then
    share the version made for the first of them. 02-12-2026 */
    if (gl_buffer_t *buffer = gl_model.buffers.find(source.buffer))
        attribute.data = gl_buffer_span(buffer, begin, length, VERTEX_STEP, stride);
    else if (source.pointer != 0)
        attribute.data = {gl_bytes_new(reinterpret_cast<const void *>(begin), length), 0,
                (uint32_t)length};
    attribute.location = (uint8_t)location;
    attribute.components = (uint8_t)source.size;
    attribute.per_instance = source.divisor != 0;
    attribute.stride = (uint32_t)stride;
    draw->attributes.push_back(attribute);
    return attribute.data.bytes != nullptr;
}

/* Feeds every vertex input of the program: from the generic attribute at its location when
that array is switched on, and with one value for all vertices otherwise. The old vertex
input is fed from attribute 0, which OpenGL lets stand for it. 01-12-2026 */
bool feed_inputs(const gl_glsl_program_t &translation, const range_t &range,
        gl_frame_program_draw_t *draw) {
    const gl_vertex_array_t &array = *gl_bound_vertex_array();
    gl_constants_t constants;
    for (const gl_glsl_input_t &input : translation.inputs) {
        int columns = 1;
        const uint8_t wanted = gl_input_shape(input.type, &columns);
        const int first = input.old == GL_GLSL_INPUT_VERTEX ? 0 : input.location;
        const int last = first + columns * input.count - 1;
        const bool fed = (input.old == GL_GLSL_INPUT_OWN || input.old == GL_GLSL_INPUT_VERTEX)
                && last < GL_VERTEX_ATTRIB_COUNT && array.attributes[first].enabled;
        if (!fed) {
            gl_constants_add(&constants, input, draw);
            continue;
        }
        for (int column = 0; column <= last - first; column++) {
            if (array.attributes[first + column].enabled && feed_array(
                    array.attributes[first + column], input.location + column, wanted, range,
                    draw))
                continue;
            gl_program_note_unserved("the array of the vertex input " + input.name
                    + " cannot be read the way the shader reads it");
            return false;
        }
    }
    gl_constants_finish(constants, draw);
    return true;
}

/* Reads one value of an array of the old style as floats; what the array lacks of four
numbers stays as it is. 01-12-2026 */
bool read_value(const gl_vertex_source_t &source, size_t vertex, float value[4]) {
    uint8_t number = 0;
    size_t bytes = 0;
    if (!stored_as(source.type, &number, &bytes) || source.size < 1 || source.size > 4)
        return false;
    const size_t stride = source.stride > 0 ? (size_t)source.stride : (size_t)source.size * bytes;
    const size_t at = source.pointer + vertex * stride;
    const gl_buffer_t *buffer = gl_model.buffers.find(source.buffer);
    if (buffer && at + (size_t)source.size * bytes > buffer->data.size())
        return false;
    const uint8_t *from = buffer ? buffer->data.data() + at : reinterpret_cast<const uint8_t *>(at);
    if (!from)
        return false;
    for (int i = 0; i < source.size; i++, from += bytes) {
        float f = 0; int8_t i8 = 0; uint8_t u8 = 0; int16_t i16 = 0; uint16_t u16 = 0;
        int32_t i32 = 0; uint32_t u32 = 0;
        const bool scaled = source.normalized;
        switch (number) {
            case GL_FRAME_F32: memcpy(&f, from, 4); value[i] = f; break;
            case GL_FRAME_I8: memcpy(&i8, from, 1); value[i] = scaled ? i8 / 127.0f : i8; break;
            case GL_FRAME_U8: memcpy(&u8, from, 1); value[i] = scaled ? u8 / 255.0f : u8; break;
            case GL_FRAME_I16:
                memcpy(&i16, from, 2); value[i] = scaled ? i16 / 32767.0f : i16; break;
            case GL_FRAME_U16:
                memcpy(&u16, from, 2); value[i] = scaled ? u16 / 65535.0f : u16; break;
            case GL_FRAME_I32: memcpy(&i32, from, 4); value[i] = (float)i32; break;
            case GL_FRAME_U32: memcpy(&u32, from, 4); value[i] = (float)u32; break;
            default: return false;
        }
    }
    return true;
}

} // namespace

bool gl_indices_read(const gl_draw_call_t &call, std::vector<uint32_t> *indices) {
    const size_t each = index_size(call.index_type);
    const gl_buffer_t *buffer = element_buffer();
    const auto *from = static_cast<const uint8_t *>(call.indices);
    if (buffer) {
        const size_t offset = reinterpret_cast<size_t>(call.indices);
        if (offset + each * (size_t)call.count > buffer->data.size())
            return false;
        from = buffer->data.data() + offset;
    }
    if (!from || each == 0)
        return false;
    indices->resize((size_t)call.count);
    for (size_t i = 0; i < indices->size(); i++) {
        uint32_t value = 0;
        memcpy(&value, from + i * each, each);
        (*indices)[i] = value;
    }
    return true;
}

bool gl_vertex_source_bytes(const gl_vertex_source_t &source, size_t *each, size_t *stride) {
    uint8_t number = 0;
    size_t bytes = 0;
    if (!stored_as(source.type, &number, &bytes) || source.size < 1 || source.size > 4)
        return false;
    *each = (size_t)source.size * bytes;
    *stride = source.stride > 0 ? (size_t)source.stride : *each;
    return true;
}

gl_frame_drop_t gl_vertices_read(const gl_glsl_program_t &translation,
        const gl_draw_call_t &call, gl_frame_program_draw_t *draw, uint8_t *topology,
        bool *restart) {
    fetch_t fetch;
    if (!read_range(call, &fetch)) {
        gl_program_note_unserved("the indices of a draw cannot be read");
        return GL_FRAME_DROP_PROGRAM_INPUT;
    }
    const gl_frame_drop_t fault = shape_indices(call, &fetch, topology, restart);
    if (fault != GL_FRAME_DROP_COUNT)
        return fault;
    /* The vertices are numbered from the lowest one fetched; an index of the call reaches
    its vertex through the offset, and a list made for a call without indices already counts
    from the call's first vertex. 01-12-2026 */
    const bool indexed = call.index_type != 0;
    const int64_t lowest = (int64_t)fetch.low + (indexed ? call.base_vertex : 0);
    if (lowest < 0 || !feed_indices(call, fetch, draw)) {
        gl_program_note_unserved("the indices of a draw cannot be read");
        return GL_FRAME_DROP_PROGRAM_INPUT;
    }
    draw->vertex_offset = indexed ? -(int32_t)fetch.low : 0;
    draw->instances = (uint32_t)call.instances;
    const int32_t numbers[4] = {(int32_t)lowest, call.base_vertex, (int32_t)call.base_instance,
            call.draw_id};
    std::copy(numbers, numbers + 4, draw->numbers);
    const range_t range = {(size_t)lowest, (size_t)(fetch.high - fetch.low) + 1,
            call.base_instance, (size_t)call.instances};
    return feed_inputs(translation, range, draw) ? GL_FRAME_DROP_COUNT
            : GL_FRAME_DROP_PROGRAM_INPUT;
}

bool gl_vertices_gather(const gl_draw_call_t &call, std::vector<gl_frame_vertex_t> *vertices) {
    const gl_vertex_array_t &array = *gl_bound_vertex_array();
    std::vector<uint32_t> indices;
    if (call.index_type != 0 && !gl_indices_read(call, &indices))
        return false;
    gl_frame_vertex_t current = {{0, 0, 0, 1}, {}, {}, {}};
    float coordinate[4] = {0, 0, 0, 1};
    gl_read(GL_CURRENT_COLOR, current.color, 4);
    gl_read(GL_CURRENT_TEXTURE_COORDS, coordinate, 4);
    gl_read(GL_CURRENT_NORMAL, current.normal, 3);
    for (GLsizei i = 0; i < call.count; i++) {
        const size_t vertex = call.index_type != 0 ? (size_t)indices[i] + call.base_vertex
                : (size_t)call.first + i;
        gl_frame_vertex_t gathered = current;
        /* A colour of three numbers is opaque. 01-12-2026 */
        if (array.old_color.enabled)
            gathered.color[3] = 1;
        float uv[4], normal[4] = {};
        std::copy(coordinate, coordinate + 4, uv);
        std::copy(current.normal, current.normal + 3, normal);
        if (!read_value(array.old_vertex, vertex, gathered.pos)
                || (array.old_color.enabled && !read_value(array.old_color, vertex,
                        gathered.color))
                || (array.old_texcoord[0].enabled && !read_value(array.old_texcoord[0], vertex,
                        uv))
                || (array.old_normal.enabled && !read_value(array.old_normal, vertex, normal)))
            return false;
        std::copy(normal, normal + 3, gathered.normal);
        gathered.uv[0] = uv[0];
        gathered.uv[1] = uv[1];
        vertices->push_back(gathered);
    }
    return true;
}
