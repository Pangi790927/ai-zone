#ifndef VIEW_MAP_H
#define VIEW_MAP_H

/*! @file view_map.h
 * Draws the map of a world view with imgui: a topographic picture of the ground with every
 * object on top at its real size, as the outline of the footprint the game gives it: a building
 * with a label in it, a unit with its model on it (unit_models.h), or with its portrait when its
 * type has no model.
 *
 * Core: view_draw_map(), called inside an imgui window in each frame, over a view_scene_t it
 * keeps between frames; view_labels(), view_full_name() and view_colour_of() for the one who
 * writes about the same objects beside the map.
 * Detail: north is up, as on the game's radar: the world's y grows upward on the screen. A
 * building's label is made of the first letters of its name's words (CC for Command Center),
 * longer where two names would share one. An outline has the colour of its owner's standing to
 * the viewer (green the viewer's own, blue an ally's, red an enemy's, grey a neutral's). The
 * wheel zooms on the map, about the point under the mouse, and a drag with the right button
 * moves it.
 * @date 15-11-2026 */

#include "portraits.h"
#include "terrain_map.h"
#include "unit_models.h"
#include "view_client.h"

#include "imgui.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <string>

/* The side, in pixels, of a unit's face when its footprint is too small to hold one: the
smallest at which a portrait is still told from another. 15-11-2026 */
#define VIEW_DRAW_FACE_PX           22.0f

/* The pixels for one world unit that the units' models are never drawn under. Below it every
model is enlarged about its middle by the same factor, so that a car stays larger than a soldier
at any zoom; from it on the models have their real size. The footprint under a model always
keeps the real size. 15-11-2026 */
#define VIEW_DRAW_MODEL_MIN_SCALE   0.8f

/* The models' file is looked at for a change once in this many frames. 15-11-2026 */
#define VIEW_DRAW_MODELS_EVERY      30

/* How far a squad leader sees, in world units. Pangi, 15-11-2026, of the map zoomed in on his
base: "the diagonal will be the radius in which squad leaders see"; the window then showed 974
by 931 world units, measured on a capture from two barracks 226 units apart, which makes the
diagonal 1350. Seen as a circle on the map that was too much: "let's try 4 times smaller", so
a quarter of it, rounded: 340. Then: "let us try 500 units". 15-11-2026 */
#define VIEW_SQUAD_SIGHT            500.0f

/*! What the drawing keeps between frames: the zoom over the size that fits the whole map, how
 * far the map is moved from the middle, in pixels, the ground's picture with the count of
 * terrains the client had received when it was drawn, and the units' models, whose path is the
 * owner's to set before the first frame. @date 15-11-2026 */
struct view_scene_t {
    float zoom = 1.0f;
    ImVec2 moved = ImVec2(0, 0);
    terrain_map_t ground;
    uint64_t ground_of = 0;
    unit_models_t models;
    ImVec2 shown = ImVec2(0, 0);    /* what the map window showed last, in world units */
};

/*! Answers the colour of a player's standing to the viewer of the view. @date 15-11-2026 */
inline ImU32 view_colour_of(const world_view_t &view, int owner);

/*! Answers the object's name as the game shows it, or its type when the game gives it no name.
 * @date 15-11-2026 */
inline std::string view_full_name(const wv_object_t &o);

/*! Answers the label of every building in sight, by its full name. @date 15-11-2026 */
inline std::map<std::string, std::string> view_labels(const world_view_t &view);

/*! Draws the client's latest view as a map over the current imgui window, the buildings under
 * the labels given. It needs the OpenGL context to be current, for the pictures it loads.
 * @date 15-11-2026 */
inline void view_draw_map(const view_client_t &client, portraits_t &portraits,
        view_scene_t &scene, const std::map<std::string, std::string> &labels);

/* IMPLEMENTATION:
================================================================================================= */

/* The place of the map on the screen for one frame: world units to pixels. 14-11-2026 */
struct view_map_t {
    ImVec2 origin;      /* the screen point of the map's west and north corner */
    float scale = 1;    /* pixels for one world unit */
    float x0 = 0, y1 = 0;
};

inline ImVec2 view_to_screen(const view_map_t &map, float x, float y) {
    return ImVec2(map.origin.x + (x - map.x0) * map.scale, map.origin.y + (map.y1 - y) * map.scale);
}

