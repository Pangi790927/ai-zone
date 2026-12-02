/**
 * @file recoil_ground_drawer.cpp
 * This file is the object RecoilEngine asks to draw the ground, for the ground of bar-like.
 * The ground is drawn by the scene of bar-like and not through OpenGL, so the object draws
 * nothing itself: where Recoil's own drawer would draw its mesh, it tells the OpenGL layer
 * that the scene, or the ground alone, belongs there. Everything else it does as the drawer
 * of Recoil's own maps does, CSMFGroundDrawer, because Recoil and the scripts of a game
 * watch a ground drawer closely: it keeps the pictures a game reads the ground from before
 * lighting, clears and fills them in every frame, follows the settings and the switches of
 * Lua that turn the passes on and off, sets the state of OpenGL that Recoil's drawer leaves
 * behind, and sends the events of the ground where and when that drawer sends them. It also
 * keeps the view Recoil drew from, for the scene to be drawn from. It is compiled as a file
 * of RecoilEngine is. 02-12-2026
 */

#include "bar_like_map.h"
#include "gl_layer.h"
#include "gl_layer/gl_frame.h"

#include <algorithm>

#include "Game/Camera.h"
#include "Map/ReadMap.h"
#include "Rendering/Env/SunLighting.h"
#include "Rendering/GL/GeometryBuffer.h"
#include "Rendering/GL/myGL.h"
#include "Rendering/GlobalRendering.h"
#include "System/Config/ConfigHandler.h"
#include "System/EventHandler.h"

#include "recoil_composer/ground_drawer.h"

namespace {

/* The view Recoil last asked for the ground from, and whether there was one yet.
01-12-2026 */
recoil_camera_t ground_view;
bool ground_view_kept = false;

/* Keeps the view of the camera Recoil draws from now. Recoil tells OpenGL to count the depth
of the clip space from 0 where the driver can, and its projection is made for that.
01-12-2026 */
void keep_ground_view() {
    /* `camera` is Recoil's name for the camera it draws from at the moment. 01-12-2026 */
    const CCamera* eye = camera;
    const float* view = eye->GetViewMatrix();
    const float* projection = eye->GetProjectionMatrix();
    const float* view_projection = eye->GetViewProjectionMatrix();
    std::copy_n(view, 16, ground_view.view);
    std::copy_n(projection, 16, ground_view.projection);
    std::copy_n(view_projection, 16, ground_view.view_projection);
    ground_view.x = eye->GetPos().x;
    ground_view.y = eye->GetPos().y;
    ground_view.z = eye->GetPos().z;
    ground_view.znear = eye->GetNearPlaneDist();
    ground_view.zfar = eye->GetFarPlaneDist();
    std::copy_n(eye->viewport, 4, ground_view.viewport);
    ground_view.depth_symmetric = !globalRendering->supportClipSpaceControl;
    ground_view_kept = true;
}

/* The object that stands where Recoil keeps the drawer of its ground. The members it
inherits tell which passes are drawn; Lua reads and sets them through Recoil. 02-12-2026 */
class scene_ground_drawer_t final : public CBaseGroundDrawer {
public:
    scene_ground_drawer_t();

    void Draw(const DrawPass::e& pass) override;
    void Update() override;
    void UpdateRenderState() override {}
    void IncreaseDetail() override {}
    void DecreaseDetail() override {}
    void SetDetail(int) override {}
    int GetGroundDetail(const DrawPass::e&) const override { return 0; }
    void SetDrawDeferredPass(bool wanted) override;

    const GL::GeometryBuffer* GetGeometryBuffer() const override { return &unlit_ground; }
    GL::GeometryBuffer* GetGeometryBuffer() override { return &unlit_ground; }

private:
    bool update_unlit_ground(bool first);
    void draw_deferred(const DrawPass::e& pass);
    void draw_forward(const DrawPass::e& pass);

    /* The pictures the scripts of a game read the ground from before lighting: Recoil's own
    kind of buffer, made through the OpenGL layer. 02-12-2026 */
    GL::GeometryBuffer unlit_ground{"[bar-like::ground]"};

