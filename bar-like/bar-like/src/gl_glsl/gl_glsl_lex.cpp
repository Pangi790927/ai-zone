/**
 * @file gl_glsl_lex.cpp
 * This file cuts a GLSL source into tokens and puts tokens together again, and it reads the
 * two small kinds of expression the translator has to understand: the size of an array, made
 * of whole numbers and of constants of the source, and an initializer made of plain numbers.
 * 01-12-2026
 */

#include <cctype>
#include <cstdlib>

#include "gl_glsl/gl_glsl_parts.h"

namespace {

bool is_word_char(char c) {
    return isalnum((unsigned char)c) || c == '_';
}

/* Moves past the space and the comments at `at`, and answers them as one text. 01-12-2026 */
std::string take_space(const std::string &text, size_t *at) {
    const size_t start = *at;
    size_t i = start;
    while (i < text.size()) {
        if (isspace((unsigned char)text[i])) {
            i++;
        } else if (text.compare(i, 2, "//") == 0) {
            i = std::min(text.find('\n', i), text.size());
        } else if (text.compare(i, 2, "/*") == 0) {
            const size_t close = text.find("*/", i + 2);
            i = close == std::string::npos ? text.size() : close + 2;
        } else {
            break;
        }
    }
    *at = i;
    return text.substr(start, i - start);
}

/* Answers where a number that begins at `at` ends; the sign of an exponent belongs to it.
01-12-2026 */
size_t number_end(const std::string &text, size_t at) {
    size_t i = at;
    while (i < text.size() && (is_word_char(text[i]) || text[i] == '.')) {
        const bool exponent = (text[i] == 'e' || text[i] == 'E') && text.compare(at, 2, "0x") != 0
                && text.compare(at, 2, "0X") != 0;
        i++;
        if (exponent && i < text.size() && (text[i] == '+' || text[i] == '-'))
            i++;
    }
    return i;
}

/* A reader of an expression of whole numbers: sums, products and brackets over numbers and
the constants of a source. 01-12-2026 */
struct int_reader_t {
    const gl_glsl_tokens_t &tokens;
    const gl_glsl_sizes_t &sizes;
    size_t at = 0;
    bool failed = false;

    const std::string &peek() const {
        static const std::string none;
        return at < tokens.size() ? tokens[at].text : none;
    }

    long primary() {
        if (at >= tokens.size()) {
            failed = true;
            return 0;
        }
        const gl_glsl_token_t &token = tokens[at++];
        if (token.is("(")) {
            const long value = sum();
            failed |= peek() != ")";
            at++;
            return value;
        }
        if (token.is("-"))
            return -primary();
        if (token.kind == gl_glsl_token_t::NUMBER
                && token.text.find_first_of(".eE") == std::string::npos)
            return strtol(token.text.c_str(), nullptr, 0);
        const auto constant = sizes.constants.find(token.text);
        failed |= constant == sizes.constants.end();
        return failed ? 0 : constant->second;
    }

    long product() {
        long value = primary();
        while (peek() == "*" || peek() == "/" || peek() == "%") {
            const char op = tokens[at++].text[0];
            const long right = primary();
            failed |= op != '*' && right == 0;
            if (!failed)
                value = op == '*' ? value * right : op == '/' ? value / right : value % right;
        }
        return value;
    }

    long sum() {
        long value = product();
        while (peek() == "+" || peek() == "-") {
            const char op = tokens[at++].text[0];
            const long right = product();
            value = op == '+' ? value + right : value - right;
        }
        return value;
    }
};

/* Reads a whole text as an expression of whole numbers; false when it is anything else.
01-12-2026 */
bool read_int(const std::string &text, const gl_glsl_sizes_t &sizes, long *value) {
    const gl_glsl_tokens_t tokens = gl_glsl_lex(text);
    int_reader_t reader{tokens, sizes};
    *value = reader.sum();
    return !reader.failed && reader.at == tokens.size();
}

bool is_number(const gl_glsl_token_t &token, double *value) {
    if (token.is("true") || token.is("false")) {
        *value = token.is("true");
        return true;
    }
    if (token.kind != gl_glsl_token_t::NUMBER)
        return false;
    *value = strtod(token.text.c_str(), nullptr);
    return true;
}

} // namespace

