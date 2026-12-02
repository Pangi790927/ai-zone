/**
 * @file gl_test_scenes_shading.cpp
 * This file is test support and no part of the layer's work for RecoilEngine. It holds the
 * scenes that test what fixed function shades with: lighting with a material and normals,
 * the three kinds of fog, and a shader program that reads the lights and the material by
 * their old names. tests/gl/shading.lua knows where each shape must appear and in which
 * colour. 01-12-2026
 */

#include <glad/glad.h>

#include "gl_layer/gl_test_scenes.h"

namespace {

/* Draws a square of 100 pixels with its lower left corner at a place, at a depth, with one
normal for all four corners. 01-12-2026 */
void square(float x, float y, float z, float nx, float ny, float nz) {
    glNormal3f(nx, ny, nz);
    glBegin(GL_QUADS);
    glVertex3f(x, y, z);
    glVertex3f(x + 100, y, z);
    glVertex3f(x + 100, y + 100, z);
    glVertex3f(x, y + 100, z);
    glEnd();
}

/* Lets the depth of the scene reach far enough for a square that is turned out of the plane
of the window. 01-12-2026 */
void deep_projection() {
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, viewport[2], 0, viewport[3], -1000, 1000);
    glMatrixMode(GL_MODELVIEW);
}

/* Squares lit by one light that shines along a direction, with a material that gives back
(1, 0.5, 0.25) of it and no light of the scene. The light shines against the z axis, so a
square whose normal is that axis, at (100, 100), has the full colour of the material, and one
whose normal leans away by a cosine of 0.8, at (250, 100), has 0.8 of it. A square whose
normal is the z axis and that the modelview matrix turns by 60 degrees around the x axis,
around (450, 150), has half of it, because the matrix turns the normal with it. The light is
then given the direction (0, 0.8, 0.6) under a matrix that turns by 90 degrees around the x
axis, which makes it (0, -0.6, 0.8) for the eye: the square at (550, 100) has 0.8. With the
material following the colour of the vertices, a green square at (700, 100) has 0.8 of
green. 01-12-2026 */
void scene_lit() {
    const GLfloat none[] = {0, 0, 0, 1};
    const GLfloat gives_back[] = {1, 0.5f, 0.25f, 1};
    const GLfloat along_z[] = {0, 0, 1, 0};
    const GLfloat leaning[] = {0, 0.8f, 0.6f, 0};
    deep_projection();
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, none);
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, none);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, gives_back);
    glLightfv(GL_LIGHT0, GL_POSITION, along_z);
    square(100, 100, 0, 0, 0, 1);
    square(250, 100, 0, 0, 0.6f, 0.8f);
    glPushMatrix();
    glTranslatef(450, 150, 0);
    glRotatef(60, 1, 0, 0);
    square(-50, -50, 0, 0, 0, 1);
    glPopMatrix();

    glPushMatrix();
    glRotatef(90, 1, 0, 0);
    glLightfv(GL_LIGHT0, GL_POSITION, leaning);
    glPopMatrix();
    square(550, 100, 0, 0, 0, 1);
    glEnable(GL_COLOR_MATERIAL);
    glColor3f(0, 1, 0);
    square(700, 100, 0, 0, 0, 1);
}

/* White squares in a blue fog, each 100 wide at y = 300. With the linear fog from 0 to 1, a
square a quarter of the way in, at x = 100, keeps three quarters of its colour, and one half
way in, at x = 250, keeps half. With the fog that grows by a power, of the density 2, a
square half way in, at x = 400, keeps the share exp(-1); with the fog of the squared power,
a square a quarter of the way in, at x = 550, keeps exp(-0.25). A textured square in the
linear fog, at x = 700, half way in, shows its red texture mixed half with the fog.
01-12-2026 */
void scene_fog() {
    const GLfloat blue[] = {0, 0, 1, 1};
    const unsigned char red[] = {255, 0, 0, 255};
    glEnable(GL_FOG);
    glFogfv(GL_FOG_COLOR, blue);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, 0);
    glFogf(GL_FOG_END, 1);
    glColor3f(1, 1, 1);
    square(100, 300, -0.25f, 0, 0, 1);
    square(250, 300, -0.5f, 0, 0, 1);
    glFogi(GL_FOG_MODE, GL_EXP);
    glFogf(GL_FOG_DENSITY, 2);
    square(400, 300, -0.5f, 0, 0, 1);
    glFogi(GL_FOG_MODE, GL_EXP2);
    square(550, 300, -0.25f, 0, 0, 1);

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, red);
    glEnable(GL_TEXTURE_2D);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    square(700, 300, -0.5f, 0, 0, 1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(1, &texture);
}

const char *const LIGHTS_VERTEX =
        "#version 120\n"
        "void main() { gl_Position = ftransform(); }\n";

/* The colour is what the second light gives a face that looks along the z axis, and on top
of it the colour the material has before any light. 01-12-2026 */
const char *const LIGHTS_FRAGMENT =
        "#version 120\n"
        "void main() {\n"
        "    vec3 to_light = normalize(gl_LightSource[1].position.xyz);\n"
        "    vec3 lit = gl_LightSource[1].diffuse.rgb * gl_FrontMaterial.diffuse.rgb\n"
        "            * max(dot(to_light, vec3(0.0, 0.0, 1.0)), 0.0);\n"
        "    gl_FragColor = vec4(lit + gl_FrontLightModelProduct.sceneColor.rgb, 1.0);\n"
        "}\n";

/* A square at (100, 500), drawn with a program that reads the second light, the material
and their product by the old names. The light is (1, 0.5, 0) and shines from (0, 0.6, 0.8),
the material gives back all of it and emits (0, 0, 0.25), and the scene has no light of its
own: the square is (0.8, 0.4, 0.25). 01-12-2026 */
void scene_program_lights() {
    const GLfloat none[] = {0, 0, 0, 1};
    const GLfloat white[] = {1, 1, 1, 1};
    const GLfloat orange[] = {1, 0.5f, 0, 1};
    const GLfloat emitted[] = {0, 0, 0.25f, 1};
    const GLfloat from[] = {0, 0.6f, 0.8f, 0};
    glLightfv(GL_LIGHT1, GL_DIFFUSE, orange);
    glLightfv(GL_LIGHT1, GL_POSITION, from);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, none);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, white);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emitted);
    const GLuint program = gl_test_program(LIGHTS_VERTEX, LIGHTS_FRAGMENT, nullptr);
    glUseProgram(program);
    square(100, 500, 0, 0, 0, 1);
    glUseProgram(0);
    glDeleteProgram(program);
}

} // namespace

const gl_test_scene_t GL_TEST_SHADING_SCENES[] = {
    {"lit", scene_lit},
    {"fog", scene_fog},
    {"program_lights", scene_program_lights},
};

const int GL_TEST_SHADING_SCENE_COUNT = 3;
