/**
 * @file MarketData.cpp
 *
 * Historical replay and deterministic-simulation market data.
 */

#include "market/MarketData.hpp"

#include "dsa/algorithms/searching/binarySearch.hpp"
#include "util/TimeUtil.hpp"

#include <crow.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#ifdef STOCKSIM_HISTORICAL_DIR
constexpr const char* kDefaultHistoricalDir = STOCKSIM_HISTORICAL_DIR;
#else
constexpr const char* kDefaultHistoricalDir = "backend/data/historical";
#endif

namespace market {

namespace {

const long long kDayMs = 24LL * 60 * 60 * 1000;

/** One history point per minute keeps a 48-hour window compact. */
const long long kMinuteMs = 60LL * 1000;

/** Extra capacity so a tick at the edge of the window is not immediately pruned. */
const std::size_t kHistoryBufferPoints = 60;

double roundCents(double value) { return std::round(value * 100.0) / 100.0; }

/** FNV-1a hash: a stable per-symbol seed for the simulation phases. */
unsigned int hashSymbol(const std::string& text) {
    unsigned int hash = 2166136261u;
    for (unsigned char c : text) {
        hash ^= c;
        hash *= 16777619u;
    }
    return hash;
}

std::string envOr(const char* name, const std::string& fallback) {
    const char* value = std::getenv(name);
    return (value != nullptr && value[0] != '\0') ? std::string(value) : fallback;
}

std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> parts;
    std::stringstream stream(line);
    std::string part;
    while (std::getline(stream, part, ',')) parts.push_back(part);
    return parts;
}

std::string errorSummary(const std::vector<std::string>& errors) {
    std::string summary;
    const std::size_t shown = std::min<std::size_t>(errors.size(), 3);
    for (std::size_t i = 0; i < shown; ++i) {
        if (!summary.empty()) summary += " ";
        summary += errors[i] + ".";
    }
    if (errors.size() > shown) summary += " (" + std::to_string(errors.size() - shown) + " more)";
    return summary;
}

}  // namespace

MarketConfig loadMarketConfig() {
    MarketConfig config;
    config.mode = lower(envOr("MARKET_DATA_MODE", "auto"));
    config.historicalDir = envOr("MARKET_HISTORICAL_DIR", kDefaultHistoricalDir);
    config.pollIntervalMs = std::atoi(envOr("MARKET_POLL_INTERVAL_MS", "1200").c_str());
    if (config.pollIntervalMs < 500) config.pollIntervalMs = 500;
    config.replayIntervalMs = std::atoi(envOr("REPLAY_INTERVAL_MS", "200").c_str());
    if (config.replayIntervalMs < 50) config.replayIntervalMs = 50;
    if (config.replayIntervalMs > 5000) config.replayIntervalMs = 5000;
    config.defaultReplaySpeed = std::atoi(envOr("REPLAY_DEFAULT_SPEED", "1").c_str());
    if (!ReplayEngine::supportedSpeed(config.defaultReplaySpeed)) config.defaultReplaySpeed = 1;
    config.maxCandleResponse = std::atoi(envOr("MAX_CANDLE_RESPONSE", "5000").c_str());
    if (config.maxCandleResponse < 1) config.maxCandleResponse = 5000;
    if (config.maxCandleResponse > 20000) config.maxCandleResponse = 20000;
    config.historyHours = std::atoll(envOr("MARKET_HISTORY_HOURS", "48").c_str());
    if (config.historyHours < 1) config.historyHours = 1;
    if (config.historyHours > 168) config.historyHours = 168;
    config.historyFile = envOr("MARKET_HISTORY_FILE", config.historyFile);
    config.historyPersistMs = std::atoi(envOr("MARKET_HISTORY_PERSIST_MS", "60000").c_str());
    if (config.historyPersistMs < 5000) config.historyPersistMs = 5000;
    return config;
}

