/**
 * @file ReplayRoutes.cpp
 *
 * REST control surface for the historical replay engine.
 */

#include "routes/replay/ReplayRoutes.hpp"

#include "serialization/Json.hpp"

#include <string>
#include <utility>

namespace routes {

namespace {

crow::response jsonResponse(int status, crow::json::wvalue body) {
    crow::response response(status, body);
    response.set_header("Content-Type", "application/json");
    return response;
}

crow::response success(const std::string& message, crow::json::wvalue data) {
    crow::json::wvalue body;
    body["success"] = true;
    body["message"] = message;
    body["data"] = std::move(data);
    return jsonResponse(200, std::move(body));
}

crow::response failure(int status, const std::string& message) {
    crow::json::wvalue body;
    body["success"] = false;
    body["error"] = message;
    return jsonResponse(status, std::move(body));
}

crow::response commandResult(const market::ReplayResult& result, const std::string& message,
                             market::MarketDataService& marketData) {
    if (!result.ok) return failure(409, result.error);
    return success(message, serialization::replayStatusToJson(marketData.replayStatus()));
}

bool parseInteger(const crow::json::rvalue& value, long long& result) {
    if (value.t() != crow::json::type::Number) return false;
    const double number = value.d();
    const long long integer = static_cast<long long>(number);
    if (static_cast<double>(integer) != number) return false;
    result = integer;
    return true;
}

}  // namespace

void ReplayRoutes::registerRoutes(crow::SimpleApp& app, market::MarketDataService& marketData) {
    CROW_ROUTE(app, "/api/replay/status").methods("GET"_method)
    ([&marketData]() {
        return success("replay status retrieved",
                       serialization::replayStatusToJson(marketData.replayStatus()));
    });

    CROW_ROUTE(app, "/api/replay/start").methods("POST"_method)
    ([&marketData]() {
        return commandResult(marketData.startReplay(), "replay started", marketData);
    });

    CROW_ROUTE(app, "/api/replay/pause").methods("POST"_method)
    ([&marketData]() {
        return commandResult(marketData.pauseReplay(), "replay paused", marketData);
    });

    CROW_ROUTE(app, "/api/replay/resume").methods("POST"_method)
    ([&marketData]() {
        return commandResult(marketData.resumeReplay(), "replay resumed", marketData);
    });

    CROW_ROUTE(app, "/api/replay/stop").methods("POST"_method)
    ([&marketData]() {
        return commandResult(marketData.stopReplay(), "replay stopped", marketData);
    });

    CROW_ROUTE(app, "/api/replay/restart").methods("POST"_method)
    ([&marketData]() {
        return commandResult(marketData.restartReplay(), "replay restarted", marketData);
    });

    CROW_ROUTE(app, "/api/replay/speed").methods("POST"_method)
    ([&marketData](const crow::request& req) {
        auto body = crow::json::load(req.body);
        if (!body || !body.has("speed")) return failure(400, "speed is required");
        long long speed = 0;
        if (!parseInteger(body["speed"], speed)) return failure(400, "speed must be an integer");
        if (!market::ReplayEngine::supportedSpeed(static_cast<int>(speed))) {
            return failure(400, "speed must be one of 1, 2, 5, 10, 30, 60");
        }
        return commandResult(marketData.setReplaySpeed(static_cast<int>(speed)),
                             "replay speed changed", marketData);
    });

    CROW_ROUTE(app, "/api/replay/seek").methods("POST"_method)
    ([&marketData](const crow::request& req) {
        auto body = crow::json::load(req.body);
        if (!body || !body.has("timestampMs")) return failure(400, "timestampMs is required");
        long long timestampMs = 0;
        if (!parseInteger(body["timestampMs"], timestampMs) || timestampMs <= 0) {
            return failure(400, "timestampMs must be a positive integer");
        }
        return commandResult(marketData.seekReplay(timestampMs), "replay seeked", marketData);
    });
}

}  // namespace routes
