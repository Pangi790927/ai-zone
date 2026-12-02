/**
 * @file gl_fixed_program.cpp
 * This file writes the shader programs that stand for fixed function. A draw that OpenGL
 * makes without a program is drawn by the renderer with a program all the same: the layer
 * writes one in the old dialect of GLSL, from the part of the state that decides its text,
 * and hands it to the translator, as it hands over the programs RecoilEngine and the game
 * write. The vertex stage transforms the vertex, lights it when lighting is on, and hands on
 * the texture coordinate and the distance fog grows with; the fragment stage applies the
 * texture and the fog. The alpha test is added by the translator, as for every program.
 * Everything else of the state, such as the matrices, the lights and the material, reaches a
 * program as the values of the old names it reads. 01-12-2026
 */

#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "gl_layer/gl_shaded.h"

namespace {

/* The name of the sampler of a program of fixed function. 01-12-2026 */
const char *const SAMPLER = "fixed_texture";

/* The names the material goes by in the text of the vertex stage, and for each the member of
the material it starts from. 01-12-2026 */
const char *const MATERIAL_PARTS[] = {"emission", "ambient", "diffuse", "specular"};

/* Answers whether a part of the material follows the colour of a vertex under a key.
01-12-2026 */
bool follows_colour(const gl_fixed_key_t &key, const std::string &part) {
    switch (key.material) {
        case GL_FIXED_MATERIAL_EMISSION: return part == "emission";
        case GL_FIXED_MATERIAL_AMBIENT: return part == "ambient";
        case GL_FIXED_MATERIAL_DIFFUSE: return part == "diffuse";
        case GL_FIXED_MATERIAL_SPECULAR: return part == "specular";
        case GL_FIXED_MATERIAL_AMBIENT_AND_DIFFUSE: return part == "ambient" || part == "diffuse";
    }
    return false;
}

/* Answers the statements that add what one light gives a vertex, as OpenGL defines it: a
light whose position has a fourth number of 0 shines along one direction, and any other
stands at a place, weakens with the distance and may be a spot. A power of 0 counts as 1.
01-12-2026 */
std::string light_text(const gl_fixed_key_t &key, int light) {
    const std::string source = "gl_LightSource[" + std::to_string(light) + "]";
    std::string text =
            "    {\n"
            "        vec3 to_light = L.position.xyz;\n"
            "        float weight = 1.0;\n"
            "        if (L.position.w != 0.0) {\n"
            "            to_light = to_light / L.position.w - eye.xyz / eye.w;\n"
            "            float apart = length(to_light);\n"
            "            weight = 1.0 / (L.constantAttenuation + L.linearAttenuation * apart\n"
            "                    + L.quadraticAttenuation * apart * apart);\n"
            "            if (L.spotCutoff != 180.0) {\n"
            "                float spot = dot(-normalize(to_light), normalize(L.spotDirection));\n"
            "                weight *= spot < L.spotCosCutoff ? 0.0\n"
            "                        : (L.spotExponent > 0.0 ? pow(spot, L.spotExponent) : 1.0);\n"
            "            }\n"
            "        }\n"
            "        to_light = normalize(to_light);\n"
            "        float facing = max(dot(normal, to_light), 0.0);\n"
            "        vec3 half_way = normalize(to_light + VIEWER);\n"
            "        float shine = facing <= 0.0 ? 0.0 : (gl_FrontMaterial.shininess > 0.0\n"
            "                ? pow(max(dot(normal, half_way), 0.0), gl_FrontMaterial.shininess)\n"
            "                : 1.0);\n"
            "        lit += weight * (ambient.rgb * L.ambient.rgb\n"
            "                + facing * diffuse.rgb * L.diffuse.rgb\n"
            "                + shine * specular.rgb * L.specular.rgb);\n"
            "    }\n";
    const std::string viewer = key.local_viewer ? "normalize(-eye.xyz / eye.w)"
            : "vec3(0.0, 0.0, 1.0)";
    for (size_t at = 0; (at = text.find("VIEWER")) != std::string::npos;)
        text.replace(at, 6, viewer);
    for (size_t at = 0; (at = text.find("L.")) != std::string::npos;)
        text.replace(at, 1, source);
    return text;
}

/* Answers the statements that give `colour` the colour lighting gives a vertex.
01-12-2026 */
std::string lighting_text(const gl_fixed_key_t &key) {
    std::string text = "    vec3 normal = gl_NormalMatrix * gl_Normal;\n";
    if (key.normalize)
        text += "    normal = normalize(normal);\n";
    for (const char *part : MATERIAL_PARTS) {
        text += std::string("    vec4 ") + part + " = "
                + (follows_colour(key, part) ? "gl_Color" : std::string("gl_FrontMaterial.") + part)
                + ";\n";
    }
    text += "    vec3 lit = emission.rgb + ambient.rgb * gl_LightModel.ambient.rgb;\n";
    for (int light = 0; light < GL_LIGHT_COUNT; light++) {
        if (key.lights & (1 << light))
            text += light_text(key, light);
    }
    return text + "    colour = vec4(lit, diffuse.a);\n";
}

/* Answers the vertex stage of a key. The distance fog grows with is taken as the depth of
the vertex in eye space, which is what drivers take. 01-12-2026 */
std::string vertex_text(const gl_fixed_key_t &key) {
    std::string text = "#version 120\nvoid main() {\n";
    text += key.transform ? "    gl_Position = ftransform();\n" : "    gl_Position = gl_Vertex;\n";
    text += "    vec4 colour = gl_Color;\n";
    if (key.lighting || key.fog != GL_FIXED_NO_FOG || key.point_distance)
        text += "    vec4 eye = gl_ModelViewMatrix * gl_Vertex;\n";
    if (key.lighting)
        text += lighting_text(key);
    text += "    gl_FrontColor = clamp(colour, 0.0, 1.0);\n";
    if (key.texture != GL_FIXED_UNTEXTURED)
        text += key.transform ? "    gl_TexCoord[0] = gl_TextureMatrix[0] * gl_MultiTexCoord0;\n"
                : "    gl_TexCoord[0] = gl_MultiTexCoord0;\n";
    if (key.fog != GL_FIXED_NO_FOG)
        text += "    gl_FogFragCoord = abs(eye.z / eye.w);\n";
    if (key.point_distance)
        text += "    float away = length(eye.xyz / eye.w);\n"
                "    gl_PointSize = clamp(gl_Point.size * sqrt(1.0\n"
                "            / (gl_Point.distanceConstantAttenuation\n"
                "            + gl_Point.distanceLinearAttenuation * away\n"
                "            + gl_Point.distanceQuadraticAttenuation * away * away)),\n"
                "            gl_Point.sizeMin, gl_Point.sizeMax);\n";
    return text + "}\n";
}

/* Answers the statements that apply the texture to `colour`. A channel the format of the
texture lacks is left as it is. 01-12-2026 */
std::string texture_text(const gl_fixed_key_t &key) {
    const char *op = key.texture == GL_FIXED_REPLACE ? " = " : " *= ";
    std::string text = std::string("    vec4 texel = texture2DProj(") + SAMPLER
            + ", gl_TexCoord[0]);\n";
    if (key.has_colour)
        text += std::string("    colour.rgb") + op + "texel.rgb;\n";
    if (key.has_alpha)
        text += std::string("    colour.a") + op + "texel.a;\n";
    return text;
}

/* Answers the statements that mix the colour of the fog into `colour`. 01-12-2026 */
std::string fog_text(const gl_fixed_key_t &key) {
    const char *share = "(gl_Fog.end - gl_FogFragCoord) * gl_Fog.scale";
    if (key.fog == GL_FIXED_FOG_EXP)
        share = "exp(-gl_Fog.density * gl_FogFragCoord)";
    if (key.fog == GL_FIXED_FOG_EXP2)
        share = "exp(-gl_Fog.density * gl_Fog.density * gl_FogFragCoord * gl_FogFragCoord)";
    return std::string("    colour.rgb = mix(gl_Fog.color.rgb, colour.rgb, clamp(") + share
            + ", 0.0, 1.0));\n";
}

std::string fragment_text(const gl_fixed_key_t &key) {
    std::string text = "#version 120\n";
    if (key.texture != GL_FIXED_UNTEXTURED)
        text += std::string("uniform sampler2D ") + SAMPLER + ";\n";
    text += "void main() {\n    vec4 colour = gl_Color;\n";
    if (key.texture != GL_FIXED_UNTEXTURED)
        text += texture_text(key);
    if (key.fog != GL_FIXED_NO_FOG)
        text += fog_text(key);
    return text + "    gl_FragColor = colour;\n}\n";
}

/* Writes and translates the program of a key. 01-12-2026 */
std::unique_ptr<gl_program_t> make_program(const gl_fixed_key_t &key) {
    gl_glsl_request_t request;
    request.sources.push_back({GL_GLSL_VERTEX, vertex_text(key)});
    request.sources.push_back({GL_GLSL_FRAGMENT, fragment_text(key)});
    auto program = std::make_unique<gl_program_t>();
    program->translation = gl_glsl_translate(request);
    program->linked = true;
    if (!program->translation->translated) {
        fprintf(stderr, "[bar-like gl] a program of fixed function was not translated, and its "
                "draws are left out: %s\n", program->translation->log.c_str());
        return nullptr;
    }
    gl_uniforms_start(program.get());
    return program;
}

} // namespace

gl_program_t *gl_fixed_program(const gl_fixed_key_t &key) {
    using bytes_t = std::array<uint8_t, sizeof(gl_fixed_key_t)>;
    static std::map<bytes_t, std::unique_ptr<gl_program_t>> made;
    bytes_t bytes;
    memcpy(bytes.data(), &key, bytes.size());
    const auto found = made.find(bytes);
    if (found != made.end())
        return found->second.get();
    return (made[bytes] = make_program(key)).get();
}

void gl_fixed_feed_texture(const gl_program_t &program, gl_frame_texture_t texture,
        gl_frame_program_draw_t *draw) {
    for (const gl_glsl_uniform_t &uniform : program.translation->uniforms) {
        if (uniform.binding < 0)
            continue;
        texture.binding = (uint32_t)uniform.binding;
        texture.element = 0;
        draw->textures.push_back(std::move(texture));
        return;
    }
}
