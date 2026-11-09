#pragma once

#include "database/connection/Database.hpp"
#include "database/repositories/order/OrderRepository.hpp"
#include "market/MarketData.hpp"
#include "orderbook/Order.hpp"
#include "trading/FxRateService.hpp"

#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace trading {

struct Holding {
    std::string symbol;
    std::string currency;   // instrument currency
    double quantity = 0.0;
    double avgPrice = 0.0;
    double marketPrice = 0.0;
    double marketValue = 0.0;   // in account currency
    double unrealizedPnl = 0.0; // in account currency
};

struct PortfolioSnapshot {
    std::string accountCurrency = "USD";
    double cashBalance = 0.0;
    std::vector<Holding> holdings;
    double totalValue = 0.0;    // cash + holdings market value
    double totalUnrealizedPnl = 0.0;
    bool fxStale = false;
};

class PortfolioService {
public:
    PortfolioService(database::Database& db, database::OrderRepository& orders,
                     market::MarketDataService& marketData, FxRateService& fx);

    /** Create the single global demo account if it does not exist. */
    void ensureAccount(std::string& error);

    /** Apply one executed trade inside an already-open DB transaction. */
    bool applyTradeTx(const orderbook::Trade& trade, std::string& error);

    /** Add virtual funds to the demo account. */
    bool addFunds(double amount, std::string& error);

    /** Build a snapshot (converts to displayCurrency when provided). */
    PortfolioSnapshot snapshot(const std::string& displayCurrency, std::string& error);

    /** Recompute unrealized P&L from current quotes. */
    void refresh();

private:
    double convert(double amount, const std::string& from, const std::string& to) const;
    std::string instrumentCurrency(const std::string& symbol) const;

    database::Database& db_;
    database::OrderRepository& orders_;
    market::MarketDataService& marketData_;
    FxRateService& fx_;

    mutable std::mutex mutex_;
};

}  // namespace trading