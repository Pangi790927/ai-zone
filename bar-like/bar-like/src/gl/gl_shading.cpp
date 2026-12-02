/**
 * @file gl_shading.cpp
 * This file answers the OpenGL functions that set what fixed function shades a vertex with:
 * its current colour, the shade model, the fog, the eight lights, the light model and the
 * material. Each value is kept in the model under a constant of its own and is saved by the
 * groups of glPushAttrib that OpenGL names for it. The position of a light and the direction
 * of a spot are brought to eye space by the modelview matrix that is current when they are
 * given, as OpenGL has it. A draw reads these values when it is recorded, through the
 * program that stands for fixed function or through a program of the caller that names them.
 * 01-12-2026
 */

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_shaded.h"

namespace {

void color4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a) {
    gl_set(GL_CURRENT_COLOR, {r, g, b, a});
}

void color3f(GLfloat r, GLfloat g, GLfloat b) { color4f(r, g, b, 1); }
void color3fv(const GLfloat *v) { gl_listed(color4f, v[0], v[1], v[2], 1); }
void color4fv(const GLfloat *v) { gl_listed(color4f, v[0], v[1], v[2], v[3]); }

void color4ub(GLubyte r, GLubyte g, GLubyte b, GLubyte a) {
    color4f(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
}

void color3ub(GLubyte r, GLubyte g, GLubyte b) { color4ub(r, g, b, 255); }
void color4ubv(const GLubyte *v) { gl_listed(color4ub, v[0], v[1], v[2], v[3]); }

void shade_model(GLenum mode) { gl_set(GL_SHADE_MODEL, {(double)mode}); }

/* A fog value is kept under the constant it is set with, which is also the one a query reads
it with. 01-12-2026 */
void fogf(GLenum pname, GLfloat param) { gl_set(pname, {param}); }
void fogi(GLenum pname, GLint param) { gl_set(pname, {(double)param}); }

void fogfv(GLenum pname, const GLfloat *params) {
    if (pname == GL_FOG_COLOR)
        gl_set(pname, {params[0], params[1], params[2], params[3]});
    else
        gl_set(pname, {params[0]});
}

/* Sets one value of a light from up to four numbers. A position goes through the whole
modelview matrix and the direction of a spot through its upper left three by three.
01-12-2026 */
void set_light(GLenum light, GLenum pname, GLfloat x, GLfloat y, GLfloat z, GLfloat w) {
    const GLuint index = light - GL_LIGHT0;
    if (index >= (GLuint)GL_LIGHT_COUNT)
        return;
    const gl_matrix_t &m = gl_matrix_top(GL_MODELVIEW);
    const bool place = pname == GL_POSITION;
    if (place || pname == GL_SPOT_DIRECTION) {
        const double weight = place ? w : 0;
        double moved[4];
        for (int row = 0; row < 4; row++)
            moved[row] = m[row] * x + m[4 + row] * y + m[8 + row] * z + m[12 + row] * weight;
        if (place)
            gl_set(gl_light_key(index, pname), {moved[0], moved[1], moved[2], moved[3]});
        else
            gl_set(gl_light_key(index, pname), {moved[0], moved[1], moved[2]});
    } else if (pname == GL_AMBIENT || pname == GL_DIFFUSE || pname == GL_SPECULAR) {
        gl_set(gl_light_key(index, pname), {x, y, z, w});
    } else {
        gl_set(gl_light_key(index, pname), {x});
    }
}

/* Answers how many numbers a value of a light or of a material has. 01-12-2026 */
int numbers_of(GLenum pname) {
    switch (pname) {
        case GL_AMBIENT: case GL_DIFFUSE: case GL_SPECULAR: case GL_POSITION: case GL_EMISSION:
        case GL_AMBIENT_AND_DIFFUSE:
            return 4;
        case GL_SPOT_DIRECTION: return 3;
    }
    return 1;
}

void lightfv(GLenum light, GLenum pname, const GLfloat *v) {
    const int count = numbers_of(pname);
    gl_listed(set_light, light, pname, v[0], count > 1 ? v[1] : 0, count > 2 ? v[2] : 0,
            count > 3 ? v[3] : 0);
}

void lightf(GLenum light, GLenum pname, GLfloat param) { set_light(light, pname, param, 0, 0, 0); }
void lighti(GLenum light, GLenum pname, GLint param) { lightf(light, pname, (GLfloat)param); }

void set_light_model(GLenum pname, GLfloat x, GLfloat y, GLfloat z, GLfloat w) {
    if (pname == GL_LIGHT_MODEL_AMBIENT)
        gl_set(pname, {x, y, z, w});
    else
        gl_set(pname, {x});
}

void light_modelfv(GLenum pname, const GLfloat *v) {
    const bool four = pname == GL_LIGHT_MODEL_AMBIENT;
    gl_listed(set_light_model, pname, v[0], four ? v[1] : 0, four ? v[2] : 0, four ? v[3] : 0);
}

void light_modelf(GLenum pname, GLfloat param) { set_light_model(pname, param, 0, 0, 0); }
void light_modeli(GLenum pname, GLint param) { light_modelf(pname, (GLfloat)param); }

/* Sets one value of the material of the faces a call names; GL_AMBIENT_AND_DIFFUSE sets
two. 01-12-2026 */
void set_material(GLenum face, GLenum pname, GLfloat x, GLfloat y, GLfloat z, GLfloat w) {
    for (int back = 0; back < 2; back++) {
        if (face != GL_FRONT_AND_BACK && face != (back ? GL_BACK : GL_FRONT))
            continue;
        if (pname == GL_SHININESS) {
            gl_set(gl_material_key(back, pname), {x});
            continue;
        }
        const bool both = pname == GL_AMBIENT_AND_DIFFUSE;
        for (GLenum part : {both ? (GLenum)GL_AMBIENT : pname, both ? (GLenum)GL_DIFFUSE : pname})
            gl_set(gl_material_key(back, part), {x, y, z, w});
    }
}

void materialfv(GLenum face, GLenum pname, const GLfloat *v) {
    const bool four = numbers_of(pname) == 4;
    gl_listed(set_material, face, pname, v[0], four ? v[1] : 0, four ? v[2] : 0,
            four ? v[3] : 0);
}

void materialf(GLenum face, GLenum pname, GLfloat param) {
    set_material(face, pname, param, 0, 0, 0);
}

void materiali(GLenum face, GLenum pname, GLint param) { materialf(face, pname, (GLfloat)param); }

void color_material(GLenum face, GLenum mode) {
    gl_set(GL_COLOR_MATERIAL_FACE, {(double)face});
    gl_set(GL_COLOR_MATERIAL_PARAMETER, {(double)mode});
}

void get_lightfv(GLenum light, GLenum pname, GLfloat *params) {
    gl_read(gl_light_key(light - GL_LIGHT0, pname), params, numbers_of(pname));
}

void get_materialfv(GLenum face, GLenum pname, GLfloat *params) {
    gl_read(gl_material_key(face == GL_BACK, pname), params, numbers_of(pname));
}

/* Gives the lights and the material the values OpenGL starts them with: only the first
light shines, white, from behind the viewer. 01-12-2026 */
void declare_lighting() {
    const GLbitfield group = GL_LIGHTING_BIT;
    for (GLuint light = 0; light < (GLuint)GL_LIGHT_COUNT; light++) {
        const double shine = light == 0 ? 1 : 0;
        gl_state_declare(GL_LIGHT0 + light, group, {0}, true);
        gl_state_declare(gl_light_key(light, GL_AMBIENT), group, {0, 0, 0, 1});
        gl_state_declare(gl_light_key(light, GL_DIFFUSE), group, {shine, shine, shine, 1});
        gl_state_declare(gl_light_key(light, GL_SPECULAR), group, {shine, shine, shine, 1});
        gl_state_declare(gl_light_key(light, GL_POSITION), group, {0, 0, 1, 0});
        gl_state_declare(gl_light_key(light, GL_SPOT_DIRECTION), group, {0, 0, -1});
        gl_state_declare(gl_light_key(light, GL_SPOT_EXPONENT), group, {0});
        gl_state_declare(gl_light_key(light, GL_SPOT_CUTOFF), group, {180});
        gl_state_declare(gl_light_key(light, GL_CONSTANT_ATTENUATION), group, {1});
        gl_state_declare(gl_light_key(light, GL_LINEAR_ATTENUATION), group, {0});
        gl_state_declare(gl_light_key(light, GL_QUADRATIC_ATTENUATION), group, {0});
    }
    for (int back = 0; back < 2; back++) {
        gl_state_declare(gl_material_key(back, GL_AMBIENT), group, {0.2, 0.2, 0.2, 1});
        gl_state_declare(gl_material_key(back, GL_DIFFUSE), group, {0.8, 0.8, 0.8, 1});
        gl_state_declare(gl_material_key(back, GL_SPECULAR), group, {0, 0, 0, 1});
        gl_state_declare(gl_material_key(back, GL_EMISSION), group, {0, 0, 0, 1});
        gl_state_declare(gl_material_key(back, GL_SHININESS), group, {0});
    }
    gl_state_declare(GL_LIGHTING, group, {0}, true);
    gl_state_declare(GL_COLOR_MATERIAL, group, {0}, true);
    gl_state_declare(GL_COLOR_MATERIAL_FACE, group, {GL_FRONT_AND_BACK});
    gl_state_declare(GL_COLOR_MATERIAL_PARAMETER, group, {GL_AMBIENT_AND_DIFFUSE});
    gl_state_declare(GL_LIGHT_MODEL_AMBIENT, group, {0.2, 0.2, 0.2, 1});
    gl_state_declare(GL_LIGHT_MODEL_LOCAL_VIEWER, group, {0});
    gl_state_declare(GL_LIGHT_MODEL_TWO_SIDE, group, {0});
    gl_state_declare(GL_LIGHT_MODEL_COLOR_CONTROL, group, {GL_SINGLE_COLOR});
    gl_state_declare(GL_SHADE_MODEL, group, {GL_SMOOTH});
}

void declare_fog_and_colour() {
    gl_state_declare(GL_FOG, GL_FOG_BIT, {0}, true);
    gl_state_declare(GL_FOG_MODE, GL_FOG_BIT, {GL_EXP});
    gl_state_declare(GL_FOG_START, GL_FOG_BIT, {0});
    gl_state_declare(GL_FOG_END, GL_FOG_BIT, {1});
    gl_state_declare(GL_FOG_DENSITY, GL_FOG_BIT, {1});
    gl_state_declare(GL_FOG_COLOR, GL_FOG_BIT, {0, 0, 0, 0});
    gl_state_declare(GL_CURRENT_COLOR, GL_CURRENT_BIT, {1, 1, 1, 1});
}

void install_lighting() {
    GL_ANSWER(Lightf, lightf);
    GL_ANSWER(Lighti, lighti);
    GL_ANSWER(Lightfv, lightfv);
    GL_ANSWER(LightModelf, light_modelf);
    GL_ANSWER(LightModeli, light_modeli);
    GL_ANSWER(LightModelfv, light_modelfv);
    GL_ANSWER(Materialf, materialf);
    GL_ANSWER(Materiali, materiali);
    GL_ANSWER(Materialfv, materialfv);
    GL_ANSWER(ColorMaterial, color_material);
    GL_ANSWER(GetLightfv, get_lightfv);
    GL_ANSWER(GetMaterialfv, get_materialfv);
}

} // namespace

void gl_install_shading() {
    declare_lighting();
    declare_fog_and_colour();
    GL_ANSWER(Color3f, color3f);
    GL_ANSWER(Color3fv, color3fv);
    GL_ANSWER(Color4f, color4f);
    GL_ANSWER(Color4fv, color4fv);
    GL_ANSWER(Color4ub, color4ub);
    GL_ANSWER(Color3ub, color3ub);
    GL_ANSWER(Color4ubv, color4ubv);
    GL_ANSWER(ShadeModel, shade_model);
    GL_ANSWER(Fogf, fogf);
    GL_ANSWER(Fogi, fogi);
    GL_ANSWER(Fogfv, fogfv);
    install_lighting();
}