bool loadInstruments(const std::string& path, std::vector<Instrument>& result, std::string& error) {
    std::ifstream file(path);
    if (!file) {
        error = "cannot open instruments file: " + path;
        return false;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    auto json = crow::json::load(buffer.str());
    if (!json) {
        error = "invalid JSON in instruments file: " + path;
        return false;
    }
    if (!json.has("instruments") || json["instruments"].t() != crow::json::type::List) {
        error = "instruments file has no instruments array: " + path;
        return false;
    }
    result.clear();
    for (const auto& item : json["instruments"]) {
        if (item.t() != crow::json::type::Object) {
            error = "invalid instrument entry in: " + path;
            return false;
        }
        if (!item.has("symbol") || !item.has("name") || !item.has("sector") || !item.has("referencePrice")) {
            error = "missing instrument field in: " + path;
            return false;
        }
        Instrument instrument;
        instrument.symbol = item["symbol"].s();
        instrument.name = item["name"].s();
        instrument.sector = item["sector"].s();
        if (item["referencePrice"].t() != crow::json::type::Number) {
            error = "invalid referencePrice in: " + path;
            return false;
        }
        instrument.referencePrice = item["referencePrice"].d();
        if (item.has("currency") && item["currency"].t() == crow::json::type::String) {
            instrument.currency = item["currency"].s();
        }
        if (instrument.symbol.empty()) {
            error = "empty symbol in instruments file: " + path;
            return false;
        }
        result.push_back(instrument);
    }
    if (result.empty()) {
        error = "instruments file is empty: " + path;
        return false;
    }
    return true;
}

MarketDataService::MarketDataService(std::vector<Instrument> instruments, MarketConfig config)
    : instruments_(std::move(instruments)),
      config_(std::move(config)),
      historicalStore_(config_.historicalDir) {
    for (const auto& instrument : instruments_) {
        Quote quote;
        quote.symbol = instrument.symbol;
        quotes_[instrument.symbol] = quote;
        sortedSymbols_.push_back(instrument.symbol);
    }
    std::sort(sortedSymbols_.begin(), sortedSymbols_.end());

    std::string requested = lower(config_.mode);
    if (requested == "live") {
        note_ = "MARKET_DATA_MODE=live is obsolete (Finnhub has been removed); using auto. ";
        requested = "auto";
    }
    if (requested != "auto" && requested != "historical" && requested != "simulated") {
        note_ += "Unknown MARKET_DATA_MODE='" + config_.mode + "'; using auto. ";
        requested = "auto";
    }

    if (requested != "simulated") {
        std::vector<std::string> symbols;
        symbols.reserve(instruments_.size());
        for (const auto& instrument : instruments_) symbols.push_back(instrument.symbol);

        const HistoricalDataStore::LoadReport report = historicalStore_.load(symbols);
        if (historicalStore_.hasAny()) {
            historical_ = true;
            replay_.attach(historicalStore_);
            replay_.setCandleCallback(
                [this](const std::string& symbol, const Candle& candle) { onReplayCandle(symbol, candle); });
            if (!ReplayEngine::supportedSpeed(config_.defaultReplaySpeed)) config_.defaultReplaySpeed = 1;
            replay_.setSpeed(config_.defaultReplaySpeed);
            note_ += "Loaded " + std::to_string(report.datasetsLoaded) + " historical dataset(s) from " +
                     config_.historicalDir + ".";
            if (!report.errors.empty()) {
                note_ += " " + std::to_string(report.errors.size()) +
                         " instrument(s) have no usable dataset and will stay without historical data.";
            }
        } else {
            historical_ = false;
            note_ += requested == "historical"
                         ? "MARKET_DATA_MODE=historical but no valid historical dataset loaded; using deterministic simulation. "
                         : "No valid historical dataset loaded; using deterministic simulation. ";
            note_ += errorSummary(report.errors);
        }
    } else {
        historical_ = false;
        note_ += "MARKET_DATA_MODE=simulated: deterministic simulation only.";
    }

    if (!historical_) {
        // Load the local rolling window first; simulated mode can reconstruct
        // missing minutes because its price is a pure function of time.
        loadHistory();
        const long long now = util::nowMs();
        const long long windowMs = config_.historyHours * 60LL * 60 * 1000;
        const long long cutoff = now - windowMs;
        for (const auto& instrument : instruments_) {
            auto& points = history_[instrument.symbol];
            long long start = points.empty() ? cutoff : points.back().timeMs + kMinuteMs;
            if (start < cutoff) start = cutoff;
            start -= start % kMinuteMs;
            if (!points.empty()) {
                const long long lastBucket = points.back().timeMs - points.back().timeMs % kMinuteMs;
                if (start <= lastBucket) start = lastBucket + kMinuteMs;
            }
            for (long long timeMs = start; timeMs <= now; timeMs += kMinuteMs) {
                points.push_back({timeMs, simulatedPrice(instrument, timeMs)});
            }
            while (!points.empty() && points.front().timeMs < cutoff) points.pop_front();
            while (points.size() > historyCapacity()) points.pop_front();
        }
        historyDirty_ = true;
    }
    lastPersistMs_ = util::nowMs();
}

bool MarketDataService::hasInstrument(const std::string& symbol) const {
    return dsa::binarySearch(sortedSymbols_, [](const std::string& s) { return s; }, symbol) >= 0;
}

MarketDataService::~MarketDataService() { stop(); }

void MarketDataService::setQuoteCallback(std::function<void(const Quote&, const Status&)> callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    callback_ = std::move(callback);
}

void MarketDataService::setReplayEventCallback(
    std::function<void(const std::string&, const ReplayStatus&)> callback) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        replayEventCallback_ = callback;
    }
    replay_.setEventCallback(std::move(callback));
}