inline ImU32 view_colour_of(const world_view_t &view, int owner) {
    const wv_player_t *player = wv_find_player(view, owner);
    if (!player || player->relation == "neutral")
        return IM_COL32(190, 190, 190, 255);
    if (player->relation == "self")
        return IM_COL32(60, 230, 90, 255);
    if (player->relation == "ally")
        return IM_COL32(90, 160, 255, 255);
    return IM_COL32(250, 70, 60, 255);
}

/* The object's name as the game shows it, or its type when the game gives it no name.
15-11-2026 */
inline std::string view_full_name(const wv_object_t &o) {
    if (o.name.empty() || o.name == "-")
        return o.type;
    std::string name = o.name;
    std::replace(name.begin(), name.end(), '_', ' ');
    return name;
}

/* The shortest label of an object: the first letters of its name's words, up to the first word
that starts with no letter (the game adds a hint to some names after a dash); for an object
without a name, the capitals of its type after the last underscore. 15-11-2026 */
inline std::string view_short_name(const wv_object_t &o) {
    std::string label;
    if (o.name.empty() || o.name == "-") {
        for (char c : o.type.substr(o.type.find_last_of('_') + 1)) {
            if (std::isupper((unsigned char)c))
                label += c;
        }
        return label.empty() ? std::string(1, o.kind) : label;
    }
    bool word_starts = true;
    for (char c : o.name) {
        if (word_starts && c != '_') {
            if (!std::isalnum((unsigned char)c))
                break;
            label += (char)std::toupper((unsigned char)c);
        }
        word_starts = c == '_';
    }
    return label;
}

/* A longer label, for names whose shortest labels are the same: the name's first three letters
(Bar for Barracks beside Bun for Bunker). 15-11-2026 */
inline std::string view_longer_name(const std::string &full_name) {
    std::string label;
    for (char c : full_name) {
        if (std::isalnum((unsigned char)c) && label.size() < 3)
            label += label.empty() ? (char)std::toupper((unsigned char)c) : c;
    }
    return label;
}

/* The label of every building in sight, by its full name: the shortest one, or the longer one
for the names that would share it. 15-11-2026 */
inline std::map<std::string, std::string> view_labels(const world_view_t &view) {
    std::map<std::string, std::string> label_of;
    std::map<std::string, int> names_with;
    for (const wv_object_t &o : view.objects) {
        if (o.kind == 'S' && label_of.emplace(view_full_name(o), view_short_name(o)).second)
            names_with[view_short_name(o)]++;
    }
    for (auto &[name, label] : label_of) {
        if (names_with[label] > 1)
            label = view_longer_name(name);
    }
    return label_of;
}

/* Zooms with the wheel and moves with a right drag while the mouse is over the map. The zoom
keeps the point of the map under the mouse where it is: the map is moved by what the new zoom
would have carried that point away from the mouse. 15-11-2026 */
inline void view_take_input(view_scene_t &scene) {
    if (!ImGui::IsWindowHovered())
        return;
    ImGuiIO &io = ImGui::GetIO();
    if (io.MouseWheel != 0) {
        float factor = io.MouseWheel > 0 ? 1.15f : 1.0f / 1.15f;
        float zoom = std::clamp(scene.zoom * factor, 0.5f, 20.0f);
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 room = ImGui::GetContentRegionAvail();
        ImVec2 mouse(io.MousePos.x - pos.x - room.x * 0.5f, io.MousePos.y - pos.y - room.y * 0.5f);
        scene.moved.x = mouse.x - (mouse.x - scene.moved.x) * zoom / scene.zoom;
        scene.moved.y = mouse.y - (mouse.y - scene.moved.y) * zoom / scene.zoom;
        scene.zoom = zoom;
    }
    if (ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
        scene.moved.x += io.MouseDelta.x;
        scene.moved.y += io.MouseDelta.y;
    }
}

inline view_map_t view_place_map(const world_view_t &view, const view_scene_t &scene) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 room = ImGui::GetContentRegionAvail();
    float width = std::max(view.x1 - view.x0, 1.0f);
    float height = std::max(view.y1 - view.y0, 1.0f);

    view_map_t map;
    map.scale = std::min(room.x / width, room.y / height) * scene.zoom;
    map.x0 = view.x0;
    map.y1 = view.y1;
    map.origin.x = pos.x + (room.x - width * map.scale) * 0.5f + scene.moved.x;
    map.origin.y = pos.y + (room.y - height * map.scale) * 0.5f + scene.moved.y;
    return map;
}

