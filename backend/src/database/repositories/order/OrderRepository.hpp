/**
 * @file OrderRepository.hpp
 *
 * Persistence of orders in MySQL.
 */

#pragma once

#include "database/connection/Database.hpp"
#include "orderbook/Order.hpp"

#include <optional>
#include <string>
#include <vector>

namespace database {

/**
 * @brief Reads and writes the `orders` table.
 *
 * All timestamps are UTC. `save()` is meant to be called inside
 * `Database::transaction()` together with the trade inserts it belongs to.
 */
class OrderRepository {
public:
    explicit OrderRepository(Database& db) : db_(db) {}

    /** Insert a new order or update the mutable fields of an existing one. */
    bool save(const orderbook::Order& order, std::string& error);

    bool findById(const std::string& id, std::optional<orderbook::Order>& result, std::string& error);

    /** Newest first; `limit` 0 means no limit. */
    bool findAll(std::vector<orderbook::Order>& result, std::size_t limit, std::string& error);

    /** Pending and partially filled orders, oldest first (used for recovery). */
    bool findOpen(std::vector<orderbook::Order>& result, std::string& error);

    /** Fully filled orders, newest first. */
    bool findCompleted(std::vector<orderbook::Order>& result, std::string& error);

    /** Highest numeric suffix among "ORD-<n>" ids (0 when the table is empty). */
    bool maxIdNumber(long long& result, std::string& error);

private:
    bool select(const std::string& where, const std::string& orderBy, std::size_t limit,
                std::vector<orderbook::Order>& result, std::string& error);

    Database& db_;
};

}  // namespace database