gl_glsl_tokens_t gl_glsl_lex(const std::string &text) {
    gl_glsl_tokens_t tokens;
    size_t at = 0;
    bool line_start = true;
    while (true) {
        gl_glsl_token_t token;
        token.space = take_space(text, &at);
        line_start |= token.space.find('\n') != std::string::npos;
        if (at >= text.size())
            return tokens;
        size_t end = at + 1;
        const char c = text[at];
        if (c == '#' && line_start) {
            token.kind = gl_glsl_token_t::DIRECTIVE;
            end = std::min(text.find('\n', at), text.size());
        } else if (isdigit((unsigned char)c)
                || (c == '.' && at + 1 < text.size() && isdigit((unsigned char)text[at + 1]))) {
            token.kind = gl_glsl_token_t::NUMBER;
            end = number_end(text, at);
        } else if (is_word_char(c)) {
            token.kind = gl_glsl_token_t::WORD;
            while (end < text.size() && is_word_char(text[end]))
                end++;
        }
        token.text = text.substr(at, end - at);
        tokens.push_back(token);
        at = end;
        line_start = false;
    }
}

std::string gl_glsl_join(const gl_glsl_tokens_t &tokens, size_t begin, size_t end) {
    std::string text;
    for (size_t i = begin; i < end && i < tokens.size(); i++) {
        text += i == begin ? "" : tokens[i].space;
        text += tokens[i].text;
    }
    return text;
}

void gl_glsl_replace(gl_glsl_tokens_t *tokens, size_t begin, size_t end,
        const std::string &text) {
    for (size_t i = begin; i < end; i++) {
        gl_glsl_token_t &token = (*tokens)[i];
        token.text = i == begin ? text : "";
        if (i == begin)
            continue;
        std::string breaks;
        for (char c : token.space)
            breaks += c == '\n' ? "\n" : "";
        token.space = breaks;
    }
}

int gl_glsl_array_count(const std::string &array, const gl_glsl_sizes_t &sizes) {
    if (array.empty())
        return 1;
    /* An array of arrays has its counts multiplied. 01-12-2026 */
    long count = 1;
    size_t at = 0;
    while (at < array.size()) {
        const size_t open = array.find('[', at);
        const size_t close = array.find(']', at);
        if (open == std::string::npos || close == std::string::npos || close < open)
            return -1;
        long one = 0;
        if (!read_int(array.substr(open + 1, close - open - 1), sizes, &one) || one <= 0)
            return -1;
        count *= one;
        at = close + 1;
    }
    return (int)count;
}

void gl_glsl_note_sizes(const gl_glsl_decl_t &decl, gl_glsl_sizes_t *sizes) {
    if (decl.kind == GL_GLSL_DECL_STRUCT) {
        sizes->structs[decl.type] = gl_glsl_slots(decl, nullptr, *sizes);
        return;
    }
    const bool constant = decl.kind == GL_GLSL_DECL_VARIABLE
            && (decl.type == "int" || decl.type == "uint");
    for (const gl_glsl_declarator_t &name : decl.names) {
        long value = 0;
        if (constant && name.array.empty() && read_int(name.initial, *sizes, &value))
            sizes->constants[name.name] = (int)value;
    }
}

bool gl_glsl_literal(const std::string &text, std::vector<double> *values) {
    const gl_glsl_tokens_t tokens = gl_glsl_lex(text);
    values->clear();
    double sign = 1;
    for (size_t i = 0; i < tokens.size(); i++) {
        const gl_glsl_token_t &token = tokens[i];
        double value = 0;
        if (is_number(token, &value)) {
            values->push_back(sign * value);
            sign = 1;
        } else if (token.is("-")) {
            sign = -sign;
        } else if (token.kind == gl_glsl_token_t::WORD && i + 1 < tokens.size()
                && tokens[i + 1].is("(")) {
            /* The name of a constructor, such as vec4, adds nothing. 01-12-2026 */
        } else if (!token.is("(") && !token.is(")") && !token.is(",") && !token.is("+")
                && !token.text.empty()) {
            return false;
        }
    }
    return !values->empty();
}
