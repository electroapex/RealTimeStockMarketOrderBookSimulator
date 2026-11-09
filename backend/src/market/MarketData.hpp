/**
 * @file MarketData.hpp
 *
 * Market-data service: live quotes from an external provider, or a clearly
 * labelled deterministic simulation when no provider is configured.
 */

#pragma once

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
    double referencePrice = 0.0;  ///< Centre of the simulated curve; unused in live mode.
};

/** Latest quote for one instrument. `hasData` is false until the first quote arrives. */
struct Quote {
    std::string symbol;
    bool hasData = false;
    double price = 0.0;
    double previousClose = 0.0;
    double open = 0.0;
    double high = 0.0;
    double low = 0.0;
    double change = 0.0;
    double changePercent = 0.0;
    long long quoteTimeMs = 0;  ///< When the quote was produced (provider time when available), UTC.
};

/** One observation in a symbol's price history. */
struct QuotePoint {
    long long timeMs = 0;  ///< Observation time, UTC epoch milliseconds.
    double price = 0.0;
};

/** Environment-driven configuration (see .env.example). */
struct MarketConfig {
    std::string mode = "auto";  ///< auto | live | simulated
    std::string apiKey;
    std::string baseUrl = "https://finnhub.io/api/v1";
    int pollIntervalMs = 1200;  ///< Live: one symbol per tick. Simulated: all symbols per tick (min 500).
    long long historyHours = 48;  ///< Rolling retention window for quote history.
    std::string historyFile = "backend/data/market_history.json";  ///< Local persistence path.
    int historyPersistMs = 60000;  ///< How often a dirty history is written to disk.
};

/** What the data currently is, so the UI can never mislabel it. */
struct Status {
    std::string mode;         ///< "live" or "simulated"
    std::string provider;     ///< "finnhub" or "deterministic-simulation"
    std::string description;  ///< Human-readable label shown in the UI.
    std::string note;         ///< Why simulation is active, if it was not requested.
    std::string lastError;    ///< Last provider error ("" when none).
    long long lastUpdateMs = 0;
    bool stale = false;       ///< Live mode only: no successful update recently.
};

MarketConfig loadMarketConfig();

/** Parse instruments.csv. Lines starting with '#' and the header row are skipped. */
bool loadInstruments(const std::string& path, std::vector<Instrument>& result, std::string& error);

/**
 * @brief Owns the quote table and the background update thread.
 *
 * Live mode polls Finnhub's /quote endpoint (one symbol per tick to respect
 * the free-tier rate limit). If a live request fails the last quote is kept
 * and the status is flagged stale; live mode never silently switches to
 * simulated numbers. Simulation mode is a pure function of (symbol, UTC
 * time), so it is deterministic and reproducible across restarts.
 */
class MarketDataService {
public:
    MarketDataService(std::vector<Instrument> instruments, MarketConfig config);
    ~MarketDataService();

    /** Called (outside any lock) whenever a quote changed. */
    void setQuoteCallback(std::function<void(const Quote&, const Status&)> callback);

    void start();
    void stop();

    const std::vector<Instrument>& instruments() const { return instruments_; }

    /** True when `symbol` is in the instrument list (binary search over the sorted symbols). */
    bool hasInstrument(const std::string& symbol) const;
    std::vector<Quote> quotes() const;
    bool quote(const std::string& symbol, Quote& result) const;
    Status status() const;

    /** Recent prices for `symbol`, oldest first, at most `limit` points. */
    std::vector<QuotePoint> history(const std::string& symbol, std::size_t limit) const;

    /** Maximum number of one-minute points retained for the configured window. */
    std::size_t historyCapacity() const;

    /**
     * Record an executed trade as the latest price: updates the quote, appends
     * a history point and returns the updated quote. The caller broadcasts it;
     * this method deliberately does not invoke the quote callback (no recursion).
     */
    Quote recordTrade(const std::string& symbol, double price, long long timeMs);

    /** Deterministic simulated price for `symbol` at `timeMs` (exposed for testing). */
    static double simulatedPrice(const Instrument& instrument, long long timeMs);

private:
    void run();
    void updateSimulated(long long nowMs, std::vector<Quote>& changed);
    bool updateLive(const Instrument& instrument, Quote& result);
    static Quote simulatedQuote(const Instrument& instrument, long long nowMs);
    void appendHistoryLocked(const std::string& symbol, double price, long long timeMs);
    void loadHistory();
    void persistHistory();

    std::vector<Instrument> instruments_;
    std::vector<std::string> sortedSymbols_;  // ascending, for hasInstrument()
    MarketConfig config_;
    bool live_ = false;
    std::string note_;

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::map<std::string, Quote> quotes_;
    std::map<std::string, std::deque<QuotePoint>> history_;
    std::string lastError_;
    long long lastUpdateMs_ = 0;
    long long newestQuoteTimeMs_ = 0;  ///< Newest provider quote time (staleness check).
    bool historyDirty_ = false;
    long long lastPersistMs_ = 0;

    std::function<void(const Quote&, const Status&)> callback_;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

}  // namespace market
