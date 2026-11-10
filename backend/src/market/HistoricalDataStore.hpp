/**
 * @file HistoricalDataStore.hpp
 *
 * Loads and validates the one-minute OHLCV datasets produced by the Phase 2
 * ingestion utility. The store is immutable after `load()`: replay code keeps
 * indices into these vectors instead of copying candles around.
 */

#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace market {

/** The source dataset resolution is one minute. */
constexpr long long kOneMinuteMs = 60LL * 1000;

/**
 * @brief One OHLCV candle.
 *
 * `timestampMs` is the bar's opening time in UTC. A candle is only knowable
 * once its closing time (`timestampMs + 60_000`) has been reached.
 */
struct Candle {
    long long timestampMs = 0;
    double open = 0.0;
    double high = 0.0;
    double low = 0.0;
    double close = 0.0;
    double volume = 0.0;

    /** UTC time at which this candle's close becomes available. */
    long long closeTimeMs() const { return timestampMs + kOneMinuteMs; }
};

/** One loaded JSON dataset plus its manifest metadata. */
struct HistoricalDataset {
    std::string instrumentSymbol;  ///< Simulator symbol, e.g. "BTC".
    std::string datasetSymbol;     ///< Provider symbol, e.g. "BTCUSDT".
    std::string path;              ///< JSON file that was loaded.
    std::string sha256;            ///< Expected manifest checksum ("" when not declared).
    long long fromMs = 0;          ///< First candle opening time.
    long long toMs = 0;            ///< Last candle opening time.
    std::vector<Candle> candles;   ///< Ascending by timestamp, duplicates removed.
};

/**
 * @brief Immutable in-memory store for the historical datasets.
 *
 * Loading reads `manifest.json` when present to map a simulator instrument to
 * its provider dataset symbol and SHA-256 checksum, then parses and validates
 * one JSON file per instrument. Invalid, missing, empty or checksum-mismatched
 * datasets are rejected and reported; they are never treated as market data.
 */
class HistoricalDataStore {
public:
    /** Summary of one load attempt. */
    struct LoadReport {
        std::size_t datasetsLoaded = 0;
        std::size_t rowsLoaded = 0;
        std::size_t duplicatesRemoved = 0;
        std::vector<std::string> warnings;
        std::vector<std::string> errors;
    };

    explicit HistoricalDataStore(std::string directory);

    /**
     * Called once per requested instrument, after its dataset was accepted or
     * rejected, so a long load can report progress instead of blocking silently.
     */
    using ProgressCallback =
        std::function<void(const std::string& symbol, std::size_t done, std::size_t total, bool loaded)>;

    /**
     * Load every requested instrument that has a valid dataset, one file at a
     * time. `instrumentSymbols` comes from `backend/config/instruments.json`.
     */
    LoadReport load(const std::vector<std::string>& instrumentSymbols,
                    const ProgressCallback& onProgress = {});

    /**
     * First timestamp (UTC ms) at which every loaded dataset has at least one
     * closed candle, i.e. the earliest moment that shows data for all symbols.
     * Returns 0 when nothing is loaded.
     */
    long long commonStartMs() const;

    bool hasAny() const { return !datasets_.empty(); }
    bool has(const std::string& symbol) const;
    const HistoricalDataset* dataset(const std::string& symbol) const;
    std::vector<std::string> symbols() const;
    const std::vector<std::string>& errors() const { return errors_; }
    const LoadReport& report() const { return report_; }
    const std::string& directory() const { return directory_; }

    /**
     * Index of the first candle whose opening timestamp is >= `timestampMs`.
     * Returns the dataset size when the timestamp is after the last candle,
     * and 0 when the symbol has no dataset.
     */
    std::size_t lowerBound(const std::string& symbol, long long timestampMs) const;

    /**
     * Return candles in `[fromMs, toMs]` aggregated to `timeframeMs`
     * (one minute when <= 0), oldest first, at most `limit` most recent
     * candles (0 means no limit). Buckets are UTC-aligned.
     */
    std::vector<Candle> query(const std::string& symbol, long long timeframeMs,
                              long long fromMs, long long toMs, std::size_t limit) const;

    /** Parse a supported timeframe name ("1m", "5m", "15m", "30m", "1h", "4h", "1d"). */
    static bool timeframeMs(const std::string& name, long long& result);

    /** Aggregate an ascending minute-candle vector into UTC-aligned buckets. */
    static std::vector<Candle> aggregate(const std::vector<Candle>& candles, long long timeframeMs);

private:
    struct ManifestEntry {
        std::string datasetSymbol;
        std::string instrumentSymbol;
        std::string sha256;
        long long rows = 0;
    };

    bool readManifest(std::map<std::string, ManifestEntry>& byInstrument, std::string& error) const;
    bool loadJson(const std::string& instrumentSymbol, const ManifestEntry& entry,
                  HistoricalDataset& dataset, std::string& error, std::size_t& duplicates) const;

    std::string directory_;
    std::map<std::string, HistoricalDataset> datasets_;
    std::vector<std::string> errors_;
    LoadReport report_;
};

}  // namespace market
