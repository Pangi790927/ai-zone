#ifndef RECOIL_GROUND_DRAWER_H
#define RECOIL_GROUND_DRAWER_H

/**
 * @file ground_drawer.h
 * This inner header of the bridge declares the object RecoilEngine asks to draw the ground
 * of bar-like. It is read only by the files of the bridge, which are compiled as Recoil's
 * code is. 02-12-2026
 */

#include <memory>

#include "Map/BaseGroundDrawer.h"

/**
 * ground_drawer_make makes the object that stands where RecoilEngine keeps the drawer of
 * its ground. It draws nothing itself: where Recoil asks for the ground, it tells the
 * OpenGL layer that the scene of bar-like, or its ground alone, belongs there. Toward
 * everything that watches a ground drawer it behaves as the drawer of Recoil's own maps
 * does: it keeps the pictures a game reads the ground from, fills them in every frame that
 * asks for them, follows the same settings and the same switches of Lua, and sends the
 * same events at the same moments. It is called by a caller that may call OpenGL at that
 * moment. 02-12-2026
 */
std::unique_ptr<CBaseGroundDrawer> ground_drawer_make();

/**
 * ground_drawer_forget_view makes recoil_read_camera answer that RecoilEngine has drawn no
 * world yet, until the ground is asked for again. It is called when a new map is given.
 * 02-12-2026
 */
void ground_drawer_forget_view();

#endif
