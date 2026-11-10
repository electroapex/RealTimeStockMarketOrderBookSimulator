/**
 * @file Order.hpp
 *
 * Core data structures shared across the order book, matching engine,
 * persistence layer and REST/WebSocket serialisation.
 */

#pragma once

#include <string>

namespace orderbook {

/**
 * @brief A single trading order.
 *
 * `filled` is the executed quantity and `executedValue` is the sum of
 * (execution price x quantity) over all fills, so the average execution
 * price is always `executedValue / filled`.
 *
 * Status lifecycle: pending -> partially_filled -> filled, or cancelled.
 * A stop / stop_limit order waits as `pending` (not in the book) until the
 * market price reaches its trigger price; it then behaves like a market /
 * limit order (`triggered` becomes true).
 * A market order that cannot be fully filled immediately never rests; its
 * unfilled remainder is cancelled (the order keeps its `filled` quantity).
 *
 * Time fields are epoch milliseconds in UTC. `sequence` is the arrival
 * sequence number and is what gives price-time priority; it is
 * deliberately separate from the wall-clock `placedAtMs`.
 */
struct Order {
    std::string id;
    std::string symbol;
    std::string side;
    std::string type;            ///< market, limit, stop (stop-market) or stop_limit
    std::string timeInForce = "GTC";  ///< GTC (rests), IOC (cancel remainder) or FOK (all or nothing)
    double price = 0.0;          ///< limit price (limit, stop_limit); 0 otherwise
    double triggerPrice = 0.0;   ///< stop price (stop, stop_limit); 0 otherwise
    double takeProfit = 0.0;     ///< optional take-profit price for the position; 0 = none
    double stopLoss = 0.0;       ///< optional stop-loss price for the position; 0 = none
    bool triggered = false;      ///< a stop order that has been activated
    std::string source = "user"; ///< "user" or "bot" (liquidity simulation)
    int quantity = 0;
    int filled = 0;
    double executedValue = 0.0;
    std::string status = "pending";
    long long sequence = 0;
    long long placedAtMs = 0;
    long long updatedAtMs = 0;
};

/**
 * @brief An executed trade between one buy order and one sell order.
 *
 * `price` is the resting (maker) order's price. `takerSide` is the side of
 * the incoming order that triggered the execution.
 */
struct Trade {
    std::string id;
    std::string symbol;
    double price = 0.0;
    int quantity = 0;
    std::string buyerOrderId;
    std::string sellerOrderId;
    std::string takerSide;
    long long sequence = 0;
    long long executedAtMs = 0;
};

}  // namespace orderbook
