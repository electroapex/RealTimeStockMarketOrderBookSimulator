#include "trading/PortfolioService.hpp"
#include "trading/TradingService.hpp"

#include "matching/MatchingEngine.hpp"

#include "util/TimeUtil.hpp"

#include <algorithm>
#include <optional>

#include <sstream>
#include <string>

namespace trading {

namespace {
std::string sqlDouble(double v) {
    std::ostringstream s;
    s << v;
    return s.str();
}
}

PortfolioService::PortfolioService(database::Database& db, database::OrderRepository& orders,
                                 database::NotificationRepository& notifications,
                                 market::MarketDataService& marketData, FxRateService& fx,
                                 websocket::WebSocketManager& ws)
    : db_(db), orders_(orders), notifications_(notifications), marketData_(marketData), fx_(fx), ws_(ws) {}

void PortfolioService::ensureAccount(std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    // INSERT IGNORE keeps the single global demo account intact across restarts.
    db_.execute("INSERT IGNORE INTO demo_account (id, cash_balance, currency) VALUES (1, 0.0, 'USD')", error);
}

bool PortfolioService::applyTradeTx(const orderbook::Trade& trade, std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);

    // Duplicate guard: trade_id is unique in portfolio_transactions.
    std::vector<database::Row> rows;
    db_.query("SELECT 1 FROM portfolio_transactions WHERE trade_id = " + db_.quote(trade.id) + " LIMIT 1",
              rows, error);
    if (!error.empty()) return false;
    if (!rows.empty()) return true; // already processed

    auto buyerOrder = std::optional<orderbook::Order>();
    auto sellerOrder = std::optional<orderbook::Order>();
    orders_.findById(trade.buyerOrderId, buyerOrder, error);
    if (!error.empty()) return false;
    orders_.findById(trade.sellerOrderId, sellerOrder, error);
    if (!error.empty()) return false;

    const bool buyerIsUser = buyerOrder && buyerOrder->source == "user";
    const bool sellerIsUser = sellerOrder && sellerOrder->source == "user";
    if (!buyerIsUser && !sellerIsUser) return true; // bot-bot: ignore

    const std::string instCurrency = instrumentCurrency(trade.symbol);
    bool fxStale = false;
    const double toAccount = fx_.rate(instCurrency, "USD", fxStale);

    // Buyer side: account buys the base asset.
    if (buyerIsUser) {
        const double cost = trade.price * trade.quantity * toAccount;
        // update cash
        db_.execute("UPDATE demo_account SET cash_balance = cash_balance - " + sqlDouble(cost) +
                    ", updated_at = NOW(3) WHERE id = 1", error);
        if (!error.empty()) return false;
        // upsert holding
        std::vector<database::Row> hrows;
        db_.query("SELECT quantity, avg_price FROM holdings WHERE account_id = 1 AND symbol = " +
                  db_.quote(trade.symbol), hrows, error);
        if (!error.empty()) return false;
        double qty = trade.quantity;
        double avg = trade.price;
        if (!hrows.empty()) {
            double oldQty = std::stod(hrows[0][0]);
            double oldAvg = std::stod(hrows[0][1]);
            qty = oldQty + trade.quantity;
            avg = (oldAvg * oldQty + trade.price * trade.quantity) / qty;
        }
        double tp = buyerOrder ? buyerOrder->takeProfit : 0.0;
        double sl = buyerOrder ? buyerOrder->stopLoss : 0.0;
        std::ostringstream upsert;
        upsert << "INSERT INTO holdings (account_id, symbol, quantity, avg_price, take_profit, stop_loss, currency, updated_at) VALUES (1, "
               << db_.quote(trade.symbol) << ", " << sqlDouble(qty) << ", " << sqlDouble(avg) << ", "
               << sqlDouble(tp) << ", " << sqlDouble(sl) << ", " << db_.quote(instCurrency) << ", NOW(3)) "
               << "ON DUPLICATE KEY UPDATE quantity = VALUES(quantity), avg_price = VALUES(avg_price), "
               << "take_profit = VALUES(take_profit), stop_loss = VALUES(stop_loss), "
               << "currency = VALUES(currency), updated_at = VALUES(updated_at)";
        db_.execute(upsert.str(), error);
        if (!error.empty()) return false;
        // transaction record
        db_.execute("INSERT INTO portfolio_transactions (id, account_id, symbol, side, quantity, price, realized_pnl, currency, executed_at, trade_id) VALUES (" +
                    db_.quote(trade.id + "-B") + ", 1, " + db_.quote(trade.symbol) + ", 'buy', " + sqlDouble(trade.quantity) + ", " + sqlDouble(trade.price) +
                    ", 0, " + db_.quote(instCurrency) + ", NOW(3), " + db_.quote(trade.id) + ")", error);
        if (!error.empty()) return false;
    }

