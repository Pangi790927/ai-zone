#ifndef CAMERA_COMPOSER_H
#define CAMERA_COMPOSER_H

#ifndef BAR_LIKE_COMPOSER_H
# error "camera_composer.h registers a composer type; include bar_like_composer.h instead."
#endif

struct ground_t;

VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_CAMERA);

/**
 * camera_t is the eye the world is drawn from. It stands at x, y and z, in world units, and it
 * looks along its yaw and pitch. Lua moves and turns it; C++ turns it into matrices. 30-11-2026
 *
 * x and z span the ground and y points up. The angles are in radians. A yaw of 0 looks toward
 * -z and a growing yaw turns to the right; a pitch of 0 looks level and a growing pitch looks
 * up.
 *
 * A camera can also be given the view of another eye, by see_through; it then draws and
 * measures through that view, and its place, its angles, its field of view and its two
 * distances are only what the giver wrote there.
 */
struct camera_t : public vc::object_t {
    double x     = 0;
    double y     = 0;
    double z     = 0;
    double yaw   = 0;
    double pitch = 0;
    double fov   = 1.0471975511965976;  /* The vertical field of view, 60 degrees. 29-11-2026 */
    double znear = 0.1;
    double zfar  = 2000.0;

    /* True once see_through gave the camera a view, and the matrix of that view: it takes the
    world to the clip space bar-like draws in, 16 numbers, column by column. 01-12-2026 */
    bool  given_view    = false;
    float view_proj[16] = {};

    camera_t(vc::object_t::Private priv) : vc::object_t(priv) {}
    virtual ~camera_t() {}

    virtual vc::object_type_e type_id() const override { return BL_TYPE_CAMERA; }
    static vc::object_type_e type_id_static() { return BL_TYPE_CAMERA; }

    /** create answers a camera at the origin that looks level toward -z. 29-11-2026 */
    static vc::ref_t<camera_t> create();

    inline std::string to_string() const override {
        return std::format("camera_t[{}]: x={} y={} z={} yaw={} pitch={}", (void *)this, x, y, z,
                yaw, pitch);
    }

    /**
     * move shifts the camera by distances given in its own horizontal frame. The pitch plays no
     * part: forward and right stay level with the ground and up is the world's up. 29-11-2026
     *
     * @param forward  The distance along the direction the yaw points at.
     * @param right    The distance to the right of that direction.
     * @param up       The distance along the world's y.
     */
    void move(double forward, double right, double up);

    /**
     * turn adds to the yaw and to the pitch. The pitch stops just short of straight up and
     * straight down. 29-11-2026
     *
     * @param dyaw    The angle added to the yaw, in radians.
     * @param dpitch  The angle added to the pitch, in radians.
     */
    void turn(double dyaw, double dpitch);

    /**
     * see_through makes the camera see the world as another eye does, whose view is given the
     * way OpenGL takes one. From then on write_mvp, project and ground_point work through
     * that view: the place, the angles, the field of view and the two distances of the
     * camera, and the aspect those functions are given, play no part in them. 01-12-2026
     *
     * @param gl_view_proj     The matrix that takes the world to OpenGL's clip space, in which
     *                         y grows toward the top of the picture: 16 numbers, column by
     *                         column.
     * @param depth_symmetric  True when the depth of that clip space is nearest at -w and
     *                         farthest at w, and false when it is nearest at 0.
     */
    void see_through(const float *gl_view_proj, bool depth_symmetric);

    /**
     * write_mvp writes the matrix that takes a model to the screen, as 16 floats, column by
     * column. The model is a unit shape scaled by (sx, sy, sz) and then placed at (px, py, pz).
     * 29-11-2026
     *
     * @param dst     Where the 64 bytes of the matrix are written.
     * @param aspect  The width of the picture divided by its height.
     * @param px, py, pz  Where the model stands in the world.
     * @param sx, sy, sz  How much the model is scaled along each axis.
     */
    void write_mvp(void *dst, double aspect, double px, double py, double pz, double sx,
            double sy, double sz);

    /**
     * write_nearer_mvp writes the matrix write_mvp writes for a model that is not scaled and
     * stands at the origin, changed in one way: every point is drawn at the same place of
     * the picture, and a little nearer to the eye. Lines that lie on a surface are drawn
     * with it, so that the surface, drawn with the matrix of write_mvp, does not hide them.
     * 02-12-2026
     *
     * @param dst     Where the 64 bytes of the matrix are written.
     * @param aspect  The width of the picture divided by its height.
     * @param nearer  The part of its distance from the eye by which a point is drawn nearer,
     *                such as 0.004; it is less than 1.
     */
    void write_nearer_mvp(void *dst, double aspect, double nearer);

    /**
     * project answers where a point of the world falls on a picture of the given size.
     * 29-11-2026
     *
     * @param wx, wy, wz  The point, in world units.
     * @param width       The width of the picture.
     * @param height      The height of the picture.
     *
     * @return Three numbers: the horizontal and the vertical place on the picture, counted from
     *         its top left corner, and then 1 when the point is in front of the camera or 0 when
     *         it is behind it, in which case the first two mean nothing.
     */
    std::vector<double> project(double wx, double wy, double wz, double width, double height);

    /**
     * ground_point answers the point of the ground that is drawn at a place of a picture of
     * the given size. It is the opposite of project. 30-11-2026
     *
     * @param sx, sy  The place on the picture, counted from its top left corner.
     * @param width   The width of the picture.
     * @param height  The height of the picture.
     * @param ground  The ground that is looked at.
     *
     * @return Three numbers: the x and the z of the point, and then 1 when the place shows
     *         ground or 0 when it shows sky, in which case the first two mean nothing.
     */
    std::vector<double> ground_point(double sx, double sy, double width, double height,
            vc::ref_t<ground_t> ground);
};

/**
 * camera_register_meta makes the camera usable from Lua: vc.camera_create() answers a new camera,
 * and a camera shows x, y, z, yaw, pitch, fov, znear, zfar and given_view as members and
 * move, turn, write_mvp, write_nearer_mvp, project and ground_point as methods. 02-12-2026
 *
 * @param vs  The state the camera is registered in.
 *
 * @return 0 on success and a negative value when a registration failed.
 */
int camera_register_meta(vc::virt_state_t *vs);

#endif
