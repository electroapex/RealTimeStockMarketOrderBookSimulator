/**
 * @file OrderRoutes.cpp
 *
 * REST routes for orders, trades, order books and the activity summary.
 */

#include "routes/orders/OrderRoutes.hpp"

#include "serialization/Json.hpp"

#include "util/TimeUtil.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <cstdlib>

namespace routes {

namespace {

const std::size_t kDefaultListLimit = 1000;

struct Candle {
    double open, high, low, close;
    long long volume;
};

crow::response jsonResponse(int status, crow::json::wvalue body) {
    crow::response response(status, body);
    response.set_header("Content-Type", "application/json");
    return response;
}

crow::response success(int status, const std::string& message, crow::json::wvalue data) {
    crow::json::wvalue body;
    body["success"] = true;
    body["message"] = message;
    body["data"] = std::move(data);
    return jsonResponse(status, std::move(body));
}

crow::response failure(int status, const std::string& message) {
    crow::json::wvalue body;
    body["success"] = false;
    body["error"] = message;
    return jsonResponse(status, std::move(body));
}

crow::response databaseFailure(const std::string& error) {
    return failure(500, "database error: " + error);
}

template <typename T, typename Fn>
crow::json::wvalue toList(const std::vector<T>& items, Fn convert) {
    crow::json::wvalue::list list;
    for (const auto& item : items) list.push_back(convert(item));
    return crow::json::wvalue(std::move(list));
}

std::size_t limitFrom(const crow::request& req) {
    const char* value = req.url_params.get("limit");
    if (value == nullptr) return kDefaultListLimit;
    long parsed = std::atol(value);
    return parsed > 0 ? static_cast<std::size_t>(parsed) : kDefaultListLimit;
}

double roundPrice(double value) { return std::round(value * 10000.0) / 10000.0; }

}  // namespace

void OrderRoutes::registerRoutes(crow::SimpleApp& app, matching::MatchingEngine& engine,
                                 database::Database& db, database::OrderRepository& orderRepo,
                                 database::TradeRepository& tradeRepo,
                                 market::MarketDataService& marketData,
                                 trading::TradingService& trading,
                                 simulation::LiquidityBots& bots) {
    // ---- Order book -------------------------------------------------------

    CROW_ROUTE(app, "/api/orderbook/<string>").methods("GET"_method)
    ([&engine, &marketData, &trading](const std::string& symbol) {
        // Opening a book is a good moment to make sure the market maker has
        // quoted it, even if the background feed has not reached it yet.
        market::Quote quote;
        if (marketData.quote(symbol, quote) && quote.hasData && quote.price > 0.0) {
            trading.ensureLiquidity(symbol, quote.price);
        }
        return success(200, "order book retrieved", serialization::bookToJson(engine.snapshot(symbol)));
    });

    CROW_ROUTE(app, "/api/orderbook/<string>/bids").methods("GET"_method)
    ([&engine](const std::string& symbol) {
        auto book = serialization::bookToJson(engine.snapshot(symbol));
        crow::json::wvalue data;
        data["symbol"] = symbol;
        data["bids"] = std::move(book["bids"]);
        return success(200, "bid levels retrieved", std::move(data));
    });

    CROW_ROUTE(app, "/api/orderbook/<string>/asks").methods("GET"_method)
    ([&engine](const std::string& symbol) {
        auto book = serialization::bookToJson(engine.snapshot(symbol));
        crow::json::wvalue data;
        data["symbol"] = symbol;
        data["asks"] = std::move(book["asks"]);
        return success(200, "ask levels retrieved", std::move(data));
    });

    // ---- Orders -----------------------------------------------------------

    CROW_ROUTE(app, "/api/orders").methods("GET"_method)
    ([&orderRepo](const crow::request& req) {
        std::vector<orderbook::Order> orders;
        std::string error;
        if (!orderRepo.findAll(orders, limitFrom(req), error)) return databaseFailure(error);
        return success(200, "orders retrieved", toList(orders, serialization::orderToJson));
    });

    CROW_ROUTE(app, "/api/orders/open").methods("GET"_method)
    ([&orderRepo]() {
        std::vector<orderbook::Order> orders;
        std::string error;
        if (!orderRepo.findOpen(orders, error)) return databaseFailure(error);
        return success(200, "open orders retrieved", toList(orders, serialization::orderToJson));
    });

    CROW_ROUTE(app, "/api/orders/completed").methods("GET"_method)
    ([&orderRepo]() {
        std::vector<orderbook::Order> orders;
        std::string error;
        if (!orderRepo.findCompleted(orders, error)) return databaseFailure(error);
        return success(200, "completed orders retrieved", toList(orders, serialization::orderToJson));
    });

    CROW_ROUTE(app, "/api/orders/<string>").methods("GET"_method)
    ([&orderRepo](const std::string& id) {
        std::optional<orderbook::Order> order;
        std::string error;
        if (!orderRepo.findById(id, order, error)) return databaseFailure(error);
        if (!order) return failure(404, "order not found: " + id);
        return success(200, "order retrieved", serialization::orderToJson(*order));
    });

    CROW_ROUTE(app, "/api/orders").methods("POST"_method)
    ([&marketData, &trading](const crow::request& req) {
        auto body = crow::json::load(req.body);
        if (!body) return failure(400, "invalid JSON body");
        using crow::json::type;
        if (!body.has("symbol") || body["symbol"].t() != type::String) return failure(400, "symbol is required");
        if (!body.has("side") || body["side"].t() != type::String) return failure(400, "side is required");
        if (!body.has("type") || body["type"].t() != type::String) return failure(400, "type is required");
        if (!body.has("quantity") || body["quantity"].t() != type::Number) return failure(400, "quantity is required");

        orderbook::Order order;
        order.symbol = body["symbol"].s();
        order.side = body["side"].s();
        order.type = body["type"].s();
        double quantity = body["quantity"].d();

        if (!marketData.hasInstrument(order.symbol)) return failure(400, "unknown symbol: " + order.symbol);
        if (order.side != "buy" && order.side != "sell") return failure(400, "side must be 'buy' or 'sell'");
        if (order.type != "market" && order.type != "limit" && order.type != "stop" && order.type != "stop_limit") {
            return failure(400, "type must be 'market', 'limit', 'stop' or 'stop_limit'");
        }
        if (body.has("timeInForce")) {
            if (body["timeInForce"].t() != type::String) return failure(400, "timeInForce must be a string");
            order.timeInForce = body["timeInForce"].s();
            if (order.timeInForce != "GTC" && order.timeInForce != "IOC" && order.timeInForce != "FOK") {
                return failure(400, "timeInForce must be 'GTC', 'IOC' or 'FOK'");
            }
        }
        if (order.timeInForce != "GTC" && (order.type == "stop" || order.type == "stop_limit")) {
            // A stop order has to wait for its trigger, which contradicts "immediate or cancel".
            return failure(400, "stop orders support only timeInForce GTC");
        }
        if (quantity < 1 || quantity > 1000000 || quantity != std::floor(quantity)) {
            return failure(400, "quantity must be a whole number between 1 and 1000000");
        }
        order.quantity = static_cast<int>(quantity);

        if (order.type == "stop" || order.type == "stop_limit") {
            if (!body.has("triggerPrice") || body["triggerPrice"].t() != type::Number) {
                return failure(400, "triggerPrice is required for stop orders");
            }
            double trigger = roundPrice(body["triggerPrice"].d());
            if (trigger <= 0 || trigger > 1000000) return failure(400, "triggerPrice must be between 0 and 1000000");
            order.triggerPrice = trigger;
        }
        if (order.type == "limit" || order.type == "stop_limit") {
            if (!body.has("price") || body["price"].t() != type::Number) return failure(400, "limit price is required");
            double price = roundPrice(body["price"].d());
            if (price <= 0 || price > 1000000) return failure(400, "limit price must be between 0 and 1000000");
            order.price = price;
        }  // market orders take the best available price; any client price is ignored

        matching::MatchResult result;
        std::string error;
        market::Quote quote;
        double current = (marketData.quote(order.symbol, quote) && quote.hasData) ? quote.price : 0.0;
        // Make sure a market order has something to trade against.
        if (current > 0.0) trading.ensureLiquidity(order.symbol, current);
        auto outcome = trading.place(order, current, result, error);
        if (outcome != matching::Outcome::Ok) {
            // Nothing was stored and the engine rolled itself back.
            return failure(503, "order was not placed, database error: " + error);
        }
        // Replace any liquidity this order consumed.
        if (current > 0.0) trading.ensureLiquidity(order.symbol, current);

        crow::json::wvalue data = serialization::orderToJson(result.order);
        data["trades"] = toList(result.trades, serialization::tradeToJson);
        return success(201, "order placed", std::move(data));
    });

    CROW_ROUTE(app, "/api/orders/<string>").methods("DELETE"_method)
    ([&trading, &orderRepo](const std::string& id) {
        matching::MatchResult result;
        std::string error;
        auto outcome = trading.cancel(id, result, error);
        if (outcome == matching::Outcome::NotFound) {
            // Unknown to the engine: either closed before a restart, or it never existed.
            std::optional<orderbook::Order> stored;
            std::string dbError;
            if (!orderRepo.findById(id, stored, dbError)) return databaseFailure(dbError);
            if (!stored) return failure(404, "order not found: " + id);
            return failure(409, "order is already " + stored->status);
        }
        if (outcome == matching::Outcome::Rejected) return failure(409, error);
        if (outcome == matching::Outcome::PersistFailed) {
            return failure(503, "order was not cancelled, database error: " + error);
        }
        return success(200, "order cancelled", serialization::orderToJson(result.order));
    });

    // ---- Trades -----------------------------------------------------------

    // Registered before /api/trades/<string>, which would otherwise capture "candles".
    // OHLCV candles aggregated from executed trades: /api/trades/candles?symbol=AAPL&interval=60
    CROW_ROUTE(app, "/api/trades/candles").methods("GET"_method)
    ([&tradeRepo](const crow::request& req) {
        const char* symbol = req.url_params.get("symbol");
        if (symbol == nullptr || symbol[0] == '\0') return failure(400, "symbol is required");
        const char* intervalParam = req.url_params.get("interval");
        long long intervalSec = intervalParam ? std::atoll(intervalParam) : 60;
        if (intervalSec < 5 || intervalSec > 86400) return failure(400, "interval must be 5-86400 seconds");
        std::vector<orderbook::Trade> trades;
        std::string error;
        if (!tradeRepo.findAll(symbol, 20000, trades, error)) return databaseFailure(error);
        // findAll is newest first; walk oldest first so open/close are right.
        std::map<long long, Candle> buckets;
        for (auto it = trades.rbegin(); it != trades.rend(); ++it) {
            long long bucket = (it->executedAtMs / (intervalSec * 1000)) * (intervalSec * 1000);
            auto found = buckets.find(bucket);
            if (found == buckets.end()) {
                buckets[bucket] = Candle{it->price, it->price, it->price, it->price, it->quantity};
            } else {
                Candle& c = found->second;
                c.high = std::max(c.high, it->price);
                c.low = std::min(c.low, it->price);
                c.close = it->price;
                c.volume += it->quantity;
            }
        }
        crow::json::wvalue::list list;
        for (const auto& entry : buckets) {
            crow::json::wvalue item;
            item["time"] = util::toIso8601(entry.first);
            item["timeMs"] = entry.first;
            item["open"] = entry.second.open;
            item["high"] = entry.second.high;
            item["low"] = entry.second.low;
            item["close"] = entry.second.close;
            item["volume"] = entry.second.volume;
            list.push_back(std::move(item));
        }
        crow::json::wvalue data;
        data["symbol"] = symbol;
        data["intervalSeconds"] = intervalSec;
        data["candles"] = std::move(list);
        return success(200, "candles retrieved", std::move(data));
    });

    CROW_ROUTE(app, "/api/trades").methods("GET"_method)
    ([&tradeRepo](const crow::request& req) {
        const char* symbol = req.url_params.get("symbol");
        std::vector<orderbook::Trade> trades;
        std::string error;
        if (!tradeRepo.findAll(symbol ? symbol : "", limitFrom(req), trades, error)) return databaseFailure(error);
        return success(200, "trades retrieved", toList(trades, serialization::tradeToJson));
    });

    CROW_ROUTE(app, "/api/trades/<string>").methods("GET"_method)
    ([&tradeRepo](const std::string& id) {
        std::optional<orderbook::Trade> trade;
        std::string error;
        if (!tradeRepo.findById(id, trade, error)) return databaseFailure(error);
        if (!trade) return failure(404, "trade not found: " + id);
        return success(200, "trade retrieved", serialization::tradeToJson(*trade));
    });

    // ---- Opt-in liquidity bots --------------------------------------------

    CROW_ROUTE(app, "/api/simulation/status").methods("GET"_method)
    ([&bots]() { return success(200, "simulation status", bots.status()); });

    CROW_ROUTE(app, "/api/simulation/start").methods("POST"_method)
    ([&bots](const crow::request& req) {
        int interval = 800;
        auto body = crow::json::load(req.body);
        if (body && body.has("intervalMs") && body["intervalMs"].t() == crow::json::type::Number) {
            interval = static_cast<int>(body["intervalMs"].d());
        }
        bots.start(interval);
        return success(200, "simulation started", bots.status());
    });

    CROW_ROUTE(app, "/api/simulation/stop").methods("POST"_method)
    ([&bots]() {
        bots.stop();
        return success(200, "simulation stopped", bots.status());
    });

    // ---- Activity summary (no account model: see README) ------------------

    auto instrumentActivity = [&tradeRepo, &marketData](crow::json::wvalue& out, std::string& error) {
        std::vector<database::TradeStats> stats;
        if (!tradeRepo.statsBySymbol(0, stats, error)) return false;
        crow::json::wvalue::list list;
        for (const auto& s : stats) {
            crow::json::wvalue item;
            item["symbol"] = s.symbol;
            item["tradeCount"] = s.tradeCount;
            item["volume"] = s.volume;
            item["notional"] = s.notional;
            item["vwap"] = s.volume > 0 ? s.notional / s.volume : 0.0;
            item["lastTradePrice"] = s.lastPrice;
            market::Quote quote;
            if (marketData.quote(s.symbol, quote) && quote.hasData) item["marketPrice"] = quote.price;
            for (const auto& instrument : marketData.instruments()) {
                if (instrument.symbol == s.symbol) item["name"] = instrument.name;
            }
            list.push_back(std::move(item));
        }
        out = crow::json::wvalue(std::move(list));
        return true;
    };

    CROW_ROUTE(app, "/api/portfolio").methods("GET"_method)
    ([&orderRepo, &tradeRepo, instrumentActivity]() {
        std::string error;
        crow::json::wvalue instruments;
        if (!instrumentActivity(instruments, error)) return databaseFailure(error);

        std::vector<orderbook::Order> orders;
        if (!orderRepo.findAll(orders, 0, error)) return databaseFailure(error);
        long long open = 0, filled = 0, cancelled = 0;
        for (const auto& o : orders) {
            if (o.status == "pending" || o.status == "partially_filled") ++open;
            else if (o.status == "filled") ++filled;
            else if (o.status == "cancelled") ++cancelled;
        }
        std::vector<database::TradeStats> all;
        if (!tradeRepo.statsBySymbol(0, all, error)) return databaseFailure(error);
        long long trades = 0, volume = 0;
        double notional = 0.0;
        for (const auto& s : all) {
            trades += s.tradeCount;
            volume += s.volume;
            notional += s.notional;
        }

        crow::json::wvalue summary;
        summary["tradeCount"] = trades;
        summary["volume"] = volume;
        summary["notional"] = notional;
        summary["openOrders"] = open;
        summary["filledOrders"] = filled;
        summary["cancelledOrders"] = cancelled;

        crow::json::wvalue data;
        data["summary"] = std::move(summary);
        data["instruments"] = std::move(instruments);
        data["note"] = "The simulator has no user accounts, balances or positions: both sides of "
                       "every trade belong to the same desk, so positions would always net to zero. "
                       "This view reports executed activity per instrument instead.";
        return success(200, "activity summary retrieved", std::move(data));
    });

    CROW_ROUTE(app, "/api/portfolio/positions").methods("GET"_method)
    ([instrumentActivity]() {
        std::string error;
        crow::json::wvalue instruments;
        if (!instrumentActivity(instruments, error)) return databaseFailure(error);
        crow::json::wvalue data;
        data["positions"] = std::move(instruments);
        return success(200, "instrument activity retrieved", std::move(data));
    });
}

}  // namespace routes
