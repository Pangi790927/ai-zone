#ifndef TERRAIN_MAP_H
#define TERRAIN_MAP_H

/*! @file terrain_map.h
 * The map's ground as a topographic picture: tinted by height, with a contour line wherever the
 * ground crosses a level, every fifth line darker.
 *
 * Core: terrain_map_t, drawn from a terrain's heights with terrain_map_draw() and made a
 * texture with terrain_map_upload().
 * Detail: the picture is drawn on the processor, pixel by pixel, a few pixels for each cell of
 * the terrain's grid, north at the top. A pixel's height is read between the four heights
 * around it; a pixel is on a contour when the pixel to its right or the one below it lies in
 * another band of levels. It is a picture and not lines so that the same picture can later be
 * handed to a model, and so that a map with long cliffs costs the same to show as a flat one.
 * @date 15-11-2026 */

#include "world_view.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#define TERRAIN_MAP_PX_PER_CELL     4
#define TERRAIN_MAP_LEVELS          14      /* about how many levels the heights are cut into */
#define TERRAIN_MAP_MAJOR_EVERY     5

/*! A terrain's picture, the levels it was cut at, and the rectangle of the world it covers.
 * The pixels are RGBA, the first row the north edge. @date 15-11-2026 */
struct terrain_map_t {
    int width = 0, height = 0;
    std::vector<uint32_t> pixels;
    GLuint texture = 0;
    float low = 0, high = 0, step = 0;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

/*! Draws the picture of a whole terrain into the map, in place of the one it held. The texture
 * is left as it was: terrain_map_upload() brings it up to date. @date 15-11-2026 */
inline void terrain_map_draw(terrain_map_t &map, const wv_terrain_t &terrain);

/*! Makes the map's picture its OpenGL texture, in place of the old one. It needs the OpenGL
 * context to be current. @date 15-11-2026 */
inline void terrain_map_upload(terrain_map_t &map);

/* IMPLEMENTATION:
================================================================================================= */

/* The height between the grid's crossings, at a place given in cells. 15-11-2026 */
inline float terrain_map_height_at(const wv_terrain_t &terrain, float gx, float gy) {
    int c = std::min((int)gx, terrain.columns - 2), r = std::min((int)gy, terrain.rows - 2);
    float fx = gx - c, fy = gy - r;
    const float *h = &terrain.heights[(size_t)r * terrain.columns + c];
    float south = h[0] + (h[1] - h[0]) * fx;
    float north = h[terrain.columns] + (h[terrain.columns + 1] - h[terrain.columns]) * fx;
    return south + (north - south) * fy;
}

/* The smallest round step that cuts the range into no more than TERRAIN_MAP_LEVELS levels.
15-11-2026 */
inline float terrain_map_step_for(float range) {
    for (float step : {1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 25.0f, 50.0f, 100.0f}) {
        if (range / step <= TERRAIN_MAP_LEVELS)
            return step;
    }
    return 200.0f;
}

/* The colour of the ground at a height, t from 0 at the lowest to 1 at the highest: green low
down, through olive and brown, to a pale grey on top. 15-11-2026 */
inline void terrain_map_tint(float t, float rgb[3]) {
    static const float stops[4][4] = {
        {0.00f, 62, 88, 58}, {0.35f, 104, 118, 72}, {0.65f, 128, 106, 74}, {1.00f, 176, 172, 164},
    };
    int i = t < stops[1][0] ? 0 : (t < stops[2][0] ? 1 : 2);
    float f = (t - stops[i][0]) / (stops[i + 1][0] - stops[i][0]);
    for (int k = 0; k < 3; k++)
        rgb[k] = stops[i][k + 1] + (stops[i + 1][k + 1] - stops[i][k + 1]) * f;
}

inline uint32_t terrain_map_pack(const float rgb[3], float shade) {
    uint32_t r = (uint32_t)(rgb[0] * shade), g = (uint32_t)(rgb[1] * shade);
    uint32_t b = (uint32_t)(rgb[2] * shade);
    return r | (g << 8) | (b << 16) | 0xff000000u;
}

/* Fills in the map's size, levels and rectangle, and answers the height of every pixel.
15-11-2026 */
inline std::vector<float> terrain_map_measure(terrain_map_t &map, const wv_terrain_t &terrain) {
    map.width = (terrain.columns - 1) * TERRAIN_MAP_PX_PER_CELL + 1;
    map.height = (terrain.rows - 1) * TERRAIN_MAP_PX_PER_CELL + 1;
    map.x0 = terrain.x0;
    map.y0 = terrain.y0;
    map.x1 = terrain.x0 + (terrain.columns - 1) * terrain.cell;
    map.y1 = terrain.y0 + (terrain.rows - 1) * terrain.cell;
    auto range = std::minmax_element(terrain.heights.begin(), terrain.heights.end());
    map.low = *range.first;
    map.high = *range.second;
    map.step = terrain_map_step_for(map.high - map.low);

    std::vector<float> heights((size_t)map.width * map.height);
    for (int py = 0; py < map.height; py++) {
        float gy = (float)(map.height - 1 - py) / TERRAIN_MAP_PX_PER_CELL;
        for (int px = 0; px < map.width; px++) {
            heights[(size_t)py * map.width + px] = terrain_map_height_at(terrain,
                    (float)px / TERRAIN_MAP_PX_PER_CELL, gy);
        }
    }
    return heights;
}

/* The shade of a pixel: 1 for plain ground, darker on a contour, darkest on a major one. The
level is the band the pixel lies in; right and below are its neighbours' bands. 15-11-2026 */
inline float terrain_map_shade(int level, int right, int below) {
    if (level == right && level == below)
        return 1.0f;
    int crossed = std::max(level, std::max(right, below));
    return crossed % TERRAIN_MAP_MAJOR_EVERY == 0 ? 0.35f : 0.68f;
}

inline void terrain_map_draw(terrain_map_t &map, const wv_terrain_t &terrain) {
    std::vector<float> heights = terrain_map_measure(map, terrain);
    float range = std::max(map.high - map.low, 1.0f);
    auto level_of = [&](int px, int py) {
        px = std::min(px, map.width - 1);
        py = std::min(py, map.height - 1);
        return (int)std::floor(heights[(size_t)py * map.width + px] / map.step);
    };

    map.pixels.resize(heights.size());
    for (int py = 0; py < map.height; py++) {
        for (int px = 0; px < map.width; px++) {
            float rgb[3];
            terrain_map_tint((heights[(size_t)py * map.width + px] - map.low) / range, rgb);
            float shade = terrain_map_shade(level_of(px, py), level_of(px + 1, py),
                    level_of(px, py + 1));
            map.pixels[(size_t)py * map.width + px] = terrain_map_pack(rgb, shade);
        }
    }
}

inline void terrain_map_upload(terrain_map_t &map) {
    if (map.texture == 0)
        glGenTextures(1, &map.texture);
    glBindTexture(GL_TEXTURE_2D, map.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, map.width, map.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
            map.pixels.data());
}

#endif
