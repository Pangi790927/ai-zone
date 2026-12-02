#ifndef GL_GLSL_PARTS_H
#define GL_GLSL_PARTS_H

/**
 * @file gl_glsl_parts.h
 * This header is internal to the translator of shader programs, in src/gl_glsl/. It declares
 * the steps a source goes through and what they share: the source cut into tokens, the
 * declarations found at its top level, the replacing of the old names, the giving out of
 * locations and bindings over all stages of a program, and the compiling with glslang.
 * 01-12-2026
 */

#include <map>
#include <set>
#include <string>
#include <vector>

#include "gl_layer/gl_glsl.h"

/**
 * gl_glsl_token_t is one token of a source: a word, a number, a single mark of punctuation,
 * or a whole line of the preprocessor. `space` is what stood in front of it, so that the
 * tokens joined again give the source, line for line. 01-12-2026
 */
struct gl_glsl_token_t {
    enum kind_t : uint8_t { WORD, NUMBER, PUNCT, DIRECTIVE };
    kind_t kind = PUNCT;
    std::string space;
    std::string text;

    bool is(const char *what) const { return text == what; }
};

using gl_glsl_tokens_t = std::vector<gl_glsl_token_t>;

/**
 * gl_glsl_lex cuts a source into tokens. Comments count as space. 01-12-2026
 */
gl_glsl_tokens_t gl_glsl_lex(const std::string &text);

/**
 * gl_glsl_join answers the text of the tokens from `begin` up to, not including, `end`.
 * 01-12-2026
 */
std::string gl_glsl_join(const gl_glsl_tokens_t &tokens, size_t begin, size_t end);

/**
 * gl_glsl_replace puts a text in the place of the tokens from `begin` up to `end`; the line
 * breaks that stood among them are kept, so that the lines after them keep their numbers.
 * 01-12-2026
 */
void gl_glsl_replace(gl_glsl_tokens_t *tokens, size_t begin, size_t end,
        const std::string &text);

/* What a statement at the top level of a source is. 01-12-2026 */
enum gl_glsl_decl_kind_t : uint8_t {
    GL_GLSL_DECL_OTHER, GL_GLSL_DECL_STRUCT, GL_GLSL_DECL_FUNCTION, GL_GLSL_DECL_BLOCK,
    GL_GLSL_DECL_VARIABLE
};

/* Where a declared variable or block lives. 01-12-2026 */
enum gl_glsl_storage_t : uint8_t {
    GL_GLSL_PLAIN, GL_GLSL_IN, GL_GLSL_OUT, GL_GLSL_UNIFORM, GL_GLSL_BUFFER
};

/**
 * gl_glsl_layout_t is one entry of a layout qualifier, such as `location = 2` or `std140`;
 * `value` is empty for an entry without one. 01-12-2026
 */
struct gl_glsl_layout_t {
    std::string name;
    std::string value;
};

/**
 * gl_glsl_declarator_t is one name a declaration declares, with its array part and its
 * initializer as they are written, each empty when absent. 01-12-2026
 */
struct gl_glsl_declarator_t {
    std::string name;
    std::string array;
    std::string initial;
    size_t name_at = 0;  /* The token of the name. 01-12-2026 */
};

/**
 * gl_glsl_decl_t is one statement at the top level of a source, taken apart as far as the
 * translator needs: the tokens it spans, its qualifiers, its type, and what it declares. For
 * a block `type` is the name of the block, `body` its members with the braces, and `names`
 * holds the instance, when there is one. 01-12-2026
 */
struct gl_glsl_decl_t {
    gl_glsl_decl_kind_t kind = GL_GLSL_DECL_OTHER;
    size_t begin = 0;
    size_t end = 0;
    std::vector<gl_glsl_layout_t> layout;
    std::vector<std::string> qualifiers;  /* All but the layout and the storage. 01-12-2026 */
    gl_glsl_storage_t storage = GL_GLSL_PLAIN;
    std::string type;
    std::string type_array;
    std::string body;
    std::vector<gl_glsl_declarator_t> names;

