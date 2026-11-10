#pragma once

#include "database/connection/Database.hpp"

#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>

namespace trading {

class FxRateService {
public:
    explicit FxRateService(database::Database& db);
    ~FxRateService();

    /** Load cached rates and start a background refresh thread. */
    void start();
    void stop();

    /** Rate to convert `amount` from `from` to `to`. Returns 1.0 when same currency. */
    double rate(const std::string& from, const std::string& to, bool& stale) const;

    /** Force a refresh attempt (used by tests / manual). */
    void refresh();

private:
    void loop();
    void fetch();

    database::Database& db_;
    mutable std::mutex mutex_;
    std::mutex wakeMutex_;
    std::condition_variable wake_;
    std::map<std::string, double> rates_; // key "FROM_TO"
    bool stale_ = true;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

}  // namespace trading