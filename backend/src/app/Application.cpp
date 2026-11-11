/**
 * @file Application.cpp
 *
 * Application bootstrap and server startup logic.
 */

#include "app/Application.hpp"

#include "database/schema/Schema.hpp"
#include "routes/health/HealthRoutes.hpp"
#include "routes/market/MarketRoutes.hpp"
#include "routes/notification/NotificationRoutes.hpp"
#include "routes/orders/OrderRoutes.hpp"
#include "routes/portfolio/PortfolioRoutes.hpp"
#include "routes/replay/ReplayRoutes.hpp"
#include "serialization/Json.hpp"
#include "util/TimeUtil.hpp"
#include "websocket/WebSocketRoutes.hpp"

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>

#ifndef STOCKSIM_INSTRUMENTS_FILE
#define STOCKSIM_INSTRUMENTS_FILE "backend/config/instruments.json"
#endif

namespace app {

namespace {

/** Load the instrument list (INSTRUMENTS_FILE overrides the build-time default). */
std::vector<market::Instrument> loadInstrumentsOrThrow() {
    const char* override = std::getenv("INSTRUMENTS_FILE");
    std::string path = (override != nullptr && override[0] != '\0') ? override : STOCKSIM_INSTRUMENTS_FILE;
    std::vector<market::Instrument> instruments;
    std::string error;
    if (!market::loadInstruments(path, instruments, error)) throw std::runtime_error(error);
    return instruments;
}

}  // namespace

Application::Application(const config::Config& cfg)
    : config_(cfg),
      dbConfig_(database::loadDatabaseConfig()),
      orderRepo_(db_),
      tradeRepo_(db_),
      notificationRepo_(db_),
      priceAlertRepo_(db_),
      marketData_(loadInstrumentsOrThrow(), market::loadMarketConfig(true)),
      fxService_(db_),
      portfolio_(db_, orderRepo_, notificationRepo_, marketData_, fxService_, wsManager_),
      trading_(engine_, db_, orderRepo_, tradeRepo_, notificationRepo_, wsManager_, marketData_, portfolio_) {}

bool Application::recoverState(std::string& error) {
    std::vector<orderbook::Order> open;
    if (!orderRepo_.findOpen(open, error)) return false;
    std::size_t recovered = 0, droppedBots = 0;
    for (const auto& order : open) {
        if (order.source == "bot") {
            // Market-maker quotes are regenerated around the current price on
            // startup; restoring stale ones would leave the book out of date.
            orderbook::Order cancelled = order;
            cancelled.status = "cancelled";
            cancelled.updatedAtMs = util::nowMs();
            if (!orderRepo_.save(cancelled, error)) return false;
            ++droppedBots;
            continue;
        }
        engine_.recoverOrder(order);
        ++recovered;
    }

    // Ids are derived from these counters, so a restart must continue after
    // the highest stored id (open or closed) or new orders would collide.
    long long lastOrder = 0, lastTrade = 0;
    if (!orderRepo_.maxIdNumber(lastOrder, error) || !tradeRepo_.maxIdNumber(lastTrade, error)) return false;
    engine_.setSequences(lastOrder, lastTrade);
    std::cout << "Recovered " << recovered << " open order(s), dropped " << droppedBots
              << " stale bot order(s); next order ORD-" << lastOrder + 1
              << ", next trade TRD-" << lastTrade + 1 << "\n";
    return true;
}

bool Application::run() {
    std::string error;
    std::cout << "Connecting to MySQL at " << dbConfig_.host << ":" << dbConfig_.port << "...\n";
    if (!db_.connect(dbConfig_.host, dbConfig_.port, dbConfig_.database, dbConfig_.user,
                     dbConfig_.password, error)) {
        std::cerr << "Database connection failed: " << error << "\n"
                  << "The backend needs MySQL/MariaDB to store orders and trades. "
                     "Check DB_HOST, DB_PORT, DB_NAME, DB_USER and DB_PASSWORD.\n";
        return false;
    }
    if (!database::Schema::initialize(db_, error)) {
        std::cerr << "Database schema initialization failed: " << error << "\n";
        return false;
    }
    if (!recoverState(error)) {
        std::cerr << "Recovering state from the database failed: " << error << "\n";
        return false;
    }
    portfolio_.ensureAccount(error);
    if (!error.empty()) {
        std::cerr << "Portfolio account init failed: " << error << "\n";
        return false;
    }
    std::cout << "Database ready.\n";

    auto status = marketData_.status();
    std::cout << "Market data: " << status.description << "\n";
    if (!status.note.empty()) std::cout << "  note: " << status.note << "\n";
    if (marketData_.historicalMode()) {
        std::cout << "  datasets:";
        for (const auto& symbol : marketData_.historicalStore().symbols()) std::cout << " " << symbol;
        std::cout << "\n  replay: use POST /api/replay/start (state starts stopped)\n";
    }

    marketData_.setReplayEventCallback(
        [this](const std::string& type, const market::ReplayStatus& replay) {
            wsManager_.broadcastAt(type, replay.virtualTimeMs,
                                   serialization::replayStatusToJson(replay));
        });

    marketData_.setQuoteCallback([this](const market::Quote& quote, const market::Status& current) {
        // Historical price events carry the virtual replay timestamp.
        const long long timestampMs = marketData_.historicalMode() ? quote.quoteTimeMs : 0;
        wsManager_.broadcastAt("market.price_update", timestampMs,
                               serialization::quoteToJson(quote, current));
        if (quote.hasData) {
            // Keep resting liquidity around the reference price so market orders
            // execute, then let the new price reach any waiting stop orders.
            trading_.ensureLiquidity(quote.symbol, quote.price);
            trading_.onPrice(quote.symbol, quote.price);

            // Price alerts.
            std::vector<database::PriceAlert> alerts;
            std::string aerr;
            if (priceAlertRepo_.findAll(database::Database::defaultAccountId(), alerts, aerr)) {
                for (auto& a : alerts) {
                    if (a.symbol != quote.symbol) continue;
                    bool hit = (a.direction == "above" && quote.price >= a.targetPrice) ||
                               (a.direction == "below" && quote.price <= a.targetPrice);
                    if (hit && !a.triggered) {
                        // Latch: once triggered, an alert stays triggered until the
                        // user explicitly re-arms it. Auto re-arming on every price
                        // crossing caused repeated notifications.
                        priceAlertRepo_.updateTriggered(a.id, true, aerr);
                        std::ostringstream msg;
                        msg << a.symbol << " reached " << a.targetPrice << " (" << a.direction << ").";
                        trading_.notify(database::Database::defaultAccountId(), "watchlist", "price.alert",
                                       "Price Alert Triggered", msg.str(), a.symbol, "");
                    }
                }
            }
        }
    });
    fxService_.start();
    marketData_.start();

    registerRoutes();
    std::cout << "Server listening on " << config_.host() << ":" << config_.port() << "\n";
    app_.bindaddr(config_.host()).port(config_.port()).multithreaded().run();
    fxService_.stop();
    marketData_.stop();
    return true;
}

void Application::registerRoutes() {
    routes::HealthRoutes::registerRoutes(app_, db_, marketData_, wsManager_);
    routes::OrderRoutes::registerRoutes(app_, engine_, db_, orderRepo_, tradeRepo_, marketData_, trading_);
    routes::MarketRoutes::registerRoutes(app_, marketData_, tradeRepo_);
    routes::ReplayRoutes::registerRoutes(app_, marketData_);
    routes::PortfolioRoutes::registerRoutes(app_, portfolio_, fxService_, marketData_);
    routes::NotificationRoutes::registerRoutes(app_, db_, notificationRepo_, priceAlertRepo_, wsManager_);
    websocket::WebSocketRoutes::registerRoutes(app_, wsManager_, [this]() {
        return serialization::replayStatusToJson(marketData_.replayStatus());
    });
}

}  // namespace app
