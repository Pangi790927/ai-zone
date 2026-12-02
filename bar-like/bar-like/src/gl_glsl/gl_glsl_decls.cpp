/**
 * @file gl_glsl_decls.cpp
 * This file takes the top level of a GLSL source apart into its statements, and of each
 * statement that declares a variable or a block it reads the qualifiers, the type and the
 * names, so that the translator can give it a location or a binding and write it again. It
 * reads a source the preprocessor has already been over, and it leaves alone, as a statement
 * of another kind, whatever it does not recognise. 01-12-2026
 */

#include <cstring>

#include "gl_glsl/gl_glsl_parts.h"

namespace {

const char *const QUALIFIERS[] = {"const", "flat", "smooth", "noperspective", "centroid",
        "sample", "patch", "invariant", "precise", "highp", "mediump", "lowp", "readonly",
        "writeonly", "coherent", "volatile", "restrict"};

bool is_qualifier(const std::string &word) {
    for (const char *known : QUALIFIERS) {
        if (word == known)
            return true;
    }
    return false;
}

/* Answers the storage a word names; `attribute` and `varying` of the old dialects are told
apart by the stage later, so `varying` is taken as an output here and marked. 01-12-2026 */
bool storage_of(const std::string &word, gl_glsl_storage_t *storage) {
    if (word == "in" || word == "attribute")
        *storage = GL_GLSL_IN;
    else if (word == "out" || word == "varying")
        *storage = GL_GLSL_OUT;
    else if (word == "uniform")
        *storage = GL_GLSL_UNIFORM;
    else if (word == "buffer")
        *storage = GL_GLSL_BUFFER;
    else
        return false;
    return true;
}

/* Walks the tokens of one statement. 01-12-2026 */
struct cursor_t {
    const gl_glsl_tokens_t &tokens;
    size_t at;
    size_t end;

    bool done() const { return at >= end; }
    const gl_glsl_token_t &peek() const {
        static const gl_glsl_token_t none;
        return at < end ? tokens[at] : none;
    }
    bool is(const char *what) const { return !done() && tokens[at].is(what); }

    /* Answers the token that closes the bracket at the current place, or `end`. 01-12-2026 */
    size_t closing() const {
        int depth = 0;
        for (size_t i = at; i < end; i++) {
            const std::string &text = tokens[i].text;
            if (text == "(" || text == "[" || text == "{")
                depth++;
            else if ((text == ")" || text == "]" || text == "}") && --depth == 0)
                return i;
        }
        return end;
    }

