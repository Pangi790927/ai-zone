/**
 * @file gl_framebuffers.cpp
 * This file answers the OpenGL functions of framebuffer and renderbuffer objects. The model
 * keeps what is attached to each framebuffer and the storage of each renderbuffer; a
 * framebuffer is complete when it has an attachment and each of its attachments has an image
 * with a size. Every format is accepted, also for a framebuffer that the drawing does not
 * serve, so that RecoilEngine and the game keep the paths they take on a driver; what they
 * draw into such a framebuffer is left out and counted by gl_targets.cpp. 01-12-2026
 */

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_model.h"

namespace {

/* The framebuffer of the window, which has the name 0. 01-12-2026 */
gl_framebuffer_t window = {{}, {GL_BACK}, GL_BACK};

GLenum binding_of(GLenum target) {
    return target == GL_READ_FRAMEBUFFER ? GL_READ_FRAMEBUFFER_BINDING
            : GL_DRAW_FRAMEBUFFER_BINDING;
}

/* Writes into the state where drawing goes and where reading comes from, which belong to the
bound framebuffers. 01-12-2026 */
void publish_buffers() {
    if (const gl_framebuffer_t *draw = gl_bound_framebuffer(GL_DRAW_FRAMEBUFFER)) {
        gl_set(GL_DRAW_BUFFER, {draw->draw_buffers.empty() ? (double)GL_NONE
                : (double)draw->draw_buffers[0]});
    }
    if (const gl_framebuffer_t *read = gl_bound_framebuffer(GL_READ_FRAMEBUFFER))
        gl_set(GL_READ_BUFFER, {(double)read->read_buffer});
}

void gen_framebuffers(GLsizei count, GLuint *names) {
    for (GLsizei i = 0; i < count; i++)
        names[i] = gl_model.framebuffers.create();
}

/* A name that glGenFramebuffers did not hand out becomes a framebuffer when it is first
bound. 01-12-2026 */
void bind_framebuffer(GLenum target, GLuint name) {
    if (name != 0)
        gl_model.framebuffers.objects[name];
    if (target != GL_READ_FRAMEBUFFER)
        gl_set(GL_DRAW_FRAMEBUFFER_BINDING, {(double)name});
    if (target != GL_DRAW_FRAMEBUFFER)
        gl_set(GL_READ_FRAMEBUFFER_BINDING, {(double)name});
    publish_buffers();
}

/* A deleted framebuffer that was bound leaves the window's framebuffer bound. 01-12-2026 */
void delete_framebuffers(GLsizei count, const GLuint *names) {
    for (GLsizei i = 0; i < count; i++) {
        if (names[i] == 0 || !gl_model.framebuffers.objects.erase(names[i]))
            continue;
        if ((GLuint)gl_get(GL_DRAW_FRAMEBUFFER_BINDING) == names[i])
            gl_set(GL_DRAW_FRAMEBUFFER_BINDING, {0});
        if ((GLuint)gl_get(GL_READ_FRAMEBUFFER_BINDING) == names[i])
            gl_set(GL_READ_FRAMEBUFFER_BINDING, {0});
    }
    publish_buffers();
}

GLboolean is_framebuffer(GLuint name) {
    return gl_model.framebuffers.find(name) != nullptr;
}

/* Puts something at an attachment point of the bound framebuffer; the name 0 empties the
point. The window's framebuffer takes no attachments. 01-12-2026 */
void attach(GLenum target, GLenum point, const gl_attachment_t &attachment) {
    gl_framebuffer_t *framebuffer = gl_bound_framebuffer(target);
    if (!framebuffer || framebuffer == &window)
        return;
    if (attachment.name == 0)
        framebuffer->attachments.erase(point);
    else
        framebuffer->attachments[point] = attachment;
}

void framebuffer_texture(GLenum target, GLenum point, GLuint texture, GLint level) {
    attach(target, point, {GL_TEXTURE, texture, level, 0, 0});
}

void framebuffer_texture_1d(GLenum target, GLenum point, GLenum face, GLuint texture,
        GLint level) {
    attach(target, point, {GL_TEXTURE, texture, level, face, 0});
}

void framebuffer_texture_3d(GLenum target, GLenum point, GLenum face, GLuint texture,
        GLint level, GLint layer) {
    attach(target, point, {GL_TEXTURE, texture, level, face, layer});
}

void framebuffer_texture_layer(GLenum target, GLenum point, GLuint texture, GLint level,
        GLint layer) {
    attach(target, point, {GL_TEXTURE, texture, level, 0, layer});
}

void framebuffer_renderbuffer(GLenum target, GLenum point, GLenum, GLuint renderbuffer) {
    attach(target, point, {GL_RENDERBUFFER, renderbuffer, 0, 0, 0});
}

/* Answers the image that stands at an attachment, or nullptr when its object is gone or has
no such image. An attachment made without naming a face stands for the texture's own target,
and for the first face of a cube. 01-12-2026 */
const gl_image_t *image_of(const gl_attachment_t &attachment) {
    if (attachment.kind == GL_RENDERBUFFER)
        return gl_model.renderbuffers.find(attachment.name);
    const gl_texture_t *texture = gl_model.textures.find(attachment.name);
    if (!texture)
        return nullptr;
    GLenum face = attachment.face ? attachment.face : texture->target;
    if (face == GL_TEXTURE_CUBE_MAP)
        face = GL_TEXTURE_CUBE_MAP_POSITIVE_X;
    const auto found = texture->images.find({face, attachment.level});
    return found == texture->images.end() ? nullptr : &found->second;
}

GLenum check_framebuffer_status(GLenum target) {
    const gl_framebuffer_t *framebuffer = gl_bound_framebuffer(target);
    if (!framebuffer)
        return GL_FRAMEBUFFER_UNDEFINED;
    if (framebuffer == &window)
        return GL_FRAMEBUFFER_COMPLETE;
    if (framebuffer->attachments.empty())
        return GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT;
    for (const auto &[point, attachment] : framebuffer->attachments) {
        const gl_image_t *image = image_of(attachment);
        if (!image || image->width <= 0 || image->height <= 0)
            return GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT;
    }
    return GL_FRAMEBUFFER_COMPLETE;
}

void get_attachment_parameteriv(GLenum target, GLenum point, GLenum pname, GLint *params) {
    const gl_framebuffer_t *framebuffer = gl_bound_framebuffer(target);
    gl_attachment_t attachment;
    if (framebuffer && framebuffer->attachments.count(point))
        attachment = framebuffer->attachments.at(point);
    switch (pname) {
        case GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE: *params = attachment.kind; break;
        case GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME: *params = attachment.name; break;
        case GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LEVEL: *params = attachment.level; break;
        case GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_CUBE_MAP_FACE: *params = attachment.face; break;
        case GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LAYER: *params = attachment.layer; break;
        default:
            *params = 0;
            gl_note_unanswered("glGetFramebufferAttachmentParameteriv", pname);
    }
}

/* A framebuffer has the samples of the images attached to it; the first attachment is asked.
The window's framebuffer has one sample for a pixel. 01-12-2026 */
GLsizei samples_of(const gl_framebuffer_t *framebuffer) {
    if (!framebuffer || framebuffer->attachments.empty())
        return 0;
    const gl_image_t *image = image_of(framebuffer->attachments.begin()->second);
    return image ? image->samples : 0;
}

void get_framebuffer_parameteriv(GLenum target, GLenum pname, GLint *params) {
    const GLsizei samples = samples_of(gl_bound_framebuffer(target));
    *params = 0;
    if (pname == GL_SAMPLES)
        *params = samples;
    else if (pname == GL_SAMPLE_BUFFERS)
        *params = samples > 0;
    else
        gl_note_unanswered("glGetFramebufferParameteriv", pname);
}

void draw_buffers(GLsizei count, const GLenum *buffers) {
    if (gl_framebuffer_t *framebuffer = gl_bound_framebuffer(GL_DRAW_FRAMEBUFFER))
        framebuffer->draw_buffers.assign(buffers, buffers + count);
    publish_buffers();
}

void draw_buffer(GLenum buffer) { draw_buffers(1, &buffer); }

void read_buffer(GLenum buffer) {
    if (gl_framebuffer_t *framebuffer = gl_bound_framebuffer(GL_READ_FRAMEBUFFER))
        framebuffer->read_buffer = buffer;
    publish_buffers();
}

void gen_renderbuffers(GLsizei count, GLuint *names) {
    for (GLsizei i = 0; i < count; i++)
        names[i] = gl_model.renderbuffers.create();
}

void delete_renderbuffers(GLsizei count, const GLuint *names) {
    for (GLsizei i = 0; i < count; i++) {
        if (names[i] != 0 && gl_model.renderbuffers.objects.erase(names[i])
                && (GLuint)gl_get(GL_RENDERBUFFER_BINDING) == names[i])
            gl_set(GL_RENDERBUFFER_BINDING, {0});
    }
}

GLboolean is_renderbuffer(GLuint name) {
    return gl_model.renderbuffers.find(name) != nullptr;
}

void bind_renderbuffer(GLenum, GLuint name) {
    if (name != 0)
        gl_model.renderbuffers.objects[name];
    gl_set(GL_RENDERBUFFER_BINDING, {(double)name});
}

gl_image_t *bound_renderbuffer() {
    return gl_model.renderbuffers.find((GLuint)gl_get(GL_RENDERBUFFER_BINDING));
}

void renderbuffer_storage_multisample(GLenum, GLsizei samples, GLenum format, GLsizei width,
        GLsizei height) {
    if (gl_image_t *renderbuffer = bound_renderbuffer())
        *renderbuffer = {width, height, 1, format, samples, 0, nullptr};
}

void renderbuffer_storage(GLenum target, GLenum format, GLsizei width, GLsizei height) {
    renderbuffer_storage_multisample(target, 0, format, width, height);
}

void get_renderbuffer_parameteriv(GLenum, GLenum pname, GLint *params) {
    const gl_image_t *renderbuffer = bound_renderbuffer();
    *params = 0;
    if (!renderbuffer)
        return;
    switch (pname) {
        case GL_RENDERBUFFER_WIDTH: *params = renderbuffer->width; break;
        case GL_RENDERBUFFER_HEIGHT: *params = renderbuffer->height; break;
        case GL_RENDERBUFFER_INTERNAL_FORMAT: *params = renderbuffer->internal_format; break;
        case GL_RENDERBUFFER_SAMPLES: *params = renderbuffer->samples; break;
        default: gl_note_unanswered("glGetRenderbufferParameteriv", pname);
    }
}

} // namespace

