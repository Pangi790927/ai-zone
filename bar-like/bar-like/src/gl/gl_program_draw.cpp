/**
 * @file gl_program_draw.cpp
 * This file records what a draw made with a shader program reads beside the vertices of its
 * arrays, and appends such a draw to the frame under way. A draw is replayed later, so it is
 * given everything as it stands now: the version of the uniform values of its program, the
 * bytes behind each of its blocks, taken from the buffer bound to the block's binding point
 * as a version or, for a large block, through a buffer the renderer keeps on the card, and
 * for each sampler the texture bound to the unit the sampler names. The
 * file also records the draws whose vertices are given one by one, with a program of the
 * caller or with one the layer wrote for fixed function. 01-12-2026
 */

#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <utility>

#include "gl_layer/gl_pixels.h"
#include "gl_layer/gl_shaded.h"

namespace {

/* A run of bytes for a block begins a multiple of this many bytes into its version, which
is the alignment the layer reports for the offset of a uniform buffer. 01-12-2026 */
const size_t BLOCK_STEP = 256;

/* The constants under which the model keeps the buffer bound to a numbered binding point of
uniform blocks and of storage blocks, with its start and its size. 01-12-2026 */
struct point_names_t {
    GLenum binding, start, size;
};

const point_names_t POINT_NAMES[2] = {
    {GL_UNIFORM_BUFFER_BINDING, GL_UNIFORM_BUFFER_START, GL_UNIFORM_BUFFER_SIZE},
    {GL_SHADER_STORAGE_BUFFER_BINDING, GL_SHADER_STORAGE_BUFFER_START,
            GL_SHADER_STORAGE_BUFFER_SIZE},
};

/* A block with more bytes behind it than this is fed from a buffer the renderer keeps on
the card, which is written in parts; a smaller one is handed over as a version of all its
bytes, which costs less than a buffer of its own. 01-12-2026 */
const size_t STORE_BYTES = 64 * 1024;

/* The buffer bound to the binding point of a block, and the bytes of it the block has
behind it. 01-12-2026 */
struct bound_t {
    gl_buffer_t *buffer = nullptr;
    size_t start = 0;
    size_t size = 0;
};

bound_t bound_to(const gl_program_t &program, const gl_glsl_block_t &block) {
    const auto asked = program.block_bindings.find(block.name);
    const GLuint point = asked == program.block_bindings.end() ? (GLuint)block.point
            : asked->second;
    const point_names_t &names = POINT_NAMES[block.storage];
    bound_t bound;
    bound.buffer = gl_model.buffers.find((GLuint)gl_get(gl_point_key(names.binding, point)));
    bound.start = (size_t)gl_get(gl_point_key(names.start, point));
    bound.size = (size_t)gl_get(gl_point_key(names.size, point));
    if (bound.buffer && bound.size == 0 && bound.start < bound.buffer->data.size())
        bound.size = bound.buffer->data.size() - bound.start;
    return bound;
}

/* Feeds one block from what is bound to its binding point: all the bytes behind a storage
block, whose last member may be an array without a length, and the bytes of its own size
for a uniform block. It answers why the block cannot be fed, or null. 01-12-2026 */
const char *feed_block(const gl_glsl_block_t &block, const bound_t &bound,
        gl_frame_block_t *fed) {
    if (!bound.buffer)
        return "has no buffer at its binding point";
    if (!block.storage && bound.size < (size_t)block.size)
        return "has a buffer too small for it";
    const size_t size = block.storage ? bound.size : (size_t)block.size;
    fed->binding = (uint32_t)block.binding;
    fed->storage = block.storage;
    if (size > STORE_BYTES)
        return gl_store_feed(bound.buffer, bound.start, size, fed) ? nullptr
                : "reaches past its buffer";
    fed->data = gl_buffer_span(bound.buffer, bound.start, size, BLOCK_STEP);
    return fed->data.bytes ? nullptr : "reaches past its buffer";
}

/* Gives every block of the program the bytes of the buffer at its binding point. A block
without a buffer, or with one too small for it, cannot be drawn with. 01-12-2026 */
bool read_blocks(const gl_program_t &program, gl_frame_program_draw_t *draw) {
    for (const gl_glsl_block_t &block : program.translation->blocks) {
        gl_frame_block_t fed;
        const bound_t bound = bound_to(program, block);
        if (const char *fault = feed_block(block, bound, &fed)) {
            gl_program_note_unserved("the block " + block.name + " " + fault + ": it has "
                    + std::to_string(bound.size) + " bytes from the byte "
                    + std::to_string(bound.start) + " of a buffer of "
                    + std::to_string(bound.buffer ? bound.buffer->data.size() : 0));
            return false;
        }
        draw->blocks.push_back(std::move(fed));
    }
    return true;
}

/* What a kind of sampler reads: the target its texture is bound to, the shape, and whether
it compares with depth. The kinds follow gl_glsl_texture_t; the last is not served.
01-12-2026 */
struct sampler_kind_t {
    GLenum target;
    uint8_t shape;
    bool depth;
};

const sampler_kind_t SAMPLER_KINDS[GL_GLSL_TEXTURE_OTHER] = {
    {GL_TEXTURE_2D, GL_FRAME_SHAPE_2D, false},
    {GL_TEXTURE_2D, GL_FRAME_SHAPE_2D, true},
    {GL_TEXTURE_CUBE_MAP, GL_FRAME_SHAPE_CUBE, false},
    {GL_TEXTURE_3D, GL_FRAME_SHAPE_3D, false},
};

/* Answers the texture bound to a target of a texture unit, or nullptr when there is none
with an image. 01-12-2026 */
gl_texture_t *texture_of_unit(GLuint unit, GLenum target) {
    const auto bound = gl_model.bound_textures.find({unit, target});
    if (bound == gl_model.bound_textures.end())
        return nullptr;
    gl_texture_t *texture = gl_model.textures.find(bound->second);
    return texture && texture->target == target && gl_texture_first(*texture) ? texture
            : nullptr;
}

/* Brings what a sampler was given in line with its kind. A sampler that compares needs a
picture of depth, and compares the way the texture says; without one it is left empty and
reads the farthest depth. A sampler of colour does not compare; given a picture of depth it
reads the depth as red, green and blue, as OpenGL has it from the start. Pixels of a format
without colour hold white there, for fixed function, where a shader reads 0. 01-12-2026 */
void fit_to_kind(gl_frame_texture_t *fed) {
    const bool of_depth = fed->surface && fed->surface->depth_stencil;
    if (fed->depth && !of_depth) {
        fed->surface = nullptr;
        fed->pixels = nullptr;
    }
    fed->sampling.compare = fed->depth;
    for (uint8_t &channel : fed->sampling.channels) {
        const bool colour = channel <= GL_FRAME_CHANNEL_BLUE;
        if (fed->pixels && !fed->pixels->has_colour && colour)
            channel = GL_FRAME_CHANNEL_ZERO;
        if (of_depth && !fed->depth)
            channel = colour ? (uint8_t)GL_FRAME_CHANNEL_RED : (uint8_t)GL_FRAME_CHANNEL_ONE;
    }
}

/* Gives every sampler element of the program its texture. 01-12-2026 */
gl_frame_drop_t read_textures(const gl_program_t &program, const gl_target_t &target,
        gl_frame_program_draw_t *draw) {
    for (const gl_glsl_uniform_t &uniform : program.translation->uniforms) {
        if (uniform.binding < 0)
            continue;
        if (uniform.texture >= GL_GLSL_TEXTURE_OTHER) {
            gl_program_note_unserved("the sampler " + uniform.name + " is of a kind that is "
                    "not served");
            return GL_FRAME_DROP_SAMPLER_KIND;
        }
        const sampler_kind_t &kind = SAMPLER_KINDS[uniform.texture];
        for (int element = 0; element < uniform.count; element++) {
            gl_frame_texture_t fed;
            fed.binding = (uint32_t)uniform.binding;
            fed.element = (uint32_t)element;
            fed.shape = kind.shape;
            fed.depth = kind.depth;
            const GLint unit = program.sampler_units[(size_t)uniform.offset + element];
            gl_texture_t *texture = texture_of_unit((GLuint)unit, kind.target);
            if (texture)
                gl_texture_read(texture, &fed.pixels, &fed.surface, &fed.sampling);
            fit_to_kind(&fed);
            if (fed.surface && fed.surface == target.colour)
                return GL_FRAME_DROP_OWN_TARGET;
            draw->textures.push_back(std::move(fed));
        }
    }
    return GL_FRAME_DROP_COUNT;
}

/* Answers the clip distances that are switched on, one bit for each. 01-12-2026 */
int32_t enabled_clip_distances() {
    int32_t bits = 0;
    for (int i = 0; i < 8; i++)
        bits |= (int32_t)gl_enabled(GL_CLIP_DISTANCE0 + i) << i;
    return bits;
}

/* The places of a recorded vertex that the inputs of a program are fed from. 01-12-2026 */
gl_frame_attribute_t vertex_part(const gl_frame_bytes_p &bytes, int location, size_t offset,
        int components) {
    gl_frame_attribute_t attribute;
    attribute.location = (uint8_t)location;
    attribute.components = (uint8_t)components;
    attribute.stride = sizeof(gl_frame_vertex_t);
    attribute.data = {bytes, (uint32_t)offset, (uint32_t)(bytes->bytes.size() - offset)};
    return attribute;
}

/* Answers the value every vertex gets of an input that no array feeds and that the vertices
given one by one do not carry: the current value of the state it stands for, or of the
generic attribute at its location. 01-12-2026 */
void constant_of(const gl_glsl_input_t &input, float value[4]) {
    const float unset[4] = {0, 0, 0, 1};
    std::copy(unset, unset + 4, value);
    if (input.old == GL_GLSL_INPUT_NORMAL)
        gl_read(GL_CURRENT_NORMAL, value, 3);
    else if (input.old == GL_GLSL_INPUT_COLOR)
        gl_read(GL_CURRENT_COLOR, value, 4);
    else if (input.old == GL_GLSL_INPUT_TEXCOORD0)
        gl_read(GL_CURRENT_TEXTURE_COORDS, value, 4);
    else if (input.old == GL_GLSL_INPUT_OWN && input.location < GL_VERTEX_ATTRIB_COUNT)
        std::copy(gl_model.attribute_values[input.location],
                gl_model.attribute_values[input.location] + 4, value);
}

} // namespace

