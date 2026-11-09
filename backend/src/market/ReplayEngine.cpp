/**
 * @file ReplayEngine.cpp
 *
 * Replay state machine, virtual clock and chronological heap merge.
 */

#include "market/ReplayEngine.hpp"

#include "dsa/algorithms/searching/lowerBound.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace market {

namespace {

const std::vector<int> kSupportedSpeeds = {1, 2, 5, 10, 30, 60};

}  // namespace

ReplayEngine::ReplayEngine()
    : heap_([this](const Cursor& a, const Cursor& b) {
          const Candle& left = (*series_[a.series].candles)[a.index];
          const Candle& right = (*series_[b.series].candles)[b.index];
          if (left.closeTimeMs() != right.closeTimeMs()) {
              return left.closeTimeMs() < right.closeTimeMs();
          }
          return series_[a.series].symbol < series_[b.series].symbol;
      }) {}

ReplayEngine::~ReplayEngine() = default;

void ReplayEngine::attach(const HistoricalDataStore& store) {
    std::lock_guard<std::mutex> lock(mutex_);
    store_ = &store;
    series_.clear();
    totalCandles_ = 0;
    startTimeMs_ = 0;
    endTimeMs_ = 0;

    for (const auto& symbol : store.symbols()) {
        const HistoricalDataset* dataset = store.dataset(symbol);
        if (dataset == nullptr || dataset->candles.empty()) continue;
        series_.push_back({symbol, &dataset->candles});
        totalCandles_ += static_cast<long long>(dataset->candles.size());
        const long long firstClose = dataset->candles.front().closeTimeMs();
        const long long lastClose = dataset->candles.back().closeTimeMs();
        if (startTimeMs_ == 0 || firstClose < startTimeMs_) startTimeMs_ = firstClose;
        if (lastClose > endTimeMs_) endTimeMs_ = lastClose;
    }

    cursor_.assign(series_.size(), 0);
    heap_.clear();
    stats_ = ReplayStats{};
    state_ = State::Stopped;
    virtualTimeMs_ = startTimeMs_;
}

void ReplayEngine::setCandleCallback(CandleCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    candleCallback_ = std::move(callback);
}

void ReplayEngine::setEventCallback(EventCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    eventCallback_ = std::move(callback);
}

const char* ReplayEngine::stateName(State state) {
    switch (state) {
        case State::Stopped: return "stopped";
        case State::Playing: return "playing";
        case State::Paused: return "paused";
        case State::Completed: return "completed";
    }
    return "stopped";
}

void ReplayEngine::resetLocked() {
    cursor_.assign(series_.size(), 0);
    heap_.clear();
    stats_ = ReplayStats{};
    state_ = State::Stopped;
    virtualTimeMs_ = startTimeMs_;
}

void ReplayEngine::rebuildHeapLocked() {
    heap_.clear();
    for (std::size_t i = 0; i < series_.size(); ++i) {
        if (cursor_[i] < series_[i].candles->size()) {
            heap_.insert(Cursor{i, cursor_[i]});
            ++stats_.heapInsertions;
        }
    }
}

bool ReplayEngine::allConsumedLocked() const {
    for (std::size_t i = 0; i < series_.size(); ++i) {
        if (cursor_[i] < series_[i].candles->size()) return false;
    }
    return true;
}

void ReplayEngine::emitUntilLocked(long long targetMs,
                                   std::vector<std::pair<std::string, Candle>>& emitted) {
    while (!heap_.empty()) {
        const Cursor next = heap_.peek();
        const Candle& candle = (*series_[next.series].candles)[next.index];
        if (candle.closeTimeMs() > targetMs) break;
        heap_.remove();
        ++stats_.heapRemovals;
        cursor_[next.series] = next.index + 1;
        emitted.emplace_back(series_[next.series].symbol, candle);
        ++stats_.candlesProcessed;
        if (cursor_[next.series] < series_[next.series].candles->size()) {
            heap_.insert(Cursor{next.series, cursor_[next.series]});
            ++stats_.heapInsertions;
        }
    }
}

