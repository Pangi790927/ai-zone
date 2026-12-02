#ifndef GL_FIXED_H
#define GL_FIXED_H

/**
 * @file gl_fixed.h
 * This header is internal to the OpenGL layer. It declares what the files of old-style
 * drawing share: the matrix stacks, the turning of a primitive into triangles, lines or
 * points, the pictures a draw goes into, and the recording of draws, clearings and copies
 * into the frame that the renderer replays. What the layer keeps of the pixels of textures is
 * declared in gl_pixels.h. 01-12-2026
 */

#include <array>
#include <cstdio>
#include <vector>

#include <glad/glad.h>

#include "gl_layer/gl_frame.h"
#include "gl_layer/gl_frame_program.h"
#include "gl_layer/gl_model.h"

/* How many texture units the layer keeps state for; it is the limit gl_caps.cpp reports as
GL_MAX_TEXTURE_UNITS. 01-12-2026 */
const int GL_TEXTURE_UNIT_COUNT = 8;

/* A matrix of OpenGL: 16 numbers, column after column. 01-12-2026 */
using gl_matrix_t = std::array<float, 16>;

/**
 * gl_matrix_top answers the matrix on top of one of the matrix stacks. 01-12-2026
 *
 * @param mode  GL_MODELVIEW, GL_PROJECTION, or GL_TEXTURE for the stack of the first texture
 *              unit.
 */
const gl_matrix_t &gl_matrix_top(GLenum mode);

/**
 * gl_matrix_texture answers the matrix on top of the texture matrix stack of one texture
 * unit; a unit the layer keeps no stack for is answered with the first unit's. 01-12-2026
 */
const gl_matrix_t &gl_matrix_texture(GLuint unit);

/**
 * gl_matrix_transpose answers the matrix whose rows are the columns of the given one.
 * 01-12-2026
 */
gl_matrix_t gl_matrix_transpose(const gl_matrix_t &matrix);

/**
 * gl_matrix_inverse answers the inverse of a matrix, and the identity for a matrix that has
 * none. 01-12-2026
 */
gl_matrix_t gl_matrix_inverse(const gl_matrix_t &matrix);

/**
 * gl_matrix_multiply answers the product of two matrices, which transforms by `b` first and
 * by `a` after. 01-12-2026
 */
gl_matrix_t gl_matrix_multiply(const gl_matrix_t &a, const gl_matrix_t &b);

/**
 * gl_matrix_is_identity answers whether a matrix leaves every point where it is. 01-12-2026
 */
bool gl_matrix_is_identity(const gl_matrix_t &matrix);

/**
 * gl_matrix_value answers a query about the matrix stacks: the matrix on top of a stack, or
 * the depth of a stack. 01-12-2026
 *
 * @param pname  The constant of the query, such as GL_MODELVIEW_MATRIX.
 * @param value  Where the answer is written.
 *
 * @return True when the constant asks about the matrix stacks.
 */
bool gl_matrix_value(GLenum pname, gl_value_t *value);

/**
 * gl_is_line_mode answers whether a primitive of OpenGL is made of lines. 01-12-2026
 */
bool gl_is_line_mode(GLenum mode);

/**
 * gl_assemble turns the vertices of one primitive of OpenGL into a list of triangles, of
 * lines or of points. Quads, strips, fans, loops and polygons are cut up; a filled primitive
 * drawn with the polygon mode GL_LINE becomes the lines of its outline. With flat shading
 * every corner of a triangle or a line takes the colour and the normal of the corner whose
 * colour OpenGL gives the whole of it. 01-12-2026
 *
 * @param mode          The primitive, such as GL_QUADS.
 * @param polygon_mode  GL_FILL or GL_LINE.
 * @param flat          True when the shade model is GL_FLAT.
 * @param in            The vertices as they were given between glBegin and glEnd.
 * @param out           Where the vertices of the list are appended.
 * @param topology      Where the kind of the list is written, a gl_frame_topology_t.
 *
 * @return False when the primitive or the polygon mode is not handled; nothing is appended
 *         then.
 */
