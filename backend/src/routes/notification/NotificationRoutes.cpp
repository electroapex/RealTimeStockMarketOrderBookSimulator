#include "routes/notification/NotificationRoutes.hpp"

#include "serialization/Json.hpp"
#include "util/TimeUtil.hpp"

#include <string>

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

crow::json::wvalue notifToJson(const database::Notification& n) {
    crow::json::wvalue j;
    j["id"] = n.id;
    j["title"] = n.title;
    j["message"] = n.message;
    j["category"] = n.category;
    j["eventType"] = n.eventType;
    j["relatedSymbol"] = n.relatedSymbol;
    j["relatedTradeId"] = n.relatedTradeId;
    j["isRead"] = n.isRead;
    j["createdAt"] = util::toIso8601(n.createdAtMs);
    j["createdAtMs"] = n.createdAtMs;
    return j;
}

crow::json::wvalue alertToJson(const database::PriceAlert& a) {
    crow::json::wvalue j;
    j["id"] = a.id;
    j["symbol"] = a.symbol;
    j["targetPrice"] = a.targetPrice;
    j["direction"] = a.direction;
    j["triggered"] = a.triggered;
    j["createdAt"] = util::toIso8601(a.createdAtMs);
    return j;
}

}  // namespace

void NotificationRoutes::registerRoutes(crow::SimpleApp& app,
                                       database::Database& db,
                                       database::NotificationRepository& notifications,
                                       database::PriceAlertRepository& priceAlerts,
                                       websocket::WebSocketManager& ws) {
    CROW_ROUTE(app, "/api/notifications").methods("GET"_method)
    ([&notifications](const crow::request& req) {
        int accountId = database::Database::defaultAccountId();
        std::string category = req.url_params.get("category") ? req.url_params.get("category") : "";
        bool unreadOnly = req.url_params.get("unread") && std::string(req.url_params.get("unread")) == "1";
        long long limit = 50, offset = 0;
        if (req.url_params.get("limit")) limit = std::stoll(req.url_params.get("limit"));
        if (req.url_params.get("offset")) offset = std::stoll(req.url_params.get("offset"));
        if (limit < 1) limit = 50;
        if (limit > 200) limit = 200;
        std::vector<database::Notification> list;
        std::string err;
        if (!notifications.findAll(accountId, list, static_cast<std::size_t>(limit),
                                  static_cast<std::size_t>(offset), category, unreadOnly, err))
            return error(500, "database error: " + err);
        long long unread = 0;
        notifications.countUnread(accountId, unread, err);
        crow::json::wvalue::list arr;
        for (const auto& n : list) arr.push_back(notifToJson(n));
        crow::json::wvalue data;
        data["notifications"] = crow::json::wvalue(std::move(arr));
        data["unreadCount"] = unread;
        return ok(std::move(data));
    });

    CROW_ROUTE(app, "/api/notifications/<string>/read").methods("POST"_method)
    ([&notifications](const std::string& id) {
        std::string err;
        if (!notifications.markRead(id, database::Database::defaultAccountId(), err))
            return error(500, "database error: " + err);
        return ok(crow::json::wvalue{});
    });

    CROW_ROUTE(app, "/api/notifications/read-all").methods("POST"_method)
    ([&notifications]() {
        std::string err;
        if (!notifications.markAllRead(database::Database::defaultAccountId(), err))
            return error(500, "database error: " + err);
        return ok(crow::json::wvalue{});
    });

    CROW_ROUTE(app, "/api/notifications/<string>").methods("DELETE"_method)
    ([&notifications](const std::string& id) {
        std::string err;
        if (!notifications.remove(id, database::Database::defaultAccountId(), err))
            return error(500, "database error: " + err);
        return ok(crow::json::wvalue{});
    });

    CROW_ROUTE(app, "/api/notifications/clear").methods("POST"_method)
    ([&notifications]() {
        std::string err;
        if (!notifications.removeAll(database::Database::defaultAccountId(), err))
            return error(500, "database error: " + err);
        return ok(crow::json::wvalue{});
    });

    // Price alerts
    CROW_ROUTE(app, "/api/price-alerts").methods("GET"_method)
    ([&priceAlerts]() {
        std::vector<database::PriceAlert> list;
        std::string err;
        if (!priceAlerts.findAll(database::Database::defaultAccountId(), list, err))
            return error(500, "database error: " + err);
        crow::json::wvalue::list arr;
        for (const auto& a : list) arr.push_back(alertToJson(a));
        crow::json::wvalue data;
        data["alerts"] = crow::json::wvalue(std::move(arr));
        return ok(std::move(data));
    });

    CROW_ROUTE(app, "/api/price-alerts").methods("POST"_method)
    ([&priceAlerts](const crow::request& req) {
        auto body = crow::json::load(req.body);
        if (!body) return error(400, "invalid JSON");
        if (!body.has("symbol") || !body.has("targetPrice") || !body.has("direction"))
            return error(400, "symbol, targetPrice and direction are required");
        std::string dir = body["direction"].s();
        if (dir != "above" && dir != "below") return error(400, "direction must be above or below");
        long long num = 0;
        std::string err;
        if (!priceAlerts.maxIdNumber(num, err)) return error(500, "database error: " + err);
        ++num;
        database::PriceAlert a;
        a.id = "ALT-" + std::to_string(num);
        a.accountId = database::Database::defaultAccountId();
        a.symbol = body["symbol"].s();
        a.targetPrice = body["targetPrice"].d();
        a.direction = dir;
        a.triggered = false;
        a.createdAtMs = util::nowMs();
        if (!priceAlerts.save(a, err)) return error(500, "database error: " + err);
        return ok(alertToJson(a));
    });

    CROW_ROUTE(app, "/api/price-alerts/<string>").methods("DELETE"_method)
    ([&priceAlerts](const std::string& id) {
        std::string err;
        if (!priceAlerts.remove(id, database::Database::defaultAccountId(), err))
            return error(500, "database error: " + err);
        return ok(crow::json::wvalue{});
    });
}

}  // namespace routes