    /* The three settings of Recoil that tell which events of the ground are sent.
    02-12-2026 */
    bool events_always = false;
    bool events_deferred = false;
    bool events_post_deferred = false;
};

/* Reads the settings Recoil's own drawer reads when it is made, and makes the pictures of
the unlit ground when the settings allow them. The border Recoil draws around its own maps
is switched by a setting too; the ground of bar-like has none, so only the switch is kept.
02-12-2026 */
scene_ground_drawer_t::scene_ground_drawer_t() {
    events_always = configHandler->GetBool("AlwaysSendDrawGroundEvents");
    events_post_deferred = configHandler->GetBool("AllowDrawMapPostDeferredEvents");
    events_deferred = configHandler->GetBool("AllowDrawMapDeferredEvents");
    drawForward = true;
    drawDeferred = unlit_ground.Valid();
    drawMapEdges = configHandler->GetBool("MapBorder");
    if (drawDeferred)
        drawDeferred &= update_unlit_ground(true);
}

/* Brings the pictures of the unlit ground to the size of Recoil's view, as Recoil's own
drawer does, and answers whether there are such pictures. Recoil reads the setting that
allows them once for a run. 02-12-2026 */
bool scene_ground_drawer_t::update_unlit_ground(bool first) {
    static const bool allowed = configHandler->GetBool("AllowDeferredMapRendering");
    return allowed && unlit_ground.Update(first);
}

void scene_ground_drawer_t::Update() {
    if (readMap->HasOnlyVoidWater())
        return;
    if (drawDeferred)
        drawDeferred &= update_unlit_ground(false);
}

void scene_ground_drawer_t::SetDrawDeferredPass(bool wanted) {
    if ((drawDeferred = wanted))
        drawDeferred &= update_unlit_ground(false);
}

/* Answers what each picture of the unlit ground takes, in the order Recoil numbers them
and as the shader of Recoil's own maps writes them: the direction the ground faces, its
colour, the colour of the light it mirrors, which is the one Recoil's light has for the
ground when the ground is shaded and black when it is not, the light it gives off, which
is none, and a picture kept for the scripts of a game, which is empty. 02-12-2026 */
gl_frame_ground_t unlit_ground_parts(bool shaded) {
    gl_frame_ground_t parts;
    for (uint8_t& part : parts.parts)
        part = GL_FRAME_GROUND_VALUE;
    parts.parts[GL::GeometryBuffer::ATTACHMENT_NORMTEX] = GL_FRAME_GROUND_NORMAL;
    parts.parts[GL::GeometryBuffer::ATTACHMENT_DIFFTEX] = GL_FRAME_GROUND_COLOUR;
    float* mirrored = parts.values[GL::GeometryBuffer::ATTACHMENT_SPECTEX];
    if (shaded)
        std::copy_n(&sunLighting->groundSpecularColor.x, 3, mirrored);
    mirrored[3] = 1.0f;
    return parts;
}

/* Fills the pictures of the unlit ground, as Recoil's drawer does in its deferred pass:
the pictures are cleared, the ground of bar-like is put into them, and the scripts of a
game may then draw into them too. The passes that draw what water or a shiny unit mirrors
keep their own targets bound and are left out, as Recoil leaves them out. 02-12-2026 */
void scene_ground_drawer_t::draw_deferred(const DrawPass::e& pass) {
    if (!unlit_ground.Valid())
        return;
    if (pass == DrawPass::WaterReflection || pass == DrawPass::WaterRefraction
            || pass == DrawPass::TerrainReflection)
        return;

    GL::GeometryBuffer::LoadViewport();
    unlit_ground.Bind();
    unlit_ground.SetDepthRange(1.0f, 0.0f);
    unlit_ground.Clear();
    if (events_always)
        eventHandler.DrawGroundPreDeferred();
    gl_layer_place_ground(unlit_ground_parts(advShading));
    if (events_deferred)
        eventHandler.DrawGroundDeferred();
    unlit_ground.SetDepthRange(0.0f, 1.0f);
    unlit_ground.UnBind();
    globalRendering->LoadViewport();

    /* Recoil sends this event when no forward pass follows, or when a setting asks for it;
    it comes after the pictures are let go. 02-12-2026 */
    if (!drawForward || events_post_deferred)
        eventHandler.DrawGroundPostDeferred();
}

/* Answers the fog the ground is seen through, as the shader of Recoil's own maps fogs their
ground: it reads the fog of fixed function that Recoil left in OpenGL, whether that fog is
switched on or not, and fades the ground toward its colour by the distance from the eye.
The way from a pixel back to its place before the eye is the one of the camera Recoil
draws from; where the depth of the clip space runs from -1, the depth of a picture is first
brought there. 02-12-2026 */
gl_frame_fog_t ground_fog() {
    gl_frame_fog_t fog;
    float colour[4] = {};
    glGetFloatv(GL_FOG_COLOR, colour);
    std::copy_n(colour, 3, fog.colour);
    glGetFloatv(GL_FOG_START, &fog.start);
    glGetFloatv(GL_FOG_END, &fog.end);
    const float* back = camera->GetProjectionMatrixInverse();
    std::copy_n(back, 16, fog.to_eye);
    if (!globalRendering->supportClipSpaceControl) {
        for (int row = 0; row < 4; row++) {
            fog.to_eye[12 + row] -= back[8 + row];
            fog.to_eye[8 + row] = 2.0f * back[8 + row];
        }
    }
    return fog;
}

/* Draws the ground into the target that is bound, as Recoil's drawer does in its forward
pass. In the pass that draws the world the player sees, the view Recoil draws from is kept
and the OpenGL layer is told that the scene of bar-like belongs here, seen through the fog
of the ground. The other passes draw from other eyes, for which the scene has no picture,
and get no ground; the events around the ground are sent in them all the same.
02-12-2026 */
void scene_ground_drawer_t::draw_forward(const DrawPass::e& pass) {
    if (events_always)
        eventHandler.DrawGroundPreForward();
    if (pass == DrawPass::Normal) {
        const gl_frame_fog_t fog = ground_fog();
        keep_ground_view();
        gl_layer_place_scene(&fog);
    }
    if (events_always)
        eventHandler.DrawGroundPostForward();
}

/* Recoil asks for the ground in several passes, and its own drawer answers each of them
this way: nothing when the ground is switched off or the whole map is void, else blending
off and the faces that look away left out, the deferred pass, the forward pass, and all
faces drawn again afterwards. 02-12-2026 */
void scene_ground_drawer_t::Draw(const DrawPass::e& pass) {
    if (!globalRendering->drawGround)
        return;
    if (readMap->HasOnlyVoidWater())
        return;

    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    if (drawDeferred)
        draw_deferred(pass);
    if (drawForward)
        draw_forward(pass);
    glDisable(GL_CULL_FACE);
}

} // namespace

std::unique_ptr<CBaseGroundDrawer> ground_drawer_make() {
    return std::make_unique<scene_ground_drawer_t>();
}

void ground_drawer_forget_view() {
    ground_view_kept = false;
}

int recoil_read_camera(recoil_camera_t* view) {
    if (!ground_view_kept)
        return -1;
    *view = ground_view;
    return 0;
}
