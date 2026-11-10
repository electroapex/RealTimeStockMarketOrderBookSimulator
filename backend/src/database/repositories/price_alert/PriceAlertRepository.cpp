#include "database/repositories/price_alert/PriceAlertRepository.hpp"
#include "database/connection/Database.hpp"
#include "util/TimeUtil.hpp"
#include <cstdio>

namespace database {

namespace {
std::string decimal(double v) { char b[40]; std::snprintf(b, sizeof(b), "%.4f", v); return b; }
}

PriceAlertRepository::PriceAlertRepository(Database& db) : db_(db) {}

bool PriceAlertRepository::save(const PriceAlert& a, std::string& error) {
    std::string sql =
        "INSERT INTO price_alerts (id, account_id, symbol, target_price, direction, triggered, created_at) VALUES (" +
        db_.quote(a.id) + ", " + std::to_string(a.accountId) + ", " + db_.quote(a.symbol) + ", " +
        decimal(a.targetPrice) + ", " + db_.quote(a.direction) + ", " + (a.triggered ? "1" : "0") + ", " +
        db_.quote(util::toSqlDateTime(a.createdAtMs)) + ")";
    return db_.execute(sql, error);
}

bool PriceAlertRepository::findAll(int accountId, std::vector<PriceAlert>& result, std::string& error) {
    std::vector<Row> rows;
    std::string sql = "SELECT id, account_id, symbol, target_price, direction, triggered, "
                      "DATE_FORMAT(created_at, '%Y-%m-%d %H:%i:%s.%f') FROM price_alerts WHERE account_id = " +
                      std::to_string(accountId) + " ORDER BY created_at DESC";
    result.clear();
    if (!db_.query(sql, rows, error)) return false;
    for (const auto& r : rows) {
        PriceAlert a;
        a.id = r[0];
        a.accountId = std::stoi(r[1]);
        a.symbol = r[2];
        a.targetPrice = std::stod(r[3]);
        a.direction = r[4];
        a.triggered = r[5] == "1";
        a.createdAtMs = util::fromSqlDateTime(r[6]);
        result.push_back(a);
    }
    return true;
}

bool PriceAlertRepository::remove(const std::string& id, int accountId, std::string& error) {
    return db_.execute("DELETE FROM price_alerts WHERE id = " + db_.quote(id) +
                       " AND account_id = " + std::to_string(accountId), error);
}

bool PriceAlertRepository::updateTriggered(const std::string& id, bool triggered, std::string& error) {
    return db_.execute("UPDATE price_alerts SET triggered = " + std::string(triggered ? "1" : "0") +
                       " WHERE id = " + db_.quote(id), error);
}

bool PriceAlertRepository::maxIdNumber(long long& result, std::string& error) {
    std::vector<Row> rows;
    if (!db_.query("SELECT COALESCE(MAX(CAST(SUBSTRING(id, 5) AS UNSIGNED)), 0) FROM price_alerts", rows, error))
        return false;
    result = rows.empty() ? 0 : std::stoll(rows[0][0]);
    return true;
}

}  // namespace database