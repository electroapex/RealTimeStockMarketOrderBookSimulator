/**
 * @file Json.cpp
 *
 * Implementation of the shared JSON serialisation helpers.
 */

#include "serialization/Json.hpp"

#include "util/TimeUtil.hpp"

namespace serialization {

namespace {

crow::json::wvalue levelsToJson(const std::vector<std::pair<double, int>>& levels) {
    crow::json::wvalue::list list;
    for (const auto& level : levels) {
        crow::json::wvalue item;
        item["price"] = level.first;
        item["quantity"] = level.second;
        list.push_back(std::move(item));
    }
    return crow::json::wvalue(std::move(list));
}

}  // namespace

crow::json::wvalue orderToJson(const orderbook::Order& o) {
    crow::json::wvalue j;
    j["id"] = o.id;
    j["symbol"] = o.symbol;
    j["side"] = o.side;
    j["type"] = o.type;
    j["timeInForce"] = o.timeInForce;
    j["price"] = o.price;
    if (o.triggerPrice > 0) j["triggerPrice"] = o.triggerPrice;
    if (o.takeProfit > 0) j["takeProfit"] = o.takeProfit;
    if (o.stopLoss > 0) j["stopLoss"] = o.stopLoss;
    j["triggered"] = o.triggered;
    j["source"] = o.source;
    j["quantity"] = o.quantity;
    j["filled"] = o.filled;
    j["remaining"] = o.quantity - o.filled;
    j["status"] = o.status;
    if (o.filled > 0) j["avgPrice"] = o.executedValue / o.filled;
    j["placedAt"] = util::toIso8601(o.placedAtMs);
    j["updatedAt"] = util::toIso8601(o.updatedAtMs);
    return j;
}

crow::json::wvalue tradeToJson(const orderbook::Trade& t) {
    crow::json::wvalue j;
    j["id"] = t.id;
    j["symbol"] = t.symbol;
    j["price"] = t.price;
    j["quantity"] = t.quantity;
    j["buyerOrderId"] = t.buyerOrderId;
    j["sellerOrderId"] = t.sellerOrderId;
    j["takerSide"] = t.takerSide;
    j["executedAt"] = util::toIso8601(t.executedAtMs);
    return j;
}

crow::json::wvalue bookToJson(const matching::BookSnapshot& book) {
    crow::json::wvalue j;
    j["symbol"] = book.symbol;
    j["bids"] = levelsToJson(book.bids);
    j["asks"] = levelsToJson(book.asks);
    if (!book.bids.empty()) j["bestBid"] = book.bids.front().first;
    if (!book.asks.empty()) j["bestAsk"] = book.asks.front().first;
    if (!book.bids.empty() && !book.asks.empty()) {
        j["spread"] = book.asks.front().first - book.bids.front().first;
        j["midPrice"] = (book.asks.front().first + book.bids.front().first) / 2.0;
    }
    return j;
}

crow::json::wvalue statusToJson(const market::Status& s) {
    crow::json::wvalue j;
    j["mode"] = s.mode;
    j["provider"] = s.provider;
    j["description"] = s.description;
    j["stale"] = s.stale;
    if (!s.note.empty()) j["note"] = s.note;
    if (!s.lastError.empty()) j["lastError"] = s.lastError;
    if (s.lastUpdateMs > 0) j["lastUpdate"] = util::toIso8601(s.lastUpdateMs);
    return j;
}

crow::json::wvalue quoteToJson(const market::Quote& q, const market::Status& status) {
    crow::json::wvalue j;
    j["symbol"] = q.symbol;
    j["source"] = status.mode;
    if (q.hasData) {
        j["price"] = q.price;
        j["previousClose"] = q.previousClose;
        j["open"] = q.open;
        j["high"] = q.high;
        j["low"] = q.low;
        j["change"] = q.change;
        j["changePercent"] = q.changePercent;
        j["quoteTime"] = util::toIso8601(q.quoteTimeMs);
    }
    // Additive fields: the reference `price` above is historical market data,
    // while `lastTradePrice` is the latest matched order.
    if (q.hasLastTrade) {
        j["hasLastTrade"] = true;
        j["lastTradePrice"] = q.lastTradePrice;
        j["lastTradeTime"] = util::toIso8601(q.lastTradeTimeMs);
        j["lastTradeTimeMs"] = q.lastTradeTimeMs;
    }
    return j;
}

crow::json::wvalue candleToJson(const market::Candle& candle) {
    crow::json::wvalue j;
    j["timestampMs"] = candle.timestampMs;
    j["time"] = util::toIso8601(candle.timestampMs);
    j["open"] = candle.open;
    j["high"] = candle.high;
    j["low"] = candle.low;
    j["close"] = candle.close;
    j["volume"] = candle.volume;
    return j;
}

crow::json::wvalue replayStatusToJson(const market::ReplayStatus& s) {
    crow::json::wvalue j;
    j["available"] = s.available;
    j["mode"] = "historical";
    j["state"] = s.state;
    j["speed"] = s.speed;
    j["startTimeMs"] = s.startTimeMs;
    j["endTimeMs"] = s.endTimeMs;
    j["virtualTimeMs"] = s.virtualTimeMs;
    j["positionMs"] = s.positionMs;
    j["totalDurationMs"] = s.totalDurationMs;
    j["totalCandles"] = s.totalCandles;
    if (s.startTimeMs > 0) j["startTime"] = util::toIso8601(s.startTimeMs);
    if (s.endTimeMs > 0) j["endTime"] = util::toIso8601(s.endTimeMs);
    if (s.virtualTimeMs > 0) j["virtualTime"] = util::toIso8601(s.virtualTimeMs);

    crow::json::wvalue::list instruments;
    for (const auto& symbol : s.instruments) instruments.emplace_back(symbol);
    j["instruments"] = crow::json::wvalue(std::move(instruments));

    crow::json::wvalue stats;
    stats["candlesProcessed"] = s.stats.candlesProcessed;
    stats["heapInsertions"] = s.stats.heapInsertions;
    stats["heapRemovals"] = s.stats.heapRemovals;
    stats["timestampSearches"] = s.stats.timestampSearches;
    stats["lowerBoundComparisons"] = s.stats.lowerBoundComparisons;
    stats["activeInstruments"] = s.stats.activeInstruments;
    stats["heapSize"] = s.stats.heapSize;
    j["stats"] = std::move(stats);
    return j;
}

}  // namespace serialization
