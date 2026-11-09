#include "trading/PortfolioService.hpp"

#include "util/TimeUtil.hpp"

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
                                 market::MarketDataService& marketData, FxRateService& fx)
    : db_(db), orders_(orders), marketData_(marketData), fx_(fx) {}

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
        std::ostringstream upsert;
        upsert << "INSERT INTO holdings (account_id, symbol, quantity, avg_price, currency, updated_at) VALUES (1, "
               << db_.quote(trade.symbol) << ", " << sqlDouble(qty) << ", " << sqlDouble(avg) << ", "
               << db_.quote(instCurrency) << ", NOW(3)) "
               << "ON DUPLICATE KEY UPDATE quantity = VALUES(quantity), avg_price = VALUES(avg_price), "
               << "currency = VALUES(currency), updated_at = VALUES(updated_at)";
        db_.execute(upsert.str(), error);
        if (!error.empty()) return false;
        // transaction record
        db_.execute("INSERT INTO portfolio_transactions (account_id, symbol, side, quantity, price, realized_pnl, currency, executed_at, trade_id) VALUES (1, " +
                    db_.quote(trade.symbol) + ", 'buy', " + sqlDouble(trade.quantity) + ", " + sqlDouble(trade.price) +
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
        double realized = (trade.price - oldAvg) * trade.quantity * toAccount;
        if (newQty <= 0.0) {
            db_.execute("DELETE FROM holdings WHERE account_id = 1 AND symbol = " + db_.quote(trade.symbol), error);
        } else {
            db_.execute("UPDATE holdings SET quantity = " + sqlDouble(newQty) + ", updated_at = NOW(3) WHERE account_id = 1 AND symbol = " +
                        db_.quote(trade.symbol), error);
        }
        if (!error.empty()) return false;
        db_.execute("INSERT INTO portfolio_transactions (account_id, symbol, side, quantity, price, realized_pnl, currency, executed_at, trade_id) VALUES (1, " +
                    db_.quote(trade.symbol) + ", 'sell', " + sqlDouble(trade.quantity) + ", " + sqlDouble(trade.price) +
                    ", " + sqlDouble(realized) + ", " + db_.quote(instCurrency) + ", NOW(3), " + db_.quote(trade.id) + ")", error);
        if (!error.empty()) return false;
    }

    return true;
}

bool PortfolioService::addFunds(double amount, std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    db_.execute("UPDATE demo_account SET cash_balance = cash_balance + " + sqlDouble(amount) +
                ", updated_at = NOW(3) WHERE id = 1", error);
    return error.empty();
}

PortfolioSnapshot PortfolioService::snapshot(const std::string& displayCurrency, std::string& error) {
    PortfolioSnapshot snap;
    snap.accountCurrency = "USD";
    // cash
    std::vector<database::Row> rows;
    db_.query("SELECT cash_balance, currency FROM demo_account WHERE id = 1", rows, error);
    if (!error.empty()) return snap;
    if (!rows.empty()) {
        snap.cashBalance = std::stod(rows[0][0]);
        snap.accountCurrency = rows[0][1];
    }
    // holdings
    std::vector<database::Row> hrows;
    db_.query("SELECT symbol, quantity, avg_price, currency FROM holdings WHERE account_id = 1", hrows, error);
    if (!error.empty()) return snap;
    bool fxStale = false;
    for (const auto& r : hrows) {
        Holding h;
        h.symbol = r[0];
        h.quantity = std::stod(r[1]);
        h.avgPrice = std::stod(r[2]);
        h.currency = r[3];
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
    snap.totalValue += snap.cashBalance;
    snap.fxStale = fxStale;
    return snap;
}

void PortfolioService::refresh() {
    // no-op placeholder; snapshot recomputes on demand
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