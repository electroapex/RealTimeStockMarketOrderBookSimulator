/**
 * @file TradeRepository.cpp
 *
 * Persists and queries trades in MySQL.
 */

#include "database/repositories/trade/TradeRepository.hpp"

#include "util/TimeUtil.hpp"

#include <cstdio>

namespace database {

namespace {

const char* kColumns =
    "id, symbol, price, quantity, buyer_order_id, seller_order_id, taker_side, seq, "
    "DATE_FORMAT(executed_at, '%Y-%m-%d %H:%i:%s.%f')";

std::string decimal(double value) {
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "%.4f", value);
    return buffer;
}

orderbook::Trade toTrade(const Row& r) {
    orderbook::Trade t;
    t.id = r[0];
    t.symbol = r[1];
    t.price = std::stod(r[2]);
    t.quantity = std::stoi(r[3]);
    t.buyerOrderId = r[4];
    t.sellerOrderId = r[5];
    t.takerSide = r[6];
    t.sequence = std::stoll(r[7]);
    t.executedAtMs = util::fromSqlDateTime(r[8]);
    return t;
}

}  // namespace

bool TradeRepository::insert(const orderbook::Trade& t, std::string& error) {
    std::string sql =
        "INSERT INTO trades (id, symbol, price, quantity, buyer_order_id, seller_order_id, "
        "taker_side, seq, executed_at) VALUES (" +
        db_.quote(t.id) + ", " + db_.quote(t.symbol) + ", " + decimal(t.price) + ", " +
        std::to_string(t.quantity) + ", " + db_.quote(t.buyerOrderId) + ", " +
        db_.quote(t.sellerOrderId) + ", " + db_.quote(t.takerSide) + ", " +
        std::to_string(t.sequence) + ", " + db_.quote(util::toSqlDateTime(t.executedAtMs)) + ")";
    return db_.execute(sql, error);
}

bool TradeRepository::findById(const std::string& id, std::optional<orderbook::Trade>& result,
                               std::string& error) {
    std::vector<Row> rows;
    std::string sql = std::string("SELECT ") + kColumns + " FROM trades WHERE id = " + db_.quote(id);
    if (!db_.query(sql, rows, error)) return false;
    result = rows.empty() ? std::nullopt : std::optional<orderbook::Trade>(toTrade(rows[0]));
    return true;
}

bool TradeRepository::findAll(const std::string& symbol, std::size_t limit,
                              std::vector<orderbook::Trade>& result, std::string& error) {
    std::string sql = std::string("SELECT ") + kColumns + " FROM trades";
    if (!symbol.empty()) sql += " WHERE symbol = " + db_.quote(symbol);
    sql += " ORDER BY seq DESC, id DESC";
    if (limit > 0) sql += " LIMIT " + std::to_string(limit);
    std::vector<Row> rows;
    result.clear();
    if (!db_.query(sql, rows, error)) return false;
    for (const auto& row : rows) result.push_back(toTrade(row));
    return true;
}

bool TradeRepository::maxIdNumber(long long& result, std::string& error) {
    std::vector<Row> rows;
    if (!db_.query("SELECT COALESCE(MAX(CAST(SUBSTRING(id, 5) AS UNSIGNED)), 0) FROM trades", rows, error)) {
        return false;
    }
    result = rows.empty() ? 0 : std::stoll(rows[0][0]);
    return true;
}

bool TradeRepository::statsBySymbol(long long sinceMs, std::vector<TradeStats>& result, std::string& error) {
    std::string where = sinceMs > 0 ? " WHERE executed_at >= " + db_.quote(util::toSqlDateTime(sinceMs)) : "";
    // The correlated sub-select picks the price of the most recent trade per symbol.
    std::string sql =
        "SELECT symbol, COUNT(*), SUM(quantity), SUM(price * quantity), "
        "(SELECT t2.price FROM trades t2 WHERE t2.symbol = t.symbol ORDER BY t2.seq DESC, t2.id DESC LIMIT 1) "
        "FROM trades t" + where + " GROUP BY symbol ORDER BY symbol";
    std::vector<Row> rows;
    result.clear();
    if (!db_.query(sql, rows, error)) return false;
    for (const auto& r : rows) {
        TradeStats s;
        s.symbol = r[0];
        s.tradeCount = std::stoll(r[1]);
        s.volume = std::stoll(r[2]);
        s.notional = std::stod(r[3]);
        s.lastPrice = std::stod(r[4]);
        result.push_back(s);
    }
    return true;
}

}  // namespace database
