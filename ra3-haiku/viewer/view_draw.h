#ifndef VIEW_DRAW_H
#define VIEW_DRAW_H

/*! @file view_draw.h
 * Draws a world view with imgui over the whole window: the map (view_map.h), and beside it the
 * link's state, the players, the unit scripts' notes, the legend of the map's labels and the
 * objects as tables, so that what the game sent can be read whole.
 *
 * Core: view_draw(), called once in each imgui frame, over the view_scene_t it keeps between
 * frames.
 * Detail: the legend stands beside the map so that it covers none of it. The units' models are
 * looked at for a change of their file once in VIEW_DRAW_MODELS_EVERY frames.
 * @date 15-11-2026 */

#include "view_map.h"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>

/*! Draws the client's latest view over the whole imgui viewport. It needs the OpenGL context to
 * be current, for the pictures it loads. @date 15-11-2026 */
inline void view_draw(const view_client_t &client, portraits_t &portraits, view_scene_t &scene);

/* IMPLEMENTATION:
================================================================================================= */

/* The legend, beside the map so that it covers none of it: what the contours stand for, and
each label of a building in sight with its full name. 15-11-2026 */
inline void view_draw_legend(const std::map<std::string, std::string> &labels,
        const terrain_map_t &ground)
{
    if (ground.texture != 0) {
        ImGui::Text("contours every %.0f, heights %.0f to %.0f", ground.step, ground.low,
                ground.high);
    }
    float height = std::min(labels.size() + 1.5f, 9.0f) * ImGui::GetTextLineHeightWithSpacing();
    ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
            ImGuiTableFlags_ScrollY;
    if (labels.empty() || !ImGui::BeginTable("legend", 2, flags, ImVec2(0, height)))
        return;
    ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 62.0f);
    ImGui::TableSetupColumn("building", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();
    for (const auto &[name, label] : labels) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(label.c_str());
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(name.c_str());
    }
    ImGui::EndTable();
}

