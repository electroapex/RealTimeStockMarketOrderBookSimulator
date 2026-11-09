/**
 * @file MarketData.cpp
 *
 * Live (Finnhub) and deterministic-simulation market data.
 */

#include "market/MarketData.hpp"

#include "dsa/algorithms/searching/binarySearch.hpp"
#include "util/HttpClient.hpp"
#include "util/TimeUtil.hpp"

#include <crow.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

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

std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> parts;
    std::stringstream stream(line);
    std::string part;
    while (std::getline(stream, part, ',')) parts.push_back(part);
    return parts;
}

}  // namespace

MarketConfig loadMarketConfig() {
    MarketConfig config;
    config.mode = envOr("MARKET_DATA_MODE", "auto");
    config.apiKey = envOr("FINNHUB_API_KEY", "");
    config.baseUrl = envOr("FINNHUB_BASE_URL", config.baseUrl);
    config.pollIntervalMs = std::atoi(envOr("MARKET_POLL_INTERVAL_MS", "1200").c_str());
    if (config.pollIntervalMs < 500) config.pollIntervalMs = 500;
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
    result.clear();
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#' || line.rfind("symbol,", 0) == 0) continue;
        auto parts = splitCsv(line);
        if (parts.size() != 4) {
            error = "bad instrument line: " + line;
            return false;
        }
        Instrument instrument;
        instrument.symbol = parts[0];
        instrument.name = parts[1];
        instrument.sector = parts[2];
        instrument.referencePrice = std::atof(parts[3].c_str());
        result.push_back(instrument);
    }
    if (result.empty()) {
        error = "instruments file is empty: " + path;
        return false;
    }
    return true;
}

MarketDataService::MarketDataService(std::vector<Instrument> instruments, MarketConfig config)
    : instruments_(std::move(instruments)), config_(std::move(config)) {
    bool keyAvailable = !config_.apiKey.empty();
    if (config_.mode == "live" && !keyAvailable) {
        note_ = "MARKET_DATA_MODE=live but FINNHUB_API_KEY is not set; using deterministic simulation.";
    } else if (config_.mode == "auto" && !keyAvailable) {
        note_ = "No FINNHUB_API_KEY configured; using deterministic simulation.";
    }
    live_ = keyAvailable && config_.mode != "simulated";
    for (const auto& instrument : instruments_) {
        Quote q;
        q.symbol = instrument.symbol;
        quotes_[instrument.symbol] = q;
        sortedSymbols_.push_back(instrument.symbol);
    }
    std::sort(sortedSymbols_.begin(), sortedSymbols_.end());

    // Load the local rolling window first; simulated mode can reconstruct any
    // missing minutes because its price is a pure function of time.
    loadHistory();
    if (!live_) {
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
    callback_ = std::move(callback);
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
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<QuotePoint> result;
    auto it = history_.find(symbol);
    if (it == history_.end() || limit == 0) return result;
    const auto& points = it->second;
    // Clip to the 48-hour rolling window (or configured window).
    const long long cutoff = util::nowMs() - config_.historyHours * 60LL * 60 * 1000;
    // Points are oldest-first; find the first point at or after the cutoff.
    auto first = std::lower_bound(points.begin(), points.end(), cutoff,
                                  [](const QuotePoint& point, long long time) {
                                      return point.timeMs < time;
                                  });
    const std::size_t available = static_cast<std::size_t>(points.end() - first);
    // Return at most `limit` points from the available window.
    const std::size_t start = available > limit ? available - limit : 0;
    result.assign(first + static_cast<std::ptrdiff_t>(start), points.end());
    return result;
}

void MarketDataService::loadHistory() {
    if (config_.historyFile.empty()) return;
    std::ifstream file(config_.historyFile);
    if (!file) return;
    std::stringstream buffer;
    buffer << file.rdbuf();
    auto json = crow::json::load(buffer.str());
    if (!json || !json.has("symbols")) return;

    const std::string mode = live_ ? "live" : "simulated";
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
    if (config_.historyFile.empty()) return;
    std::map<std::string, std::deque<QuotePoint>> snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!historyDirty_) return;  // nothing new to persist
        snapshot = history_;
        historyDirty_ = false;
    }

    crow::json::wvalue root;
    root["version"] = 1;
    root["mode"] = live_ ? "live" : "simulated";  // tag so mixed modes are never loaded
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
        if (bucket < lastBucket) {
            // Provider time is stale (e.g. market closed). Keep history growing
            // by using the next minute after the last stored point instead of
            // dropping the observation entirely.
            points.push_back({lastBucket + kMinuteMs, price});
            historyDirty_ = true;
            const long long cutoff = util::nowMs() - config_.historyHours * 60LL * 60 * 1000;
            while (!points.empty() && points.front().timeMs < cutoff) points.pop_front();
            while (points.size() > historyCapacity()) points.pop_front();
            return;
        }
        if (bucket == lastBucket) {
            if (points.back().price != price) {
                points.back().price = price;
                points.back().timeMs = std::max(points.back().timeMs, timeMs);
                historyDirty_ = true;
            }
            return;  // same minute, already updated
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
    if (!quote.hasData) {
        quote.hasData = true;
        quote.previousClose = price;
        quote.open = price;
        quote.high = price;
        quote.low = price;
    }
    quote.price = price;
    quote.high = std::max(quote.high, price);
    quote.low = quote.low > 0.0 ? std::min(quote.low, price) : price;
    quote.change = roundCents(price - quote.previousClose);
    quote.changePercent = quote.previousClose != 0.0 ? quote.change / quote.previousClose * 100.0 : 0.0;
    quote.quoteTimeMs = timeMs > 0 ? timeMs : util::nowMs();
    appendHistoryLocked(symbol, price, quote.quoteTimeMs);
    return quote;
}

