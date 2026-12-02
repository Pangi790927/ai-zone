/**
 * @file gl_state.cpp
 * This file answers the OpenGL functions that set the fixed values of the state, such as the
 * viewport, the blending and the depth test, and the two that save and restore groups of them.
 * Each function writes what it was given into the model, under the constant a query reads it
 * back with. The values that shade a vertex of fixed function, its colour, the fog, the
 * lights and the material, are set in gl_shading.cpp. 01-12-2026
 */

#include <algorithm>
#include <unordered_map>
#include <utility>
#include <vector>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_model.h"

gl_model_t gl_model;

void gl_set(GLenum pname, std::initializer_list<double> numbers) {
    gl_value_t &value = gl_model.values[pname];
    value.count = 0;
    for (double number : numbers) {
        if (value.count < 16)
            value.v[value.count++] = number;
    }
}

double gl_get(GLenum pname) {
    auto found = gl_model.values.find(pname);
    return found == gl_model.values.end() ? 0 : found->second.v[0];
}

namespace {

/* A value of the state as OpenGL has it at the start, and the groups of glPushAttrib that
save it. 01-12-2026 */
struct initial_t {
    GLenum pname;
    GLbitfield groups;
    gl_value_t value;
};

const double ALL_BITS = 0xFFFFFFFFu;

const initial_t INITIAL[] = {
    {GL_VIEWPORT, GL_VIEWPORT_BIT, {4, {0, 0, 0, 0}}},
    {GL_DEPTH_RANGE, GL_VIEWPORT_BIT, {2, {0, 1}}},
    {GL_SCISSOR_BOX, GL_SCISSOR_BIT, {4, {0, 0, 0, 0}}},
    {GL_DEPTH_FUNC, GL_DEPTH_BUFFER_BIT, {1, {GL_LESS}}},
    {GL_DEPTH_WRITEMASK, GL_DEPTH_BUFFER_BIT, {1, {1}}},
    {GL_DEPTH_CLEAR_VALUE, GL_DEPTH_BUFFER_BIT, {1, {1}}},
    {GL_COLOR_WRITEMASK, GL_COLOR_BUFFER_BIT, {4, {1, 1, 1, 1}}},
    {GL_COLOR_CLEAR_VALUE, GL_COLOR_BUFFER_BIT, {4, {0, 0, 0, 0}}},
    {GL_BLEND_SRC_RGB, GL_COLOR_BUFFER_BIT, {1, {GL_ONE}}},
    {GL_BLEND_SRC_ALPHA, GL_COLOR_BUFFER_BIT, {1, {GL_ONE}}},
    {GL_BLEND_DST_RGB, GL_COLOR_BUFFER_BIT, {1, {GL_ZERO}}},
    {GL_BLEND_DST_ALPHA, GL_COLOR_BUFFER_BIT, {1, {GL_ZERO}}},
    {GL_BLEND_SRC, GL_COLOR_BUFFER_BIT, {1, {GL_ONE}}},
    {GL_BLEND_DST, GL_COLOR_BUFFER_BIT, {1, {GL_ZERO}}},
    {GL_BLEND_EQUATION_RGB, GL_COLOR_BUFFER_BIT, {1, {GL_FUNC_ADD}}},
    {GL_BLEND_EQUATION_ALPHA, GL_COLOR_BUFFER_BIT, {1, {GL_FUNC_ADD}}},
    {GL_BLEND_COLOR, GL_COLOR_BUFFER_BIT, {4, {0, 0, 0, 0}}},
    {GL_ALPHA_TEST_FUNC, GL_COLOR_BUFFER_BIT, {1, {GL_ALWAYS}}},
    {GL_ALPHA_TEST_REF, GL_COLOR_BUFFER_BIT, {1, {0}}},
    {GL_LOGIC_OP_MODE, GL_COLOR_BUFFER_BIT, {1, {GL_COPY}}},
    {GL_DRAW_BUFFER, GL_COLOR_BUFFER_BIT, {1, {GL_BACK}}},
    {GL_READ_BUFFER, GL_PIXEL_MODE_BIT, {1, {GL_BACK}}},
    {GL_STENCIL_FUNC, GL_STENCIL_BUFFER_BIT, {1, {GL_ALWAYS}}},
    {GL_STENCIL_REF, GL_STENCIL_BUFFER_BIT, {1, {0}}},
    {GL_STENCIL_VALUE_MASK, GL_STENCIL_BUFFER_BIT, {1, {ALL_BITS}}},
    {GL_STENCIL_FAIL, GL_STENCIL_BUFFER_BIT, {1, {GL_KEEP}}},
    {GL_STENCIL_PASS_DEPTH_FAIL, GL_STENCIL_BUFFER_BIT, {1, {GL_KEEP}}},
    {GL_STENCIL_PASS_DEPTH_PASS, GL_STENCIL_BUFFER_BIT, {1, {GL_KEEP}}},
    {GL_STENCIL_WRITEMASK, GL_STENCIL_BUFFER_BIT, {1, {ALL_BITS}}},
    {GL_STENCIL_BACK_FUNC, GL_STENCIL_BUFFER_BIT, {1, {GL_ALWAYS}}},
    {GL_STENCIL_BACK_REF, GL_STENCIL_BUFFER_BIT, {1, {0}}},
    {GL_STENCIL_BACK_VALUE_MASK, GL_STENCIL_BUFFER_BIT, {1, {ALL_BITS}}},
    {GL_STENCIL_BACK_FAIL, GL_STENCIL_BUFFER_BIT, {1, {GL_KEEP}}},
    {GL_STENCIL_BACK_PASS_DEPTH_FAIL, GL_STENCIL_BUFFER_BIT, {1, {GL_KEEP}}},
    {GL_STENCIL_BACK_PASS_DEPTH_PASS, GL_STENCIL_BUFFER_BIT, {1, {GL_KEEP}}},
    {GL_STENCIL_BACK_WRITEMASK, GL_STENCIL_BUFFER_BIT, {1, {ALL_BITS}}},
    {GL_STENCIL_CLEAR_VALUE, GL_STENCIL_BUFFER_BIT, {1, {0}}},
    {GL_POLYGON_MODE, GL_POLYGON_BIT, {2, {GL_FILL, GL_FILL}}},
    {GL_POLYGON_OFFSET_FACTOR, GL_POLYGON_BIT, {1, {0}}},
    {GL_POLYGON_OFFSET_UNITS, GL_POLYGON_BIT, {1, {0}}},
    {GL_CULL_FACE_MODE, GL_POLYGON_BIT, {1, {GL_BACK}}},
    {GL_FRONT_FACE, GL_POLYGON_BIT, {1, {GL_CCW}}},
    {GL_LINE_WIDTH, GL_LINE_BIT, {1, {1}}},
    {GL_LINE_STIPPLE_PATTERN, GL_LINE_BIT, {1, {0xFFFF}}},
    {GL_LINE_STIPPLE_REPEAT, GL_LINE_BIT, {1, {1}}},
    {GL_POINT_SIZE, GL_POINT_BIT, {1, {1}}},
    {GL_POINT_SIZE_MIN, GL_POINT_BIT, {1, {0}}},
    {GL_POINT_SIZE_MAX, GL_POINT_BIT, {1, {8192}}},
    {GL_POINT_FADE_THRESHOLD_SIZE, GL_POINT_BIT, {1, {1}}},
    {GL_POINT_DISTANCE_ATTENUATION, GL_POINT_BIT, {3, {1, 0, 0}}},
    {GL_CURRENT_TEXTURE_COORDS, GL_CURRENT_BIT, {4, {0, 0, 0, 1}}},
    {GL_CURRENT_NORMAL, GL_CURRENT_BIT, {3, {0, 0, 1}}},
    {GL_TEXTURE_ENV_MODE, GL_TEXTURE_BIT, {1, {GL_MODULATE}}},
    {GL_EDGE_FLAG, GL_CURRENT_BIT, {1, {1}}},
    {GL_MATRIX_MODE, GL_TRANSFORM_BIT, {1, {GL_MODELVIEW}}},
    {GL_ACTIVE_TEXTURE, GL_TEXTURE_BIT, {1, {GL_TEXTURE0}}},
    {GL_CLIENT_ACTIVE_TEXTURE, 0, {1, {GL_TEXTURE0}}},
    {GL_PRIMITIVE_RESTART_INDEX, 0, {1, {0}}},
    {GL_MIN_SAMPLE_SHADING_VALUE, GL_MULTISAMPLE_BIT, {1, {0}}},
    {GL_CLIP_ORIGIN, GL_TRANSFORM_BIT, {1, {GL_LOWER_LEFT}}},
    {GL_CLIP_DEPTH_MODE, GL_TRANSFORM_BIT, {1, {GL_NEGATIVE_ONE_TO_ONE}}},
    {GL_UNPACK_ALIGNMENT, 0, {1, {4}}},
    {GL_PACK_ALIGNMENT, 0, {1, {4}}},
    {GL_PROGRAM_ERROR_POSITION_ARB, 0, {1, {-1}}},
    {GL_CURRENT_PROGRAM, 0, {1, {0}}},
    {GL_VERTEX_ARRAY_BINDING, 0, {1, {0}}},
    {GL_DRAW_FRAMEBUFFER_BINDING, 0, {1, {0}}},
    {GL_READ_FRAMEBUFFER_BINDING, 0, {1, {0}}},
    {GL_RENDERBUFFER_BINDING, 0, {1, {0}}},
    {GL_LIST_INDEX, 0, {1, {0}}},
};

/* The capabilities that glEnable and glDisable switch, as they are at the start. Each is saved
by its own group and by GL_ENABLE_BIT. 01-12-2026 */
const initial_t CAPABILITIES[] = {
    {GL_DITHER, GL_COLOR_BUFFER_BIT, {1, {1}}},
    {GL_MULTISAMPLE, GL_MULTISAMPLE_BIT, {1, {1}}},
    {GL_BLEND, GL_COLOR_BUFFER_BIT, {1, {0}}},
    {GL_ALPHA_TEST, GL_COLOR_BUFFER_BIT, {1, {0}}},
    {GL_COLOR_LOGIC_OP, GL_COLOR_BUFFER_BIT, {1, {0}}},
    {GL_DEPTH_TEST, GL_DEPTH_BUFFER_BIT, {1, {0}}},
    {GL_STENCIL_TEST, GL_STENCIL_BUFFER_BIT, {1, {0}}},
    {GL_SCISSOR_TEST, GL_SCISSOR_BIT, {1, {0}}},
    {GL_CULL_FACE, GL_POLYGON_BIT, {1, {0}}},
    {GL_POLYGON_OFFSET_FILL, GL_POLYGON_BIT, {1, {0}}},
    {GL_POLYGON_OFFSET_LINE, GL_POLYGON_BIT, {1, {0}}},
    {GL_POLYGON_OFFSET_POINT, GL_POLYGON_BIT, {1, {0}}},
    {GL_LINE_STIPPLE, GL_LINE_BIT, {1, {0}}},
    {GL_LINE_SMOOTH, GL_LINE_BIT, {1, {0}}},
    {GL_POINT_SMOOTH, GL_POINT_BIT, {1, {0}}},
    {GL_POINT_SPRITE, GL_POINT_BIT, {1, {0}}},
    {GL_NORMALIZE, GL_TRANSFORM_BIT, {1, {0}}},
    {GL_RESCALE_NORMAL, GL_TRANSFORM_BIT, {1, {0}}},
    {GL_DEPTH_CLAMP, GL_TRANSFORM_BIT, {1, {0}}},
    {GL_CLIP_DISTANCE0, GL_TRANSFORM_BIT, {1, {0}}},
    {GL_CLIP_DISTANCE1, GL_TRANSFORM_BIT, {1, {0}}},
    {GL_CLIP_DISTANCE2, GL_TRANSFORM_BIT, {1, {0}}},
    {GL_CLIP_DISTANCE3, GL_TRANSFORM_BIT, {1, {0}}},
    {GL_CLIP_DISTANCE4, GL_TRANSFORM_BIT, {1, {0}}},
    {GL_CLIP_DISTANCE5, GL_TRANSFORM_BIT, {1, {0}}},
    {GL_FRAMEBUFFER_SRGB, GL_COLOR_BUFFER_BIT, {1, {0}}},
    {GL_SAMPLE_ALPHA_TO_COVERAGE, GL_MULTISAMPLE_BIT, {1, {0}}},
    {GL_SAMPLE_ALPHA_TO_ONE, GL_MULTISAMPLE_BIT, {1, {0}}},
    {GL_SAMPLE_SHADING, GL_MULTISAMPLE_BIT, {1, {0}}},
    {GL_PRIMITIVE_RESTART, 0, {1, {0}}},
    {GL_PROGRAM_POINT_SIZE, 0, {1, {0}}},
    {GL_TEXTURE_CUBE_MAP_SEAMLESS, 0, {1, {0}}},
    {GL_TEXTURE_1D, GL_TEXTURE_BIT, {1, {0}}},
    {GL_TEXTURE_2D, GL_TEXTURE_BIT, {1, {0}}},
    {GL_TEXTURE_3D, GL_TEXTURE_BIT, {1, {0}}},
    {GL_TEXTURE_CUBE_MAP, GL_TEXTURE_BIT, {1, {0}}},
    {GL_TEXTURE_RECTANGLE, GL_TEXTURE_BIT, {1, {0}}},
    {GL_TEXTURE_GEN_S, GL_TEXTURE_BIT, {1, {0}}},
    {GL_TEXTURE_GEN_T, GL_TEXTURE_BIT, {1, {0}}},
    {GL_TEXTURE_GEN_R, GL_TEXTURE_BIT, {1, {0}}},
    {GL_TEXTURE_GEN_Q, GL_TEXTURE_BIT, {1, {0}}},
};

/* The values that some group of glPushAttrib saves, in the order they became known, each
with its groups, among which GL_ENABLE_BIT stands for a capability of glEnable; and the place
of each value in that list. 01-12-2026 */
struct grouped_t {
    GLenum pname;
    GLbitfield groups;
};
std::vector<grouped_t> grouped;
std::unordered_map<GLenum, size_t> grouped_at;

/* Tells that some groups save a value, beside the ones already told. 01-12-2026 */
void add_groups(GLenum pname, GLbitfield groups) {
    const auto [place, fresh] = grouped_at.try_emplace(pname, grouped.size());
    if (fresh)
        grouped.push_back({pname, 0});
    grouped[place->second].groups |= groups;
}

/* What one glPushAttrib saved: the values of its groups that existed, their numbers one
after the other, the ones that did not exist, and how many values were known to be grouped.
01-12-2026 */
struct saved_t {
    GLbitfield mask = 0;
    size_t known = 0;
    std::vector<std::pair<GLenum, int>> kept;
    std::vector<double> numbers;
    std::vector<GLenum> absent;
};
std::vector<saved_t> attrib_stack;

void push_attrib(GLbitfield mask) {
    saved_t saved;
    saved.mask = mask;
    saved.known = grouped.size();
    for (const grouped_t &value : grouped) {
        if (!(value.groups & mask))
            continue;
        const auto found = gl_model.values.find(value.pname);
        if (found == gl_model.values.end()) {
            saved.absent.push_back(value.pname);
            continue;
        }
        saved.kept.push_back({value.pname, found->second.count});
        saved.numbers.insert(saved.numbers.end(), found->second.v,
                found->second.v + found->second.count);
    }
    attrib_stack.push_back(std::move(saved));
}

/* Puts back the values a glPushAttrib saved. A value of the saved groups that did not exist
then, or was not known then, is removed, so that it reads as 0 again. 01-12-2026 */
void pop_attrib() {
    if (attrib_stack.empty())
        return;
    const saved_t saved = std::move(attrib_stack.back());
    attrib_stack.pop_back();
    const double *numbers = saved.numbers.data();
    for (const auto &[pname, count] : saved.kept) {
        gl_value_t &value = gl_model.values[pname];
        value.count = count;
        std::copy(numbers, numbers + count, value.v);
        numbers += count;
    }
    for (GLenum pname : saved.absent)
        gl_model.values.erase(pname);
    for (size_t i = saved.known; i < grouped.size(); i++) {
        if (grouped[i].groups & saved.mask)
            gl_model.values.erase(grouped[i].pname);
    }
}

/* A capability that every texture unit has of its own is kept once for each unit, and is
saved by the groups that save it for the first unit. 01-12-2026 */
void set_capability(GLenum capability, double on) {
    const GLenum key = gl_capability_key(capability);
    const auto known = grouped_at.find(capability);
    add_groups(key, GL_ENABLE_BIT | (known == grouped_at.end() ? 0
            : grouped[known->second].groups));
    gl_set(key, {on});
}

void enable(GLenum capability) { set_capability(capability, 1); }
void disable(GLenum capability) { set_capability(capability, 0); }

void viewport(GLint x, GLint y, GLsizei width, GLsizei height) {
    gl_set(GL_VIEWPORT, {(double)x, (double)y, (double)width, (double)height});
}

void scissor(GLint x, GLint y, GLsizei width, GLsizei height) {
    gl_set(GL_SCISSOR_BOX, {(double)x, (double)y, (double)width, (double)height});
}

void depth_range(GLdouble nearest, GLdouble farthest) {
    gl_set(GL_DEPTH_RANGE, {nearest, farthest});
}

void depth_func(GLenum func) { gl_set(GL_DEPTH_FUNC, {(double)func}); }
void depth_mask(GLboolean flag) { gl_set(GL_DEPTH_WRITEMASK, {(double)flag}); }
void clear_depth(GLdouble depth) { gl_set(GL_DEPTH_CLEAR_VALUE, {depth}); }
void clear_stencil(GLint value) { gl_set(GL_STENCIL_CLEAR_VALUE, {(double)value}); }

void color_mask(GLboolean r, GLboolean g, GLboolean b, GLboolean a) {
    gl_set(GL_COLOR_WRITEMASK, {(double)r, (double)g, (double)b, (double)a});
}

/* The model keeps the mask of the first colour buffer only, which is the one a query without
an index reads. 01-12-2026 */
void color_maski(GLuint buffer, GLboolean r, GLboolean g, GLboolean b, GLboolean a) {
    if (buffer == 0)
        color_mask(r, g, b, a);
}

void clear_color(GLfloat r, GLfloat g, GLfloat b, GLfloat a) {
    gl_set(GL_COLOR_CLEAR_VALUE, {r, g, b, a});
}

void blend_func_separate(GLenum src_rgb, GLenum dst_rgb, GLenum src_alpha, GLenum dst_alpha) {
    gl_set(GL_BLEND_SRC_RGB, {(double)src_rgb});
    gl_set(GL_BLEND_DST_RGB, {(double)dst_rgb});
    gl_set(GL_BLEND_SRC_ALPHA, {(double)src_alpha});
    gl_set(GL_BLEND_DST_ALPHA, {(double)dst_alpha});
    gl_set(GL_BLEND_SRC, {(double)src_rgb});
    gl_set(GL_BLEND_DST, {(double)dst_rgb});
}

void blend_func(GLenum src, GLenum dst) { blend_func_separate(src, dst, src, dst); }

void blend_equation_separate(GLenum rgb, GLenum alpha) {
    gl_set(GL_BLEND_EQUATION_RGB, {(double)rgb});
    gl_set(GL_BLEND_EQUATION_ALPHA, {(double)alpha});
}

void blend_equation(GLenum mode) { blend_equation_separate(mode, mode); }

void blend_color(GLfloat r, GLfloat g, GLfloat b, GLfloat a) {
    gl_set(GL_BLEND_COLOR, {r, g, b, a});
}

void alpha_func(GLenum func, GLfloat ref) {
    gl_set(GL_ALPHA_TEST_FUNC, {(double)func});
    gl_set(GL_ALPHA_TEST_REF, {ref});
}

void logic_op(GLenum opcode) { gl_set(GL_LOGIC_OP_MODE, {(double)opcode}); }

/* The stencil state is kept twice, for the faces that look at the viewer and for the ones that
look away; `face` tells which of the two a call sets. 01-12-2026 */
bool sets_front(GLenum face) { return face != GL_BACK; }
bool sets_back(GLenum face) { return face != GL_FRONT; }

void stencil_func_separate(GLenum face, GLenum func, GLint ref, GLuint mask) {
    if (sets_front(face)) {
        gl_set(GL_STENCIL_FUNC, {(double)func});
        gl_set(GL_STENCIL_REF, {(double)ref});
        gl_set(GL_STENCIL_VALUE_MASK, {(double)mask});
    }
    if (sets_back(face)) {
        gl_set(GL_STENCIL_BACK_FUNC, {(double)func});
        gl_set(GL_STENCIL_BACK_REF, {(double)ref});
        gl_set(GL_STENCIL_BACK_VALUE_MASK, {(double)mask});
    }
}

void stencil_op_separate(GLenum face, GLenum fail, GLenum depth_fail, GLenum pass) {
    if (sets_front(face)) {
        gl_set(GL_STENCIL_FAIL, {(double)fail});
        gl_set(GL_STENCIL_PASS_DEPTH_FAIL, {(double)depth_fail});
        gl_set(GL_STENCIL_PASS_DEPTH_PASS, {(double)pass});
    }
    if (sets_back(face)) {
        gl_set(GL_STENCIL_BACK_FAIL, {(double)fail});
        gl_set(GL_STENCIL_BACK_PASS_DEPTH_FAIL, {(double)depth_fail});
        gl_set(GL_STENCIL_BACK_PASS_DEPTH_PASS, {(double)pass});
    }
}

void stencil_mask_separate(GLenum face, GLuint mask) {
    if (sets_front(face))
        gl_set(GL_STENCIL_WRITEMASK, {(double)mask});
    if (sets_back(face))
        gl_set(GL_STENCIL_BACK_WRITEMASK, {(double)mask});
}

void stencil_func(GLenum func, GLint ref, GLuint mask) {
    stencil_func_separate(GL_FRONT_AND_BACK, func, ref, mask);
}

void stencil_op(GLenum fail, GLenum depth_fail, GLenum pass) {
    stencil_op_separate(GL_FRONT_AND_BACK, fail, depth_fail, pass);
}

void stencil_mask(GLuint mask) { stencil_mask_separate(GL_FRONT_AND_BACK, mask); }

void polygon_mode(GLenum face, GLenum mode) {
    const gl_value_t old = gl_model.values[GL_POLYGON_MODE];
    gl_set(GL_POLYGON_MODE, {sets_front(face) ? (double)mode : old.v[0],
            sets_back(face) ? (double)mode : old.v[1]});
}

void polygon_offset(GLfloat factor, GLfloat units) {
    gl_set(GL_POLYGON_OFFSET_FACTOR, {factor});
    gl_set(GL_POLYGON_OFFSET_UNITS, {units});
}

void cull_face(GLenum mode) { gl_set(GL_CULL_FACE_MODE, {(double)mode}); }
void front_face(GLenum mode) { gl_set(GL_FRONT_FACE, {(double)mode}); }
void line_width(GLfloat width) { gl_set(GL_LINE_WIDTH, {width}); }
void point_size(GLfloat size) { gl_set(GL_POINT_SIZE, {size}); }
void edge_flag(GLboolean flag) { gl_set(GL_EDGE_FLAG, {(double)flag}); }

/* The three numbers by which the size of a point follows its distance from the eye are kept
under one constant; every other number of points is one number. 01-12-2026 */
void point_parameterf(GLenum pname, GLfloat param) { gl_set(pname, {param}); }
void point_parameteri(GLenum pname, GLint param) { gl_set(pname, {(double)param}); }

void point_parameterfv(GLenum pname, const GLfloat *params) {
    if (pname == GL_POINT_DISTANCE_ATTENUATION)
        gl_set(pname, {params[0], params[1], params[2]});
    else
        gl_set(pname, {params[0]});
}

void line_stipple(GLint factor, GLushort pattern) {
    gl_set(GL_LINE_STIPPLE_REPEAT, {(double)factor});
    gl_set(GL_LINE_STIPPLE_PATTERN, {(double)pattern});
}

void clip_control(GLenum origin, GLenum depth) {
    gl_set(GL_CLIP_ORIGIN, {(double)origin});
    gl_set(GL_CLIP_DEPTH_MODE, {(double)depth});
}

void primitive_restart_index(GLuint index) {
    gl_set(GL_PRIMITIVE_RESTART_INDEX, {(double)index});
}

void min_sample_shading(GLfloat value) { gl_set(GL_MIN_SAMPLE_SHADING_VALUE, {value}); }
void pixel_storei(GLenum pname, GLint param) { gl_set(pname, {(double)param}); }
void pixel_storef(GLenum pname, GLfloat param) { gl_set(pname, {param}); }
void matrix_mode(GLenum mode) { gl_set(GL_MATRIX_MODE, {(double)mode}); }
void active_texture(GLenum unit) { gl_set(GL_ACTIVE_TEXTURE, {(double)unit}); }
void client_active_texture(GLenum unit) { gl_set(GL_CLIENT_ACTIVE_TEXTURE, {(double)unit}); }

void seed_initial_values() {
    for (const initial_t &initial : INITIAL) {
        gl_model.values[initial.pname] = initial.value;
        if (initial.groups != 0)
            add_groups(initial.pname, initial.groups);
    }
    for (const initial_t &initial : CAPABILITIES) {
        gl_model.values[initial.pname] = initial.value;
        add_groups(initial.pname, initial.groups | GL_ENABLE_BIT);
    }
}

} // namespace

