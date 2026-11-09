/**
 * @file WebSocketRoutes.hpp
 *
 * Registers the /ws WebSocket endpoint.
 */

#pragma once

#include "websocket/WebSocketManager.hpp"

#include <crow.h>

#include <functional>

namespace websocket {

class WebSocketRoutes {
public:
    /**
     * `initialStatus` (optional) supplies the `replay.status` event sent to a
     * client immediately after `hello`, so a new UI tab knows the replay state.
     */
    static void registerRoutes(crow::SimpleApp& app, WebSocketManager& manager,
                               std::function<crow::json::wvalue()> initialStatus = {});
};

} // namespace websocket