void MarketDataService::start() {
    if (running_) return;
    running_ = true;
    thread_ = std::thread(&MarketDataService::run, this);
}

void MarketDataService::stop() {
    running_ = false;
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
    persistHistory();
}

std::vector<Quote> MarketDataService::quotes() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Quote> result;
    for (const auto& instrument : instruments_) result.push_back(quotes_.at(instrument.symbol));
    return result;
}

bool MarketDataService::quote(const std::string& symbol, Quote& result) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = quotes_.find(symbol);
    if (it == quotes_.end()) return false;
    result = it->second;
    return true;
}

std::size_t MarketDataService::historyCapacity() const {
    const long long hours = config_.historyHours > 0 ? config_.historyHours : 48;
    return static_cast<std::size_t>(hours * 60) + kHistoryBufferPoints;
}

std::vector<QuotePoint> MarketDataService::history(const std::string& symbol, std::size_t limit) const {
    const long long referenceNow = historical_ ? replay_.virtualTimeMs() : util::nowMs();
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<QuotePoint> result;
    auto it = history_.find(symbol);
    if (it == history_.end() || limit == 0) return result;
    const auto& points = it->second;
    const long long cutoff = referenceNow - config_.historyHours * 60LL * 60 * 1000;
    auto first = std::lower_bound(points.begin(), points.end(), cutoff,
                                  [](const QuotePoint& point, long long time) {
                                      return point.timeMs < time;
                                  });
    const std::size_t available = static_cast<std::size_t>(points.end() - first);
    const std::size_t start = available > limit ? available - limit : 0;
    result.assign(first + static_cast<std::ptrdiff_t>(start), points.end());
    return result;
}

