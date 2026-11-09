/**
 * @file ReplayEngine.hpp
 *
 * Historical playback controller: state machine, virtual clock and a
 * chronological multi-instrument merge built on the project's own heap.
 */

#pragma once

#include "dsa/data-structures/heap/Heap.hpp"
#include "market/HistoricalDataStore.hpp"

#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace market {

/** Accurate operation counts exposed for the Phase 4 DSA dashboard. */
struct ReplayStats {
    long long candlesProcessed = 0;       ///< Candles published by the merge.
    long long heapInsertions = 0;         ///< `dsa::Heap::insert` calls.
    long long heapRemovals = 0;           ///< `dsa::Heap::remove` calls.
    long long timestampSearches = 0;      ///< `dsa::lowerBound` calls made by seek.
    long long lowerBoundComparisons = 0;  ///< Key comparisons inside those searches.
    long long activeInstruments = 0;      ///< Instruments participating in the replay.
    long long heapSize = 0;               ///< Cursors currently waiting in the heap.
};

/** Snapshot returned by every replay command. */
struct ReplayStatus {
    bool available = false;
    std::string state = "stopped";  ///< stopped | playing | paused | completed
    int speed = 1;
    long long virtualTimeMs = 0;
    long long startTimeMs = 0;
    long long endTimeMs = 0;
    long long positionMs = 0;
    long long totalDurationMs = 0;
    long long totalCandles = 0;
    std::vector<std::string> instruments;
    ReplayStats stats;
};

/** Result of a command; invalid state transitions return `ok=false` and a reason. */
struct ReplayResult {
    bool ok = true;
    std::string error;
};

/**
 * @brief Controls replay of the immutable `HistoricalDataStore`.
 *
 * A candle whose opening time is `T` is published only when the virtual clock
 * reaches its closing time `T + 60_000`. The engine never reads wall-clock time:
 * `MarketDataService` converts elapsed real time into virtual time and calls
 * `advance()`.
 *
 * The multi-instrument merge keeps one cursor per dataset in a min-heap
 * ordered by `(closeTime, symbol)`. Each emitted candle advances exactly that
 * cursor and reinserts its successor, so the full merge is `O(N log k)`.
 */
class ReplayEngine {
public:
    using CandleCallback = std::function<void(const std::string& symbol, const Candle& candle)>;
    using EventCallback = std::function<void(const std::string& type, const ReplayStatus& status)>;

    ReplayEngine();
    ~ReplayEngine();

    ReplayEngine(const ReplayEngine&) = delete;
    ReplayEngine& operator=(const ReplayEngine&) = delete;

    /** Point the engine at an immutable store and rebuild its series metadata. */
    void attach(const HistoricalDataStore& store);

    void setCandleCallback(CandleCallback callback);
    void setEventCallback(EventCallback callback);

    ReplayResult start();
    ReplayResult pause();
    ReplayResult resume();
    ReplayResult stop();
    ReplayResult restart();
    ReplayResult setSpeed(int speed);
    ReplayResult seek(long long timestampMs);

    /** Advance the virtual clock by `virtualDeltaMs` and publish closed candles. */
    ReplayResult advance(long long virtualDeltaMs);

    ReplayStatus status() const;
    long long virtualTimeMs() const;

    /** Latest closed candle for `symbol` (false when the replay has not reached one). */
    bool latestCandle(const std::string& symbol, Candle& result) const;

    bool available() const;

    static bool supportedSpeed(int speed);
    static const std::vector<int>& supportedSpeeds();

private:
    enum class State { Stopped, Playing, Paused, Completed };

    struct Series {
        std::string symbol;
        const std::vector<Candle>* candles = nullptr;
    };

    struct Cursor {
        std::size_t series = 0;
        std::size_t index = 0;
    };

    static const char* stateName(State state);
    void resetLocked();
    void rebuildHeapLocked();
    void emitUntilLocked(long long targetMs, std::vector<std::pair<std::string, Candle>>& emitted);
    bool allConsumedLocked() const;
    ReplayStatus statusLocked() const;
    void fireEvent(const std::string& type, const ReplayStatus& status) const;

    mutable std::mutex mutex_;
    const HistoricalDataStore* store_ = nullptr;
    std::vector<Series> series_;
    std::vector<std::size_t> cursor_;
    dsa::Heap<Cursor> heap_;
    State state_ = State::Stopped;
    int speed_ = 1;
    long long startTimeMs_ = 0;
    long long endTimeMs_ = 0;
    long long virtualTimeMs_ = 0;
    long long totalCandles_ = 0;
    ReplayStats stats_;
    CandleCallback candleCallback_;
    EventCallback eventCallback_;
};

}  // namespace market
