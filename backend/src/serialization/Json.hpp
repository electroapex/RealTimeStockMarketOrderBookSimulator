/**
 * @file Json.hpp
 *
 * JSON shapes shared by the REST API and the WebSocket feed, so a client
 * sees the same object for an order/trade/quote no matter how it arrived.
 * Every timestamp is an ISO-8601 UTC string ending in "Z".
 */

#pragma once

#include "market/MarketData.hpp"
#include "market/ReplayEngine.hpp"
#include "matching/MatchingEngine.hpp"
#include "orderbook/Order.hpp"

#include <crow.h>

namespace serialization {

crow::json::wvalue orderToJson(const orderbook::Order& order);
crow::json::wvalue tradeToJson(const orderbook::Trade& trade);

/** Depth snapshot with best bid/ask, spread and mid price (null when a side is empty). */
crow::json::wvalue bookToJson(const matching::BookSnapshot& book);

/** Quote as served to clients; `price` and friends are null until a quote exists. */
crow::json::wvalue quoteToJson(const market::Quote& quote, const market::Status& status);

crow::json::wvalue statusToJson(const market::Status& status);

/** One OHLCV candle. `time` is the bar opening time; `timestampMs` is the same value. */
crow::json::wvalue candleToJson(const market::Candle& candle);

/** Replay state, virtual clock and accurate DSA statistics. */
crow::json::wvalue replayStatusToJson(const market::ReplayStatus& status);

}  // namespace serialization
