/**
 * @file recoil_ground_textures.cpp
 * This file makes and keeps the textures through which RecoilEngine and the scripts of a game
 * read the ground of bar-like on the card: the heights, the directions the ground faces, the
 * light on it, and plain colours where a picture of the ground is asked for. The heights go
 * to the card as Recoil's own maps give them, so that what a game lays on the ground with a
 * shader lies at the ground's height. It is compiled as a file of RecoilEngine is.
 * 01-12-2026
 */

#include "bar_like_map.h"

#include <algorithm>
#include <cmath>

#include "Map/ReadMap.h"
#include "Rendering/Env/ISky.h"
#include "Rendering/Env/SkyLight.h"
#include "Rendering/Env/SunLighting.h"
#include "Rendering/GL/myGL.h"

#include "recoil_composer/ground_textures.h"

namespace {

/* The colour given for the fine grain of the ground, which Recoil lays over a picture so
that the middle grey changes nothing. 02-12-2026 */
const uint8_t GRAIN_COLOUR[4] = {127, 127, 127, 255};

/* The side, in texels, of a texture of one colour. 01-12-2026 */
const int PLAIN_SIDE = 8;

/* Recoil's own maps make the light on their ground this much dimmer than its sun gives it.
01-12-2026 */
const float SHADE_SCALE = 210.0f / 255.0f;

/* Makes a texture of two dimensions that is read between its texels when it is drawn larger
and is not repeated beyond its edges, as Recoil's own maps make theirs. It stays bound.
01-12-2026 */
void make_texture(MapTexture& texture, int width, int height, GLint kind, GLenum format,
        GLenum type, const void* pixels) {
    texture.SetRawSize(int2(width, height));
    glGenTextures(1, texture.GetIDPtr());
    glBindTexture(GL_TEXTURE_2D, texture.GetID());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, kind, width, height, 0, format, type, pixels);
}

/* Makes a texture of one colour. 01-12-2026 */
void make_plain(MapTexture& texture, const uint8_t colour[4]) {
    std::vector<uint8_t> pixels(PLAIN_SIDE * PLAIN_SIDE * 4);
    for (size_t at = 0; at < pixels.size(); at++)
        pixels[at] = colour[at % 4];
    make_texture(texture, PLAIN_SIDE, PLAIN_SIDE, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE,
            pixels.data());
}

/* Tells OpenGL which channels of the bound texture a shader reads as red, green, blue and
alpha. 01-12-2026 */
void read_channels_as(GLint red, GLint green, GLint blue, GLint alpha) {
    const GLint channels[] = {red, green, blue, alpha};
    glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, channels);
}

/* Answers the direction the ground faces at a corner, as Recoil's own maps count it for
their textures: from the eight corners around it, the ones beyond an edge of the map being
the corners at the edge. 01-12-2026 */
float3 corner_normal(const float* heights, int corners_x, int corners_z, int x, int z) {
    static const int AROUND[8][2] = {{1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0},
            {-1, 1}, {0, 1}};
    const float middle = heights[z * corners_x + x];
    float3 toward[8];
    for (int i = 0; i < 8; i++) {
        const int nx = std::clamp(x + AROUND[i][0], 0, corners_x - 1);
        const int nz = std::clamp(z + AROUND[i][1], 0, corners_z - 1);
        toward[i] = float3((nx - x) * SQUARE_SIZE, heights[nz * corners_x + nx] - middle,
                (nz - z) * SQUARE_SIZE);
    }
    float3 normal;
    for (int i = 0; i < 8; i++)
        normal += toward[i].cross(toward[(i + 1) % 8]);
    return normal.SqLength() > 0.0f ? normal.Normalize() : float3(0.0f, 1.0f, 0.0f);
}

/* Answers the light that falls on ground facing a direction, as a colour of bytes. The
colour is the one Recoil's own maps give ground above water. 01-12-2026 */
void light_on(float normal_x, float normal_z, const float4& sun, uint8_t* colour) {
    const float normal_y = std::sqrt(std::max(0.0f, 1.0f - normal_x * normal_x
            - normal_z * normal_z));
    const float facing = std::max(0.0f, normal_x * sun.x + normal_y * sun.y + normal_z * sun.z);
    for (int channel = 0; channel < 3; channel++) {
        const float light = (sunLighting->groundAmbientColor[channel]
                + sunLighting->groundDiffuseColor[channel] * facing) * SHADE_SCALE;
        colour[channel] = (uint8_t)std::lround(std::clamp(light, 0.0f, 1.0f) * 255.0f);
    }
    colour[3] = 255;
}

} // namespace

