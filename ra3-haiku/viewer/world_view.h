#ifndef WORLD_VIEW_H
#define WORLD_VIEW_H

/*! @file world_view.h
 * A world view is what one player of Zero Hour can see at one logic frame: the players, and the
 * units, buildings and crates in that player's sight. The game writes it as text, one record on
 * each line; this file holds the view as plain data and reads those lines back into it.
 *
 * Core: world_view_t, and wv_parse_line() to fill one from the game's lines; wv_terrain_t, the
 * heights of the map's ground, and wv_parse_terrain_line() for the lines the game sends them in.
 * Detail: the records and their fields are the ones the game's WorldView.cpp writes, in the
 * same order; the lines "end" and "endterrain" close a view and a terrain and are the reader's
 * to notice, not this file's.
 * @date 15-11-2026 */

#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <vector>

/*! One player, as the viewer knows it. Money and power are zero for a player who is neither the
 * viewer nor its ally. @date 14-11-2026 */
struct wv_player_t {
    int index = -1;
    std::string relation;       /* self, ally, enemy or neutral */
    uint32_t money = 0;
    int power_made = 0;
    int power_used = 0;
    std::string side;
    std::string name;
};

/*! The part of a texture file that one portrait covers, in texture coordinates with the origin
 * at the top left. @date 14-11-2026 */
struct wv_image_t {
    std::string file;
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
};

/*! One unit, building or crate in the viewer's sight. The kind is a letter: I infantry,
 * V vehicle, A aircraft, S structure, C crate. The shape is its footprint on the ground: B a
 * box, major its half length along the way it faces and minor its half width, or C a circle of
 * radius major. The portrait names an image of the view and the name is the one the game shows
 * the player, its spaces written as underscores; each is "-" for an object whose type has none.
 * @date 15-11-2026 */
struct wv_object_t {
    uint32_t id = 0;
    int owner = -1;
    char kind = '?';
    float x = 0, y = 0, z = 0;
    float angle = 0;
    float health = 0, max_health = 0;
    bool moving = false;
    bool attacking = false;
    uint32_t contained_by = 0;
    char shape = 'C';
    float major = 0, minor = 0;
    std::string type;
    std::string portrait;
    std::string name;
};

/*! The heights of a map's ground at the crossings of a square grid: columns along x from x0,
 * rows along y from y0 (the south edge), a cell apart, held row after row. It is whole when it
 * holds a height for every crossing. @date 15-11-2026 */
struct wv_terrain_t {
    int columns = 0, rows = 0;
    float cell = 0;
    float x0 = 0, y0 = 0;
    std::string map;
    std::vector<float> heights;
};

/*! One note of the player's unit scripts, the Lua programs that command the player's units:
 * what a script said, the error that ended it, or that it was loaded or came to its end. The
 * sequence numbers grow by one from note to note; the kind is loaded, said, error or done.
 * @date 15-11-2026 */
struct wv_note_t {
    uint32_t sequence = 0;
    uint32_t frame = 0;
    std::string script;
    std::string kind;
    std::string text;
};

/*! What one player can see at one logic frame, with the newest notes of that player's unit
 * scripts. The extent is the map's rectangle in world units. @date 15-11-2026 */
struct world_view_t {
    uint32_t frame = 0;
    int viewer = -1;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    std::string map;
    std::vector<wv_player_t> players;
    std::map<std::string, wv_image_t> images;
    std::vector<wv_object_t> objects;
    std::vector<wv_note_t> notes;
};

/*! Reads one line of the game's text and adds its record to the view. It answers false for a
 * line that is no record it knows or that lacks fields, and leaves the view as it was.
 * @date 14-11-2026 */
inline bool wv_parse_line(world_view_t &view, const std::string &line);

/*! Answers the player of the view with that index, or nullptr when the view has none.
 * @date 14-11-2026 */
inline const wv_player_t *wv_find_player(const world_view_t &view, int index);

/*! Reads one line of the game's terrain text into the terrain: "terrain" starts it anew,
 * "heights" adds a row. It answers false for any other line, and for one that lacks fields.
 * @date 15-11-2026 */
inline bool wv_parse_terrain_line(wv_terrain_t &terrain, const std::string &line);

