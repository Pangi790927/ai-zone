#ifndef GL_SHADED_H
#define GL_SHADED_H

/**
 * @file gl_shaded.h
 * This header is internal to the OpenGL layer. It declares what the files that record draws
 * made with a shader program share: the versions of bytes that a draw is given of buffers
 * and of uniforms, the vertex array that is bound, the reading of what a program draws with,
 * and the recording of such a draw from vertices given one by one. 01-12-2026
 */

#include <string>
#include <vector>

#include <glad/glad.h>

#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_frame_program.h"
#include "gl_layer/gl_model.h"

/**
 * gl_bytes_new makes a version of some bytes, with a serial of its own. 01-12-2026
 *
 * @param data  The bytes to copy, or null for zeros.
 * @param size  How many.
 */
std::shared_ptr<gl_frame_bytes_t> gl_bytes_new(const void *data, size_t size);

/**
 * gl_buffer_span answers a run of bytes of a buffer as they are now, inside a version that
 * will not change. The version the buffer handed out last is answered again while the run
 * lies in it and the buffer holds the same bytes there; otherwise a new one is made, of the
 * run and some bytes around it for a large buffer that is written between its draws, and of
 * the whole buffer otherwise. 02-12-2026
 *
 * @param buffer  The buffer, or null.
 * @param begin   Where the run begins in the buffer.
 * @param size    How many bytes it has.
 * @param step    The run begins a multiple of this many bytes into its version.
 * @param around  How many bytes before and after the run a version made of the run takes
 *                along, where the buffer has them. A caller that asks for several runs
 *                which overlap, as the arrays of one draw do when they share their
 *                vertices, names the most they lie apart, and they then share one version.
 *
 * @return The run; its version is null when there is no buffer or the run does not lie in
 *         it.
 */
gl_frame_span_t gl_buffer_span(gl_buffer_t *buffer, size_t begin, size_t size, size_t step,
        size_t around = 0);

/**
 * gl_store_t is what the layer knows of the buffer that the renderer keeps on the card for
 * one large buffer of OpenGL. The buffer is cut into pieces of a fixed size. A piece is
 * stale when the card lacks what OpenGL's buffer holds there: from the start, and after
 * every write that goes through a call. A buffer that is mapped for writing without the duty
 * to tell what was written can change without a call, so the layer keeps a copy of what the
 * card holds of such a buffer and compares the pieces a draw reads with it. 01-12-2026
 */
struct gl_store_t {
    gl_frame_store_p named;
    std::vector<uint8_t> stale;  /* 1 for every stale piece. 01-12-2026 */
    /* What the card holds, for a buffer that can change without a call; empty for any
    other. 01-12-2026 */
    std::vector<uint8_t> shadow;
    /* For every piece, the moment it was last compared with the copy; see gl_store_feed.
    01-12-2026 */
    std::vector<uint64_t> compared;
};

/**
 * gl_store_note_write tells that a call wrote a run of bytes of a buffer. 01-12-2026
 *
 * @param buffer  The buffer.
 * @param begin   Where the run begins in the buffer.
 * @param size    How many bytes it has.
 */
void gl_store_note_write(gl_buffer_t *buffer, size_t begin, size_t size);

/**
 * gl_store_note_unmap tells that a mapping for writing that need not be flushed is being
 * closed, while the buffer still knows the range that was mapped: any byte of the range may
 * have been written. 01-12-2026
 */
void gl_store_note_unmap(gl_buffer_t *buffer);

/**
 * gl_store_note_new tells that a buffer was given a new data store. 01-12-2026
 */
void gl_store_note_new(gl_buffer_t *buffer);

/**
 * gl_store_note_sync tells that the caller of OpenGL reached a point at which it may go on
 * to write a mapped buffer that earlier draws read: it asked for a sync object, waited for
 * one, asked OpenGL to finish or to flush, or swapped the buffers of the window.
 * 01-12-2026
 */
void gl_store_note_sync();

