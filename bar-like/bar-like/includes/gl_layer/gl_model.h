#ifndef GL_MODEL_H
#define GL_MODEL_H

/**
 * @file gl_model.h
 * This header is internal to the OpenGL layer. It declares the model of the OpenGL state that
 * the layer keeps: the values that OpenGL calls set and queries read back, and the objects
 * that OpenGL calls create, such as buffers, textures, shaders and framebuffers. The answers
 * of the layer write into the model and read from it, and the later stages will draw from it.
 * The model is not guarded against calls from two threads. 01-12-2026
 */

#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glad/glad.h>

#include "gl_layer/gl_frame.h"
#include "gl_layer/gl_frame_program.h"

/**
 * gl_value_t is one value of the OpenGL state, such as the viewport or the depth function. It
 * holds up to 16 numbers as doubles, which keep every int, enum and float of OpenGL exactly.
 * 01-12-2026
 */
struct gl_value_t {
    int count = 0;
    double v[16] = {};
};

/**
 * gl_names_t hands out the names of one kind of OpenGL object and keeps the objects by name.
 * The name 0 is never handed out. 01-12-2026
 */
template <typename object_t>
struct gl_names_t {
    GLuint next = 1;
    std::unordered_map<GLuint, object_t> objects;

    /* Makes an object under a new name and answers the name. 01-12-2026 */
    GLuint create() {
        objects[next];
        return next++;
    }

    /* Answers the object of a name, or nullptr when the name is not one of an object.
    01-12-2026 */
    object_t *find(GLuint name) {
        auto found = objects.find(name);
        return found == objects.end() ? nullptr : &found->second;
    }
};

struct gl_store_t;

/**
 * gl_index_range_t is what a run of indices fetches: the lowest and the highest index among
 * them, which are 0xFFFFFFFF and 0 when every index ends a strip, and whether one of them
 * ends a strip. `known` is false until the run was read. 02-12-2026
 */
struct gl_index_range_t {
    bool known = false;
    uint32_t low = 0xFFFFFFFFu, high = 0;
    bool restarts = false;
};

/**
 * gl_buffer_t is a buffer object: its data store, the part of the store that is mapped into
 * the memory of the caller, the last version of its bytes that a draw was given, which
 * gl_buffer_span hands to the next draw too while the bytes are the same, and what the runs
 * of indices fetch that draws read from the store. 02-12-2026
 */
struct gl_buffer_t {
    std::vector<unsigned char> data;
    GLenum usage = GL_STATIC_DRAW;
    GLbitfield storage_flags = 0;
    bool immutable = false;  /* True when the store was made by glBufferStorage. 01-12-2026 */
    bool mapped = false;
    GLintptr map_offset = 0;
    GLsizeiptr map_length = 0;
    GLbitfield map_access = 0;

    /* It grows with every write to the store that goes through a call, and `written_in` is
    the number of the frame of OpenGL the last of them came in. `stamp` is a number no other
    store has, and another one after every such write. 02-12-2026 */
    uint64_t writes = 0;
    uint64_t written_in = 0;
    uint64_t stamp = 0;
    /* The version last handed to a draw, the place in the store its bytes begin at, and the
    count of writes it was taken at; null before the first. 01-12-2026 */
    gl_frame_bytes_p kept;
    size_t kept_begin = 0;
    uint64_t kept_writes = 0;

    /* What the runs of indices in the store fetch, each under the byte it begins at, the
    count of its indices, their type, and the index that ends a strip or a number above
    every index for none. They hold while `writes` is `ranges_writes`. 02-12-2026 */
    std::map<std::tuple<size_t, uint32_t, GLenum, uint64_t>, gl_index_range_t> ranges;
    uint64_t ranges_writes = 0;

    /* How many times the buffer was bound, to a target or to a numbered point. 01-12-2026 */
    uint64_t binds = 0;
    /* What the layer knows of the buffer on the card that stands for this one, which
    gl_shaded.h declares; null until a large block of a program reads the buffer.
    01-12-2026 */
    std::shared_ptr<gl_store_t> store;
};

/**
 * gl_image_t is the size and the format of one image: a level of a texture or the storage of a
 * renderbuffer. The pixels are kept apart, and only for the first level of a 2D texture.
 * 01-12-2026
 */
