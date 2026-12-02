/**
 * @file gl_glsl_compile.cpp
 * This file is where the translator meets glslang. It runs glslang's preprocessor over a
 * source as OpenGL would, and it compiles the finished texts of a program, under the relaxed
 * rules of GLSL for Vulkan, which gather the uniforms that stand outside every block into
 * one block. It then reads from glslang what the linked program uses, the uniforms with
 * their places in that block, the samplers, the blocks and the vertex inputs, and writes the
 * SPIR-V of every stage. 01-12-2026
 */

#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <glslang/SPIRV/GlslangToSpv.h>

#include "gl_glsl/gl_glsl_parts.h"

namespace {

/* The name of the block the loose uniforms are gathered into. 01-12-2026 */
const char *const UNIFORM_BLOCK = "_bl_uniforms";

/* The name of the block of push constants every stage declares, see GL_GLSL_HEAD; it is the
translator's own and no block of the program. 01-12-2026 */
const char *const PUSH_BLOCK = "_bl_draw_t";

/* What stands for the block of push constants among the places of blocks. 01-12-2026 */
const int NOT_LISTED = -2;

/* Answers what a sampler samples, by the number OpenGL gives its type. 01-12-2026 */
uint8_t texture_of(int type) {
    switch (type) {
        case 0x8B5E: return GL_GLSL_TEXTURE_2D;         /* sampler2D */
        case 0x8B62: return GL_GLSL_TEXTURE_2D_SHADOW;  /* sampler2DShadow */
        case 0x8B60: return GL_GLSL_TEXTURE_CUBE;       /* samplerCube */
        case 0x8B5F: return GL_GLSL_TEXTURE_3D;         /* sampler3D */
    }
    return GL_GLSL_TEXTURE_OTHER;
}

const EShMessages MESSAGES = (EShMessages)(EShMsgSpvRules | EShMsgVulkanRules
        | EShMsgRelaxedErrors);

EShLanguage language_of(gl_glsl_stage_t stage) {
    return stage == GL_GLSL_VERTEX ? EShLangVertex
            : stage == GL_GLSL_FRAGMENT ? EShLangFragment : EShLangGeometry;
}

/* The words that name the stages, in the order of gl_glsl_stage_t. 01-12-2026 */
const char *const STAGE_NAMES[GL_GLSL_STAGE_COUNT] = {"vertex", "fragment", "geometry"};

/* glslang is started once for the program; it is started again without harm when the
composer of bar-like has started it too. 01-12-2026 */
void start_glslang() {
    static const bool started = glslang::InitializeProcess();
    (void)started;
}

/* Sets a shader up for GLSL that becomes SPIR-V for Vulkan under the relaxed rules.
01-12-2026 */
void set_vulkan(glslang::TShader *shader, EShLanguage language) {
    shader->setEnvInput(glslang::EShSourceGlsl, language, glslang::EShClientVulkan, 100);
    shader->setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_0);
    shader->setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_0);
    shader->setEnvInputVulkanRulesRelaxed();
    shader->setGlobalUniformBlockName(UNIFORM_BLOCK);
    shader->setGlobalUniformSet(0);
    shader->setGlobalUniformBinding(0);
}

std::string plain_name(const std::string &name) {
    const size_t suffix = name.size() >= 3 ? name.size() - 3 : 0;
    return name.compare(suffix, 3, "[0]") == 0 ? name.substr(0, suffix) : name;
}

/* Reads the named blocks of the linked program, and answers where the block of the loose
uniforms stands among glslang's uniform blocks, or -1. `places` gets, for each of glslang's
uniform blocks, its place in the blocks of the program, or what tells that it is none of them.
01-12-2026 */
int read_blocks(const glslang::TProgram &linked, const gl_glsl_plan_t &plan,
        gl_glsl_program_t *program, std::vector<int> *places) {
    int loose = -1;
    for (int storage = 0; storage < 2; storage++) {
        const int count = storage ? linked.getNumBufferBlocks() : linked.getNumUniformBlocks();
        for (int i = 0; i < count; i++) {
            const glslang::TObjectReflection &block = storage ? linked.getBufferBlock(i)
                    : linked.getUniformBlock(i);
            if (!storage)
                places->push_back(-1);
            if (!storage && block.name == UNIFORM_BLOCK) {
                loose = i;
                program->uniform_bytes = block.size;
                continue;
            }
            if (!storage && block.name == PUSH_BLOCK) {
                places->back() = NOT_LISTED;
                continue;
            }
            const auto point = plan.block_points.find(block.name);
            if (!storage)
                places->back() = (int)program->blocks.size();
            program->blocks.push_back({block.name, block.size, block.getBinding(),
                    point == plan.block_points.end() ? 0 : point->second, storage != 0});
        }
    }
    return loose;
}

/* Gives a location to every uniform outside the named blocks: the one its layout named, or
the lowest run of free ones, one for each element. 01-12-2026 */
void place_uniforms(const gl_glsl_plan_t &plan, gl_glsl_program_t *program) {
    std::set<int> taken;
    const auto take = [&](gl_glsl_uniform_t &uniform, int start) {
        uniform.location = start;
        for (int i = 0; i < uniform.count; i++)
            taken.insert(start + i);
    };
    for (gl_glsl_uniform_t &uniform : program->uniforms) {
        const auto written = plan.uniform_locations.find(uniform.name);
        if (uniform.block < 0 && written != plan.uniform_locations.end())
            take(uniform, written->second);
    }
    for (gl_glsl_uniform_t &uniform : program->uniforms) {
        if (uniform.block >= 0 || uniform.location >= 0)
            continue;
        int start = 0;
        for (int i = 0; i < uniform.count; i++) {
            if (taken.count(start + i)) {
                start += i + 1;
                i = -1;
            }
        }
        take(uniform, start);
    }
}

