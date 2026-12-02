#include "bar_like_composer.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

/* The pitch stays this far from straight up and straight down, where the view would flip.
29-11-2026 */
static const double PITCH_LIMIT = 1.55;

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

void camera_t::move(double forward, double right, double up) {
    x += std::sin(yaw) * forward + std::cos(yaw) * right;
    z += -std::cos(yaw) * forward + std::sin(yaw) * right;
    y += up;
}

void camera_t::turn(double dyaw, double dpitch) {
    yaw += dyaw;
    pitch = std::clamp(pitch + dpitch, -PITCH_LIMIT, PITCH_LIMIT);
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

/* Answers the depth a view gives a point that is endlessly far away, which is the depth its
far end comes close to. A view without perspective gives every distance the same weight and
has no such depth; the answer is 0 then, and `has` is cleared. 02-12-2026 */
static float camera_endless_depth(const glm::mat4 &view_proj, bool *has) {
    const glm::vec3 depth_row(view_proj[0][2], view_proj[1][2], view_proj[2][2]);
    const glm::vec3 weight_row(view_proj[0][3], view_proj[1][3], view_proj[2][3]);
    const float weight = glm::dot(weight_row, weight_row);
    *has = weight > 1e-12f;
    return *has ? glm::dot(depth_row, weight_row) / weight : 0.0f;
}

void camera_t::write_nearer_mvp(void *dst, double aspect, double nearer) {
    if (!dst || nearer >= 1.0)
        throw vc::except_t("write_nearer_mvp needs a place to write to and a part below 1");
    glm::mat4 matrix = camera_view_proj(*this, aspect);
    bool perspective = false;
    const float endless = camera_endless_depth(matrix, &perspective);
    /* The depth of a view with perspective is its depth at endless distance plus a number
    divided by the distance, so a point is brought nearer by dividing that second part by
    what is left of the distance. Without perspective the depth itself is lowered.
    02-12-2026 */
    for (int column = 0; column < 4; column++) {
        float &depth = matrix[column][2];
        const float weight = matrix[column][3];
        depth = perspective ? (depth - endless * (float)nearer * weight) / (float)(1.0 - nearer)
                : depth - (float)nearer * weight;
    }
    memcpy(dst, glm::value_ptr(matrix), 16 * sizeof(float));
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

/* The length of one step along the line of sight while the ground is searched for, in world
units. A hill narrower than this could be stepped over. 30-11-2026 */
static const double CAMERA_PICK_STEP = 0.25;

/* Answers how far a point of the line of sight is above the ground; below it the answer is
negative. 30-11-2026 */
static double camera_above_ground(ground_t &ground, glm::dvec3 from, glm::dvec3 dir, double t) {
    glm::dvec3 at = from + dir * t;
    return at.y - ground.height(at.x, at.z);
}

/* Narrows the stretch of the line of sight between a point above the ground and a point below
it down to the point where the line meets the ground. 30-11-2026 */
static double camera_meet_ground(ground_t &ground, glm::dvec3 from, glm::dvec3 dir, double above,
        double below)
{
    for (int i = 0; i < 48; i++) {
        double mid = (above + below) / 2.0;
        if (camera_above_ground(ground, from, dir, mid) > 0.0)
            above = mid;
        else
            below = mid;
    }
    return (above + below) / 2.0;
}

std::vector<double> camera_t::ground_point(double sx, double sy, double width, double height,
        vc::ref_t<ground_t> ground)
{
    if (!ground)
        throw vc::except_t("ground_point was given no ground");
    /* The place is taken back into the world at the near and at the far end of the view, and
    the line between the two is walked from the camera until it goes under the ground.
    30-11-2026 */
    glm::mat4 to_world = glm::inverse(camera_view_proj(*this, width / height));
    glm::vec2 ndc(sx / width * 2.0 - 1.0, sy / height * 2.0 - 1.0);
    glm::vec4 near_pt = to_world * glm::vec4(ndc, 0.0f, 1.0f);
    glm::vec4 far_pt = to_world * glm::vec4(ndc, 1.0f, 1.0f);
    glm::dvec3 from = glm::dvec3(near_pt) / (double)near_pt.w;
    glm::dvec3 dir = glm::dvec3(far_pt) / (double)far_pt.w - from;
    double step = CAMERA_PICK_STEP / glm::length(dir);
    if (camera_above_ground(*ground, from, dir, 0.0) <= 0.0)
        return {0.0, 0.0, 0.0};
    for (double t = step; t <= 1.0; t += step) {
        if (camera_above_ground(*ground, from, dir, t) > 0.0)
            continue;
        glm::dvec3 hit = from + dir * camera_meet_ground(*ground, from, dir, t - step, t);
        return {hit.x, hit.z, 1.0};
    }
    return {0.0, 0.0, 0.0};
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

    VC_REGISTER_MEMBER_FUNCTION(vs, camera_t, move, double, double, double);
    VC_REGISTER_MEMBER_FUNCTION(vs, camera_t, turn, double, double);
    VC_REGISTER_MEMBER_FUNCTION(vs, camera_t, write_mvp, void *, double, double, double, double,
            double, double, double);
    VC_REGISTER_MEMBER_FUNCTION(vs, camera_t, write_nearer_mvp, void *, double, double);
    VC_REGISTER_MEMBER_FUNCTION(vs, camera_t, project, double, double, double, double, double);
    VC_REGISTER_MEMBER_FUNCTION(vs, camera_t, ground_point, double, double, double, double,
            vc::ref_t<ground_t>);

    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"camera_create", vc::luaw_function_wrapper<camera_t::create>},
    }));
    return 0;
}