/**
 * gl_store_feed feeds a block of a draw from the buffer on the card that stands for a
 * buffer of OpenGL, and first records the writes that bring the bytes the draw reads up to
 * date, as items of the frame under way. So the draw reads what the buffer of OpenGL holds
 * now, and a draw recorded earlier keeps reading what it held then.
 *
 * A buffer that is mapped for writing without the duty to flush is compared with what the
 * card holds, over the bytes the draw reads, at the first draw after any of these: the
 * buffer was bound, or gl_store_note_sync was called. Between two draws without one of them
 * between, bytes that were written into such a mapping are not seen. 01-12-2026
 *
 * @param buffer  The buffer, or null.
 * @param begin   Where the bytes of the block begin in the buffer.
 * @param size    How many bytes the block has behind it.
 * @param block   The block; its store, its offset and its size are written.
 *
 * @return False when there is no buffer or the bytes do not lie in it.
 */
bool gl_store_feed(gl_buffer_t *buffer, size_t begin, size_t size, gl_frame_block_t *block);

/**
 * gl_bound_vertex_array answers the vertex array object that is bound; the one OpenGL has
 * from the start stands behind the name 0. 01-12-2026
 */
gl_vertex_array_t *gl_bound_vertex_array();

/**
 * gl_uniforms_start gives a program that was just linked the values its uniforms start
 * with: zeros, or what its sources write. 01-12-2026
 */
void gl_uniforms_start(gl_program_t *program);

/**
 * gl_uniforms_version answers the values of the uniforms of a program that stand outside
 * every block, as a draw made now reads them. The uniforms that stand for state of OpenGL,
 * such as the matrices on top of the stacks, the fog, the lights and the material, are
 * brought up to date first. 01-12-2026
 */
gl_frame_bytes_p gl_uniforms_version(gl_program_t *program);

/**
 * gl_uniform_store gives one element of a uniform of a program its value. The numbers come
 * column after column; what the uniform has no place for is dropped, and the numbers are
 * turned into the kind the uniform holds. A sampler takes the first number as its texture
 * unit. Storing the value that is there already changes nothing. 01-12-2026
 *
 * @param program        The program; it must be translated.
 * @param uniform        A uniform of its translation, outside every block.
 * @param element        Which element of an array, counted from 0.
 * @param numbers        The numbers.
 * @param given_columns  How many columns the numbers hold.
 * @param given_rows     How many numbers each column has.
 */
void gl_uniform_store(gl_program_t *program, const gl_glsl_uniform_t &uniform, int element,
        const double *numbers, int given_columns, int given_rows);

/**
 * gl_light_key answers the constant under which the model keeps one value of one light of
 * fixed function, such as GL_DIFFUSE of the third light. A position and the direction of a
 * spot are kept in eye space, as OpenGL keeps them. 01-12-2026
 *
 * @param light  The light, counted from 0.
 * @param pname  The constant of the value.
 */
inline GLenum gl_light_key(GLuint light, GLenum pname) {
    return gl_indexed(pname, 1 + light);
}

/* How many lights fixed function has; it is the limit gl_caps.cpp reports as GL_MAX_LIGHTS.
01-12-2026 */
const int GL_LIGHT_COUNT = 8;

/**
 * gl_material_key answers the constant under which the model keeps one value of the material
 * of fixed function, such as GL_SHININESS, for the faces that look at the viewer or for the
 * ones that look away. 01-12-2026
 */
inline GLenum gl_material_key(bool back, GLenum pname) {
    return gl_indexed(pname, back ? 10 : 9);
}

/* What the texture of a draw of fixed function does to the colour of a fragment: nothing,
for a draw without a texture; it multiplies the colour; or it takes its place. 01-12-2026 */
enum gl_fixed_texture_t : uint8_t { GL_FIXED_UNTEXTURED, GL_FIXED_MODULATE, GL_FIXED_REPLACE };

/* How the fog of fixed function grows with the distance. 01-12-2026 */
enum gl_fixed_fog_t : uint8_t { GL_FIXED_NO_FOG, GL_FIXED_FOG_LINEAR, GL_FIXED_FOG_EXP,
    GL_FIXED_FOG_EXP2 };

/* What of the material follows the colour of a vertex while GL_COLOR_MATERIAL is on.
01-12-2026 */
enum gl_fixed_material_t : uint8_t { GL_FIXED_MATERIAL_OWN, GL_FIXED_MATERIAL_EMISSION,
    GL_FIXED_MATERIAL_AMBIENT, GL_FIXED_MATERIAL_DIFFUSE, GL_FIXED_MATERIAL_SPECULAR,
    GL_FIXED_MATERIAL_AMBIENT_AND_DIFFUSE };