void MarketDataService::loadHistory() {
    if (historical_ || config_.historyFile.empty()) return;
    std::ifstream file(config_.historyFile);
    if (!file) return;
    std::stringstream buffer;
    buffer << file.rdbuf();
    auto json = crow::json::load(buffer.str());
    if (!json || !json.has("symbols")) return;

    const std::string mode = "simulated";
    if (json.has("mode") && json["mode"].s() != mode) return;

    const long long cutoff = util::nowMs() - config_.historyHours * 60LL * 60 * 1000;
    for (const auto& instrument : instruments_) {
        if (!json["symbols"].has(instrument.symbol)) continue;
        std::vector<QuotePoint> loaded;
        for (const auto& item : json["symbols"][instrument.symbol]) {
            if (!item.has("timeMs") || !item.has("price")) continue;
            const long long timeMs = static_cast<long long>(item["timeMs"].d());
            const double price = item["price"].d();
            if (timeMs < cutoff || price <= 0.0) continue;
            loaded.push_back({timeMs, price});
        }
        std::sort(loaded.begin(), loaded.end(), [](const QuotePoint& a, const QuotePoint& b) {
            return a.timeMs < b.timeMs;
        });
        auto& points = history_[instrument.symbol];
        for (const auto& point : loaded) {
            const long long bucket = point.timeMs - point.timeMs % kMinuteMs;
            if (!points.empty() && points.back().timeMs == bucket) {
                points.back().price = point.price;
            } else if (points.empty() || bucket > points.back().timeMs) {
                points.push_back({bucket, point.price});
            }
        }
        while (points.size() > historyCapacity()) points.pop_front();
    }
    historyDirty_ = false;
}

void MarketDataService::persistHistory() {
    if (historical_ || config_.historyFile.empty()) return;
    std::map<std::string, std::deque<QuotePoint>> snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!historyDirty_) return;  // nothing new to persist
        snapshot = history_;
        historyDirty_ = false;
    }

    crow::json::wvalue root;
    root["version"] = 1;
    root["mode"] = "simulated";  // tag so mixed modes are never loaded
    root["savedAtMs"] = util::nowMs();

    for (const auto& entry : snapshot) {
        crow::json::wvalue::list list;
        for (const auto& point : entry.second) {
            crow::json::wvalue item;
            item["timeMs"] = point.timeMs;
            item["price"] = point.price;
            list.push_back(std::move(item));
        }
        root["symbols"][entry.first] = crow::json::wvalue(std::move(list));
    }

    std::error_code error;
    const std::filesystem::path path(config_.historyFile);
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), error);
    const std::string temp = config_.historyFile + ".tmp";
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    if (!out) return;  // could not open temp file
    out << root.dump();
    out.close();
    if (!out) return;  // write failed
    std::filesystem::rename(temp, path, error);
    if (error) {  // rename failed – clean up and retry next cycle
        std::filesystem::remove(path, error);
        std::filesystem::rename(temp, path, error);
    }
}

void MarketDataService::appendHistoryLocked(const std::string& symbol, double price, long long timeMs) {
    if (price <= 0.0) return;
    if (timeMs <= 0) timeMs = util::nowMs();
    const long long bucket = timeMs - timeMs % kMinuteMs;
    auto& points = history_[symbol];
    if (!points.empty()) {
        const long long lastBucket = points.back().timeMs - points.back().timeMs % kMinuteMs;
        if (bucket < lastBucket) return;  // out-of-order observation: never invent a future point
        if (bucket == lastBucket) {
            if (points.back().price != price) {
                points.back().price = price;
                points.back().timeMs = std::max(points.back().timeMs, timeMs);
                historyDirty_ = true;
            }
            return;
        }
    }
    points.push_back({bucket, price});
    historyDirty_ = true;
    const long long cutoff = timeMs - config_.historyHours * 60LL * 60 * 1000;
    while (!points.empty() && points.front().timeMs < cutoff) points.pop_front();
    while (points.size() > historyCapacity()) points.pop_front();
}

Quote MarketDataService::recordTrade(const std::string& symbol, double price, long long timeMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = quotes_.find(symbol);
    if (it == quotes_.end() || price <= 0.0) return it == quotes_.end() ? Quote{} : it->second;
    Quote& quote = it->second;
    // Deliberately do not touch quote.price, open/high/low/change or the
    // reference-price history: an executed order-book trade is not the
    // market-data reference price.
    quote.hasLastTrade = true;
    quote.lastTradePrice = price;
    quote.lastTradeTimeMs = timeMs > 0 ? timeMs : util::nowMs();
    return quote;
}

