#include "routes/portfolio/PortfolioRoutes.hpp"

#include "serialization/Json.hpp"

#include <sstream>
#include <string>

namespace routes {

namespace {
crow::response jsonOk(crow::json::wvalue data) {
    crow::json::wvalue body;
    body["success"] = true;
    body["data"] = std::move(data);
    crow::response response(200, body);
    response.set_header("Content-Type", "application/json");
    return response;
}
crow::response jsonErr(int status, const std::string& message) {
    crow::json::wvalue body;
    body["success"] = false;
    body["error"] = message;
    crow::response response(status, body);
    response.set_header("Content-Type", "application/json");
    return response;
}
}

void PortfolioRoutes::registerRoutes(crow::SimpleApp& app, trading::PortfolioService& portfolio,
                                    trading::FxRateService& fx, market::MarketDataService& marketData) {
    CROW_ROUTE(app, "/api/portfolio/account").methods("GET"_method)
    ([&portfolio](const crow::request& req) {
        const char* display = req.url_params.get("display");
        std::string displayCurrency = display ? display : "USD";
        std::string error;
        auto snap = portfolio.snapshot(displayCurrency, error);
        if (!error.empty()) return jsonErr(503, error);
        crow::json::wvalue data;
        data["accountCurrency"] = snap.accountCurrency;
        data["cashBalance"] = snap.cashBalance;
        data["totalValue"] = snap.totalValue;
        data["totalUnrealizedPnl"] = snap.totalUnrealizedPnl;
        data["fxStale"] = snap.fxStale;
        crow::json::wvalue::list holdings;
        for (const auto& h : snap.holdings) {
            crow::json::wvalue item;
            item["symbol"] = h.symbol;
            item["currency"] = h.currency;
            item["quantity"] = h.quantity;
            item["avgPrice"] = h.avgPrice;
            item["takeProfit"] = h.takeProfit;
            item["stopLoss"] = h.stopLoss;
            item["marketPrice"] = h.marketPrice;
            item["marketValue"] = h.marketValue;
            item["unrealizedPnl"] = h.unrealizedPnl;
            holdings.push_back(std::move(item));
        }
        data["holdings"] = crow::json::wvalue(std::move(holdings));
        return jsonOk(std::move(data));
    });

    CROW_ROUTE(app, "/api/portfolio/funds").methods("POST"_method)
    ([&portfolio](const crow::request& req) {
        auto body = crow::json::load(req.body);
        if (!body || !body.has("amount")) return jsonErr(400, "amount is required");
        double amount = 0.0;
        if (body["amount"].t() != crow::json::type::Number) return jsonErr(400, "amount must be a number");
        amount = body["amount"].d();
        if (amount <= 0) return jsonErr(400, "amount must be positive");
        std::string error;
        if (!portfolio.addFunds(amount, error)) return jsonErr(503, error);
        return jsonOk(crow::json::wvalue());
    });

    CROW_ROUTE(app, "/api/fx/rates").methods("GET"_method)
    ([&fx](const crow::request& req) {
        const char* baseParam = req.url_params.get("base");
        std::string base = baseParam ? baseParam : "USD";
        bool stale = false;
        // Return a small set of supported quotes.
        std::vector<std::string> quotes = {"EUR", "GBP", "PKR", "USD", "USDT"};
        crow::json::wvalue data;
        data["base"] = base;
        data["stale"] = false;
        crow::json::wvalue rates;
        bool anyStale = false;
        for (const auto& q : quotes) {
            bool s = false;
            double r = fx.rate(base, q, s);
            if (s) anyStale = true;
            rates[q] = r;
        }
        data["rates"] = std::move(rates);
        data["stale"] = anyStale;
        return jsonOk(std::move(data));
    });
}

}  // namespace routes