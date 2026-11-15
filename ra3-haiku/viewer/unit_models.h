#ifndef UNIT_MODELS_H
#define UNIT_MODELS_H

/*! @file unit_models.h
 * Small models of the game's units, seen from above, that the map draws in place of a portrait:
 * a humvee as a body on four wheels with a turret, a tank on its tracks, a soldier as shoulders,
 * a head and a weapon. The models are not code: they are read from a text file, so a model is
 * changed or added without building the viewer again.
 *
 * Core: unit_models_t, kept up to date with its file by unit_models_refresh();
 * unit_models_find() answers the model of a type of unit, and unit_models_draw() draws one.
 * Detail: the file's lines, a "#" starting a comment:
 *   colour NAME R G B         names a colour; "team" and "side" need no line: team is the
 *                             colour of the owner's standing to the viewer, side the colour
 *                             named america, china, gla or civilian, by the unit's type
 *   model NAME                starts a model; the lines below belong to it
 *   match WORD [WORD ...]     the model is for the types whose name holds one of the words
 *   kind LETTER               the model is also for every unit of that kind that no model matches
 *   scale F                   the model is drawn F times the size of the unit's footprint: the
 *                             game keeps a circle around a soldier much wider than his body
 *   rect X0 Y0 X1 Y1 COLOUR   the parts, drawn in the file's order, each filled and edged
 *   circle X Y R COLOUR
 *   ring X Y R WIDTH COLOUR
 *   line X0 Y0 X1 Y1 WIDTH COLOUR
 *   poly X Y X Y X Y [...] COLOUR      (convex)
 *   rotor X Y R BLADES COLOUR          that many blades turning about a hub
 * A part's places are in the unit's own frame: x from -1 at its rear to 1 at its front, y from
 * -1 at its right side to 1 at its left; radii and widths are in the y unit, but a rotor's
 * radius in the x unit, since blades are sized by a craft's length. Of the models that match a
 * type the first in the file is taken, so the particular ones stand above the general.
 * @date 15-11-2026 */

#include "imgui.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#define UNIT_MODELS_COLOUR_TEAM     -1
#define UNIT_MODELS_COLOUR_SIDE     -2
#define UNIT_MODELS_COLOUR_UNKNOWN  -3

enum unit_shape_e : int32_t {
    UNIT_SHAPE_RECT,
    UNIT_SHAPE_CIRCLE,
    UNIT_SHAPE_RING,
    UNIT_SHAPE_LINE,
    UNIT_SHAPE_POLY,
    UNIT_SHAPE_ROTOR,
};

/*! One part of a model: its shape, the numbers its line gave, and its colour, an index into the
 * models' colours or one of the UNIT_MODELS_COLOUR_ values. @date 15-11-2026 */
struct unit_part_t {
    unit_shape_e shape = UNIT_SHAPE_RECT;
    std::vector<float> at;
    int colour = 0;
};

struct unit_model_t {
    std::string name;
    std::vector<std::string> matches;
    char kind = 0;
    float scale = 1.0f;
    std::vector<unit_part_t> parts;
};

/*! The models of a file, with the colours it names, the time the file had when it was read,
 * and how many of its lines could not be understood. @date 15-11-2026 */
struct unit_models_t {
    std::string path;
    std::filesystem::file_time_type read_at{};
    std::map<std::string, int> colour_named;
    std::vector<ImU32> colours;
    std::vector<unit_model_t> models;
    std::map<std::string, int> model_of;
    int bad_lines = 0;
};

/*! Where and how a model is drawn: the screen point of the unit's middle, the screen vectors of
 * one step forward and one step to the left in the unit's own frame, and the two colours that
 * depend on the unit. @date 15-11-2026 */
struct unit_pose_t {
    ImVec2 at;
    ImVec2 forward;
    ImVec2 left;
    ImU32 team = 0;
    ImU32 side = 0;
};

/*! Reads the models' file again when it has changed since it was read, or was never read; a
 * file that is missing leaves no models. @date 15-11-2026 */
inline void unit_models_refresh(unit_models_t &models);

/*! Answers the model for a type of unit of that kind, or nullptr when no model matches the type
 * and none stands for the kind. @date 15-11-2026 */
inline const unit_model_t *unit_models_find(unit_models_t &models, const std::string &type,
        char kind);

/*! Answers the colour the file names for the side a type of unit belongs to, or grey when the
 * file names none. @date 15-11-2026 */
inline ImU32 unit_models_side_colour(const unit_models_t &models, const std::string &type);

/*! Draws a model on the current imgui window, in the pose given. @date 15-11-2026 */
inline void unit_models_draw(const unit_models_t &models, const unit_model_t &model,
        const unit_pose_t &pose);

/* IMPLEMENTATION:
================================================================================================= */