    /* Takes the bracketed group at the current place as text, brackets included.
    01-12-2026 */
    std::string take_group() {
        const size_t close = closing();
        const std::string text = gl_glsl_join(tokens, at, close + 1);
        at = close + 1;
        return text;
    }
};

/* Reads `layout( a, b = c )` into entries. 01-12-2026 */
void read_layout(cursor_t *cursor, std::vector<gl_glsl_layout_t> *layout) {
    cursor->at++;
    const size_t close = cursor->closing();
    size_t i = cursor->at + 1;
    while (i < close) {
        gl_glsl_layout_t entry;
        entry.name = cursor->tokens[i++].text;
        if (i < close && cursor->tokens[i].is("=")) {
            size_t value_end = ++i;
            while (value_end < close && !cursor->tokens[value_end].is(","))
                value_end++;
            entry.value = gl_glsl_join(cursor->tokens, i, value_end);
            i = value_end;
        }
        layout->push_back(entry);
        i++;
    }
    cursor->at = close + 1;
}

/* Reads the qualifiers a statement begins with. 01-12-2026 */
void read_qualifiers(cursor_t *cursor, gl_glsl_decl_t *decl) {
    while (!cursor->done()) {
        const std::string &word = cursor->peek().text;
        if (word == "layout")
            read_layout(cursor, &decl->layout);
        else if (storage_of(word, &decl->storage) || is_qualifier(word)) {
            if (word == "varying" || word == "attribute" || is_qualifier(word))
                decl->qualifiers.push_back(word);
            cursor->at++;
        } else {
            return;
        }
    }
}

/* Reads the names after a type up to the semicolon. It answers false for a statement that is
no declaration of variables; `function` tells that it defines or declares a function.
01-12-2026 */
bool read_names(cursor_t *cursor, gl_glsl_decl_t *decl, bool *function) {
    while (true) {
        if (cursor->peek().kind != gl_glsl_token_t::WORD)
            return false;
        gl_glsl_declarator_t name;
        name.name = cursor->peek().text;
        name.name_at = cursor->at++;
        if (cursor->is("(")) {
            *function = true;
            decl->names.push_back(name);
            return true;
        }
        while (cursor->is("["))
            name.array += cursor->take_group();
        if (cursor->is("=")) {
            const size_t start = ++cursor->at;
            while (!cursor->done() && !cursor->is(",") && !cursor->is(";")) {
                const bool group = cursor->is("(") || cursor->is("[") || cursor->is("{");
                cursor->at = group ? cursor->closing() + 1 : cursor->at + 1;
            }
            name.initial = gl_glsl_join(cursor->tokens, start, cursor->at);
        }
        decl->names.push_back(name);
        if (cursor->is(";"))
            return true;
        if (!cursor->is(","))
            return false;
        cursor->at++;
    }
}

/* Reads the statement that spans the tokens of a declaration. 01-12-2026 */
void read_statement(const gl_glsl_tokens_t &tokens, gl_glsl_decl_t *decl) {
    cursor_t cursor{tokens, decl->begin, decl->end};
    read_qualifiers(&cursor, decl);
    if (cursor.peek().kind != gl_glsl_token_t::WORD)
        return;
    const bool is_struct = cursor.is("struct");
    if (is_struct)
        cursor.at++;
    decl->type = cursor.peek().text;
    cursor.at++;
    if (cursor.is("{")) {
        decl->body = cursor.take_group();
        decl->kind = is_struct ? GL_GLSL_DECL_STRUCT : GL_GLSL_DECL_BLOCK;
        bool function = false;
        if (!cursor.is(";") && !read_names(&cursor, decl, &function))
            decl->kind = GL_GLSL_DECL_OTHER;
        return;
    }
    while (cursor.is("["))
        decl->type_array += cursor.take_group();
    bool function = false;
    if (is_struct || !read_names(&cursor, decl, &function))
        return;
    decl->kind = function ? GL_GLSL_DECL_FUNCTION : GL_GLSL_DECL_VARIABLE;
}

/* Answers the token after the end of the statement that begins at `begin`: after its
semicolon, or after the body of a function. 01-12-2026 */
size_t statement_end(const gl_glsl_tokens_t &tokens, size_t begin) {
    if (tokens[begin].kind == gl_glsl_token_t::DIRECTIVE)
        return begin + 1;
    int round = 0, curly = 0;
    bool function = false;
    for (size_t i = begin; i < tokens.size(); i++) {
        const std::string &text = tokens[i].text;
        if (text == "(" || text == "[") {
            round++;
        } else if (text == ")" || text == "]") {
            round--;
        } else if (text == "{") {
            if (curly++ == 0 && round == 0)
                function = i > begin && tokens[i - 1].is(")");
        } else if (text == "}") {
            if (--curly == 0 && function)
                return i + 1;
        } else if (text == ";" && round == 0 && curly == 0) {
            return i + 1;
        }
    }
    return tokens.size();
}

/* How many locations a value of a built-in type takes, or -1 for a name that is none.
01-12-2026 */
int builtin_slots(const std::string &type) {
    static const char *const SINGLE[] = {"float", "int", "uint", "bool", "double", "vec2",
            "vec3", "vec4", "ivec2", "ivec3", "ivec4", "uvec2", "uvec3", "uvec4", "bvec2",
            "bvec3", "bvec4", "dvec2"};
    for (const char *known : SINGLE) {
        if (type == known)
            return 1;
    }
    if (type == "dvec3" || type == "dvec4")
        return 2;
    /* A matrix takes a location for each column, the first number of its name. 01-12-2026 */
    if (type.compare(0, 3, "mat") == 0 && type.size() >= 4 && isdigit((unsigned char)type[3]))
        return type[3] - '0';
    return -1;
}

int type_slots(const std::string &type, const gl_glsl_sizes_t &sizes) {
    const int builtin = builtin_slots(type);
    if (builtin > 0)
        return builtin;
    const auto found = sizes.structs.find(type);
    return found == sizes.structs.end() ? -1 : found->second;
}

/* Multiplies two counts of which either may be unknown. 01-12-2026 */
int times(int a, int b) {
    return a < 0 || b < 0 ? -1 : a * b;
}

/* Answers the locations the members of a body in braces take together. 01-12-2026 */
int body_slots(const std::string &body, const gl_glsl_sizes_t &sizes) {
    const gl_glsl_tokens_t tokens = gl_glsl_lex(body.substr(1, body.size() - 2));
    int total = 0;
    for (const gl_glsl_decl_t &member : gl_glsl_parse(tokens)) {
        if (member.kind != GL_GLSL_DECL_VARIABLE)
            return -1;
        const int slots = gl_glsl_slots(member, nullptr, sizes);
        if (slots < 0)
            return -1;
        total += slots;
    }
    return total;
}

} // namespace