    /* Answers the entry of the layout with a name, or nullptr. 01-12-2026 */
    const gl_glsl_layout_t *layout_of(const char *name) const {
        for (const gl_glsl_layout_t &entry : layout) {
            if (entry.name == name)
                return &entry;
        }
        return nullptr;
    }
};

/**
 * gl_glsl_parse takes the statements at the top level of a source apart. 01-12-2026
 */
std::vector<gl_glsl_decl_t> gl_glsl_parse(const gl_glsl_tokens_t &tokens);

/**
 * gl_glsl_decl_text writes a declaration of a variable or of a block again, from its parts.
 * 01-12-2026
 *
 * @param decl     The declaration.
 * @param storage  The word of its storage, such as `in`.
 * @param only     The one name to declare; null to declare all of them, and for a block.
 */
std::string gl_glsl_decl_text(const gl_glsl_decl_t &decl, const char *storage,
        const gl_glsl_declarator_t *only);

/**
 * gl_glsl_sizes_t is what the sizes of types depend on in one source: the whole numbers it
 * declares as constants, and how many locations each of its structs takes. 01-12-2026
 */
struct gl_glsl_sizes_t {
    std::map<std::string, int> constants;
    std::map<std::string, int> structs;
};

/**
 * gl_glsl_note_sizes remembers what a declaration adds to the sizes: a constant whole
 * number, or a struct. 01-12-2026
 */
void gl_glsl_note_sizes(const gl_glsl_decl_t &decl, gl_glsl_sizes_t *sizes);

/**
 * gl_glsl_array_count answers how many elements an array part such as `[4]` declares.
 * 01-12-2026
 *
 * @return The count; 1 for an empty text, and -1 when the size cannot be worked out.
 */
int gl_glsl_array_count(const std::string &array, const gl_glsl_sizes_t &sizes);

/**
 * gl_glsl_slots answers how many locations a declaration takes among the inputs or outputs
 * of a stage: all its names for a variable, all its members for a block. 01-12-2026
 *
 * @param only  The one name to count, or null for all.
 *
 * @return The locations, or -1 when a type or a size cannot be worked out.
 */
int gl_glsl_slots(const gl_glsl_decl_t &decl, const gl_glsl_declarator_t *only,
        const gl_glsl_sizes_t &sizes);

/**
 * gl_glsl_literal reads an initializer made of plain numbers, such as `1.5` or
 * `vec4(0.0, 0.0, 0.0, 1.0)`. 01-12-2026
 *
 * @param values  Where the numbers are written, in the order they stand.
 *
 * @return False when the text is anything else.
 */
bool gl_glsl_literal(const std::string &text, std::vector<double> *values);

/**
 * gl_glsl_text_t is the source of one stage on its way through the translator. 01-12-2026
 */
struct gl_glsl_text_t {
    gl_glsl_stage_t stage = GL_GLSL_VERTEX;
    gl_glsl_tokens_t tokens;
    std::vector<gl_glsl_decl_t> decls;
    gl_glsl_sizes_t sizes;
    /* The names beginning with `_bl_` that took the place of old names. 01-12-2026 */
    std::set<std::string> used;
    /* How many elements the source needs of the texture coordinates, of the texture matrices,
    of the clip distances and of the lights of fixed function. 01-12-2026 */
    int tex_coords = 0;
    int texture_matrices = 0;
    int clip_distances = 0;
    int lights = 0;
    std::set<int> frag_data;  /* The elements of gl_FragData it writes. 01-12-2026 */
    /* What is written ahead of the source and after it. 01-12-2026 */
    std::string head;
    std::string tail;
};

/**
 * gl_glsl_rename replaces the names of the compatibility profile, and the built-in names
 * whose meaning differs under Vulkan, by names the translator declares, and remembers which
 * it used. 01-12-2026
 *
 * @return An empty text, or the reason the source cannot be translated.
 */
std::string gl_glsl_rename(gl_glsl_text_t *text);

/**
 * gl_glsl_old_head answers the declarations of the uniforms and of the plain variables that
 * gl_glsl_rename put into a stage. The inputs and the outputs it put there need locations and
 * are declared by gl_glsl_assign. 01-12-2026
 */
