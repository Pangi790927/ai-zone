/**
 * @file gl_test_scenes_stores.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * scenes that draw with a storage block too large to be handed to the renderer whole, so
 * that it is kept in a buffer on the card and written in parts: a buffer written through
 * calls between its draws, a buffer that stays mapped while it is drawn from, and parts of
 * one buffer bound one after the other. Every scene draws squares of 60 pixels in a row, in
 * pixels of the window counted from its lower left corner, each in the colour that one
 * entry of the block held when the square was drawn; tests/gl/stores.lua knows the
 * colours. 01-12-2026
 */

#include <algorithm>
#include <cstring>
#include <vector>

#include <glad/glad.h>

#include "gl_layer/gl_test_scenes.h"

namespace {

/* The block holds this many colours of four floats, half a mebibyte. 01-12-2026 */
const int ENTRIES = 32768;
const GLsizeiptr ENTRY_BYTES = 4 * sizeof(float);
const GLsizeiptr STORE_BYTES = ENTRIES * ENTRY_BYTES;

/* The entry most of the squares take their colour from; it lies far into the block.
01-12-2026 */
const int ENTRY = 20000;

const char *const STORE_VERTEX =
        "#version 430\n"
        "layout(location = 0) in vec2 pos;\n"
        "uniform mat4 mvp;\n"
        "uniform int entry;\n"
        "uniform vec2 shift;\n"
        "layout(std430, binding = 0) readonly buffer Colours { vec4 colours[]; };\n"
        "out vec3 vcol;\n"
        "void main() {\n"
        "    vcol = colours[entry].rgb;\n"
        "    gl_Position = mvp * vec4(pos * 60.0 + shift, 0.0, 1.0);\n"
        "}\n";

/* What a scene draws with: the program, the vertex array of a unit square, its buffer of
corners, its buffer for the block, which the program reads at the binding point 0, and a
small buffer that is no part of the drawing. 01-12-2026 */
struct setup_t {
    GLuint program = 0;
    GLuint array = 0;
    GLuint buffers[3] = {};
};

/* Makes the program and the unit square, and leaves the buffer of the block bound as the
storage buffer, without a data store yet. 01-12-2026 */
setup_t begin() {
    const float corners[] = {0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1};
    setup_t setup;
    glGenVertexArrays(1, &setup.array);
    glBindVertexArray(setup.array);
    glGenBuffers(3, setup.buffers);
    glBindBuffer(GL_ARRAY_BUFFER, setup.buffers[0]);
    glBufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    setup.program = gl_test_program(STORE_VERTEX, GL_TEST_PLAIN_FRAGMENT, nullptr);
    gl_test_use(setup.program);
    glUniform4f(glGetUniformLocation(setup.program, "tint"), 1, 1, 1, 1);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, setup.buffers[1]);
    return setup;
}

void end(const setup_t &setup) {
    glUseProgram(0);
    glBindVertexArray(0);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    glDeleteVertexArrays(1, &setup.array);
    glDeleteBuffers(3, setup.buffers);
    glDeleteProgram(setup.program);
}

/* Draws the square number `place` of the row at the height y, in the colour of an entry of
the block. 01-12-2026 */
void square(const setup_t &setup, int place, float y, int entry) {
    glUniform1i(glGetUniformLocation(setup.program, "entry"), entry);
    glUniform2f(glGetUniformLocation(setup.program, "shift"), 100.0f + 100.0f * place, y);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

/* Writes one entry of the bound storage buffer through glBufferSubData. 01-12-2026 */
void set_entry(int entry, float r, float g, float b) {
    const float colour[4] = {r, g, b, 1};
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, entry * ENTRY_BYTES, ENTRY_BYTES, colour);
}

/* Six squares at y = 100, each drawn after the block was written another way: one entry
written by a call, red; the same entry written again, green, while the first square stays
red; the entry written through a mapping that is closed again, blue; the whole buffer given
anew, yellow in every entry; the last entry of the block, cyan; and an entry copied from
another place of the buffer, magenta. 01-12-2026 */
void scene_store_writes() {
    const setup_t setup = begin();
    glBufferData(GL_SHADER_STORAGE_BUFFER, STORE_BYTES, nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, setup.buffers[1]);
    set_entry(ENTRY, 1, 0, 0);
    square(setup, 0, 100, ENTRY);
    set_entry(ENTRY, 0, 1, 0);
    square(setup, 1, 100, ENTRY);

    const float blue[4] = {0, 0, 1, 1};
    memcpy(glMapBufferRange(GL_SHADER_STORAGE_BUFFER, ENTRY * ENTRY_BYTES, ENTRY_BYTES,
            GL_MAP_WRITE_BIT), blue, sizeof(blue));
    glUnmapBuffer(GL_SHADER_STORAGE_BUFFER);
    square(setup, 2, 100, ENTRY);

    std::vector<float> yellow((size_t)ENTRIES * 4, 1.0f);
    for (int entry = 0; entry < ENTRIES; entry++)
        yellow[(size_t)entry * 4 + 2] = 0;
    glBufferData(GL_SHADER_STORAGE_BUFFER, STORE_BYTES, yellow.data(), GL_DYNAMIC_DRAW);
    square(setup, 3, 100, ENTRY);

    set_entry(ENTRIES - 1, 0, 1, 1);
    square(setup, 4, 100, ENTRIES - 1);

    set_entry(6, 1, 0, 1);
    glBindBuffer(GL_COPY_READ_BUFFER, setup.buffers[1]);
    glCopyBufferSubData(GL_COPY_READ_BUFFER, GL_SHADER_STORAGE_BUFFER, 6 * ENTRY_BYTES,
            ENTRY * ENTRY_BYTES, ENTRY_BYTES);
    glBindBuffer(GL_COPY_READ_BUFFER, 0);
    square(setup, 5, 100, ENTRY);
    end(setup);
}