inline int unit_models_colour_index(const unit_models_t &models, const std::string &name) {
    if (name == "team")
        return UNIT_MODELS_COLOUR_TEAM;
    if (name == "side")
        return UNIT_MODELS_COLOUR_SIDE;
    auto it = models.colour_named.find(name);
    return it == models.colour_named.end() ? UNIT_MODELS_COLOUR_UNKNOWN : it->second;
}

/* Adds the part a line describes to the last model: its numbers, then its colour. It answers
false when the shape got the wrong count of numbers, a colour no line named, or no model.
15-11-2026 */
inline bool unit_models_parse_part(unit_models_t &models, unit_shape_e shape,
        const std::vector<std::string> &words)
{
    static const size_t counts[] = {4, 3, 4, 5, 0, 4};
    unit_part_t part;
    part.shape = shape;
    for (size_t i = 1; i + 1 < words.size(); i++)
        part.at.push_back(std::stof(words[i]));
    part.colour = unit_models_colour_index(models, words.back());

    size_t n = part.at.size();
    bool counted = shape == UNIT_SHAPE_POLY ? (n >= 6 && n % 2 == 0) : n == counts[shape];
    if (models.models.empty() || !counted || part.colour == UNIT_MODELS_COLOUR_UNKNOWN)
        return false;
    models.models.back().parts.push_back(part);
    return true;
}

inline bool unit_models_parse_words(unit_models_t &models, const std::vector<std::string> &words) {
    static const std::map<std::string, unit_shape_e> shapes = {
        {"rect", UNIT_SHAPE_RECT}, {"circle", UNIT_SHAPE_CIRCLE}, {"ring", UNIT_SHAPE_RING},
        {"line", UNIT_SHAPE_LINE}, {"poly", UNIT_SHAPE_POLY}, {"rotor", UNIT_SHAPE_ROTOR},
    };
    const std::string &first = words[0];
    if (first == "colour" && words.size() == 5) {
        models.colour_named[words[1]] = (int)models.colours.size();
        models.colours.push_back(IM_COL32(std::stoi(words[2]), std::stoi(words[3]),
                std::stoi(words[4]), 255));
        return true;
    }
    if (first == "model" && words.size() == 2) {
        models.models.push_back(unit_model_t{words[1]});
        return true;
    }
    if (models.models.empty() || words.size() < 2)
        return false;
    if (first == "match") {
        models.models.back().matches.insert(models.models.back().matches.end(), words.begin() + 1,
                words.end());
        return true;
    }
    if (first == "kind") {
        models.models.back().kind = words[1][0];
        return true;
    }
    if (first == "scale") {
        models.models.back().scale = std::stof(words[1]);
        return true;
    }
    auto shape = shapes.find(first);
    return shape != shapes.end() && unit_models_parse_part(models, shape->second, words);
}

/* Reads one line of the file; a number that is no number makes the line a bad one. 15-11-2026 */
inline bool unit_models_parse_line(unit_models_t &models, const std::string &line) {
    std::istringstream in(line.substr(0, line.find('#')));
    std::vector<std::string> words;
    for (std::string word; in >> word;)
        words.push_back(word);
    if (words.empty())
        return true;
    try {
        return unit_models_parse_words(models, words);
    }
    catch (const std::exception &) {
        return false;
    }
}

inline void unit_models_refresh(unit_models_t &models) {
    std::error_code ec;
    auto written = std::filesystem::last_write_time(models.path, ec);
    if (ec || written == models.read_at)
        return;

    models.read_at = written;
    models.colour_named.clear();
    models.colours.clear();
    models.models.clear();
    models.model_of.clear();
    models.bad_lines = 0;
    std::ifstream file(models.path);
    for (std::string line; std::getline(file, line);) {
        if (!unit_models_parse_line(models, line))
            models.bad_lines++;
    }
}

inline const unit_model_t *unit_models_find(unit_models_t &models, const std::string &type,
        char kind)
{
    std::string key = type + '/' + kind;
    auto known = models.model_of.find(key);
    if (known != models.model_of.end())
        return known->second < 0 ? nullptr : &models.models[known->second];

    int found = -1, of_kind = -1;
    for (int i = 0; i < (int)models.models.size() && found < 0; i++) {
        for (const std::string &word : models.models[i].matches) {
            if (type.find(word) != std::string::npos)
                found = i;
        }
        if (of_kind < 0 && models.models[i].kind == kind)
            of_kind = i;
    }
    /* without a match the loop above went through every model, so of_kind is the first one
    that stands for the kind. 15-11-2026 */
    if (found < 0)
        found = of_kind;
    models.model_of[key] = found;
    return found < 0 ? nullptr : &models.models[found];
}