struct gl_image_t {
    GLsizei width = 0;
    GLsizei height = 0;
    GLsizei depth = 0;
    GLenum internal_format = 0;
    GLsizei samples = 0;
    /* The bytes of a compressed image, and 0 for a plain one. 01-12-2026 */
    GLsizei compressed_size = 0;
    /* The picture on the card that drawing fills, for the first level of a 2D texture and for
    a renderbuffer; null until something is drawn or copied into the image. An image that is
    given anew starts without one. 01-12-2026 */
    gl_frame_surface_p surface = nullptr;
    /* True for an image of a texture that a draw or a clearing was aimed at and left out,
    since its colour was last cleared whole: what the image holds then lacks that drawing.
    01-12-2026 */
    bool misses_drawing = false;
};

/**
 * gl_texture_t is a texture object. Its images are kept by the target they were given for,
 * which tells the faces of a cube apart, and by level. 01-12-2026
 */
struct gl_texture_t {
    GLenum target = 0;  /* The target of the first bind; 0 before it. 01-12-2026 */
    std::map<std::pair<GLenum, GLint>, gl_image_t> images;
    std::unordered_map<GLenum, gl_value_t> params;
    GLuint buffer = 0;  /* The buffer a buffer texture reads from. 01-12-2026 */

    /* The pixels of the texture, as the renderer samples them; null while no image was given,
    when the format of the image is one the layer cannot read, and when the texture has a
    picture on the card, which then holds the pixels instead. A draw that was recorded with
    the pixels keeps them alive. Once the renderer has taken their bytes to the card, the
    record only names the image there. 01-12-2026 */
    std::shared_ptr<gl_frame_pixels_t> pixels;
    /* True when the first level has a format the layer cannot read. 01-12-2026 */
    bool unreadable = false;
    /* True once the smaller levels of the picture on the card were made from its first
    level or drawn into, so that a draw may sample them. 01-12-2026 */
    bool levels_drawn = false;
};

/**
 * gl_shader_t is a shader object: its stage and the source text it was given. A shader that
 * was deleted while a program still had it attached lives on, marked, until no program has
 * it, as OpenGL has it. 01-12-2026
 */
struct gl_shader_t {
    GLenum type = 0;
    std::string source;
    bool compiled = false;
    bool deleted = false;
};

/**
 * gl_variable_t is a uniform or a vertex attribute that the sources of a program declare.
 * 01-12-2026
 */
struct gl_variable_t {
    std::string name;
    GLenum type = 0;
    GLint size = 1;  /* The number of elements; 1 for what is not an array. 01-12-2026 */
    GLint location = -1;
    GLint block = -1;  /* The uniform block a uniform belongs to, or -1. 01-12-2026 */
};

/**
 * gl_program_t is a program object: the shaders attached to it and, once it is linked, its
 * translation for the renderer, and the uniforms, uniform blocks and attributes it has. The
 * lists come from the translation; for a program that could not be translated they are read
 * from the sources, and its draws are left out. The values of its uniforms are kept in the
 * layout of the translation. 01-12-2026
 */
struct gl_program_t {
    std::vector<GLuint> shaders;
    bool linked = false;
    bool validated = false;
    std::vector<gl_variable_t> uniforms;
    std::vector<gl_variable_t> attributes;
    std::vector<std::string> uniform_blocks;
    std::vector<std::string> storage_blocks;
    std::unordered_map<std::string, GLuint> bound_attributes;
    std::unordered_map<std::string, GLuint> bound_outputs;
    std::unordered_map<std::string, GLuint> block_bindings;

    /* The translation of the last link; null before it. 01-12-2026 */
    std::shared_ptr<const gl_glsl_program_t> translation;
    /* The values of the uniforms outside every block, as the block of them is laid out. A
    draw holds the version it was recorded with, and a write makes a new version when a draw
    holds this one. 01-12-2026 */
    std::shared_ptr<gl_frame_bytes_t> uniform_bytes;
    /* The texture unit of every sampler element. 01-12-2026 */
    std::vector<GLint> sampler_units;
};

/**
 * gl_attachment_t is what stands at one attachment point of a framebuffer. 01-12-2026
 */
struct gl_attachment_t {
    GLenum kind = GL_NONE;  /* GL_TEXTURE, GL_RENDERBUFFER or GL_NONE. 01-12-2026 */
    GLuint name = 0;
    GLint level = 0;
    GLenum face = 0;  /* The texture target, which names the face of a cube. 01-12-2026 */
    GLint layer = 0;
};

/**
 * gl_framebuffer_t is a framebuffer object: its attachments and where it draws to and reads
 * from. 01-12-2026
 */
struct gl_framebuffer_t {
    std::map<GLenum, gl_attachment_t> attachments;
    std::vector<GLenum> draw_buffers = {GL_COLOR_ATTACHMENT0};
    GLenum read_buffer = GL_COLOR_ATTACHMENT0;
};

