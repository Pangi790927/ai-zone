/**
 * @file gl_glsl_scan.cpp
 * This file reads, from the GLSL sources of a program, what a driver would tell about the
 * program after linking it: its uniforms, its uniform and storage blocks and its vertex
 * attributes. It answers for the programs that the translator of src/gl_glsl/ could not take; a
 * translated program tells these itself. It does not compile anything. It reads the
 * declarations at the top level of each source, in both branches of every `#if`, so it lists a
 * variable that a real linker would drop as unused. The members of a block and of a struct are
 * not listed. 01-12-2026
 */

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

#include "gl_layer/gl_model.h"

namespace {

struct glsl_type_t {
    const char *name;
    GLenum type;
};

const glsl_type_t TYPES[] = {
    {"float", GL_FLOAT}, {"vec2", GL_FLOAT_VEC2}, {"vec3", GL_FLOAT_VEC3},
    {"vec4", GL_FLOAT_VEC4}, {"int", GL_INT}, {"ivec2", GL_INT_VEC2}, {"ivec3", GL_INT_VEC3},
    {"ivec4", GL_INT_VEC4}, {"uint", GL_UNSIGNED_INT}, {"uvec2", GL_UNSIGNED_INT_VEC2},
    {"uvec3", GL_UNSIGNED_INT_VEC3}, {"uvec4", GL_UNSIGNED_INT_VEC4}, {"bool", GL_BOOL},
    {"bvec2", GL_BOOL_VEC2}, {"bvec3", GL_BOOL_VEC3}, {"bvec4", GL_BOOL_VEC4},
    {"double", GL_DOUBLE}, {"mat2", GL_FLOAT_MAT2}, {"mat3", GL_FLOAT_MAT3},
    {"mat4", GL_FLOAT_MAT4}, {"mat2x3", GL_FLOAT_MAT2x3}, {"mat2x4", GL_FLOAT_MAT2x4},
    {"mat3x2", GL_FLOAT_MAT3x2}, {"mat3x4", GL_FLOAT_MAT3x4}, {"mat4x2", GL_FLOAT_MAT4x2},
    {"mat4x3", GL_FLOAT_MAT4x3}, {"sampler1D", GL_SAMPLER_1D}, {"sampler2D", GL_SAMPLER_2D},
    {"sampler3D", GL_SAMPLER_3D}, {"samplerCube", GL_SAMPLER_CUBE},
    {"sampler1DShadow", GL_SAMPLER_1D_SHADOW}, {"sampler2DShadow", GL_SAMPLER_2D_SHADOW},
    {"samplerCubeShadow", GL_SAMPLER_CUBE_SHADOW}, {"sampler2DArray", GL_SAMPLER_2D_ARRAY},
    {"sampler2DArrayShadow", GL_SAMPLER_2D_ARRAY_SHADOW}, {"sampler2DRect", GL_SAMPLER_2D_RECT},
    {"sampler2DRectShadow", GL_SAMPLER_2D_RECT_SHADOW}, {"samplerBuffer", GL_SAMPLER_BUFFER},
    {"sampler2DMS", GL_SAMPLER_2D_MULTISAMPLE}, {"samplerCubeArray", GL_SAMPLER_CUBE_MAP_ARRAY},
    {"isampler2D", GL_INT_SAMPLER_2D}, {"usampler2D", GL_UNSIGNED_INT_SAMPLER_2D},
    {"isampler3D", GL_INT_SAMPLER_3D}, {"usampler3D", GL_UNSIGNED_INT_SAMPLER_3D},
    {"isampler2DArray", GL_INT_SAMPLER_2D_ARRAY},
    {"usampler2DArray", GL_UNSIGNED_INT_SAMPLER_2D_ARRAY},
    {"isamplerBuffer", GL_INT_SAMPLER_BUFFER}, {"usamplerBuffer", GL_UNSIGNED_INT_SAMPLER_BUFFER},
    {"image2D", GL_IMAGE_2D}, {"image3D", GL_IMAGE_3D}, {"iimage2D", GL_INT_IMAGE_2D},
    {"uimage2D", GL_UNSIGNED_INT_IMAGE_2D},
};

/* Answers the OpenGL constant of a GLSL type, or 0 for a type this file does not know, such as
a struct. 01-12-2026 */
GLenum type_of(const std::string &name) {
    for (const glsl_type_t &known : TYPES) {
        if (name == known.name)
            return known.type;
    }
    return 0;
}

bool is_word(const std::string &token) {
    return !token.empty() && (isalpha((unsigned char)token[0]) || token[0] == '_');
}

/* Skips a comment or a preprocessor line that starts at `at`, and answers whether there was
one. 01-12-2026 */
bool skip_non_code(const std::string &source, size_t *at) {
    const size_t i = *at;
    if (source.compare(i, 2, "//") == 0 || source[i] == '#') {
        size_t end = source.find('\n', i);
        while (end != std::string::npos && end > 0 && source[end - 1] == '\\')
            end = source.find('\n', end + 1);
        *at = end == std::string::npos ? source.size() : end;
        return true;
    }
    if (source.compare(i, 2, "/*") == 0) {
        const size_t end = source.find("*/", i + 2);
        *at = end == std::string::npos ? source.size() : end + 2;
        return true;
    }
    return false;
}

/* Cuts a source into words, numbers and single punctuation marks. 01-12-2026 */
std::vector<std::string> tokenize(const std::string &source) {
    std::vector<std::string> tokens;
    size_t i = 0;
    while (i < source.size()) {
        const unsigned char c = source[i];
        if (isspace(c)) {
            i++;
        } else if (skip_non_code(source, &i)) {
            continue;
        } else if (isalnum(c) || c == '_') {
            size_t end = i;
            while (end < source.size() && (isalnum((unsigned char)source[end])
                    || source[end] == '_'))
                end++;
            tokens.push_back(source.substr(i, end - i));
            i = end;
        } else {
            tokens.push_back(std::string(1, (char)c));
            i++;
        }
    }
    return tokens;
}

/* Walks the tokens of one source and keeps the place in it. 01-12-2026 */
struct reader_t {
    std::vector<std::string> tokens;
    size_t at = 0;