bool gl_assemble(GLenum mode, GLenum polygon_mode, bool flat,
        const std::vector<gl_frame_vertex_t> &in, std::vector<gl_frame_vertex_t> *out,
        uint8_t *topology);

/**
 * gl_target_t is where a draw or a clearing goes: the picture of colour, with the face of
 * it when it is a cube and the level of it that is drawn into, the picture of depth and
 * stencil, which is null for a target with neither, what the target has of the two, and the
 * further pictures of colour of a framebuffer object that draws into several. The picture
 * of colour is null for a framebuffer object that has depth or stencil alone; one of the
 * two pictures is always there. `writes_colour` is false when the framebuffer draws into no
 * buffer of colour. 01-12-2026
 */
struct gl_target_t {
    gl_frame_surface_p colour;
    gl_frame_surface_p depth;
    bool has_depth = false;
    bool has_stencil = false;
    bool writes_colour = true;
    uint8_t face = 0;
    uint8_t level = 0;
    std::vector<gl_frame_surface_p> more_colours;
};

/**
 * gl_target_of_draw answers where drawing goes now: into the pictures of the window, or into
 * the pictures of what is attached to the bound framebuffer object. A texture that gets its
 * picture by this call and already has pixels has them recorded into the picture first, so
 * the call comes before the caller appends vertices of its own. 01-12-2026
 *
 * @param target  Where the target is written.
 *
 * @return GL_FRAME_DROP_COUNT when the target is served, and otherwise the reason it is not.
 */
gl_frame_drop_t gl_target_of_draw(gl_target_t *target);

/**
 * gl_target_note_drawing remembers, for the textures that stand at the attachments of colour
 * of the framebuffer object bound for drawing, whether they lack drawing: the caller tells
 * that a draw or a clearing aimed at them was left out, or that their colour was cleared
 * whole. The window is not such a texture, and nothing is remembered for it. 01-12-2026
 *
 * @param left_out  True when something aimed at the textures was left out, and false when
 *                  their colour was cleared whole.
 */
void gl_target_note_drawing(bool left_out);

/**
 * gl_target_of_read answers the picture of colour that a copy reads from now: the window's,
 * or the one behind the first attachment of colour of the framebuffer object bound for
 * reading. 01-12-2026
 *
 * @param colour  Where the picture is written.
 *
 * @return GL_FRAME_DROP_COUNT when the picture is served, and otherwise the reason it is not.
 */
gl_frame_drop_t gl_target_of_read(gl_frame_surface_p *colour);

/**
 * gl_target_of_read_depth answers the picture of depth and stencil that a copy reads from
 * now: the window's, or the one of the framebuffer object bound for reading. 01-12-2026
 *
 * @param depth  Where the picture is written.
 *
 * @return GL_FRAME_DROP_COUNT when the picture is served, and otherwise the reason it is not.
 */
gl_frame_drop_t gl_target_of_read_depth(gl_frame_surface_p *depth);

/**
 * gl_target_note_unserved logs a framebuffer object that something was aimed at and that is
 * not served, once for every reason and every first attachment of a kind. 01-12-2026
 */
void gl_target_note_unserved(const gl_framebuffer_t &framebuffer, gl_frame_drop_t fault);

/**
 * gl_texture_surface answers the picture on the card of a 2D texture or of a cube, and names
 * one when the texture has none. The pixels a 2D texture was given until then are recorded
 * into the new picture; the ones of a cube are lost. Either way the layer keeps them no
 * longer. 01-12-2026
 *
 * @return The picture, of colour or of depth and stencil by the format of the first level;
 *         null when the texture has no first level with a size or its format is not served.
 */
gl_frame_surface_p gl_texture_surface(gl_texture_t *texture);

/**
 * gl_window_surface answers the picture of colour of the window as it is now; null while
 * nothing was aimed at the window. 01-12-2026
 */
gl_frame_surface_p gl_window_surface();

/**
 * gl_window_depth_surface answers the picture of depth and stencil of the window as it is
 * now; null while nothing was aimed at the window. 01-12-2026
 */