    // Seller side: account sells the base asset.
    if (sellerIsUser) {
        const double proceeds = trade.price * trade.quantity * toAccount;
        db_.execute("UPDATE demo_account SET cash_balance = cash_balance + " + sqlDouble(proceeds) +
                    ", updated_at = NOW(3) WHERE id = 1", error);
        if (!error.empty()) return false;
        // update holding
        std::vector<database::Row> hrows;
        db_.query("SELECT quantity, avg_price FROM holdings WHERE account_id = 1 AND symbol = " +
                  db_.quote(trade.symbol), hrows, error);
        if (!error.empty()) return false;
        double oldQty = 0.0, oldAvg = 0.0;
        if (!hrows.empty()) {
            oldQty = std::stod(hrows[0][0]);
            oldAvg = std::stod(hrows[0][1]);
        }
        double newQty = oldQty - trade.quantity;
        if (newQty < 0) newQty = 0;
        // Only the quantity that was actually held can realize a profit/loss.
        // Selling without a position (or more than held) must not book the
        // whole sale price as P&L.
        const double closedQty = oldQty > 0 ? std::min(static_cast<double>(trade.quantity), oldQty) : 0.0;
        double realized = (trade.price - oldAvg) * closedQty * toAccount;
        if (newQty <= 0.0) {
            db_.execute("DELETE FROM holdings WHERE account_id = 1 AND symbol = " + db_.quote(trade.symbol), error);
        } else {
            db_.execute("UPDATE holdings SET quantity = " + sqlDouble(newQty) + ", updated_at = NOW(3) WHERE account_id = 1 AND symbol = " +
                        db_.quote(trade.symbol), error);
        }
        if (!error.empty()) return false;
        db_.execute("INSERT INTO portfolio_transactions (id, account_id, symbol, side, quantity, price, realized_pnl, currency, executed_at, trade_id) VALUES (" +
                    db_.quote(trade.id + "-S") + ", 1, " + db_.quote(trade.symbol) + ", 'sell', " + sqlDouble(trade.quantity) + ", " + sqlDouble(trade.price) +
                    ", " + sqlDouble(realized) + ", " + db_.quote(instCurrency) + ", NOW(3), " + db_.quote(trade.id) + ")", error);
        if (!error.empty()) return false;
    }

    return true;
}

bool PortfolioService::addFunds(double amount, std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    db_.execute("UPDATE demo_account SET cash_balance = cash_balance + " + sqlDouble(amount) +
                ", net_deposits = net_deposits + " + sqlDouble(amount) +
                ", updated_at = NOW(3) WHERE id = 1", error);
    return error.empty();
}

PortfolioSnapshot PortfolioService::snapshot(const std::string& displayCurrency, std::string& error) {
    PortfolioSnapshot snap;
    snap.accountCurrency = "USD";
    // cash
    std::vector<database::Row> rows;
    db_.query("SELECT cash_balance, currency, net_deposits FROM demo_account WHERE id = 1", rows, error);
    if (!error.empty()) return snap;
    if (!rows.empty()) {
        snap.cashBalance = std::stod(rows[0][0]);
        snap.accountCurrency = rows[0][1];
        snap.netDeposits = std::stod(rows[0][2]);
    }
    // Realized P&L is booked automatically by applyTradeTx whenever a sell
    // closes (or reduces) a holding, so it is a running total, not a value
    // the user has to trigger.
    std::vector<database::Row> pnlRows;
    db_.query("SELECT COALESCE(SUM(realized_pnl), 0) FROM portfolio_transactions WHERE account_id = 1",
              pnlRows, error);
    if (!error.empty()) return snap;
    if (!pnlRows.empty()) snap.realizedPnl = std::stod(pnlRows[0][0]);
    // holdings
    std::vector<database::Row> hrows;
    db_.query("SELECT symbol, quantity, avg_price, take_profit, stop_loss, currency FROM holdings WHERE account_id = 1", hrows, error);
    if (!error.empty()) return snap;
    bool fxStale = false;
    for (const auto& r : hrows) {
        Holding h;
        h.symbol = r[0];
        h.quantity = std::stod(r[1]);
        h.avgPrice = std::stod(r[2]);
        h.takeProfit = std::stod(r[3]);
        h.stopLoss = std::stod(r[4]);
        h.currency = r[5];
        market::Quote q;
        if (marketData_.quote(h.symbol, q) && q.hasData) {
            h.marketPrice = q.price;
        } else if (marketData_.quote(h.symbol, q) && q.hasLastTrade) {
            h.marketPrice = q.lastTradePrice;
        }
        const double toDisplay = fx_.rate(h.currency, displayCurrency.empty() ? snap.accountCurrency : displayCurrency, fxStale);
        h.marketValue = h.quantity * h.marketPrice * toDisplay;
        const double cost = h.quantity * h.avgPrice * fx_.rate(h.currency, displayCurrency.empty() ? snap.accountCurrency : displayCurrency, fxStale);
        h.unrealizedPnl = h.marketValue - cost;
        snap.holdings.push_back(h);
        snap.totalValue += h.marketValue;
        snap.totalUnrealizedPnl += h.unrealizedPnl;
    }
    const double cashToDisplay = fx_.rate(snap.accountCurrency, displayCurrency.empty() ? snap.accountCurrency : displayCurrency, fxStale);
    snap.cashBalance *= cashToDisplay;
    snap.realizedPnl *= cashToDisplay;
    snap.netDeposits *= cashToDisplay;
    snap.totalValue += snap.cashBalance;
    snap.totalPnl = snap.totalValue - snap.netDeposits;
    snap.fxStale = fxStale;
    return snap;
}

