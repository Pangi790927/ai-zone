/**
 * @file gl_shaders.cpp
 * This file answers the OpenGL functions of shader and program objects. A shader keeps its
 * source and always reports that it compiled, with an empty log. Linking a program hands the
 * sources of its shaders to the translator of src/gl_glsl/, which makes of them what the
 * renderer draws with. A program always reports that it linked, also when the translator
 * could not take it: the sources are written for a driver that would link them, and
 * RecoilEngine and the game then go on as they do on a driver; the draws of such a program
 * are left out and counted, and the reason is logged once. The file src/gl/gl_programs.cpp
 * answers what is asked about a linked program. 01-12-2026
 */

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>

#include "gl_layer.h"
#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_shaded.h"

gl_program_t *gl_find_program(GLuint name) {
    auto found = gl_model.programs.find(name);
    return found == gl_model.programs.end() ? nullptr : &found->second;
}

namespace {

/* How many links were asked for, how many of them the translator took, and how often it
gave each reason for refusing one. 01-12-2026 */
uint64_t links = 0;
uint64_t translated_links = 0;
std::map<std::string, uint64_t> refusals;

/* The time all translations took together, in seconds. 01-12-2026 */
double translating = 0;

GLuint create_shader(GLenum type) {
    const GLuint name = gl_model.shaders.create();
    gl_model.shaders.find(name)->type = type;
    return name;
}

/* Shaders and programs take their names from one counter, as OpenGL has it. 01-12-2026 */
GLuint create_program() {
    const GLuint name = gl_model.shaders.next++;
    gl_model.programs[name];
    return name;
}

bool is_attached(GLuint shader) {
    for (const auto &[name, program] : gl_model.programs) {
        if (std::find(program.shaders.begin(), program.shaders.end(), shader)
                != program.shaders.end())
            return true;
    }
    return false;
}

/* Lets a shader go that was deleted and that no program has attached any more. 01-12-2026 */
void release_shader(GLuint name) {
    const gl_shader_t *shader = gl_model.shaders.find(name);
    if (shader && shader->deleted && !is_attached(name))
        gl_model.shaders.objects.erase(name);
}

/* A shader that a program has attached lives on until it is detached. 01-12-2026 */
void delete_shader(GLuint name) {
    if (gl_shader_t *shader = gl_model.shaders.find(name)) {
        shader->deleted = true;
        release_shader(name);
    }
}

void delete_program(GLuint name) {
    gl_program_t *program = gl_find_program(name);
    if (!program)
        return;
    const std::vector<GLuint> shaders = program->shaders;
    gl_model.programs.erase(name);
    for (GLuint shader : shaders)
        release_shader(shader);
    if ((GLuint)gl_get(GL_CURRENT_PROGRAM) == name)
        gl_set(GL_CURRENT_PROGRAM, {0});
}

GLboolean is_shader(GLuint shader) { return gl_model.shaders.find(shader) != nullptr; }
GLboolean is_program(GLuint program) { return gl_find_program(program) != nullptr; }

/* The pieces of the source are joined; a piece without a length ends at its zero byte.
01-12-2026 */
void shader_source(GLuint name, GLsizei count, const GLchar *const *strings,
        const GLint *lengths) {
    gl_shader_t *shader = gl_model.shaders.find(name);
    if (!shader)
        return;
    shader->source.clear();
    for (GLsizei i = 0; i < count; i++) {
        if (lengths && lengths[i] >= 0)
            shader->source.append(strings[i], lengths[i]);
        else
            shader->source.append(strings[i]);
    }
    shader->compiled = false;
}

void compile_shader(GLuint name) {
    if (gl_shader_t *shader = gl_model.shaders.find(name))
        shader->compiled = true;
}

void get_shaderiv(GLuint name, GLenum pname, GLint *params) {
    const gl_shader_t *shader = gl_model.shaders.find(name);
    *params = 0;
    if (!shader)
        return;
    switch (pname) {
        case GL_SHADER_TYPE: *params = shader->type; break;
        case GL_COMPILE_STATUS: *params = shader->compiled; break;
        case GL_DELETE_STATUS: *params = shader->deleted; break;
        case GL_INFO_LOG_LENGTH: break;
        case GL_SHADER_SOURCE_LENGTH: *params = (GLint)shader->source.size() + 1; break;
        default: gl_note_unanswered("glGetShaderiv", pname);
    }
}

/* The log of a shader or a program is empty: what the translator has to say goes to the log
of bar-like, not to the caller, who is told that all went well. 01-12-2026 */
void get_info_log(GLuint, GLsizei size, GLsizei *length, GLchar *log) {
    if (length)
        *length = 0;
    if (log && size > 0)
        log[0] = 0;
}

void attach_shader(GLuint name, GLuint shader) {
    gl_program_t *program = gl_find_program(name);
    if (program && std::find(program->shaders.begin(), program->shaders.end(), shader)
            == program->shaders.end())
        program->shaders.push_back(shader);
}

void detach_shader(GLuint name, GLuint shader) {
    if (gl_program_t *program = gl_find_program(name)) {
        std::erase(program->shaders, shader);
        release_shader(shader);
    }
}

void get_attached_shaders(GLuint name, GLsizei size, GLsizei *count, GLuint *shaders) {
    const gl_program_t *program = gl_find_program(name);
    GLsizei written = 0;
    for (; program && written < size && written < (GLsizei)program->shaders.size(); written++)
        shaders[written] = program->shaders[written];
    if (count)
        *count = written;
}

void bind_attrib_location(GLuint name, GLuint index, const GLchar *attribute) {
    if (gl_program_t *program = gl_find_program(name))
        program->bound_attributes[attribute] = index;
}

void bind_frag_data_location(GLuint name, GLuint index, const GLchar *output) {
    if (gl_program_t *program = gl_find_program(name))
        program->bound_outputs[output] = index;
}

/* Answers what the translator is asked for a program: the sources of its shaders, and the
locations the caller bound. 01-12-2026 */
gl_glsl_request_t request_of(const gl_program_t &program) {
    gl_glsl_request_t request;
    for (GLuint name : program.shaders) {
        const gl_shader_t *shader = gl_model.shaders.find(name);
        if (!shader)
            continue;
        const gl_glsl_stage_t stage = shader->type == GL_VERTEX_SHADER ? GL_GLSL_VERTEX
                : shader->type == GL_FRAGMENT_SHADER ? GL_GLSL_FRAGMENT
                : shader->type == GL_GEOMETRY_SHADER ? GL_GLSL_GEOMETRY : GL_GLSL_UNSERVED;
        request.sources.push_back({stage, shader->source});
    }
    for (const auto &[name, index] : program.bound_attributes)
        request.input_places.push_back({name, (int)index});
    for (const auto &[name, index] : program.bound_outputs)
        request.output_places.push_back({name, (int)index});
    return request;
}

/* Fills the lists a program answers questions from with what its translation reads. The
uniforms and inputs that stand for state of OpenGL are the layer's own and are not listed.
01-12-2026 */
void list_translation(gl_program_t *program) {
    const gl_glsl_program_t &translation = *program->translation;
    program->uniforms.clear();
    program->attributes.clear();
    program->uniform_blocks.clear();
    program->storage_blocks.clear();
    program->block_bindings.clear();
    std::vector<GLint> listed_at(translation.blocks.size(), -1);
    for (size_t i = 0; i < translation.blocks.size(); i++) {
        const gl_glsl_block_t &block = translation.blocks[i];
        if (!block.storage)
            listed_at[i] = (GLint)program->uniform_blocks.size();
        (block.storage ? program->storage_blocks : program->uniform_blocks).push_back(block.name);
        program->block_bindings[block.name] = (GLuint)block.point;
    }
    for (const gl_glsl_uniform_t &uniform : translation.uniforms) {
        const bool in_storage = uniform.block >= 0 && translation.blocks[uniform.block].storage;
        if (uniform.state || in_storage)
            continue;
        program->uniforms.push_back({uniform.name, (GLenum)uniform.type, uniform.count,
                uniform.location, uniform.block < 0 ? -1 : listed_at[uniform.block]});
    }
    for (const gl_glsl_input_t &input : translation.inputs) {
        if (input.old == GL_GLSL_INPUT_OWN)
            program->attributes.push_back({input.name, (GLenum)input.type, input.count,
                    input.location, -1});
    }
}

void link_program(GLuint name) {
    gl_program_t *program = gl_find_program(name);
    if (!program)
        return;
    const double before = gl_timestamp();
    program->translation = gl_glsl_translate(request_of(*program));
    translating += (gl_timestamp() - before) * 1e-9;
    program->linked = true;
    gl_program_note_link(name, *program);
    if (!program->translation->translated) {
        gl_scan_program(program);
        return;
    }
    list_translation(program);
    gl_uniforms_start(program);
}

void validate_program(GLuint name) {
    if (gl_program_t *program = gl_find_program(name))
        program->validated = program->linked;
}

void use_program(GLuint name) { gl_set(GL_CURRENT_PROGRAM, {(double)name}); }

/* The old assembly programs of the ARB extensions keep their text and are accepted as they
are; the position of the first error stays at -1, which says there is none. 01-12-2026 */
void gen_old_programs(GLsizei count, GLuint *names) {
    for (GLsizei i = 0; i < count; i++)
        names[i] = gl_model.old_programs.create();
}

void delete_old_programs(GLsizei count, const GLuint *names) {
    for (GLsizei i = 0; i < count; i++)
        gl_model.old_programs.objects.erase(names[i]);
}

/* The constant under which the model keeps the assembly program bound to a target: the vertex
programs have one binding and the fragment programs another. 01-12-2026 */
GLenum old_binding(GLenum target) {
    return gl_indexed(GL_PROGRAM_BINDING_ARB, target == GL_VERTEX_PROGRAM_ARB ? 0 : 1);
}

void bind_old_program(GLenum target, GLuint name) {
    if (name != 0)
        gl_model.old_programs.objects[name];
    gl_set(old_binding(target), {(double)name});
}

void old_program_string(GLenum target, GLenum, GLsizei length, const void *text) {
    const GLuint bound = (GLuint)gl_get(old_binding(target));
    if (std::string *program = gl_model.old_programs.find(bound))
        program->assign(static_cast<const char *>(text), length);
}

/* Every assembly program is within the limits of the layer; the counts of its instructions
are not known. 01-12-2026 */
void get_old_programiv(GLenum target, GLenum pname, GLint *params) {
    *params = 0;
    if (pname == GL_PROGRAM_UNDER_NATIVE_LIMITS_ARB)
        *params = 1;
    else if (pname == GL_PROGRAM_BINDING_ARB)
        *params = (GLint)gl_get(old_binding(target));
    else
        gl_note_unanswered("glGetProgramivARB", pname);
}

GLboolean is_old_program(GLuint name) {
    return gl_model.old_programs.find(name) != nullptr;
}

} // namespace

