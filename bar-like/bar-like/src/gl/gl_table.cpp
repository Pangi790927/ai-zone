/**
 * @file gl_table.cpp
 * This file defines what glad, the loader through which RecoilEngine reaches OpenGL, declares:
 * a pointer for every OpenGL function, a flag for every version and extension, and the
 * functions that load them. glad's own file would fill the pointers from a driver; here each
 * pointer leads to a slot of the layer of bar-like, and no driver is asked. The names come
 * from the list that src/gl/gl_names.awk makes of glad's header. 01-12-2026
 */

#include <type_traits>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_fixed.h"
#include "gl_layer/gl_pixels.h"

/* Every pointer of glad leads to the slot of its function from the start of the program, so a
call that comes before the layer is loaded is counted and does nothing. 01-12-2026 */
#define GL_FN(name) decltype(glad_gl##name) glad_gl##name = &GL_SLOT(name)::call;
#include "gl_names.inc"

/* The flags are 0 until the layer is loaded. 01-12-2026 */
#define GL_FLAG(name) int GLAD_GL_##name = 0;
#include "gl_names.inc"

struct gladGLversionStruct GLVersion = {0, 0};

const gl_fn_info_t gl_fn_infos[GL_CALL_COUNT] = {
#define GL_FN(name) {"gl" #name, &GL_SLOT(name)::answered},
#include "gl_names.inc"
};

const gl_flag_info_t gl_flag_infos[] = {
#define GL_FLAG(name) {"GL_" #name, &GLAD_GL_##name},
#include "gl_names.inc"
};

const int gl_flag_count = sizeof(gl_flag_infos) / sizeof(gl_flag_infos[0]);

namespace {

/* Lets a function that is named after another one, with ARB or EXT behind the name, be
answered as that one is, when it has no answer of its own and takes the same arguments. It
then also goes into display lists as that one does. 01-12-2026 */
template <typename alias_t, typename core_t>
void share_answer(alias_t *alias, core_t core, int alias_id, int core_id) {
    if constexpr (std::is_same_v<alias_t, core_t>) {
        if (*alias != nullptr)
            return;
        *alias = core;
        gl_list_takes[alias_id] = gl_list_takes[core_id];
    }
}

void install_aliases() {
#define GL_ALIAS(name, core) \
    share_answer(&GL_SLOT(name)::answer, GL_SLOT(core)::answer, GL_ID_##name, GL_ID_##core);
#include "gl_names.inc"
}

} // namespace

int gladLoadGL(void) {
    gl_mark_loading_thread();
    gl_install_caps();
    gl_install_state();
    gl_install_shading();
    gl_install_queries();
    gl_install_buffers();
    gl_install_textures();
    gl_install_shaders();
    gl_install_programs();
    gl_install_framebuffers();
    gl_install_objects();
    gl_install_uniforms();
    gl_install_vertex_arrays();
    gl_install_draws();
    gl_install_matrix();
    gl_install_immediate();
    gl_install_record();
    gl_install_lists();
    gl_install_pixels();
    gl_install_copies();
    install_aliases();
    GLVersion.major = 4;
    GLVersion.minor = 6;
    return 1;
}

int gladLoadGLLoader(GLADloadproc) {
    return gladLoadGL();
}
