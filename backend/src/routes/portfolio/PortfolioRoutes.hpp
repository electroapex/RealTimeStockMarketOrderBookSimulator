#pragma once

#include "market/MarketData.hpp"
#include "trading/PortfolioService.hpp"
#include "trading/FxRateService.hpp"

#include <crow.h>

namespace routes {

class PortfolioRoutes {
public:
    static void registerRoutes(crow::SimpleApp& app, trading::PortfolioService& portfolio,
                               trading::FxRateService& fx, market::MarketDataService& marketData);
};

}  // namespace routes