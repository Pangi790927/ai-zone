#include "bar_like_composer.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

/* Answers the direction the camera looks at, as a unit vector. 29-11-2026 */
static glm::vec3 camera_look_dir(const camera_t &cam) {
    return glm::vec3(
        std::sin(cam.yaw) * std::cos(cam.pitch),
        std::sin(cam.pitch),
        -std::cos(cam.yaw) * std::cos(cam.pitch));
}

/* Answers the matrix that takes the world to the screen for a picture of the given aspect. The
vertical axis is flipped, because Vulkan counts the picture's rows from the top. A camera that
was given a view answers the matrix of that view. 01-12-2026 */
static glm::mat4 camera_view_proj(const camera_t &cam, double aspect) {
    if (cam.given_view)
        return glm::make_mat4(cam.view_proj);
    glm::vec3 eye(cam.x, cam.y, cam.z);
    glm::mat4 view = glm::lookAt(eye, eye + camera_look_dir(cam), glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 proj = glm::perspective((float)cam.fov, (float)aspect, (float)cam.znear,
            (float)cam.zfar);
    proj[1][1] *= -1.0f;
    return proj * view;
}

vc::ref_t<camera_t> camera_t::create() {
    return std::make_shared<camera_t>(vc::object_t::Private{type_id_static()});
}

void camera_t::see_through(const float *gl_view_proj, bool depth_symmetric) {
    if (!gl_view_proj)
        throw vc::except_t("see_through needs a matrix");
    /* OpenGL's clip space becomes the one bar-like draws in: y is turned over, which changes
    no number but its sign, and a depth that runs from -w to w is brought to run from 0 to w.
    01-12-2026 */
    glm::mat4 matrix = glm::make_mat4(gl_view_proj);
    for (int column = 0; column < 4; column++) {
        matrix[column][1] = -matrix[column][1];
        if (depth_symmetric)
            matrix[column][2] = (matrix[column][2] + matrix[column][3]) * 0.5f;
    }
    memcpy(view_proj, glm::value_ptr(matrix), sizeof(view_proj));
    given_view = true;
}

void camera_t::write_mvp(void *dst, double aspect, double px, double py, double pz, double sx,
        double sy, double sz)
{
    if (!dst)
        throw vc::except_t("write_mvp needs a place to write to");
    glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(px, py, pz));
    model = glm::scale(model, glm::vec3(sx, sy, sz));
    glm::mat4 mvp = camera_view_proj(*this, aspect) * model;
    memcpy(dst, glm::value_ptr(mvp), 16 * sizeof(float));
}

std::vector<double> camera_t::project(double wx, double wy, double wz, double width,
        double height)
{
    glm::vec4 clip = camera_view_proj(*this, width / height) * glm::vec4(wx, wy, wz, 1.0f);
    if (clip.w <= 0.0f)
        return {0.0, 0.0, 0.0};
    return {
        (clip.x / clip.w * 0.5 + 0.5) * width,
        (clip.y / clip.w * 0.5 + 0.5) * height,
        1.0,
    };
}

/* The shortest stride along the line of sight while the ground is searched for, in world
units. A hill narrower than this could be stepped over. 02-12-2026 */
static const double CAMERA_PICK_STEP = 0.25;

std::vector<double> camera_t::ground_point(double sx, double sy, double width, double height,
        vc::ref_t<ground_t> ground)
{
    if (!ground)
        throw vc::except_t("ground_point was given no ground");
    /* The place is taken back into the world at the near and at the far end of the view, and
    the line between the two is walked from the camera until it goes under the ground.
    02-12-2026 */
    glm::mat4 to_world = glm::inverse(camera_view_proj(*this, width / height));
    glm::vec2 ndc(sx / width * 2.0 - 1.0, sy / height * 2.0 - 1.0);
    glm::vec4 near_pt = to_world * glm::vec4(ndc, 0.0f, 1.0f);
    glm::vec4 far_pt = to_world * glm::vec4(ndc, 1.0f, 1.0f);
    glm::dvec3 from = glm::dvec3(near_pt) / (double)near_pt.w;
    glm::dvec3 to = glm::dvec3(far_pt) / (double)far_pt.w;
    double part = ground_line_meets(*ground, {from.x, from.y, from.z}, {to.x, to.y, to.z},
            CAMERA_PICK_STEP, 0.0);
    if (part < 0.0)
        return {0.0, 0.0, 0.0};
    glm::dvec3 hit = from + (to - from) * part;
    return {hit.x, hit.z, 1.0};
}

int camera_register_meta(vc::virt_state_t *vs) {
    VC_REGISTER_MEMBER_OBJECT(vs, camera_t, x);
    VC_REGISTER_MEMBER_OBJECT(vs, camera_t, y);
    VC_REGISTER_MEMBER_OBJECT(vs, camera_t, z);
    VC_REGISTER_MEMBER_OBJECT(vs, camera_t, yaw);
    VC_REGISTER_MEMBER_OBJECT(vs, camera_t, pitch);
    VC_REGISTER_MEMBER_OBJECT(vs, camera_t, fov);
    VC_REGISTER_MEMBER_OBJECT(vs, camera_t, znear);
    VC_REGISTER_MEMBER_OBJECT(vs, camera_t, zfar);
    VC_REGISTER_MEMBER_OBJECT(vs, camera_t, given_view);

    VC_REGISTER_MEMBER_FUNCTION(vs, camera_t, write_mvp, void *, double, double, double, double,
            double, double, double);
    VC_REGISTER_MEMBER_FUNCTION(vs, camera_t, project, double, double, double, double, double);
    VC_REGISTER_MEMBER_FUNCTION(vs, camera_t, ground_point, double, double, double, double,
            vc::ref_t<ground_t>);

    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"camera_create", vc::luaw_function_wrapper<camera_t::create>},
    }));
    return 0;
}