void read_uniforms(const glslang::TProgram &linked, const gl_glsl_plan_t &plan,
        gl_glsl_program_t *program) {
    std::vector<int> places;
    const int loose = read_blocks(linked, plan, program, &places);
    for (int i = 0; i < linked.getNumUniformVariables(); i++) {
        const glslang::TObjectReflection &read = linked.getUniform(i);
        if (read.index >= 0 && places[read.index] == NOT_LISTED)
            continue;
        gl_glsl_uniform_t uniform;
        uniform.name = plain_name(read.name);
        uniform.type = read.glDefineType;
        uniform.count = std::max(1, read.size);
        if (read.index < 0) {
            uniform.binding = read.getBinding();
            uniform.offset = program->sampler_elements;
            uniform.texture = texture_of(read.glDefineType);
            program->sampler_elements += uniform.count;
            const auto unit = plan.sampler_units.find(uniform.name);
            if (unit != plan.sampler_units.end())
                uniform.initial = {(double)unit->second};
        } else {
            uniform.block = read.index == loose ? -1 : places[read.index];
            uniform.offset = read.offset;
            uniform.array_stride = read.arrayStride;
            uniform.state = uniform.name.compare(0, 4, "_bl_") == 0;
            const auto initial = plan.initials.find(uniform.name);
            if (initial != plan.initials.end())
                uniform.initial = initial->second;
        }
        program->uniforms.push_back(std::move(uniform));
    }
    place_uniforms(plan, program);
}

/* Reads which locations the outputs of colour of the fragment stage take; an array takes
one for each element. 01-12-2026 */
void read_outputs(const glslang::TProgram &linked, gl_glsl_program_t *program) {
    for (int i = 0; i < linked.getNumPipeOutputs(); i++) {
        const glslang::TObjectReflection &read = linked.getPipeOutput(i);
        if (read.name.compare(0, 3, "gl_") == 0 || read.layoutLocation() < 0)
            continue;
        for (int element = 0; element < std::max(1, read.size); element++) {
            if (read.layoutLocation() + element < 32)
                program->outputs |= 1u << (read.layoutLocation() + element);
        }
    }
}

void read_inputs(const glslang::TProgram &linked, gl_glsl_program_t *program) {
    for (int i = 0; i < linked.getNumPipeInputs(); i++) {
        const glslang::TObjectReflection &read = linked.getPipeInput(i);
        if (read.name.compare(0, 3, "gl_") == 0)
            continue;
        const char *type = "";
        program->inputs.push_back({plain_name(read.name), read.glDefineType,
                std::max(1, read.size), (int)read.layoutLocation(),
                gl_glsl_old_input(read.name, &type)});
    }
}

} // namespace

std::string gl_glsl_preprocess(gl_glsl_stage_t stage, const std::string &source,
        std::string *out) {
    start_glslang();
    const EShLanguage language = language_of(stage);
    glslang::TShader shader(language);
    const char *text = source.c_str();
    shader.setStrings(&text, 1);
    shader.setEnvInput(glslang::EShSourceGlsl, language, glslang::EShClientOpenGL, 450);
    shader.setEnvClient(glslang::EShClientOpenGL, glslang::EShTargetOpenGL_450);
    shader.setEnvTarget(glslang::EShTargetNone, (glslang::EShTargetLanguageVersion)0);
    glslang::TShader::ForbidIncluder no_includes;
    const EShMessages messages = (EShMessages)(EShMsgOnlyPreprocessor | EShMsgRelaxedErrors);
    if (shader.preprocess(GetDefaultResources(), 110, ENoProfile, false, false, messages, out,
            no_includes))
        return "";
    return std::string("the preprocessor refused the source:\n") + shader.getInfoLog();
}

std::string gl_glsl_compile(const std::vector<gl_glsl_source_t> &texts,
        const gl_glsl_plan_t &plan, gl_glsl_program_t *program) {
    start_glslang();
    /* The shaders outlive the program they are linked into, as glslang asks. 01-12-2026 */
    std::vector<std::unique_ptr<glslang::TShader>> shaders;
    glslang::TProgram linked;
    for (const gl_glsl_source_t &source : texts) {
        const EShLanguage language = language_of(source.stage);
        shaders.push_back(std::make_unique<glslang::TShader>(language));
        glslang::TShader &shader = *shaders.back();
        const char *text = source.text.c_str();
        shader.setStrings(&text, 1);
        set_vulkan(&shader, language);
        if (!shader.parse(GetDefaultResources(), 460, false, MESSAGES)) {
            return std::string(STAGE_NAMES[source.stage]) + " stage:\n" + shader.getInfoLog();
        }
        linked.addShader(&shader);
    }
    if (!linked.link(MESSAGES) || !linked.mapIO())
        return std::string("linking:\n") + linked.getInfoLog();
    /* Every vertex input the sources declare is told, also one no stage reads: the compiled
    stage still declares it, and Vulkan wants every declared input fed. An element of an
    array of structs is told under its own name, such as `lights[2].colour`, as OpenGL names
    it. 01-12-2026 */
    if (!linked.buildReflection(EShReflectionSeparateBuffers | EShReflectionAllIOVariables
            | EShReflectionStrictArraySuffix))
        return "glslang could not tell what the program uses";
    for (const gl_glsl_source_t &source : texts) {
        glslang::GlslangToSpv(*linked.getIntermediate(language_of(source.stage)),
                program->spirv[source.stage]);
    }
    read_uniforms(linked, plan, program);
    read_inputs(linked, program);
    read_outputs(linked, program);
    program->colour_tail = plan.colour_tail;
    return "";
}
