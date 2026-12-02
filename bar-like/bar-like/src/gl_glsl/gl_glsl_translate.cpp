/**
 * @file gl_glsl_translate.cpp
 * This file translates one shader program from the GLSL OpenGL was given to SPIR-V for
 * Vulkan. Every source is run through the preprocessor, so that what follows reads plain
 * declarations; the old names are replaced; locations and bindings are given out over all
 * stages together; and the finished texts are compiled. A program that OpenGL would draw
 * with and that lacks a stage gets the stage fixed function would stand in for. 01-12-2026
 */

#include <algorithm>
#include <atomic>
#include <cstdlib>

#include "gl_glsl/gl_glsl_parts.h"

namespace {

/* What stands in for a vertex shader the program lacks: the transform, the colour and the
first texture coordinate of fixed function. 01-12-2026 */
const char *const FIXED_VERTEX =
        "#version 120\n"
        "void main() {\n"
        "    gl_Position = ftransform();\n"
        "    gl_FrontColor = gl_Color;\n"
        "    gl_TexCoord[0] = gl_TextureMatrix[0] * gl_MultiTexCoord0;\n"
        "}\n";

/* What stands in for a fragment shader the program lacks; such a program draws depth alone.
01-12-2026 */
const char *const EMPTY_FRAGMENT = "#version 150\nvoid main() {}\n";

/* Answers the sources to translate, one for each stage, or the reason they are not served.
01-12-2026 */
std::string choose_sources(const gl_glsl_request_t &request,
        std::vector<gl_glsl_source_t> *sources) {
    bool has[GL_GLSL_STAGE_COUNT] = {};
    for (const gl_glsl_source_t &source : request.sources) {
        if (source.stage >= GL_GLSL_STAGE_COUNT)
            return "the program has a stage other than the vertex, the geometry and the "
                    "fragment stage";
        if (has[source.stage])
            return "the program has several shaders of one stage";
        has[source.stage] = true;
        sources->push_back(source);
    }
    if (!has[GL_GLSL_VERTEX])
        sources->push_back({GL_GLSL_VERTEX, FIXED_VERTEX});
    if (!has[GL_GLSL_FRAGMENT])
        sources->push_back({GL_GLSL_FRAGMENT, EMPTY_FRAGMENT});
    return "";
}

/* Brings one source to the form the giving out of locations reads: preprocessed, cut into
tokens without the directives that Vulkan's dialect replaces, with the old names replaced.
01-12-2026 */
std::string prepare(const gl_glsl_source_t &source, gl_glsl_text_t *text) {
    std::string plain;
    std::string fault = gl_glsl_preprocess(source.stage, source.text, &plain);
    if (!fault.empty())
        return fault;
    text->stage = source.stage;
    text->tokens = gl_glsl_lex(plain);
    for (gl_glsl_token_t &token : text->tokens) {
        const bool kept = token.kind != gl_glsl_token_t::DIRECTIVE
                || token.text.compare(0, 5, "#line") == 0;
        if (!kept)
            token.text.clear();
    }
    fault = gl_glsl_rename(text);
    text->decls = gl_glsl_parse(text->tokens);
    /* The word `varying` of the old dialects declares an output in the vertex stage and an
    input in the fragment stage. 01-12-2026 */
    for (gl_glsl_decl_t &decl : text->decls) {
        const bool varying = std::find(decl.qualifiers.begin(), decl.qualifiers.end(), "varying")
                != decl.qualifiers.end();
        if (varying && source.stage == GL_GLSL_FRAGMENT)
            decl.storage = GL_GLSL_IN;
    }
    return fault;
}

/* Does the whole translation, and answers the reason when a step fails. 01-12-2026 */
std::string translate(const gl_glsl_request_t &request, gl_glsl_program_t *program) {
    std::vector<gl_glsl_source_t> sources;
    std::string fault = choose_sources(request, &sources);
    std::vector<gl_glsl_text_t> texts(sources.size());
    for (size_t i = 0; i < sources.size() && fault.empty(); i++)
        fault = prepare(sources[i], &texts[i]);
    gl_glsl_plan_t plan;
    if (fault.empty())
        fault = gl_glsl_assign(&texts, request, &plan);
    if (!fault.empty())
        return fault;
    std::vector<gl_glsl_source_t> finished;
    for (const gl_glsl_text_t &text : texts) {
        finished.push_back({text.stage,
                text.head + gl_glsl_join(text.tokens, 0, text.tokens.size()) + text.tail});
    }
    fault = gl_glsl_compile(finished, plan, program);
    if (!fault.empty() && getenv("BL_GL_GLSL_TEXT")) {
        for (const gl_glsl_source_t &source : finished)
            fault += "\n---- the text glslang was given ----\n" + source.text;
    }
    return fault;
}

} // namespace

std::shared_ptr<const gl_glsl_program_t> gl_glsl_translate(const gl_glsl_request_t &request) {
    static std::atomic<uint64_t> translations = 0;
    auto program = std::make_shared<gl_glsl_program_t>();
    program->serial = ++translations;
    program->log = translate(request, program.get());
    program->translated = program->log.empty();
    if (!program->translated) {
        for (std::vector<uint32_t> &spirv : program->spirv)
            spirv.clear();
    }
    return program;
}