Status MarketDataService::statusLocked() const {
    Status status;
    status.lastError = lastError_;
    status.lastUpdateMs = lastUpdateMs_;
    status.note = note_;
    if (historical_) {
        status.mode = "historical";
        status.provider = "historical-dataset";
        status.description = "Historical one-minute replay from local CSV datasets";
        status.stale = false;
    } else {
        status.mode = "simulated";
        status.provider = "deterministic-simulation";
        status.description = "SIMULATED prices - deterministic model, not real exchange data";
        status.stale = false;
    }
    return status;
}

Status MarketDataService::status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return statusLocked();
}

double MarketDataService::simulatedPrice(const Instrument& instrument, long long timeMs) {
    // Sum of sine waves with fixed periods and per-symbol phases: smooth,
    // bounded, and a pure function of (symbol, time).
    static const double kPeriodsSec[] = {7 * 86400.0, 86400.0, 7200.0, 420.0, 45.0};
    static const double kAmplitude[] = {0.030, 0.012, 0.006, 0.0018, 0.0006};
    const double twoPi = 6.283185307179586;
    unsigned int seed = hashSymbol(instrument.symbol);
    double seconds = static_cast<double>(timeMs) / 1000.0;
    double factor = 1.0;
    for (int i = 0; i < 5; ++i) {
        double phase = twoPi * static_cast<double>((seed >> (i * 5)) & 0xFF) / 255.0;
        factor += kAmplitude[i] * std::sin(twoPi * seconds / kPeriodsSec[i] + phase);
    }
    return roundCents(instrument.referencePrice * factor);
}

Quote MarketDataService::simulatedQuote(const Instrument& instrument, long long nowMs) const {
    long long dayStart = nowMs - (nowMs % kDayMs);
    Quote q;
    q.symbol = instrument.symbol;
    q.hasData = true;
    q.price = simulatedPrice(instrument, nowMs);
    q.previousClose = simulatedPrice(instrument, dayStart - 1);
    q.open = simulatedPrice(instrument, dayStart + 5 * 60 * 1000);
    // Day range: sample the curve once a minute from the day's start until now.
    q.high = q.low = q.price;
    for (long long t = dayStart; t < nowMs; t += 60 * 1000) {
        double p = simulatedPrice(instrument, t);
        q.high = std::max(q.high, p);
        q.low = std::min(q.low, p);
    }
    q.change = roundCents(q.price - q.previousClose);
    q.changePercent = q.previousClose != 0.0 ? q.change / q.previousClose * 100.0 : 0.0;
    q.quoteTimeMs = nowMs;
    return q;
}

void MarketDataService::updateSimulatedQuotes() {
    const long long now = util::nowMs();
    std::vector<Quote> changed;
    changed.reserve(instruments_.size());
    for (const auto& instrument : instruments_) changed.push_back(simulatedQuote(instrument, now));

    std::function<void(const Quote&, const Status&)> callback;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& q : changed) {
            quotes_[q.symbol] = q;
            appendHistoryLocked(q.symbol, q.price, now);
        }
        if (!changed.empty()) lastUpdateMs_ = now;
        callback = callback_;
    }
    if (callback) {
        const Status current = status();
        for (const auto& q : changed) callback(q, current);
    }
}

void MarketDataService::run() {
    if (historical_) {
        runHistorical();
        return;
    }
    while (running_) {
        updateSimulatedQuotes();
        const long long now = util::nowMs();
        if (now - lastPersistMs_ >= config_.historyPersistMs) {
            lastPersistMs_ = now;
            persistHistory();
        }
        std::unique_lock<std::mutex> lock(mutex_);
        wake_.wait_for(lock, std::chrono::milliseconds(config_.pollIntervalMs),
                       [this] { return !running_.load(); });
    }
}

