/**
 * @file HealthRoutes.cpp
 *
 * Health-check endpoint implementation.
 */

#include "routes/health/HealthRoutes.hpp"

namespace routes {

void HealthRoutes::registerRoutes(crow::SimpleApp& app, database::Database& db,
                                  market::MarketDataService& marketData,
                                  websocket::WebSocketManager& wsManager) {
    CROW_ROUTE(app, "/api/health").methods("GET"_method)

    ([&db, &marketData, &wsManager]() {
        std::string error;
        bool dbUp = db.ensureConnected(error);
        crow::json::wvalue response;
        response["status"] = dbUp ? "ok" : "degraded";
        response["service"] = "stock-market-backend";
        response["database"] = dbUp ? "connected" : "unavailable";
        if (!dbUp) response["databaseError"] = error;
        response["marketDataMode"] = marketData.status().mode;
        response["websocketClients"] = static_cast<int>(wsManager.clientCount());
        return response;
    });
}

}  // namespace routes
