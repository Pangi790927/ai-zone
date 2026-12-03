/**
 * @file pieces_view.cpp
 * This file answers what the choice of the pieces of the ground asks of a view: whether a
 * box may be seen, and how large a length is drawn. Both are read from the matrix the camera
 * draws with, so they hold for a camera of bar-like and for one that sees through the view
 * of RecoilEngine alike. 02-12-2026
 */

#include "ground_pieces_composer/pieces_parts.h"

#include <glm/gtc/type_ptr.hpp>

/* Answers one row of a matrix, which gives one number of the clip space of a place.
02-12-2026 */
static glm::dvec4 matrix_row(const glm::dmat4 &matrix, int row) {
    return {matrix[0][row], matrix[1][row], matrix[2][row], matrix[3][row]};
}

pieces_view_t pieces_view(camera_t &cam, double aspect, double rows) {
    float to_screen[16];
    cam.write_mvp(to_screen, aspect, 0, 0, 0, 1, 1, 1);
    pieces_view_t view;
    view.to_screen = glm::dmat4(glm::make_mat4(to_screen));
    view.eye = {cam.x, cam.y, cam.z};
    view.reach = cam.zfar;

    /* A place is inside the view when its x and its y lie between -w and w and its depth
    between 0 and w. 02-12-2026 */
    const glm::dvec4 across = matrix_row(view.to_screen, 0);
    const glm::dvec4 upward = matrix_row(view.to_screen, 1);
    const glm::dvec4 depth = matrix_row(view.to_screen, 2);
    const glm::dvec4 weight = matrix_row(view.to_screen, 3);
    view.sides[0] = weight + across;
    view.sides[1] = weight - across;
    view.sides[2] = weight + upward;
    view.sides[3] = weight - upward;
    view.sides[4] = depth;
    view.sides[5] = weight - depth;

    /* The row of y grows by the scale of the projection for every unit of length upward on
    the picture, and half the rows of the picture span 1 of it. The weight of a view with
    perspective is the distance along the line of sight. 02-12-2026 */
    view.perspective = glm::length(glm::dvec3(weight)) > 1e-9;
    view.pixels = glm::length(glm::dvec3(upward)) * rows / 2.0;
    return view;
}

bool pieces_view_sees(const pieces_view_t &view, const pieces_box_t &box) {
    for (const glm::dvec4 &side : view.sides) {
        /* The corner of the box that lies farthest to the inside of this side. 02-12-2026 */
        const glm::dvec4 corner(side.x > 0 ? box.most.x : box.least.x,
                side.y > 0 ? box.most.y : box.least.y, side.z > 0 ? box.most.z : box.least.z,
                1.0);
        if (glm::dot(side, corner) < 0.0)
            return false;
    }
    return true;
}

double pieces_view_pixels(const pieces_view_t &view, const pieces_box_t &box, double length) {
    if (!view.perspective)
        return length * view.pixels;
    const glm::dvec3 nearest = glm::clamp(view.eye, box.least, box.most);
    const double away = glm::distance(view.eye, nearest);
    if (away <= 0.0)
        return std::numeric_limits<double>::infinity();
    return length * view.pixels / away;
}
