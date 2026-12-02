/**
 * @file gl_glsl_names.cpp
 * This file replaces, in the tokens of a source, the names that GLSL for Vulkan lacks or
 * gives another meaning: the state, the vertex inputs and the outputs of the compatibility
 * profile, the old names of the texture functions, and the built-in counters of a draw. Each
 * old name becomes a name beginning with `_bl_`, which the translator declares itself: a
 * uniform the caller fills from the matrix stacks, an input fed from the vertex state, a
 * value handed from the vertex stage to the fragment stage, or a small function. 01-12-2026
 */

#include <cstdlib>
#include <cstring>

#include "gl_glsl/gl_glsl_parts.h"

namespace {

/* What a new name is, which decides how it is declared. 01-12-2026 */
enum role_t : uint8_t { UNIFORM, INPUT, VARYING, OUTPUT, PLAIN, FUNCTION, EXPRESSION, TYPE };

/* The stages an old name is replaced in, as bits: the vertex stage, the fragment stage, the
geometry stage, the first two, and all of them. 01-12-2026 */
const uint8_t IN_VERTEX = 1, IN_FRAGMENT = 2, IN_GEOMETRY = 4, IN_BOTH = 3, IN_ALL = 7;

/* One old name: the stages it is replaced in, what takes its place, and the GLSL type the
new name is declared with. 01-12-2026 */
struct old_name_t {
    const char *old;
    uint8_t stages;
    role_t role;
    const char *replacement;
    const char *type;
};

const old_name_t OLD_NAMES[] = {
    {"gl_ModelViewMatrix", IN_ALL, UNIFORM, "_bl_ModelViewMatrix", "mat4"},
    {"gl_ProjectionMatrix", IN_ALL, UNIFORM, "_bl_ProjectionMatrix", "mat4"},
    {"gl_ModelViewProjectionMatrix", IN_ALL, UNIFORM, "_bl_ModelViewProjectionMatrix", "mat4"},
    {"gl_ModelViewMatrixInverse", IN_ALL, UNIFORM, "_bl_ModelViewMatrixInverse", "mat4"},
    {"gl_ProjectionMatrixInverse", IN_ALL, UNIFORM, "_bl_ProjectionMatrixInverse", "mat4"},
    {"gl_ModelViewProjectionMatrixInverse", IN_ALL, UNIFORM,
            "_bl_ModelViewProjectionMatrixInverse", "mat4"},
    {"gl_ModelViewMatrixTranspose", IN_ALL, UNIFORM, "_bl_ModelViewMatrixTranspose", "mat4"},
    {"gl_ProjectionMatrixTranspose", IN_ALL, UNIFORM, "_bl_ProjectionMatrixTranspose", "mat4"},
    {"gl_NormalMatrix", IN_ALL, UNIFORM, "_bl_NormalMatrix", "mat3"},
    {"gl_TextureMatrix", IN_ALL, UNIFORM, "_bl_TextureMatrix", "mat4"},
    {"gl_Fog", IN_ALL, UNIFORM, "_bl_Fog", "_bl_fog_t"},
    {"gl_ClipPlane", IN_ALL, UNIFORM, "_bl_ClipPlane", "vec4"},
    /* The lights, the materials and the points of fixed function. 01-12-2026 */
    {"gl_LightSource", IN_ALL, UNIFORM, "_bl_LightSource", "_bl_light_t"},
    {"gl_LightModel", IN_ALL, UNIFORM, "_bl_LightModel", "_bl_light_model_t"},
    {"gl_FrontMaterial", IN_ALL, UNIFORM, "_bl_FrontMaterial", "_bl_material_t"},
    {"gl_BackMaterial", IN_ALL, UNIFORM, "_bl_BackMaterial", "_bl_material_t"},
    {"gl_FrontLightModelProduct", IN_ALL, UNIFORM, "_bl_FrontLightModelProduct", "_bl_scene_t"},
    {"gl_BackLightModelProduct", IN_ALL, UNIFORM, "_bl_BackLightModelProduct", "_bl_scene_t"},
    {"gl_FrontLightProduct", IN_ALL, UNIFORM, "_bl_FrontLightProduct", "_bl_light_product_t"},
    {"gl_BackLightProduct", IN_ALL, UNIFORM, "_bl_BackLightProduct", "_bl_light_product_t"},
    {"gl_Point", IN_ALL, UNIFORM, "_bl_Point", "_bl_point_t"},
    {"gl_FogParameters", IN_ALL, TYPE, "_bl_fog_t", ""},
    {"gl_LightSourceParameters", IN_ALL, TYPE, "_bl_light_t", ""},
    {"gl_LightModelParameters", IN_ALL, TYPE, "_bl_light_model_t", ""},
    {"gl_MaterialParameters", IN_ALL, TYPE, "_bl_material_t", ""},
    {"gl_LightModelProducts", IN_ALL, TYPE, "_bl_scene_t", ""},
    {"gl_LightProducts", IN_ALL, TYPE, "_bl_light_product_t", ""},
    {"gl_PointParameters", IN_ALL, TYPE, "_bl_point_t", ""},
    {"gl_Vertex", IN_VERTEX, INPUT, "_bl_Vertex", "vec4"},
    {"gl_Normal", IN_VERTEX, INPUT, "_bl_Normal", "vec3"},
    {"gl_Color", IN_VERTEX, INPUT, "_bl_Color", "vec4"},
    {"gl_MultiTexCoord0", IN_VERTEX, INPUT, "_bl_MultiTexCoord0", "vec4"},
    {"gl_MultiTexCoord1", IN_VERTEX, INPUT, "_bl_MultiTexCoord1", "vec4"},
    {"gl_MultiTexCoord2", IN_VERTEX, INPUT, "_bl_MultiTexCoord2", "vec4"},
    {"gl_MultiTexCoord3", IN_VERTEX, INPUT, "_bl_MultiTexCoord3", "vec4"},
    {"gl_FrontColor", IN_VERTEX, VARYING, "_bl_FrontColor", "vec4"},
    {"gl_Color", IN_FRAGMENT, VARYING, "_bl_FrontColor", "vec4"},
    {"gl_FrontSecondaryColor", IN_VERTEX, VARYING, "_bl_FrontSecondaryColor", "vec4"},
    {"gl_SecondaryColor", IN_FRAGMENT, VARYING, "_bl_FrontSecondaryColor", "vec4"},
    {"gl_TexCoord", IN_BOTH, VARYING, "_bl_TexCoord", "vec4"},
    {"gl_FogFragCoord", IN_BOTH, VARYING, "_bl_FogFragCoord", "float"},
    /* The colours of faces that look away, and the vertex that clip planes of fixed function
    cut with, are written and never read. 01-12-2026 */
    {"gl_BackColor", IN_VERTEX, PLAIN, "_bl_BackColor", "vec4"},
    {"gl_BackSecondaryColor", IN_VERTEX, PLAIN, "_bl_BackSecondaryColor", "vec4"},
    {"gl_ClipVertex", IN_VERTEX, PLAIN, "_bl_ClipVertex", "vec4"},
    {"gl_ClipDistance", IN_VERTEX | IN_GEOMETRY, PLAIN, "_bl_ClipDistance", "float"},
    /* A geometry stage emits its vertices through a function of the translator's own.
    01-12-2026 */
    {"EmitVertex", IN_GEOMETRY, FUNCTION, "_bl_emit", ""},
    {"gl_FragColor", IN_FRAGMENT, OUTPUT, "_bl_FragColor", "vec4"},
    {"gl_FragData", IN_FRAGMENT, OUTPUT, "_bl_FragData", "vec4"},
    {"gl_VertexID", IN_VERTEX, EXPRESSION, "(gl_VertexIndex + _bl_draw.draw.x)", ""},
    {"gl_InstanceID", IN_VERTEX, EXPRESSION, "gl_InstanceIndex", ""},
    {"gl_BaseVertex", IN_VERTEX, EXPRESSION, "_bl_draw.draw.y", ""},
    {"gl_BaseVertexARB", IN_VERTEX, EXPRESSION, "_bl_draw.draw.y", ""},
    {"gl_BaseInstance", IN_VERTEX, EXPRESSION, "_bl_draw.draw.z", ""},
    {"gl_BaseInstanceARB", IN_VERTEX, EXPRESSION, "_bl_draw.draw.z", ""},
    {"gl_DrawID", IN_VERTEX, EXPRESSION, "_bl_draw.draw.w", ""},
    {"gl_DrawIDARB", IN_VERTEX, EXPRESSION, "_bl_draw.draw.w", ""},
    {"ftransform", IN_VERTEX, FUNCTION, "_bl_ftransform", ""},
    {"shadow2D", IN_ALL, FUNCTION, "_bl_shadow2D", ""},
    {"shadow2DProj", IN_ALL, FUNCTION, "_bl_shadow2DProj", ""},
    {"texture1D", IN_ALL, EXPRESSION, "texture", ""},
    {"texture2D", IN_ALL, EXPRESSION, "texture", ""},
    {"texture3D", IN_ALL, EXPRESSION, "texture", ""},
    {"textureCube", IN_ALL, EXPRESSION, "texture", ""},
    {"texture2DRect", IN_ALL, EXPRESSION, "texture", ""},
    {"texture2DArray", IN_ALL, EXPRESSION, "texture", ""},
    {"texture1DLod", IN_ALL, EXPRESSION, "textureLod", ""},
    {"texture2DLod", IN_ALL, EXPRESSION, "textureLod", ""},
    {"texture3DLod", IN_ALL, EXPRESSION, "textureLod", ""},
    {"textureCubeLod", IN_ALL, EXPRESSION, "textureLod", ""},
    {"texture1DProj", IN_ALL, EXPRESSION, "textureProj", ""},
    {"texture2DProj", IN_ALL, EXPRESSION, "textureProj", ""},
    {"texture3DProj", IN_ALL, EXPRESSION, "textureProj", ""},
    {"texture2DRectProj", IN_ALL, EXPRESSION, "textureProj", ""},
    {"texture2DProjLod", IN_ALL, EXPRESSION, "textureProjLod", ""},
    {"texture2DGradARB", IN_ALL, EXPRESSION, "textureGrad", ""},
    {"texture2DGrad", IN_ALL, EXPRESSION, "textureGrad", ""},
};

/* The functions that stand for old built-in functions, by their new names. 01-12-2026 */
struct helper_t {
    const char *name;
    const char *text;
};

const helper_t HELPERS[] = {
    {"_bl_ftransform",
            "vec4 _bl_ftransform() { return _bl_ModelViewProjectionMatrix * _bl_Vertex; }\n"},
    {"_bl_shadow2D",
            "vec4 _bl_shadow2D(sampler2DShadow s, vec3 c) { return vec4(texture(s, c)); }\n"},
    {"_bl_shadow2DProj", "vec4 _bl_shadow2DProj(sampler2DShadow s, vec4 c) "
            "{ return vec4(textureProj(s, c)); }\n"},
};

/* The structs of the compatibility profile that the uniforms above are declared with, by the
names they have here; their members keep the names GLSL gives them. 01-12-2026 */
struct old_struct_t {
    const char *type;
    const char *text;
};

const old_struct_t STRUCTS[] = {
    {"_bl_fog_t", "struct _bl_fog_t { vec4 color; float density; float start; float end; "
            "float scale; };\n"},
    {"_bl_light_t", "struct _bl_light_t { vec4 ambient; vec4 diffuse; vec4 specular; "
            "vec4 position; vec4 halfVector; vec3 spotDirection; float spotExponent; "
            "float spotCutoff; float spotCosCutoff; float constantAttenuation; "
            "float linearAttenuation; float quadraticAttenuation; };\n"},
    {"_bl_light_model_t", "struct _bl_light_model_t { vec4 ambient; };\n"},
    {"_bl_material_t", "struct _bl_material_t { vec4 emission; vec4 ambient; vec4 diffuse; "
            "vec4 specular; float shininess; };\n"},
    {"_bl_scene_t", "struct _bl_scene_t { vec4 sceneColor; };\n"},
    {"_bl_light_product_t", "struct _bl_light_product_t { vec4 ambient; vec4 diffuse; "
            "vec4 specular; };\n"},
    {"_bl_point_t", "struct _bl_point_t { float size; float sizeMin; float sizeMax; "
            "float fadeThresholdSize; float distanceConstantAttenuation; "
            "float distanceLinearAttenuation; float distanceQuadraticAttenuation; };\n"},
};

/* The most lights fixed function has. 01-12-2026 */
const int MOST_LIGHTS = 8;

const old_name_t *find_old(const std::string &name, gl_glsl_stage_t stage) {
    const uint8_t bit = stage == GL_GLSL_VERTEX ? IN_VERTEX
            : stage == GL_GLSL_FRAGMENT ? IN_FRAGMENT : IN_GEOMETRY;
    for (const old_name_t &known : OLD_NAMES) {
        if ((known.stages & bit) && name == known.old)
            return &known;
    }
    return nullptr;
}

const old_name_t *find_new(const std::string &name, role_t role) {
    for (const old_name_t &known : OLD_NAMES) {
        if (known.role == role && name == known.replacement)
            return &known;
    }
    return nullptr;
}

/* Answers the whole number the tokens `[ n ]` after a place hold, or -1 when what follows is
anything else. 01-12-2026 */
int literal_index(const gl_glsl_tokens_t &tokens, size_t at) {
    if (at + 3 >= tokens.size() || !tokens[at + 1].is("[") || !tokens[at + 3].is("]")
            || tokens[at + 2].kind != gl_glsl_token_t::NUMBER)
        return -1;
    return atoi(tokens[at + 2].text.c_str());
}

/* Remembers how many elements of an array a use at a place needs: one more than a plain
index, and the most the array can have for any other index. 01-12-2026 */
void note_elements(const gl_glsl_tokens_t &tokens, size_t at, int most, int *needed) {
    const int index = literal_index(tokens, at);
    *needed = std::max(*needed, index < 0 || index >= most ? most : index + 1);
}

/* Replaces the old name at one token. 01-12-2026 */
std::string rename_at(gl_glsl_text_t *text, size_t at, const old_name_t &old) {
    gl_glsl_tokens_t &tokens = text->tokens;
    const bool called = at + 1 < tokens.size() && tokens[at + 1].is("(");
    const bool is_function = old.role == FUNCTION || !strncmp(old.old, "texture", 7);
    if (is_function && !called)
        return "";
    const std::string replacement = old.replacement;
    if (replacement == "_bl_FragData") {
        const int index = literal_index(tokens, at);
        if (index < 0 || index > 7)
            return "gl_FragData is written at an index that is not a plain number";
        text->frag_data.insert(index);
        gl_glsl_replace(&tokens, at, at + 4, replacement + "_" + std::to_string(index));
        return "";
    }
    if (replacement == "_bl_TexCoord")
        note_elements(tokens, at, 8, &text->tex_coords);
    if (replacement == "_bl_TextureMatrix")
        note_elements(tokens, at, 8, &text->texture_matrices);
    if (replacement == "_bl_ClipDistance")
        note_elements(tokens, at, 8, &text->clip_distances);
    if (replacement == "_bl_LightSource" || replacement == "_bl_FrontLightProduct"
            || replacement == "_bl_BackLightProduct")
        note_elements(tokens, at, MOST_LIGHTS, &text->lights);
    if (replacement == "_bl_ftransform") {
        text->used.insert("_bl_ModelViewProjectionMatrix");
        text->used.insert("_bl_Vertex");
    }
    tokens[at].text = replacement;
    if (old.role != EXPRESSION)
        text->used.insert(replacement);
    return "";
}

/* Answers the declarations of the structs that the names a stage uses are declared with, each
once: the type of a uniform, or a type the source names itself. 01-12-2026 */
std::string struct_texts(const gl_glsl_text_t &text) {
    std::set<std::string> types;
    for (const std::string &name : text.used) {
        if (const old_name_t *uniform = find_new(name, UNIFORM))
            types.insert(uniform->type);
        if (find_new(name, TYPE))
            types.insert(name);
    }
    std::string texts;
    for (const old_struct_t &known : STRUCTS) {
        if (types.count(known.type))
            texts += known.text;
    }
    return texts;
}

/* Answers the array part of the declaration of a uniform that is an array, and nothing for
any other. 01-12-2026 */
std::string array_part(const gl_glsl_text_t &text, const std::string &name) {
    int count = 0;
    if (name == "_bl_TextureMatrix")
        count = text.texture_matrices;
    else if (name == "_bl_ClipPlane")
        count = 6;
    else if (name == "_bl_LightSource" || name == "_bl_FrontLightProduct"
            || name == "_bl_BackLightProduct")
        count = text.lights;
    return count > 0 ? "[" + std::to_string(count) + "]" : "";
}

} // namespace