/* How many vertex attributes a vertex array has; it is the limit gl_caps.cpp reports as
GL_MAX_VERTEX_ATTRIBS. 01-12-2026 */
const int GL_VERTEX_ATTRIB_COUNT = 16;

/* How many texture units have an array of texture coordinates of their own. 01-12-2026 */
const int GL_TEXCOORD_ARRAY_COUNT = 8;

/**
 * gl_vertex_source_t is where one vertex attribute comes from: whether its array is switched
 * on, the layout of a value, and the buffer that was bound when the pointer was given, with
 * the pointer as a place in that buffer; without a buffer the pointer is memory of the
 * caller. 01-12-2026
 */
struct gl_vertex_source_t {
    bool enabled = false;
    GLint size = 4;
    GLenum type = GL_FLOAT;
    bool normalized = false;
    bool integer = false;  /* True when it was given by glVertexAttribIPointer. 01-12-2026 */
    GLsizei stride = 0;
    uintptr_t pointer = 0;
    GLuint buffer = 0;
    GLuint divisor = 0;
};

/**
 * gl_vertex_array_t is a vertex array object: the buffer of indices, the generic vertex
 * attributes, and the arrays of the old style, which glVertexPointer and its kin give.
 * 01-12-2026
 */
struct gl_vertex_array_t {
    GLuint element_buffer = 0;
    gl_vertex_source_t attributes[GL_VERTEX_ATTRIB_COUNT];
    gl_vertex_source_t old_vertex, old_normal, old_color;
    gl_vertex_source_t old_texcoord[GL_TEXCOORD_ARRAY_COUNT];
};

/**
 * gl_query_t is a query object. Its result is always ready. A query that was asked for the
 * time holds the time of the layer at that moment, one that measured time the nanoseconds
 * between its begin and its end, and one that counted samples the number of draws that were
 * recorded between its begin and its end, because the drawing itself happens later.
 * 01-12-2026
 */
struct gl_query_t {
    GLenum target = 0;
    double result = 0;
};

/**
 * gl_model_t is the whole model. 01-12-2026
 */
struct gl_model_t {
    /* The values of the state by the constant a query names them with. A capability, such as
    GL_BLEND, is kept here too, as 0 or 1. 01-12-2026 */
    std::unordered_map<GLenum, gl_value_t> values;

    /* The texture bound to each target of each texture unit. 01-12-2026 */
    std::map<std::pair<GLuint, GLenum>, GLuint> bound_textures;

    gl_names_t<gl_buffer_t> buffers;
    gl_names_t<gl_texture_t> textures;
    gl_names_t<gl_image_t> renderbuffers;
    gl_names_t<gl_framebuffer_t> framebuffers;
    gl_names_t<gl_vertex_array_t> vertex_arrays;
    /* The value every vertex gets of a generic attribute whose array is switched off.
    01-12-2026 */
    float attribute_values[GL_VERTEX_ATTRIB_COUNT][4] = {};
    gl_names_t<gl_query_t> queries;
    gl_names_t<gl_shader_t> shaders;  /* Shaders and programs share their names. 01-12-2026 */
    std::unordered_map<GLuint, gl_program_t> programs;
    /* The assembly programs of the ARB extensions. 01-12-2026 */
    gl_names_t<std::string> old_programs;
    GLuint next_list = 1;  /* The next free name of a display list. 01-12-2026 */
    std::unordered_map<GLsync, bool> syncs;
    GLuint next_sync = 1;
};

extern gl_model_t gl_model;

/**
 * gl_set writes one value of the state. 01-12-2026
 *
 * @param pname    The constant that names the value.
 * @param numbers  The numbers of the value, at most 16.
 */
void gl_set(GLenum pname, std::initializer_list<double> numbers);

/**
 * gl_state_declare gives a value of the state the numbers OpenGL starts it with, and tells
 * which groups of glPushAttrib save it. It is called once for a value, while the layer is
 * loaded and after gl_install_state. 01-12-2026
 *
 * @param pname       The constant that names the value.
 * @param saved_by    The groups, such as GL_LIGHTING_BIT.
 * @param numbers     The numbers of the value, at most 16.
 * @param capability  True for a value that glEnable switches, which GL_ENABLE_BIT saves too.
 */
void gl_state_declare(GLenum pname, GLbitfield saved_by, std::initializer_list<double> numbers,
        bool capability = false);

/**
 * gl_get answers the first number of a value of the state. 01-12-2026
 *
 * @param pname  The constant that names the value.
 *
 * @return The number, or 0 when the model keeps no such value.
 */
double gl_get(GLenum pname);

