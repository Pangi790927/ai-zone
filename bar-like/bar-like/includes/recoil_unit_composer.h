#ifndef RECOIL_UNIT_COMPOSER_H
#define RECOIL_UNIT_COMPOSER_H

#ifndef BAR_LIKE_COMPOSER_H
# error "recoil_unit_composer.h registers a composer type; include bar_like_composer.h instead."
#endif

VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_RECOIL_UNIT);

/**
 * recoil_unit_t is what the scripts of bar-like hold of one unit of RecoilEngine. It is a handle
 * and not the unit: it carries the unit's number and a copy of what was read of the unit at
 * the last call of vc.recoil_units(), and it stays valid after the unit died, when `alive`
 * turns false. Recoil frees a unit on its own, so the unit itself is not handed to a script.
 * 01-12-2026
 *
 * The position is x, y and z, in world units: x and z span the ground and y points up. What
 * the player selected in the match is answered by vc.recoil_selected(), not by a handle.
 */
struct recoil_unit_t : public vc::object_t {
    int64_t id       = 0;       /* The number Recoil knows the unit by. 01-12-2026 */
    int64_t team     = 0;
    double  x        = 0;
    double  y        = 0;
    double  z        = 0;
    double  radius   = 0;       /* How far the unit reaches around its middle. 01-12-2026 */
    double  height   = 0;
    bool    alive    = true;
    bool    being_built = false;    /* True while the unit is under construction. 01-12-2026 */
    int64_t orders   = 0;       /* How many orders wait in its queue, the one it follows now
                                among them. 01-12-2026 */

    recoil_unit_t(vc::object_t::Private priv) : vc::object_t(priv) {}
    virtual ~recoil_unit_t() {}

    virtual vc::object_type_e type_id() const override { return BL_TYPE_RECOIL_UNIT; }
    static vc::object_type_e type_id_static() { return BL_TYPE_RECOIL_UNIT; }

    /** create answers a handle that stands for no unit yet. 01-12-2026 */
    static vc::ref_t<recoil_unit_t> create();

    inline std::string to_string() const override {
        return std::format("recoil_unit_t[{}]: id={} team={} x={} y={} z={} alive={}",
                (void *)this, id, team, x, y, z, alive);
    }
};

/**
 * recoil_unit_register_meta gives Lua the engine of RecoilEngine that is linked into the
 * program, through the bridge of recoil_composer.h. A unit handle shows id, team, x, y, z,
 * radius, height, alive, being_built and orders as members. 02-12-2026
 *
 * | Lua function                        | What it answers or does                              |
 * |-------------------------------------|------------------------------------------------------|
 * | vc.recoil_start(args, ground,       | It starts Recoil with the command line `args`, a     |
 * |                 squares_x,          | list of texts, on the rectangle of `ground` that has |
 * |                 squares_z, colour)  | that many squares along x and z. `colour` is the     |
 * |                                     | colour the scene fills the ground with, as {red,     |
 * |                                     | green, blue}, each from 0 to 1 as a screen shows it; |
 * |                                     | Recoil gives it where a picture of the ground is     |
 * |                                     | asked for. It answers true when Recoil is ready to   |
 * |                                     | be stepped.                                          |
 * | vc.recoil_step()                    | It lets Recoil make one turn of its loop, and        |
 * |                                     | answers true while Recoil goes on.                   |
 * | vc.recoil_stop()                    | It shuts Recoil down and answers its exit code.      |
 * | vc.recoil_setting(key, value)       | It sets a setting of Recoil, both given as texts,    |
 * |                                     | for this run only, and answers true when Recoil took |
 * |                                     | it. Recoil's settings file is not written.           |
 * | vc.recoil_fog(start, finish)        | It sets where the fog of the match begins and where  |
 * |                                     | nothing but the fog is seen, each as a part of the   |
 * |                                     | farthest distance Recoil draws to, and answers true  |
 * |                                     | once a match runs.                                   |
 * | vc.recoil_look_at(x, z)             | It brings the camera of the match to look at a place |
 * |                                     | of the ground at once, at the distance and from the  |
 * |                                     | direction it has, also beyond the rectangle Recoil   |
 * |                                     | plays on, and answers true once a match runs.        |
 * | vc.recoil_log_watch(text)           | It begins to count the lines of Recoil's log that    |
 * |                                     | hold the text.                                       |
 * | vc.recoil_log_seen(text)            | It answers how many lines held a watched text since  |
 * |                                     | it was watched, or -1 for a text that is not.        |
 * | vc.recoil_frame()                   | It answers the number of steps the match has made,   |
 * |                                     | or -1 while no match runs yet.                       |
 * | vc.recoil_window_resized()          | It tells Recoil that the size of its window changed, |
 * |                                     | after the OpenGL layer was told the new size, and    |
 * |                                     | answers true when Recoil is started.                 |
 * | vc.recoil_view_size()               | It answers {width, height}, the size of the part of  |
 * |                                     | its window Recoil draws into; both are 0 when Recoil |
 * |                                     | is not started.                                      |
 * | vc.recoil_camera(cam)               | It makes the camera `cam` see through the view       |
 * |                                     | Recoil last drew its world from, writes the place of |
 * |                                     | that eye and its nearest and farthest distance into  |
 * |                                     | the camera, and answers true. It answers false and   |
 * |                                     | leaves the camera alone while Recoil has not drawn a |
 * |                                     | world yet.                                           |
 * | vc.recoil_units()                   | It answers the handles of the units that are alive,  |
 * |                                     | read anew. A unit keeps its handle from one call to  |
 * |                                     | the next.                                            |
 * | vc.recoil_selected()                | It answers the numbers of the units the player has   |
 * |                                     | selected in the match, in rising order.              |
 * | vc.recoil_window_cursor(wanted)     | It tells Recoil whether the cursor is the window     |
 * |                                     | system's own, shaped by the pictures Recoil gives,   |
 * |                                     | or drawn by Recoil into its frame, for this run. It  |
 * |                                     | answers true when Recoil is started.                 |
 *
 * @param vs  The state the functions are registered in.
 *
 * @return 0 on success and a negative value when a registration failed.
 */
int recoil_unit_register_meta(vc::virt_state_t *vs);

#endif