/**
 * gl_fixed_key_t is the part of the state of fixed function that decides the text of the
 * shader program a draw without a program of its own is drawn with. Two draws with equal
 * keys share one program; everything else of the state reaches the program as a value. Every
 * member is one byte, so that two equal keys are equal byte for byte. 01-12-2026
 */
struct gl_fixed_key_t {
    /* 1 when a position goes through the matrices of the stacks and a texture coordinate
    through the texture matrix, and 0 when both are handed on as they are, as for a copy
    between pictures. 01-12-2026 */
    uint8_t transform = 1;
    uint8_t texture = GL_FIXED_UNTEXTURED;  /* A gl_fixed_texture_t. 01-12-2026 */
    /* Whether the format of the texture holds colour and whether it holds alpha; a channel
    it lacks is left to the colour of the fragment. 01-12-2026 */
    uint8_t has_colour = 1, has_alpha = 1;
    uint8_t fog = GL_FIXED_NO_FOG;          /* A gl_fixed_fog_t. 01-12-2026 */
    /* 1 when the colour of a vertex comes from the lights and the material, and then the
    lights that are switched on, one bit for each, whether the viewer counts as standing at
    the eye instead of infinitely far away, whether normals are brought to the length 1, and
    a gl_fixed_material_t. 01-12-2026 */
    uint8_t lighting = 0;
    uint8_t lights = 0;
    uint8_t local_viewer = 0;
    uint8_t normalize = 0;
    uint8_t material = GL_FIXED_MATERIAL_OWN;
    /* 1 when the size of a point shrinks with its distance from the eye. 01-12-2026 */
    uint8_t point_distance = 0;
};

/**
 * gl_fixed_program answers the shader program that draws the way fixed function draws under
 * a key. The program is written and translated the first time a key is asked for and kept
 * for the run; it is counted among neither the programs of OpenGL nor their links.
 * 01-12-2026
 *
 * @return The program, or nullptr when it could not be translated, which is logged once.
 */
gl_program_t *gl_fixed_program(const gl_fixed_key_t &key);

/**
 * gl_fixed_feed_texture gives the one sampler of a program of fixed function its texture.
 * 01-12-2026
 *
 * @param program  A program gl_fixed_program answered for a key with a texture.
 * @param texture  What is sampled and how; its binding and its element are written here.
 * @param draw     The draw.
 */
void gl_fixed_feed_texture(const gl_program_t &program, gl_frame_texture_t texture,
        gl_frame_program_draw_t *draw);

/**
 * gl_program_note_link counts a link of a program for the report of the counts, and logs
 * the reason once when the program could not be translated. 01-12-2026
 *
 * @param name     The name of the program object.
 * @param program  The program, with the translation of this link.
 */
void gl_program_note_link(GLuint name, const gl_program_t &program);

/**
 * gl_programs_write_report writes, to the report of the counts, how many programs were
 * linked, how many of them were translated, and why the others were not. 01-12-2026
 */
void gl_programs_write_report(FILE *file);

/**
 * gl_program_in_use answers the shader program a draw made now is drawn with. 01-12-2026
 *
 * @param fault  Where the reason is written when a program is bound that cannot be drawn
 *               with: one of the assembly kind, or one that was not translated. It is
 *               GL_FRAME_DROP_COUNT otherwise.
 *
 * @return The program, or null when fixed function draws, or when `fault` tells a reason.
 */
gl_program_t *gl_program_in_use(gl_frame_drop_t *fault);

/**
 * gl_program_read writes into a draw what the program reads beside its vertices, as it
 * stands now: the program itself, the values of its uniforms, the buffers behind its blocks
 * and the textures behind its samplers. 01-12-2026
 *
 * @param program  The program; it must be translated.
 * @param target   Where the draw goes, which no sampler may read from.
 * @param draw     The draw.
 *
 * @return GL_FRAME_DROP_COUNT, or the reason the draw cannot be served.
 */