void MarketDataService::runHistorical() {
    long long lastRealMs = util::nowMs();
    long long lastPositionMs = lastRealMs;
    while (running_) {
        const long long now = util::nowMs();
        long long elapsed = now - lastRealMs;
        lastRealMs = now;
        if (elapsed < 0) elapsed = 0;
        if (elapsed > 5000) elapsed = 5000;  // avoid a huge jump after a suspended process

        const ReplayStatus before = replay_.status();
        if (before.state == "playing") {
            replay_.advance(elapsed * before.speed);
            publishHistoricalQuotes(false);
            if (now - lastPositionMs >= 500) {
                lastPositionMs = now;
                std::function<void(const std::string&, const ReplayStatus&)> event;
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    event = replayEventCallback_;
                }
                if (event) event("replay.position_updated", replay_.status());
            }
        }

        std::unique_lock<std::mutex> lock(mutex_);
        wake_.wait_for(lock, std::chrono::milliseconds(config_.replayIntervalMs),
                       [this] { return !running_.load(); });
    }
}

void MarketDataService::onReplayCandle(const std::string& symbol, const Candle& candle) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = quotes_.find(symbol);
    if (it == quotes_.end()) return;
    Quote& quote = it->second;
    const long long closeMs = candle.closeTimeMs();
    const bool newDay = quote.hasData && quote.quoteTimeMs > 0 &&
                        (quote.quoteTimeMs / kDayMs) != (closeMs / kDayMs);

    if (!quote.hasData) {
        quote.hasData = true;
        quote.previousClose = candle.open;
        quote.open = candle.open;
        quote.high = candle.high;
        quote.low = candle.low;
    } else if (newDay) {
        quote.previousClose = quote.price;
        quote.open = candle.open;
        quote.high = candle.high;
        quote.low = candle.low;
    } else {
        quote.high = std::max(quote.high, candle.high);
        quote.low = quote.low > 0.0 ? std::min(quote.low, candle.low) : candle.low;
    }

    quote.price = candle.close;
    quote.change = roundCents(quote.price - quote.previousClose);
    quote.changePercent = quote.previousClose != 0.0 ? quote.change / quote.previousClose * 100.0 : 0.0;
    quote.quoteTimeMs = closeMs;
    lastUpdateMs_ = lastUpdateMs_ > closeMs ? lastUpdateMs_ : closeMs;
    appendHistoryLocked(symbol, quote.price, closeMs);
    replayDirty_[symbol] = closeMs;
    historyDirty_ = false;  // the CSV is the source of truth in historical mode
}

void MarketDataService::syncHistoricalQuotes() {
    const long long virtualMs = replay_.virtualTimeMs();
    std::vector<std::pair<std::string, Candle>> latest;
    latest.reserve(instruments_.size());
    for (const auto& instrument : instruments_) {
        Candle candle;
        if (replay_.latestCandle(instrument.symbol, candle)) {
            latest.emplace_back(instrument.symbol, candle);
        }
    }

    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& entry : latest) {
        const std::string& symbol = entry.first;
        const Candle& candle = entry.second;
        Quote& quote = quotes_[symbol];

        const long long dayStart = candle.timestampMs - (candle.timestampMs % kDayMs);
        const std::vector<Candle> day = historicalStore_.query(symbol, kOneMinuteMs, dayStart,
                                                               candle.timestampMs, 0);
        if (!day.empty()) {
            quote.open = day.front().open;
            quote.high = day.front().high;
            quote.low = day.front().low;
            for (const auto& item : day) {
                quote.high = std::max(quote.high, item.high);
                quote.low = std::min(quote.low, item.low);
            }
        } else {
            quote.open = candle.open;
            quote.high = candle.high;
            quote.low = candle.low;
        }

        const HistoricalDataset* dataset = historicalStore_.dataset(symbol);
        const std::size_t firstOfDay = historicalStore_.lowerBound(symbol, dayStart);
        if (dataset != nullptr && firstOfDay > 0) {
            quote.previousClose = dataset->candles[firstOfDay - 1].close;
        } else {
            quote.previousClose = quote.open > 0.0 ? quote.open : candle.open;
        }

        quote.hasData = true;
        quote.price = candle.close;
        quote.change = roundCents(quote.price - quote.previousClose);
        quote.changePercent = quote.previousClose != 0.0 ? quote.change / quote.previousClose * 100.0 : 0.0;
        quote.quoteTimeMs = candle.closeTimeMs();
        lastUpdateMs_ = lastUpdateMs_ > quote.quoteTimeMs ? lastUpdateMs_ : quote.quoteTimeMs;
        replayDirty_[symbol] = quote.quoteTimeMs;

        auto& points = history_[symbol];
        points.clear();
        const long long windowStart = virtualMs - config_.historyHours * 60LL * 60 * 1000;
        const std::vector<Candle> window = historicalStore_.query(
            symbol, kOneMinuteMs, windowStart, virtualMs - kOneMinuteMs, 0);
        for (const auto& item : window) points.push_back({item.closeTimeMs(), item.close});
        while (points.size() > historyCapacity()) points.pop_front();
    }
    historyDirty_ = false;  // historical history is derived from the CSV, not persisted
}