void ground_textures_t::create(int corners_along_x, int corners_along_z,
        const float colour[3]) {
    corners_x = corners_along_x;
    corners_z = corners_along_z;
    uint8_t ground_colour[4] = {0, 0, 0, 255};
    for (int channel = 0; channel < 3; channel++)
        ground_colour[channel] = (uint8_t)std::lround(std::clamp(colour[channel], 0.0f, 1.0f)
                * 255.0f);
    normals_xz.assign((size_t)corners_x * corners_z * 2, 0.0f);

    make_texture(heights_texture, corners_x, corners_z, GL_R32F, GL_RED, GL_FLOAT, nullptr);
    read_channels_as(GL_RED, GL_RED, GL_RED, GL_RED);
    make_texture(normals_texture, corners_x, corners_z, GL_RG16F, GL_RG, GL_FLOAT, nullptr);
    read_channels_as(GL_RED, GL_GREEN, GL_GREEN, GL_GREEN);
    make_texture(shading_texture, corners_x, corners_z, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE,
            nullptr);
    make_plain(minimap_texture, ground_colour);
    make_plain(grass_texture, ground_colour);
    make_plain(detail_texture, GRAIN_COLOUR);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void ground_textures_t::follow_heights(const float* heights, const SRectangle& corners) {
    const int width = corners.x2 - corners.x1 + 1;
    const int height = corners.z2 - corners.z1 + 1;
    std::vector<float> part((size_t)width * height);
    for (int z = 0; z < height; z++) {
        const float* row = heights + (corners.z1 + z) * corners_x + corners.x1;
        std::copy(row, row + width, part.begin() + (size_t)z * width);
    }
    glBindTexture(GL_TEXTURE_2D, heights_texture.GetID());
    glTexSubImage2D(GL_TEXTURE_2D, 0, corners.x1, corners.z1, width, height, GL_RED, GL_FLOAT,
            part.data());

    const SRectangle around(std::max(corners.x1 - 1, 0), std::max(corners.z1 - 1, 0),
            std::min(corners.x2 + 1, corners_x - 1), std::min(corners.z2 + 1, corners_z - 1));
    write_normals(heights, around);
    write_shading(around);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void ground_textures_t::follow_sun() {
    write_shading(SRectangle(0, 0, corners_x - 1, corners_z - 1));
    glBindTexture(GL_TEXTURE_2D, 0);
}

/* Counts the directions of a part of the ground from the heights, keeps them, and writes
them into their texture. 01-12-2026 */
void ground_textures_t::write_normals(const float* heights, const SRectangle& corners) {
    const int width = corners.x2 - corners.x1 + 1;
    const int height = corners.z2 - corners.z1 + 1;
    std::vector<float> part((size_t)width * height * 2);
    for (int z = corners.z1; z <= corners.z2; z++) {
        for (int x = corners.x1; x <= corners.x2; x++) {
            const float3 normal = corner_normal(heights, corners_x, corners_z, x, z);
            float* kept = &normals_xz[((size_t)z * corners_x + x) * 2];
            kept[0] = normal.x;
            kept[1] = normal.z;
            std::copy(kept, kept + 2, &part[((size_t)(z - corners.z1) * width
                    + (x - corners.x1)) * 2]);
        }
    }
    glBindTexture(GL_TEXTURE_2D, normals_texture.GetID());
    glTexSubImage2D(GL_TEXTURE_2D, 0, corners.x1, corners.z1, width, height, GL_RG, GL_FLOAT,
            part.data());
}

/* Counts the light on a part of the ground from the kept directions and Recoil's sun, and
writes it into its texture. Before Recoil has a sky, the light is the one of the surroundings
alone. 01-12-2026 */
void ground_textures_t::write_shading(const SRectangle& corners) {
    const auto& sky = ISky::GetSky();
    const float4 sun = sky != nullptr ? sky->GetLight()->GetLightDir() : float4();
    const int width = corners.x2 - corners.x1 + 1;
    const int height = corners.z2 - corners.z1 + 1;
    std::vector<uint8_t> part((size_t)width * height * 4);
    for (int z = corners.z1; z <= corners.z2; z++) {
        for (int x = corners.x1; x <= corners.x2; x++) {
            const float* kept = &normals_xz[((size_t)z * corners_x + x) * 2];
            light_on(kept[0], kept[1], sun, &part[((size_t)(z - corners.z1) * width
                    + (x - corners.x1)) * 4]);
        }
    }
    glBindTexture(GL_TEXTURE_2D, shading_texture.GetID());
    glTexSubImage2D(GL_TEXTURE_2D, 0, corners.x1, corners.z1, width, height, GL_RGBA,
            GL_UNSIGNED_BYTE, part.data());
}

const MapTexture* ground_textures_t::named(uint32_t type) const {
    switch (type) {
        case MAP_BASE_GRASS_TEX: return &grass_texture;
        case MAP_BASE_DETAIL_TEX: return &detail_texture;
        case MAP_BASE_MINIMAP_TEX: return &minimap_texture;
        case MAP_BASE_SHADING_TEX: return &shading_texture;
        case MAP_BASE_NORMALS_TEX: return &normals_texture;
        default: return nullptr;
    }
}

uint32_t ground_textures_t::texture(uint32_t type) const {
    const MapTexture* texture = named(type);
    return texture != nullptr ? texture->GetID() : 0;
}

int2 ground_textures_t::size(uint32_t type) const {
    const MapTexture* texture = named(type);
    return texture != nullptr ? texture->GetSize() : int2(0, 0);
}
