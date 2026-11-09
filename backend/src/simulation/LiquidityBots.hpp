/**
 * @file LiquidityBots.hpp
 *
 * Opt-in order-flow generator. When started it places random limit/market orders
 * around the current market price so the book, trades and charts have activity.
 * Every bot order is stored with source = "bot" and the feature is OFF by default.
 */

#pragma once

#include "market/MarketData.hpp"
#include "trading/TradingService.hpp"
#include "websocket/WebSocketManager.hpp"

#include <atomic>
#include <mutex>
#include <random>
#include <thread>

namespace simulation {

class LiquidityBots {
public:
    LiquidityBots(trading::TradingService& trading, market::MarketDataService& market,
                  websocket::WebSocketManager& ws)
        : trading_(trading), market_(market), ws_(ws) {}
    ~LiquidityBots() { stop(); }

    /** Start with the given order interval; returns false if already running. */
    bool start(int intervalMs);
    bool stop();
    bool running() const { return running_.load(); }
    crow::json::wvalue status() const;

private:
    void loop();
    void broadcastStatus() const;

    trading::TradingService& trading_;
    market::MarketDataService& market_;
    websocket::WebSocketManager& ws_;
    std::atomic<bool> running_{false};
    std::atomic<int> intervalMs_{800};
    std::atomic<long long> placed_{0};
    std::atomic<long long> failed_{0};
    std::thread thread_;
    mutable std::mutex lifecycle_;
};

}  // namespace simulation
