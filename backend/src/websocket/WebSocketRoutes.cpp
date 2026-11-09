/**
 * @file WebSocketRoutes.cpp
 *
 * Implementation of WebSocket route registration.
 */

#include "websocket/WebSocketRoutes.hpp"

#include <utility>

namespace websocket {

void WebSocketRoutes::registerRoutes(crow::SimpleApp& app, WebSocketManager& manager,
                                     std::function<crow::json::wvalue()> initialStatus) {
    CROW_WEBSOCKET_ROUTE(app, "/ws")
        .onopen([&manager, initialStatus = std::move(initialStatus)](crow::websocket::connection& connection) {
            manager.add(&connection);
            manager.sendHello(connection);
            if (initialStatus) {
                manager.sendEvent(connection, "replay.status", initialStatus());
            }
        })
        .onclose([&manager](crow::websocket::connection& connection, const std::string&) {
            manager.remove(&connection);
        })
        .onmessage([](crow::websocket::connection&, const std::string&, bool) {
            // The feed is server-to-client only; client messages are ignored.
        });
}

}  // namespace websocket