ReplayStatus ReplayEngine::statusLocked() const {
    ReplayStatus status;
    status.available = !series_.empty();
    status.state = stateName(state_);
    status.speed = speed_;
    status.virtualTimeMs = virtualTimeMs_;
    status.startTimeMs = startTimeMs_;
    status.endTimeMs = endTimeMs_;
    status.positionMs = virtualTimeMs_ > startTimeMs_ ? virtualTimeMs_ - startTimeMs_ : 0;
    status.totalDurationMs = endTimeMs_ > startTimeMs_ ? endTimeMs_ - startTimeMs_ : 0;
    status.totalCandles = totalCandles_;
    status.instruments.reserve(series_.size());
    for (const auto& series : series_) status.instruments.push_back(series.symbol);
    status.stats = stats_;
    status.stats.activeInstruments = static_cast<long long>(series_.size());
    status.stats.heapSize = static_cast<long long>(heap_.size());
    return status;
}

ReplayStatus ReplayEngine::status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return statusLocked();
}

long long ReplayEngine::virtualTimeMs() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return virtualTimeMs_;
}

bool ReplayEngine::available() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return !series_.empty();
}

bool ReplayEngine::latestCandle(const std::string& symbol, Candle& result) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (std::size_t i = 0; i < series_.size(); ++i) {
        if (series_[i].symbol != symbol) continue;
        if (cursor_[i] == 0) return false;
        result = (*series_[i].candles)[cursor_[i] - 1];
        return true;
    }
    return false;
}

bool ReplayEngine::supportedSpeed(int speed) {
    return std::find(kSupportedSpeeds.begin(), kSupportedSpeeds.end(), speed) != kSupportedSpeeds.end();
}

const std::vector<int>& ReplayEngine::supportedSpeeds() { return kSupportedSpeeds; }

ReplayResult ReplayEngine::start() {
    ReplayStatus snapshot;
    std::vector<std::pair<std::string, Candle>> emitted;
    CandleCallback candleCallback;
    bool completed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (series_.empty()) return {false, "no historical data is loaded"};
        if (state_ == State::Playing) return {false, "replay is already playing"};
        if (state_ == State::Paused) return {false, "replay is paused; resume it instead"};
        if (state_ == State::Completed) return {false, "replay has completed; use restart or seek"};

        cursor_.assign(series_.size(), 0);
        heap_.clear();
        stats_ = ReplayStats{};
        virtualTimeMs_ = startTimeMs_;
        state_ = State::Playing;
        rebuildHeapLocked();
        emitUntilLocked(virtualTimeMs_, emitted);
        if (allConsumedLocked() && virtualTimeMs_ >= endTimeMs_) {
            state_ = State::Completed;
            completed = true;
        }
        snapshot = statusLocked();
        candleCallback = candleCallback_;
    }

    if (candleCallback) {
        for (const auto& event : emitted) candleCallback(event.first, event.second);
    }
    fireEvent("replay.started", snapshot);
    if (completed) fireEvent("replay.completed", snapshot);
    return {};
}

ReplayResult ReplayEngine::pause() {
    ReplayStatus snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ != State::Playing) return {false, "replay is not playing"};
        state_ = State::Paused;
        snapshot = statusLocked();
    }
    fireEvent("replay.paused", snapshot);
    return {};
}

ReplayResult ReplayEngine::resume() {
    ReplayStatus snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ != State::Paused) return {false, "replay is not paused"};
        state_ = State::Playing;
        snapshot = statusLocked();
    }
    fireEvent("replay.resumed", snapshot);
    return {};
}

ReplayResult ReplayEngine::stop() {
    ReplayStatus snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == State::Stopped) return {false, "replay is already stopped"};
        resetLocked();
        snapshot = statusLocked();
    }
    fireEvent("replay.stopped", snapshot);
    return {};
}

