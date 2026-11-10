/**
 * @file Application.hpp
 *
 * Top-level application: owns every service and the Crow server.
 */

#pragma once

#include "config/Config.hpp"
#include "database/config/DatabaseConfig.hpp"
#include "database/connection/Database.hpp"
#include "database/repositories/price_alert/PriceAlertRepository.hpp"
#include "database/repositories/notification/NotificationRepository.hpp"
#include "database/repositories/order/OrderRepository.hpp"
#include "database/repositories/trade/TradeRepository.hpp"
#include "market/MarketData.hpp"
#include "matching/MatchingEngine.hpp"
#include "simulation/LiquidityBots.hpp"
#include "trading/FxRateService.hpp"
#include "trading/PortfolioService.hpp"
#include "trading/TradingService.hpp"
#include "websocket/WebSocketManager.hpp"

#include <crow.h>

namespace app {

/**
 * @brief Bootstraps and runs the backend.
 *
 * Startup order: connect to MySQL, create/migrate the schema, restore open
 * orders and id sequences into the matching engine, start market data, then
 * register routes and serve. The server refuses to start without a working
 * database, because accepting orders that cannot be stored would make every
 * "successful" trade a lie.
 */
class Application {
public:
    explicit Application(const config::Config& cfg);

    /** Start the server. Returns false if startup failed; otherwise blocks until shutdown. */
    bool run();

private:
    /** Restore open orders and id counters from the database. */
    bool recoverState(std::string& error);
    void registerRoutes();

    config::Config config_;
    database::DatabaseConfig dbConfig_;
    database::Database db_;
    database::OrderRepository orderRepo_;
    database::TradeRepository tradeRepo_;
    database::NotificationRepository notificationRepo_;
    database::PriceAlertRepository priceAlertRepo_;
    matching::MatchingEngine engine_;
    websocket::WebSocketManager wsManager_;  // declared before marketData_: outlives its thread
    market::MarketDataService marketData_;
    trading::FxRateService fxService_;
    trading::PortfolioService portfolio_;
    trading::TradingService trading_;
    simulation::LiquidityBots bots_;
    crow::SimpleApp app_;
};

}  // namespace app