gl_frame_drop_t gl_program_read(gl_program_t *program, const gl_target_t &target,
        gl_frame_program_draw_t *draw);

/**
 * gl_program_note_unserved logs, once for each wording, why draws are left out for what they
 * read or need: a block or an array that cannot be served, or state of fixed function that
 * is not drawn with. 01-12-2026
 */
void gl_program_note_unserved(const std::string &what);

/**
 * gl_input_shape answers the kind of number a vertex input of a GLSL type is made of, as
 * GL_FRAME_F32, GL_FRAME_I32 or GL_FRAME_U32, and how many locations one element of it
 * takes, which is the columns of a matrix. 01-12-2026
 *
 * @param type     The number OpenGL gives the GLSL type.
 * @param columns  Where the locations are written.
 */
uint8_t gl_input_shape(int type, int *columns);

/**
 * gl_constants_t gathers the values that the vertex inputs of one draw get when no array
 * feeds them, four numbers of 32 bits for each. 01-12-2026
 */
struct gl_constants_t {
    std::vector<uint32_t> words;
};

/**
 * gl_constants_add feeds a vertex input of a draw one value for all vertices: the current
 * value of the state the input stands for, or of the generic attribute at its location, in
 * the kind of number the input is made of. The attributes it appends get their bytes from
 * gl_constants_finish. 01-12-2026
 */
void gl_constants_add(gl_constants_t *constants, const gl_glsl_input_t &input,
        gl_frame_program_draw_t *draw);

/**
 * gl_constants_finish makes one version of the gathered values and hands it to the
 * attributes of the draw that wait for it. 01-12-2026
 */
void gl_constants_finish(const gl_constants_t &constants, gl_frame_program_draw_t *draw);

/**
 * gl_draw_call_t is one draw from arrays, with what every form of glDrawArrays and
 * glDrawElements can say: the primitive, the first vertex and the count, the type of the
 * indices, which is 0 for a draw without them, where the indices lie, the instances, what is
 * added to every index, the first instance, and the number of the draw within a multi-draw.
 * 01-12-2026
 */
struct gl_draw_call_t {
    GLenum mode = GL_TRIANGLES;
    GLint first = 0;
    GLsizei count = 0;
    GLenum index_type = 0;
    const void *indices = nullptr;
    GLsizei instances = 1;
    GLint base_vertex = 0;
    GLuint base_instance = 0;
    GLint draw_id = 0;
};

/**
 * gl_vertices_read gives a draw with a shader program its vertices and its indices, from
 * the vertex array that is bound, as they are now. 01-12-2026
 *
 * @param translation  The translated program, whose vertex inputs are fed.
 * @param call         The draw; it must have a count and instances above 0.
 * @param draw         The draw as it is recorded.
 * @param topology     Where the kind of primitive is written, a gl_frame_topology_t.
 * @param restart      Where it is written whether the largest index ends a strip.
 *
 * @return GL_FRAME_DROP_COUNT, or the reason the draw cannot be served.
 */
gl_frame_drop_t gl_vertices_read(const gl_glsl_program_t &translation,
        const gl_draw_call_t &call, gl_frame_program_draw_t *draw, uint8_t *topology,
        bool *restart);

/**
 * gl_vertices_gather reads the vertices of a draw from the arrays of the old style, one
 * vertex for each index of the draw: the position from the vertex array, and the colour, the
 * first texture coordinate and the normal from their arrays or, where those are switched
 * off, from the current values. 01-12-2026
 *
 * @return False when the arrays cannot be read; the vertices are then not to be used.
 */
bool gl_vertices_gather(const gl_draw_call_t &call, std::vector<gl_frame_vertex_t> *vertices);

/**
 * gl_vertices_gathered answers the vertices of a draw from the arrays of the old style, as
 * gl_vertices_gather reads them. It keeps what it read, and reads nothing for a draw that
 * reads the same bytes the same way as an earlier one. 02-12-2026
 *
 * @return The vertices, which stay as they are until the next call, or nullptr when the
 *         arrays cannot be read.
 */
const std::vector<gl_frame_vertex_t> *gl_vertices_gathered(const gl_draw_call_t &call);