inline ImU32 unit_models_side_colour(const unit_models_t &models, const std::string &type) {
    const char *name = "civilian";
    if (type.find("America") != std::string::npos)
        name = "america";
    else if (type.find("China") != std::string::npos)
        name = "china";
    else if (type.find("GLA") != std::string::npos)
        name = "gla";
    auto it = models.colour_named.find(name);
    if (it == models.colour_named.end())
        return IM_COL32(150, 150, 150, 255);
    return models.colours[it->second];
}

inline ImU32 unit_models_darker(ImU32 colour) {
    ImVec4 c = ImGui::ColorConvertU32ToFloat4(colour);
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x * 0.4f, c.y * 0.4f, c.z * 0.4f, 1.0f));
}

inline ImVec2 unit_models_point(const unit_pose_t &pose, float x, float y) {
    return ImVec2(pose.at.x + pose.forward.x * x + pose.left.x * y,
            pose.at.y + pose.forward.y * x + pose.left.y * y);
}

/* Draws a filled and edged polygon through the part's points, taken in pairs. 15-11-2026 */
inline void unit_models_draw_poly(const unit_pose_t &pose, const std::vector<float> &at,
        ImU32 colour)
{
    ImVec2 points[16];
    int count = std::min((int)at.size() / 2, 16);
    for (int i = 0; i < count; i++)
        points[i] = unit_models_point(pose, at[i * 2], at[i * 2 + 1]);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddConvexPolyFilled(points, count, colour);
    draw->AddPolyline(points, count, unit_models_darker(colour), ImDrawFlags_Closed, 1.0f);
}

/* Draws a rotor: its blades as lines from the hub, turning with the time, so that a craft that
flies by blades is told at a glance from one that does not. 15-11-2026 */
inline void unit_models_draw_rotor(const unit_pose_t &pose, const std::vector<float> &at,
        ImU32 colour)
{
    ImDrawList *draw = ImGui::GetWindowDrawList();
    ImVec2 hub = unit_models_point(pose, at[0], at[1]);
    float radius = at[2] * std::hypot(pose.forward.x, pose.forward.y);
    int blades = std::max((int)at[3], 1);
    float turn = (float)ImGui::GetTime() * 9.0f;
    for (int i = 0; i < blades; i++) {
        float angle = turn + i * 6.2831853f / blades;
        ImVec2 tip(hub.x + std::cos(angle) * radius, hub.y + std::sin(angle) * radius);
        draw->AddLine(hub, tip, colour, std::max(radius * 0.09f, 1.5f));
    }
    draw->AddCircle(hub, radius, colour, 0, 1.0f);
    draw->AddCircleFilled(hub, std::max(radius * 0.12f, 1.5f), colour);
}

inline void unit_models_draw_part(const unit_pose_t &pose, const unit_part_t &part, ImU32 colour) {
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const std::vector<float> &at = part.at;
    float unit = std::hypot(pose.left.x, pose.left.y);
    switch (part.shape) {
    case UNIT_SHAPE_RECT:
        unit_models_draw_poly(pose, {at[0], at[1], at[2], at[1], at[2], at[3], at[0], at[3]},
                colour);
        break;
    case UNIT_SHAPE_CIRCLE:
        draw->AddCircleFilled(unit_models_point(pose, at[0], at[1]), at[2] * unit, colour);
        draw->AddCircle(unit_models_point(pose, at[0], at[1]), at[2] * unit,
                unit_models_darker(colour));
        break;
    case UNIT_SHAPE_RING:
        draw->AddCircle(unit_models_point(pose, at[0], at[1]), at[2] * unit, colour, 0,
                std::max(at[3] * unit, 1.0f));
        break;
    case UNIT_SHAPE_LINE:
        draw->AddLine(unit_models_point(pose, at[0], at[1]), unit_models_point(pose, at[2], at[3]),
                colour, std::max(at[4] * unit, 1.0f));
        break;
    case UNIT_SHAPE_POLY:
        unit_models_draw_poly(pose, at, colour);
        break;
    case UNIT_SHAPE_ROTOR:
        unit_models_draw_rotor(pose, at, colour);
        break;
    }
}

inline void unit_models_draw(const unit_models_t &models, const unit_model_t &model,
        const unit_pose_t &placed)
{
    unit_pose_t pose = placed;
    pose.forward = ImVec2(placed.forward.x * model.scale, placed.forward.y * model.scale);
    pose.left = ImVec2(placed.left.x * model.scale, placed.left.y * model.scale);
    for (const unit_part_t &part : model.parts) {
        ImU32 colour = pose.team;
        if (part.colour == UNIT_MODELS_COLOUR_SIDE)
            colour = pose.side;
        else if (part.colour != UNIT_MODELS_COLOUR_TEAM)
            colour = models.colours[part.colour];
        unit_models_draw_part(pose, part, colour);
    }
}

#endif
