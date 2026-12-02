#ifndef MOVER_COMPOSER_H
#define MOVER_COMPOSER_H

#include "bar_like_composer.h"

/**
 * mover_register_meta gives Lua the mover, which is what makes troops travel. This mover is a
 * mock: it stands where a real mover and a path finder will be. A moving troop is pulled
 * straight toward its goal, is slowed by drag, and slides to rest on the goal. It stands on the
 * ground wherever it is, but no slope slows it and no other troop is in its way. 30-11-2026
 *
 * | Lua function                      | What it does                                          |
 * |-----------------------------------|-------------------------------------------------------|
 * | vc.mover_step(troops, dt, ground) | It advances every troop of the list by dt seconds,    |
 * |                                   | puts each on the ground, and answers how many of them |
 * |                                   | are still moving. A troop that came to rest on its    |
 * |                                   | goal stops moving.                                    |
 * | vc.mover_top_speed()              | It answers the speed, in world units a second, that a |
 * |                                   | troop far from its goal settles at.                   |
 *
 * @param vs  The state the functions are registered in.
 *
 * @return 0 on success and a negative value when the registration failed.
 */
int mover_register_meta(vc::virt_state_t *vs);

#endif
