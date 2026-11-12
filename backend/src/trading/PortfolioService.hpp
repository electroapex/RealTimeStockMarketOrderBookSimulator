#pragma once

#include "database/connection/Database.hpp"
#include "database/repositories/notification/NotificationRepository.hpp"
#include "database/repositories/order/OrderRepository.hpp"
#include "market/MarketData.hpp"
#include "orderbook/Order.hpp"
#include "trading/FxRateService.hpp"
#include "websocket/WebSocketManager.hpp"

#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace trading {
class TradingService;

struct Holding {
    std::string symbol;
    std::string currency;   // instrument currency
    double quantity = 0.0;
    double avgPrice = 0.0;
    double takeProfit = 0.0;
    double stopLoss = 0.0;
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
    double realizedPnl = 0.0;   // booked P&L from closing trades (account currency)
    double netDeposits = 0.0;   // money added through POST /api/portfolio/funds
    double totalPnl = 0.0;      // totalValue - netDeposits
    bool fxStale = false;
};

/** One realized-P&L event (the sell side of a trade). */
struct PnlEntry {
    std::string id;
    std::string symbol;
    std::string side;
    double quantity = 0.0;
    double price = 0.0;
    double realizedPnl = 0.0;   // account currency (USD)
    std::string currency;
    long long executedAtMs = 0;
};

/** All-time realized-P&L statistics (computed over every sell, not just the page). */
struct PnlSummary {
    int closedTrades = 0;       // sell events that reduced a holding
    int wins = 0;
    int losses = 0;
    int flat = 0;
    double winRate = 0.0;       // wins / (wins + losses) * 100, break-even excluded
    double realizedPnl = 0.0;   // net (gross profit + gross loss)
    double grossProfit = 0.0;   // sum of positive sells
    double grossLoss = 0.0;     // sum of negative sells (<= 0)
    double avgWin = 0.0;        // average positive sell
    double avgLoss = 0.0;       // average negative sell (<= 0)
    double bestTrade = 0.0;
    double worstTrade = 0.0;
    double profitFactor = 0.0;  // gross profit / |gross loss|, 0 when there is no loss
};

/** Realized P&L grouped by symbol. */
struct PnlSymbol {
    std::string symbol;
    int sells = 0;
    int wins = 0;
    int losses = 0;
    double realizedPnl = 0.0;
};

/** Everything the P&L tab needs: recent events plus all-time statistics. */
struct PnlReport {
    std::vector<PnlEntry> entries;
    PnlSummary summary;
    std::vector<PnlSymbol> symbols;
};

class PortfolioService {
public:
    PortfolioService(database::Database& db, database::OrderRepository& orders,
                     database::NotificationRepository& notifications,
                     market::MarketDataService& marketData, FxRateService& fx,
                     websocket::WebSocketManager& ws);

    /** Create the single global demo account if it does not exist. */
    void ensureAccount(std::string& error);

    /** Apply one executed trade inside an already-open DB transaction. */
    bool applyTradeTx(const orderbook::Trade& trade, std::string& error);

    /** Add virtual funds to the demo account. */
    bool addFunds(double amount, std::string& error);

    /** Build a snapshot (converts to displayCurrency when provided). */
    PortfolioSnapshot snapshot(const std::string& displayCurrency, std::string& error);

    /** Realized-P&L events (sells only, newest first) plus all-time statistics. */
    PnlReport pnlReport(int limit, std::string& error);

    /** Recompute unrealized P&L from current quotes. */
    void refresh();

    /** Auto-close holdings whose TP/SL is hit by `price`; liquidate all if equity <= 0. */
    void autoClose(const std::string& symbol, double price, TradingService& trading);

private:
    double convert(double amount, const std::string& from, const std::string& to) const;
    std::string instrumentCurrency(const std::string& symbol) const;

    database::Database& db_;
    database::OrderRepository& orders_;
    database::NotificationRepository& notifications_;
    market::MarketDataService& marketData_;
    FxRateService& fx_;
    websocket::WebSocketManager& ws_;

    mutable std::mutex mutex_;
};

}  // namespace trading