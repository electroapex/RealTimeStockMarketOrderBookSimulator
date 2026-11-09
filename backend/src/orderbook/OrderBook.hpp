/**
 * @file OrderBook.hpp
 *
 * In-memory order book keyed by price levels.
 *
 * @brief Maintains bid/ask price levels for a single symbol using BSTs.
 */

#pragma once

#include "dsa/data-structures/bst/BinarySearchTree.hpp"
#include "orderbook/Order.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace orderbook {

/**
 * @brief Order book for a single instrument.
 *
 * Price levels are stored in binary search trees so that best bid/ask
 * and range queries stay efficient. Each level aggregates the total
 * resting quantity at that price.
 */
class OrderBook {
public:
    /**
     * @brief Construct an empty book for the given symbol.
     * @param symbol Instrument symbol.
     */
    explicit OrderBook(std::string symbol);

    /**
     * @brief Instrument symbol this book tracks.
     */
    const std::string& symbol() const;

    /**
     * @brief Add a resting order's remaining quantity to its price level.
     */
    void addResting(const Order& order);

    /**
     * @brief Remove quantity from a price level, erasing it at zero.
     */
    void removeQuantity(const std::string& side, double price, int quantity);

    /**
     * Add quantity to a price level (inverse of removeQuantity; used to undo a
     * match when persistence fails).
     */
    void addQuantity(const std::string& side, double price, int quantity);

    /**
     * @brief Best (highest) bid price, if any.
     */
    std::optional<double> bestBid() const;

    /**
     * @brief Best (lowest) ask price, if any.
     */
    std::optional<double> bestAsk() const;

    /**
     * @brief Bid levels sorted ascending by price.
     */
    std::vector<std::pair<double, int>> bidLevels() const;

    /**
     * @brief Ask levels sorted ascending by price.
     */
    std::vector<std::pair<double, int>> askLevels() const;

    /**
     * @brief Spread = bestAsk - bestBid, if both exist.
     */
    std::optional<double> spread() const;

    /**
     * @brief Mid price = (bestBid + bestAsk) / 2, if both exist.
     */
    std::optional<double> midPrice() const;

private:
    std::string symbol_;
    dsa::BinarySearchTree<double, int> bids_;
    dsa::BinarySearchTree<double, int> asks_;
};

}
