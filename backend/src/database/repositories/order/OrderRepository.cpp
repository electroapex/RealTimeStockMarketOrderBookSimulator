/**
 * @file OrderRepository.cpp
 *
 * Persists and queries orders in MySQL.
 */

#include "database/repositories/order/OrderRepository.hpp"

#include "util/TimeUtil.hpp"

#include <cstdio>

namespace database {

namespace {

const char* kColumns =
    "id, symbol, side, type, price, quantity, filled, executed_value, status, seq, "
    "DATE_FORMAT(placed_at, '%Y-%m-%d %H:%i:%s.%f'), DATE_FORMAT(updated_at, '%Y-%m-%d %H:%i:%s.%f'), "
    "time_in_force, trigger_price, triggered, source, take_profit, stop_loss";

std::string decimal(double value) {
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "%.4f", value);
    return buffer;
}

orderbook::Order toOrder(const Row& r) {
    orderbook::Order o;
    o.id = r[0];
    o.symbol = r[1];
    o.side = r[2];
    o.type = r[3];
    o.price = std::stod(r[4]);
    o.quantity = std::stoi(r[5]);
    o.filled = std::stoi(r[6]);
    o.executedValue = std::stod(r[7]);
    o.status = r[8];
    o.sequence = std::stoll(r[9]);
    o.placedAtMs = util::fromSqlDateTime(r[10]);
    o.updatedAtMs = util::fromSqlDateTime(r[11]);
    o.timeInForce = r[12];
    o.triggerPrice = std::stod(r[13]);
    o.triggered = r[14] == "1";
    o.source = r[15];
    o.takeProfit = std::stod(r[16]);
    o.stopLoss = std::stod(r[17]);
    return o;
}

}  // namespace

bool OrderRepository::save(const orderbook::Order& o, std::string& error) {
    // symbol/side/type/price/quantity/seq/placed_at/time_in_force/trigger_price/source never
    // change after the first insert, so the upsert only refreshes the execution state
    // (and `triggered`, which flips once when a stop order activates).
    std::string sql =
        "INSERT INTO orders (id, symbol, side, type, price, quantity, filled, executed_value, "
        "status, seq, placed_at, updated_at, time_in_force, trigger_price, triggered, source, take_profit, stop_loss) VALUES (" +
        db_.quote(o.id) + ", " + db_.quote(o.symbol) + ", " + db_.quote(o.side) + ", " +
        db_.quote(o.type) + ", " + decimal(o.price) + ", " + std::to_string(o.quantity) + ", " +
        std::to_string(o.filled) + ", " + decimal(o.executedValue) + ", " + db_.quote(o.status) + ", " +
        std::to_string(o.sequence) + ", " + db_.quote(util::toSqlDateTime(o.placedAtMs)) + ", " +
        db_.quote(util::toSqlDateTime(o.updatedAtMs)) + ", " + db_.quote(o.timeInForce) + ", " +
        decimal(o.triggerPrice) + ", " + (o.triggered ? "1" : "0") + ", " + db_.quote(o.source) + ", " +
        decimal(o.takeProfit) + ", " + decimal(o.stopLoss) + ") "
        "ON DUPLICATE KEY UPDATE filled = VALUES(filled), executed_value = VALUES(executed_value), "
        "status = VALUES(status), updated_at = VALUES(updated_at), triggered = VALUES(triggered), "
        "take_profit = VALUES(take_profit), stop_loss = VALUES(stop_loss)";
    return db_.execute(sql, error);
}

bool OrderRepository::select(const std::string& where, const std::string& orderBy, std::size_t limit,
                             std::vector<orderbook::Order>& result, std::string& error) {
    std::string sql = std::string("SELECT ") + kColumns + " FROM orders";
    if (!where.empty()) sql += " WHERE " + where;
    sql += " ORDER BY " + orderBy;
    if (limit > 0) sql += " LIMIT " + std::to_string(limit);
    std::vector<Row> rows;
    result.clear();
    if (!db_.query(sql, rows, error)) return false;
    for (const auto& row : rows) result.push_back(toOrder(row));
    return true;
}

bool OrderRepository::findById(const std::string& id, std::optional<orderbook::Order>& result,
                               std::string& error) {
    std::vector<orderbook::Order> found;
    if (!select("id = " + db_.quote(id), "seq", 1, found, error)) return false;
    result = found.empty() ? std::nullopt : std::optional<orderbook::Order>(found[0]);
    return true;
}

bool OrderRepository::findAll(std::vector<orderbook::Order>& result, std::size_t limit, std::string& error) {
    return select("", "seq DESC, id DESC", limit, result, error);
}

bool OrderRepository::findOpen(std::vector<orderbook::Order>& result, std::string& error) {
    return select("status IN ('pending','partially_filled')", "seq, id", 0, result, error);
}

bool OrderRepository::findCompleted(std::vector<orderbook::Order>& result, std::string& error) {
    return select("status = 'filled'", "seq DESC, id DESC", 0, result, error);
}

bool OrderRepository::maxIdNumber(long long& result, std::string& error) {
    std::vector<Row> rows;
    if (!db_.query("SELECT COALESCE(MAX(CAST(SUBSTRING(id, 5) AS UNSIGNED)), 0) FROM orders", rows, error)) {
        return false;
    }
    result = rows.empty() ? 0 : std::stoll(rows[0][0]);
    return true;
}

}  // namespace database