/*! Answers whether the terrain holds a height for every crossing of its grid, and has a grid.
 * @date 15-11-2026 */
inline bool wv_terrain_whole(const wv_terrain_t &terrain);

/* IMPLEMENTATION:
================================================================================================= */

/* The rest of the stream after the spaces that follow the last field read: a map or a player's
name may hold spaces, so it stands last on its line. 14-11-2026 */
inline std::string wv_rest_of(std::istringstream &in) {
    std::string rest;
    std::getline(in >> std::ws, rest);
    return rest;
}

inline bool wv_parse_frame(world_view_t &view, std::istringstream &in) {
    std::string viewer_word, extent_word, map_word;
    world_view_t head;
    in >> head.frame >> viewer_word >> head.viewer >> extent_word >> head.x0 >> head.y0 >> head.x1
            >> head.y1 >> map_word;
    if (!in || viewer_word != "viewer" || extent_word != "extent" || map_word != "map")
        return false;
    view.frame = head.frame;
    view.viewer = head.viewer;
    view.x0 = head.x0;
    view.y0 = head.y0;
    view.x1 = head.x1;
    view.y1 = head.y1;
    view.map = wv_rest_of(in);
    return true;
}

inline bool wv_parse_player(world_view_t &view, std::istringstream &in) {
    wv_player_t p;
    in >> p.index >> p.relation >> p.money >> p.power_made >> p.power_used >> p.side;
    if (!in)
        return false;
    p.name = wv_rest_of(in);
    view.players.push_back(p);
    return true;
}

inline bool wv_parse_image(world_view_t &view, std::istringstream &in) {
    std::string name;
    wv_image_t m;
    in >> name >> m.file >> m.u0 >> m.v0 >> m.u1 >> m.v1;
    if (!in)
        return false;
    view.images[name] = m;
    return true;
}

inline bool wv_parse_object(world_view_t &view, std::istringstream &in) {
    wv_object_t o;
    int moving = 0, attacking = 0;
    in >> o.id >> o.owner >> o.kind >> o.x >> o.y >> o.z >> o.angle >> o.health >> o.max_health
            >> moving >> attacking >> o.contained_by >> o.shape >> o.major >> o.minor >> o.type
            >> o.portrait >> o.name;
    if (!in)
        return false;
    o.moving = moving != 0;
    o.attacking = attacking != 0;
    view.objects.push_back(o);
    return true;
}

inline bool wv_parse_note(world_view_t &view, std::istringstream &in) {
    wv_note_t note;
    in >> note.sequence >> note.frame >> note.script >> note.kind;
    if (!in)
        return false;
    note.text = wv_rest_of(in);
    view.notes.push_back(note);
    return true;
}

inline bool wv_parse_line(world_view_t &view, const std::string &line) {
    std::istringstream in(line);
    std::string record;
    in >> record;
    if (record == "frame")
        return wv_parse_frame(view, in);
    if (record == "player")
        return wv_parse_player(view, in);
    if (record == "image")
        return wv_parse_image(view, in);
    if (record == "object")
        return wv_parse_object(view, in);
    if (record == "note")
        return wv_parse_note(view, in);
    return false;
}

inline const wv_player_t *wv_find_player(const world_view_t &view, int index) {
    for (const wv_player_t &p : view.players) {
        if (p.index == index)
            return &p;
    }
    return nullptr;
}

inline bool wv_parse_terrain_line(wv_terrain_t &terrain, const std::string &line) {
    std::istringstream in(line);
    std::string record;
    in >> record;
    if (record == "terrain") {
        wv_terrain_t head;
        std::string map_word;
        in >> head.columns >> head.rows >> head.cell >> head.x0 >> head.y0 >> map_word;
        if (!in || map_word != "map")
            return false;
        head.map = wv_rest_of(in);
        terrain = head;
        return true;
    }
    if (record == "heights") {
        for (float height; in >> height;)
            terrain.heights.push_back(height);
        return true;
    }
    return false;
}

inline bool wv_terrain_whole(const wv_terrain_t &terrain) {
    return terrain.columns > 1 && terrain.rows > 1 && terrain.cell > 0 &&
            terrain.heights.size() == (size_t)terrain.columns * (size_t)terrain.rows;
}

#endif
