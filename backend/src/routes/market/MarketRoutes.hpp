/**
 * @file MarketRoutes.hpp
 *
 * Market-data REST endpoints.
 */

#pragma once

#include "database/repositories/trade/TradeRepository.hpp"
#include "market/MarketData.hpp"

#include <crow.h>

namespace routes {

/**
 * @brief Registers /api/market/status, /instruments, /quotes, /price/<symbol>
 *        and /history/<symbol>.
 *
 * Quotes come from the MarketDataService (historical replay or labelled
 * simulation); "volume" is the volume executed in this simulator today
 * (UTC), computed from the trades table. `/history` returns reference-price
 * points by default; with `timeframe`/`from`/`to` it returns aggregated
 * candles from the historical store, clipped to the current replay position.
 */
class MarketRoutes {
public:
    static void registerRoutes(crow::SimpleApp& app, market::MarketDataService& marketData,
                               database::TradeRepository& tradeRepo);
};

}  // namespace routes
