// Test suite: ReplayEngine + MarketDataService integration (state machine,
// virtual clock, heap merge, seek/lower-bound, no lookahead, statistics,
// reference-vs-last-trade separation, JSON serialization).
//
// Local fixtures only: no network, no server, no real dataset.
//
// Compile from project root:
//   g++ -std=c++17 -O2 -Ibackend/src -Ibackend/build/_deps/crow-src/include \
//       tests/replay_engine/replay_engine_test.cpp \
//       backend/src/market/HistoricalDataStore.cpp backend/src/market/ReplayEngine.cpp \
//       backend/src/market/MarketData.cpp backend/src/util/Sha256.cpp \
//       backend/src/util/TimeUtil.cpp backend/src/serialization/Json.cpp \
//       -pthread -o /tmp/opencode/replay_engine_test

#include "dsa/algorithms/searching/lowerBound.hpp"
#include "market/HistoricalDataStore.hpp"
#include "market/MarketData.hpp"
#include "market/ReplayEngine.hpp"
#include "serialization/Json.hpp"
#include "util/Sha256.hpp"
#include "util/TimeUtil.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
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

namespace {

constexpr long long kBase = 1704067200000LL;  // 2024-01-01T00:00:00Z
constexpr long long kMinute = 60000LL;
const char* kHeader = "timestamp_ms,open,high,low,close,volume\n";

void writeFile(const std::string& path, const std::string& content) {
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << content;
}

std::string row(long long timestamp, double open, double high, double low, double close, double volume) {
    return std::to_string(timestamp) + "," + std::to_string(open) + "," + std::to_string(high) + "," +
           std::to_string(low) + "," + std::to_string(close) + "," + std::to_string(volume) + "\n";
}

std::string json(long long firstOpen, int rows, const std::string& symbol) {
    std::string content = "{\"symbol\":\"" + symbol + "\",\"timeframe\":\"1m\",\"data\":[";
    for (int i = 0; i < rows; ++i) {
        if (i) content += ",";
        const double base = 100.0 + i;
        const long long tsMinutes = (firstOpen + i * kMinute) / 60000LL;
        content += "{\"timestamp\":" + std::to_string(tsMinutes) +
                   ",\"open\":" + std::to_string(base) +
                   ",\"high\":" + std::to_string(base + 2.0) +
                   ",\"low\":" + std::to_string(base - 1.0) +
                   ",\"close\":" + std::to_string(base + 1.0) +
                   ",\"volume\":" + std::to_string(10.0 + i) + "}";
    }
    content += "]}";
    return content;
}

std::string manifestEntry(const std::string& datasetSymbol, const std::string& instrument,
                          const std::string& checksum, long long rows) {
    return "{\"datasetSymbol\":\"" + datasetSymbol + "\",\"instrumentSymbol\":\"" + instrument +
           "\",\"sha256\":\"" + checksum + "\",\"rows\":" + std::to_string(rows) + "}";
}

struct Fixture {
    std::string dir;
    std::string btcCsv;
    std::string ethCsv;
};

Fixture buildFixture(const std::string& root) {
    Fixture fixture;
    fixture.dir = root + "/fixture";
    std::filesystem::remove_all(fixture.dir);
    std::filesystem::create_directories(fixture.dir);

    // BTC opens at base, ETH one minute later; both have five candles.
    fixture.btcCsv = json(kBase, 5, "BTC");
    fixture.ethCsv = json(kBase + kMinute, 5, "ETH");
    writeFile(fixture.dir + "/BTCUSDT_1m.json", fixture.btcCsv);
    writeFile(fixture.dir + "/ETHUSDT_1m.json", fixture.ethCsv);
    writeFile(fixture.dir + "/manifest.json",
              "{\"version\":1,\"symbols\":{\"BTCUSDT\":" +
                  manifestEntry("BTCUSDT", "BTC", util::sha256Hex(fixture.btcCsv), 5) +
                  ",\"ETHUSDT\":" + manifestEntry("ETHUSDT", "ETH", util::sha256Hex(fixture.ethCsv), 5) + "}}");
    return fixture;
}

market::Instrument makeInstrument(const std::string& symbol) {
    market::Instrument instrument;
    instrument.symbol = symbol;
    instrument.name = symbol;
    instrument.sector = "Test";
    instrument.referencePrice = 100.0;
    return instrument;
}

bool nondecreasing(const std::vector<std::pair<std::string, market::Candle>>& emitted) {
    for (std::size_t i = 1; i < emitted.size(); ++i) {
        if (emitted[i - 1].second.closeTimeMs() > emitted[i].second.closeTimeMs()) return false;
        if (emitted[i - 1].second.closeTimeMs() == emitted[i].second.closeTimeMs() &&
            emitted[i - 1].first > emitted[i].first) {
            return false;
        }
    }
    return true;
}

}  // namespace

