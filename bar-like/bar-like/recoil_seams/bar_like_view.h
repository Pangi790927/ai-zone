#ifndef RECOIL_SEAM_BAR_LIKE_VIEW_H
#define RECOIL_SEAM_BAR_LIKE_VIEW_H

/**
 * @file bar_like_view.h
 * This header is what the copies of RecoilEngine's cameras read to ask about the ground the
 * player sees. Recoil's own tables of heights end at the rectangle its simulation plays on,
 * and the map of bar-like has no edges, so a camera that leaves the rectangle asks here. A
 * place is counted as Recoil counts it, from the corner of the rectangle. The answers are
 * for the view alone: the simulation never asks here. The functions are written in
 * src/recoil/recoil_view_ground.cpp. 02-12-2026
 */

#include "System/float3.h"

/* The greatest height above the ground that the eye of a camera of a match rises to, in
world units: 15,000 metres, at 16 world units to a metre. A camera that zooms by its
distance from the point it looks at takes it as its greatest distance. Every camera reads
this one number. 02-12-2026 */
inline constexpr float BAR_LIKE_VIEW_HEIGHT = 240000.0f;

/* How many times its height above the ground the eye draws to at the most, which a view
needs that is tilted toward the horizon, and the farthest a line of sight is followed to
the ground: that many times the greatest height. 02-12-2026 */
inline constexpr float BAR_LIKE_VIEW_REACH_HEIGHTS = 4.0f;
inline constexpr float BAR_LIKE_VIEW_REACH = BAR_LIKE_VIEW_REACH_HEIGHTS * BAR_LIKE_VIEW_HEIGHT;

/**
 * bar_like_view_height answers how high the ground the player sees is at a place. Inside
 * the rectangle Recoil plays on it is what Recoil's CGround::GetHeightReal answers the
 * view, and beyond the rectangle it is the height of the ground of bar-like. 02-12-2026
 *
 * @param x, z  The place, in world units of Recoil.
 *
 * @return The y of the ground there.
 */
float bar_like_view_height(float x, float z);

/**
 * bar_like_view_height_above_water answers how high the ground the player sees lies above
 * the surface of Recoil's water at a place, and 0 where it lies under that surface, as
 * Recoil's CGround::GetHeightAboveWater answers the view inside the rectangle. 02-12-2026
 *
 * @param x, z  The place, in world units of Recoil.
 *
 * @return The height of the ground there above the water, which is never negative.
 */
float bar_like_view_height_above_water(float x, float z);

/**
 * bar_like_view_normal answers the direction the ground the player sees faces at a place.
 * Inside the rectangle Recoil plays on it is what Recoil's CGround::GetSmoothNormal
 * answers the view, and beyond the rectangle it is counted from the heights of the ground
 * of bar-like one square of Recoil to each side. 02-12-2026
 *
 * @param x, z  The place, in world units of Recoil.
 *
 * @return A vector of length 1.
 */
float3 bar_like_view_normal(float x, float z);

/**
 * bar_like_view_ray answers how far along a line of sight the ground the player sees is
 * met. A line that meets the ground inside the rectangle Recoil plays on has the answer
 * of Recoil's CGround::LineGroundCol for the view; a line that meets it beyond the
 * rectangle meets the ground of bar-like. 02-12-2026
 *
 * @param from  Where the line starts, in world units of Recoil.
 * @param to    Where it ends.
 *
 * @return The distance from `from` to the ground along the line, or a negative number
 *         when the line ends before it meets the ground.
 */
float bar_like_view_ray(const float3& from, const float3& to);

#endif
