#include "trading/TradingService.hpp"

#include "util/TimeUtil.hpp"

#include "serialization/Json.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace trading {

namespace {

/** Number of price levels the market maker quotes on each side. */
constexpr int kLiquidityLevels = 3;

/** Base size of the nearest level; deeper levels are smaller. */
constexpr int kLiquidityQuantity = 100;

double roundCents(double value) { return std::round(value * 100.0) / 100.0; }

bool isOpenOrder(const orderbook::Order& order) {
    return (order.status == "pending" || order.status == "partially_filled") &&
           order.filled < order.quantity;
}

}  // namespace

bool TradingService::persist(const matching::MatchResult& result, std::string& error) {
    // Orders first (trades reference them by foreign key), then trades, one transaction.
    return db_.transaction([&](std::string& err) {
        for (const auto& order : result.changed) {
            if (!orders_.save(order, err)) return false;
        }
        for (const auto& trade : result.trades) {
            if (!trades_.insert(trade, err)) return false;
        }
        for (const auto& trade : result.trades) {
            if (!portfolio_.applyTradeTx(trade, err)) return false;
        }
        return true;
    }, error);
}

void TradingService::publish(const matching::MatchResult& result) {
    for (const auto& trade : result.trades) ws_.broadcast("trade.executed", serialization::tradeToJson(trade));
    for (const auto& order : result.changed) ws_.broadcast("order.update", serialization::orderToJson(order));
    ws_.broadcast("orderbook.update", serialization::bookToJson(engine_.snapshot(result.order.symbol)));
    // Executed trades update lastTradePrice only; the reference price remains
    // owned by the historical market-data source. The price event
    // uses virtual time during replay, while trade.executed keeps wall clock.
    for (const auto& trade : result.trades) {
        market::Quote updated = marketData_.recordTrade(trade.symbol, trade.price, trade.executedAtMs);
        if (updated.hasData || updated.hasLastTrade) {
            ws_.broadcastAt("market.price_update", marketData_.eventTimestampMs(),
                            serialization::quoteToJson(updated, marketData_.status()));
        }
    }
    if (!result.trades.empty()) {
        std::string err;
        auto snap = portfolio_.snapshot("USD", err);
        if (err.empty()) {
            crow::json::wvalue data;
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
            ws_.broadcast("portfolio.update", std::move(data));
        }
    }
}

matching::Outcome TradingService::place(const orderbook::Order& order, double currentPrice,
                                        matching::MatchResult& result, std::string& error) {
    // Capture previous cash for balance notification.
    std::string err;
    auto beforeSnap = portfolio_.snapshot("USD", err);
    double prevCash = beforeSnap.cashBalance;
    (void)err;

    auto outcome = engine_.submitOrder(order, [this](const matching::MatchResult& r, std::string& e) {
        return persist(r, e);
    }, result, error);
    if (outcome != matching::Outcome::Ok) {
        if (order.source != "bot") {
            notify(database::Database::defaultAccountId(), "trade", "order.rejected",
                   "Order Rejected", "Your " + order.side + " order for " + order.symbol +
                       " was rejected: " + error, order.symbol, "");
        }
        return outcome;
    }
    publish(result);

    // Order placed successfully. Market-maker (bot) orders are silent.
    if (order.source != "bot") {
        notify(database::Database::defaultAccountId(), "trade", "order.placed",
               "Order Placed", "Your " + order.side + " " + order.type + " order for " + order.symbol +
                   " has been placed.", order.symbol, result.order.id);
    }

    // Trade executed notifications + balance change. Market-maker (bot) orders
    // are silent so they don't spam the notification centre.
    auto afterSnap = portfolio_.snapshot("USD", err);
    double currCash = afterSnap.cashBalance;
    if (order.source != "bot") {
        for (const auto& trade : result.trades) {
            const bool isBuy = trade.takerSide == "buy";
            notify(database::Database::defaultAccountId(), "trade",
                   isBuy ? "trade.executed.buy" : "trade.executed.sell",
                   isBuy ? "Buy Order Executed" : "Sell Order Executed",
                   "Your " + std::string(isBuy ? "BUY" : "SELL") + " order for " + trade.symbol +
                       " has been executed at " + std::to_string(trade.price) + ".",
                   trade.symbol, trade.id);
        }
        if (!result.trades.empty()) {
            double change = currCash - prevCash;
            std::string reason = result.trades.front().takerSide == "buy" ? "BUY trade execution" : "SELL trade execution";
            std::ostringstream msg;
            msg << "Your account balance has been updated.\n"
                << "Previous Balance: " << prevCash << "\n"
                << "Current Balance: " << currCash << "\n"
                << "Change: " << (change >= 0 ? "+" : "") << change << "\n"
                << "Reason: " << reason;
            notify(database::Database::defaultAccountId(), "account", "balance.updated",
                   "Account Balance Updated", msg.str(), result.trades.front().symbol, result.trades.front().id);
        }
    }

    // A trade is itself a price move, so it can reach a waiting stop order.
    double stopPrice = currentPrice;
    if (!result.trades.empty()) stopPrice = result.trades.back().price;
    if (stopPrice > 0) onPrice(order.symbol, stopPrice);
    return outcome;
}

