/**
 * @file gl_programs.cpp
 * This file answers what is asked about a linked program: its status, and the uniforms, the
 * uniform and storage blocks and the vertex attributes it has, with their locations. The
 * lists were filled when the program was linked, from its translation, or from a reading of
 * its sources when it could not be translated. 01-12-2026
 */

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_model.h"

namespace {

/* The name under which OpenGL reports a variable: an array is reported by its first element.
01-12-2026 */
std::string reported_name(const gl_variable_t &variable) {
    return variable.size > 1 ? variable.name + "[0]" : variable.name;
}

GLint longest_name(const std::vector<gl_variable_t> &list) {
    size_t longest = 0;
    for (const gl_variable_t &variable : list)
        longest = std::max(longest, reported_name(variable).size() + 1);
    return (GLint)longest;
}

GLint longest_name(const std::vector<std::string> &list) {
    size_t longest = 0;
    for (const std::string &name : list)
        longest = std::max(longest, name.size() + 1);
    return (GLint)longest;
}

/* Copies a name into the memory of the caller, cut to the size the caller has. 01-12-2026 */
void write_name(const std::string &name, GLsizei size, GLsizei *length, GLchar *out) {
    GLsizei written = 0;
    if (out && size > 0) {
        written = std::min<GLsizei>(size - 1, (GLsizei)name.size());
        memcpy(out, name.data(), written);
        out[written] = 0;
    }
    if (length)
        *length = written;
}

void get_programiv(GLuint name, GLenum pname, GLint *params) {
    const gl_program_t *program = gl_find_program(name);
    *params = 0;
    if (!program)
        return;
    switch (pname) {
        case GL_LINK_STATUS: *params = program->linked; break;
        case GL_VALIDATE_STATUS: *params = program->validated; break;
        case GL_DELETE_STATUS: break;
        case GL_INFO_LOG_LENGTH: break;
        case GL_PROGRAM_BINARY_LENGTH: break;
        case GL_TRANSFORM_FEEDBACK_VARYINGS: break;
        case GL_TRANSFORM_FEEDBACK_VARYING_MAX_LENGTH: break;
        case GL_ATTACHED_SHADERS: *params = (GLint)program->shaders.size(); break;
        case GL_ACTIVE_UNIFORMS: *params = (GLint)program->uniforms.size(); break;
        case GL_ACTIVE_UNIFORM_MAX_LENGTH: *params = longest_name(program->uniforms); break;
        case GL_ACTIVE_ATTRIBUTES: *params = (GLint)program->attributes.size(); break;
        case GL_ACTIVE_ATTRIBUTE_MAX_LENGTH: *params = longest_name(program->attributes); break;
        case GL_ACTIVE_UNIFORM_BLOCKS: *params = (GLint)program->uniform_blocks.size(); break;
        case GL_ACTIVE_UNIFORM_BLOCK_MAX_NAME_LENGTH:
            *params = longest_name(program->uniform_blocks);
            break;
        default: gl_note_unanswered("glGetProgramiv", pname);
    }
}

/* Finds the location of a name such as `colour`, `weights[3]` or `lights[2].colour` in a
list of variables, or answers -1 when the list has no such variable or element. Only an index
at the end of the name tells an element. 01-12-2026 */
GLint find_location(const std::vector<gl_variable_t> &list, const GLchar *asked) {
    std::string name = asked;
    GLint element = 0;
    const size_t bracket = name.rfind('[');
    if (bracket != std::string::npos && name.back() == ']') {
        element = atoi(name.c_str() + bracket + 1);
        name.resize(bracket);
    }
    for (const gl_variable_t &variable : list) {
        if (variable.name == name && element >= 0 && element < variable.size)
            return variable.location + element;
    }
    return -1;
}

GLint get_uniform_location(GLuint name, const GLchar *uniform) {
    const gl_program_t *program = gl_find_program(name);
    return program ? find_location(program->uniforms, uniform) : -1;
}

GLint get_attrib_location(GLuint name, const GLchar *attribute) {
    const gl_program_t *program = gl_find_program(name);
    return program ? find_location(program->attributes, attribute) : -1;
}

/* Describes one variable of a list to the caller; an index past the end is answered with an
empty name. 01-12-2026 */
void describe(const std::vector<gl_variable_t> *list, GLuint index, GLsizei buffer_size,
        GLsizei *length, GLint *size, GLenum *type, GLchar *name) {
    if (!list || index >= list->size()) {
        write_name("", buffer_size, length, name);
        return;
    }
    const gl_variable_t &variable = (*list)[index];
    write_name(reported_name(variable), buffer_size, length, name);
    if (size)
        *size = variable.size;
    if (type)
        *type = variable.type;
}

void get_active_uniform(GLuint name, GLuint index, GLsizei buffer_size, GLsizei *length,
        GLint *size, GLenum *type, GLchar *uniform) {
    const gl_program_t *program = gl_find_program(name);
    describe(program ? &program->uniforms : nullptr, index, buffer_size, length, size, type,
            uniform);
}

void get_active_attrib(GLuint name, GLuint index, GLsizei buffer_size, GLsizei *length,
        GLint *size, GLenum *type, GLchar *attribute) {
    const gl_program_t *program = gl_find_program(name);
    describe(program ? &program->attributes : nullptr, index, buffer_size, length, size, type,
            attribute);
}

/* Answers the uniform of the translation that a listed uniform came from, or nullptr for a
program that was not translated. 01-12-2026 */
const gl_glsl_uniform_t *translated_uniform(const gl_program_t &program, const std::string &name) {
    if (!program.translation || !program.translation->translated)
        return nullptr;
    for (const gl_glsl_uniform_t &uniform : program.translation->uniforms) {
        if (uniform.name == name)
            return &uniform;
    }
    return nullptr;
}

void get_active_uniformsiv(GLuint name, GLsizei count, const GLuint *indices, GLenum pname,
        GLint *params) {
    const gl_program_t *program = gl_find_program(name);
    for (GLsizei i = 0; i < count; i++) {
        params[i] = 0;
        if (!program || indices[i] >= program->uniforms.size())
            continue;
        const gl_variable_t &uniform = program->uniforms[indices[i]];
        const gl_glsl_uniform_t *placed = translated_uniform(*program, uniform.name);
        const bool in_block = placed && uniform.block >= 0;
        switch (pname) {
            case GL_UNIFORM_TYPE: params[i] = uniform.type; break;
            case GL_UNIFORM_SIZE: params[i] = uniform.size; break;
            case GL_UNIFORM_BLOCK_INDEX: params[i] = uniform.block; break;
            case GL_UNIFORM_OFFSET: params[i] = in_block ? placed->offset : -1; break;
            case GL_UNIFORM_ARRAY_STRIDE: params[i] = in_block ? placed->array_stride : -1; break;
            case GL_UNIFORM_NAME_LENGTH:
                params[i] = (GLint)reported_name(uniform).size() + 1;
                break;
            default: gl_note_unanswered("glGetActiveUniformsiv", pname);
        }
    }
}

GLuint index_of(const std::vector<std::string> &list, const GLchar *name) {
    const auto found = std::find(list.begin(), list.end(), name);
    return found == list.end() ? GL_INVALID_INDEX : (GLuint)(found - list.begin());
}

GLuint get_uniform_block_index(GLuint name, const GLchar *block) {
    const gl_program_t *program = gl_find_program(name);
    return program ? index_of(program->uniform_blocks, block) : GL_INVALID_INDEX;
}

void uniform_block_binding(GLuint name, GLuint index, GLuint binding) {
    gl_program_t *program = gl_find_program(name);
    if (program && index < program->uniform_blocks.size())
        program->block_bindings[program->uniform_blocks[index]] = binding;
}

void storage_block_binding(GLuint name, GLuint index, GLuint binding) {
    gl_program_t *program = gl_find_program(name);
    if (program && index < program->storage_blocks.size())
        program->block_bindings[program->storage_blocks[index]] = binding;
}

void get_active_uniform_block_name(GLuint name, GLuint index, GLsizei size, GLsizei *length,
        GLchar *block) {
    const gl_program_t *program = gl_find_program(name);
    const bool known = program && index < program->uniform_blocks.size();
    write_name(known ? program->uniform_blocks[index] : "", size, length, block);
}

GLint binding_of(const gl_program_t *program, const std::vector<std::string> &blocks,
        GLuint index) {
    if (index >= blocks.size())
        return 0;
    const auto found = program->block_bindings.find(blocks[index]);
    return found == program->block_bindings.end() ? 0 : (GLint)found->second;
}

/* Answers the bytes a uniform block of a translated program takes, or 0. 01-12-2026 */
GLint block_size(const gl_program_t &program, GLuint index) {
    if (!program.translation || index >= program.uniform_blocks.size())
        return 0;
    for (const gl_glsl_block_t &block : program.translation->blocks) {
        if (!block.storage && block.name == program.uniform_blocks[index])
            return block.size;
    }
    return 0;
}

void get_active_uniform_blockiv(GLuint name, GLuint index, GLenum pname, GLint *params) {
    const gl_program_t *program = gl_find_program(name);
    *params = 0;
    if (program && pname == GL_UNIFORM_BLOCK_BINDING)
        *params = binding_of(program, program->uniform_blocks, index);
    else if (program && pname == GL_UNIFORM_BLOCK_DATA_SIZE)
        *params = block_size(*program, index);
    else
        gl_note_unanswered("glGetActiveUniformBlockiv", pname);
}

/* Answers the location the caller bound an output of the fragment stage to; a location
written in the source is not known here and is answered as 0. 01-12-2026 */
GLint get_frag_data_location(GLuint name, const GLchar *output) {
    const gl_program_t *program = gl_find_program(name);
    if (!program)
        return -1;
    const auto bound = program->bound_outputs.find(output);
    return bound == program->bound_outputs.end() ? 0 : (GLint)bound->second;
}

/* The newer way of asking about a program is answered for its blocks only. 01-12-2026 */
const std::vector<std::string> *blocks_of(const gl_program_t *program, GLenum interface) {
    if (program && interface == GL_UNIFORM_BLOCK)
        return &program->uniform_blocks;
    if (program && interface == GL_SHADER_STORAGE_BLOCK)
        return &program->storage_blocks;
    gl_note_unanswered("glGetProgramInterface", interface);
    return nullptr;
}

void get_program_interfaceiv(GLuint name, GLenum interface, GLenum pname, GLint *params) {
    const std::vector<std::string> *blocks = blocks_of(gl_find_program(name), interface);
    *params = 0;
    if (blocks && pname == GL_ACTIVE_RESOURCES)
        *params = (GLint)blocks->size();
    else if (blocks && pname == GL_MAX_NAME_LENGTH)
        *params = longest_name(*blocks);
}

GLuint get_program_resource_index(GLuint name, GLenum interface, const GLchar *resource) {
    const std::vector<std::string> *blocks = blocks_of(gl_find_program(name), interface);
    return blocks ? index_of(*blocks, resource) : GL_INVALID_INDEX;
}

void get_program_resource_name(GLuint name, GLenum interface, GLuint index, GLsizei size,
        GLsizei *length, GLchar *resource) {
    const std::vector<std::string> *blocks = blocks_of(gl_find_program(name), interface);
    write_name(blocks && index < blocks->size() ? (*blocks)[index] : "", size, length,
            resource);
}

/* Of the properties of a block only the binding is known. 01-12-2026 */
void get_program_resourceiv(GLuint name, GLenum interface, GLuint index, GLsizei count,
        const GLenum *props, GLsizei size, GLsizei *length, GLint *params) {
    const gl_program_t *program = gl_find_program(name);
    const std::vector<std::string> *blocks = blocks_of(program, interface);
    GLsizei written = 0;
    for (; written < count && written < size; written++) {
        params[written] = 0;
        if (blocks && props[written] == GL_BUFFER_BINDING)
            params[written] = binding_of(program, *blocks, index);
        else
            gl_note_unanswered("glGetProgramResourceiv", props[written]);
    }
    if (length)
        *length = written;
}

} // namespace