Status MarketDataService::status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    Status s;
    s.lastError = lastError_;
    s.lastUpdateMs = lastUpdateMs_;
    s.note = note_;
    if (live_) {
        s.mode = "live";
        s.provider = "finnhub";
        s.description = "Live quotes from Finnhub (external provider)";
        // A full round-robin pass plus slack; beyond that, quotes are stale.
        long long maxAgeMs = static_cast<long long>(config_.pollIntervalMs) * instruments_.size() * 3 + 5000;
        const long long now = util::nowMs();
        // A fresh HTTP response is not enough: the provider's own quote time
        // must also be recent, otherwise a closed market would look live.
        const long long maxQuoteAgeMs = 15LL * 60 * 1000;
        s.stale = lastUpdateMs_ == 0 || now - lastUpdateMs_ > maxAgeMs ||
                  newestQuoteTimeMs_ == 0 || now - newestQuoteTimeMs_ > maxQuoteAgeMs;
    } else {
        s.mode = "simulated";
        s.provider = "deterministic-simulation";
        s.description = "SIMULATED prices - deterministic model, not real exchange data";
    }
    return s;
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

Quote MarketDataService::simulatedQuote(const Instrument& instrument, long long nowMs) {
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

bool MarketDataService::updateLive(const Instrument& instrument, Quote& result) {
    std::string body, error;
    std::string url = config_.baseUrl + "/quote?symbol=" + instrument.symbol;
    if (!util::httpGet(url, {"X-Finnhub-Token: " + config_.apiKey}, 10, body, error)) {
        std::lock_guard<std::mutex> lock(mutex_);
        lastError_ = instrument.symbol + ": " + error;
        return false;
    }
    auto json = crow::json::load(body);
    if (!json || !json.has("c") || json["c"].d() <= 0.0) {
        std::lock_guard<std::mutex> lock(mutex_);
        lastError_ = instrument.symbol + ": provider returned no price";
        return false;
    }
    result.symbol = instrument.symbol;
    result.hasData = true;
    result.price = json["c"].d();
    result.change = json.has("d") ? json["d"].d() : 0.0;
    result.changePercent = json.has("dp") ? json["dp"].d() : 0.0;
    result.high = json.has("h") ? json["h"].d() : result.price;
    result.low = json.has("l") ? json["l"].d() : result.price;
    result.open = json.has("o") ? json["o"].d() : result.price;
    result.previousClose = json.has("pc") ? json["pc"].d() : result.price;
    // Prefer the provider's own quote time over our fetch time.
    long long providerSeconds = json.has("t") ? static_cast<long long>(json["t"].d()) : 0;
    result.quoteTimeMs = providerSeconds > 0 ? providerSeconds * 1000 : util::nowMs();
    return true;
}

void MarketDataService::run() {
    size_t next = 0;
    bool firstPass = true;
    while (running_) {
        std::vector<Quote> changed;
        long long now = util::nowMs();
        if (!live_) {
            for (const auto& instrument : instruments_) changed.push_back(simulatedQuote(instrument, now));
        } else {
            Quote quote;
            if (updateLive(instruments_[next], quote)) changed.push_back(quote);
            next = (next + 1) % instruments_.size();
            if (next == 0) firstPass = false;
        }

        Status current;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (const auto& q : changed) {
                quotes_[q.symbol] = q;
                // History always uses the current observation time, not the
                // provider's (possibly stale) quote timestamp. A stale provider
                // time must not stop history from growing.
                appendHistoryLocked(q.symbol, q.price, now);
                if (q.quoteTimeMs > newestQuoteTimeMs_) newestQuoteTimeMs_ = q.quoteTimeMs;
            }
            if (!changed.empty()) {
                lastUpdateMs_ = now;
                if (live_) lastError_.clear();
            }
        }
        current = status();
        if (callback_) {
            for (const auto& q : changed) callback_(q, current);
        }

        // The first live pass runs back-to-back so the quote table fills quickly;
        // after that we respect pollIntervalMs.
        if (live_ && firstPass) continue;
        if (now - lastPersistMs_ >= config_.historyPersistMs) {
            lastPersistMs_ = now;
            persistHistory();
        }
        std::unique_lock<std::mutex> lock(mutex_);
        wake_.wait_for(lock, std::chrono::milliseconds(config_.pollIntervalMs),
                       [this] { return !running_.load(); });
    }
}

}  // namespace market
