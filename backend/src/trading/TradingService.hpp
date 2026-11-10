/**
 * @file TradingService.hpp
 *
 * One entry point for everything that changes orders: REST routes, the market
 * price feed (stop triggers) and the liquidity bots all go through here, so the
 * "persist in one transaction, then publish" rule lives in exactly one place.
 */

#pragma once

#include "database/connection/Database.hpp"
#include "database/repositories/notification/NotificationRepository.hpp"
#include "database/repositories/order/OrderRepository.hpp"
#include "database/repositories/trade/TradeRepository.hpp"
#include "market/MarketData.hpp"
#include "matching/MatchingEngine.hpp"
#include "trading/PortfolioService.hpp"
#include "websocket/WebSocketManager.hpp"

#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace trading {

class TradingService {
public:
    TradingService(matching::MatchingEngine& engine, database::Database& db,
                   database::OrderRepository& orders, database::TradeRepository& trades,
                   database::NotificationRepository& notifications,
                   websocket::WebSocketManager& ws, market::MarketDataService& marketData,
                   PortfolioService& portfolio)
        : engine_(engine), db_(db), orders_(orders), trades_(trades), notifications_(notifications), ws_(ws),
          marketData_(marketData), portfolio_(portfolio) {}

    /** Place an order; `currentPrice` (>0) lets an already-reached stop trigger at once. */
    matching::Outcome place(const orderbook::Order& order, double currentPrice,
                            matching::MatchResult& result, std::string& error);

    matching::Outcome cancel(const std::string& id, matching::MatchResult& result, std::string& error);

    /** Create, persist and broadcast a notification (best-effort). */
    void notify(int accountId, const std::string& category, const std::string& eventType,
                const std::string& title, const std::string& message,
                const std::string& symbol, const std::string& tradeId);

    /** Market price moved: activate every stop of `symbol` that is now reached. Returns activations. */
    int onPrice(const std::string& symbol, double price);

    /**
     * Keep a two-sided market-maker book around `referencePrice`.
     *
     * The simulator has no external participants, so without resting quotes a
     * market order could never execute. This seeds a few labelled (`source=bot`)
     * bid and ask levels, and refreshes them when they are consumed or when the
     * price moves far enough. It never crosses an existing order.
     */
    void ensureLiquidity(const std::string& symbol, double referencePrice);

    /** Broadcast what a committed operation changed. Only call after a successful commit. */
    void publish(const matching::MatchResult& result);

private:
    bool persist(const matching::MatchResult& result, std::string& error);

    /** Market-maker quotes currently seeded for one symbol. */
    struct LiquidityState {
        std::vector<std::string> orderIds;
        double lastPrice = 0.0;
    };

    matching::MatchingEngine& engine_;
    database::Database& db_;
    database::OrderRepository& orders_;
    database::TradeRepository& trades_;
    database::NotificationRepository& notifications_;
    websocket::WebSocketManager& ws_;
    market::MarketDataService& marketData_;
    PortfolioService& portfolio_;

    std::mutex liquidityMutex_;
    std::map<std::string, LiquidityState> liquidity_;
};

}  // namespace trading
