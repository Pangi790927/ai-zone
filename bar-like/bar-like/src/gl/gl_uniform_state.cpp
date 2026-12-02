/**
 * @file gl_uniform_state.cpp
 * This file writes the uniforms of a program that stand for state of OpenGL, just before a
 * draw is recorded. A program in an old dialect of GLSL reads the state of fixed function by
 * names of its own, such as gl_ModelViewMatrix or gl_LightSource; the translator turns each
 * into a uniform whose name begins with `_bl_`, and the values come from the model here: the
 * matrices on top of the stacks, the fog, the lights, the material, what OpenGL derives from
 * them, and the numbers of points. The programs the layer writes for fixed function read the
 * same names. 01-12-2026
 */

#include <cmath>
#include <cstdlib>

#include "gl_layer/gl_shaded.h"

namespace {

/* A member of a struct of the old names, and the constant the model keeps its value under.
01-12-2026 */
struct member_t {
    const char *name;
    GLenum pname;
};

const member_t LIGHT_MEMBERS[] = {
    {"ambient", GL_AMBIENT}, {"diffuse", GL_DIFFUSE}, {"specular", GL_SPECULAR},
    {"position", GL_POSITION}, {"spotDirection", GL_SPOT_DIRECTION},
    {"spotExponent", GL_SPOT_EXPONENT}, {"spotCutoff", GL_SPOT_CUTOFF},
    {"constantAttenuation", GL_CONSTANT_ATTENUATION},
    {"linearAttenuation", GL_LINEAR_ATTENUATION},
    {"quadraticAttenuation", GL_QUADRATIC_ATTENUATION},
};

const member_t MATERIAL_MEMBERS[] = {
    {"emission", GL_EMISSION}, {"ambient", GL_AMBIENT}, {"diffuse", GL_DIFFUSE},
    {"specular", GL_SPECULAR}, {"shininess", GL_SHININESS},
};

const member_t FOG_MEMBERS[] = {
    {"color", GL_FOG_COLOR}, {"density", GL_FOG_DENSITY}, {"start", GL_FOG_START},
    {"end", GL_FOG_END},
};

const member_t POINT_MEMBERS[] = {
    {"size", GL_POINT_SIZE}, {"sizeMin", GL_POINT_SIZE_MIN}, {"sizeMax", GL_POINT_SIZE_MAX},
    {"fadeThresholdSize", GL_POINT_FADE_THRESHOLD_SIZE},
};

/* The name of a state uniform taken apart: `_bl_LightSource[3].position` is the member
`position` of the element 3 of `_bl_LightSource`. 01-12-2026 */
struct state_name_t {
    std::string base;
    int index = 0;
    std::string member;
};

state_name_t split(const std::string &name) {
    state_name_t parts;
    const size_t dot = name.find('.');
    parts.base = name.substr(0, dot);
    if (dot != std::string::npos)
        parts.member = name.substr(dot + 1);
    const size_t bracket = parts.base.find('[');
    if (bracket != std::string::npos) {
        parts.index = atoi(parts.base.c_str() + bracket + 1);
        parts.base.resize(bracket);
    }
    return parts;
}

template <size_t count>
GLenum find_member(const member_t (&members)[count], const std::string &name) {
    for (const member_t &member : members) {
        if (name == member.name)
            return member.pname;
    }
    return 0;
}

/* Answers the matrix of the stacks that a state uniform stands for, by its name: one of the
modelview, the projection and their product, as it is, inverted or transposed. 01-12-2026 */
bool state_matrix(const std::string &name, gl_matrix_t *matrix) {
    const gl_matrix_t &modelview = gl_matrix_top(GL_MODELVIEW);
    const gl_matrix_t &projection = gl_matrix_top(GL_PROJECTION);
    std::string rest;
    if (name.compare(0, 29, "_bl_ModelViewProjectionMatrix") == 0) {
        *matrix = gl_matrix_multiply(projection, modelview);
        rest = name.substr(29);
    } else if (name.compare(0, 19, "_bl_ModelViewMatrix") == 0) {
        *matrix = modelview;
        rest = name.substr(19);
    } else if (name.compare(0, 20, "_bl_ProjectionMatrix") == 0) {
        *matrix = projection;
        rest = name.substr(20);
    } else {
        return false;
    }
    if (rest == "Inverse")
        *matrix = gl_matrix_inverse(*matrix);
    else if (rest == "Transpose")
        *matrix = gl_matrix_transpose(*matrix);
    return rest.empty() || rest == "Inverse" || rest == "Transpose";
}

void store_matrix(gl_program_t *program, const gl_glsl_uniform_t &uniform, int element,
        const gl_matrix_t &matrix) {
    double numbers[16];
    std::copy(matrix.begin(), matrix.end(), numbers);
    gl_uniform_store(program, uniform, element, numbers, 4, 4);
}

/* The matrix that takes a normal to eye space: the transpose of the inverse of the upper
left three by three of the modelview. 01-12-2026 */
void store_normal_matrix(gl_program_t *program, const gl_glsl_uniform_t &uniform) {
    const gl_matrix_t inverse = gl_matrix_inverse(gl_matrix_top(GL_MODELVIEW));
    double numbers[9];
    for (int column = 0; column < 3; column++) {
        for (int row = 0; row < 3; row++)
            numbers[column * 3 + row] = inverse[row * 4 + column];
    }
    gl_uniform_store(program, uniform, 0, numbers, 3, 3);
}

/* Reads a member of the fog; the scale is what the linear fog divides by. 01-12-2026 */
void read_fog(const std::string &member, double numbers[4]) {
    const double start = gl_get(GL_FOG_START), end = gl_get(GL_FOG_END);
    if (member == "scale")
        numbers[0] = end != start ? 1.0 / (end - start) : 0.0;
    else if (const GLenum pname = find_member(FOG_MEMBERS, member))
        gl_read(pname, numbers, 4);
}

/* Reads a member of a light. The two members OpenGL derives are the cosine of the angle of
the spot, and the direction half way between the light and a viewer infinitely far away.
01-12-2026 */
void read_light(int light, const std::string &member, double numbers[4]) {
    if (member == "spotCosCutoff") {
        numbers[0] = cos(gl_get(gl_light_key(light, GL_SPOT_CUTOFF)) * M_PI / 180.0);
    } else if (member == "halfVector") {
        double at[4] = {};
        gl_read(gl_light_key(light, GL_POSITION), at, 4);
        const double length = sqrt(at[0] * at[0] + at[1] * at[1] + at[2] * at[2]);
        const double half[3] = {length > 0 ? at[0] / length : 0, length > 0 ? at[1] / length : 0,
                (length > 0 ? at[2] / length : 0) + 1};
        const double half_length = sqrt(half[0] * half[0] + half[1] * half[1] + half[2] * half[2]);
        for (int i = 0; i < 3; i++)
            numbers[i] = half_length > 0 ? half[i] / half_length : 0;
    } else if (const GLenum pname = find_member(LIGHT_MEMBERS, member)) {
        gl_read(gl_light_key(light, pname), numbers, 4);
    }
}

void read_material(bool back, const std::string &member, double numbers[4]) {
    if (const GLenum pname = find_member(MATERIAL_MEMBERS, member))
        gl_read(gl_material_key(back, pname), numbers, 4);
}

/* Reads the colour a material has before any light: what it emits and what the ambient
light of the scene gives it; its alpha is the one of the diffuse colour. 01-12-2026 */
void read_scene_colour(bool back, double numbers[4]) {
    double emission[4], ambient[4], diffuse[4], scene[4];
    read_material(back, "emission", emission);
    read_material(back, "ambient", ambient);
    read_material(back, "diffuse", diffuse);
    gl_read(GL_LIGHT_MODEL_AMBIENT, scene, 4);
    for (int i = 0; i < 3; i++)
        numbers[i] = emission[i] + ambient[i] * scene[i];
    numbers[3] = diffuse[3];
}

/* Reads a member of the product of a light and a material, each channel multiplied.
01-12-2026 */
void read_light_product(bool back, int light, const std::string &member, double numbers[4]) {
    double of_light[4] = {}, of_material[4] = {};
    read_light(light, member, of_light);
    read_material(back, member, of_material);
    for (int i = 0; i < 4; i++)
        numbers[i] = of_light[i] * of_material[i];
}

/* Reads a member of the numbers of points; the three numbers of the distance are kept under
one constant. 01-12-2026 */
void read_point(const std::string &member, double numbers[4]) {
    const char *const distance[3] = {"distanceConstantAttenuation",
            "distanceLinearAttenuation", "distanceQuadraticAttenuation"};
    double all[3] = {};
    gl_read(GL_POINT_DISTANCE_ATTENUATION, all, 3);
    for (int i = 0; i < 3; i++) {
        if (member == distance[i])
            numbers[0] = all[i];
    }
    if (const GLenum pname = find_member(POINT_MEMBERS, member))
        numbers[0] = gl_get(pname);
}

/* Reads the value of a state uniform that is a member of one of the structs of the old
names. 01-12-2026 */
bool read_member(const state_name_t &name, double numbers[4]) {
    const bool back = name.base.compare(0, 8, "_bl_Back") == 0;
    if (name.base == "_bl_Fog")
        read_fog(name.member, numbers);
    else if (name.base == "_bl_LightSource")
        read_light(name.index, name.member, numbers);
    else if (name.base == "_bl_FrontMaterial" || name.base == "_bl_BackMaterial")
        read_material(back, name.member, numbers);
    else if (name.base == "_bl_LightModel")
        gl_read(GL_LIGHT_MODEL_AMBIENT, numbers, 4);
    else if (name.base == "_bl_FrontLightModelProduct" || name.base == "_bl_BackLightModelProduct")
        read_scene_colour(back, numbers);
    else if (name.base == "_bl_FrontLightProduct" || name.base == "_bl_BackLightProduct")
        read_light_product(back, name.index, name.member, numbers);
    else if (name.base == "_bl_Point")
        read_point(name.member, numbers);
    else
        return false;
    return true;
}

/* Brings one uniform that stands for state of OpenGL up to date. The clip planes of fixed
function are not kept by the layer and stay zero. 01-12-2026 */
void store_state(gl_program_t *program, const gl_glsl_uniform_t &uniform) {
    gl_matrix_t matrix;
    if (state_matrix(uniform.name, &matrix)) {
        store_matrix(program, uniform, 0, matrix);
    } else if (uniform.name == "_bl_NormalMatrix") {
        store_normal_matrix(program, uniform);
    } else if (uniform.name == "_bl_TextureMatrix") {
        for (int unit = 0; unit < uniform.count; unit++)
            store_matrix(program, uniform, unit, gl_matrix_texture((GLuint)unit));
    } else if (uniform.name.find('.') != std::string::npos) {
        double numbers[4] = {};
        if (read_member(split(uniform.name), numbers))
            gl_uniform_store(program, uniform, 0, numbers, 1, 4);
    }
}

} // namespace

gl_frame_bytes_p gl_uniforms_version(gl_program_t *program) {
    for (const gl_glsl_uniform_t &uniform : program->translation->uniforms) {
        if (uniform.state)
            store_state(program, uniform);
    }
    return program->uniform_bytes;
}
