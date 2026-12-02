#include "mover_composer.h"

/* The pull toward the goal, as an acceleration in world units a second squared, and the drag, as
the share of the velocity lost each second. Far from the goal the two balance at MOVER_PULL /
MOVER_DRAG units a second. 29-11-2026 */
static const double MOVER_PULL = 60.0;
static const double MOVER_DRAG = 6.0;

/* Within this distance of the goal the pull weakens in proportion to the distance. The value is
the one for which the troop comes to rest on the goal without swinging past it:
MOVER_PULL / (MOVER_DRAG / 2)^2. 29-11-2026 */
static const double MOVER_SLOW_RADIUS = MOVER_PULL / ((MOVER_DRAG / 2.0) * (MOVER_DRAG / 2.0));

/* A troop this near to its goal, and this slow, is put on the goal and stops moving. 29-11-2026 */
static const double MOVER_ARRIVE_DIST = 0.02;
static const double MOVER_ARRIVE_SPEED = 0.05;

/* Answers the pull on the troop toward its goal, as an acceleration along x and along z; a troop
that is not moving, or that is on its goal, is not pulled. 29-11-2026 */
static std::pair<double, double> mover_pull(const troop_t &troop) {
    double dx = troop.goal_x - troop.x, dz = troop.goal_z - troop.z;
    double dist = std::hypot(dx, dz);
    if (!troop.moving || dist <= 0.0)
        return {0.0, 0.0};
    double pull = MOVER_PULL * std::min(1.0, dist / MOVER_SLOW_RADIUS);
    return {dx / dist * pull, dz / dist * pull};
}

/* Puts the troop on its goal and stops it, when it is near enough and slow enough. 29-11-2026 */
static void mover_arrive(troop_t &troop) {
    double dist = std::hypot(troop.goal_x - troop.x, troop.goal_z - troop.z);
    double speed = std::hypot(troop.vx, troop.vz);
    if (dist > MOVER_ARRIVE_DIST || speed > MOVER_ARRIVE_SPEED)
        return;
    troop.x = troop.goal_x;
    troop.z = troop.goal_z;
    troop.vx = troop.vz = 0.0;
    troop.moving = false;
}

/* Advances one troop by dt seconds. The velocity is the exact answer for a steady pull against
the drag over that time, so the speed a troop settles at does not depend on the length of the
step. 29-11-2026 */
static void mover_step_troop(troop_t &troop, double dt) {
    auto [pull_x, pull_z] = mover_pull(troop);
    double kept = std::exp(-MOVER_DRAG * dt);
    troop.vx = troop.vx * kept + pull_x * (1.0 - kept) / MOVER_DRAG;
    troop.vz = troop.vz * kept + pull_z * (1.0 - kept) / MOVER_DRAG;
    troop.x += troop.vx * dt;
    troop.z += troop.vz * dt;
    if (troop.moving)
        mover_arrive(troop);
}

static int64_t mover_step(std::vector<vc::ref_t<troop_t>> troops, double dt,
        vc::ref_t<ground_t> ground)
{
    if (!ground)
        throw vc::except_t("mover_step was given no ground");
    int64_t moving = 0;
    for (auto &troop : troops) {
        if (!troop)
            throw vc::except_t("mover_step was given a list with an empty place in it");
        mover_step_troop(*troop, dt);
        troop->y = ground->height(troop->x, troop->z);
        moving += troop->moving;
    }
    return moving;
}

static double mover_top_speed() {
    return MOVER_PULL / MOVER_DRAG;
}

int mover_register_meta(vc::virt_state_t *vs) {
    ASSERT_FN(vc::add_lua_tab_funcs(vs, {
        {"mover_step", vc::luaw_function_wrapper<mover_step, std::vector<vc::ref_t<troop_t>>,
                double, vc::ref_t<ground_t>>},
        {"mover_top_speed", vc::luaw_function_wrapper<mover_top_speed>},
    }));
    return 0;
}
