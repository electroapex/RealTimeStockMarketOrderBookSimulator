// Test suite: market data history (48-hour rolling window, persistence, pruning, bucketing)
// Compile from project root:
//   g++ -std=c++17 -O2 -Ibackend/src -Ibackend/build/_deps/crow-src/include -Ibackend/build/_deps/asio-src/asio/include \
//       tests/market_history_test.cpp backend/src/market/MarketData.cpp backend/src/util/HttpClient.cpp backend/src/util/TimeUtil.cpp \
//       -lcurl -pthread -o /tmp/opencode/market_history_test
//
// Run:
//   /tmp/opencode/market_history_test

#include "market/MarketData.hpp"
#include "util/TimeUtil.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        std::cerr << "FAIL: " << msg << " (line " << __LINE__ << ")\n"; \
        ++failures; \
    } else { \
        std::cout << "ok: " << msg << "\n"; \
    } \
} while (0)

int main() {
    const std::string dir = "/tmp/opencode/history_test";
    const std::string file = dir + "/history.json";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    setenv("MARKET_DATA_MODE", "simulated", 1);
    setenv("MARKET_HISTORY_FILE", file.c_str(), 1);
    setenv("MARKET_HISTORY_HOURS", "48", 1);

    std::vector<market::Instrument> instruments;
    std::string error;
    if (!market::loadInstruments("backend/config/instruments.csv", instruments, error)) {
        std::cerr << error << "\n";
        return 1;
    }

    auto config = market::loadMarketConfig();
    const long long now = util::nowMs();  // real current time
    const long long minute = 60000;
    const std::string& sym = instruments.front().symbol;

    // ============ Test 1: Simulated mode prefills 48-hour window ============
    {
        market::MarketDataService service(instruments, config);
        auto points = service.history(sym, service.historyCapacity());
        std::cout << "Test 1 - prefill points=" << points.size()
                  << " capacity=" << service.historyCapacity() << "\n";
        CHECK(points.size() >= 2800, "simulated mode prefills ~2880 points (48h x 60)");
        CHECK(points.size() <= service.historyCapacity(), "prefill does not exceed capacity");
        if (!points.empty()) {
            const long long oldest = points.front().timeMs;
            const long long newest = points.back().timeMs;
            const double hours = (newest - oldest) / 3600000.0;
            std::cout << "Test 1 - window hours=" << hours << "\n";
            CHECK(hours >= 47.0 && hours <= 48.5, "prefill covers ~48-hour window");
        }
        service.stop();
    }

    // ============ Test 2: History persists and reloads ============
    {
        market::MarketDataService service(instruments, config);
        service.stop();  // triggers persistHistory()
        CHECK(std::filesystem::exists(file), "history file written on stop");

        market::MarketDataService service2(instruments, config);
        auto points = service2.history(sym, service2.historyCapacity());
        std::cout << "Test 2 - reloaded points=" << points.size() << "\n";
        CHECK(points.size() >= 2800, "history reloads ~2880 points after restart");
        service2.stop();
    }

    // ============ Test 3: Stale file (wrong mode) is ignored ============
    {
        std::ofstream out(file, std::ios::trunc);
        out << R"({"version":1,"mode":"live","savedAtMs":0,"symbols":{"AAPL":[{"timeMs":1,"price":1.0}]}})";
        out.close();

        market::MarketDataService service(instruments, config);
        auto points = service.history("AAPL", service.historyCapacity());
        std::cout << "Test 3 - wrong-mode file points=" << points.size() << "\n";
        bool hasStale = false;
        for (const auto& p : points) {
            if (p.price == 1.0) hasStale = true;
        }
        CHECK(!hasStale, "file written in 'live' mode is ignored in 'simulated' mode");
        service.stop();
    }

    // ============ Test 4: Age pruning removes points older than 48h ============
    {
        // Write a file with one point at 50h ago (should be pruned) and one at 24h ago (should be kept)
        std::ofstream out(file, std::ios::trunc);
        const long long oldPoint = now - 50LL * 60 * minute;   // 50 hours ago
        const long long recentPoint = now - 24LL * 60 * minute; // 24 hours ago
        out << R"({"version":1,"mode":"simulated","savedAtMs":)" << now
            << R"(,"symbols":{"AAPL":[{"timeMs":)" << oldPoint
            << R"(,"price":100.0},{"timeMs":)" << recentPoint
            << R"(,"price":200.0}]}})";
        out.close();

        market::MarketDataService service(instruments, config);
        auto points = service.history("AAPL", service.historyCapacity());
        std::cout << "Test 4 - after age pruning points=" << points.size() << "\n";
        bool hasOld = false, hasRecent = false;
        for (const auto& p : points) {
            if (p.price == 100.0) hasOld = true;
            if (p.price == 200.0) hasRecent = true;
        }
        CHECK(!hasOld, "point older than 48h is pruned on load");
        CHECK(hasRecent, "point within 48h is kept on load");
        service.stop();
    }

    // ============ Test 5: Capacity pruning ============
    {
        std::ofstream out(file, std::ios::trunc);
        out << R"({"version":1,"mode":"simulated","savedAtMs":)" << now
            << R"(,"symbols":{"AAPL":[)";
        for (size_t i = 0; i < 3100; ++i) {
            long long t = now - static_cast<long long>(3100 - i) * minute;
            out << R"({"timeMs":)" << t << R"(,"price":)" << (100.0 + i * 0.01) << R"(})";
            if (i + 1 < 3100) out << ",";
        }
        out << "]}}}";
        out.close();

        auto cfg2 = market::loadMarketConfig();
        market::MarketDataService service2(instruments, cfg2);
        auto points = service2.history("AAPL", service2.historyCapacity());
        std::cout << "Test 5 - after capacity pruning points=" << points.size()
                  << " capacity=" << service2.historyCapacity() << "\n";
        CHECK(points.size() <= service2.historyCapacity(), "loaded points do not exceed capacity");
        service2.stop();
    }

    // ============ Test 6: recordTrade adds history point ============
    {
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        market::MarketDataService service(instruments, config);
        const long long t = now;

        market::Quote q = service.recordTrade(sym, 150.50, t);
        CHECK(q.price == 150.50, "recordTrade updates quote price");
        CHECK(q.hasData, "recordTrade sets hasData=true");

        auto points = service.history(sym, service.historyCapacity());
        std::cout << "Test 6 - points after recordTrade=" << points.size() << "\n";
        // Simulated mode also pre-fills 2880 points, plus 1 from recordTrade
        CHECK(points.size() >= 2880, "recordTrade adds to pre-filled history");
        CHECK(points.back().price == 150.50, "recordTrade history point is the latest (price=150.50)");
        service.stop();
    }

    // ============ Test 7: Stale provider time still grows history (the bug fix) ============
    {
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        market::MarketDataService service(instruments, config);

        // recordTrade with a stale time (1 hour ago). Before the fix, appendHistoryLocked
        // rejected stale times (bucket < lastBucket). After the fix, it adds a point
        // at lastBucket + 1 minute so history keeps growing.
        const long long staleTime = now - 3600000LL;  // 1 hour ago
        market::Quote q = service.recordTrade(sym, 200.0, staleTime);
        auto points = service.history(sym, service.historyCapacity());
        std::cout << "Test 7 - points after stale-time recordTrade=" << points.size() << "\n";
        if (points.size() >= 2) {
            std::cout << "Test 7 - last price=" << points.back().price
                      << " last timeMs=" << points.back().timeMs << " now=" << now << "\n";
        }
        CHECK(points.size() >= 2881, "stale provider time still grows history (bug fix)");
        CHECK(points.back().price == 200.0, "stale provider time point has correct price");
        CHECK(points.back().timeMs > staleTime, "stale provider time point is not at the stale time");
        service.stop();
    }

    // ============ Test 8: history() respects limit parameter ============
    {
        market::MarketDataService service(instruments, config);
        const long long base = now - 100 * minute;
        for (int i = 0; i < 100; ++i) {
            service.recordTrade(sym, 100.0 + i, base + i * minute);
        }
        auto points = service.history(sym, 10);
        CHECK(points.size() == 10, "history(limit=10) returns exactly 10 points");
        // Should return the most recent 10 points from our 100 trades
        CHECK(points.front().price == 190.0, "history limit returns most recent points (first=190)");
        CHECK(points.back().price == 199.0, "history limit returns most recent points (last=199)");
        service.stop();
    }

    // ============ Test 9: historyCapacity returns correct value ============
    {
        market::MarketDataService service(instruments, config);
        std::cout << "Test 9 - historyCapacity=" << service.historyCapacity() << "\n";
        CHECK(service.historyCapacity() == 2940, "historyCapacity = 48*60 + 60 = 2940");
        service.stop();
    }

    // ============ Test 10: Minute bucketing merges same-minute ticks ============
    {
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        market::MarketDataService service(instruments, config);
        const long long now2 = util::nowMs();
        const long long base = now2 - (now2 % minute);  // start of current minute
        const long long nextMinute = base + minute;     // a fresh future minute bucket

        size_t before = service.history(sym, service.historyCapacity()).size();

        // First tick in a new minute: adds a new point
        service.recordTrade(sym, 100.0, nextMinute);
        size_t afterFirst = service.history(sym, service.historyCapacity()).size();

        // Second tick in the SAME minute: should NOT add another point
        service.recordTrade(sym, 200.0, nextMinute + 30000);
        size_t afterSecond = service.history(sym, service.historyCapacity()).size();

        std::cout << "Test 10 - before=" << before << " afterFirst=" << afterFirst
                  << " afterSecond=" << afterSecond << "\n";
        CHECK(afterFirst == before + 1, "first tick in new minute adds one point");
        CHECK(afterSecond == afterFirst, "second tick in same minute does not add another point (bucketing)");

        auto allPoints = service.history(sym, service.historyCapacity());
        std::cout << "Test 10 - total points=" << allPoints.size() << "\n";
        if (!allPoints.empty()) {
            std::cout << "Test 10 - last timeMs=" << allPoints.back().timeMs
                      << " last price=" << allPoints.back().price
                      << " nextMinute=" << nextMinute << "\n";
        }
        // The point at nextMinute (bucket start) should have been updated to the latest tick time
        // and carry the second trade's price
        bool foundBucket = false;
        for (const auto& p : allPoints) {
            if (p.timeMs >= nextMinute && p.timeMs < nextMinute + minute) {
                foundBucket = true;
                CHECK(p.price == 200.0, "second tick overwrites first in same bucket (price=200)");
            }
        }
        CHECK(foundBucket, "bucket at next minute exists");
        service.stop();
    }

    std::cout << "\n========== " << (failures == 0 ? "ALL TESTS PASSED" : std::to_string(failures) + " FAILURES") << " ==========" << std::endl;
    return failures == 0 ? 0 : 1;
}
