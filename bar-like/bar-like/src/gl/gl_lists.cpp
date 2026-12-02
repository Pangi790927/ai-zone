/**
 * @file gl_lists.cpp
 * This file answers the OpenGL functions of display lists. While a list is open, the calls
 * that OpenGL puts into lists, drawing and state changes alike, are kept in it instead of
 * being run, and glCallList runs them again in order. A list may call another list. A draw
 * from arrays is kept by gl_list_draws.cpp. 01-12-2026
 */

#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

#include "gl_layer/gl_calls.h"
#include "gl_layer/gl_fixed.h"

bool gl_list_open = false;
bool gl_list_executes = false;
bool gl_list_takes[GL_CALL_COUNT];

namespace {

/* How deep lists may call lists; a list that calls itself stops there. 01-12-2026 */
const int MAX_NESTING = 64;

using calls_t = std::vector<std::function<void()>>;

/* The finished lists by name, and the list that is open. A list is held through a counted
pointer, so that one that is deleted or made again while it runs stays whole until it ends.
01-12-2026 */
std::unordered_map<GLuint, std::shared_ptr<calls_t>> lists;
std::shared_ptr<calls_t> open_calls;
GLuint open_name = 0;
int nesting = 0;

/* Opening a list while one is open is an error in OpenGL and does nothing. 01-12-2026 */
void new_list(GLuint list, GLenum mode) {
    if (gl_list_open || list == 0)
        return;
    open_calls = std::make_shared<calls_t>();
    open_name = list;
    gl_list_open = true;
    gl_list_executes = mode == GL_COMPILE_AND_EXECUTE;
    gl_set(GL_LIST_INDEX, {(double)list});
}

void end_list() {
    if (!gl_list_open)
        return;
    lists[open_name] = std::move(open_calls);
    open_calls = nullptr;
    gl_list_open = false;
    gl_list_executes = false;
    gl_set(GL_LIST_INDEX, {0});
}

/* Calling a name that has no list does nothing. 01-12-2026 */
void call_list(GLuint list) {
    const auto found = lists.find(list);
    if (found == lists.end() || nesting >= MAX_NESTING)
        return;
    const std::shared_ptr<calls_t> calls = found->second;
    nesting++;
    for (const std::function<void()> &call : *calls)
        call();
    nesting--;
}

void delete_lists(GLuint list, GLsizei range) {
    for (GLsizei i = 0; i < range; i++)
        lists.erase(list + i);
}

/* Marks the functions that OpenGL puts into an open display list: the ones that draw vertex
by vertex and the ones that change the state a draw depends on. A function that takes a
pointer is not marked; its answer hands the values to gl_listed. The draws from arrays are
not marked either: their answers keep them in the list with their vertices as they stand.
01-12-2026 */
void mark_listed_functions() {
#define GL_LISTED(name) gl_list_takes[GL_ID_##name] = true;
    GL_LISTED(Begin) GL_LISTED(End) GL_LISTED(CallList) GL_LISTED(Clear)
    GL_LISTED(Vertex2f) GL_LISTED(Vertex2d) GL_LISTED(Vertex2i) GL_LISTED(Vertex3f)
    GL_LISTED(Vertex3d) GL_LISTED(Vertex3i) GL_LISTED(Vertex4f)
    GL_LISTED(TexCoord1f) GL_LISTED(TexCoord2f) GL_LISTED(TexCoord2d) GL_LISTED(TexCoord2i)
    GL_LISTED(TexCoord3f) GL_LISTED(TexCoord4f)
    GL_LISTED(MultiTexCoord1f) GL_LISTED(MultiTexCoord2f) GL_LISTED(MultiTexCoord3f)
    GL_LISTED(MultiTexCoord4f)
    GL_LISTED(Normal3f) GL_LISTED(Normal3d)
    GL_LISTED(Color3f) GL_LISTED(Color4f) GL_LISTED(Color4ub) GL_LISTED(Color3ub)
    GL_LISTED(Rectf) GL_LISTED(Rectd) GL_LISTED(Recti) GL_LISTED(EdgeFlag)
    GL_LISTED(MatrixMode) GL_LISTED(LoadIdentity) GL_LISTED(PushMatrix) GL_LISTED(PopMatrix)
    GL_LISTED(Translatef) GL_LISTED(Translated) GL_LISTED(Scalef) GL_LISTED(Scaled)
    GL_LISTED(Rotatef) GL_LISTED(Rotated) GL_LISTED(Ortho) GL_LISTED(Frustum)
    GL_LISTED(Enable) GL_LISTED(Disable) GL_LISTED(PushAttrib) GL_LISTED(PopAttrib)
    GL_LISTED(Viewport) GL_LISTED(Scissor) GL_LISTED(DepthRange) GL_LISTED(DepthFunc)
    GL_LISTED(DepthMask) GL_LISTED(ClearDepth) GL_LISTED(ClearStencil) GL_LISTED(ClearColor)
    GL_LISTED(ColorMask) GL_LISTED(BlendFunc) GL_LISTED(BlendFuncSeparate)
    GL_LISTED(BlendEquation) GL_LISTED(BlendEquationSeparate) GL_LISTED(BlendColor)
    GL_LISTED(AlphaFunc) GL_LISTED(LogicOp) GL_LISTED(StencilFunc) GL_LISTED(StencilOp)
    GL_LISTED(StencilMask) GL_LISTED(StencilFuncSeparate) GL_LISTED(StencilOpSeparate)
    GL_LISTED(StencilMaskSeparate) GL_LISTED(PolygonMode) GL_LISTED(PolygonOffset)
    GL_LISTED(CullFace) GL_LISTED(FrontFace) GL_LISTED(ShadeModel) GL_LISTED(LineWidth)
    GL_LISTED(PointSize) GL_LISTED(LineStipple) GL_LISTED(Fogf) GL_LISTED(Fogi)
    GL_LISTED(Lightf) GL_LISTED(Lighti) GL_LISTED(LightModelf) GL_LISTED(LightModeli)
    GL_LISTED(Materialf) GL_LISTED(Materiali) GL_LISTED(ColorMaterial)
    GL_LISTED(PointParameterf) GL_LISTED(PointParameteri)
    GL_LISTED(ActiveTexture) GL_LISTED(BindTexture) GL_LISTED(TexEnvf) GL_LISTED(TexEnvi)
    GL_LISTED(TexParameterf) GL_LISTED(TexParameteri) GL_LISTED(UseProgram)
#undef GL_LISTED
}

} // namespace

void gl_list_record(std::function<void()> call) {
    if (open_calls)
        open_calls->push_back(std::move(call));
}

void gl_install_lists() {
    mark_listed_functions();
    GL_ANSWER(NewList, new_list);
    GL_ANSWER(EndList, end_list);
    GL_ANSWER(CallList, call_list);
    GL_ANSWER(DeleteLists, delete_lists);
}