void gl_program_note_unserved(const std::string &what) {
    static std::set<std::string> noted;
    if (noted.insert(what).second)
        fprintf(stderr, "[bar-like gl] draws are left out: %s\n", what.c_str());
}

uint8_t gl_input_shape(int type, int *columns) {
    *columns = 1;
    switch (type) {
        case GL_INT: case GL_INT_VEC2: case GL_INT_VEC3: case GL_INT_VEC4:
            return GL_FRAME_I32;
        case GL_UNSIGNED_INT: case GL_UNSIGNED_INT_VEC2: case GL_UNSIGNED_INT_VEC3:
        case GL_UNSIGNED_INT_VEC4:
            return GL_FRAME_U32;
        case GL_FLOAT_MAT2: case GL_FLOAT_MAT2x3: case GL_FLOAT_MAT2x4: *columns = 2; break;
        case GL_FLOAT_MAT3: case GL_FLOAT_MAT3x2: case GL_FLOAT_MAT3x4: *columns = 3; break;
        case GL_FLOAT_MAT4: case GL_FLOAT_MAT4x2: case GL_FLOAT_MAT4x3: *columns = 4; break;
    }
    return GL_FRAME_F32;
}

void gl_constants_add(gl_constants_t *constants, const gl_glsl_input_t &input,
        gl_frame_program_draw_t *draw) {
    int columns = 1;
    const uint8_t number = gl_input_shape(input.type, &columns);
    float value[4];
    constant_of(input, value);
    for (int column = 0; column < columns * input.count; column++) {
        gl_frame_attribute_t attribute;
        attribute.location = (uint8_t)(input.location + column);
        attribute.number = number;
        attribute.reading = number == GL_FRAME_F32 ? GL_FRAME_READ_FLOAT : GL_FRAME_READ_INTEGER;
        attribute.data.offset = (uint32_t)(constants->words.size() * sizeof(uint32_t));
        for (float component : value) {
            uint32_t word = (uint32_t)(int32_t)component;
            if (number == GL_FRAME_F32)
                memcpy(&word, &component, sizeof(word));
            constants->words.push_back(word);
        }
        draw->attributes.push_back(attribute);
    }
}

