#ifndef RECOIL_SEAM_BAR_LIKE_MAP_H
#define RECOIL_SEAM_BAR_LIKE_MAP_H

/**
 * @file bar_like_map.h
 * This header is what the copy of RecoilEngine's ReadMap.cpp reads to reach the map of
 * bar-like. The functions are written in src/recoil/recoil_ground_map.cpp. 01-12-2026
 */

/* The types of bar-like, which the prefix of Recoil's files leaves out. 02-12-2026 */
#include "bar_like_composer.h"
#include "recoil_composer.h"

class CReadMap;

/**
 * bar_like_give_map keeps the map that bar-like gives to RecoilEngine, for the moment Recoil
 * loads its map. 01-12-2026
 *
 * @param map  The map; it is copied.
 */
void bar_like_give_map(const recoil_map_t &map);

/**
 * bar_like_given_map answers the map that bar-like last gave to RecoilEngine. 02-12-2026
 *
 * @return The map; it has no ground while bar-like gave none.
 */
const recoil_map_t &bar_like_given_map();

/**
 * bar_like_read_map answers the map that bar-like gave, in the form Recoil keeps a map in.
 * The caller owns the answer, as it owns a map Recoil read from a file. 01-12-2026
 *
 * @return The map, or nullptr when bar-like gave no ground; Recoil then loads a map of its own
 *         kind.
 */
CReadMap *bar_like_read_map();

#endif
