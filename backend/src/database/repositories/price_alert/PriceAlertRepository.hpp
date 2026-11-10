#pragma once

#include <string>
#include <vector>

namespace database {

class Database;

struct PriceAlert {
    std::string id;
    int accountId = 1;
    std::string symbol;
    double targetPrice = 0.0;
    std::string direction; // above | below
    bool triggered = false;
    long long createdAtMs = 0;
};

class PriceAlertRepository {
public:
    explicit PriceAlertRepository(Database& db);
    bool save(const PriceAlert& a, std::string& error);
    bool findAll(int accountId, std::vector<PriceAlert>& result, std::string& error);
    bool remove(const std::string& id, int accountId, std::string& error);
    bool updateTriggered(const std::string& id, bool triggered, std::string& error);
    bool maxIdNumber(long long& result, std::string& error);

private:
    Database& db_;
};

}  // namespace database