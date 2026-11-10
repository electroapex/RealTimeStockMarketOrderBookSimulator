/**
 * @file MarketRoutes.cpp
 *
 * Market-data REST endpoints.
 */

#include "routes/market/MarketRoutes.hpp"

#include "serialization/Json.hpp"
#include "util/TimeUtil.hpp"

#include <cerrno>
#include <cstdlib>
#include <map>
#include <string>

namespace routes {

namespace {

bool parseLongLong(const char* text, long long& value) {
    if (text == nullptr || text[0] == '\0') return false;
    errno = 0;
    char* end = nullptr;
    const long long parsed = std::strtoll(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0') return false;
    value = parsed;
    return true;
}

crow::response ok(crow::json::wvalue data) {
    crow::json::wvalue body;
    body["success"] = true;
    body["data"] = std::move(data);
    crow::response response(200, body);
    response.set_header("Content-Type", "application/json");
    return response;
}

crow::response error(int status, const std::string& message) {
    crow::json::wvalue body;
    body["success"] = false;
    body["error"] = message;
    crow::response response(status, body);
    response.set_header("Content-Type", "application/json");
    return response;
}

}  // namespace

void MarketRoutes::registerRoutes(crow::SimpleApp& app, market::MarketDataService& marketData,
                                  database::TradeRepository& tradeRepo) {
    CROW_ROUTE(app, "/api/market/status").methods("GET"_method)
    ([&marketData]() { return ok(serialization::statusToJson(marketData.status())); });

    CROW_ROUTE(app, "/api/market/quotes").methods("GET"_method)
    ([&marketData]() {
        auto status = marketData.status();
        crow::json::wvalue::list list;
        for (const auto& quote : marketData.quotes()) list.push_back(serialization::quoteToJson(quote, status));
        return ok(crow::json::wvalue(std::move(list)));
    });

    // Instrument metadata + latest quote + volume executed in the simulator today.
    CROW_ROUTE(app, "/api/market/instruments").methods("GET"_method)
    ([&marketData, &tradeRepo]() {
        long long now = util::nowMs();
        std::vector<database::TradeStats> stats;
        std::string dbError;
        std::map<std::string, long long> volumeBySymbol;
        if (tradeRepo.statsBySymbol(now - (now % (24LL * 60 * 60 * 1000)), stats, dbError)) {
            for (const auto& s : stats) volumeBySymbol[s.symbol] = s.volume;
        }  // on a database error volume is reported as 0; quotes do not depend on the database

        auto status = marketData.status();
        crow::json::wvalue::list list;
        for (const auto& instrument : marketData.instruments()) {
            market::Quote quote;
            marketData.quote(instrument.symbol, quote);
            auto item = serialization::quoteToJson(quote, status);
            item["name"] = instrument.name;
            item["sector"] = instrument.sector;
            item["volume"] = volumeBySymbol.count(instrument.symbol) ? volumeBySymbol[instrument.symbol] : 0;
            list.push_back(std::move(item));
        }
        crow::json::wvalue data;
        data["status"] = serialization::statusToJson(status);
        data["instruments"] = crow::json::wvalue(std::move(list));
        return ok(std::move(data));
    });

    CROW_ROUTE(app, "/api/market/price/<string>").methods("GET"_method)
    ([&marketData](const std::string& symbol) {
        market::Quote quote;
        if (!marketData.quote(symbol, quote)) return error(404, "unknown symbol: " + symbol);
        return ok(serialization::quoteToJson(quote, marketData.status()));
    });

    // Recent quote history, oldest first, for the price chart. Without a
    // `timeframe`/`from`/`to` parameter this is the reference-price point
    // series derived from closed historical candles.
    //
    // With `timeframe` (or a range), synthetic candles are returned instead:
    //   /api/market/history/BTC?timeframe=5m&from=...&to=...&limit=500
    // Aggregation is backend-side; the one-minute JSON files are never rewritten.
    CROW_ROUTE(app, "/api/market/history/<string>").methods("GET"_method)
    ([&marketData](const crow::request& req, const std::string& symbol) {
        if (!marketData.hasInstrument(symbol)) return error(404, "unknown symbol: " + symbol);

        const char* timeframeParam = req.url_params.get("timeframe");
        const char* fromParam = req.url_params.get("from");
        const char* toParam = req.url_params.get("to");
        const char* limitParam = req.url_params.get("limit");

        if (timeframeParam == nullptr && fromParam == nullptr && toParam == nullptr) {
            std::size_t limit = 300;
            if (limitParam != nullptr) {
                long parsed = std::atol(limitParam);
                if (parsed > 0) limit = static_cast<std::size_t>(parsed);
            }
            if (limit > marketData.historyCapacity()) limit = marketData.historyCapacity();

            crow::json::wvalue::list points;
            for (const auto& point : marketData.history(symbol, limit)) {
                crow::json::wvalue item;
                item["time"] = util::toIso8601(point.timeMs);
                item["timeMs"] = point.timeMs;
                item["price"] = point.price;
                points.push_back(std::move(item));
            }
            crow::json::wvalue data;
            data["symbol"] = symbol;
            data["points"] = crow::json::wvalue(std::move(points));
            return ok(std::move(data));
        }

        if (marketData.status().mode == "loading") {
            return error(503, "historical datasets are still loading; retry shortly");
        }
        if (!marketData.historicalMode()) {
            return error(400, "historical candles require MARKET_DATA_MODE=historical with a valid dataset");
        }
        if (!marketData.historicalStore().has(symbol)) {
            return error(404, "no historical dataset for " + symbol);
        }

        const std::string timeframe = timeframeParam != nullptr ? timeframeParam : "1m";
        long long timeframeMs = 0;
        if (!market::HistoricalDataStore::timeframeMs(timeframe, timeframeMs)) {
            return error(400, "unsupported timeframe (use 1m, 5m, 15m, 30m, 1h, 4h or 1d)");
        }

        long long fromMs = 0;
        long long toMs = 0;
        if (fromParam != nullptr && !parseLongLong(fromParam, fromMs)) {
            return error(400, "from must be an epoch-millisecond integer");
        }
        if (toParam != nullptr && !parseLongLong(toParam, toMs)) {
            return error(400, "to must be an epoch-millisecond integer");
        }
        if (fromMs < 0 || toMs < 0) return error(400, "from and to must not be negative");
        if (fromMs > 0 && toMs > 0 && fromMs > toMs) return error(400, "from must not be after to");

        std::size_t limit = 500;
        if (limitParam != nullptr) {
            long long parsed = 0;
            if (!parseLongLong(limitParam, parsed) || parsed <= 0) {
                return error(400, "limit must be a positive integer");
            }
            limit = static_cast<std::size_t>(parsed);
        }
        if (limit > marketData.maxCandleResponse()) limit = marketData.maxCandleResponse();

        crow::json::wvalue::list candles;
        for (const auto& candle : marketData.historicalCandles(symbol, timeframe, fromMs, toMs, limit)) {
            candles.push_back(serialization::candleToJson(candle));
        }
        crow::json::wvalue data;
        data["symbol"] = symbol;
        data["timeframe"] = timeframe;
        data["fromMs"] = fromMs;
        data["toMs"] = toMs;
        data["candles"] = crow::json::wvalue(std::move(candles));
        return ok(std::move(data));
    });
}

}  // namespace routes