ReplayResult ReplayEngine::restart() {
    ReplayStatus snapshot;
    std::vector<std::pair<std::string, Candle>> emitted;
    CandleCallback candleCallback;
    bool completed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (series_.empty()) return {false, "no historical data is loaded"};
        cursor_.assign(series_.size(), 0);
        heap_.clear();
        stats_ = ReplayStats{};
        virtualTimeMs_ = startTimeMs_;
        state_ = State::Playing;
        rebuildHeapLocked();
        emitUntilLocked(virtualTimeMs_, emitted);
        if (allConsumedLocked() && virtualTimeMs_ >= endTimeMs_) {
            state_ = State::Completed;
            completed = true;
        }
        snapshot = statusLocked();
        candleCallback = candleCallback_;
    }

    if (candleCallback) {
        for (const auto& event : emitted) candleCallback(event.first, event.second);
    }
    fireEvent("replay.started", snapshot);
    if (completed) fireEvent("replay.completed", snapshot);
    return {};
}

ReplayResult ReplayEngine::setSpeed(int speed) {
    if (!supportedSpeed(speed)) return {false, "unsupported playback speed"};
    ReplayStatus snapshot;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (series_.empty()) return {false, "no historical data is loaded"};
        changed = speed_ != speed;
        speed_ = speed;
        snapshot = statusLocked();
    }
    if (changed) fireEvent("replay.speed_changed", snapshot);
    return {};
}

ReplayResult ReplayEngine::seek(long long timestampMs) {
    ReplayStatus snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (series_.empty()) return {false, "no historical data is loaded"};
        if (timestampMs < startTimeMs_ || timestampMs > endTimeMs_) {
            return {false, "timestampMs is outside the replay range [" + std::to_string(startTimeMs_) +
                               ", " + std::to_string(endTimeMs_) + "]"};
        }

        heap_.clear();
        for (std::size_t i = 0; i < series_.size(); ++i) {
            std::size_t comparisons = 0;
            // First candle whose close is strictly after timestampMs; its index
            // is exactly the number of candles already available at that time.
            const long long count = dsa::lowerBound(
                *series_[i].candles, [](const Candle& candle) { return candle.closeTimeMs(); },
                timestampMs + 1, &comparisons);
            cursor_[i] = static_cast<std::size_t>(count);
            ++stats_.timestampSearches;
            stats_.lowerBoundComparisons += static_cast<long long>(comparisons);
        }
        virtualTimeMs_ = timestampMs;
        if (state_ != State::Playing) state_ = State::Paused;
        rebuildHeapLocked();
        snapshot = statusLocked();
    }
    fireEvent("replay.position_updated", snapshot);
    return {};
}

ReplayResult ReplayEngine::advance(long long virtualDeltaMs) {
    if (virtualDeltaMs < 0) virtualDeltaMs = 0;
    ReplayStatus snapshot;
    std::vector<std::pair<std::string, Candle>> emitted;
    CandleCallback candleCallback;
    bool completed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ != State::Playing) return {};
        const long long remaining = endTimeMs_ > virtualTimeMs_ ? endTimeMs_ - virtualTimeMs_ : 0;
        const long long target = virtualDeltaMs >= remaining ? endTimeMs_ : virtualTimeMs_ + virtualDeltaMs;
        emitUntilLocked(target, emitted);
        virtualTimeMs_ = target;
        if (allConsumedLocked() && virtualTimeMs_ >= endTimeMs_) {
            state_ = State::Completed;
            completed = true;
            snapshot = statusLocked();
        }
        candleCallback = candleCallback_;
    }

    if (candleCallback) {
        for (const auto& event : emitted) candleCallback(event.first, event.second);
    }
    if (completed) fireEvent("replay.completed", snapshot);
    return {};
}

void ReplayEngine::fireEvent(const std::string& type, const ReplayStatus& status) const {
    EventCallback callback;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        callback = eventCallback_;
    }
    if (callback) callback(type, status);
}

}  // namespace market
