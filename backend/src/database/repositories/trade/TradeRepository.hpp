/**
 * @file TradeRepository.hpp
 *
 * Persistence of executed trades in MySQL.
 */

#pragma once

#include "database/connection/Database.hpp"
#include "orderbook/Order.hpp"

#include <optional>
#include <string>
#include <vector>

namespace database {

/** Per-instrument aggregate of executed trades. */
struct TradeStats {
    std::string symbol;
    long long tradeCount = 0;
    long long volume = 0;
    double notional = 0.0;
    double lastPrice = 0.0;
};

/**
 * @brief Reads and writes the `trades` table.
 *
 * `insert()` deliberately has no "ON DUPLICATE" clause: a repeated trade id
 * is a bug, and the primary key turns it into an error that rolls back the
 * enclosing transaction instead of silently duplicating or overwriting.
 */
class TradeRepository {
public:
    explicit TradeRepository(Database& db) : db_(db) {}

    bool insert(const orderbook::Trade& trade, std::string& error);

    bool findById(const std::string& id, std::optional<orderbook::Trade>& result, std::string& error);

    /** Newest first; empty `symbol` means all instruments, `limit` 0 means no limit. */
    bool findAll(const std::string& symbol, std::size_t limit,
                 std::vector<orderbook::Trade>& result, std::string& error);

    /** Highest numeric suffix among "TRD-<n>" ids (0 when the table is empty). */
    bool maxIdNumber(long long& result, std::string& error);

    /** Aggregates per instrument for trades executed at or after `sinceMs` (0 = all time). */
    bool statsBySymbol(long long sinceMs, std::vector<TradeStats>& result, std::string& error);

private:
    Database& db_;
};

}  // namespace database
