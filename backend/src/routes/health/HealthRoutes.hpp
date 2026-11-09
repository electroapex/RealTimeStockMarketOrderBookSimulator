/**
 * @file HealthRoutes.hpp
 *
 * Health-check endpoint.
 */

#pragma once

#include "database/connection/Database.hpp"
#include "market/MarketData.hpp"
#include "websocket/WebSocketManager.hpp"

#include <crow.h>

namespace routes {

/** @brief Registers GET /api/health (service, database and market-data status). */
class HealthRoutes {
public:
    static void registerRoutes(crow::SimpleApp& app, database::Database& db,
                               market::MarketDataService& marketData,
                               websocket::WebSocketManager& wsManager);
};

}  // namespace routes
