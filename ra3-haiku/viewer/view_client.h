#ifndef VIEW_CLIENT_H
#define VIEW_CLIENT_H

/*! @file view_client.h
 * The viewer's link to the game: a coroutine that connects to the address the world views are
 * served at, reads them as they come, and keeps the last whole one.
 *
 * Core: view_client_t and view_client_run(), a coroutine for a colib pool.
 * Detail: the stream is text lines; the lines of one view are followed by a line "end", and the
 * lines of the map's terrain, which the game sends ahead of a match's views, by "endterrain". A
 * view or a terrain is kept only once its last line arrived, so the viewer never draws half of
 * one. A lost or refused connection is tried again twice a second, for as long as the pool runs.
 * @date 15-11-2026 */

#include "world_view.h"

#include "co_utils.h"

#include <cstdint>
#include <string>

#define VIEW_CLIENT_DEFAULT_PORT    7771
#define VIEW_CLIENT_RETRY_MS        500

/*! The link's state, for the one who draws: the last whole view received and how many came, the
 * last whole terrain received and how many came, and whether a connection is open now.
 * @date 15-11-2026 */
struct view_client_t {
    std::string host = "127.0.0.1";
    uint16_t port = VIEW_CLIENT_DEFAULT_PORT;
    world_view_t latest;
    uint64_t received = 0;
    wv_terrain_t terrain;
    uint64_t terrains = 0;
    uint64_t bad_lines = 0;
    bool connected = false;
};

/*! Keeps the client's view up to date from the game, connecting again whenever the connection
 * is lost. It never returns by itself: it ends with its pool. @date 14-11-2026 */
inline co::task_t view_client_run(view_client_t &client);

/* IMPLEMENTATION:
================================================================================================= */

/* What one connection has received and not finished yet: the bytes after the last whole line,
the view and the terrain being built from the lines so far. 15-11-2026 */
struct view_incoming_t {
    std::string pending;
    world_view_t view;
    wv_terrain_t terrain;
};

/* Adds one line to what is being built. At "end" the view becomes the client's latest; at
"endterrain" the terrain becomes the client's, when it came whole. 15-11-2026 */
inline void view_client_take_line(view_client_t &client, view_incoming_t &incoming,
        const std::string &line)
{
    if (line == "end") {
        client.latest = std::move(incoming.view);
        incoming.view = world_view_t{};
        client.received++;
    }
    else if (line == "endterrain") {
        if (wv_terrain_whole(incoming.terrain)) {
            client.terrain = std::move(incoming.terrain);
            client.terrains++;
        }
        incoming.terrain = wv_terrain_t{};
    }
    else if (!wv_parse_terrain_line(incoming.terrain, line) &&
            !wv_parse_line(incoming.view, line))
    {
        client.bad_lines++;
    }
}

/* Takes the whole lines out of the bytes received so far. 15-11-2026 */
inline void view_client_take_lines(view_client_t &client, view_incoming_t &incoming) {
    std::string &pending = incoming.pending;
    size_t start = 0;
    for (size_t nl; (nl = pending.find('\n', start)) != std::string::npos; start = nl + 1) {
        std::string line = pending.substr(start, nl - start);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!line.empty())
            view_client_take_line(client, incoming, line);
    }
    pending.erase(0, start);
}

/* Reads views from an open connection until it closes or fails. 14-11-2026 */
inline co::task_t view_client_session(view_client_t &client, SOCKET sock) {
    view_incoming_t incoming;
    char chunk[64 * 1024];

    while (true) {
        auto n = co_await co::read((HANDLE)sock, chunk, sizeof(chunk));
        if (n <= 0)
            co_return co::ERROR_GENERIC;
        incoming.pending.append(chunk, (size_t)n);
        view_client_take_lines(client, incoming);
    }
}

inline co::task_t view_client_run(view_client_t &client) {
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(client.port);
    inet_pton(AF_INET, client.host.c_str(), &addr.sin_addr);

    while (true) {
        SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock != INVALID_SOCKET) {
            int ret = co_await co::connect(sock, (sockaddr *)&addr, sizeof(addr));
            if (ret == co::ERROR_OK) {
                client.connected = true;
                co_await view_client_session(client, sock);
                client.connected = false;
            }
            closesocket(sock);
        }
        co_await co::sleep_ms(VIEW_CLIENT_RETRY_MS);
    }
    co_return co::ERROR_OK;
}

#endif