std::vector<PnlEntry> PortfolioService::pnlHistory(int limit, std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (limit <= 0 || limit > 1000) limit = 200;
    std::vector<PnlEntry> entries;
    std::vector<database::Row> rows;
    db_.query("SELECT id, symbol, side, quantity, price, realized_pnl, currency, "
              "CAST(ROUND(UNIX_TIMESTAMP(executed_at) * 1000) AS SIGNED) "
              "FROM portfolio_transactions WHERE account_id = 1 AND side = 'sell' "
              "ORDER BY executed_at DESC, id DESC LIMIT " + std::to_string(limit),
              rows, error);
    if (!error.empty()) return entries;
    for (const auto& r : rows) {
        PnlEntry entry;
        entry.id = r[0];
        entry.symbol = r[1];
        entry.side = r[2];
        entry.quantity = std::stod(r[3]);
        entry.price = std::stod(r[4]);
        entry.realizedPnl = std::stod(r[5]);
        entry.currency = r[6];
        entry.executedAtMs = std::stoll(r[7]);
        entries.push_back(std::move(entry));
    }
    return entries;
}

void PortfolioService::refresh() {
    // no-op placeholder; snapshot recomputes on demand
}

void PortfolioService::autoClose(const std::string& symbol, double price, TradingService& trading) {
    std::unique_lock<std::mutex> lock(mutex_);
    std::vector<database::Row> rows;
    std::string error;
    db_.query("SELECT symbol, quantity, take_profit, stop_loss FROM holdings WHERE account_id = 1", rows, error);
    if (!error.empty()) return;

    // Determine if any TP/SL hit for the given symbol.
    // collect hits
    struct Hit { std::string symbol; double qty; std::string reason; };
    std::vector<Hit> hits;
    for (const auto& r : rows) {
        std::string sym = r[0];
        double qty = std::stod(r[1]);
        double tp = std::stod(r[2]);
        double sl = std::stod(r[3]);
        if (qty <= 0) continue;
        if (sym != symbol) continue;
        bool hit = false;
        std::string reason;
        if (tp > 0 && price >= tp) { hit = true; reason = "Take Profit level reached"; }
        if (sl > 0 && price <= sl) { hit = true; reason = "Stop Loss level reached"; }
        if (hit) hits.push_back({sym, qty, reason});
    }

    // No leverage/margin in this simulator: only TP/SL triggers an auto-close.
    // (Liquidating on equity <= 0 would sell every holding immediately.)

    lock.unlock();

    for (const auto& hit : hits) {
        orderbook::Order order;
        order.symbol = hit.symbol;
        order.side = "sell";
        order.type = "market";
        order.timeInForce = "GTC";
        order.quantity = static_cast<int>(hit.qty);
        order.source = "user";
        order.placedAtMs = util::nowMs();
        order.updatedAtMs = order.placedAtMs;
        matching::MatchResult result;
        std::string err;
        trading.place(order, price, result, err);
        // Notify TP/SL execution.
        const bool isTp = hit.reason.find("Take Profit") != std::string::npos;
        trading.notify(database::Database::defaultAccountId(),
            "trade", isTp ? "tp.triggered" : "sl.triggered",
            isTp ? "Take Profit Executed" : "Stop Loss Executed",
            "Your " + hit.symbol + " position has been automatically closed because the " +
                (isTp ? "Take Profit" : "Stop Loss") + " level was reached.",
            hit.symbol, result.trades.empty() ? "" : result.trades.front().id);
        if (result.trades.empty()) {
            // balance notification for the closure
        }
    }
}

double PortfolioService::convert(double amount, const std::string& from, const std::string& to) const {
    bool stale = false;
    return amount * fx_.rate(from, to, stale);
}

std::string PortfolioService::instrumentCurrency(const std::string& symbol) const {
    for (const auto& inst : marketData_.instruments()) {
        if (inst.symbol == symbol) return inst.currency.empty() ? "USD" : inst.currency;
    }
    return "USD";
}

}  // namespace trading