/**
 * gl_enabled answers whether a value of the state is switched on. A capability that every
 * texture unit has of its own is asked about for the first unit. 01-12-2026
 */
inline bool gl_enabled(GLenum pname) {
    return gl_get(pname) != 0;
}

/**
 * gl_read copies the numbers of a value of the state, in the type the caller wants. A value
 * the model does not keep is read as zeros. 01-12-2026
 *
 * @param pname  The constant that names the value.
 * @param out    Where the numbers are written.
 * @param count  How many numbers to write, at most 16.
 */
template <typename number_t>
void gl_read(GLenum pname, number_t *out, int count) {
    const auto found = gl_model.values.find(pname);
    for (int i = 0; i < count; i++)
        out[i] = found == gl_model.values.end() ? number_t() : (number_t)found->second.v[i];
}

/**
 * gl_indexed answers the constant under which the model keeps one element of a state value
 * that a query reads by index, such as one axis of GL_MAX_COMPUTE_WORK_GROUP_COUNT. The
 * constants of OpenGL fit in 16 bits, and the index is put above them. 01-12-2026
 */
inline GLenum gl_indexed(GLenum pname, GLuint index) {
    return pname + (index << 16);
}

/**
 * gl_point_key answers the constant under which the model keeps what stands at a numbered
 * binding point of buffers: the buffer, where its bytes begin, or how many there are. The
 * point 0 is kept apart from the binding of the target itself, which glBindBuffer sets and
 * which the plain constant names. 01-12-2026
 *
 * @param pname  The constant of the value, such as GL_UNIFORM_BUFFER_BINDING.
 * @param index  The number of the binding point.
 */
inline GLenum gl_point_key(GLenum pname, GLuint index) {
    return gl_indexed(pname, index + 1);
}

/**
 * gl_is_point_value answers whether a constant names a value of a numbered binding point of
 * buffers. 01-12-2026
 */
bool gl_is_point_value(GLenum pname);

/**
 * gl_capability_key answers the constant under which the model keeps whether a capability of
 * glEnable is switched on. A capability that every texture unit has of its own, such as
 * GL_TEXTURE_2D, is kept for the active texture unit; for the first unit, and for every other
 * capability, the constant is the capability itself. 01-12-2026
 */
GLenum gl_capability_key(GLenum capability);

/**
 * gl_bound_buffer answers the buffer that is bound to a target, such as GL_ARRAY_BUFFER.
 * 01-12-2026
 *
 * @return The buffer, or nullptr when no buffer is bound to the target.
 */
gl_buffer_t *gl_bound_buffer(GLenum target);

/**
 * gl_bound_texture answers the texture that is bound to a target of the active texture unit.
 * 01-12-2026
 *
 * @return The texture, or nullptr when no texture is bound to the target.
 */
gl_texture_t *gl_bound_texture(GLenum target);

/**
 * gl_bound_framebuffer answers the framebuffer that drawing goes to or that reading comes
 * from. The framebuffer of the window stands behind the name 0. 01-12-2026
 *
 * @param target  GL_DRAW_FRAMEBUFFER or GL_READ_FRAMEBUFFER.
 *
 * @return The framebuffer, or nullptr when the bound name is not one of a framebuffer.
 */
gl_framebuffer_t *gl_bound_framebuffer(GLenum target);

/**
 * gl_scan_program reads the uniforms, the uniform blocks and the vertex attributes that the
 * sources of the shaders of a program declare, and gives each uniform and attribute a
 * location. It reads declarations only: a uniform that the sources declare and never use is
 * listed too, where a driver would drop it. 01-12-2026
 *
 * @param program  The program; its lists are written again.
 */
void gl_scan_program(gl_program_t *program);

/**
 * gl_timestamp answers the time of the layer, which stands for the time of the graphics card
 * that OpenGL lets a program read. 01-12-2026
 *
 * @return The nanoseconds that passed since the layer was loaded.
 */
double gl_timestamp();

/**
 * gl_find_program answers the program object of a name. 01-12-2026
 *
 * @return The program, or nullptr when the name is not one of a program.
 */
gl_program_t *gl_find_program(GLuint name);

/* Each of these makes the answers of one subject the answers of their OpenGL functions; the
loader of the layer calls them all. 01-12-2026 */
void gl_install_caps();
void gl_install_state();
void gl_install_shading();
void gl_install_queries();
void gl_install_buffers();
void gl_install_textures();
void gl_install_shaders();
void gl_install_programs();
void gl_install_framebuffers();
void gl_install_objects();
void gl_install_uniforms();
void gl_install_vertex_arrays();
void gl_install_draws();

#endif