void gl_constants_finish(const gl_constants_t &constants, gl_frame_program_draw_t *draw) {
    if (constants.words.empty())
        return;
    const gl_frame_bytes_p bytes = gl_bytes_new(constants.words.data(),
            constants.words.size() * sizeof(uint32_t));
    for (gl_frame_attribute_t &attribute : draw->attributes) {
        if (!attribute.data.bytes)
            attribute.data = {bytes, attribute.data.offset, 4 * sizeof(uint32_t)};
    }
}

gl_program_t *gl_program_in_use(gl_frame_drop_t *fault) {
    *fault = GL_FRAME_DROP_COUNT;
    gl_program_t *program = gl_find_program((GLuint)gl_get(GL_CURRENT_PROGRAM));
    if (program) {
        if (!program->translation || !program->translation->translated)
            *fault = GL_FRAME_DROP_UNTRANSLATED;
    } else if (gl_enabled(GL_VERTEX_PROGRAM_ARB) || gl_enabled(GL_FRAGMENT_PROGRAM_ARB)) {
        *fault = GL_FRAME_DROP_PROGRAM;
    }
    return *fault == GL_FRAME_DROP_COUNT ? program : nullptr;
}

gl_frame_drop_t gl_program_read(gl_program_t *program, const gl_target_t &target,
        gl_frame_program_draw_t *draw) {
    draw->program = program->translation;
    if (program->translation->uniform_bytes > 0)
        draw->uniforms = gl_uniforms_version(program);
    if (!read_blocks(*program, draw))
        return GL_FRAME_DROP_PROGRAM_INPUT;
    draw->own_point_size = gl_enabled(GL_PROGRAM_POINT_SIZE);
    draw->clip_distances = enabled_clip_distances();
    return read_textures(*program, target, draw);
}

