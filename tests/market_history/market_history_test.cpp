// Test suite: market data history (48-hour rolling window, persistence, pruning, bucketing)
// Compile from project root:
//   g++ -std=c++17 -O2 -Ibackend/src -Ibackend/build/_deps/crow-src/include -Ibackend/build/_deps/asio-src/asio/include \
//       tests/market_history/market_history_test.cpp backend/src/market/MarketData.cpp \
//       backend/src/market/HistoricalDataStore.cpp backend/src/market/ReplayEngine.cpp \
//       backend/src/util/Sha256.cpp backend/src/util/TimeUtil.cpp \
//       -pthread -o /tmp/opencode/market_history_test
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
    if (!market::loadInstruments("backend/config/instruments.json", instruments, error)) {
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

    // ============ Test 6: recordTrade updates lastTradePrice only ============
    {
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        market::MarketDataService service(instruments, config);
        const long long t = now;

        const auto before = service.history(sym, service.historyCapacity());
        const double beforePrice = before.empty() ? 0.0 : before.back().price;

        market::Quote q = service.recordTrade(sym, 150.50, t);
        CHECK(q.hasLastTrade, "recordTrade sets hasLastTrade=true");
        CHECK(q.lastTradePrice == 150.50, "recordTrade updates lastTradePrice");
        CHECK(q.price == 0.0, "recordTrade does not invent a reference price");

        auto points = service.history(sym, service.historyCapacity());
        std::cout << "Test 6 - points before=" << before.size() << " after=" << points.size() << "\n";
        CHECK(points.size() == before.size(), "recordTrade does not append to reference history");
        CHECK(points.empty() || points.back().price == beforePrice,
              "recordTrade does not overwrite the latest reference point");
        service.stop();
    }

    // ============ Test 7: last trade time is independent of reference time ============
    {
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        market::MarketDataService service(instruments, config);

        const auto before = service.history(sym, service.historyCapacity());
        const long long tradeTime = now - 3600000LL;  // one hour ago
        market::Quote q = service.recordTrade(sym, 200.0, tradeTime);
        CHECK(q.hasLastTrade && q.lastTradePrice == 200.0, "trade price recorded");
        CHECK(q.lastTradeTimeMs == tradeTime, "trade time recorded independently");
        CHECK(q.price != 200.0, "trade price does not replace the reference price");

        auto points = service.history(sym, service.historyCapacity());
        CHECK(points.size() == before.size(), "stale trade time does not grow reference history");
        service.stop();
    }

    // ============ Test 8: history() respects limit parameter ============
    {
        market::MarketDataService service(instruments, config);
        const auto all = service.history(sym, service.historyCapacity());
        auto points = service.history(sym, 10);
        CHECK(points.size() == 10, "history(limit=10) returns exactly 10 points");
        CHECK(!all.empty() && points.back().timeMs == all.back().timeMs,
              "history limit returns the most recent point");
        CHECK(points.front().timeMs < points.back().timeMs || points.size() == 1,
              "limited history stays oldest-first");
        service.stop();
    }

    // ============ Test 9: historyCapacity returns correct value ============
    {
        market::MarketDataService service(instruments, config);
        std::cout << "Test 9 - historyCapacity=" << service.historyCapacity() << "\n";
        CHECK(service.historyCapacity() == 2940, "historyCapacity = 48*60 + 60 = 2940");
        service.stop();
    }

    // ============ Test 10: repeated trades never create reference history ============
    {
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        market::MarketDataService service(instruments, config);
        const long long now2 = util::nowMs();
        const long long base = now2 - (now2 % minute);

        const size_t before = service.history(sym, service.historyCapacity()).size();
        service.recordTrade(sym, 100.0, base);
        const size_t afterFirst = service.history(sym, service.historyCapacity()).size();
        const market::Quote q = service.recordTrade(sym, 200.0, base + 30000);
        const size_t afterSecond = service.history(sym, service.historyCapacity()).size();

        std::cout << "Test 10 - before=" << before << " afterFirst=" << afterFirst
                  << " afterSecond=" << afterSecond << "\n";
        CHECK(afterFirst == before, "first trade does not add a reference point");
        CHECK(afterSecond == before, "second trade in the same minute does not add a reference point");
        CHECK(q.hasLastTrade && q.lastTradePrice == 200.0, "latest trade price is retained");
        service.stop();
    }

    std::cout << "\n========== " << (failures == 0 ? "ALL TESTS PASSED" : std::to_string(failures) + " FAILURES") << " ==========" << std::endl;
    return failures == 0 ? 0 : 1;
}