    bool done() const { return at >= tokens.size(); }
    const std::string &peek(size_t ahead = 0) const {
        static const std::string none;
        return at + ahead < tokens.size() ? tokens[at + ahead] : none;
    }

    /* Moves past the bracket that closes the one at the current place. 01-12-2026 */
    void skip_group(const char *open, const char *close) {
        int depth = 0;
        while (!done()) {
            if (peek() == open)
                depth++;
            else if (peek() == close && --depth == 0) {
                at++;
                return;
            }
            at++;
        }
    }

    void skip_statement() {
        while (!done() && peek() != ";")
            at++;
        at++;
    }
};

/* Reads `layout(...)` and answers the location it gives, or -1 when it gives none.
01-12-2026 */
GLint read_layout(reader_t *reader) {
    GLint location = -1;
    const size_t start = ++reader->at;
    reader->skip_group("(", ")");
    for (size_t i = start; i + 2 < reader->at; i++) {
        if (reader->tokens[i] == "location" && reader->tokens[i + 1] == "=")
            location = atoi(reader->tokens[i + 2].c_str());
    }
    return location;
}

gl_variable_t *find_variable(std::vector<gl_variable_t> *list, const std::string &name) {
    for (gl_variable_t &variable : *list) {
        if (variable.name == name)
            return &variable;
    }
    return nullptr;
}

void add_name(std::vector<std::string> *list, const std::string &name) {
    for (const std::string &known : *list) {
        if (known == name)
            return;
    }
    list->push_back(name);
}

/* Reads the names after a type, up to the end of the statement, and adds each as a variable.
An array whose length is not written as a plain number is taken as one element long.
01-12-2026 */
void read_names(reader_t *reader, GLenum type, GLint location,
        std::vector<gl_variable_t> *list) {
    while (!reader->done() && reader->peek() != ";") {
        if (!is_word(reader->peek())) {
            reader->at++;
            continue;
        }
        gl_variable_t variable;
        variable.name = reader->peek();
        variable.type = type;
        variable.location = location;
        reader->at++;
        if (reader->peek() == "[") {
            variable.size = std::max(1, atoi(reader->peek(1).c_str()));
            reader->skip_group("[", "]");
        }
        if (!find_variable(list, variable.name))
            list->push_back(variable);
        while (!reader->done() && reader->peek() != "," && reader->peek() != ";")
            reader->at++;
    }
    reader->at++;
}

/* Reads what follows `uniform`, `buffer`, `in` or `attribute` at the top level: a block, whose
name goes to `blocks`, or variables, which go to `list`. Either may be null when the caller
does not want that kind. 01-12-2026 */
void read_declaration(reader_t *reader, GLint location, std::vector<gl_variable_t> *list,
        std::vector<std::string> *blocks) {
    reader->at++;
    while (reader->peek() == "highp" || reader->peek() == "mediump" || reader->peek() == "lowp")
        reader->at++;
    const std::string type = reader->peek();
    if (reader->peek(1) == "{") {
        if (blocks)
            add_name(blocks, type);
        reader->at++;
        reader->skip_group("{", "}");
        reader->skip_statement();
        return;
    }
    reader->at++;
    if (list && type_of(type) != 0)
        read_names(reader, type_of(type), location, list);
    else
        reader->skip_statement();
}

/* Scans one source. Only a vertex shader's `in` variables are attributes of the program.
01-12-2026 */
void scan_source(const gl_shader_t &shader, gl_program_t *program) {
    reader_t reader{tokenize(shader.source)};
    const bool vertex = shader.type == GL_VERTEX_SHADER;
    GLint location = -1;
    while (!reader.done()) {
        const std::string &token = reader.peek();
        if (token == "layout") {
            location = read_layout(&reader);
            continue;
        }
        if (token == "uniform")
            read_declaration(&reader, location, &program->uniforms, &program->uniform_blocks);
        else if (token == "buffer")
            read_declaration(&reader, location, nullptr, &program->storage_blocks);
        else if (vertex && (token == "in" || token == "attribute"))
            read_declaration(&reader, location, &program->attributes, nullptr);
        else if (token == "{")
            reader.skip_group("{", "}");
        else if (token == "(")
            reader.skip_group("(", ")");
        else
            reader.at++;
        location = -1;
    }
}

/* Gives a location to every variable that has none: the next free number, counting an array
as one location for each element. 01-12-2026 */
void assign_locations(std::vector<gl_variable_t> *list) {
    GLint next = 0;
    for (const gl_variable_t &variable : *list) {
        if (variable.location >= 0)
            next = std::max(next, variable.location + variable.size);
    }
    for (gl_variable_t &variable : *list) {
        if (variable.location < 0) {
            variable.location = next;
            next += variable.size;
        }
    }
}

} // namespace

void gl_scan_program(gl_program_t *program) {
    program->uniforms.clear();
    program->attributes.clear();
    program->uniform_blocks.clear();
    program->storage_blocks.clear();
    for (GLuint name : program->shaders) {
        if (const gl_shader_t *shader = gl_model.shaders.find(name))
            scan_source(*shader, program);
    }
    /* A location written in the source goes before one the caller bound. 01-12-2026 */
    for (gl_variable_t &attribute : program->attributes) {
        auto bound = program->bound_attributes.find(attribute.name);
        if (attribute.location < 0 && bound != program->bound_attributes.end())
            attribute.location = (GLint)bound->second;
    }
    assign_locations(&program->uniforms);
    assign_locations(&program->attributes);
}