inline void view_object_tooltip(const world_view_t &view, const wv_object_t &o) {
    const wv_player_t *owner = wv_find_player(view, o.owner);
    ImGui::BeginTooltip();
    ImGui::Text("%s  (%s, id %u, kind %c)", view_full_name(o).c_str(), o.type.c_str(), o.id,
            o.kind);
    ImGui::Text("owner %d %s", o.owner, owner ? owner->side.c_str() : "-");
    ImGui::Text("at %.0f, %.0f, %.0f  angle %.2f", o.x, o.y, o.z, o.angle);
    ImGui::Text("footprint %c %.0f x %.0f", o.shape, o.major * 2,
            (o.shape == 'B' ? o.minor : o.major) * 2);
    ImGui::Text("health %.0f / %.0f%s%s", o.health, o.max_health, o.moving ? "  moving" : "",
            o.attacking ? "  attacking" : "");
    if (o.contained_by != 0)
        ImGui::Text("inside object %u", o.contained_by);
    ImGui::EndTooltip();
}

/* A health bar of the given width, centred under the point. 15-11-2026 */
inline void view_draw_health(const wv_object_t &o, ImVec2 under, float width) {
    if (o.max_health <= 0)
        return;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    float part = std::clamp(o.health / o.max_health, 0.0f, 1.0f);
    ImVec2 a(under.x - width * 0.5f, under.y), b(under.x + width * 0.5f, under.y + 4);
    draw->AddRectFilled(a, b, IM_COL32(70, 0, 0, 255));
    draw->AddRectFilled(a, ImVec2(a.x + width * part, b.y), IM_COL32(40, 230, 40, 255));
}

/* The object's footprint: a box turned the way the object faces, or a circle, as an outline,
over a dark fill when asked for one. 15-11-2026 */
inline void view_draw_footprint(const view_map_t &map, const wv_object_t &o, ImU32 colour,
        bool filled)
{
    ImDrawList *draw = ImGui::GetWindowDrawList();
    ImU32 fill = filled ? IM_COL32(18, 18, 18, 185) : IM_COL32(0, 0, 0, 0);
    /* an outline without a fill lies under a model: thin and faint, so that the model and not
    the circle the game keeps around it is what the eye takes for the unit. 15-11-2026 */
    float weight = filled ? 2.0f : 1.0f;
    if (!filled)
        colour = (colour & 0x00ffffffu) | 0x78000000u;
    if (o.shape != 'B') {
        ImVec2 centre = view_to_screen(map, o.x, o.y);
        draw->AddCircleFilled(centre, o.major * map.scale, fill);
        draw->AddCircle(centre, o.major * map.scale, colour, 0, weight);
        return;
    }
    float fx = std::cos(o.angle) * o.major, fy = std::sin(o.angle) * o.major;
    float sx = -std::sin(o.angle) * o.minor, sy = std::cos(o.angle) * o.minor;
    ImVec2 corners[4] = {
        view_to_screen(map, o.x + fx + sx, o.y + fy + sy),
        view_to_screen(map, o.x + fx - sx, o.y + fy - sy),
        view_to_screen(map, o.x - fx - sx, o.y - fy - sy),
        view_to_screen(map, o.x - fx + sx, o.y - fy + sy),
    };
    draw->AddConvexPolyFilled(corners, 4, fill);
    draw->AddPolyline(corners, 4, colour, ImDrawFlags_Closed, weight);
}

/* A building: its footprint, with its label and its health in the middle. 15-11-2026 */
inline void view_draw_structure(const world_view_t &view, const view_map_t &map,
        const wv_object_t &o, const std::string &label)
{
    view_draw_footprint(map, o, view_colour_of(view, o.owner), true);

    ImVec2 size = ImGui::CalcTextSize(label.c_str());
    ImVec2 centre = view_to_screen(map, o.x, o.y);
    ImVec2 corner(centre.x - size.x * 0.5f, centre.y - size.y * 0.5f - 2);
    ImGui::GetWindowDrawList()->AddText(corner, IM_COL32(255, 255, 255, 255), label.c_str());
    view_draw_health(o, ImVec2(centre.x, centre.y + size.y * 0.5f), std::max(size.x, 18.0f));

    float reach = std::max(o.major, o.shape == 'B' ? o.minor : o.major) * map.scale;
    ImVec2 mouse = ImGui::GetIO().MousePos;
    if (ImGui::IsWindowHovered() && std::hypot(mouse.x - centre.x, mouse.y - centre.y) < reach)
        view_object_tooltip(view, o);
}