gl_framebuffer_t *gl_bound_framebuffer(GLenum target) {
    const GLuint name = (GLuint)gl_get(binding_of(target));
    return name == 0 ? &window : gl_model.framebuffers.find(name);
}

void gl_install_framebuffers() {
    publish_buffers();
    GL_ANSWER(GenFramebuffers, gen_framebuffers);
    GL_ANSWER(BindFramebuffer, bind_framebuffer);
    GL_ANSWER(DeleteFramebuffers, delete_framebuffers);
    GL_ANSWER(IsFramebuffer, is_framebuffer);
    GL_ANSWER(FramebufferTexture, framebuffer_texture);
    GL_ANSWER(FramebufferTexture1D, framebuffer_texture_1d);
    GL_ANSWER(FramebufferTexture2D, framebuffer_texture_1d);
    GL_ANSWER(FramebufferTexture3D, framebuffer_texture_3d);
    GL_ANSWER(FramebufferTextureLayer, framebuffer_texture_layer);
    GL_ANSWER(FramebufferRenderbuffer, framebuffer_renderbuffer);
    GL_ANSWER(CheckFramebufferStatus, check_framebuffer_status);
    GL_ANSWER(GetFramebufferAttachmentParameteriv, get_attachment_parameteriv);
    GL_ANSWER(GetFramebufferParameteriv, get_framebuffer_parameteriv);
    GL_ANSWER(DrawBuffers, draw_buffers);
    GL_ANSWER(DrawBuffer, draw_buffer);
    GL_ANSWER(ReadBuffer, read_buffer);
    GL_ANSWER(GenRenderbuffers, gen_renderbuffers);
    GL_ANSWER(DeleteRenderbuffers, delete_renderbuffers);
    GL_ANSWER(IsRenderbuffer, is_renderbuffer);
    GL_ANSWER(BindRenderbuffer, bind_renderbuffer);
    GL_ANSWER(RenderbufferStorage, renderbuffer_storage);
    GL_ANSWER(RenderbufferStorageMultisample, renderbuffer_storage_multisample);
    GL_ANSWER(GetRenderbufferParameteriv, get_renderbuffer_parameteriv);
}
