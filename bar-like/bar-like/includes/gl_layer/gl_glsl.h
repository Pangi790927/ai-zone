#ifndef GL_GLSL_H
#define GL_GLSL_H

/**
 * @file gl_glsl.h
 * This header declares the translator of shader programs, written in src/gl_glsl/. It takes
 * the GLSL sources of one program as OpenGL was given them and answers the same program as
 * SPIR-V for Vulkan, with a description of what the program reads: its uniforms, its blocks,
 * its samplers and its vertex inputs. The translator knows neither the state of OpenGL nor an
 * object of Vulkan, and the header names neither, so both halves of the OpenGL layer read it.
 *
 * A translated program differs from its source in a few fixed ways. The uniforms that stand
 * outside every block are gathered into one block of the layout std140, at binding 0 of
 * descriptor set 0; the samplers and the blocks of the source follow at bindings of their own
 * in the same set. The names of the compatibility profile are replaced by uniforms and inputs
 * whose names begin with `_bl_`, which the caller fills from the state of OpenGL. Every stage
 * reads one block of push constants, gl_glsl_draw_t, through which each draw passes what a
 * shader of OpenGL would be told by the state. A program may have a geometry stage; the
 * positions it emits are then the ones brought to the clip space of Vulkan. 01-12-2026
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/* The stages a program is translated for; a source of any other stage is not served. The
geometry stage is optional, and stands between the other two. 01-12-2026 */
enum gl_glsl_stage_t : uint8_t {
    GL_GLSL_VERTEX, GL_GLSL_FRAGMENT, GL_GLSL_GEOMETRY, GL_GLSL_STAGE_COUNT,
    GL_GLSL_UNSERVED = GL_GLSL_STAGE_COUNT
};

/**
 * gl_glsl_source_t is the source of one shader of a program. 01-12-2026
 */
struct gl_glsl_source_t {
    gl_glsl_stage_t stage = GL_GLSL_VERTEX;
    std::string text;
};

/**
 * gl_glsl_place_t gives a location to a name: of a vertex input, or of an output of the
 * fragment stage. 01-12-2026
 */
struct gl_glsl_place_t {
    std::string name;
    int location = 0;
};

/**
 * gl_glsl_request_t is everything a translation depends on: the sources, and the locations
 * the caller asked for before linking. A location written in a source goes before one that
 * was asked for. 01-12-2026
 */
struct gl_glsl_request_t {
    std::vector<gl_glsl_source_t> sources;
    std::vector<gl_glsl_place_t> input_places;
    std::vector<gl_glsl_place_t> output_places;
};

/* What a sampler of the program samples: a 2D image of colour, a 2D image of depth that it
compares a value with, the six faces of a cube, a 3D image, or something else, which the
renderer does not serve. 01-12-2026 */
enum gl_glsl_texture_t : uint8_t {
    GL_GLSL_TEXTURE_2D, GL_GLSL_TEXTURE_2D_SHADOW, GL_GLSL_TEXTURE_CUBE, GL_GLSL_TEXTURE_3D,
    GL_GLSL_TEXTURE_OTHER
};

/**
 * gl_glsl_uniform_t is one uniform the program reads. `type` is the number OpenGL gives the
 * GLSL type, such as 0x8B52 for a vec4. A uniform outside every block has a location, and an
 * array has one location for each element, counted from `location`. A uniform that is not a
 * sampler lies at `offset` bytes of its block, in the layout std140, and each element of an
 * array takes `array_stride` bytes. A sampler has a descriptor binding, and `offset` then
 * numbers its first element among all sampler elements of the program. 01-12-2026
 */
struct gl_glsl_uniform_t {
    std::string name;  /* An array is named without `[0]`. 01-12-2026 */
    int type = 0;
    int count = 1;
    int location = -1;
    int block = -1;    /* The place of its block in `blocks`, or -1 outside. 01-12-2026 */
    int offset = 0;
    int array_stride = 0;
    int binding = -1;  /* Not -1 for a sampler only. 01-12-2026 */
    uint8_t texture = GL_GLSL_TEXTURE_2D;  /* A gl_glsl_texture_t, for a sampler. 01-12-2026 */
    /* True for a uniform that stands for state of OpenGL, whose name begins with `_bl_`.
    01-12-2026 */
    bool state = false;
    /* The values the source gives the uniform at the start; empty when it gives none. A
    sampler has one: the texture unit a binding in its layout names. 01-12-2026 */
    std::vector<double> initial;
};