void TradingService::ensureLiquidity(const std::string& symbol, double referencePrice) {
    if (referencePrice <= 0.0) return;

    std::lock_guard<std::mutex> lock(liquidityMutex_);
    LiquidityState& state = liquidity_[symbol];

    int openCount = 0;
    for (const auto& id : state.orderIds) {
        auto order = engine_.getOrder(id);
        if (order && isOpenOrder(*order)) ++openCount;
    }

    const double tick = std::max(0.01, roundCents(referencePrice * 0.0002));
    const double moveThreshold = std::max(tick, referencePrice * 0.002);
    const bool moved = state.lastPrice > 0.0 &&
                       std::fabs(referencePrice - state.lastPrice) >= moveThreshold;
    if (openCount >= kLiquidityLevels * 2 && !moved) return;

    // Quotes were consumed or the price moved: withdraw the remainder and
    // re-seed around the current price so the book stays two-sided.
    for (const auto& id : state.orderIds) {
        matching::MatchResult ignoredResult;
        std::string ignoredError;
        cancel(id, ignoredResult, ignoredError);
    }
    state.orderIds.clear();

    auto book = engine_.snapshot(symbol);
    const double bestBid = book.bids.empty() ? 0.0 : book.bids.front().first;
    const double bestAsk = book.asks.empty() ? 0.0 : book.asks.front().first;

    double bid = roundCents(referencePrice - tick);
    double ask = roundCents(referencePrice + tick);
    // Never cross an existing (user) order.
    if (bestAsk > 0.0 && bid >= bestAsk) bid = roundCents(bestAsk - tick);
    if (bestBid > 0.0 && ask <= bestBid) ask = roundCents(bestBid + tick);

    for (int level = 0; level < kLiquidityLevels; ++level) {
        const int quantity = std::max(10, kLiquidityQuantity - level * 25);
        const double levelBid = roundCents(bid - level * 2.0 * tick);
        const double levelAsk = roundCents(ask + level * 2.0 * tick);

        if (levelBid > 0.0 && (bestAsk <= 0.0 || levelBid < bestAsk)) {
            orderbook::Order order;
            order.symbol = symbol;
            order.side = "buy";
            order.type = "limit";
            order.timeInForce = "GTC";
            order.price = levelBid;
            order.quantity = quantity;
            order.source = "bot";
            matching::MatchResult result;
            std::string error;
            if (place(order, 0.0, result, error) == matching::Outcome::Ok) {
                state.orderIds.push_back(result.order.id);
            }
        }
        if (levelAsk > 0.0 && (bestBid <= 0.0 || levelAsk > bestBid)) {
            orderbook::Order order;
            order.symbol = symbol;
            order.side = "sell";
            order.type = "limit";
            order.timeInForce = "GTC";
            order.price = levelAsk;
            order.quantity = quantity;
            order.source = "bot";
            matching::MatchResult result;
            std::string error;
            if (place(order, 0.0, result, error) == matching::Outcome::Ok) {
                state.orderIds.push_back(result.order.id);
            }
        }
    }
    state.lastPrice = referencePrice;
}

matching::Outcome TradingService::cancel(const std::string& id, matching::MatchResult& result, std::string& error) {
    auto outcome = engine_.cancelOrder(id, [this](const matching::MatchResult& r, std::string& e) {
        return persist(r, e);
    }, result, error);
    if (outcome == matching::Outcome::Ok) {
        publish(result);
        if (result.order.source != "bot") {
            notify(database::Database::defaultAccountId(), "trade", "order.cancelled",
                   "Order Cancelled", "Your order " + id + " has been cancelled.", result.order.symbol, "");
        }
    }
    return outcome;
}

int TradingService::onPrice(const std::string& symbol, double price) {
    int activated = 0;
    for (int guard = 0; guard < 1000; ++guard) {
        matching::MatchResult result;
        std::string error;
        auto outcome = engine_.activateStop(symbol, price, [this](const matching::MatchResult& r, std::string& e) {
            return persist(r, e);
        }, result, error);
        if (outcome != matching::Outcome::Ok) break;  // NotFound: nothing left; PersistFailed: retry next tick
        publish(result);
        ++activated;
    }
    portfolio_.autoClose(symbol, price, *this);
    return activated;
}



void TradingService::notify(int accountId, const std::string& category, const std::string& eventType,
                            const std::string& title, const std::string& message,
                            const std::string& symbol, const std::string& tradeId) {
    // Dedup: skip if an identical event was recorded very recently.
    std::string error;
    if (notifications_.existsDuplicate(accountId, eventType, tradeId, 3000, error)) return;
    // Generate id
    long long num = 0;
    if (!notifications_.maxIdNumber(num, error)) return;
    ++num;
    database::Notification n;
    n.id = "NTF-" + std::to_string(num);
    n.accountId = accountId;
    n.title = title;
    n.message = message;
    n.category = category;
    n.eventType = eventType;
    n.relatedSymbol = symbol;
    n.relatedTradeId = tradeId;
    n.isRead = false;
    n.createdAtMs = util::nowMs();
    if (!notifications_.save(n, error)) return;
    // Broadcast via WebSocket
    crow::json::wvalue data;
    data["id"] = n.id;
    data["title"] = n.title;
    data["message"] = n.message;
    data["category"] = n.category;
    data["eventType"] = n.eventType;
    data["relatedSymbol"] = n.relatedSymbol;
    data["relatedTradeId"] = n.relatedTradeId;
    data["isRead"] = n.isRead;
    data["createdAt"] = util::toIso8601(n.createdAtMs);
    data["createdAtMs"] = n.createdAtMs;
    ws_.broadcast("notification.created", std::move(data));
}


}  // namespace trading
