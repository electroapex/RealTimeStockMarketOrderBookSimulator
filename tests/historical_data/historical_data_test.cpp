// Test suite: HistoricalDataStore (JSON/manifest validation, ordering, ranges,
// timeframe aggregation, checksums and lower-bound lookup).
//
// Local fixtures only: no network, no server, no real dataset.
//
// Compile from project root:
//   g++ -std=c++17 -O2 -Ibackend/src -Ibackend/build/_deps/crow-src/include \
//       tests/historical_data/historical_data_test.cpp \
//       backend/src/market/HistoricalDataStore.cpp backend/src/util/Sha256.cpp \
//       -pthread -o /tmp/opencode/historical_data_test

#include "market/HistoricalDataStore.hpp"
#include "util/Sha256.hpp"

#include <algorithm>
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

std::string json(long long start, int rows) {
    std::string content = "{\"symbol\":\"BTC\",\"timeframe\":\"1m\",\"metadata\":{\"source\":\"test\",\"interval\":\"1 minute\"},\"data\":[";
    for (int i = 0; i < rows; ++i) {
        if (i) content += ",";
        const double base = 100.0 + i;
        const long long tsMinutes = (start + i * kMinute) / 60000LL;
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

}  // namespace

int main() {
    const std::string root = "/tmp/opencode/historical_data_test";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);

    // ============ Test 1: valid JSON without a manifest ============
    {
        const std::string dir = root + "/no_manifest";
        writeFile(dir + "/BTC_1m.json", json(kBase, 3));
        market::HistoricalDataStore store(dir);
        auto report = store.load({"BTC"});
        CHECK(report.datasetsLoaded == 1, "loads a valid JSON without a manifest");
        CHECK(report.rowsLoaded == 3, "counts three rows");
        CHECK(!report.warnings.empty(), "missing manifest is reported as a warning");
        const market::HistoricalDataset* data = store.dataset("BTC");
        CHECK(data != nullptr && data->candles.size() == 3, "dataset is available in memory");
        CHECK(data != nullptr && data->candles.front().timestampMs == kBase, "first timestamp preserved");
    }

    // ============ Test 2: manifest mapping + checksum ============
    {
        const std::string dir = root + "/mapped";
        const std::string content = json(kBase, 4);
        writeFile(dir + "/BTCUSDT_1m.json", content);
        writeFile(dir + "/manifest.json",
                  "{\"version\":1,\"symbols\":{\"BTCUSDT\":" +
                      manifestEntry("BTCUSDT", "BTC", util::sha256Hex(content), 4) + "}}");
        market::HistoricalDataStore store(dir);
        auto report = store.load({"BTC"});
        CHECK(report.datasetsLoaded == 1, "manifest maps instrument to dataset symbol");
        const auto* data = store.dataset("BTC");
        CHECK(data != nullptr && data->datasetSymbol == "BTCUSDT", "dataset symbol comes from manifest");
        CHECK(data != nullptr && data->sha256 == util::sha256Hex(content), "checksum stored");
    }

    // ============ Test 3: checksum mismatch is rejected ============
    {
        const std::string dir = root + "/bad_checksum";
        writeFile(dir + "/BTCUSDT_1m.json", json(kBase, 2));
        writeFile(dir + "/manifest.json",
                  "{\"version\":1,\"symbols\":{\"BTCUSDT\":" +
                      manifestEntry("BTCUSDT", "BTC", std::string(64, 'a'), 2) + "}}");
        market::HistoricalDataStore store(dir);
        auto report = store.load({"BTC"});
        CHECK(report.datasetsLoaded == 0, "checksum mismatch rejects the dataset");
        CHECK(!store.has("BTC"), "mismatched dataset is not available");
        CHECK(!report.errors.empty() && report.errors.front().find("checksum mismatch") != std::string::npos,
              "checksum error is reported");
    }

    // ============ Test 4: missing JSON is reported ============
    {
        const std::string dir = root + "/missing";
        std::filesystem::create_directories(dir);
        writeFile(dir + "/manifest.json",
                  "{\"version\":1,\"symbols\":{\"ETHUSDT\":" +
                      manifestEntry("ETHUSDT", "ETH", "", 1) + "}}");
        market::HistoricalDataStore store(dir);
        auto report = store.load({"ETH"});
        CHECK(report.datasetsLoaded == 0, "missing JSON rejects the dataset");
        CHECK(!report.errors.empty() && report.errors.front().find("no historical dataset") != std::string::npos,
              "missing JSON is reported clearly");
    }

    // ============ Test 5: invalid header ============
    {
        const std::string dir = root + "/bad_header";
        writeFile(dir + "/BTC_1m.json", "{not json");
        market::HistoricalDataStore store(dir);
        auto report = store.load({"BTC"});
        CHECK(report.datasetsLoaded == 0, "invalid JSON rejects the dataset");
        CHECK(!report.errors.empty() && report.errors.front().find("invalid JSON") != std::string::npos,
              "invalid JSON is reported");
    }

    // ============ Test 6: invalid numeric value ============
    {
        const std::string dir = root + "/bad_number";
        writeFile(dir + "/BTC_1m.json", "{\"symbol\":\"BTC\",\"timeframe\":\"1m\",\"data\":[{\"timestamp\":" + std::to_string(kBase/60000) + ",\"open\":\"abc\",\"high\":2,\"low\":1,\"close\":1.5,\"volume\":1}]}");
        market::HistoricalDataStore store(dir);
        auto report = store.load({"BTC"});
        CHECK(report.datasetsLoaded == 0, "non-numeric value rejects the dataset");
    }

    // ============ Test 7: invalid OHLC relationship ============
    {
        const std::string dir = root + "/bad_ohlc";
        writeFile(dir + "/BTC_1m.json", "{\"symbol\":\"BTC\",\"timeframe\":\"1m\",\"data\":[{\"timestamp\":" + std::to_string(kBase/60000) + ",\"open\":10,\"high\":9,\"low\":8,\"close\":9.5,\"volume\":1}]}");
        market::HistoricalDataStore store(dir);
        auto report = store.load({"BTC"});
        CHECK(report.datasetsLoaded == 0, "high < open rejects the dataset");
    }

    // ============ Test 8: duplicate timestamps keep the last value ============
    {
        const std::string dir = root + "/duplicates";
        std::string content = "{\"symbol\":\"BTC\",\"timeframe\":\"1m\",\"data\":[";
        content += "{\"timestamp\":" + std::to_string(kBase/60000) + ",\"open\":100,\"high\":102,\"low\":99,\"close\":101,\"volume\":10},";
        content += "{\"timestamp\":" + std::to_string(kBase/60000) + ",\"open\":200,\"high\":202,\"low\":199,\"close\":201,\"volume\":20},";
        content += "{\"timestamp\":" + std::to_string((kBase+kMinute)/60000) + ",\"open\":300,\"high\":302,\"low\":299,\"close\":301,\"volume\":30}";
        content += "]}";
        writeFile(dir + "/BTC_1m.json", content);
        market::HistoricalDataStore store(dir);
        auto report = store.load({"BTC"});
        const auto* data = store.dataset("BTC");
        CHECK(report.duplicatesRemoved == 1, "duplicate timestamp is counted");
        CHECK(data != nullptr && data->candles.size() == 2, "duplicate timestamp is collapsed");
        CHECK(data != nullptr && data->candles.front().open == 200.0, "newest duplicate value wins");
    }

    // ============ Test 9: empty dataset ============
    {
        const std::string dir = root + "/empty";
        writeFile(dir + "/BTC_1m.json", "{\"symbol\":\"BTC\",\"timeframe\":\"1m\",\"data\":[]}");
        market::HistoricalDataStore store(dir);
        auto report = store.load({"BTC"});
        CHECK(report.datasetsLoaded == 0, "empty JSON is rejected");
        CHECK(!report.errors.empty() && report.errors.front().find("no candles") != std::string::npos,
              "empty JSON is reported");
    }

    // ============ Test 10: chronological ordering ============
    {
        const std::string dir = root + "/ordering";
        std::string content = "{\"symbol\":\"BTC\",\"timeframe\":\"1m\",\"data\":[";
        content += "{\"timestamp\":" + std::to_string((kBase+2*kMinute)/60000) + ",\"open\":102,\"high\":104,\"low\":101,\"close\":103,\"volume\":2},";
        content += "{\"timestamp\":" + std::to_string(kBase/60000) + ",\"open\":100,\"high\":102,\"low\":99,\"close\":101,\"volume\":1},";
        content += "{\"timestamp\":" + std::to_string((kBase+kMinute)/60000) + ",\"open\":101,\"high\":103,\"low\":100,\"close\":102,\"volume\":1}";
        content += "]}";
        writeFile(dir + "/BTC_1m.json", content);
        market::HistoricalDataStore store(dir);
        store.load({"BTC"});
        const auto* data = store.dataset("BTC");
        bool ascending = data != nullptr && data->candles.size() == 3;
        if (ascending) {
            for (std::size_t i = 1; i < data->candles.size(); ++i) {
                if (data->candles[i - 1].timestampMs >= data->candles[i].timestampMs) ascending = false;
            }
        }
        CHECK(ascending, "out-of-order rows are sorted ascending");
    }

    // ============ Test 11: SHA-256 known vector ============
    {
        CHECK(util::sha256Hex("abc") ==
                  "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
              "SHA-256 matches the standard abc vector");
    }

    // ============ Test 12: timeframe parsing ============
    {
        long long width = 0;
        CHECK(market::HistoricalDataStore::timeframeMs("1m", width) && width == kMinute, "1m parses");
        CHECK(market::HistoricalDataStore::timeframeMs("5m", width) && width == 5 * kMinute, "5m parses");
        CHECK(market::HistoricalDataStore::timeframeMs("1h", width) && width == 60 * kMinute, "1h parses");
        CHECK(market::HistoricalDataStore::timeframeMs("4h", width) && width == 240 * kMinute, "4h parses");
        CHECK(market::HistoricalDataStore::timeframeMs("1d", width) && width == 1440 * kMinute, "1d parses");
        CHECK(!market::HistoricalDataStore::timeframeMs("7m", width), "unknown timeframe is rejected");
    }

    // ============ Test 13: aggregation OHLCV rules ============
    {
        std::vector<market::Candle> candles;
        for (int i = 0; i < 5; ++i) {
            market::Candle candle;
            candle.timestampMs = kBase + i * kMinute;
            candle.open = 100.0 + i;
            candle.high = 110.0 + i;
            candle.low = 90.0 - i;
            candle.close = 105.0 + i;
            candle.volume = 1.0 + i;
            candles.push_back(candle);
        }
        auto aggregated = market::HistoricalDataStore::aggregate(candles, 5 * kMinute);
        CHECK(aggregated.size() == 1, "five one-minute candles aggregate to one 5m candle");
        CHECK(aggregated[0].timestampMs == kBase, "bucket timestamp is UTC-aligned");
        CHECK(aggregated[0].open == 100.0, "open is the first candle open");
        CHECK(aggregated[0].high == 114.0, "high is the maximum high");
        CHECK(aggregated[0].low == 86.0, "low is the minimum low");
        CHECK(aggregated[0].close == 109.0, "close is the last candle close");
        CHECK(aggregated[0].volume == 15.0, "volume is summed");
    }

    // ============ Test 14: lowerBound and range query ============
    {
        const std::string dir = root + "/query";
        writeFile(dir + "/BTC_1m.json", json(kBase, 10));
        market::HistoricalDataStore store(dir);
        store.load({"BTC"});

        CHECK(store.lowerBound("BTC", kBase) == 0, "lower bound finds the first timestamp");
        CHECK(store.lowerBound("BTC", kBase + 4 * kMinute) == 4, "lower bound finds an exact timestamp");
        CHECK(store.lowerBound("BTC", kBase + 4 * kMinute + 1) == 5, "lower bound finds the next timestamp");
        CHECK(store.lowerBound("BTC", kBase + 10 * kMinute) == 10, "lower bound past the end returns size");
        CHECK(store.lowerBound("NOPE", kBase) == 0, "lower bound of an unknown symbol is zero");

        const auto raw = store.query("BTC", kMinute, kBase + 2 * kMinute, kBase + 7 * kMinute, 0);
        CHECK(raw.size() == 6, "range query returns the requested one-minute candles");
        CHECK(!raw.empty() && raw.front().timestampMs == kBase + 2 * kMinute, "range query starts at from");
        CHECK(!raw.empty() && raw.back().timestampMs == kBase + 7 * kMinute, "range query ends at to");

        const auto limited = store.query("BTC", kMinute, kBase, kBase + 9 * kMinute, 3);
        CHECK(limited.size() == 3, "limit keeps only the most recent candles");
        CHECK(!limited.empty() && limited.back().timestampMs == kBase + 9 * kMinute, "limited range ends at the newest candle");

        const auto five = store.query("BTC", 5 * kMinute, kBase, kBase + 9 * kMinute, 0);
        CHECK(five.size() == 2, "ten one-minute candles produce two 5m candles");
        CHECK(!five.empty() && five.front().timestampMs == kBase, "first 5m bucket is aligned");
        CHECK(five.size() == 2 && five.back().timestampMs == kBase + 5 * kMinute, "second 5m bucket is aligned");
    }

    // ============ Test 15: manifest fallback when JSON is invalid ============
    {
        const std::string dir = root + "/bad_manifest";
        writeFile(dir + "/BTC_1m.json", json(kBase, 2));
        writeFile(dir + "/manifest.json", "{not json");
        market::HistoricalDataStore store(dir);
        auto report = store.load({"BTC"});
        CHECK(report.datasetsLoaded == 1, "invalid manifest falls back to filename loading");
        CHECK(!report.warnings.empty(), "invalid manifest is reported as a warning");
    }

    std::cout << "\n========== " << (failures == 0 ? "ALL TESTS PASSED" : std::to_string(failures) + " FAILURES")
              << " ==========" << std::endl;
    return failures == 0 ? 0 : 1;
}
