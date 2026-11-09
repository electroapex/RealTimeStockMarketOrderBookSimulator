/**
 * @file WebSocketRoutes.cpp
 *
 * Implementation of WebSocket route registration.
 */

#include "websocket/WebSocketRoutes.hpp"

namespace websocket {

void WebSocketRoutes::registerRoutes(crow::SimpleApp& app, WebSocketManager& manager) {
    CROW_WEBSOCKET_ROUTE(app, "/ws")
        .onopen([&manager](crow::websocket::connection& connection) {
            manager.add(&connection);
            manager.sendHello(connection);
        })
        .onclose([&manager](crow::websocket::connection& connection, const std::string&) {
            manager.remove(&connection);
        })
        .onmessage([](crow::websocket::connection&, const std::string&, bool) {
            // The feed is server-to-client only; client messages are ignored.
        });
}

}  // namespace websocket
