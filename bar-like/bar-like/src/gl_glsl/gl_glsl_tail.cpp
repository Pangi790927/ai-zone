/**
 * @file gl_glsl_tail.cpp
 * This file holds the GLSL that the translator writes around the source of every stage. The
 * head declares the block of push constants through which a draw tells the shader what the
 * state of OpenGL would tell it. The tail is the real main function: it calls the main of
 * the source and then does what OpenGL does after a shader. After the vertex stage it brings
 * the position from the clip space of OpenGL to the one of Vulkan, lets through only the
 * clip distances that are switched on, and sets the size of a point that the state gives; in
 * a program with a geometry stage the position is brought over where that stage emits a
 * vertex instead.
 * After the fragment stage it applies the alpha test. 01-12-2026
 */

#include "gl_glsl/gl_glsl_parts.h"

const char *const GL_GLSL_MAIN = "_bl_main";

const char *const GL_GLSL_EMIT = "_bl_emit";

const char *const GL_GLSL_HEAD =
        "#version 460\n"
        "layout(push_constant) uniform _bl_draw_t { vec4 params; ivec4 flags; ivec4 clip; "
        "ivec4 draw; } _bl_draw;\n";

namespace {

/* The function of the fragment tail: the alpha test. 01-12-2026 */
const char *const FRAGMENT_FUNCTIONS =
        "bool _bl_alpha_passes(float alpha) {\n"
        "    float ref = _bl_draw.params.x;\n"
        "    switch (_bl_draw.flags.x) {\n"
        "        case 0: return false;\n"
        "        case 1: return alpha < ref;\n"
        "        case 2: return alpha == ref;\n"
        "        case 3: return alpha <= ref;\n"
        "        case 4: return alpha > ref;\n"
        "        case 5: return alpha != ref;\n"
        "        case 6: return alpha >= ref;\n"
        "    }\n"
        "    return true;\n"
        "}\n";

/* Answers the statements that bring the position a stage hands to the rasterizer from the
clip space of OpenGL to the one of Vulkan and let through only the clip distances that are
switched on. 01-12-2026 */
std::string to_vulkan(int clip_distances) {
    std::string text;
    for (int i = 0; i < clip_distances; i++) {
        const std::string n = std::to_string(i);
        text += "    gl_ClipDistance[" + n + "] = (_bl_draw.clip.w & " + std::to_string(1 << i)
                + ") != 0 ? _bl_ClipDistance[" + n + "] : 1.0;\n";
    }
    return text
            + "    if (_bl_draw.clip.x != 0)\n"
            "        gl_Position.z = (gl_Position.z + gl_Position.w) * 0.5;\n"
            "    if (_bl_draw.clip.y != 0) gl_Position.y = -gl_Position.y;\n";
}

/* The vertex stage sets the size of a point when the state gives it. With a geometry stage
after it, it leaves the position as OpenGL has it. 01-12-2026 */
std::string vertex_tail(int clip_distances, bool last) {
    std::string tail = "\nvoid main() {\n    _bl_main();\n";
    if (last)
        tail += to_vulkan(clip_distances);
    return tail + "    if (_bl_draw.clip.z == 0) gl_PointSize = _bl_draw.params.y;\n}\n";
}

std::string fragment_tail(const std::string &output) {
    if (output.empty())
        return "\nvoid main() {\n    _bl_main();\n}\n";
    return std::string("\n") + FRAGMENT_FUNCTIONS
            + "void main() {\n    _bl_main();\n"
            "    if (!_bl_alpha_passes(" + output + ".a)) discard;\n}\n";
}

} // namespace

std::string gl_glsl_tail(gl_glsl_stage_t stage, const std::string &output, int clip_distances,
        bool last) {
    if (stage == GL_GLSL_VERTEX)
        return vertex_tail(clip_distances, last);
    if (stage == GL_GLSL_FRAGMENT)
        return fragment_tail(output);
    return "\nvoid main() {\n    _bl_main();\n}\n";
}

std::string gl_glsl_emit(int clip_distances) {
    return std::string("void ") + GL_GLSL_EMIT + "() {\n" + to_vulkan(clip_distances)
            + "    EmitVertex();\n}\n";
}