/**
 * gl_indices_read reads the indices of a draw as whole numbers of 32 bits, from the buffer of
 * indices of the vertex array that is bound or, without one, from the memory of the caller.
 * 01-12-2026
 *
 * @return False when the indices cannot be read.
 */
bool gl_indices_read(const gl_draw_call_t &call, std::vector<uint32_t> *indices);

/**
 * gl_vertex_source_bytes answers how many bytes one value of an array of vertices takes and
 * how many bytes lie between the starts of two values. 01-12-2026
 *
 * @return False for an array whose numbers are of a type that is not served.
 */
bool gl_vertex_source_bytes(const gl_vertex_source_t &source, size_t *each, size_t *stride);

/**
 * gl_list_keep_draw puts a draw from arrays into the open display list, with the vertices
 * and the indices it reads as they stand now. Each time the list is called, `draw` is given
 * the draw with a vertex array bound that holds those vertices, and everything else of the
 * state is as it stands then. 01-12-2026
 *
 * @param call  The draw, of one instance.
 * @param draw  What draws a call from the vertex array that is bound.
 *
 * @return False for a draw that cannot be kept: its arrays or its indices cannot be read, an
 *         array gives one value for a whole instance, or an index may end a strip.
 */
bool gl_list_keep_draw(const gl_draw_call_t &call, void (*draw)(const gl_draw_call_t &));

/**
 * gl_program_record_item appends a draw with a program to the frame under way, with the
 * state as it stands. 01-12-2026
 *
 * @param draw      The draw, complete.
 * @param topology  The kind of primitive, a gl_frame_topology_t.
 * @param restart   True when the largest index ends a strip.
 * @param target    Where the draw goes.
 */
void gl_program_record_item(std::shared_ptr<gl_frame_program_draw_t> draw, uint8_t topology,
        bool restart, const gl_target_t &target);

/**
 * gl_program_feed_vertices gives a draw its vertices from a list of corners: the position,
 * the colour, the first texture coordinate and the normal of each corner go to the inputs of
 * the program that stand for them, and every other input gets its current value. The draw
 * then draws all the corners, without indices. 01-12-2026
 *
 * @param translation  The translated program of the draw.
 * @param vertices     The corners; there must be some.
 * @param draw         The draw.
 */
void gl_program_feed_vertices(const gl_glsl_program_t &translation,
        const std::vector<gl_frame_vertex_t> &vertices, gl_frame_program_draw_t *draw);

/**
 * gl_program_record_primitive records one primitive given vertex by vertex, or gathered
 * from arrays of the old style, that is drawn with a shader program. The program gets the
 * position, the colour, the first texture coordinate and the normal of every vertex, and the
 * current value of everything else. 01-12-2026
 *
 * @param program   The program; it must be translated.
 * @param mode      The primitive, such as GL_QUADS.
 * @param vertices  Its vertices.
 * @param fixed     The key of the program when it is one of gl_fixed_program, and null for a
 *                  program of the caller of OpenGL. A draw of fixed function follows the
 *                  shade model.
 */
void gl_program_record_primitive(gl_program_t *program, GLenum mode,
        const std::vector<gl_frame_vertex_t> &vertices, const gl_fixed_key_t *fixed);

/**
 * gl_record_leave_out counts a draw that is left out, and remembers that the textures it was
 * aimed at lack it. 01-12-2026
 *
 * @param fault         The reason.
 * @param with_program  True for a draw made with a shader program, which is not counted
 *                      among the draws of fixed function that a framebuffer object left out.
 */
void gl_record_leave_out(gl_frame_drop_t fault, bool with_program);

/**
 * gl_texture_read answers what a draw samples a texture from, and how: the picture that was
 * drawn into its first level, or the pixels the layer keeps, which have the shape of the
 * texture. 01-12-2026
 *
 * @param texture     The texture; it must have a first level.
 * @param pixels      Where the pixels are written, when the layer keeps them.
 * @param surface     Where the picture is written, when the texture has one.
 * @param sampling    Where the filters, the wrapping and the rest are written.
 *
 * @return False when the texture can be sampled from neither.
 */
bool gl_texture_read(gl_texture_t *texture, std::shared_ptr<const gl_frame_pixels_t> *pixels,
        gl_frame_surface_p *surface, gl_frame_sampling_t *sampling);

#endif
