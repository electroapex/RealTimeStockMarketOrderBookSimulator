/**
 * @file OrderRoutes.hpp
 *
 * REST routes for orders, trades, order books and the activity summary.
 */

#pragma once

#include "database/connection/Database.hpp"
#include "database/repositories/order/OrderRepository.hpp"
#include "database/repositories/trade/TradeRepository.hpp"
#include "market/MarketData.hpp"
#include "matching/MatchingEngine.hpp"
#include "simulation/LiquidityBots.hpp"
#include "trading/TradingService.hpp"
#include "websocket/WebSocketManager.hpp"

#include <crow.h>

namespace routes {

/**
 * @brief Registers /api/orders, /api/trades, /api/orderbook and /api/portfolio.
 *
 * Order placement and cancellation go through the matching engine with a
 * persistence callback: the engine only keeps a result once the database
 * transaction (orders + trades together) has committed. WebSocket events are
 * published after that commit, so clients never see something that is not stored.
 */
class OrderRoutes {
public:
    static void registerRoutes(crow::SimpleApp& app, matching::MatchingEngine& engine,
                               database::Database& db, database::OrderRepository& orderRepo,
                               database::TradeRepository& tradeRepo,
                               market::MarketDataService& marketData,
                               trading::TradingService& trading,
                               simulation::LiquidityBots& bots);
};

}  // namespace routes
