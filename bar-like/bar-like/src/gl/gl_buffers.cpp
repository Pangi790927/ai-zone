/**
 * @file gl_buffers.cpp
 * This file answers the OpenGL functions of buffer objects. A buffer of the model owns real
 * memory of the size the caller asked for, so what the caller writes into a buffer, directly
 * or through a mapping, is kept there. A draw is replayed after the caller has gone on and
 * written the buffer again, so it does not read that memory: it is given a version of the
 * bytes it needs, copied when the draw is recorded and shared with the draws that follow
 * while the buffer stays as it is. A write through a call is counted, which tells a version
 * that is out of date; a store that is mapped for writing can change without a call, so its
 * bytes are compared with the version instead. 01-12-2026
 */

#include <algorithm>
#include <atomic>
#include <cstring>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_shaded.h"

namespace {

/* The targets a buffer can be bound to, each with the constant a query reads its binding
with. A target that has numbered binding points also has the two constants a query reads the
start and the size of a numbered binding with. The buffer of indices is absent: its binding
belongs to the vertex array. 01-12-2026 */
struct target_t {
    GLenum target;
    GLenum binding;
    GLenum start = 0;
    GLenum size = 0;
};

const target_t TARGETS[] = {
    {GL_ARRAY_BUFFER, GL_ARRAY_BUFFER_BINDING},
    {GL_UNIFORM_BUFFER, GL_UNIFORM_BUFFER_BINDING, GL_UNIFORM_BUFFER_START,
            GL_UNIFORM_BUFFER_SIZE},
    {GL_SHADER_STORAGE_BUFFER, GL_SHADER_STORAGE_BUFFER_BINDING,
            GL_SHADER_STORAGE_BUFFER_START, GL_SHADER_STORAGE_BUFFER_SIZE},
    {GL_TRANSFORM_FEEDBACK_BUFFER, GL_TRANSFORM_FEEDBACK_BUFFER_BINDING,
            GL_TRANSFORM_FEEDBACK_BUFFER_START, GL_TRANSFORM_FEEDBACK_BUFFER_SIZE},
    {GL_ATOMIC_COUNTER_BUFFER, GL_ATOMIC_COUNTER_BUFFER_BINDING,
            GL_ATOMIC_COUNTER_BUFFER_START, GL_ATOMIC_COUNTER_BUFFER_SIZE},
    {GL_PIXEL_PACK_BUFFER, GL_PIXEL_PACK_BUFFER_BINDING},
    {GL_PIXEL_UNPACK_BUFFER, GL_PIXEL_UNPACK_BUFFER_BINDING},
    {GL_COPY_READ_BUFFER, GL_COPY_READ_BUFFER_BINDING},
    {GL_COPY_WRITE_BUFFER, GL_COPY_WRITE_BUFFER_BINDING},
    {GL_DRAW_INDIRECT_BUFFER, GL_DRAW_INDIRECT_BUFFER_BINDING},
    {GL_DISPATCH_INDIRECT_BUFFER, GL_DISPATCH_INDIRECT_BUFFER_BINDING},
    {GL_TEXTURE_BUFFER, GL_TEXTURE_BUFFER_BINDING},
    {GL_QUERY_BUFFER, GL_QUERY_BUFFER_BINDING},
};

/* Answers what is known of a target, or nullptr for a target that is not known. 01-12-2026 */
const target_t *find_target(GLenum target) {
    for (const target_t &known : TARGETS) {
        if (known.target == target)
            return &known;
    }
    return nullptr;
}

/* Answers the constant a target's binding is kept under, or 0 for a target that is not known.
01-12-2026 */
GLenum binding_of(GLenum target) {
    const target_t *known = find_target(target);
    return known ? known->binding : 0;
}

/* A buffer up to this size is copied whole whenever a draw needs a version of it. A larger
one is copied whole only when it was not written in the frame of OpenGL under way, as a mesh
that stays is not; one that is written in every frame, as a buffer of streamed vertices is,
has only the run copied that the draw reads. 01-12-2026 */
const size_t SMALL_BUFFER = 4096;

/* Counts a write to the store of a buffer, and gives the store another stamp. 02-12-2026 */
void note_write(gl_buffer_t *buffer) {
    static uint64_t stamps = 0;
    buffer->writes++;
    buffer->written_in = gl_frames_finished();
    buffer->stamp = ++stamps;
}

GLuint bound_name(GLenum target) {
    if (target == GL_ELEMENT_ARRAY_BUFFER) {
        gl_vertex_array_t *array = gl_bound_vertex_array();
        return array ? array->element_buffer : 0;
    }
    const GLenum binding = binding_of(target);
    return binding ? (GLuint)gl_get(binding) : 0;
}

/* A name that glGenBuffers did not hand out becomes a buffer when it is first bound, which the
compatibility profile allows. 01-12-2026 */
void bind_buffer(GLenum target, GLuint buffer) {
    if (buffer != 0)
        gl_model.buffers.objects[buffer].binds++;
    if (target == GL_ELEMENT_ARRAY_BUFFER) {
        if (gl_vertex_array_t *array = gl_bound_vertex_array())
            array->element_buffer = buffer;
    } else if (const GLenum binding = binding_of(target)) {
        gl_set(binding, {(double)buffer});
    } else {
        gl_note_unanswered("glBindBuffer", target);
    }
}

/* A buffer bound to a numbered point of a target is also bound to the target itself. The
numbered binding is kept with the part of the buffer it covers; a size of 0 stands for the
whole buffer. 01-12-2026 */
void bind_buffer_range(GLenum target, GLuint index, GLuint buffer, GLintptr offset,
        GLsizeiptr size) {
    bind_buffer(target, buffer);
    const target_t *known = find_target(target);
    if (!known || known->start == 0)
        return;
    gl_set(gl_point_key(known->binding, index), {(double)buffer});
    gl_set(gl_point_key(known->start, index), {(double)offset});
    gl_set(gl_point_key(known->size, index), {(double)size});
}

void bind_buffer_base(GLenum target, GLuint index, GLuint buffer) {
    bind_buffer_range(target, index, buffer, 0, 0);
}

void gen_buffers(GLsizei count, GLuint *names) {
    for (GLsizei i = 0; i < count; i++)
        names[i] = gl_model.buffers.create();
}

/* A deleted buffer is no longer bound anywhere. 01-12-2026 */
void unbind_everywhere(GLuint buffer) {
    for (const target_t &known : TARGETS) {
        if ((GLuint)gl_get(known.binding) == buffer)
            gl_set(known.binding, {0});
    }
    for (auto &[name, array] : gl_model.vertex_arrays.objects) {
        if (array.element_buffer == buffer)
            array.element_buffer = 0;
    }
}

void delete_buffers(GLsizei count, const GLuint *names) {
    for (GLsizei i = 0; i < count; i++) {
        if (names[i] != 0 && gl_model.buffers.objects.erase(names[i]))
            unbind_everywhere(names[i]);
    }
}

GLboolean is_buffer(GLuint buffer) {
    return gl_model.buffers.find(buffer) != nullptr;
}

/* Gives a buffer a new store of `size` bytes, copied from `data` or filled with zeros.
01-12-2026 */
void fill_store(gl_buffer_t *buffer, GLsizeiptr size, const void *data) {
    const auto *bytes = static_cast<const unsigned char *>(data);
    if (bytes)
        buffer->data.assign(bytes, bytes + size);
    else
        buffer->data.assign(size, 0);
    buffer->mapped = false;
    note_write(buffer);
    gl_store_note_new(buffer);
}

void buffer_data(GLenum target, GLsizeiptr size, const void *data, GLenum usage) {
    gl_buffer_t *buffer = gl_bound_buffer(target);
    if (!buffer || size < 0)
        return;
    fill_store(buffer, size, data);
    buffer->usage = usage;
    buffer->immutable = false;
}

void buffer_storage(GLenum target, GLsizeiptr size, const void *data, GLbitfield flags) {
    gl_buffer_t *buffer = gl_bound_buffer(target);
    if (!buffer || size < 0)
        return;
    fill_store(buffer, size, data);
    buffer->storage_flags = flags;
    buffer->immutable = true;
}

bool in_store(const gl_buffer_t *buffer, GLintptr offset, GLsizeiptr size) {
    return buffer && offset >= 0 && size >= 0
            && (size_t)offset + (size_t)size <= buffer->data.size();
}

void buffer_sub_data(GLenum target, GLintptr offset, GLsizeiptr size, const void *data) {
    gl_buffer_t *buffer = gl_bound_buffer(target);
    if (!in_store(buffer, offset, size) || !data || size <= 0)
        return;
    memcpy(buffer->data.data() + offset, data, size);
    note_write(buffer);
    gl_store_note_write(buffer, (size_t)offset, (size_t)size);
}

/* Fills the store of the buffer bound to a target with one value, given as the pixel of a
layout, again and again; without a value the store is filled with zeros. 01-12-2026 */
void clear_buffer_data(GLenum target, GLenum, GLenum format, GLenum type, const void *data) {
    gl_buffer_t *buffer = gl_bound_buffer(target);
    if (!buffer || buffer->data.empty())
        return;
    size_t components = 1, bytes = 1;
    switch (format) {
        case GL_RG: case GL_RG_INTEGER: components = 2; break;
        case GL_RGB: case GL_RGB_INTEGER: case GL_BGR: case GL_BGR_INTEGER: components = 3; break;
        case GL_RGBA: case GL_RGBA_INTEGER: case GL_BGRA: case GL_BGRA_INTEGER:
            components = 4;
            break;
    }
    switch (type) {
        case GL_SHORT: case GL_UNSIGNED_SHORT: case GL_HALF_FLOAT: bytes = 2; break;
        case GL_INT: case GL_UNSIGNED_INT: case GL_FLOAT: bytes = 4; break;
    }
    const size_t each = components * bytes;
    std::fill(buffer->data.begin(), buffer->data.end(), (unsigned char)0);
    for (size_t at = 0; data && at + each <= buffer->data.size(); at += each)
        memcpy(buffer->data.data() + at, data, each);
    note_write(buffer);
    gl_store_note_write(buffer, 0, buffer->data.size());
}

void get_buffer_sub_data(GLenum target, GLintptr offset, GLsizeiptr size, void *data) {
    gl_buffer_t *buffer = gl_bound_buffer(target);
    if (in_store(buffer, offset, size) && data && size > 0)
        memcpy(data, buffer->data.data() + offset, size);
}

void copy_buffer_sub_data(GLenum read_target, GLenum write_target, GLintptr read_offset,
        GLintptr write_offset, GLsizeiptr size) {
    gl_buffer_t *from = gl_bound_buffer(read_target);
    gl_buffer_t *to = gl_bound_buffer(write_target);
    if (!in_store(from, read_offset, size) || !in_store(to, write_offset, size) || size <= 0)
        return;
    memmove(to->data.data() + write_offset, from->data.data() + read_offset, size);
    note_write(to);
    gl_store_note_write(to, (size_t)write_offset, (size_t)size);
}

/* The caller gets the memory of the store itself. What it writes there is seen by the next
draw, which compares the store with the version it has while a mapping for writing is open.
01-12-2026 */
void *map_buffer_range(GLenum target, GLintptr offset, GLsizeiptr length, GLbitfield access) {
    gl_buffer_t *buffer = gl_bound_buffer(target);
    if (!in_store(buffer, offset, length))
        return nullptr;
    buffer->mapped = true;
    buffer->map_offset = offset;
    buffer->map_length = length;
    buffer->map_access = access;
    return buffer->data.data() + offset;
}

void *map_buffer(GLenum target, GLenum access) {
    gl_buffer_t *buffer = gl_bound_buffer(target);
    if (!buffer)
        return nullptr;
    GLbitfield bits = GL_MAP_READ_BIT | GL_MAP_WRITE_BIT;
    if (access == GL_READ_ONLY)
        bits = GL_MAP_READ_BIT;
    else if (access == GL_WRITE_ONLY)
        bits = GL_MAP_WRITE_BIT;
    return map_buffer_range(target, 0, buffer->data.size(), bits);
}

/* A mapping for writing that need not be flushed may have changed all of its range.
01-12-2026 */
GLboolean unmap_buffer(GLenum target) {
    gl_buffer_t *buffer = gl_bound_buffer(target);
    if (!buffer || !buffer->mapped)
        return GL_FALSE;
    buffer->mapped = false;
    if (!(buffer->map_access & GL_MAP_WRITE_BIT))
        return GL_TRUE;
    note_write(buffer);
    if (!(buffer->map_access & GL_MAP_FLUSH_EXPLICIT_BIT))
        gl_store_note_unmap(buffer);
    return GL_TRUE;
}

/* The caller tells that it wrote a part of a mapped store, which it counts from the start
of the mapping. 01-12-2026 */
void flush_mapped_buffer_range(GLenum target, GLintptr offset, GLsizeiptr length) {
    gl_buffer_t *buffer = gl_bound_buffer(target);
    if (!buffer || !buffer->mapped || offset < 0 || length <= 0)
        return;
    note_write(buffer);
    gl_store_note_write(buffer, (size_t)(buffer->map_offset + offset), (size_t)length);
}

/* Answers whether a version covers a run of the store that begins a multiple of `step` into
it, and still holds the bytes the store has there. 01-12-2026 */
bool version_holds(const gl_buffer_t &buffer, size_t begin, size_t size, size_t step) {
    if (!buffer.kept || buffer.kept_writes != buffer.writes || begin < buffer.kept_begin)
        return false;
    const size_t into = begin - buffer.kept_begin;
    if (into % step != 0 || into + size > buffer.kept->bytes.size())
        return false;
    const bool unseen_writes = buffer.mapped && (buffer.map_access & GL_MAP_WRITE_BIT);
    return !unseen_writes
            || memcmp(buffer.kept->bytes.data() + into, buffer.data.data() + begin, size) == 0;
}

void get_buffer_parameteriv(GLenum target, GLenum pname, GLint *params) {
    const gl_buffer_t *buffer = gl_bound_buffer(target);
    *params = 0;
    if (!buffer)
        return;
    switch (pname) {
        case GL_BUFFER_SIZE: *params = (GLint)buffer->data.size(); break;
        case GL_BUFFER_USAGE: *params = buffer->usage; break;
        case GL_BUFFER_MAPPED: *params = buffer->mapped; break;
        case GL_BUFFER_ACCESS_FLAGS: *params = buffer->map_access; break;
        case GL_BUFFER_MAP_OFFSET: *params = (GLint)buffer->map_offset; break;
        case GL_BUFFER_MAP_LENGTH: *params = (GLint)buffer->map_length; break;
        case GL_BUFFER_IMMUTABLE_STORAGE: *params = buffer->immutable; break;
        case GL_BUFFER_STORAGE_FLAGS: *params = buffer->storage_flags; break;
        default: gl_note_unanswered("glGetBufferParameteriv", pname);
    }
}

} // namespace

