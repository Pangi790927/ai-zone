#ifndef BAR_LIKE_GROUND_H
#define BAR_LIKE_GROUND_H

#ifndef BAR_LIKE_COMPOSER_H
# error "ground.h registers a composer type; include bar_like_composer.h instead."
#endif

VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_GROUND);

/**
 * ground_t is what the rest of bar-like asks about the ground. Every part that needs the
 * ground, such as the camera, the shapes drawn for the ground and the bridge that gives
 * RecoilEngine its map, asks through this interface and never learns which map answers. A map
 * is a type that derives from it. 02-12-2026
 *
 * The ground has no edges: any x and z may be asked about.
 */
struct ground_t : public vc::object_t {
    ground_t(vc::object_t::Private priv) : vc::object_t(priv) {}
    virtual ~ground_t() {}

    virtual vc::object_type_e type_id() const override { return BL_TYPE_GROUND; }
    static vc::object_type_e type_id_static() { return BL_TYPE_GROUND; }

    /**
     * height answers how high the ground is at a place. 30-11-2026
     *
     * @param x, z  The place, in world units.
     *
     * @return The y of the ground there, in world units.
     */
    virtual double height(double x, double z) = 0;
};

/**
 * ground_register_meta makes `height` callable from Lua on every ground. A map shows it only if
 * its own register_meta ran before this one, so this registration comes after the map's.
 * 02-12-2026
 *
 * @param vs  The state the method is registered in.
 *
 * @return 0, as the registration has no failure path.
 */
inline int ground_register_meta(vc::virt_state_t *vs) {
    VC_REGISTER_MEMBER_FUNCTION(vs, ground_t, height, double, double);
    return 0;
}

#endif