inline void view_draw_players(const world_view_t &view) {
    if (!ImGui::BeginTable("players", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
        return;
    ImGui::TableSetupColumn("player", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("standing", ImGuiTableColumnFlags_WidthFixed, 62.0f);
    ImGui::TableSetupColumn("side", ImGuiTableColumnFlags_WidthStretch, 3.0f);
    ImGui::TableSetupColumn("money", ImGuiTableColumnFlags_WidthFixed, 52.0f);
    ImGui::TableSetupColumn("power", ImGuiTableColumnFlags_WidthFixed, 70.0f);
    ImGui::TableHeadersRow();
    for (const wv_player_t &p : view.players) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextColored(ImColor(view_colour_of(view, p.index)), "%d %s", p.index,
                p.name.c_str());
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(p.relation.c_str());
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(p.side.c_str());
        ImGui::TableNextColumn();
        ImGui::Text("%u", p.money);
        ImGui::TableNextColumn();
        ImGui::Text("%d / %d", p.power_made, p.power_used);
    }
    ImGui::EndTable();
}

inline void view_draw_objects(const world_view_t &view) {
    ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
            ImGuiTableFlags_ScrollY;
    if (!ImGui::BeginTable("objects", 6, flags))
        return;
    ImGui::TableSetupColumn("id", ImGuiTableColumnFlags_WidthFixed, 40.0f);
    ImGui::TableSetupColumn("kind", ImGuiTableColumnFlags_WidthFixed, 30.0f);
    ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, 3.0f);
    ImGui::TableSetupColumn("owner", ImGuiTableColumnFlags_WidthFixed, 38.0f);
    ImGui::TableSetupColumn("health", ImGuiTableColumnFlags_WidthFixed, 84.0f);
    ImGui::TableSetupColumn("place and state", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();
    for (const wv_object_t &o : view.objects) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::Text("%u", o.id);
        ImGui::TableNextColumn();
        ImGui::Text("%c", o.kind);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(view_full_name(o).c_str());
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", o.type.c_str());
        ImGui::TableNextColumn();
        ImGui::TextColored(ImColor(view_colour_of(view, o.owner)), "%d", o.owner);
        ImGui::TableNextColumn();
        ImGui::Text("%.0f / %.0f", o.health, o.max_health);
        ImGui::TableNextColumn();
        ImGui::Text("%.0f, %.0f%s%s", o.x, o.y, o.moving ? "  moving" : "",
                o.attacking ? "  attacking" : "");
    }
    ImGui::EndTable();
}

inline void view_draw_status(const view_client_t &client) {
    const world_view_t &view = client.latest;
    ImGui::Text("%s:%d  %s", client.host.c_str(), (int)client.port,
            client.connected ? "connected" : "not connected");
    ImGui::Text("views received %llu, terrains %llu, lines not understood %llu",
            (unsigned long long)client.received, (unsigned long long)client.terrains,
            (unsigned long long)client.bad_lines);
    ImGui::Text("frame %u  (%.1f s)  viewer %d", view.frame, view.frame / 30.0f, view.viewer);
    ImGui::TextWrapped("map %s", view.map.c_str());
    ImGui::Text("objects in sight %d", (int)view.objects.size());
}

inline void view_draw_models_status(const unit_models_t &models) {
    ImGui::Text("unit models %d, lines not understood %d", (int)models.models.size(),
            models.bad_lines);
}

/* The notes of the unit scripts, newest first: an error in the enemy's red. 15-11-2026 */
inline void view_draw_notes(const world_view_t &view) {
    ImGui::Text("unit scripts: %d notes", (int)view.notes.size());
    ImGui::BeginChild("notes", ImVec2(0, 130), ImGuiChildFlags_Borders);
    for (size_t i = view.notes.size(); i-- > 0;) {
        const wv_note_t &n = view.notes[i];
        ImVec4 colour = n.kind == "error" ? ImVec4(1.0f, 0.4f, 0.35f, 1.0f)
                : (n.kind == "said" ? ImVec4(1, 1, 1, 1) : ImVec4(0.6f, 0.6f, 0.6f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, colour);
        ImGui::TextWrapped("%.0f s  %s  %s  %s", n.frame / 30.0f, n.script.c_str(),
                n.kind.c_str(), n.text.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::EndChild();
}

inline void view_draw(const view_client_t &client, portraits_t &portraits, view_scene_t &scene) {
    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGuiWindowFlags fixed = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoBringToFrontOnFocus;
    float side = std::min(560.0f, viewport->WorkSize.x * 0.4f);
    std::map<std::string, std::string> labels = view_labels(client.latest);
    if (ImGui::GetFrameCount() % VIEW_DRAW_MODELS_EVERY == 0)
        unit_models_refresh(scene.models);

    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x - side, viewport->WorkSize.y));
    ImGui::Begin("map", nullptr, fixed | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse);
    view_draw_map(client, portraits, scene, labels);
    ImGui::End();

    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - side,
            viewport->WorkPos.y));
    ImGui::SetNextWindowSize(ImVec2(side, viewport->WorkSize.y));
    ImGui::Begin("data", nullptr, fixed);
    view_draw_status(client);
    view_draw_models_status(scene.models);
    ImGui::Text("the map window shows %.0f x %.0f world units, diagonal %.0f", scene.shown.x,
            scene.shown.y, std::hypot(scene.shown.x, scene.shown.y));
    ImGui::Text("a squad leader sees %.0f around; hold the left button on the map",
            VIEW_SQUAD_SIGHT);
    ImGui::Separator();
    view_draw_players(client.latest);
    ImGui::Separator();
    view_draw_notes(client.latest);
    ImGui::Separator();
    view_draw_legend(labels, scene.ground);
    ImGui::Separator();
    view_draw_objects(client.latest);
    ImGui::End();
}

#endif
