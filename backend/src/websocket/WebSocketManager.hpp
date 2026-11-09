/**
 * @file WebSocketManager.hpp
 *
 * Tracks connected WebSocket clients and broadcasts typed events.
 */

#pragma once

#include <crow.h>

#include <atomic>
#include <mutex>
#include <set>
#include <string>

namespace websocket {

/**
 * @brief Connection registry plus event broadcaster.
 *
 * Every event is wrapped as
 * `{ "type", "eventId", "timestamp", "data" }`. `eventId` increases by one
 * per broadcast so clients can discard duplicates and spot gaps; on
 * (re)connect the server sends a "hello" event carrying the current id.
 */
class WebSocketManager {
public:
    void add(crow::websocket::connection* connection);
    void remove(crow::websocket::connection* connection);

    /** Wrap `data` in the event envelope and send it to every connected client. */
    void broadcast(const std::string& type, crow::json::wvalue data);

    /**
     * Broadcast with an explicit envelope timestamp. Historical replay uses
     * its virtual clock here; `timestampMs <= 0` means wall-clock time.
     */
    void broadcastAt(const std::string& type, long long timestampMs, crow::json::wvalue data);

    /** Send one typed event to a single connection (used for the initial replay status). */
    void sendEvent(crow::websocket::connection& connection, const std::string& type,
                   crow::json::wvalue data, long long timestampMs = 0);

    /** Send the "hello" event (current eventId + server start time) to one new client. */
    void sendHello(crow::websocket::connection& connection);

    std::size_t clientCount();

private:
    std::string envelope(const std::string& type, long long eventId, long long timestampMs,
                         crow::json::wvalue data) const;

    std::mutex mutex_;
    std::set<crow::websocket::connection*> connections_;
    std::atomic<long long> lastEventId_{0};
    long long serverStartMs_ = 0;
};

}  // namespace websocket