std::string gl_glsl_old_head(const gl_glsl_text_t &text);

/**
 * gl_glsl_old_helpers answers the functions that stand for the old built-in functions a
 * stage calls; they come after every declaration of the head. 01-12-2026
 */
std::string gl_glsl_old_helpers(const gl_glsl_text_t &text);

/**
 * gl_glsl_old_input answers what vertex state a name stands for, as a gl_glsl_old_input_t,
 * and writes the GLSL type of the input. 01-12-2026
 *
 * @return GL_GLSL_INPUT_OWN for a name that stands for none.
 */
uint8_t gl_glsl_old_input(const std::string &name, const char **type);

/**
 * gl_glsl_old_varying answers whether a name stands for a value of the compatibility
 * profile that the vertex stage hands to the fragment stage, and writes its GLSL type.
 * 01-12-2026
 */
bool gl_glsl_old_varying(const std::string &name, const char **type);

/**
 * gl_glsl_plan_t is what the giving out of locations and bindings found in the sources and
 * decided, beyond the texts themselves. 01-12-2026
 */
struct gl_glsl_plan_t {
    std::map<std::string, int> sampler_units;      /* By the layout of a sampler. 01-12-2026 */
    std::map<std::string, int> block_points;       /* By the layout of a block. 01-12-2026 */
    std::map<std::string, int> uniform_locations;  /* By the layout of a uniform. 01-12-2026 */
    std::map<std::string, std::vector<double>> initials;
    bool colour_tail = false;
};

/**
 * gl_glsl_assign gives every input, output, sampler and block of the stages of one program
 * its location or binding, writes them into the declarations, and writes the head and the
 * tail of every stage. 01-12-2026
 *
 * @return An empty text, or the reason the program cannot be translated.
 */
std::string gl_glsl_assign(std::vector<gl_glsl_text_t> *texts, const gl_glsl_request_t &request,
        gl_glsl_plan_t *plan);

/**
 * gl_glsl_tail answers the main function that is put after the source of a stage; it calls
 * the main of the source, which was renamed, and then applies what gl_glsl_draw_t asks for.
 * 01-12-2026
 *
 * @param output       For the fragment stage, the name of its first output of colour; empty
 *                     when it has none of four numbers.
 * @param clip_distances  For the vertex stage, how many clip distances the source writes.
 * @param last         For the vertex stage, false when a geometry stage follows it, which
 *                     then gets the positions as OpenGL has them.
 */
std::string gl_glsl_tail(gl_glsl_stage_t stage, const std::string &output, int clip_distances,
        bool last);

/**
 * gl_glsl_emit answers the function that takes the place of EmitVertex in a geometry stage:
 * it does to the position the stage is about to emit what the tail of the vertex stage does
 * in a program without a geometry stage, and then emits the vertex. 01-12-2026
 *
 * @param clip_distances  How many clip distances the source writes.
 */
std::string gl_glsl_emit(int clip_distances);

/* The name gl_glsl_emit gives its function. 01-12-2026 */
extern const char *const GL_GLSL_EMIT;

/* The text every stage begins with: the version and the block of push constants.
01-12-2026 */
extern const char *const GL_GLSL_HEAD;

/* The name the main function of a source is given. 01-12-2026 */
extern const char *const GL_GLSL_MAIN;

/**
 * gl_glsl_preprocess runs the preprocessor over a source as OpenGL would. 01-12-2026
 *
 * @param out  Where the text without directives is written.
 *
 * @return An empty text, or what the preprocessor refused.
 */
std::string gl_glsl_preprocess(gl_glsl_stage_t stage, const std::string &source,
        std::string *out);

/**
 * gl_glsl_compile compiles the finished texts of a program to SPIR-V and reads what the
 * program uses. 01-12-2026
 *
 * @param texts    The finished source of each stage.
 * @param plan     What the sources said that the compiled program no longer tells.
 * @param program  Where the result is written.
 *
 * @return An empty text, or what glslang refused.
 */
std::string gl_glsl_compile(const std::vector<gl_glsl_source_t> &texts,
        const gl_glsl_plan_t &plan, gl_glsl_program_t *program);

#endif
