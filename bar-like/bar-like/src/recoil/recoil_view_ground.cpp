/**
 * @file recoil_view_ground.cpp
 * This file answers the copies of RecoilEngine's cameras about the ground the player sees,
 * as recoil_seams/bar_like_view.h declares it. Inside the rectangle Recoil plays on, the
 * answers are Recoil's own, from the heights it keeps for the view; beyond the rectangle
 * they are asked from the ground of bar-like, which has no edges. It is compiled as a file
 * of RecoilEngine is. 02-12-2026
 */

#include "bar_like_view.h"

#include "bar_like_map.h"

#include <algorithm>

#include "Map/Ground.h"
#include "Sim/Misc/GlobalConstants.h"

namespace {

/* The shortest stride of the walk along a line of sight over the ground of bar-like, in
world units: half a square of Recoil, and the 256th part of the length walked so far where
that is longer, which keeps a line to the horizon to some thousand strides. 02-12-2026 */
const double RAY_STRIDE = SQUARE_SIZE / 2.0;
const double RAY_WIDENING = 1.0 / 256.0;

/* Answers the ground of bar-like for a place beyond the rectangle Recoil plays on. It
answers nullptr for a place inside the rectangle, and when bar-like gave Recoil no ground;
Recoil's own tables then answer. 02-12-2026 */
ground_t* ground_beyond(float x, float z) {
    if (float3(x, 0.0f, z).IsInBounds())
        return nullptr;
    return bar_like_given_map().ground.get();
}

} // namespace

float bar_like_view_height(float x, float z) {
    ground_t* ground = ground_beyond(x, z);
    return ground ? (float)ground->height(x, z) : CGround::GetHeightReal(x, z, false);
}

float bar_like_view_height_above_water(float x, float z) {
    return std::max(0.0f, bar_like_view_height(x, z) - CGround::GetWaterLevel(x, z, false));
}

float3 bar_like_view_normal(float x, float z) {
    ground_t* ground = ground_beyond(x, z);
    if (!ground)
        return CGround::GetSmoothNormal(x, z, false);
    const double step = SQUARE_SIZE;
    const double along_x = ground->height(x - step, z) - ground->height(x + step, z);
    const double along_z = ground->height(x, z - step) - ground->height(x, z + step);
    return float3((float)along_x, (float)(2.0 * step), (float)along_z).Normalize();
}

float bar_like_view_ray(const float3& from, const float3& to) {
    const float inside = CGround::LineGroundCol(from, to, false);
    ground_t* ground = bar_like_given_map().ground.get();
    if (!ground)
        return inside;
    /* The whole line is walked over the ground of bar-like, which inside the rectangle is
    the ground Recoil was given. Where that walk ends inside the rectangle, Recoil's own
    answer for the line stands. 02-12-2026 */
    const double part = ground_line_meets(*ground, {from.x, from.y, from.z},
            {to.x, to.y, to.z}, RAY_STRIDE, RAY_WIDENING);
    if (part < 0.0 || (from + (to - from) * (float)part).IsInBounds())
        return inside;
    const float beyond = from.distance(to) * (float)part;
    return (inside >= 0.0f && inside < beyond) ? inside : beyond;
}
