/**
 * @file ReplayRoutes.hpp
 *
 * REST control surface for the historical replay engine.
 */

#pragma once

#include "market/MarketData.hpp"

#include <crow.h>

namespace routes {

/**
 * @brief Registers /api/replay/status and the start/pause/resume/stop/
 *        restart/speed/seek commands.
 */
class ReplayRoutes {
public:
    static void registerRoutes(crow::SimpleApp& app, market::MarketDataService& marketData);
};

}  // namespace routes
