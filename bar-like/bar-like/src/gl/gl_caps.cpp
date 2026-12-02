/**
 * @file gl_caps.cpp
 * This file says what the OpenGL layer of bar-like is: its name and version, the extensions it
 * reports and the limits it has. It reports OpenGL 4.6 with the compatibility profile, so that
 * RecoilEngine and the game switch nothing off for want of a capability. The limits are the
 * ones common to desktop drivers; a later stage takes them from the Vulkan device. 01-12-2026
 */

#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_model.h"

namespace {

const char *const VENDOR = "bar-like";
const char *const RENDERER = "bar-like OpenGL layer on Vulkan";
const char *const VERSION = "4.6.0 bar-like";
const char *const GLSL_VERSION = "4.60 bar-like";

/* The extensions the layer reports, without their `GL_`: the ones that OpenGL 4.6 took in,
the old ones that the compatibility profile keeps, and the few of EXT and NV that Recoil asks
for by name. The extensions through which a driver tells its video memory, GL_NVX_gpu_memory_info
and GL_ATI_meminfo, are not reported. Neither are the two of the old assembly programs,
GL_ARB_vertex_program and GL_ARB_fragment_program, so that Recoil keeps to the kinds of water
it draws with GLSL. 01-12-2026 */
const char *const EXTENSIONS =
    "ARB_ES2_compatibility ARB_ES3_1_compatibility ARB_ES3_compatibility ARB_arrays_of_arrays "
    "ARB_base_instance ARB_blend_func_extended ARB_buffer_storage ARB_clear_buffer_object "
    "ARB_clear_texture ARB_clip_control ARB_color_buffer_float ARB_compatibility "
    "ARB_compressed_texture_pixel_storage ARB_compute_shader ARB_conditional_render_inverted "
    "ARB_conservative_depth ARB_copy_buffer ARB_copy_image ARB_cull_distance ARB_debug_output "
    "ARB_depth_buffer_float ARB_depth_clamp ARB_depth_texture ARB_derivative_control "
    "ARB_direct_state_access ARB_draw_buffers ARB_draw_buffers_blend "
    "ARB_draw_elements_base_vertex ARB_draw_indirect ARB_draw_instanced ARB_enhanced_layouts "
    "ARB_explicit_attrib_location ARB_explicit_uniform_location "
    "ARB_fragment_coord_conventions ARB_fragment_layer_viewport "
    "ARB_fragment_shader ARB_framebuffer_no_attachments ARB_framebuffer_object "
    "ARB_framebuffer_sRGB ARB_geometry_shader4 ARB_get_program_binary "
    "ARB_get_texture_sub_image ARB_gl_spirv ARB_gpu_shader5 ARB_gpu_shader_fp64 "
    "ARB_half_float_pixel ARB_half_float_vertex ARB_imaging ARB_indirect_parameters "
    "ARB_instanced_arrays ARB_internalformat_query ARB_internalformat_query2 "
    "ARB_invalidate_subdata ARB_map_buffer_alignment ARB_map_buffer_range ARB_multi_bind "
    "ARB_multi_draw_indirect ARB_multisample ARB_multitexture ARB_occlusion_query "
    "ARB_occlusion_query2 ARB_pipeline_statistics_query ARB_pixel_buffer_object "
    "ARB_point_parameters ARB_point_sprite ARB_polygon_offset_clamp "
    "ARB_program_interface_query ARB_provoking_vertex ARB_query_buffer_object "
    "ARB_robust_buffer_access_behavior ARB_sample_shading ARB_sampler_objects "
    "ARB_seamless_cube_map ARB_separate_shader_objects ARB_shader_atomic_counter_ops "
    "ARB_shader_atomic_counters ARB_shader_bit_encoding ARB_shader_draw_parameters "
    "ARB_shader_group_vote ARB_shader_image_load_store ARB_shader_image_size "
    "ARB_shader_objects ARB_shader_precision ARB_shader_storage_buffer_object "
    "ARB_shader_subroutine ARB_shader_texture_image_samples ARB_shading_language_100 "
    "ARB_shading_language_420pack ARB_shading_language_packing ARB_shadow "
    "ARB_spirv_extensions ARB_stencil_texturing ARB_sync ARB_tessellation_shader "
    "ARB_texture_barrier ARB_texture_border_clamp ARB_texture_buffer_object "
    "ARB_texture_buffer_object_rgb32 ARB_texture_buffer_range ARB_texture_compression "
    "ARB_texture_compression_bptc ARB_texture_compression_rgtc ARB_texture_cube_map "
    "ARB_texture_cube_map_array ARB_texture_env_add ARB_texture_env_combine "
    "ARB_texture_env_crossbar ARB_texture_env_dot3 ARB_texture_filter_anisotropic "
    "ARB_texture_float ARB_texture_gather ARB_texture_mirror_clamp_to_edge "
    "ARB_texture_mirrored_repeat ARB_texture_multisample ARB_texture_non_power_of_two "
    "ARB_texture_query_levels ARB_texture_query_lod ARB_texture_rectangle ARB_texture_rg "
    "ARB_texture_rgb10_a2ui ARB_texture_stencil8 ARB_texture_storage "
    "ARB_texture_storage_multisample ARB_texture_swizzle ARB_texture_view ARB_timer_query "
    "ARB_transform_feedback2 ARB_transform_feedback3 ARB_transform_feedback_instanced "
    "ARB_transform_feedback_overflow_query ARB_transpose_matrix ARB_uniform_buffer_object "
    "ARB_vertex_array_bgra ARB_vertex_array_object ARB_vertex_attrib_64bit "
    "ARB_vertex_attrib_binding ARB_vertex_buffer_object ARB_vertex_shader "
    "ARB_vertex_type_10f_11f_11f_rev ARB_vertex_type_2_10_10_10_rev ARB_viewport_array "
    "ARB_window_pos EXT_bgra EXT_blend_equation_separate EXT_blend_func_separate "
    "EXT_framebuffer_blit EXT_framebuffer_multisample EXT_framebuffer_object "
    "EXT_geometry_shader4 EXT_packed_depth_stencil EXT_pixel_buffer_object "
    "EXT_stencil_two_side EXT_texture_array EXT_texture_compression_dxt1 "
    "EXT_texture_compression_s3tc EXT_texture_edge_clamp EXT_texture_filter_anisotropic "
    "EXT_texture_sRGB KHR_debug NV_primitive_restart";

/* The names of the reported extensions with their `GL_`, and all of them in one text, which is
how OpenGL before 3.0 gave them. 01-12-2026 */
std::vector<std::string> extension_names;
std::string extension_text;

/* The limits of the layer and the facts of its window, which no call changes. 01-12-2026 */
struct limit_t {
    GLenum pname;
    double value;
};

const limit_t LIMITS[] = {
    {GL_MAJOR_VERSION, 4},
    {GL_MINOR_VERSION, 6},
    {GL_CONTEXT_PROFILE_MASK, GL_CONTEXT_COMPATIBILITY_PROFILE_BIT},
    {GL_CONTEXT_FLAGS, 0},
    {GL_MAX_TEXTURE_SIZE, 16384},
    {GL_MAX_3D_TEXTURE_SIZE, 2048},
    {GL_MAX_CUBE_MAP_TEXTURE_SIZE, 16384},
    {GL_MAX_RECTANGLE_TEXTURE_SIZE, 16384},
    {GL_MAX_ARRAY_TEXTURE_LAYERS, 2048},
    {GL_MAX_RENDERBUFFER_SIZE, 16384},
    {GL_MAX_TEXTURE_COORDS, 8},
    {GL_MAX_TEXTURE_UNITS, 8},
    {GL_MAX_TEXTURE_IMAGE_UNITS, 32},
    {GL_MAX_VERTEX_TEXTURE_IMAGE_UNITS, 32},
    {GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS, 192},
    {GL_MAX_IMAGE_UNITS, 8},
    {GL_MAX_TEXTURE_MAX_ANISOTROPY, 16},
    {GL_MAX_TEXTURE_LOD_BIAS, 15},
    {GL_MAX_UNIFORM_BUFFER_BINDINGS, 84},
    {GL_MAX_UNIFORM_BLOCK_SIZE, 65536},
    {GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, 256},
    {GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS, 96},
    {GL_MAX_SHADER_STORAGE_BLOCK_SIZE, 134217728},
    {GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT, 16},
    {GL_MAX_VARYING_FLOATS, 124},
    {GL_MAX_VERTEX_ATTRIBS, 16},
    {GL_MAX_VERTEX_UNIFORM_COMPONENTS, 4096},
    {GL_MAX_FRAGMENT_UNIFORM_COMPONENTS, 4096},
    {GL_MAX_DRAW_BUFFERS, 8},
    {GL_MAX_COLOR_ATTACHMENTS, 8},
    {GL_MAX_SAMPLES, 8},
    {GL_MAX_ELEMENTS_INDICES, 1048576},
    {GL_MAX_ELEMENTS_VERTICES, 1048576},
    {GL_MAX_LIGHTS, 8},
    {GL_MAX_CLIP_PLANES, 8},
    {GL_MAX_PATCH_VERTICES, 32},
    {GL_MAX_DEBUG_MESSAGE_LENGTH, 1024},
    {GL_MAX_MODELVIEW_STACK_DEPTH, 32},
    {GL_MAX_PROJECTION_STACK_DEPTH, 32},
    {GL_MAX_TEXTURE_STACK_DEPTH, 32},
    {GL_MAX_ATTRIB_STACK_DEPTH, 16},
    {GL_RED_BITS, 8},
    {GL_GREEN_BITS, 8},
    {GL_BLUE_BITS, 8},
    {GL_ALPHA_BITS, 8},
    {GL_DEPTH_BITS, 24},
    {GL_STENCIL_BITS, 8},
    {GL_SAMPLE_BUFFERS, 0},
    {GL_SAMPLES, 0},
    {GL_DOUBLEBUFFER, 1},
};

/* The formats of compressed textures that are reported: the four of S3TC, which the textures
of the game are stored in. 01-12-2026 */
const GLenum COMPRESSED_FORMATS[] = {GL_COMPRESSED_RGB_S3TC_DXT1_EXT,
        GL_COMPRESSED_RGBA_S3TC_DXT1_EXT, GL_COMPRESSED_RGBA_S3TC_DXT3_EXT,
        GL_COMPRESSED_RGBA_S3TC_DXT5_EXT};

/* Sets the flag glad keeps for a version or an extension; an extension glad does not know has
no flag. 01-12-2026 */
void set_flag(const std::string &name) {
    for (int i = 0; i < gl_flag_count; i++) {
        if (name == gl_flag_infos[i].name)
            *gl_flag_infos[i].flag = 1;
    }
}

void report_versions() {
    for (int i = 0; i < gl_flag_count; i++) {
        if (strncmp(gl_flag_infos[i].name, "GL_VERSION_", 11) == 0)
            *gl_flag_infos[i].flag = 1;
    }
}

void report_extensions() {
    std::istringstream words(EXTENSIONS);
    std::string word;
    extension_names.clear();
    extension_text.clear();
    while (words >> word) {
        extension_names.push_back("GL_" + word);
        extension_text += "GL_" + word + " ";
        set_flag("GL_" + word);
    }
    gl_set(GL_NUM_EXTENSIONS, {(double)extension_names.size()});
}

void seed_limits() {
    for (const limit_t &limit : LIMITS)
        gl_set(limit.pname, {limit.value});
    gl_set(GL_MAX_VIEWPORT_DIMS, {16384, 16384});
    gl_set(GL_ALIASED_LINE_WIDTH_RANGE, {1, 1});
    gl_set(GL_SMOOTH_LINE_WIDTH_RANGE, {1, 1});
    gl_set(GL_ALIASED_POINT_SIZE_RANGE, {1, 2048});
    gl_set(GL_SMOOTH_POINT_SIZE_RANGE, {1, 2048});
    for (GLuint axis = 0; axis < 3; axis++) {
        gl_set(gl_indexed(GL_MAX_COMPUTE_WORK_GROUP_COUNT, axis), {65535});
        gl_set(gl_indexed(GL_MAX_COMPUTE_WORK_GROUP_SIZE, axis), {1024});
    }
    gl_set(GL_NUM_COMPRESSED_TEXTURE_FORMATS, {4});
    gl_set(GL_COMPRESSED_TEXTURE_FORMATS, {(double)COMPRESSED_FORMATS[0],
            (double)COMPRESSED_FORMATS[1], (double)COMPRESSED_FORMATS[2],
            (double)COMPRESSED_FORMATS[3]});
}

const GLubyte *get_string(GLenum name) {
    switch (name) {
        case GL_VENDOR: return (const GLubyte *)VENDOR;
        case GL_RENDERER: return (const GLubyte *)RENDERER;
        case GL_VERSION: return (const GLubyte *)VERSION;
        case GL_SHADING_LANGUAGE_VERSION: return (const GLubyte *)GLSL_VERSION;
        case GL_EXTENSIONS: return (const GLubyte *)extension_text.c_str();
    }
    gl_note_unanswered("glGetString", name);
    return nullptr;
}

const GLubyte *get_stringi(GLenum name, GLuint index) {
    if (name == GL_EXTENSIONS && index < extension_names.size())
        return (const GLubyte *)extension_names[index].c_str();
    gl_note_unanswered("glGetStringi", name);
    return nullptr;
}

} // namespace

void gl_install_caps() {
    report_versions();
    report_extensions();
    seed_limits();
    GL_ANSWER(GetString, get_string);
    GL_ANSWER(GetStringi, get_stringi);
}