bool gl_is_point_value(GLenum pname) {
    for (const target_t &known : TARGETS) {
        if (known.start != 0 && (pname == known.binding || pname == known.start
                || pname == known.size))
            return true;
    }
    return false;
}

gl_buffer_t *gl_bound_buffer(GLenum target) {
    return gl_model.buffers.find(bound_name(target));
}

std::shared_ptr<gl_frame_bytes_t> gl_bytes_new(const void *data, size_t size) {
    static std::atomic<uint64_t> versions = 0;
    auto bytes = std::make_shared<gl_frame_bytes_t>();
    bytes->serial = ++versions;
    const auto *from = static_cast<const uint8_t *>(data);
    if (from)
        bytes->bytes.assign(from, from + size);
    else
        bytes->bytes.assign(size, 0);
    return bytes;
}

gl_frame_span_t gl_buffer_span(gl_buffer_t *buffer, size_t begin, size_t size, size_t step,
        size_t around) {
    gl_frame_span_t span;
    if (!buffer || size == 0 || begin + size > buffer->data.size())
        return span;
    if (!version_holds(*buffer, begin, size, step)) {
        /* A buffer that this frame did not write is taken whole, so that the draws that
        follow share the version. A version of a run alone begins a multiple of the step
        before the run, so that a run which begins inside it is found in it. 02-12-2026 */
        const bool lasting = buffer->written_in < gl_frames_finished()
                && !(buffer->mapped && (buffer->map_access & GL_MAP_WRITE_BIT));
        const bool whole = begin % step == 0 && (buffer->data.size() <= SMALL_BUFFER || lasting);
        const size_t before = std::min((around + step - 1) / step, begin / step) * step;
        const size_t end = std::min(begin + size + around, buffer->data.size());
        buffer->kept_begin = whole ? 0 : begin - before;
        buffer->kept = gl_bytes_new(buffer->data.data() + buffer->kept_begin,
                whole ? buffer->data.size() : end - buffer->kept_begin);
        buffer->kept_writes = buffer->writes;
    }
    span.bytes = buffer->kept;
    span.offset = (uint32_t)(begin - buffer->kept_begin);
    span.size = (uint32_t)size;
    return span;
}