gl_frame_surface_p gl_window_depth_surface();

/**
 * gl_surfaces_named answers how many pictures on the card the layer named over the run.
 * 01-12-2026
 */
uint64_t gl_surfaces_named();

/**
 * gl_stipple_dashes cuts the lines of a primitive into the dashes OpenGL's line stipple
 * leaves of them, with the pattern, the matrices and the viewport as they stand. 01-12-2026
 *
 * @param mode      GL_LINES, GL_LINE_STRIP or GL_LINE_LOOP.
 * @param vertices  The vertices of the primitive, as OpenGL was given them.
 *
 * @return The dashes as lines, two vertices each.
 */
std::vector<gl_frame_vertex_t> gl_stipple_dashes(GLenum mode,
        const std::vector<gl_frame_vertex_t> &vertices);

/**
 * gl_record_primitive records one primitive that was given vertex by vertex as an item of the
 * frame under way, with the state as it stands, aimed at the framebuffer bound for drawing: it
 * is drawn with the shader program in use, or, without one, as fixed function draws it, with
 * its texture, its lighting, its fog and, for lines, the dashes of the line stipple. A
 * primitive that cannot be drawn rightly is left out and counted. 01-12-2026
 *
 * @param mode      The primitive, such as GL_QUADS.
 * @param vertices  Its vertices, as OpenGL was given them.
 */
void gl_record_primitive(GLenum mode, const std::vector<gl_frame_vertex_t> &vertices);

/**
 * gl_copy_t describes the copy of a rectangle of one picture over a rectangle of another.
 * The source is either pixels the layer keeps or a picture on the card. A rectangle is given
 * as two opposite corners, x and y of the first and then of the second, in pixels counted
 * from the lower left; corners in reverse order mirror the copy, and rectangles of different
 * sizes stretch it. 01-12-2026
 */
struct gl_copy_t {
    std::shared_ptr<const gl_frame_pixels_t> pixels;
    gl_frame_surface_p surface;
    float from[4] = {};
    gl_frame_surface_p into;
    float to[4] = {};
    bool linear = false;     /* True to filter a stretched copy. 01-12-2026 */
    bool scissored = false;  /* True when the scissor test limits the copy. 01-12-2026 */
};

/**
 * gl_record_rectangle answers an item that draws a rectangle of one colour into a picture of
 * colour through a viewport over all of it, without blending, without a test and without a
 * scissor box, and with a texture multiplied into the colour when one is given. The caller
 * sets what else its draw depends on and appends the item to the frame. 01-12-2026
 *
 * @param into     The picture of colour.
 * @param to       The rectangle in pixels of the picture, as two opposite corners.
 * @param from     The texture coordinates of the same two corners, in shares of a texture.
 * @param colour   The colour of the rectangle.
 * @param texture  What the rectangle samples and how, or null for a rectangle without a
 *                 texture; its binding and its element are not read.
 */
gl_frame_item_t gl_record_rectangle(const gl_frame_surface_p &into, const float to[4],
        const float from[4], const float colour[4], const gl_frame_texture_t *texture);

/**
 * gl_record_copy records a copy as an item of the frame under way. The copy writes all four
 * channels, whatever the state of blending, masks and tests. A copy of a picture onto itself
 * is left out and counted. 01-12-2026
 */
void gl_record_copy(const gl_copy_t &copy);

/**
 * gl_record_upload records the drawing of whole pixels into a picture of colour, with their
 * lower left corner at a place of the picture. 01-12-2026
 */
void gl_record_upload(std::shared_ptr<const gl_frame_pixels_t> pixels,
        gl_frame_surface_p into, int x, int y);

/**
 * gl_record_copy_to_texture records the copy of a rectangle of the framebuffer that is read
 * from into the first level of a 2D texture, which gets a picture on the card when it has
 * none. A copy that is not served is left out and counted. 01-12-2026
 *
 * @param texture        The texture.
 * @param x, y           The lower left corner of the rectangle in the framebuffer.
 * @param width, height  The size of the rectangle.
 * @param x_offset, y_offset  Where its lower left corner lands in the texture.
 */
