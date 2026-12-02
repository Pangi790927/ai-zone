#ifndef MAP_COMPOSER_H
#define MAP_COMPOSER_H

#ifndef BAR_LIKE_COMPOSER_H
# error "map_composer.h registers a composer type; include bar_like_composer.h instead."
#endif

VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_MOCK_MAP);

/**
 * mock_map_t is a mock of the map: low rolling hills given by a formula, with no edges and
 * nothing stored. It stands where the real map will be, and it is the place the real map starts
 * from: a map is a type that derives from ground_t and answers its questions, and the rest of
 * the game already asks only through ground_t. 30-11-2026
 */
struct mock_map_t : public ground_t {
    mock_map_t(vc::object_t::Private priv) : ground_t(priv) {}
    virtual ~mock_map_t() {}

    virtual vc::object_type_e type_id() const override { return BL_TYPE_MOCK_MAP; }
    static vc::object_type_e type_id_static() { return BL_TYPE_MOCK_MAP; }

    /** create answers the mock map. 30-11-2026 */
    static vc::ref_t<mock_map_t> create();

    double height(double x, double z) override;

    inline std::string to_string() const override {
        return std::format("mock_map_t[{}]", (void *)this);
    }
};

VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_FLAT_MAP);

/**
 * flat_map_t is a map that is one plane without edges: the ground has the same height at every
 * place. It is the map that Beyond All Reason is started on. 01-12-2026
 */
struct flat_map_t : public ground_t {
    flat_map_t(vc::object_t::Private priv, double level) : ground_t(priv), level(level) {}
    virtual ~flat_map_t() {}

    virtual vc::object_type_e type_id() const override { return BL_TYPE_FLAT_MAP; }
    static vc::object_type_e type_id_static() { return BL_TYPE_FLAT_MAP; }

    /**
     * create answers a flat map. 01-12-2026
     *
     * @param level  The height of the ground everywhere, in world units.
     */
    static vc::ref_t<flat_map_t> create(double level);

    double height(double x, double z) override;

    inline std::string to_string() const override {
        return std::format("flat_map_t[{} level={}]", (void *)this, level);
    }

    /* The height of the ground everywhere, in world units. 01-12-2026 */
    double level;
};

/**
 * map_register_meta makes the maps usable from Lua: vc.map_create() answers the mock map and
 * vc.flat_map_create(level) answers a flat map. Both are grounds. 01-12-2026
 *
 * @param vs  The state the map is registered in.
 *
 * @return 0 on success and a negative value when a registration failed.
 */
int map_register_meta(vc::virt_state_t *vs);

#endif