void gl_install_buffers() {
    for (const target_t &known : TARGETS)
        gl_set(known.binding, {0});
    GL_ANSWER(BindBuffer, bind_buffer);
    GL_ANSWER(BindBufferRange, bind_buffer_range);
    GL_ANSWER(BindBufferBase, bind_buffer_base);
    GL_ANSWER(GenBuffers, gen_buffers);
    GL_ANSWER(DeleteBuffers, delete_buffers);
    GL_ANSWER(IsBuffer, is_buffer);
    GL_ANSWER(BufferData, buffer_data);
    GL_ANSWER(BufferStorage, buffer_storage);
    GL_ANSWER(BufferSubData, buffer_sub_data);
    GL_ANSWER(ClearBufferData, clear_buffer_data);
    GL_ANSWER(GetBufferSubData, get_buffer_sub_data);
    GL_ANSWER(CopyBufferSubData, copy_buffer_sub_data);
    GL_ANSWER(MapBufferRange, map_buffer_range);
    GL_ANSWER(MapBuffer, map_buffer);
    GL_ANSWER(UnmapBuffer, unmap_buffer);
    GL_ANSWER(FlushMappedBufferRange, flush_mapped_buffer_range);
    GL_ANSWER(GetBufferParameteriv, get_buffer_parameteriv);
}