void gl_record_copy_to_texture(gl_texture_t *texture, int x, int y, int width, int height,
        int x_offset, int y_offset);

/**
 * gl_item_read_state writes into an item the state its draw depends on, as the model has it
 * now, and the pictures it draws into: blending, the depth and the stencil test, culling, the
 * colour mask, the alpha test, the viewport, the scissor box, the widths and the clip space.
 * A test of something the target lacks is recorded as off. The kind of the item's primitive
 * must be set before, because culling and the depth offset apply to triangles only.
 * 01-12-2026
 */
void gl_item_read_state(gl_frame_item_t *item, const gl_target_t &target);

/**
 * gl_item_color_mask answers the colour mask of the state: the bits 1, 2, 4 and 8 are set
 * when red, green, blue and alpha may be written. 01-12-2026
 */
uint8_t gl_item_color_mask();

/**
 * gl_item_read_rectangles writes into an item the viewport, the depth range and the scissor
 * box, which a clearing depends on too. 01-12-2026
 */
void gl_item_read_rectangles(gl_frame_item_t *item);

/**
 * gl_item_read_sampling writes how a texture is sampled: its filters, the way its
 * coordinates wrap, its use of the smaller levels, the channels a shader gets and the
 * comparison with depth. 01-12-2026
 */
void gl_item_read_sampling(const gl_texture_t &texture, gl_frame_sampling_t *sampling);

/**
 * gl_record_drop counts something that is left out of the frame under way. 01-12-2026
 */
void gl_record_drop(gl_frame_drop_t reason);

/**
 * gl_frame_recording answers the frame under way, which the recording appends to.
 * 01-12-2026
 */
gl_frame_t &gl_frame_recording();

/**
 * gl_frame_recording_stats answers the counts of the frame under way. The counts of items
 * and of what was left out are kept by the queue itself. 01-12-2026
 */
gl_frame_stats_t &gl_frame_recording_stats();

/**
 * gl_frames_finished answers how many frames of OpenGL were finished so far, which numbers
 * the frame under way. 01-12-2026
 */
uint64_t gl_frames_finished();

/**
 * gl_frame_swap ends the frame under way: it joins the frames that wait for the renderer,
 * and a new empty frame is begun. 01-12-2026
 */
void gl_frame_swap();

/**
 * gl_record_write_report writes, to the report of the counts, what the last finished frame
 * held and what the whole run held: how many items were recorded and how much was left out,
 * by reason. 01-12-2026
 */
void gl_record_write_report(FILE *file);

/**
 * gl_targets_frame_end measures, at the end of a frame of the caller, how many pictures on
 * the card OpenGL names and how many pixels they hold, for the report of the counts.
 * 01-12-2026
 */
void gl_targets_frame_end();

/**
 * gl_targets_write_report writes, to the report of the counts, how many pictures on the card
 * OpenGL named at most, how many pixels they held, and how many textures kept pixels in
 * memory beside their picture, which none should. 01-12-2026
 */
void gl_targets_write_report(FILE *file);

/**
 * gl_window_size answers the size of the window that OpenGL draws into, which is the size the
 * program told the layer. 01-12-2026
 */
void gl_window_size(int *width, int *height);

/**
 * gl_texture_key answers the constant under which the model keeps a value that every texture
 * unit has of its own, such as whether GL_TEXTURE_2D is enabled, for one unit. 01-12-2026
 *
 * @param pname  The constant of the value.
 * @param unit   The texture unit, counted from 0.
 */
inline GLenum gl_texture_key(GLenum pname, GLuint unit) {
    return gl_indexed(pname, unit);
}

/* Each of these makes the answers of one subject of old-style drawing the answers of their
OpenGL functions; the loader of the layer calls them all. 01-12-2026 */
void gl_install_matrix();
void gl_install_immediate();
void gl_install_record();
void gl_install_lists();
void gl_install_copies();

#endif
