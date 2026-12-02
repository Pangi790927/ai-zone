#ifndef GL_FRAME_PROGRAM_H
#define GL_FRAME_PROGRAM_H

/**
 * @file gl_frame_program.h
 * This header declares what a recorded draw carries: the translated shader program it is
 * drawn with, which is the one OpenGL was given or the one the layer wrote for a draw of fixed
 * function, and everything the program reads, as it stood when the draw was asked for. The
 * renderer replays the draw after RecoilEngine has gone on and has written its buffers and
 * uniforms again, so nothing here points into memory that OpenGL can still change: bytes are
 * kept as versions that never change once a draw holds them, and a version is shared by all
 * the draws that saw the same bytes. Like gl_frame.h, the header names neither OpenGL nor
 * Vulkan. 01-12-2026
 */

#include <cstdint>
#include <memory>
#include <vector>

#include "gl_layer/gl_frame.h"
#include "gl_layer/gl_glsl.h"

/**
 * gl_frame_bytes_t is one version of some bytes: of a part of a buffer, of the uniforms of a
 * program, or of vertices and indices the layer put together itself. The bytes do not change
 * once a draw holds the version. 01-12-2026
 */
struct gl_frame_bytes_t {
    uint64_t serial = 0;  /* A number no other version of the run has. 01-12-2026 */
    std::vector<uint8_t> bytes;
};

using gl_frame_bytes_p = std::shared_ptr<const gl_frame_bytes_t>;

/**
 * gl_frame_span_t is a run of bytes inside a version: where it begins and how long it is.
 * 01-12-2026
 */
struct gl_frame_span_t {
    gl_frame_bytes_p bytes;
    uint32_t offset = 0;
    uint32_t size = 0;
};

/* The kind of number one component of a vertex attribute is stored as. 01-12-2026 */
enum gl_frame_number_t : uint8_t {
    GL_FRAME_F32, GL_FRAME_F16, GL_FRAME_I8, GL_FRAME_U8, GL_FRAME_I16, GL_FRAME_U16,
    GL_FRAME_I32, GL_FRAME_U32
};

/* How the shader gets a stored whole number: turned into the float of the same value, scaled
to the range from 0 or -1 to 1, or as the whole number it is. A stored float is read as it
is. 01-12-2026 */
enum gl_frame_reading_t : uint8_t {
    GL_FRAME_READ_FLOAT, GL_FRAME_READ_NORMALIZED, GL_FRAME_READ_INTEGER
};

/**
 * gl_frame_attribute_t feeds one vertex input of the program: the location, how a value is
 * stored, and the bytes, which begin at the value of the first vertex the draw fetches, or
 * of the first instance when the value changes from instance to instance. A stride of 0
 * gives every vertex the same value. 01-12-2026
 */
struct gl_frame_attribute_t {
    uint8_t location = 0;
    uint8_t number = GL_FRAME_F32;
    uint8_t components = 4;
    uint8_t reading = GL_FRAME_READ_FLOAT;
    uint8_t per_instance = 0;
    uint32_t stride = 0;
    gl_frame_span_t data;
};

/**
 * gl_frame_store_t names the bytes of one buffer of OpenGL that the renderer keeps in a
 * buffer of its own on the card, for a buffer too large to be handed over as versions. The
 * buffer on the card starts with unknown bytes and is brought up to date by the items of the
 * kind GL_FRAME_WRITE that name the store, each of which sets a run of its bytes. The items
 * of the frames are replayed in the order they were recorded, so a draw reads from a store
 * what the writes recorded before it left there, and nothing of the writes recorded after
 * it. 01-12-2026
 */
struct gl_frame_store_t {
    uint64_t serial = 0;  /* A number no other store of the run has. 01-12-2026 */
    uint64_t size = 0;    /* The bytes the buffer on the card has. 01-12-2026 */
};

using gl_frame_store_p = std::shared_ptr<const gl_frame_store_t>;

/**
 * gl_frame_write_t is what an item of the kind GL_FRAME_WRITE does: it sets the bytes of a
 * store from `offset` on to the bytes of a run. 01-12-2026
 */
struct gl_frame_write_t {
    gl_frame_store_p store;
    uint64_t offset = 0;
    gl_frame_span_t data;
};

/**
 * gl_frame_block_t feeds one named block of the program, at its descriptor binding: with a
 * run of bytes inside a version, or with `store_size` bytes of a store from `store_offset`
 * on, as the writes recorded before the draw left them. `store` is null for a block fed
 * from a version. 01-12-2026
 */
struct gl_frame_block_t {
    uint32_t binding = 0;
    bool storage = false;
    gl_frame_span_t data;
    gl_frame_store_p store;
    uint64_t store_offset = 0;
    uint64_t store_size = 0;
};

/**
 * gl_frame_texture_t feeds one element of one sampler of the program: pixels the layer
 * keeps, or a picture that was drawn, or neither, which samples opaque black as a texture
 * without an image does; and how it is sampled. `shape` is the shape the sampler reads, a
 * gl_frame_shape_t, which the pixels or the picture have when there are any, and `depth` is
 * true for a sampler that compares with depth; the picture is then one of depth, or absent,
 * which samples the farthest depth. A picture of depth is also given to a sampler of colour,
 * which reads its depth as red. 01-12-2026
 */
struct gl_frame_texture_t {
    uint32_t binding = 0;
    uint32_t element = 0;
    uint8_t shape = GL_FRAME_SHAPE_2D;
    bool depth = false;
    std::shared_ptr<const gl_frame_pixels_t> pixels;
    gl_frame_surface_p surface;
    gl_frame_sampling_t sampling;
};

/**
 * gl_frame_program_draw_t is the part of an item that a draw adds. The vertices are numbered
 * from the first one the draw fetches: a draw without indices draws `count` vertices from 0,
 * and a draw with indices adds `vertex_offset` to every index. Instances are numbered from
 * 0. 01-12-2026
 */
struct gl_frame_program_draw_t {
    std::shared_ptr<const gl_glsl_program_t> program;
    /* True for a draw of fixed function, whose program the layer wrote itself. 01-12-2026 */
    bool fixed = false;
    std::vector<gl_frame_attribute_t> attributes;
    /* The indices, of 2 or 4 bytes each; `index_bytes` is 0 for a draw without indices.
    01-12-2026 */
    gl_frame_span_t indices;
    uint8_t index_bytes = 0;
    uint32_t count = 0;
    uint32_t instances = 1;
    int32_t vertex_offset = 0;
    /* The values of the uniforms outside every block, laid out as the program's block of
    them; null when the program reads none. 01-12-2026 */
    gl_frame_bytes_p uniforms;
    std::vector<gl_frame_block_t> blocks;
    std::vector<gl_frame_texture_t> textures;
    /* The last two members of gl_glsl_draw_t but for the first two numbers of `clip`, which
    the item itself tells. 01-12-2026 */
    bool own_point_size = false;
    int32_t clip_distances = 0;
    int32_t numbers[4] = {};
};

#endif
