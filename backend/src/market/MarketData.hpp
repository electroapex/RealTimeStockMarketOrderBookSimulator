/**
 * @file MarketData.hpp
 *
 * Market-data service: historical replay from local one-minute datasets, or a
 * clearly labelled deterministic simulation when no valid dataset is present.
 */

#pragma once

#include "market/HistoricalDataStore.hpp"
#include "market/ReplayEngine.hpp"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace market {

/** A tradable instrument from backend/config/instruments.csv. */
struct Instrument {
    std::string symbol;
    std::string name;
    std::string sector;
    std::string currency = "USD";  ///< Instrument currency (USD, USDT, EUR, ...).
    double referencePrice = 0.0;  ///< Centre of the simulated curve; simulation mode only.
};

/** Latest quote for one instrument. */
struct Quote {
    std::string symbol;
    bool hasData = false;
    double price = 0.0;  ///< Reference price (historical candle close or simulated price).
    double previousClose = 0.0;
    double open = 0.0;
    double high = 0.0;
    double low = 0.0;
    double change = 0.0;
    double changePercent = 0.0;
    long long quoteTimeMs = 0;  ///< Reference update time (virtual time in historical mode), UTC.
    bool hasLastTrade = false;
    double lastTradePrice = 0.0;  ///< Latest executed order-book trade; never the reference price.
    long long lastTradeTimeMs = 0;
};

/** One observation in a symbol's reference-price history. */
struct QuotePoint {
    long long timeMs = 0;  ///< Observation time, UTC epoch milliseconds.
    double price = 0.0;
};

/** Environment-driven configuration (see README.md). */
struct MarketConfig {
    std::string mode = "auto";  ///< auto | historical | simulated (legacy "live" -> auto)
    std::string historicalDir = "backend/data/historical";
    int pollIntervalMs = 1200;      ///< Simulated mode: all symbols per tick (min 500).
    int replayIntervalMs = 200;     ///< Historical mode: real-time pacing slice (min 50).
    int defaultReplaySpeed = 1;     ///< Must be one of 1, 2, 5, 10, 30, 60.
    int maxCandleResponse = 5000;   ///< Maximum candles returned by one history request.
    long long historyHours = 48;    ///< Rolling retention window for reference-price history.
    std::string historyFile = "backend/data/market_history.json";  ///< Simulated-mode persistence path.
    int historyPersistMs = 60000;   ///< How often a dirty simulated history is written to disk.
};

/** What the data currently is, so the UI can never mislabel it. */
struct Status {
    std::string mode;         ///< "historical" or "simulated"
    std::string provider;     ///< "historical-dataset" or "deterministic-simulation"
    std::string description;  ///< Human-readable label shown in the UI.
    std::string note;         ///< Why a fallback is active, if it was not requested.
    std::string lastError;    ///< Last data error ("" when none).
    long long lastUpdateMs = 0;
    bool stale = false;       ///< Always false for historical; simulated is live by definition.
};

MarketConfig loadMarketConfig();

/** Parse instruments.csv. Lines starting with '#' and the header row are skipped. */
bool loadInstruments(const std::string& path, std::vector<Instrument>& result, std::string& error);

/**
 * @brief Owns the quote table, the historical store and the replay driver.
 *
 * `auto` chooses historical mode when at least one valid dataset loads and
 * deterministic simulation otherwise. The two modes never mix: a symbol with
 * no dataset stays without data in historical mode, and simulated prices are
 * never injected into a historical session.
 *
 * Historical replay is driven from the existing background thread: each tick
 * converts elapsed wall-clock time into virtual time (`elapsed * speed`) and
 * asks `ReplayEngine` to publish candles whose closing time has been reached.
 */
class MarketDataService {
public:
    MarketDataService(std::vector<Instrument> instruments, MarketConfig config);
    ~MarketDataService();

    /** Called (outside any lock) whenever a reference quote changed. */
    void setQuoteCallback(std::function<void(const Quote&, const Status&)> callback);

    /** Forward replay state events (started/paused/...) to the WebSocket layer. */
    void setReplayEventCallback(std::function<void(const std::string&, const ReplayStatus&)> callback);

    void start();
    void stop();

    const std::vector<Instrument>& instruments() const { return instruments_; }

    /** True when `symbol` is in the instrument list (binary search over the sorted symbols). */
    bool hasInstrument(const std::string& symbol) const;
    std::vector<Quote> quotes() const;
    bool quote(const std::string& symbol, Quote& result) const;
    Status status() const;

    /** Recent reference prices for `symbol`, oldest first, at most `limit` points. */
    std::vector<QuotePoint> history(const std::string& symbol, std::size_t limit) const;

    /** Maximum number of one-minute points retained for the configured window. */
    std::size_t historyCapacity() const;

    /**
     * Record an executed trade as the latest traded price. It intentionally
     * does not change the reference `price`, daily high/low or reference-price
     * history; those belong to the market-data source (historical or simulated).
     */
    Quote recordTrade(const std::string& symbol, double price, long long timeMs);

    /** Deterministic simulated price for `symbol` at `timeMs` (exposed for testing). */
    static double simulatedPrice(const Instrument& instrument, long long timeMs);

    // ---- Historical / replay surface -------------------------------------

    bool historicalMode() const { return historical_; }
    const HistoricalDataStore& historicalStore() const { return historicalStore_; }
    std::size_t maxCandleResponse() const { return static_cast<std::size_t>(config_.maxCandleResponse); }

    ReplayStatus replayStatus() const;
    ReplayResult startReplay();
    ReplayResult pauseReplay();
    ReplayResult resumeReplay();
    ReplayResult stopReplay();
    ReplayResult restartReplay();
    ReplayResult setReplaySpeed(int speed);
    ReplayResult seekReplay(long long timestampMs);

    /** Time used by price-event envelopes: virtual in historical mode, wall clock otherwise. */
    long long eventTimestampMs() const;

    /**
     * Historical candles for a symbol, aggregated to `timeframe` and clipped so
     * no candle beyond the current replay position is exposed. Returns empty
     * when historical mode is not active.
     */
    std::vector<Candle> historicalCandles(const std::string& symbol, const std::string& timeframe,
                                          long long fromMs, long long toMs, std::size_t limit) const;

private:
    void run();
    void runHistorical();
    void updateSimulatedQuotes();
    void onReplayCandle(const std::string& symbol, const Candle& candle);
    void syncHistoricalQuotes();
    void publishHistoricalQuotes(bool force);
    void clearPublishMarkers();
    Quote simulatedQuote(const Instrument& instrument, long long nowMs) const;
    void appendHistoryLocked(const std::string& symbol, double price, long long timeMs);
    void loadHistory();
    void persistHistory();
    Status statusLocked() const;

    std::vector<Instrument> instruments_;
    std::vector<std::string> sortedSymbols_;  // ascending, for hasInstrument()
    MarketConfig config_;
    HistoricalDataStore historicalStore_;
    ReplayEngine replay_;
    bool historical_ = false;
    std::string note_;

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::map<std::string, Quote> quotes_;
    std::map<std::string, std::deque<QuotePoint>> history_;
    std::map<std::string, long long> replayDirty_;          // symbol -> newest closed candle time
    std::map<std::string, long long> lastPublishedClose_;   // throttle duplicate price events
    std::string lastError_;
    long long lastUpdateMs_ = 0;
    bool historyDirty_ = false;
    long long lastPersistMs_ = 0;

    std::function<void(const Quote&, const Status&)> callback_;
    std::function<void(const std::string&, const ReplayStatus&)> replayEventCallback_;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

}  // namespace market