/* Six squares at y = 300 from a buffer that stays mapped for writing while it is drawn
from, and is written through the pointer alone. The mapping need not be flushed, so the
layer sees what was written at the first draw after the buffer was bound or a sync point was
passed. The entry is red at the first draw; green, and a sync object is asked for; blue,
and the buffer is bound to its point again; then yellow with nothing between, which the
fourth draw does not see, so its square is blue; a wait for the sync object, after which the
fifth square is yellow. Last the buffer is mapped anew with the duty to flush, the entry is
written cyan and flushed, and the sixth square is cyan. 01-12-2026 */
void scene_store_mapped() {
    const setup_t setup = begin();
    const GLbitfield kept = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT;
    glBufferStorage(GL_SHADER_STORAGE_BUFFER, STORE_BYTES, nullptr, kept | GL_MAP_COHERENT_BIT);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, setup.buffers[1]);
    auto *colours = static_cast<float *>(glMapBufferRange(GL_SHADER_STORAGE_BUFFER, 0,
            STORE_BYTES, kept | GL_MAP_COHERENT_BIT));
    const auto write = [&](float r, float g, float b) {
        const float colour[4] = {r, g, b, 1};
        std::copy(colour, colour + 4, colours + (size_t)ENTRY * 4);
    };
    write(1, 0, 0);
    square(setup, 0, 300, ENTRY);
    write(0, 1, 0);
    const GLsync sync = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    square(setup, 1, 300, ENTRY);
    write(0, 0, 1);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, setup.buffers[1]);
    square(setup, 2, 300, ENTRY);
    write(1, 1, 0);
    square(setup, 3, 300, ENTRY);
    glClientWaitSync(sync, 0, 0);
    square(setup, 4, 300, ENTRY);
    glDeleteSync(sync);

    glUnmapBuffer(GL_SHADER_STORAGE_BUFFER);
    colours = static_cast<float *>(glMapBufferRange(GL_SHADER_STORAGE_BUFFER, 0, STORE_BYTES,
            kept | GL_MAP_FLUSH_EXPLICIT_BIT));
    write(0, 1, 1);
    glFlushMappedBufferRange(GL_SHADER_STORAGE_BUFFER, ENTRY * ENTRY_BYTES, ENTRY_BYTES);
    square(setup, 5, 300, ENTRY);
    glUnmapBuffer(GL_SHADER_STORAGE_BUFFER);
    end(setup);
}

/* Three squares at y = 500 from one buffer of three parts, each as large as the block of
the other scenes and filled with one colour: red, green and blue. Before each draw another
part is bound to the point of the block, and every square reads the same entry of its part.
After a part is bound to the point, the small buffer is bound to the target itself and
given white bytes, which leaves the point as it is. 01-12-2026 */
void scene_store_ranges() {
    const setup_t setup = begin();
    std::vector<float> parts((size_t)ENTRIES * 4 * 3, 0.0f);
    for (int part = 0; part < 3; part++) {
        for (int entry = 0; entry < ENTRIES; entry++) {
            float *colour = &parts[((size_t)part * ENTRIES + entry) * 4];
            colour[part] = 1;
            colour[3] = 1;
        }
    }
    glBufferData(GL_SHADER_STORAGE_BUFFER, 3 * STORE_BYTES, parts.data(), GL_STATIC_DRAW);
    for (int part = 0; part < 3; part++) {
        glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 0, setup.buffers[1], part * STORE_BYTES,
                STORE_BYTES);
        const float white[4] = {1, 1, 1, 1};
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, setup.buffers[2]);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(white), white, GL_STATIC_DRAW);
        square(setup, part, 500, ENTRY);
    }
    end(setup);
}

} // namespace

const gl_test_scene_t GL_TEST_STORE_SCENES[] = {
    {"store_writes", scene_store_writes},
    {"store_mapped", scene_store_mapped},
    {"store_ranges", scene_store_ranges},
};

const int GL_TEST_STORE_SCENE_COUNT = std::size(GL_TEST_STORE_SCENES);