void gl_state_declare(GLenum pname, GLbitfield saved_by, std::initializer_list<double> numbers,
        bool capability) {
    gl_set(pname, numbers);
    add_groups(pname, saved_by | (capability ? GL_ENABLE_BIT : 0));
}

GLenum gl_capability_key(GLenum capability) {
    switch (capability) {
        case GL_TEXTURE_1D: case GL_TEXTURE_2D: case GL_TEXTURE_3D: case GL_TEXTURE_CUBE_MAP:
        case GL_TEXTURE_RECTANGLE: case GL_TEXTURE_GEN_S: case GL_TEXTURE_GEN_T:
        case GL_TEXTURE_GEN_R: case GL_TEXTURE_GEN_Q:
            return gl_indexed(capability, (GLuint)gl_get(GL_ACTIVE_TEXTURE) - GL_TEXTURE0);
    }
    return capability;
}

void gl_install_state() {
    seed_initial_values();
    GL_ANSWER(Enable, enable);
    GL_ANSWER(Disable, disable);
    GL_ANSWER(PushAttrib, push_attrib);
    GL_ANSWER(PopAttrib, pop_attrib);
    GL_ANSWER(Viewport, viewport);
    GL_ANSWER(Scissor, scissor);
    GL_ANSWER(DepthRange, depth_range);
    GL_ANSWER(DepthFunc, depth_func);
    GL_ANSWER(DepthMask, depth_mask);
    GL_ANSWER(ClearDepth, clear_depth);
    GL_ANSWER(ClearStencil, clear_stencil);
    GL_ANSWER(ColorMask, color_mask);
    GL_ANSWER(ColorMaski, color_maski);
    GL_ANSWER(ClearColor, clear_color);
    GL_ANSWER(BlendFunc, blend_func);
    GL_ANSWER(BlendFuncSeparate, blend_func_separate);
    GL_ANSWER(BlendEquation, blend_equation);
    GL_ANSWER(BlendEquationSeparate, blend_equation_separate);
    GL_ANSWER(BlendColor, blend_color);
    GL_ANSWER(AlphaFunc, alpha_func);
    GL_ANSWER(LogicOp, logic_op);
    GL_ANSWER(StencilFunc, stencil_func);
    GL_ANSWER(StencilFuncSeparate, stencil_func_separate);
    GL_ANSWER(StencilOp, stencil_op);
    GL_ANSWER(StencilOpSeparate, stencil_op_separate);
    GL_ANSWER(StencilMask, stencil_mask);
    GL_ANSWER(StencilMaskSeparate, stencil_mask_separate);
    GL_ANSWER(PolygonMode, polygon_mode);
    GL_ANSWER(PolygonOffset, polygon_offset);
    GL_ANSWER(CullFace, cull_face);
    GL_ANSWER(FrontFace, front_face);
    GL_ANSWER(LineWidth, line_width);
    GL_ANSWER(PointSize, point_size);
    GL_ANSWER(PointParameterf, point_parameterf);
    GL_ANSWER(PointParameteri, point_parameteri);
    GL_ANSWER(PointParameterfv, point_parameterfv);
    GL_ANSWER(EdgeFlag, edge_flag);
    GL_ANSWER(LineStipple, line_stipple);
    GL_ANSWER(ClipControl, clip_control);
    GL_ANSWER(PrimitiveRestartIndex, primitive_restart_index);
    GL_ANSWER(MinSampleShading, min_sample_shading);
    GL_ANSWER(PixelStorei, pixel_storei);
    GL_ANSWER(PixelStoref, pixel_storef);
    GL_ANSWER(MatrixMode, matrix_mode);
    GL_ANSWER(ActiveTexture, active_texture);
    GL_ANSWER(ClientActiveTexture, client_active_texture);
}