/* What tells a unit's type: its portrait in the square from a to b, in a frame of the owner's
colour, or the first letters of its name there when its type has no picture. 15-11-2026 */
inline void view_draw_face(const world_view_t &view, portraits_t &portraits, const wv_object_t &o,
        ImVec2 a, ImVec2 b)
{
    ImDrawList *draw = ImGui::GetWindowDrawList();
    auto image = view.images.find(o.portrait);
    GLuint texture = image == view.images.end() ? 0
            : portraits_texture(portraits, image->second.file);
    if (texture != 0) {
        const wv_image_t &m = image->second;
        draw->AddImage((ImTextureID)(intptr_t)texture, a, b, ImVec2(m.u0, m.v0),
                ImVec2(m.u1, m.v1));
    }
    else {
        draw->AddRectFilled(a, b, IM_COL32(30, 30, 30, 235));
        draw->AddText(ImVec2(a.x + 2, a.y + 2), IM_COL32(255, 255, 255, 255),
                view_short_name(o).c_str());
    }
    draw->AddRect(a, b, view_colour_of(view, o.owner));
}

/* Draws the unit's model over its footprint, turned the way the unit faces: at the unit's real
size, or enlarged about its middle while the map shows less than VIEW_DRAW_MODEL_MIN_SCALE
pixels for a world unit. It answers how far from the middle the footprint the model was drawn
for reaches, in pixels. 15-11-2026 */
inline float view_draw_model(const world_view_t &view, const view_map_t &map,
        const unit_models_t &models, const unit_model_t &model, const wv_object_t &o)
{
    float length = o.major * map.scale;
    float width = (o.shape == 'B' ? o.minor : o.major) * map.scale;
    float grown = std::max(1.0f, VIEW_DRAW_MODEL_MIN_SCALE / map.scale);
    length *= grown;
    width *= grown;

    /* the screen's y grows downward, the world's upward. 15-11-2026 */
    unit_pose_t pose;
    pose.at = view_to_screen(map, o.x, o.y);
    pose.forward = ImVec2(std::cos(o.angle) * length, -std::sin(o.angle) * length);
    pose.left = ImVec2(-std::sin(o.angle) * width, -std::cos(o.angle) * width);
    pose.team = view_colour_of(view, o.owner);
    pose.side = unit_models_side_colour(models, o.type);
    unit_models_draw(models, model, pose);
    return std::max(length, width);
}

/* A unit that has a model: its footprint at its real size, the model on it, its health under
it. 15-11-2026 */
inline void view_draw_modelled_unit(const world_view_t &view, const view_map_t &map,
        const unit_models_t &models, const unit_model_t &model, const wv_object_t &o)
{
    view_draw_footprint(map, o, view_colour_of(view, o.owner), false);
    float reach = view_draw_model(view, map, models, model, o);
    ImVec2 at = view_to_screen(map, o.x, o.y);
    view_draw_health(o, ImVec2(at.x, at.y + reach + 2), std::max(reach * 1.4f, 8.0f));

    ImVec2 mouse = ImGui::GetIO().MousePos;
    if (ImGui::IsWindowHovered() && std::hypot(mouse.x - at.x, mouse.y - at.y) < reach)
        view_object_tooltip(view, o);
}