/**
 * gl_glsl_block_t is one named block of the program: a uniform block or a shader storage
 * block. `binding` is its descriptor binding, and `point` is the binding point of OpenGL
 * that its layout names in the source, 0 when it names none. 01-12-2026
 */
struct gl_glsl_block_t {
    std::string name;
    int size = 0;
    int binding = 0;
    int point = 0;
    bool storage = false;
};

/* The vertex state of the compatibility profile that an input of a translated program stands
for; an input of the source itself stands for none. 01-12-2026 */
enum gl_glsl_old_input_t : uint8_t {
    GL_GLSL_INPUT_OWN, GL_GLSL_INPUT_VERTEX, GL_GLSL_INPUT_NORMAL, GL_GLSL_INPUT_COLOR,
    GL_GLSL_INPUT_TEXCOORD0
};

/**
 * gl_glsl_input_t is one vertex input the program reads, with the location the pipeline
 * feeds it at. A matrix takes one location for each of its columns. 01-12-2026
 */
struct gl_glsl_input_t {
    std::string name;
    int type = 0;
    int count = 1;
    int location = 0;
    /* A gl_glsl_old_input_t; for GL_GLSL_INPUT_TEXCOORD0 and above, the texture unit is the
    value less GL_GLSL_INPUT_TEXCOORD0. 01-12-2026 */
    uint8_t old = GL_GLSL_INPUT_OWN;
};

/**
 * gl_glsl_program_t is a translated program, or the reason there is none. 01-12-2026
 */
struct gl_glsl_program_t {
    uint64_t serial = 0;  /* A number no other translation of the run has. 01-12-2026 */
    bool translated = false;
    std::string log;  /* What the translation said; the reason when it failed. 01-12-2026 */
    /* The SPIR-V of each stage; the one of the geometry stage is empty for a program without
    that stage. 01-12-2026 */
    std::vector<uint32_t> spirv[GL_GLSL_STAGE_COUNT];
    /* The bytes of the block that holds the uniforms outside every block; 0 when the program
    reads none, and the block is then absent. 01-12-2026 */
    int uniform_bytes = 0;
    int sampler_elements = 0;  /* The sampler elements of all sampler uniforms. 01-12-2026 */
    std::vector<gl_glsl_uniform_t> uniforms;
    std::vector<gl_glsl_block_t> blocks;
    std::vector<gl_glsl_input_t> inputs;
    /* True when the fragment stage writes a colour of four numbers to its first output, whose
    alpha the tail of gl_glsl_draw_t then tests. 01-12-2026 */
    bool colour_tail = false;
    /* The outputs of colour the fragment stage declares, one bit for each location.
    01-12-2026 */
    uint32_t outputs = 0;
};

/**
 * gl_glsl_tail_t is what the stages apply after the shader of the source has run: the alpha
 * test of the fragment stage, and the size of a point. 01-12-2026
 */
struct gl_glsl_tail_t {
    /* The reference of the alpha test, then the size of a point. 01-12-2026 */
    float params[4];
    /* The comparison of the alpha test, numbered from never, less, equal, less or equal,
    greater, not equal, greater or equal to always. The other three numbers are not read.
    01-12-2026 */
    int32_t flags[4];
};

/**
 * gl_glsl_draw_t is the block of push constants that every stage of a translated program
 * reads. 01-12-2026
 */
struct gl_glsl_draw_t {
    gl_glsl_tail_t tail;
    /* 1 when the depth of the clip space runs from -1 to 1; 1 when y is to be turned over;
    1 when the shader sets the size of a point itself; then the clip distances that are
    switched on, one bit for each. 01-12-2026 */
    int32_t clip[4];
    /* What is added to the number of a vertex to get the one OpenGL counts; the base vertex,
    the base instance and the number of the draw within a multi-draw. 01-12-2026 */
    int32_t draw[4];
};

/**
 * gl_glsl_translate translates one program. It does not throw: a program that cannot be
 * translated comes back with `translated` false and the reason in `log`. 01-12-2026
 *
 * @param request  The sources and the locations asked for.
 *
 * @return The program; never null.
 */
std::shared_ptr<const gl_glsl_program_t> gl_glsl_translate(const gl_glsl_request_t &request);

#endif
