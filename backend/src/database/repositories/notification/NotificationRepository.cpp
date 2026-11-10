#include "database/repositories/notification/NotificationRepository.hpp"
#include "database/connection/Database.hpp"
#include "util/TimeUtil.hpp"

#include <cstdio>

namespace database {

namespace {
std::string decimal(double v) { char b[40]; std::snprintf(b, sizeof(b), "%.4f", v); return b; }
}

NotificationRepository::NotificationRepository(Database& db) : db_(db) {}

bool NotificationRepository::save(const Notification& n, std::string& error) {
    std::string sql =
        "INSERT INTO notifications (id, account_id, title, message, category, event_type, "
        "related_symbol, related_trade_id, is_read, created_at) VALUES (" +
        db_.quote(n.id) + ", " + std::to_string(n.accountId) + ", " + db_.quote(n.title) + ", " +
        db_.quote(n.message) + ", " + db_.quote(n.category) + ", " + db_.quote(n.eventType) + ", " +
        (n.relatedSymbol.empty() ? "NULL" : db_.quote(n.relatedSymbol)) + ", " +
        (n.relatedTradeId.empty() ? "NULL" : db_.quote(n.relatedTradeId)) + ", " +
        (n.isRead ? "1" : "0") + ", " + db_.quote(util::toSqlDateTime(n.createdAtMs)) + ")";
    return db_.execute(sql, error);
}

bool NotificationRepository::findAll(int accountId, std::vector<Notification>& result, std::size_t limit,
                                     std::size_t offset, const std::string& category, bool unreadOnly,
                                     std::string& error) {
    std::string sql = "SELECT id, account_id, title, message, category, event_type, "
                      "COALESCE(related_symbol,''), COALESCE(related_trade_id,''), is_read, "
                      "DATE_FORMAT(created_at, '%Y-%m-%d %H:%i:%s.%f') FROM notifications "
                      "WHERE account_id = " + std::to_string(accountId);
    if (!category.empty() && category != "all") sql += " AND category = " + db_.quote(category);
    if (unreadOnly) sql += " AND is_read = 0";
    sql += " ORDER BY created_at DESC, id DESC";
    if (limit > 0) sql += " LIMIT " + std::to_string(limit);
    if (offset > 0) sql += " OFFSET " + std::to_string(offset);
    std::vector<Row> rows;
    result.clear();
    if (!db_.query(sql, rows, error)) return false;
    for (const auto& r : rows) {
        Notification n;
        n.id = r[0];
        n.accountId = std::stoi(r[1]);
        n.title = r[2];
        n.message = r[3];
        n.category = r[4];
        n.eventType = r[5];
        n.relatedSymbol = r[6];
        n.relatedTradeId = r[7];
        n.isRead = r[8] == "1";
        n.createdAtMs = util::fromSqlDateTime(r[9]);
        result.push_back(n);
    }
    return true;
}

bool NotificationRepository::countUnread(int accountId, long long& result, std::string& error) {
    std::vector<Row> rows;
    if (!db_.query("SELECT COUNT(*) FROM notifications WHERE account_id = " + std::to_string(accountId) +
                   " AND is_read = 0", rows, error)) return false;
    result = rows.empty() ? 0 : std::stoll(rows[0][0]);
    return true;
}

bool NotificationRepository::markRead(const std::string& id, int accountId, std::string& error) {
    return db_.execute("UPDATE notifications SET is_read = 1 WHERE id = " + db_.quote(id) +
                       " AND account_id = " + std::to_string(accountId), error);
}

bool NotificationRepository::markAllRead(int accountId, std::string& error) {
    return db_.execute("UPDATE notifications SET is_read = 1 WHERE account_id = " + std::to_string(accountId) +
                       " AND is_read = 0", error);
}

bool NotificationRepository::remove(const std::string& id, int accountId, std::string& error) {
    return db_.execute("DELETE FROM notifications WHERE id = " + db_.quote(id) +
                       " AND account_id = " + std::to_string(accountId), error);
}

bool NotificationRepository::removeAll(int accountId, std::string& error) {
    return db_.execute("DELETE FROM notifications WHERE account_id = " + std::to_string(accountId), error);
}

bool NotificationRepository::existsDuplicate(int accountId, const std::string& eventType,
                                            const std::string& relatedTradeId, long long withinMs,
                                            std::string& error) {
    std::vector<Row> rows;
    std::string sql = "SELECT 1 FROM notifications WHERE account_id = " + std::to_string(accountId) +
                      " AND event_type = " + db_.quote(eventType);
    if (!relatedTradeId.empty()) sql += " AND related_trade_id = " + db_.quote(relatedTradeId);
    if (withinMs > 0) sql += " AND created_at >= " + db_.quote(util::toSqlDateTime(util::nowMs() - withinMs));
    sql += " LIMIT 1";
    if (!db_.query(sql, rows, error)) return false;
    return !rows.empty();
}

bool NotificationRepository::maxIdNumber(long long& result, std::string& error) {
    std::vector<Row> rows;
    if (!db_.query("SELECT COALESCE(MAX(CAST(SUBSTRING(id, 5) AS UNSIGNED)), 0) FROM notifications", rows, error))
        return false;
    result = rows.empty() ? 0 : std::stoll(rows[0][0]);
    return true;
}

}  // namespace database