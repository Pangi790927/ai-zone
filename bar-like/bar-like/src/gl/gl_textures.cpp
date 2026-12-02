/**
 * @file gl_textures.cpp
 * This file answers the OpenGL functions of texture objects. The model keeps, for every image
 * of a texture, its size and its format, and the parameters set on the texture; these are what
 * RecoilEngine reads back. The pixels of a 2D texture, of a 3D texture and of the faces of a
 * cube are kept by gl_pixels.cpp, which the functions here hand them to.
 * 01-12-2026
 */

#include <algorithm>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_pixels.h"

namespace {

const GLenum CUBE_FACES[] = {GL_TEXTURE_CUBE_MAP_POSITIVE_X, GL_TEXTURE_CUBE_MAP_NEGATIVE_X,
        GL_TEXTURE_CUBE_MAP_POSITIVE_Y, GL_TEXTURE_CUBE_MAP_NEGATIVE_Y,
        GL_TEXTURE_CUBE_MAP_POSITIVE_Z, GL_TEXTURE_CUBE_MAP_NEGATIVE_Z};

bool is_cube_face(GLenum target) {
    return target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X && target <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z;
}

/* A proxy target takes the size and format of an image without making one, so that the caller
can ask whether such an image could be made. One texture of the layer stands behind all proxy
targets, and every image is accepted. 01-12-2026 */
gl_texture_t proxy_texture;

bool is_proxy(GLenum target) {
    return target == GL_PROXY_TEXTURE_1D || target == GL_PROXY_TEXTURE_2D
            || target == GL_PROXY_TEXTURE_3D || target == GL_PROXY_TEXTURE_CUBE_MAP
            || target == GL_PROXY_TEXTURE_RECTANGLE || target == GL_PROXY_TEXTURE_2D_ARRAY;
}

GLuint active_unit() {
    return (GLuint)gl_get(GL_ACTIVE_TEXTURE) - GL_TEXTURE0;
}

/* A name that glGenTextures did not hand out becomes a texture when it is first bound, which
the compatibility profile allows. 01-12-2026 */
void bind_texture(GLenum target, GLuint texture) {
    gl_model.bound_textures[{active_unit(), target}] = texture;
    if (texture == 0)
        return;
    gl_texture_t &bound = gl_model.textures.objects[texture];
    if (bound.target == 0)
        bound.target = target;
}

void gen_textures(GLsizei count, GLuint *names) {
    for (GLsizei i = 0; i < count; i++)
        names[i] = gl_model.textures.create();
}

/* A deleted texture is no longer bound to any unit. 01-12-2026 */
void delete_textures(GLsizei count, const GLuint *names) {
    for (GLsizei i = 0; i < count; i++) {
        if (names[i] == 0 || !gl_model.textures.objects.erase(names[i]))
            continue;
        for (auto &[place, bound] : gl_model.bound_textures) {
            if (bound == names[i])
                bound = 0;
        }
    }
}

GLboolean is_texture(GLuint texture) {
    return gl_model.textures.find(texture) != nullptr;
}

/* Writes the size and format of one image of the texture bound to a target. 01-12-2026 */
void set_image(GLenum target, GLint level, const gl_image_t &image) {
    if (gl_texture_t *texture = gl_bound_texture(target))
        texture->images[{target, level}] = image;
}

void tex_image_1d(GLenum target, GLint level, GLint format, GLsizei width, GLint, GLenum,
        GLenum, const void *) {
    set_image(target, level, {width, 1, 1, (GLenum)format, 0, 0});
}

/* Answers whether the layer keeps the pixels of an image: of a 2D or a 3D texture and of a
face of a cube. `layer` gets the number of the face, and 0 otherwise. 01-12-2026 */
bool keeps_pixels(GLenum target, int *layer) {
    *layer = is_cube_face(target) ? (int)(target - GL_TEXTURE_CUBE_MAP_POSITIVE_X) : 0;
    return target == GL_TEXTURE_2D || target == GL_TEXTURE_3D || is_cube_face(target);
}

void tex_image_2d(GLenum target, GLint level, GLint internal, GLsizei width, GLsizei height,
        GLint, GLenum format, GLenum type, const void *data) {
    set_image(target, level, {width, height, 1, (GLenum)internal, 0, 0});
    gl_texture_t *texture = gl_bound_texture(target);
    int layer = 0;
    if (texture && level == 0 && target != GL_TEXTURE_3D && keeps_pixels(target, &layer))
        gl_pixels_store(texture, (GLenum)internal, layer, format, type, data);
}

void tex_image_3d(GLenum target, GLint level, GLint internal, GLsizei width, GLsizei height,
        GLsizei depth, GLint, GLenum format, GLenum type, const void *data) {
    set_image(target, level, {width, height, depth, (GLenum)internal, 0, 0});
    gl_texture_t *texture = gl_bound_texture(target);
    int layer = 0;
    if (texture && level == 0 && target == GL_TEXTURE_3D && keeps_pixels(target, &layer))
        gl_pixels_store(texture, (GLenum)internal, layer, format, type, data);
}

void tex_image_2d_multisample(GLenum target, GLsizei samples, GLenum format, GLsizei width,
        GLsizei height, GLboolean) {
    set_image(target, 0, {width, height, 1, format, samples, 0});
}

void compressed_tex_image_2d(GLenum target, GLint level, GLenum format, GLsizei width,
        GLsizei height, GLint, GLsizei size, const void *data) {
    set_image(target, level, {width, height, 1, format, 0, size});
    gl_texture_t *texture = gl_bound_texture(target);
    int layer = 0;
    if (texture && target != GL_TEXTURE_3D && keeps_pixels(target, &layer))
        gl_pixels_store_compressed(texture, format, layer, level, data, (size_t)size);
}

void compressed_tex_image_3d(GLenum target, GLint level, GLenum format, GLsizei width,
        GLsizei height, GLsizei depth, GLint, GLsizei size, const void *) {
    set_image(target, level, {width, height, depth, format, 0, size});
}

/* Writes one level of a texture; a cube gets the level on each of its six faces. 01-12-2026 */
void set_level(GLenum target, GLint level, const gl_image_t &image) {
    if (target != GL_TEXTURE_CUBE_MAP) {
        set_image(target, level, image);
        return;
    }
    for (GLenum face : CUBE_FACES)
        set_image(face, level, image);
}

/* Writes a chain of levels, each half as large as the one before. The layers of an array do
not shrink; the depth of a 3D texture does. 01-12-2026 */
void set_levels(GLenum target, GLsizei levels, gl_image_t image) {
    for (GLint level = 0; level < levels; level++) {
        set_level(target, level, image);
        /* Only the first level can have a picture on the card. 01-12-2026 */
        image.surface = nullptr;
        image.width = std::max(1, image.width / 2);
        if (target != GL_TEXTURE_1D_ARRAY)
            image.height = std::max(1, image.height / 2);
        if (target == GL_TEXTURE_3D)
            image.depth = std::max(1, image.depth / 2);
    }
}

void tex_storage_1d(GLenum target, GLsizei levels, GLenum format, GLsizei width) {
    set_levels(target, levels, {width, 1, 1, format, 0, 0});
}

void tex_storage_2d(GLenum target, GLsizei levels, GLenum format, GLsizei width,
        GLsizei height) {
    set_levels(target, levels, {width, height, 1, format, 0, 0});
    gl_texture_t *texture = gl_bound_texture(target);
    if (texture && (target == GL_TEXTURE_2D || target == GL_TEXTURE_CUBE_MAP))
        gl_pixels_empty(texture, format);
}

/* Copies a rectangle of the framebuffer that is read from into the first level of the 2D
texture bound to a target; a copy into any other image is left out and counted. 01-12-2026 */
void copy_tex_sub_image_2d(GLenum target, GLint level, GLint x_offset, GLint y_offset, GLint x,
        GLint y, GLsizei width, GLsizei height) {
    gl_texture_t *texture = gl_bound_texture(target);
    if (!texture || !gl_is_first_level_2d(target, level)) {
        gl_record_drop(GL_FRAME_DROP_COPY);
        return;
    }
    gl_record_copy_to_texture(texture, x, y, width, height, x_offset, y_offset);
}

/* Gives the image anew, without pixels, and then fills it by the same copy. 01-12-2026 */
void copy_tex_image_2d(GLenum target, GLint level, GLenum format, GLint x, GLint y,
        GLsizei width, GLsizei height, GLint) {
    set_image(target, level, {width, height, 1, format, 0, 0});
    gl_texture_t *texture = gl_bound_texture(target);
    if (texture && gl_is_first_level_2d(target, level))
        gl_pixels_empty(texture, format);
    copy_tex_sub_image_2d(target, level, 0, 0, x, y, width, height);
}

/* A value of the texture environment belongs to the active texture unit; the model keeps the
ones set for the target GL_TEXTURE_ENV, of which the drawing reads the texture function.
01-12-2026 */
void tex_envf(GLenum target, GLenum pname, GLfloat param) {
    if (target == GL_TEXTURE_ENV)
        gl_set(gl_texture_key(pname, active_unit()), {param});
}

void tex_envi(GLenum target, GLenum pname, GLint param) {
    tex_envf(target, pname, (GLfloat)param);
}

void tex_storage_3d(GLenum target, GLsizei levels, GLenum format, GLsizei width,
        GLsizei height, GLsizei depth) {
    set_levels(target, levels, {width, height, depth, format, 0, 0});
    gl_texture_t *texture = gl_bound_texture(target);
    if (texture && target == GL_TEXTURE_3D)
        gl_pixels_empty(texture, format);
}

/* Gives the texture every smaller level down to one pixel, as the making of mipmaps does. A
texture with a picture of colour on the card has an item recorded that makes the levels of
the picture from its first; the levels of a picture of depth are not made, which is counted.
The pixels the layer keeps get their smaller levels from the renderer when they are drawn
with. 01-12-2026 */
void generate_mipmap(GLenum target) {
    gl_texture_t *texture = gl_bound_texture(target);
    if (!texture)
        return;
    const GLenum first = target == GL_TEXTURE_CUBE_MAP ? CUBE_FACES[0] : target;
    auto base = texture->images.find({first, 0});
    if (base == texture->images.end())
        return;
    const gl_image_t image = base->second;
    if (image.surface && image.surface->depth_stencil) {
        gl_record_drop(GL_FRAME_DROP_MIPMAP);
    } else if (image.surface) {
        gl_frame_item_t item;
        item.kind = GL_FRAME_LEVELS;
        item.colour = image.surface;
        gl_frame_recording().items.push_back(std::move(item));
        texture->levels_drawn = true;
    }
    GLsizei largest = std::max(image.width, image.height);
    if (target == GL_TEXTURE_3D)
        largest = std::max(largest, image.depth);
    GLsizei levels = 1;
    while ((largest >> levels) > 0)
        levels++;
    set_levels(target, levels, image);
}

void tex_parameterf(GLenum target, GLenum pname, GLfloat param) {
    if (gl_texture_t *texture = gl_bound_texture(target))
        texture->params[pname] = {1, {param}};
}

void tex_parameteri(GLenum target, GLenum pname, GLint param) {
    tex_parameterf(target, pname, (GLfloat)param);
}

/* The border colour has four numbers, and so has the swizzle of all four channels, which is
kept as the four parameters of the single channels; every other parameter has one number.
01-12-2026 */
void tex_parameterfv(GLenum target, GLenum pname, const GLfloat *params) {
    gl_texture_t *texture = gl_bound_texture(target);
    if (!texture)
        return;
    if (pname == GL_TEXTURE_BORDER_COLOR)
        texture->params[pname] = {4, {params[0], params[1], params[2], params[3]}};
    else if (pname != GL_TEXTURE_SWIZZLE_RGBA)
        texture->params[pname] = {1, {params[0]}};
    for (int i = 0; pname == GL_TEXTURE_SWIZZLE_RGBA && i < 4; i++)
        texture->params[GL_TEXTURE_SWIZZLE_R + i] = {1, {params[i]}};
}

void tex_parameteriv(GLenum target, GLenum pname, const GLint *params) {
    const bool four = pname == GL_TEXTURE_BORDER_COLOR || pname == GL_TEXTURE_SWIZZLE_RGBA;
    const GLfloat floats[4] = {(GLfloat)params[0], four ? (GLfloat)params[1] : 0,
            four ? (GLfloat)params[2] : 0, four ? (GLfloat)params[3] : 0};
    tex_parameterfv(target, pname, floats);
}

/* Reads a parameter of the bound texture; one that was never set is answered with a zero and
remembered as not answered. 01-12-2026 */
gl_value_t read_parameter(const char *question, GLenum target, GLenum pname) {
    gl_texture_t *texture = gl_bound_texture(target);
    if (texture) {
        if (auto found = texture->params.find(pname); found != texture->params.end())
            return found->second;
    }
    gl_note_unanswered(question, pname);
    return {1, {0}};
}

void get_tex_parameteriv(GLenum target, GLenum pname, GLint *params) {
    const gl_value_t value = read_parameter("glGetTexParameteriv", target, pname);
    for (int i = 0; i < value.count; i++)
        params[i] = (GLint)value.v[i];
}

void get_tex_parameterfv(GLenum target, GLenum pname, GLfloat *params) {
    const gl_value_t value = read_parameter("glGetTexParameterfv", target, pname);
    for (int i = 0; i < value.count; i++)
        params[i] = (GLfloat)value.v[i];
}

void get_tex_level_parameteriv(GLenum target, GLint level, GLenum pname, GLint *params) {
    *params = 0;
    gl_texture_t *texture = gl_bound_texture(target);
    if (!texture)
        return;
    auto found = texture->images.find({target, level});
    if (found == texture->images.end())
        return;
    const gl_image_t &image = found->second;
    switch (pname) {
        case GL_TEXTURE_WIDTH: *params = image.width; break;
        case GL_TEXTURE_HEIGHT: *params = image.height; break;
        case GL_TEXTURE_DEPTH: *params = image.depth; break;
        case GL_TEXTURE_INTERNAL_FORMAT: *params = image.internal_format; break;
        case GL_TEXTURE_SAMPLES: *params = image.samples; break;
        case GL_TEXTURE_COMPRESSED: *params = image.compressed_size > 0; break;
        case GL_TEXTURE_COMPRESSED_IMAGE_SIZE: *params = image.compressed_size; break;
        default: gl_note_unanswered("glGetTexLevelParameteriv", pname);
    }
}

} // namespace

