#include "routes/portfolio/PortfolioRoutes.hpp"

#include "serialization/Json.hpp"
#include "util/TimeUtil.hpp"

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
        data["realizedPnl"] = snap.realizedPnl;
        data["netDeposits"] = snap.netDeposits;
        data["totalPnl"] = snap.totalPnl;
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

    CROW_ROUTE(app, "/api/portfolio/pnl-history").methods("GET"_method)
    ([&portfolio](const crow::request& req) {
        int limit = 200;
        const char* limitParam = req.url_params.get("limit");
        if (limitParam != nullptr) {
            try { limit = std::stoi(limitParam); } catch (...) { limit = 200; }
        }
        std::string error;
        auto report = portfolio.pnlReport(limit, error);
        if (!error.empty()) return jsonErr(503, error);

        crow::json::wvalue::list list;
        for (const auto& e : report.entries) {
            crow::json::wvalue item;
            item["id"] = e.id;
            item["symbol"] = e.symbol;
            item["side"] = e.side;
            item["quantity"] = e.quantity;
            item["price"] = e.price;
            item["realizedPnl"] = e.realizedPnl;
            item["currency"] = e.currency;
            item["executedAtMs"] = e.executedAtMs;
            item["executedAt"] = util::toIso8601(e.executedAtMs);
            list.push_back(std::move(item));
        }
        crow::json::wvalue::list symbolList;
        for (const auto& s : report.symbols) {
            crow::json::wvalue item;
            item["symbol"] = s.symbol;
            item["sells"] = s.sells;
            item["wins"] = s.wins;
            item["losses"] = s.losses;
            item["realizedPnl"] = s.realizedPnl;
            symbolList.push_back(std::move(item));
        }
        crow::json::wvalue data;
        data["entries"] = crow::json::wvalue(std::move(list));
        data["symbols"] = crow::json::wvalue(std::move(symbolList));
        crow::json::wvalue summary;
        summary["accountCurrency"] = "USD";
        summary["realizedPnl"] = report.summary.realizedPnl;
        summary["wins"] = report.summary.wins;
        summary["losses"] = report.summary.losses;
        summary["flat"] = report.summary.flat;
        summary["closedTrades"] = report.summary.closedTrades;
        summary["winRate"] = report.summary.winRate;
        summary["hasDecidedTrades"] = (report.summary.wins + report.summary.losses) > 0;
        summary["grossProfit"] = report.summary.grossProfit;
        summary["grossLoss"] = report.summary.grossLoss;
        summary["avgWin"] = report.summary.avgWin;
        summary["avgLoss"] = report.summary.avgLoss;
        summary["bestTrade"] = report.summary.bestTrade;
        summary["worstTrade"] = report.summary.worstTrade;
        summary["profitFactor"] = report.summary.profitFactor;
        data["summary"] = std::move(summary);
        return jsonOk(std::move(data));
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