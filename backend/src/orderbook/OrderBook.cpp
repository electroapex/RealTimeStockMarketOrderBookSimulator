/**
 * @file OrderBook.cpp
 *
 * Implementation of the in-memory order book price levels.
 */

#include "orderbook/OrderBook.hpp"

namespace orderbook {

void OrderBook::addQuantity(const std::string& side, double price, int quantity) {
    auto& tree = (side == "buy") ? bids_ : asks_;
    int current = tree.search(price).value_or(0);
    tree.insert(price, current + quantity);
}


 /**
  * Constructor: store the symbol. std::move avoids copying the string.
  */
OrderBook::OrderBook(std::string symbol) : symbol_(std::move(symbol)) {}

 /**
  * Return the symbol this book tracks.
  */
const std::string& OrderBook::symbol() const { return symbol_; }

 /**
  * Add the remaining quantity of a resting order to its price level.
  */
void OrderBook::addResting(const Order& order) {
 /**
  * Calculate how much quantity is still unfilled.
  */
    int remaining = order.quantity - order.filled;

 /**
  * If nothing remains, do nothing.
  */
    if (remaining <= 0) return;

 /**
  * If this is a buy order, update the bid side.
  */
    if (order.side == "buy") {
 /**
  * Find current quantity at this price (default 0 if absent).
  */
        int current = bids_.search(order.price).value_or(0);
 /**
  * Insert updated total quantity.
  */
        bids_.insert(order.price, current + remaining);
    } else {
 /**
  * Otherwise treat as sell and update the ask side.
  */
        int current = asks_.search(order.price).value_or(0);
        asks_.insert(order.price, current + remaining);
    }
}

 /**
  * Remove quantity from a price level.
  */
void OrderBook::removeQuantity(const std::string& side, double price, int quantity) {
 /**
  * Handle buy side.
  */
    if (side == "buy") {
 /**
  * Look up current quantity at this price.
  */
        auto current = bids_.search(price);
 /**
  * If no level exists, nothing to remove.
  */
        if (!current.has_value()) return;

 /**
  * Subtract the removed quantity.
  */
        int next = *current - quantity;

 /**
  * If level is empty or negative, remove it entirely.
  */
        if (next <= 0) {
            bids_.remove(price);
        } else {
 /**
  * Otherwise update the level with the new quantity.
  */
            bids_.insert(price, next);
        }
    } else {
 /**
  * Handle sell side similarly.
  */
        auto current = asks_.search(price);
        if (!current.has_value()) return;
        int next = *current - quantity;
        if (next <= 0) {
            asks_.remove(price);
        } else {
            asks_.insert(price, next);
        }
    }
}

 /**
  * Best bid is the maximum bid price.
  */
std::optional<double> OrderBook::bestBid() const { return bids_.max(); }

 /**
  * Best ask is the minimum ask price.
  */
std::optional<double> OrderBook::bestAsk() const { return asks_.min(); }

 /**
  * All bid levels in ascending price order.
  */
/** Bids are returned best (highest) first so index 0 is always the best bid. */
std::vector<std::pair<double, int>> OrderBook::bidLevels() const {
    auto levels = bids_.inOrder();
    return std::vector<std::pair<double, int>>(levels.rbegin(), levels.rend());
}

 /**
  * All ask levels in ascending price order.
  */
std::vector<std::pair<double, int>> OrderBook::askLevels() const { return asks_.inOrder(); }

 /**
  * Spread = best ask - best bid.
  */
std::optional<double> OrderBook::spread() const {
    auto bb = bestBid();
    auto ba = bestAsk();
 /**
  * If either side missing, spread is undefined.
  */
    if (!bb.has_value() || !ba.has_value()) return std::nullopt;
    return *ba - *bb;
}

 /**
  * Mid price = average of best bid and best ask.
  */
std::optional<double> OrderBook::midPrice() const {
    auto bb = bestBid();
    auto ba = bestAsk();
    if (!bb.has_value() || !ba.has_value()) return std::nullopt;
    return (*bb + *ba) / 2.0;
}

}