void MarketDataService::publishHistoricalQuotes(bool force) {
    std::vector<Quote> changed;
    Status current;
    std::function<void(const Quote&, const Status&)> callback;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        current = statusLocked();
        callback = callback_;
        for (const auto& entry : replayDirty_) {
            auto it = quotes_.find(entry.first);
            if (it == quotes_.end()) continue;
            auto published = lastPublishedClose_.find(entry.first);
            if (!force && published != lastPublishedClose_.end() && published->second >= entry.second) {
                continue;
            }
            lastPublishedClose_[entry.first] = entry.second;
            changed.push_back(it->second);
        }
        replayDirty_.clear();
    }
    if (callback) {
        for (const auto& q : changed) callback(q, current);
    }
}

void MarketDataService::clearPublishMarkers() {
    std::lock_guard<std::mutex> lock(mutex_);
    replayDirty_.clear();
    lastPublishedClose_.clear();
}

ReplayStatus MarketDataService::replayStatus() const { return replay_.status(); }

ReplayResult MarketDataService::startReplay() {
    const ReplayResult result = replay_.start();
    if (result.ok) {
        clearPublishMarkers();
        syncHistoricalQuotes();
        publishHistoricalQuotes(false);
    }
    return result;
}

ReplayResult MarketDataService::pauseReplay() { return replay_.pause(); }

ReplayResult MarketDataService::resumeReplay() { return replay_.resume(); }

ReplayResult MarketDataService::stopReplay() {
    const ReplayResult result = replay_.stop();
    if (result.ok) clearPublishMarkers();
    return result;
}

ReplayResult MarketDataService::restartReplay() {
    const ReplayResult result = replay_.restart();
    if (result.ok) {
        clearPublishMarkers();
        syncHistoricalQuotes();
        publishHistoricalQuotes(false);
    }
    return result;
}

ReplayResult MarketDataService::setReplaySpeed(int speed) { return replay_.setSpeed(speed); }

ReplayResult MarketDataService::seekReplay(long long timestampMs) {
    const ReplayResult result = replay_.seek(timestampMs);
    if (result.ok) {
        clearPublishMarkers();
        syncHistoricalQuotes();
        publishHistoricalQuotes(false);
    }
    return result;
}

long long MarketDataService::eventTimestampMs() const {
    if (historical_) {
        const long long virtualMs = replay_.virtualTimeMs();
        if (virtualMs > 0) return virtualMs;
    }
    return util::nowMs();
}

std::vector<Candle> MarketDataService::historicalCandles(const std::string& symbol,
                                                         const std::string& timeframe,
                                                         long long fromMs, long long toMs,
                                                         std::size_t limit) const {
    if (!historical_) return {};
    long long width = kOneMinuteMs;
    if (!timeframe.empty() && !HistoricalDataStore::timeframeMs(timeframe, width)) return {};

    const long long virtualMs = replay_.virtualTimeMs();
    if (virtualMs <= 0) return {};
    const long long maxTimestamp = virtualMs - kOneMinuteMs;
    const long long effectiveTo = toMs > 0 ? std::min(toMs, maxTimestamp) : maxTimestamp;
    if (effectiveTo <= 0) return {};
    return historicalStore_.query(symbol, width, fromMs, effectiveTo, limit);
}

}  // namespace market