int main() {
    const std::string root = "/tmp/opencode/replay_engine_test";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);

    // ============ Test 1: lowerBound edge cases ============
    {
        const std::vector<long long> values = {10, 20, 30, 40};
        auto key = [](long long value) { return value; };
        std::size_t comparisons = 0;
        CHECK(dsa::lowerBound(values, key, 0LL, &comparisons) == 0, "lowerBound before the first value");
        CHECK(dsa::lowerBound(values, key, 10LL) == 0, "lowerBound at the first value");
        CHECK(dsa::lowerBound(values, key, 25LL) == 2, "lowerBound between values");
        CHECK(dsa::lowerBound(values, key, 40LL) == 3, "lowerBound at the last value");
        CHECK(dsa::lowerBound(values, key, 41LL) == 4, "lowerBound after the last value");
        CHECK(comparisons > 0, "lowerBound records comparisons");
    }

    // ============ Fixture + replay setup ============
    const Fixture fixture = buildFixture(root);
    market::HistoricalDataStore store(fixture.dir);
    auto loadReport = store.load({"BTC", "ETH", "AAPL"});
    CHECK(loadReport.datasetsLoaded == 2, "fixture loads both valid datasets");
    CHECK(loadReport.errors.size() == 1, "missing AAPL dataset is reported");

    market::ReplayEngine engine;
    engine.attach(store);
    std::vector<std::pair<std::string, market::Candle>> emitted;
    std::vector<std::string> events;
    engine.setCandleCallback([&](const std::string& symbol, const market::Candle& candle) {
        emitted.emplace_back(symbol, candle);
    });
    engine.setEventCallback([&](const std::string& type, const market::ReplayStatus&) {
        events.push_back(type);
    });

    // ============ Test 2: initial state ============
    {
        const auto status = engine.status();
        CHECK(status.available, "replay is available");
        CHECK(status.state == "stopped", "initial state is stopped");
        CHECK(status.speed == 1, "initial speed is 1x");
        CHECK(status.startTimeMs == kBase + kMinute, "start is the first candle close");
        CHECK(status.endTimeMs == kBase + 6 * kMinute, "end is the last candle close");
        CHECK(status.totalCandles == 10, "total candle count is exact");
        CHECK(status.instruments.size() == 2, "two instruments participate");
        CHECK(status.stats.candlesProcessed == 0, "no candles processed before start");
        market::Candle none;
        CHECK(engine.latestCandle("BTC", none) == false, "no candle before start");
    }

    // ============ Test 3: start publishes only closed candles ============
    {
        const auto result = engine.start();
        CHECK(result.ok, "start succeeds");
        CHECK(engine.status().state == "playing", "state becomes playing");
        CHECK(events.size() == 1 && events.back() == "replay.started", "replay.started event fired");
        CHECK(emitted.size() == 1, "start publishes exactly the first closed candle");
        CHECK(emitted.front().first == "BTC", "first candle belongs to BTC");
        CHECK(emitted.front().second.closeTimeMs() == kBase + kMinute, "published at its closing time");
        CHECK(engine.status().stats.candlesProcessed == 1, "candlesProcessed is accurate");
        CHECK(engine.status().stats.heapInsertions == 3, "heap insertions counted (2 seed + 1 reinsert)");
        CHECK(engine.status().stats.heapRemovals == 1, "heap removals counted");

        market::Candle latest;
        CHECK(engine.latestCandle("BTC", latest) && latest.timestampMs == kBase, "BTC latest candle is first");
        CHECK(!engine.latestCandle("ETH", latest), "ETH has no candle before its close");
    }

    // ============ Test 4: advance in chronological order ============
    {
        emitted.clear();
        engine.advance(kMinute);
        CHECK(emitted.size() == 2, "advance publishes both candles closing at the next minute");
        CHECK(emitted.size() == 2 && emitted[0].first == "BTC", "BTC is emitted first on a tie");
        CHECK(emitted.size() == 2 && emitted[1].first == "ETH", "ETH follows on the same timestamp");
        CHECK(emitted.size() == 2 && emitted[0].second.closeTimeMs() == kBase + 2 * kMinute,
              "advance does not publish future candles");
        CHECK(engine.status().virtualTimeMs == kBase + 2 * kMinute, "virtual clock advanced by one minute");
    }

    // ============ Test 5: pause / resume / invalid transitions ============
    {
        CHECK(engine.start().ok == false, "start while playing is rejected");
        CHECK(engine.pause().ok, "pause succeeds");
        CHECK(engine.status().state == "paused", "state becomes paused");
        CHECK(events.back() == "replay.paused", "replay.paused event fired");
        const std::size_t before = emitted.size();
        engine.advance(10 * kMinute);
        CHECK(emitted.size() == before, "paused replay does not advance");
        CHECK(engine.pause().ok == false, "pause while paused is rejected");
        CHECK(engine.resume().ok, "resume succeeds");
        CHECK(engine.status().state == "playing", "state returns to playing");
        CHECK(events.back() == "replay.resumed", "replay.resumed event fired");
        CHECK(engine.resume().ok == false, "resume while playing is rejected");
    }

    // ============ Test 6: stop resets the session ============
    {
        CHECK(engine.stop().ok, "stop succeeds");
        CHECK(engine.status().state == "stopped", "state becomes stopped");
        CHECK(engine.status().virtualTimeMs == kBase + kMinute, "stop resets the virtual clock to start");
        CHECK(engine.status().stats.candlesProcessed == 0, "stop resets session statistics");
        CHECK(events.back() == "replay.stopped", "replay.stopped event fired");
        CHECK(engine.stop().ok == false, "stop while stopped is rejected");
    }

    // ============ Test 7: restart ============
    {
        emitted.clear();
        CHECK(engine.restart().ok, "restart succeeds");
        CHECK(engine.status().state == "playing", "restart returns to playing");
        CHECK(emitted.size() == 1 && emitted.front().first == "BTC", "restart publishes the first candle again");
        CHECK(events.back() == "replay.started", "restart fires replay.started");
    }

    // ============ Test 8: speed validation and changes ============
    {
        CHECK(engine.setSpeed(3).ok == false, "unsupported speed is rejected");
        CHECK(engine.setSpeed(5).ok, "supported speed is accepted");
        CHECK(engine.status().speed == 5, "speed is stored");
        CHECK(events.back() == "replay.speed_changed", "speed change event fired");
        CHECK(engine.setSpeed(60).ok, "60x is accepted");
    }

    // ============ Test 9: seek uses lowerBound and preserves state ============
    {
        const auto before = engine.status().stats;
        CHECK(engine.seek(kBase + 3 * kMinute).ok, "seek inside the dataset succeeds");
        const auto after = engine.status();
        CHECK(after.state == "playing", "seek from playing stays playing");
        CHECK(after.virtualTimeMs == kBase + 3 * kMinute, "seek sets the virtual clock exactly");
        CHECK(after.stats.timestampSearches == before.timestampSearches + 2, "one timestamp search per instrument");
        CHECK(after.stats.lowerBoundComparisons > before.lowerBoundComparisons, "lower-bound comparisons counted");
        CHECK(after.stats.heapSize == 2, "heap holds one cursor per instrument after seek");

        market::Candle latest;
        CHECK(engine.latestCandle("BTC", latest) && latest.timestampMs == kBase + 2 * kMinute,
              "BTC latest candle is the last close <= seek time");
        CHECK(engine.latestCandle("ETH", latest) && latest.timestampMs == kBase + 2 * kMinute,
              "ETH latest candle is the last close <= seek time");
        CHECK(engine.seek(kBase).ok == false, "seek before the dataset is rejected");
        CHECK(engine.seek(kBase + 7 * kMinute).ok == false, "seek after the dataset is rejected");
        CHECK(events.back() == "replay.position_updated", "seek fires replay.position_updated");
    }

    // ============ Test 10: completion and no future lookahead ============
    {
        emitted.clear();
        CHECK(engine.restart().ok, "restart before completion");
        engine.advance(24LL * 60 * 60 * 1000);
        const auto status = engine.status();
        CHECK(status.state == "completed", "advancing past the end completes the replay");
        CHECK(events.back() == "replay.completed", "replay.completed event fired");
        CHECK(emitted.size() == 10, "every candle was published exactly once");
        CHECK(nondecreasing(emitted), "emitted candles are globally chronological");
        CHECK(status.stats.candlesProcessed == 10, "candlesProcessed matches the dataset");
        CHECK(status.stats.heapRemovals == 10, "one heap removal per candle");
        CHECK(status.stats.heapInsertions == 10, "heap insertions match seed + reinserts");
        CHECK(status.stats.heapSize == 0, "heap is empty at completion");
        CHECK(engine.start().ok == false, "start after completion is rejected until restart/seek");
        CHECK(engine.restart().ok, "restart after completion succeeds");
        CHECK(engine.stop().ok, "stop after restart succeeds");
    }

    // ============ Test 11: MarketDataService historical integration ============
    {
        setenv("MARKET_DATA_MODE", "historical", 1);
        setenv("MARKET_HISTORICAL_DIR", fixture.dir.c_str(), 1);
        setenv("MARKET_HISTORY_FILE", (root + "/history.json").c_str(), 1);

        auto config = market::loadMarketConfig();
        std::vector<market::Instrument> instruments = {makeInstrument("BTC"), makeInstrument("ETH"),
                                                       makeInstrument("AAPL")};
        market::MarketDataService service(instruments, config);
        CHECK(service.historicalMode(), "historical mode is active with valid datasets");
        CHECK(service.status().mode == "historical", "status reports historical mode");
        CHECK(service.replayStatus().available, "replay status is available");

        market::Quote aapl;
        CHECK(service.quote("AAPL", aapl) && !aapl.hasData,
              "instrument without a dataset is not silently simulated");

        CHECK(service.startReplay().ok, "service start replay succeeds");
        market::Quote btc;
        CHECK(service.quote("BTC", btc) && btc.hasData, "BTC quote is populated from the first candle");
        CHECK(btc.price == 101.0, "quote.price is the historical candle close");
        CHECK(btc.quoteTimeMs == kBase + kMinute, "quote time is the virtual candle close");

        const auto beforeTrade = btc.price;
        const market::Quote traded = service.recordTrade("BTC", 999.0, util::nowMs());
        CHECK(traded.price == beforeTrade, "executed trade does not overwrite the reference price");
        CHECK(traded.hasLastTrade && traded.lastTradePrice == 999.0, "executed trade updates lastTradePrice");

        const auto history = service.history("BTC", service.historyCapacity());
        CHECK(!history.empty(), "historical reference history is seeded from the CSV");
        CHECK(!history.empty() && history.back().price == 101.0, "history uses candle close prices");

        auto candles = service.historicalCandles("BTC", "1m", 0, 0, 100);
        CHECK(candles.size() == 1, "candle query is clipped to the virtual replay position");

        CHECK(service.seekReplay(kBase + 4 * kMinute).ok, "service seek succeeds");
        market::Quote sought;
        CHECK(service.quote("BTC", sought) && sought.price == 104.0, "seek refreshes the reference quote");
        CHECK(sought.hasLastTrade && sought.lastTradePrice == 999.0, "seek keeps lastTradePrice separate");
        candles = service.historicalCandles("BTC", "1m", 0, 0, 100);
        CHECK(candles.size() == 4, "candle query after seek returns only closed candles");

        const auto fiveMinute = service.historicalCandles("BTC", "5m", kBase, kBase + 4 * kMinute, 100);
        CHECK(fiveMinute.size() == 1, "service aggregates 1m candles to 5m");
        CHECK(!fiveMinute.empty() && fiveMinute.front().open == 100.0 && fiveMinute.front().close == 104.0,
              "aggregated open/close are correct");

        CHECK(service.stopReplay().ok, "service stop succeeds");
        service.stop();
    }

    // ============ Test 12: simulated fallback and mode isolation ============
    {
        const std::string empty = root + "/empty_historical";
        std::filesystem::create_directories(empty);
        setenv("MARKET_DATA_MODE", "auto", 1);
        setenv("MARKET_HISTORICAL_DIR", empty.c_str(), 1);
        setenv("MARKET_HISTORY_FILE", (root + "/sim_history.json").c_str(), 1);

        auto config = market::loadMarketConfig();
        std::vector<market::Instrument> instruments = {makeInstrument("BTC")};
        market::MarketDataService service(instruments, config);
        CHECK(!service.historicalMode(), "auto falls back to simulation with no datasets");
        CHECK(service.status().mode == "simulated", "status reports simulation");
        CHECK(service.status().note.find("simulation") != std::string::npos, "fallback is explained in the note");
        CHECK(service.replayStatus().available == false, "replay is unavailable without historical data");

        const market::Instrument& instrument = service.instruments().front();
        const double first = market::MarketDataService::simulatedPrice(instrument, kBase);
        const double second = market::MarketDataService::simulatedPrice(instrument, kBase);
        CHECK(first == second && first > 0.0, "simulated price is deterministic");

        service.startReplay();
        const market::Quote quote = service.recordTrade("BTC", 999.0, util::nowMs());
        CHECK(quote.hasLastTrade && quote.lastTradePrice == 999.0, "simulated trade records lastTradePrice");
        CHECK(quote.price != 999.0, "simulated trade does not replace the reference price");
        service.stop();
    }

    // ============ Test 13: JSON serialization ============
    {
        engine.restart();
        engine.advance(24LL * 60 * 60 * 1000);
        const auto replayJson = serialization::replayStatusToJson(engine.status()).dump();
        CHECK(replayJson.find("\"state\":\"completed\"") != std::string::npos, "replay JSON contains state");
        CHECK(replayJson.find("\"heapRemovals\"") != std::string::npos, "replay JSON contains heap stats");
        CHECK(replayJson.find("\"lowerBoundComparisons\"") != std::string::npos,
              "replay JSON contains lower-bound stats");
        CHECK(replayJson.find("\"instruments\"") != std::string::npos, "replay JSON contains instruments");

        market::Quote quote;
        quote.symbol = "BTC";
        quote.hasData = true;
        quote.price = 101.0;
        quote.hasLastTrade = true;
        quote.lastTradePrice = 999.0;
        quote.lastTradeTimeMs = kBase + kMinute;
        market::Status status;
        status.mode = "historical";
        const auto quoteJson = serialization::quoteToJson(quote, status).dump();
        CHECK(quoteJson.find("\"price\":101") != std::string::npos, "quote JSON keeps the reference price");
        CHECK(quoteJson.find("\"lastTradePrice\":999") != std::string::npos, "quote JSON adds lastTradePrice");
        CHECK(quoteJson.find("\"source\":\"historical\"") != std::string::npos, "quote JSON reports historical source");

        market::Candle candle;
        candle.timestampMs = kBase;
        candle.open = 100;
        candle.high = 102;
        candle.low = 99;
        candle.close = 101;
        candle.volume = 5;
        const auto candleJson = serialization::candleToJson(candle).dump();
        CHECK(candleJson.find("\"timestampMs\"") != std::string::npos, "candle JSON contains timestampMs");
        CHECK(candleJson.find("\"volume\":5") != std::string::npos, "candle JSON contains volume");
    }

    std::cout << "\n========== " << (failures == 0 ? "ALL TESTS PASSED" : std::to_string(failures) + " FAILURES")
              << " ==========" << std::endl;
    return failures == 0 ? 0 : 1;
}