/* A unit or a crate without a model: its footprint at its real size, and its face, which tells
its type. The face lies inside the footprint when that is large enough to show it; over a
smaller footprint it stands just above, at a size that can be read. 15-11-2026 */
inline void view_draw_unit(const world_view_t &view, portraits_t &portraits,
        const view_map_t &map, const wv_object_t &o)
{
    view_draw_footprint(map, o, view_colour_of(view, o.owner), true);

    float inside = (o.shape == 'B' ? std::min(o.major, o.minor) : o.major * 0.7071f) * map.scale;
    float reach = std::max(o.major, o.shape == 'B' ? o.minor : o.major) * map.scale;
    ImVec2 at = view_to_screen(map, o.x, o.y);
    ImVec2 a(at.x - inside, at.y - inside), b(at.x + inside, at.y + inside);
    if (inside * 2 < VIEW_DRAW_FACE_PX) {
        a = ImVec2(at.x - VIEW_DRAW_FACE_PX * 0.5f, at.y - reach - 2 - VIEW_DRAW_FACE_PX);
        b = ImVec2(at.x + VIEW_DRAW_FACE_PX * 0.5f, at.y - reach - 2);
    }
    view_draw_face(view, portraits, o, a, b);
    view_draw_health(o, ImVec2(at.x, at.y + reach + 1), std::max(reach * 2, 8.0f));

    ImVec2 mouse = ImGui::GetIO().MousePos;
    bool on_foot = std::hypot(mouse.x - at.x, mouse.y - at.y) < std::max(reach, 4.0f);
    if (ImGui::IsWindowHovered() && (on_foot || ImGui::IsMouseHoveringRect(a, b)))
        view_object_tooltip(view, o);
}

/* Brings the ground's picture up to date with the client's terrain, and draws it; without a
terrain yet, a plain rectangle of the map's size. 15-11-2026 */
inline void view_draw_ground(const view_client_t &client, const view_map_t &map,
        view_scene_t &scene)
{
    if (client.terrains != scene.ground_of && wv_terrain_whole(client.terrain)) {
        terrain_map_draw(scene.ground, client.terrain);
        terrain_map_upload(scene.ground);
        scene.ground_of = client.terrains;
    }
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const world_view_t &view = client.latest;
    const terrain_map_t &ground = scene.ground;
    if (ground.texture != 0) {
        draw->AddImage((ImTextureID)(intptr_t)ground.texture,
                view_to_screen(map, ground.x0, ground.y1),
                view_to_screen(map, ground.x1, ground.y0));
    }
    else {
        draw->AddRectFilled(view_to_screen(map, view.x0, view.y1),
                view_to_screen(map, view.x1, view.y0), IM_COL32(28, 34, 28, 255));
    }
    draw->AddRect(view_to_screen(map, view.x0, view.y1), view_to_screen(map, view.x1, view.y0),
            IM_COL32(120, 120, 120, 255));
}

/* While the left button is held over the map, draws how far a squad leader standing under the
mouse would see. 15-11-2026 */
inline void view_draw_sight(const view_map_t &map) {
    if (!ImGui::IsWindowHovered() || !ImGui::IsMouseDown(ImGuiMouseButton_Left))
        return;
    ImVec2 mouse = ImGui::GetIO().MousePos;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddCircle(mouse, VIEW_SQUAD_SIGHT * map.scale, IM_COL32(255, 230, 90, 255), 96, 2.0f);
    draw->AddCircleFilled(mouse, 3.0f, IM_COL32(255, 230, 90, 255));
    draw->AddText(ImVec2(mouse.x + 8, mouse.y + 8), IM_COL32(255, 230, 90, 255),
            "a squad leader's sight");
}

inline void view_draw_map(const view_client_t &client, portraits_t &portraits,
        view_scene_t &scene, const std::map<std::string, std::string> &labels)
{
    const world_view_t &view = client.latest;
    view_take_input(scene);
    view_map_t map = view_place_map(view, scene);
    view_draw_ground(client, map, scene);

    /* buildings first, so that the units standing by them stay in sight. 14-11-2026 */
    for (const wv_object_t &o : view.objects) {
        if (o.kind == 'S')
            view_draw_structure(view, map, o, labels.at(view_full_name(o)));
    }
    for (const wv_object_t &o : view.objects) {
        if (o.kind == 'S')
            continue;
        const unit_model_t *model = unit_models_find(scene.models, o.type, o.kind);
        if (model)
            view_draw_modelled_unit(view, map, scene.models, *model, o);
        else
            view_draw_unit(view, portraits, map, o);
    }
    view_draw_sight(map);

    ImVec2 room = ImGui::GetContentRegionAvail();
    scene.shown = ImVec2(room.x / map.scale, room.y / map.scale);
}

#endif
