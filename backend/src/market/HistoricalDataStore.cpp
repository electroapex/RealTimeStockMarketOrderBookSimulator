/**
 * @file HistoricalDataStore.cpp
 *
 * CSV/manifest loading, validation, index lookup and timeframe aggregation.
 */

#include "market/HistoricalDataStore.hpp"

#include "dsa/algorithms/searching/lowerBound.hpp"
#include "util/Sha256.hpp"

#include <crow.h>

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>

namespace market {

namespace {

const char* const kHeader = "timestamp_ms,open,high,low,close,volume";

std::string trim(const std::string& text) {
    std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> parts;
    std::stringstream stream(line);
    std::string part;
    while (std::getline(stream, part, ',')) parts.push_back(trim(part));
    return parts;
}

bool parseLongLong(const std::string& text, long long& value) {
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const long long parsed = std::strtoll(text.c_str(), &end, 10);
    if (errno != 0 || end == text.c_str() || *end != '\0') return false;
    value = parsed;
    return true;
}

bool parseDouble(const std::string& text, double& value) {
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const double parsed = std::strtod(text.c_str(), &end);
    if (errno != 0 || end == text.c_str() || *end != '\0' || !std::isfinite(parsed)) return false;
    value = parsed;
    return true;
}

bool validatePrices(const Candle& candle) {
    if (candle.open <= 0.0 || candle.high <= 0.0 || candle.low <= 0.0 || candle.close <= 0.0) return false;
    if (candle.volume < 0.0) return false;
    if (candle.high < candle.open || candle.high < candle.close || candle.high < candle.low) return false;
    if (candle.low > candle.open || candle.low > candle.close) return false;
    return true;
}

}  // namespace

HistoricalDataStore::HistoricalDataStore(std::string directory) : directory_(std::move(directory)) {}

bool HistoricalDataStore::has(const std::string& symbol) const {
    return datasets_.find(symbol) != datasets_.end();
}

const HistoricalDataset* HistoricalDataStore::dataset(const std::string& symbol) const {
    auto it = datasets_.find(symbol);
    return it == datasets_.end() ? nullptr : &it->second;
}

std::vector<std::string> HistoricalDataStore::symbols() const {
    std::vector<std::string> result;
    result.reserve(datasets_.size());
    for (const auto& entry : datasets_) result.push_back(entry.first);
    return result;
}

bool HistoricalDataStore::readManifest(std::map<std::string, ManifestEntry>& byInstrument,
                                       std::string& error) const {
    const std::filesystem::path path = std::filesystem::path(directory_) / "manifest.json";
    std::ifstream file(path);
    if (!file) {
        error = "manifest.json not found";
        return false;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    auto json = crow::json::load(buffer.str());
    if (!json) {
        error = "manifest.json is not valid JSON";
        return false;
    }
    if (!json.has("symbols") || json["symbols"].t() != crow::json::type::Object) {
        error = "manifest.json has no symbols object";
        return false;
    }

    for (const auto& item : json["symbols"]) {
        if (item.t() != crow::json::type::Object) continue;
        if (!item.has("instrumentSymbol") || !item.has("datasetSymbol")) continue;
        const std::string instrument = item["instrumentSymbol"].s();
        if (instrument.empty()) continue;
        ManifestEntry entry;
        entry.instrumentSymbol = instrument;
        entry.datasetSymbol = item["datasetSymbol"].s();
        if (entry.datasetSymbol.empty()) entry.datasetSymbol = std::string(item.key());
        if (item.has("sha256")) entry.sha256 = item["sha256"].s();
        if (item.has("rows")) entry.rows = static_cast<long long>(item["rows"].i());
        byInstrument[instrument] = std::move(entry);
    }
    return true;
}

bool HistoricalDataStore::loadCsv(const std::string& instrumentSymbol, const ManifestEntry& entry,
                                  HistoricalDataset& dataset, std::string& error,
                                  std::size_t& duplicates) const {
    std::ifstream file(dataset.path);
    if (!file) {
        error = "cannot open " + dataset.path;
        return false;
    }

    std::string line;
    if (!std::getline(file, line)) {
        error = "empty CSV: " + dataset.path;
        return false;
    }
    if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB && static_cast<unsigned char>(line[2]) == 0xBF) {
        line.erase(0, 3);  // tolerate a UTF-8 BOM, but still require the exact header
    }
    if (trim(line) != kHeader) {
        error = "invalid CSV header in " + dataset.path + " (expected \"" + kHeader + "\")";
        return false;
    }

    std::vector<Candle> candles;
    if (entry.rows > 0 && static_cast<unsigned long long>(entry.rows) <
                              static_cast<unsigned long long>(std::numeric_limits<std::size_t>::max())) {
        candles.reserve(static_cast<std::size_t>(entry.rows));
    }

    std::size_t lineNumber = 1;
    while (std::getline(file, line)) {
        ++lineNumber;
        if (trim(line).empty()) continue;
        const auto parts = splitCsv(line);
        if (parts.size() != 6) {
            error = "invalid row in " + dataset.path + " line " + std::to_string(lineNumber) +
                    " (expected 6 fields)";
            return false;
        }
        Candle candle;
        if (!parseLongLong(parts[0], candle.timestampMs) || candle.timestampMs <= 0) {
            error = "invalid timestamp in " + dataset.path + " line " + std::to_string(lineNumber);
            return false;
        }
        if (!parseDouble(parts[1], candle.open) || !parseDouble(parts[2], candle.high) ||
            !parseDouble(parts[3], candle.low) || !parseDouble(parts[4], candle.close) ||
            !parseDouble(parts[5], candle.volume)) {
            error = "invalid numeric value in " + dataset.path + " line " + std::to_string(lineNumber);
            return false;
        }
        if (!validatePrices(candle)) {
            error = "invalid OHLC relationship in " + dataset.path + " line " + std::to_string(lineNumber);
            return false;
        }
        candles.push_back(candle);
    }

    if (candles.empty()) {
        error = "CSV contains no candles: " + dataset.path;
        return false;
    }

    std::stable_sort(candles.begin(), candles.end(), [](const Candle& a, const Candle& b) {
        return a.timestampMs < b.timestampMs;
    });

    dataset.candles.clear();
    dataset.candles.reserve(candles.size());
    for (const auto& candle : candles) {
        if (!dataset.candles.empty() && dataset.candles.back().timestampMs == candle.timestampMs) {
            // Phase 2 promises the newest provider value wins; preserve that
            // policy even if a hand-edited file contains duplicates.
            dataset.candles.back() = candle;
            ++duplicates;
        } else {
            dataset.candles.push_back(candle);
        }
    }

    dataset.instrumentSymbol = instrumentSymbol;
    dataset.fromMs = dataset.candles.front().timestampMs;
    dataset.toMs = dataset.candles.back().timestampMs;
    return true;
}

HistoricalDataStore::LoadReport HistoricalDataStore::load(const std::vector<std::string>& instrumentSymbols) {
    datasets_.clear();
    errors_.clear();
    report_ = LoadReport{};

    std::map<std::string, ManifestEntry> manifest;
    std::string manifestError;
    if (!readManifest(manifest, manifestError)) {
        if (manifestError == "manifest.json not found") {
            report_.warnings.push_back("manifest.json not found in " + directory_ +
                                       "; datasets are loaded by filename without checksum verification");
        } else {
            report_.warnings.push_back(manifestError + "; datasets are loaded by filename without checksum verification");
        }
    }

    for (const auto& instrument : instrumentSymbols) {
        ManifestEntry entry;
        auto found = manifest.find(instrument);
        if (found != manifest.end()) {
            entry = found->second;
        } else {
            entry.instrumentSymbol = instrument;
            entry.datasetSymbol = instrument;
        }

        HistoricalDataset dataset;
        dataset.datasetSymbol = entry.datasetSymbol;
        dataset.sha256 = entry.sha256;
        dataset.path = (std::filesystem::path(directory_) / (entry.datasetSymbol + "_1m.csv")).string();

        std::error_code existsError;
        if (!std::filesystem::exists(dataset.path, existsError)) {
            const std::string message = "no historical dataset for " + instrument + " (expected " + dataset.path + ")";
            errors_.push_back(message);
            report_.errors.push_back(message);
            continue;
        }

        if (!entry.sha256.empty()) {
            std::string actual = util::sha256FileHex(dataset.path);
            std::string expected = entry.sha256;
            std::transform(expected.begin(), expected.end(), expected.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            std::transform(actual.begin(), actual.end(), actual.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (actual.empty() || actual != expected) {
                const std::string message = "checksum mismatch for " + instrument + " (" + dataset.path +
                                            "): expected " + entry.sha256 + ", got " +
                                            (actual.empty() ? std::string("<unreadable>") : actual);
                errors_.push_back(message);
                report_.errors.push_back(message);
                continue;
            }
        }

        std::size_t duplicates = 0;
        std::string error;
        if (!loadCsv(instrument, entry, dataset, error, duplicates)) {
            errors_.push_back(error);
            report_.errors.push_back(error);
            continue;
        }

        report_.rowsLoaded += dataset.candles.size();
        report_.duplicatesRemoved += duplicates;
        ++report_.datasetsLoaded;
        datasets_[instrument] = std::move(dataset);
    }

    return report_;
}

std::size_t HistoricalDataStore::lowerBound(const std::string& symbol, long long timestampMs) const {
    const HistoricalDataset* data = dataset(symbol);
    if (data == nullptr) return 0;
    return static_cast<std::size_t>(dsa::lowerBound(
        data->candles, [](const Candle& candle) { return candle.timestampMs; }, timestampMs));
}

bool HistoricalDataStore::timeframeMs(const std::string& name, long long& result) {
    static const std::map<std::string, long long> kTimeframes = {
        {"1m", kOneMinuteMs},       {"5m", 5 * kOneMinuteMs},   {"15m", 15 * kOneMinuteMs},
        {"30m", 30 * kOneMinuteMs}, {"1h", 60 * kOneMinuteMs},  {"4h", 240 * kOneMinuteMs},
        {"1d", 1440 * kOneMinuteMs}};
    auto it = kTimeframes.find(name);
    if (it == kTimeframes.end()) return false;
    result = it->second;
    return true;
}

std::vector<Candle> HistoricalDataStore::aggregate(const std::vector<Candle>& candles, long long timeframeMs) {
    const long long width = timeframeMs > 0 ? timeframeMs : kOneMinuteMs;
    std::vector<Candle> result;
    Candle current;
    bool haveCurrent = false;
    long long currentBucket = 0;

    for (const auto& candle : candles) {
        const long long bucket = (candle.timestampMs / width) * width;
        if (!haveCurrent || bucket != currentBucket) {
            if (haveCurrent) result.push_back(current);
            current = candle;
            current.timestampMs = bucket;
            currentBucket = bucket;
            haveCurrent = true;
        } else {
            current.high = std::max(current.high, candle.high);
            current.low = std::min(current.low, candle.low);
            current.close = candle.close;
            current.volume += candle.volume;
        }
    }
    if (haveCurrent) result.push_back(current);
    return result;
}

std::vector<Candle> HistoricalDataStore::query(const std::string& symbol, long long timeframeMs,
                                               long long fromMs, long long toMs,
                                               std::size_t limit) const {
    const HistoricalDataset* data = dataset(symbol);
    if (data == nullptr || data->candles.empty()) return {};

    const long long width = timeframeMs > 0 ? timeframeMs : kOneMinuteMs;
    long long startMs = fromMs > 0 ? fromMs : 0;
    // Align the start down to a bucket boundary so the first aggregated candle
    // is a complete bucket rather than a partial one.
    if (startMs > 0) startMs = (startMs / width) * width;

    const std::size_t first = static_cast<std::size_t>(dsa::lowerBound(
        data->candles, [](const Candle& candle) { return candle.timestampMs; }, startMs));
    const std::size_t last = toMs > 0
        ? static_cast<std::size_t>(dsa::upperBound(
              data->candles, [](const Candle& candle) { return candle.timestampMs; }, toMs))
        : data->candles.size();

    if (first >= last) return {};

    std::deque<Candle> aggregated;
    Candle current;
    bool haveCurrent = false;
    long long currentBucket = 0;

    for (std::size_t i = first; i < last; ++i) {
        const Candle& candle = data->candles[i];
        const long long bucket = (candle.timestampMs / width) * width;
        if (!haveCurrent || bucket != currentBucket) {
            if (haveCurrent) {
                aggregated.push_back(current);
                if (limit > 0 && aggregated.size() > limit) aggregated.pop_front();
            }
            current = candle;
            current.timestampMs = bucket;
            currentBucket = bucket;
            haveCurrent = true;
        } else {
            current.high = std::max(current.high, candle.high);
            current.low = std::min(current.low, candle.low);
            current.close = candle.close;
            current.volume += candle.volume;
        }
    }
    if (haveCurrent) {
        aggregated.push_back(current);
        if (limit > 0 && aggregated.size() > limit) aggregated.pop_front();
    }

    return std::vector<Candle>(aggregated.begin(), aggregated.end());
}

}  // namespace market
