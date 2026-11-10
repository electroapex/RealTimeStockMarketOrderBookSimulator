#pragma once

#include <optional>
#include <string>
#include <vector>

namespace database {

class Database;

struct Notification {
    std::string id;
    int accountId = 1;
    std::string title;
    std::string message;
    std::string category;   // trade | account | watchlist | system
    std::string eventType;
    std::string relatedSymbol;
    std::string relatedTradeId;
    bool isRead = false;
    long long createdAtMs = 0;
};

class NotificationRepository {
public:
    explicit NotificationRepository(Database& db);

    bool save(const Notification& n, std::string& error);
    bool findAll(int accountId, std::vector<Notification>& result, std::size_t limit, std::size_t offset,
                const std::string& category, bool unreadOnly, std::string& error);
    bool countUnread(int accountId, long long& result, std::string& error);
    bool markRead(const std::string& id, int accountId, std::string& error);
    bool markAllRead(int accountId, std::string& error);
    bool remove(const std::string& id, int accountId, std::string& error);
    bool removeAll(int accountId, std::string& error);
    bool existsDuplicate(int accountId, const std::string& eventType, const std::string& relatedTradeId,
                         long long withinMs, std::string& error);
    bool maxIdNumber(long long& result, std::string& error);

private:
    Database& db_;
};

}  // namespace database