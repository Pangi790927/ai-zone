#ifndef GL_FRAME_PLACED_H
#define GL_FRAME_PLACED_H

/**
 * @file gl_frame_placed.h
 * This header declares what an item of a recorded frame carries when it stands for something
 * bar-like draws itself instead of OpenGL: its ground alone, which is told what each picture
 * of a target takes of it, and its whole scene, which may be seen through a fog. It is a
 * part of gl_frame.h and names neither OpenGL nor Vulkan. 02-12-2026
 */

#include <cstdint>

/* What a picture of colour takes of the ground of bar-like, where the ground is seen: the
colour of the ground, as the values a screen shows, with an alpha of 1; the direction the
ground faces, a vector of length 1 whose three numbers are brought from -1 to 1 into 0 to
1, with an alpha of 1; or four numbers that are the same everywhere. 02-12-2026 */
enum gl_frame_ground_part_t : uint8_t {
    GL_FRAME_GROUND_COLOUR, GL_FRAME_GROUND_NORMAL, GL_FRAME_GROUND_VALUE
};

/* The most pictures of colour that take the ground at once. 02-12-2026 */
const int GL_FRAME_GROUND_PICTURES = 6;

/**
 * gl_frame_ground_t tells what each picture of colour of a target takes of the ground of
 * bar-like: for the first picture and for each further one in their order, a
 * gl_frame_ground_part_t, and the four numbers of a picture whose part is
 * GL_FRAME_GROUND_VALUE. 02-12-2026
 */
struct gl_frame_ground_t {
    uint8_t parts[GL_FRAME_GROUND_PICTURES] = {};
    float values[GL_FRAME_GROUND_PICTURES][4] = {};
};

/**
 * gl_frame_fog_t is a fog that thickens evenly with the distance from the eye, as the fog of
 * fixed function does in its linear mode. A thing is seen in its own colour up to the
 * distance `start`, in the colour of the fog from the distance `end` on, and in between in a
 * mix of the two that changes evenly with the distance. 02-12-2026
 */
struct gl_frame_fog_t {
    float colour[3] = {};  /* The red, green and blue of the fog, as OpenGL writes them. */
    float start = 0;       /* The distance from the eye at which the fog begins. */
    float end = 1;         /* The distance from which on nothing but the fog is seen. */
    /* The matrix that takes a pixel of the picture back to its place before the eye: 16
    numbers, column by column, for a vector of the pixel's place across the picture from -1
    at its left edge to 1 at its right one, its place from -1 at the lowest row OpenGL
    counts to 1 at the highest, its depth from 0 to 1, and 1. The first three numbers of
    the answer, divided by the fourth, are the place, in the units of the two distances.
    02-12-2026 */
    float to_eye[16] = {};
};

#endif