std::string gl_glsl_rename(gl_glsl_text_t *text) {
    gl_glsl_tokens_t &tokens = text->tokens;
    for (size_t at = 0; at < tokens.size(); at++) {
        if (tokens[at].kind != gl_glsl_token_t::WORD || (at > 0 && tokens[at - 1].is(".")))
            continue;
        const old_name_t *old = find_old(tokens[at].text, text->stage);
        if (!old)
            continue;
        const std::string fault = rename_at(text, at, *old);
        if (!fault.empty())
            return fault;
    }
    return "";
}

std::string gl_glsl_old_head(const gl_glsl_text_t &text) {
    std::string head = struct_texts(text);
    for (const std::string &name : text.used) {
        const old_name_t *uniform = find_new(name, UNIFORM);
        const old_name_t *plain = find_new(name, PLAIN);
        if (name == "_bl_ClipDistance")
            head += "float _bl_ClipDistance[" + std::to_string(text.clip_distances) + "];\n";
        else if (uniform)
            head += std::string("uniform ") + uniform->type + " " + name
                    + array_part(text, name) + ";\n";
        else if (plain)
            head += std::string(plain->type) + " " + name + ";\n";
    }
    return head;
}

std::string gl_glsl_old_helpers(const gl_glsl_text_t &text) {
    std::string helpers;
    for (const helper_t &helper : HELPERS) {
        if (text.used.count(helper.name))
            helpers += helper.text;
    }
    return helpers;
}

uint8_t gl_glsl_old_input(const std::string &name, const char **type) {
    const old_name_t *input = find_new(name, INPUT);
    if (!input)
        return GL_GLSL_INPUT_OWN;
    *type = input->type;
    if (name == "_bl_Vertex")
        return GL_GLSL_INPUT_VERTEX;
    if (name == "_bl_Normal")
        return GL_GLSL_INPUT_NORMAL;
    if (name == "_bl_Color")
        return GL_GLSL_INPUT_COLOR;
    return (uint8_t)(GL_GLSL_INPUT_TEXCOORD0 + (name.back() - '0'));
}

bool gl_glsl_old_varying(const std::string &name, const char **type) {
    const old_name_t *varying = find_new(name, VARYING);
    if (varying)
        *type = varying->type;
    return varying != nullptr;
}
