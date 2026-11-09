/**
 * @file WebSocketManager.cpp
 *
 * WebSocket connection registry and event broadcasting.
 */

#include "websocket/WebSocketManager.hpp"

#include "util/TimeUtil.hpp"

namespace websocket {

std::string WebSocketManager::envelope(const std::string& type, long long eventId,
                                       long long timestampMs, crow::json::wvalue data) const {
    crow::json::wvalue message;
    message["type"] = type;
    message["eventId"] = eventId;
    message["timestamp"] = util::toIso8601(timestampMs > 0 ? timestampMs : util::nowMs());
    message["data"] = std::move(data);
    return message.dump();
}

void WebSocketManager::add(crow::websocket::connection* connection) {
    std::lock_guard<std::mutex> lock(mutex_);
    connections_.insert(connection);
}

void WebSocketManager::remove(crow::websocket::connection* connection) {
    std::lock_guard<std::mutex> lock(mutex_);
    connections_.erase(connection);
}

void WebSocketManager::broadcast(const std::string& type, crow::json::wvalue data) {
    broadcastAt(type, 0, std::move(data));
}

void WebSocketManager::broadcastAt(const std::string& type, long long timestampMs,
                                   crow::json::wvalue data) {
    // The id is assigned and the message sent under one lock so clients see
    // events in id order even when several threads publish at once.
    std::lock_guard<std::mutex> lock(mutex_);
    std::string text = envelope(type, ++lastEventId_, timestampMs, std::move(data));
    for (auto* connection : connections_) connection->send_text(text);
}

void WebSocketManager::sendEvent(crow::websocket::connection& connection,
                                 const std::string& type, crow::json::wvalue data,
                                 long long timestampMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    connection.send_text(envelope(type, ++lastEventId_, timestampMs, std::move(data)));
}

void WebSocketManager::sendHello(crow::websocket::connection& connection) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (serverStartMs_ == 0) serverStartMs_ = util::nowMs();
    crow::json::wvalue data;
    data["serverStart"] = util::toIso8601(serverStartMs_);
    connection.send_text(envelope("hello", lastEventId_.load(), 0, std::move(data)));
}

std::size_t WebSocketManager::clientCount() {
    std::lock_guard<std::mutex> lock(mutex_);
    return connections_.size();
}

}  // namespace websocket