void gl_install_programs() {
    GL_ANSWER(GetProgramiv, get_programiv);
    GL_ANSWER(GetUniformLocation, get_uniform_location);
    GL_ANSWER(GetAttribLocation, get_attrib_location);
    GL_ANSWER(GetActiveUniform, get_active_uniform);
    GL_ANSWER(GetActiveAttrib, get_active_attrib);
    GL_ANSWER(GetActiveUniformsiv, get_active_uniformsiv);
    GL_ANSWER(GetUniformBlockIndex, get_uniform_block_index);
    GL_ANSWER(UniformBlockBinding, uniform_block_binding);
    GL_ANSWER(ShaderStorageBlockBinding, storage_block_binding);
    GL_ANSWER(GetActiveUniformBlockName, get_active_uniform_block_name);
    GL_ANSWER(GetActiveUniformBlockiv, get_active_uniform_blockiv);
    GL_ANSWER(GetFragDataLocation, get_frag_data_location);
    GL_ANSWER(GetProgramInterfaceiv, get_program_interfaceiv);
    GL_ANSWER(GetProgramResourceIndex, get_program_resource_index);
    GL_ANSWER(GetProgramResourceName, get_program_resource_name);
    GL_ANSWER(GetProgramResourceiv, get_program_resourceiv);
}
