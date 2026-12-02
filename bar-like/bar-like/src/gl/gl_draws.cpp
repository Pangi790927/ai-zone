/**
 * @file gl_draws.cpp
 * This file answers the OpenGL functions that draw from arrays: glDrawArrays, glDrawElements
 * and their forms with instances, a base vertex, a base instance, several draws at once, and
 * draws whose numbers lie in a buffer. Every form becomes one or more draws of one shape. A
 * draw with a shader program is recorded with a version of everything it reads. A draw from
 * the arrays of the old style has its vertices gathered and is recorded as a primitive given
 * vertex by vertex, with or without a program. Any other draw without a program is left out
 * and counted. While a display list is open a draw is kept in the list instead, by
 * gl_list_draws.cpp. 01-12-2026
 */

#include <cstring>
#include <utility>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_shaded.h"

namespace {

/* What a draw with a shader program reads beside its vertices: where it goes, and what its
program reads, or why it cannot be served. 02-12-2026 */
struct program_read_t {
    bool done = false;
    gl_frame_drop_t fault = GL_FRAME_DROP_COUNT;
    gl_target_t target;
    gl_frame_program_draw_t draw;
};

/* While one call of OpenGL makes several draws, what the first of them read, which is what
each of the others reads too, because nothing of the state changes between them; null
otherwise. 02-12-2026 */
program_read_t *shared_read = nullptr;

/* Reads where a draw goes and what its program reads, unless that was read already.
02-12-2026 */
void read_once(gl_program_t *program, program_read_t *read) {
    if (read->done)
        return;
    read->done = true;
    read->fault = gl_target_of_draw(&read->target);
    if (read->fault == GL_FRAME_DROP_COUNT)
        read->fault = gl_program_read(program, read->target, &read->draw);
}

/* Records a draw with a shader program, or leaves it out and counts why. 02-12-2026 */
void draw_with_program(gl_program_t *program, const gl_draw_call_t &call) {
    program_read_t own;
    program_read_t *read = shared_read ? shared_read : &own;
    read_once(program, read);
    gl_frame_drop_t fault = read->fault;
    auto draw = std::make_shared<gl_frame_program_draw_t>(read->draw);
    uint8_t topology = GL_FRAME_TRIANGLES;
    bool restart = false;
    if (fault == GL_FRAME_DROP_COUNT)
        fault = gl_vertices_read(*program->translation, call, draw.get(), &topology, &restart);
    if (fault != GL_FRAME_DROP_COUNT)
        gl_record_leave_out(fault, true);
    else
        gl_program_record_item(std::move(draw), topology, restart, read->target);
}

/* Lets the draws that are made while it lives share what the first of them read.
02-12-2026 */
struct shared_scope_t {
    explicit shared_scope_t(program_read_t *read) { shared_read = read; }
    ~shared_scope_t() { shared_read = nullptr; }
};

/* Records one draw from arrays as the arrays stand now. The arrays of the old style are used
when the vertex array of them is switched on and the generic attribute 0, which would stand
for it, is not. 01-12-2026 */
void draw_now(const gl_draw_call_t &call) {
    gl_frame_drop_t fault = GL_FRAME_DROP_COUNT;
    gl_program_t *program = gl_program_in_use(&fault);
    const gl_vertex_array_t *array = gl_bound_vertex_array();
    if (fault != GL_FRAME_DROP_COUNT || !array) {
        gl_record_leave_out(fault != GL_FRAME_DROP_COUNT ? fault : GL_FRAME_DROP_ARRAYS,
                fault != GL_FRAME_DROP_COUNT);
        return;
    }
    if (array->old_vertex.enabled && !array->attributes[0].enabled) {
        if (const std::vector<gl_frame_vertex_t> *vertices = gl_vertices_gathered(call))
            gl_record_primitive(call.mode, *vertices);
        else
            gl_record_leave_out(GL_FRAME_DROP_ARRAYS, false);
        return;
    }
    if (program)
        draw_with_program(program, call);
    else
        gl_record_leave_out(GL_FRAME_DROP_ARRAYS, false);
}

/* Draws from arrays, or, while a display list is open, keeps the draw in the list with its
vertices as they stand; a list that also runs what it takes in draws it as well. A draw of
several instances is not a thing OpenGL keeps in a list, and is drawn at once. A draw the
list cannot keep is left out and counted. 01-12-2026 */
void draw(const gl_draw_call_t &call) {
    if (call.count <= 0 || call.instances <= 0)
        return;
    if (gl_list_open && call.instances == 1) {
        if (!gl_list_keep_draw(call, draw_now))
            gl_record_leave_out(GL_FRAME_DROP_ARRAYS, false);
        if (!gl_list_executes)
            return;
    }
    draw_now(call);
}

void draw_arrays(GLenum mode, GLint first, GLsizei count, GLsizei instances,
        GLuint base_instance) {
    draw({mode, first, count, 0, nullptr, instances, 0, base_instance, 0});
}

void draw_elements(GLenum mode, GLsizei count, GLenum type, const void *indices,
        GLsizei instances, GLint base_vertex, GLuint base_instance) {
    draw({mode, 0, count, type, indices, instances, base_vertex, base_instance, 0});
}

/* Draws the draws whose numbers lie in the buffer bound for that, or, without such a
buffer, in memory of the caller, which the compatibility profile allows: for each, the count,
the instances, the first vertex or index, for a draw with indices what is added to them, and
the first instance. 01-12-2026 */
void draw_indirect(GLenum mode, GLenum type, const void *indirect, GLsizei draws,
        GLsizei stride) {
    const gl_buffer_t *buffer = gl_bound_buffer(GL_DRAW_INDIRECT_BUFFER);
    const size_t each = (type ? 5 : 4) * sizeof(GLuint);
    const size_t step = stride > 0 ? (size_t)stride : each;
    const size_t start = reinterpret_cast<size_t>(indirect);
    program_read_t read;
    const shared_scope_t scope(&read);
    for (GLsizei i = 0; i < draws; i++) {
        GLuint numbers[5] = {};
        const size_t at = start + (size_t)i * step;
        const bool readable = buffer ? at + each <= buffer->data.size() : indirect != nullptr;
        if (!readable) {
            gl_program_note_unserved("the numbers of a draw lie outside the buffer bound for "
                    "them");
            gl_record_leave_out(GL_FRAME_DROP_PROGRAM_INPUT, true);
            return;
        }
        memcpy(numbers, buffer ? buffer->data.data() + at
                : reinterpret_cast<const unsigned char *>(at), each);
        gl_draw_call_t call;
        call.mode = mode;
        call.count = (GLsizei)numbers[0];
        call.instances = (GLsizei)numbers[1];
        call.draw_id = i;
        if (type) {
            const size_t first = (size_t)numbers[2] * (type == GL_UNSIGNED_INT ? 4 : 2);
            call.index_type = type;
            call.indices = reinterpret_cast<const void *>(first);
            call.base_vertex = (GLint)numbers[3];
            call.base_instance = numbers[4];
        } else {
            call.first = (GLint)numbers[2];
            call.base_instance = numbers[3];
        }
        draw(call);
    }
}

void install_single_draws() {
    GL_ANSWER(DrawArrays, [](GLenum mode, GLint first, GLsizei count) {
        draw_arrays(mode, first, count, 1, 0); });
    GL_ANSWER(DrawArraysInstanced, [](GLenum mode, GLint first, GLsizei count, GLsizei n) {
        draw_arrays(mode, first, count, n, 0); });
    GL_ANSWER(DrawArraysInstancedBaseInstance, draw_arrays);
    GL_ANSWER(DrawElements, [](GLenum mode, GLsizei count, GLenum type, const void *indices) {
        draw_elements(mode, count, type, indices, 1, 0, 0); });
    GL_ANSWER(DrawRangeElements, [](GLenum mode, GLuint, GLuint, GLsizei count, GLenum type,
            const void *indices) { draw_elements(mode, count, type, indices, 1, 0, 0); });
    GL_ANSWER(DrawElementsInstanced, [](GLenum mode, GLsizei count, GLenum type,
            const void *indices, GLsizei n) {
        draw_elements(mode, count, type, indices, n, 0, 0); });
    GL_ANSWER(DrawElementsBaseVertex, [](GLenum mode, GLsizei count, GLenum type,
            const void *indices, GLint base) {
        draw_elements(mode, count, type, indices, 1, base, 0); });
    GL_ANSWER(DrawRangeElementsBaseVertex, [](GLenum mode, GLuint, GLuint, GLsizei count,
            GLenum type, const void *indices, GLint base) {
        draw_elements(mode, count, type, indices, 1, base, 0); });
    GL_ANSWER(DrawElementsInstancedBaseVertex, [](GLenum mode, GLsizei count, GLenum type,
            const void *indices, GLsizei n, GLint base) {
        draw_elements(mode, count, type, indices, n, base, 0); });
    GL_ANSWER(DrawElementsInstancedBaseInstance, [](GLenum mode, GLsizei count, GLenum type,
            const void *indices, GLsizei n, GLuint first) {
        draw_elements(mode, count, type, indices, n, 0, first); });
    GL_ANSWER(DrawElementsInstancedBaseVertexBaseInstance, draw_elements);
}

void install_multi_draws() {
    GL_ANSWER(MultiDrawArrays, [](GLenum mode, const GLint *first, const GLsizei *count,
            GLsizei draws) {
        for (GLsizei i = 0; i < draws; i++)
            draw({mode, first[i], count[i], 0, nullptr, 1, 0, 0, i});
    });
    GL_ANSWER(MultiDrawElements, [](GLenum mode, const GLsizei *count, GLenum type,
            const void *const *indices, GLsizei draws) {
        for (GLsizei i = 0; i < draws; i++)
            draw({mode, 0, count[i], type, indices[i], 1, 0, 0, i});
    });
    GL_ANSWER(MultiDrawElementsBaseVertex, [](GLenum mode, const GLsizei *count, GLenum type,
            const void *const *indices, GLsizei draws, const GLint *base) {
        for (GLsizei i = 0; i < draws; i++)
            draw({mode, 0, count[i], type, indices[i], 1, base[i], 0, i});
    });
    GL_ANSWER(DrawArraysIndirect, [](GLenum mode, const void *indirect) {
        draw_indirect(mode, 0, indirect, 1, 0); });
    GL_ANSWER(DrawElementsIndirect, [](GLenum mode, GLenum type, const void *indirect) {
        draw_indirect(mode, type, indirect, 1, 0); });
    GL_ANSWER(MultiDrawArraysIndirect, [](GLenum mode, const void *indirect, GLsizei draws,
            GLsizei stride) { draw_indirect(mode, 0, indirect, draws, stride); });
    GL_ANSWER(MultiDrawElementsIndirect, draw_indirect);
}

} // namespace

void gl_install_draws() {
    install_single_draws();
    install_multi_draws();
}