void gl_program_record_item(std::shared_ptr<gl_frame_program_draw_t> draw, uint8_t topology,
        bool restart, const gl_target_t &target) {
    gl_frame_item_t item;
    item.raster.topology = topology;
    gl_item_read_state(&item, target);
    item.raster.restart = restart;
    gl_frame_recording_stats().program_draws += !draw->fixed;
    item.program = std::move(draw);
    gl_frame_recording().items.push_back(std::move(item));
}

void gl_program_feed_vertices(const gl_glsl_program_t &translation,
        const std::vector<gl_frame_vertex_t> &vertices, gl_frame_program_draw_t *draw) {
    const gl_frame_bytes_p bytes = gl_bytes_new(vertices.data(),
            vertices.size() * sizeof(gl_frame_vertex_t));
    gl_constants_t constants;
    for (const gl_glsl_input_t &input : translation.inputs) {
        /* The position also goes to the input at location 0, which OpenGL lets stand for it.
        01-12-2026 */
        const bool position = input.old == GL_GLSL_INPUT_VERTEX
                || (input.old == GL_GLSL_INPUT_OWN && input.location == 0);
        if (position)
            draw->attributes.push_back(vertex_part(bytes, input.location,
                    offsetof(gl_frame_vertex_t, pos), 4));
        else if (input.old == GL_GLSL_INPUT_COLOR)
            draw->attributes.push_back(vertex_part(bytes, input.location,
                    offsetof(gl_frame_vertex_t, color), 4));
        else if (input.old == GL_GLSL_INPUT_TEXCOORD0)
            draw->attributes.push_back(vertex_part(bytes, input.location,
                    offsetof(gl_frame_vertex_t, uv), 2));
        else if (input.old == GL_GLSL_INPUT_NORMAL)
            draw->attributes.push_back(vertex_part(bytes, input.location,
                    offsetof(gl_frame_vertex_t, normal), 3));
        else
            gl_constants_add(&constants, input, draw);
    }
    gl_constants_finish(constants, draw);
    draw->count = (uint32_t)vertices.size();
    gl_frame_recording_stats().vertices += vertices.size();
}

void gl_program_record_primitive(gl_program_t *program, GLenum mode,
        const std::vector<gl_frame_vertex_t> &vertices, const gl_fixed_key_t *fixed) {
    gl_target_t target;
    gl_frame_drop_t fault = gl_target_of_draw(&target);
    auto draw = std::make_shared<gl_frame_program_draw_t>();
    if (fault == GL_FRAME_DROP_COUNT)
        fault = gl_program_read(program, target, draw.get());
    std::vector<gl_frame_vertex_t> cut;
    uint8_t topology = GL_FRAME_TRIANGLES;
    const bool flat = fixed && (GLenum)gl_get(GL_SHADE_MODEL) == GL_FLAT;
    if (fault == GL_FRAME_DROP_COUNT && !gl_assemble(mode, (GLenum)gl_get(GL_POLYGON_MODE),
            flat, vertices, &cut, &topology))
        fault = GL_FRAME_DROP_PRIMITIVE;
    if (fault != GL_FRAME_DROP_COUNT) {
        gl_record_leave_out(fault, fixed == nullptr);
        return;
    }
    if (cut.empty())
        return;
    draw->fixed = fixed != nullptr;
    /* The program of fixed function sets the size of a point itself only where the size
    follows the distance. 01-12-2026 */
    if (fixed)
        draw->own_point_size = fixed->point_distance;
    gl_program_feed_vertices(*program->translation, cut, draw.get());
    gl_program_record_item(std::move(draw), topology, false, target);
}
