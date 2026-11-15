#ifndef PORTRAITS_H
#define PORTRAITS_H

/*! @file portraits.h
 * The pictures the game shows for its units and buildings, as OpenGL textures for the viewer.
 *
 * Core: portraits_t, opened on the game's folder with portraits_open(); portraits_texture()
 * answers the texture of a texture file the game names.
 * Detail: the texture files are 32 bit .tga pictures inside the game's .big archives (found by
 * big_archive.h, decoded by stb_image). A file is loaded the first time it is asked for and kept;
 * one that cannot be found or decoded is remembered as missing, so it is tried once.
 * STB_IMAGE_IMPLEMENTATION is the program's to define, in one .cpp, before this header.
 * @date 14-11-2026 */

#include "big_archive.h"

#include "stb_image.h"

#include <GLFW/glfw3.h>

#include <map>
#include <string>
#include <vector>

/*! The game's archives and the textures loaded from them so far. A texture of 0 stands for a
 * file that could not be loaded. @date 14-11-2026 */
struct portraits_t {
    big_index_t archives;
    std::map<std::string, GLuint> textures;
};

/*! Indexes the archives of the game's folder and of its ZH_Generals folder, where the Steam
 * edition keeps the base game's files, and answers how many archives it read.
 * @date 14-11-2026 */
inline int portraits_open(portraits_t &portraits, const std::string &game_dir);

/*! Answers the OpenGL texture of a texture file the game names, or 0 when the archives do not
 * hold it or it is not a picture stb_image reads. It needs the OpenGL context to be current.
 * @date 14-11-2026 */
inline GLuint portraits_texture(portraits_t &portraits, const std::string &file);

/* IMPLEMENTATION:
================================================================================================= */

inline int portraits_open(portraits_t &portraits, const std::string &game_dir) {
    /* Zero Hour's own archives first: of two files of one name the first added stays, and the
    expansion's picture is the one the game shows. 14-11-2026 */
    int read = big_index_add_dir(portraits.archives, game_dir);
    read += big_index_add_dir(portraits.archives, game_dir + "\\ZH_Generals");
    return read;
}

/* Makes a texture of the picture held in the bytes, or answers 0. 14-11-2026 */
inline GLuint portraits_upload(const std::vector<uint8_t> &bytes) {
    int width = 0, height = 0, channels = 0;
    stbi_uc *pixels = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &width, &height,
            &channels, 4);
    if (!pixels)
        return 0;

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    stbi_image_free(pixels);
    return texture;
}

inline GLuint portraits_texture(portraits_t &portraits, const std::string &file) {
    auto it = portraits.textures.find(file);
    if (it != portraits.textures.end())
        return it->second;

    std::vector<uint8_t> bytes;
    GLuint texture = big_read(portraits.archives, file, bytes) ? portraits_upload(bytes) : 0;
    portraits.textures[file] = texture;
    return texture;
}

#endif