void gl_program_note_link(GLuint name, const gl_program_t &program) {
    links++;
    const gl_glsl_program_t &translation = *program.translation;
    if (translation.translated) {
        translated_links++;
        return;
    }
    /* The reason is counted by its first two lines, which for a refusal of glslang are the
    stage and the first error. 01-12-2026 */
    const size_t first_line = translation.log.find('\n');
    const size_t second_line = first_line == std::string::npos ? first_line
            : translation.log.find('\n', first_line + 1);
    std::string reason = translation.log.substr(0, second_line);
    std::replace(reason.begin(), reason.end(), '\n', ' ');
    refusals[reason]++;
    fprintf(stderr, "[bar-like gl] the program %u was not translated, and its draws are left "
            "out: %s\n", name, translation.log.c_str());
}

void gl_programs_write_report(FILE *file) {
    fprintf(file, "\nShader programs: %llu links, of which %llu were translated and %llu were "
            "not; translating took %.1f seconds\n", (unsigned long long)links,
            (unsigned long long)translated_links,
            (unsigned long long)(links - translated_links), translating);
    for (const auto &[reason, count] : refusals)
        fprintf(file, "%12llu  not translated: %s\n", (unsigned long long)count, reason.c_str());
}

void gl_layer_program_counts(uint64_t *linked, uint64_t *translated) {
    *linked = links;
    *translated = translated_links;
}