std::vector<gl_glsl_decl_t> gl_glsl_parse(const gl_glsl_tokens_t &tokens) {
    std::vector<gl_glsl_decl_t> decls;
    size_t at = 0;
    while (at < tokens.size()) {
        gl_glsl_decl_t decl;
        decl.begin = at;
        decl.end = statement_end(tokens, at);
        if (tokens[at].kind != gl_glsl_token_t::DIRECTIVE)
            read_statement(tokens, &decl);
        at = decl.end;
        decls.push_back(std::move(decl));
    }
    return decls;
}

std::string gl_glsl_decl_text(const gl_glsl_decl_t &decl, const char *storage,
        const gl_glsl_declarator_t *only) {
    std::string text;
    if (!decl.layout.empty()) {
        text += "layout(";
        for (size_t i = 0; i < decl.layout.size(); i++) {
            const gl_glsl_layout_t &entry = decl.layout[i];
            text += (i ? ", " : "") + entry.name + (entry.value.empty() ? "" : " = " + entry.value);
        }
        text += ") ";
    }
    for (const std::string &qualifier : decl.qualifiers) {
        if (qualifier != "varying" && qualifier != "attribute")
            text += qualifier + " ";
    }
    text += std::string(storage) + (storage[0] ? " " : "") + decl.type + decl.type_array + " ";
    if (decl.kind == GL_GLSL_DECL_BLOCK)
        text += decl.body + " ";
    bool first = true;
    for (const gl_glsl_declarator_t &name : decl.names) {
        if (only && &name != only)
            continue;
        text += (first ? "" : ", ") + name.name + name.array;
        first = false;
    }
    return text + ";";
}

int gl_glsl_slots(const gl_glsl_decl_t &decl, const gl_glsl_declarator_t *only,
        const gl_glsl_sizes_t &sizes) {
    if (decl.kind == GL_GLSL_DECL_BLOCK || decl.kind == GL_GLSL_DECL_STRUCT)
        return body_slots(decl.body, sizes);
    const int each = times(type_slots(decl.type, sizes),
            gl_glsl_array_count(decl.type_array, sizes));
    int total = 0;
    for (const gl_glsl_declarator_t &name : decl.names) {
        if (only && &name != only)
            continue;
        const int slots = times(each, gl_glsl_array_count(name.array, sizes));
        if (slots < 0)
            return -1;
        total += slots;
    }
    return total;
}
