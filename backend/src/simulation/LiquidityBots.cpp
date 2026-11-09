#include "simulation/LiquidityBots.hpp"

#include <chrono>
#include <cmath>

namespace simulation {

bool LiquidityBots::start(int intervalMs) {
    std::lock_guard<std::mutex> lock(lifecycle_);
    if (running_.load()) return false;
    if (thread_.joinable()) thread_.join();
    if (intervalMs < 200) intervalMs = 200;
    if (intervalMs > 10000) intervalMs = 10000;
    intervalMs_ = intervalMs;
    placed_ = 0;
    failed_ = 0;
    running_ = true;
    thread_ = std::thread([this] { loop(); });
    broadcastStatus();
    return true;
}

bool LiquidityBots::stop() {
    std::lock_guard<std::mutex> lock(lifecycle_);
    bool was = running_.exchange(false);
    if (thread_.joinable()) thread_.join();
    if (was) broadcastStatus();
    return was;
}

crow::json::wvalue LiquidityBots::status() const {
    crow::json::wvalue s;
    s["running"] = running_.load();
    s["intervalMs"] = intervalMs_.load();
    s["ordersPlaced"] = placed_.load();
    s["ordersFailed"] = failed_.load();
    s["note"] = "Bots are an opt-in extra flow: they place random orders around the market price. "
                "A baseline two-sided market maker is always on, so market orders can execute "
                "without starting these bots; every automated order is labelled source=bot.";
    return s;
}

void LiquidityBots::broadcastStatus() const { ws_.broadcast("simulation.status", status()); }

void LiquidityBots::loop() {
    std::mt19937 rng(std::random_device{}());
    auto instruments = market_.instruments();
    while (running_.load()) {
        if (!instruments.empty()) {
            const auto& inst = instruments[rng() % instruments.size()];
            market::Quote quote;
            if (market_.quote(inst.symbol, quote) && quote.hasData && quote.price > 0) {
                orderbook::Order order;
                order.symbol = inst.symbol;
                order.side = (rng() % 2) ? "buy" : "sell";
                order.quantity = 1 + static_cast<int>(rng() % 50);
                order.source = "bot";
                bool market = (rng() % 100) < 15;
                order.type = market ? "market" : "limit";
                if (!market) {
                    // Within +-0.6% of the market price, so some orders cross and some rest.
                    double offset = (static_cast<double>(rng() % 1201) - 600.0) / 100000.0;
                    order.price = std::round(quote.price * (1.0 + offset) * 100.0) / 100.0;
                    if (rng() % 10 == 0) order.timeInForce = "IOC";
                }
                matching::MatchResult result;
                std::string error;
                if (trading_.place(order, quote.price, result, error) == matching::Outcome::Ok) ++placed_;
                else ++failed_;
            }
        }
        int waited = 0;
        while (running_.load() && waited < intervalMs_.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            waited += 50;
        }
    }
}

}  // namespace simulation
