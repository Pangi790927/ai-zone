#ifndef MAP_COMPOSER_H
#define MAP_COMPOSER_H

#ifndef BAR_LIKE_COMPOSER_H
# error "map_composer.h registers a composer type; include bar_like_composer.h instead."
#endif

VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_FLAT_MAP);
VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_HILL_MAP);
VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_MOVED_GROUND);

/**
 * flat_map_t is a map that is one plane without edges: the ground has the same height at every
 * place. It answers `height` alone, and ground_t answers the rest from that. The tests run on
 * it. 02-12-2026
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
 * hill_map_t is a map of smooth hills without edges, and the example a map of one's own
 * starts from. Its ground is a formula of the place alone: it stores nothing, and the same
 * place has the same height in every run and on every machine. The ground lies between 57
 * and 343 world units above the height at which RecoilEngine puts the surface of water.
 * 02-12-2026
 */
struct hill_map_t : public ground_t {
    hill_map_t(vc::object_t::Private priv) : ground_t(priv) {}
    virtual ~hill_map_t() {}

    virtual vc::object_type_e type_id() const override { return BL_TYPE_HILL_MAP; }
    static vc::object_type_e type_id_static() { return BL_TYPE_HILL_MAP; }

    /** create answers the map of hills. 02-12-2026 */
    static vc::ref_t<hill_map_t> create();

    double height(double x, double z) override;

    /**
     * piece answers a piece of the hills with as many cells as were asked for. A coarse
     * answer leaves out the hills that are narrower than two of its steps, so the ground
     * seen from afar is calm, and every answer is lighter where the ground is higher.
     * 02-12-2026
     */
    void piece(const ground_piece_ask_t &ask, ground_piece_t *answer) override;

    inline std::string to_string() const override {
        return std::format("hill_map_t[{}]", (void *)this);
    }
};

/**
 * moved_ground_t is a ground seen from a place on it: it answers every question of ground_t
 * as another ground answers it `x` and `z` further on. The world of a match is such a
 * ground: RecoilEngine counts every place from the corner of the rectangle it plays on, and
 * the map is asked at that place counted from where the corner lies on the map. 02-12-2026
 */
struct moved_ground_t : public ground_t {
    moved_ground_t(vc::object_t::Private priv, vc::ref_t<ground_t> ground, double x, double z)
            : ground_t(priv), ground(ground), x(x), z(z) {}
    virtual ~moved_ground_t() {}

    virtual vc::object_type_e type_id() const override { return BL_TYPE_MOVED_GROUND; }
    static vc::object_type_e type_id_static() { return BL_TYPE_MOVED_GROUND; }

    /**
     * create answers a ground whose place (0, 0) is the place (x, z) of another ground.
     * 02-12-2026
     *
     * @param ground  The ground that is asked; it must be given.
     * @param x, z    Where on that ground the origin of the new one lies, in world units.
     */
    static vc::ref_t<moved_ground_t> create(vc::ref_t<ground_t> ground, double x, double z);

    double height(double at_x, double at_z) override;
    void piece(const ground_piece_ask_t &ask, ground_piece_t *answer) override;
    void heights(double at_x, double at_z, int count_x, int count_z, float *heights) override;

    inline std::string to_string() const override {
        return std::format("moved_ground_t[{} x={} z={}]", (void *)this, x, z);
    }

    /* The ground that is asked, and where on it the origin of this one lies. 02-12-2026 */
    vc::ref_t<ground_t> ground;
    double x, z;
};

/**
 * map_register_meta makes the maps usable from Lua; each of them is a ground. 02-12-2026
 *
 * | Lua function                          | What it answers                                 |
 * |---------------------------------------|-------------------------------------------------|
 * | vc.flat_map_create(level)             | A flat map at that height.                      |
 * | vc.hill_map_create()                  | The map of hills.                               |
 * | vc.moved_ground_create(ground, x, z)  | A ground whose place (0, 0) is the place (x, z) |
 * |                                       | of the ground given.                            |
 *
 * @param vs  The state the maps are registered in.
 *
 * @return 0 on success and a negative value when a registration failed.
 */
int map_register_meta(vc::virt_state_t *vs);

#endif
