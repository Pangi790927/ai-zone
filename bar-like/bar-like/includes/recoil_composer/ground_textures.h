#ifndef RECOIL_GROUND_TEXTURES_H
#define RECOIL_GROUND_TEXTURES_H

/**
 * @file ground_textures.h
 * This inner header of the bridge declares the textures through which RecoilEngine and the
 * scripts of a game read the ground of bar-like on the card. It is read only by the files of
 * the bridge, which are compiled as Recoil's code is, after Recoil's Map/ReadMap.h.
 * 01-12-2026
 */

#include <vector>

#include "Map/MapTexture.h"
#include "System/Rectangle.h"

/**
 * ground_textures_t holds the textures of a map of bar-like that Recoil's map slot answers
 * with. Three of them follow the heights: the heights themselves, one float for every corner
 * of a square; the direction the ground faces at every corner, as the x and the z of a
 * vector of length 1; and the light that falls on the ground at every corner under Recoil's
 * sun. The ground of bar-like has no picture of itself yet, so the three textures that would
 * show one, the small map, the colour under grass and the fine grain, are each one plain
 * colour: the first two the colour the scene of bar-like fills the ground with, and the
 * third the grey that changes nothing where Recoil lays the grain over a picture.
 * 02-12-2026
 */
class ground_textures_t {
public:
    /**
     * create makes the textures for a map. It is called once, before any other function, by
     * a caller that may call OpenGL at that moment. 02-12-2026
     *
     * @param corners_x, corners_z  How many corners of squares the map has along x and z.
     * @param colour                The colour of the ground: red, green and blue, each from
     *                              0 to 1, as a screen shows it.
     */
    void create(int corners_x, int corners_z, const float colour[3]);

    /**
     * follow_heights writes a part of the heights into the textures, and counts the
     * directions and the light anew there and one corner around it. 01-12-2026
     *
     * @param heights  The height at every corner of the map, row by row along x.
     * @param corners  The part that changed, counted in corners; both its ends are inside.
     */
    void follow_heights(const float *heights, const SRectangle &corners);

    /**
     * follow_sun counts the light on the whole ground anew, after Recoil's sun or the
     * colours of its light changed. 01-12-2026
     */
    void follow_sun();

    /**
     * heights answers the texture of the heights, as Recoil keeps a texture of its map.
     * 01-12-2026
     */
    const MapTexture &heights() const { return heights_texture; }

    /**
     * texture answers the texture Recoil names by one of its numbers for the textures of a
     * map, such as MAP_BASE_NORMALS_TEX. 01-12-2026
     *
     * @return The number OpenGL knows the texture by, or 0 for a texture the ground of
     *         bar-like does not have.
     */
    uint32_t texture(uint32_t type) const;

    /**
     * size answers the width and the height of the texture Recoil names by one of its
     * numbers, in texels; both are 0 for a texture the ground of bar-like does not have.
     * 01-12-2026
     */
    int2 size(uint32_t type) const;

private:
    /* Answers the texture Recoil names by one of its numbers, or null. 01-12-2026 */
    const MapTexture *named(uint32_t type) const;

    void write_normals(const float *heights, const SRectangle &corners);
    void write_shading(const SRectangle &corners);

    int corners_x = 0;
    int corners_z = 0;

    /* The direction at every corner, kept so that the light can be counted anew without the
    heights being walked again: the x and the z of the vector. 01-12-2026 */
    std::vector<float> normals_xz;

    MapTexture heights_texture;
    MapTexture normals_texture;
    MapTexture shading_texture;
    MapTexture minimap_texture;
    MapTexture grass_texture;
    MapTexture detail_texture;
};

#endif