gl_texture_t *gl_bound_texture(GLenum target) {
    if (is_proxy(target))
        return &proxy_texture;
    const GLenum binding = is_cube_face(target) ? (GLenum)GL_TEXTURE_CUBE_MAP : target;
    auto bound = gl_model.bound_textures.find({active_unit(), binding});
    if (bound == gl_model.bound_textures.end())
        return nullptr;
    return gl_model.textures.find(bound->second);
}

void gl_install_textures() {
    GL_ANSWER(BindTexture, bind_texture);
    GL_ANSWER(GenTextures, gen_textures);
    GL_ANSWER(DeleteTextures, delete_textures);
    GL_ANSWER(IsTexture, is_texture);
    GL_ANSWER(TexImage1D, tex_image_1d);
    GL_ANSWER(TexImage2D, tex_image_2d);
    GL_ANSWER(TexImage3D, tex_image_3d);
    GL_ANSWER(TexImage2DMultisample, tex_image_2d_multisample);
    GL_ANSWER(CompressedTexImage2D, compressed_tex_image_2d);
    GL_ANSWER(CompressedTexImage3D, compressed_tex_image_3d);
    GL_ANSWER(TexStorage1D, tex_storage_1d);
    GL_ANSWER(TexStorage2D, tex_storage_2d);
    GL_ANSWER(TexStorage3D, tex_storage_3d);
    GL_ANSWER(GenerateMipmap, generate_mipmap);
    GL_ANSWER(TexParameterf, tex_parameterf);
    GL_ANSWER(TexParameteri, tex_parameteri);
    GL_ANSWER(TexParameterfv, tex_parameterfv);
    GL_ANSWER(TexParameteriv, tex_parameteriv);
    GL_ANSWER(GetTexParameteriv, get_tex_parameteriv);
    GL_ANSWER(GetTexParameterfv, get_tex_parameterfv);
    GL_ANSWER(GetTexLevelParameteriv, get_tex_level_parameteriv);
    GL_ANSWER(CopyTexSubImage2D, copy_tex_sub_image_2d);
    GL_ANSWER(CopyTexImage2D, copy_tex_image_2d);
    GL_ANSWER(TexEnvf, tex_envf);
    GL_ANSWER(TexEnvi, tex_envi);
}
