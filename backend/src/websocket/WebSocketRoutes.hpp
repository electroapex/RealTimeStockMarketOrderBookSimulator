/**
 * @file WebSocketRoutes.hpp
 *
 * Registers the /ws WebSocket endpoint.
 */

#pragma once

#include "websocket/WebSocketManager.hpp"

#include <crow.h>

namespace websocket {

class WebSocketRoutes {
public:
    static void registerRoutes(crow::SimpleApp& app, WebSocketManager& manager);
};

} // namespace websocket
