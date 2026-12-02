#ifndef TROOP_COMPOSER_H
#define TROOP_COMPOSER_H

#ifndef BAR_LIKE_COMPOSER_H
# error "troop_composer.h registers a composer type; include bar_like_composer.h instead."
#endif

VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_TROOP);

/**
 * troop_t is one small unit that stands on the ground and that the player can select and send to
 * a place. Its position is x, y and z, in world units: x and z span the ground and y points up.
 * 30-11-2026
 *
 * A troop that was given a goal is `moving` until it has come to rest on it; the mover (see
 * mover_composer.h) is what changes its position and its velocity.
 */
struct troop_t : public vc::object_t {
    double  x        = 0;
    double  y        = 0;
    double  z        = 0;
    bool    selected = false;
    int64_t team     = 0;
    double  vx       = 0;       /* The velocity along x, in world units a second. 29-11-2026 */
    double  vz       = 0;       /* The velocity along z, in world units a second. 29-11-2026 */
    double  goal_x   = 0;
    double  goal_z   = 0;
    bool    moving   = false;

    troop_t(vc::object_t::Private priv) : vc::object_t(priv) {}
    virtual ~troop_t() {}

    virtual vc::object_type_e type_id() const override { return BL_TYPE_TROOP; }
    static vc::object_type_e type_id_static() { return BL_TYPE_TROOP; }

    /**
     * create answers a troop that is not selected. 29-11-2026
     *
     * @param x, y, z  Where the troop stands, in world units.
     * @param team     The number of the team the troop belongs to.
     */
    static vc::ref_t<troop_t> create(double x, double y, double z, int64_t team);

    /**
     * set_goal gives the troop a place on the ground to go to and marks it as moving.
     * 29-11-2026
     *
     * @param x, z  The place, in world units.
     */
    void set_goal(double x, double z);

    inline std::string to_string() const override {
        return std::format("troop_t[{}]: x={} y={} z={} team={} selected={}", (void *)this, x, y,
                z, team, selected);
    }
};

/**
 * troop_register_meta makes troops usable from Lua: vc.troop_create(x, y, z, team) answers a new
 * troop, and a troop shows x, y, z, selected, team, vx, vz, goal_x, goal_z and moving as members
 * and set_goal as a method. 30-11-2026
 *
 * @param vs  The state the troop is registered in.
 *
 * @return 0 on success and a negative value when a registration failed.
 */
int troop_register_meta(vc::virt_state_t *vs);

#endif