void gl_install_shaders() {
    GL_ANSWER(CreateShader, create_shader);
    GL_ANSWER(CreateProgram, create_program);
    GL_ANSWER(DeleteShader, delete_shader);
    GL_ANSWER(DeleteProgram, delete_program);
    GL_ANSWER(IsShader, is_shader);
    GL_ANSWER(IsProgram, is_program);
    GL_ANSWER(ShaderSource, shader_source);
    GL_ANSWER(CompileShader, compile_shader);
    GL_ANSWER(GetShaderiv, get_shaderiv);
    GL_ANSWER(GetShaderInfoLog, get_info_log);
    GL_ANSWER(GetProgramInfoLog, get_info_log);
    GL_ANSWER(AttachShader, attach_shader);
    GL_ANSWER(DetachShader, detach_shader);
    GL_ANSWER(GetAttachedShaders, get_attached_shaders);
    GL_ANSWER(BindAttribLocation, bind_attrib_location);
    GL_ANSWER(BindFragDataLocation, bind_frag_data_location);
    GL_ANSWER(LinkProgram, link_program);
    GL_ANSWER(ValidateProgram, validate_program);
    GL_ANSWER(UseProgram, use_program);
    GL_ANSWER(GenProgramsARB, gen_old_programs);
    GL_ANSWER(DeleteProgramsARB, delete_old_programs);
    GL_ANSWER(BindProgramARB, bind_old_program);
    GL_ANSWER(ProgramStringARB, old_program_string);
    GL_ANSWER(GetProgramivARB, get_old_programiv);
    GL_ANSWER(IsProgramARB, is_old_program);
}
