/**
 * @file MarketRoutes.cpp
 *
 * Market-data REST endpoints.
 */

#include "routes/market/MarketRoutes.hpp"

#include "serialization/Json.hpp"
#include "util/TimeUtil.hpp"

#include <cstdlib>
#include <map>

namespace routes {

namespace {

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

    // Recent quote history, oldest first, for the price chart. Simulated mode
    // is prefilled from the deterministic model; live mode only contains
    // observations actually received from the provider.
    CROW_ROUTE(app, "/api/market/history/<string>").methods("GET"_method)
    ([&marketData](const crow::request& req, const std::string& symbol) {
        if (!marketData.hasInstrument(symbol)) return error(404, "unknown symbol: " + symbol);
        std::size_t limit = 300;
        const char* requested = req.url_params.get("limit");
        if (requested != nullptr) {
            long parsed = std::atol(requested);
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
    });
}

}  // namespace routes
