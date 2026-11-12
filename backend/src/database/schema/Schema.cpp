/**
 * @file Schema.cpp
 *
 * Table creation and non-destructive migrations.
 */

#include "database/schema/Schema.hpp"

namespace database {

namespace {

/** Current data type of a column ("" when the column does not exist). */
std::string columnType(Database& db, const std::string& table, const std::string& column) {
    std::vector<Row> rows;
    std::string error;
    db.query("SELECT DATA_TYPE FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() "
             "AND TABLE_NAME = " + db.quote(table) + " AND COLUMN_NAME = " + db.quote(column),
             rows, error);
    return rows.empty() ? "" : rows[0][0];
}

bool indexExists(Database& db, const std::string& table, const std::string& index) {
    std::vector<Row> rows;
    std::string error;
    db.query("SELECT 1 FROM information_schema.STATISTICS WHERE TABLE_SCHEMA = DATABASE() "
             "AND TABLE_NAME = " + db.quote(table) + " AND INDEX_NAME = " + db.quote(index) + " LIMIT 1",
             rows, error);
    return !rows.empty();
}

bool runAll(Database& db, const std::vector<std::string>& statements, std::string& error) {
    for (const auto& sql : statements) {
        if (!db.execute(sql, error)) {
            error += " [" + sql.substr(0, 60) + "...]";
            return false;
        }
    }
    return true;
}

}  // namespace

bool Schema::initialize(Database& db, std::string& error) {
    return createTables(db, error) && migrate(db, error);
}

bool Schema::createTables(Database& db, std::string& error) {
    // seq is the arrival sequence (price-time priority). Order/trade ids are
    // derived from it, and the engine resumes from MAX(id) after a restart.
    const std::string orders =
        "CREATE TABLE IF NOT EXISTS orders ("
        " id VARCHAR(32) NOT NULL PRIMARY KEY,"
        " symbol VARCHAR(16) NOT NULL,"
        " side ENUM('buy','sell') NOT NULL,"
        " type VARCHAR(16) NOT NULL,"
        " time_in_force VARCHAR(8) NOT NULL DEFAULT 'GTC',"
        " price DECIMAL(18,4) NOT NULL,"
        " trigger_price DECIMAL(18,4) NOT NULL DEFAULT 0,"
        " triggered TINYINT(1) NOT NULL DEFAULT 0,"
        " take_profit DECIMAL(18,4) NOT NULL DEFAULT 0,"
        " stop_loss DECIMAL(18,4) NOT NULL DEFAULT 0,"
        " source VARCHAR(8) NOT NULL DEFAULT 'user',"
        " quantity INT NOT NULL,"
        " filled INT NOT NULL DEFAULT 0,"
        " executed_value DECIMAL(22,4) NOT NULL DEFAULT 0,"
        " status VARCHAR(32) NOT NULL,"
        " seq BIGINT NOT NULL DEFAULT 0,"
        " placed_at DATETIME(3) NOT NULL,"
        " updated_at DATETIME(3) NOT NULL,"
        " created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,"
        " INDEX idx_orders_symbol (symbol),"
        " INDEX idx_orders_status (status),"
        " INDEX idx_orders_placed (placed_at)"
        ") ENGINE=InnoDB";
    const std::string trades =
        "CREATE TABLE IF NOT EXISTS trades ("
        " id VARCHAR(32) NOT NULL PRIMARY KEY,"
        " symbol VARCHAR(16) NOT NULL,"
        " price DECIMAL(18,4) NOT NULL,"
        " quantity INT NOT NULL,"
        " buyer_order_id VARCHAR(32) NOT NULL,"
        " seller_order_id VARCHAR(32) NOT NULL,"
        " taker_side VARCHAR(8) NOT NULL DEFAULT '',"
        " seq BIGINT NOT NULL DEFAULT 0,"
        " executed_at DATETIME(3) NOT NULL,"
        " created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,"
        " FOREIGN KEY (buyer_order_id) REFERENCES orders(id),"
        " FOREIGN KEY (seller_order_id) REFERENCES orders(id),"
        " INDEX idx_trades_symbol (symbol),"
        " INDEX idx_trades_executed (executed_at)"
        ") ENGINE=InnoDB";
    const std::string demoAccount =
        "CREATE TABLE IF NOT EXISTS demo_account ("
        " id INT NOT NULL PRIMARY KEY,"
        " cash_balance DECIMAL(18,4) NOT NULL DEFAULT 0,"
        " net_deposits DECIMAL(18,4) NOT NULL DEFAULT 0,"
        " currency VARCHAR(8) NOT NULL DEFAULT 'USD',"
        " created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,"
        " updated_at DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3)"
        ") ENGINE=InnoDB";
    const std::string holdings =
        "CREATE TABLE IF NOT EXISTS holdings ("
        " account_id INT NOT NULL,"
        " symbol VARCHAR(16) NOT NULL,"
        " quantity DECIMAL(18,8) NOT NULL DEFAULT 0,"
        " avg_price DECIMAL(18,4) NOT NULL DEFAULT 0,"
        " take_profit DECIMAL(18,4) NOT NULL DEFAULT 0,"
        " stop_loss DECIMAL(18,4) NOT NULL DEFAULT 0,"
        " currency VARCHAR(8) NOT NULL DEFAULT 'USD',"
        " updated_at DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3),"
        " PRIMARY KEY (account_id, symbol),"
        " FOREIGN KEY (account_id) REFERENCES demo_account(id)"
        ") ENGINE=InnoDB";
    const std::string portfolioTransactions =
        "CREATE TABLE IF NOT EXISTS portfolio_transactions ("
        " id VARCHAR(32) NOT NULL PRIMARY KEY,"
        " account_id INT NOT NULL,"
        " symbol VARCHAR(16) NOT NULL,"
        " side VARCHAR(8) NOT NULL,"
        " quantity DECIMAL(18,8) NOT NULL,"
        " price DECIMAL(18,4) NOT NULL,"
        " realized_pnl DECIMAL(22,4) NOT NULL DEFAULT 0,"
        " currency VARCHAR(8) NOT NULL,"
        " executed_at DATETIME(3) NOT NULL,"
        " trade_id VARCHAR(32) NOT NULL,"
        " FOREIGN KEY (account_id) REFERENCES demo_account(id),"
        " FOREIGN KEY (trade_id) REFERENCES trades(id),"
        " UNIQUE KEY uq_portfolio_trade_side (trade_id, side)"
        ") ENGINE=InnoDB";
    const std::string notifications =
        "CREATE TABLE IF NOT EXISTS notifications ("
        " id VARCHAR(32) NOT NULL PRIMARY KEY,"
        " account_id INT NOT NULL,"
        " title VARCHAR(128) NOT NULL,"
        " message TEXT NOT NULL,"
        " category VARCHAR(32) NOT NULL,"
        " event_type VARCHAR(48) NOT NULL,"
        " related_symbol VARCHAR(16) NULL,"
        " related_trade_id VARCHAR(32) NULL,"
        " is_read TINYINT(1) NOT NULL DEFAULT 0,"
        " created_at DATETIME(3) NOT NULL,"
        " FOREIGN KEY (account_id) REFERENCES demo_account(id),"
        " INDEX idx_notifications_account_created (account_id, created_at),"
        " INDEX idx_notifications_account_read (account_id, is_read)"
        ") ENGINE=InnoDB";
    const std::string priceAlerts =
        "CREATE TABLE IF NOT EXISTS price_alerts ("
        " id VARCHAR(32) NOT NULL PRIMARY KEY,"
        " account_id INT NOT NULL,"
        " symbol VARCHAR(16) NOT NULL,"
        " target_price DECIMAL(18,4) NOT NULL,"
        " direction VARCHAR(8) NOT NULL,"   // above | below
        " triggered TINYINT(1) NOT NULL DEFAULT 0,"
        " created_at DATETIME(3) NOT NULL,"
        " FOREIGN KEY (account_id) REFERENCES demo_account(id),"
        " INDEX idx_price_alerts_account (account_id)"
        ") ENGINE=InnoDB";
    const std::string fxRates =
        "CREATE TABLE IF NOT EXISTS fx_rates ("
        " base VARCHAR(8) NOT NULL,"
        " quote VARCHAR(8) NOT NULL,"
        " rate DECIMAL(18,8) NOT NULL,"
        " retrieved_at DATETIME(3) NOT NULL,"
        " stale TINYINT(1) NOT NULL DEFAULT 0,"
        " PRIMARY KEY (base, quote)"
        ") ENGINE=InnoDB";
    return db.execute(orders, error) && db.execute(trades, error) &&
           db.execute(demoAccount, error) && db.execute(holdings, error) &&
           db.execute(portfolioTransactions, error) && db.execute(fxRates, error) &&
           db.execute(notifications, error) && db.execute(priceAlerts, error);
}

bool Schema::migrate(Database& db, std::string& error) {
    // Each step checks the current column state first, so re-running is a no-op.
    // The session time zone is UTC (see Database::connect), so converting the
    // legacy TIMESTAMP created_at/updated_at columns yields UTC values.

    if (columnType(db, "orders", "placed_at").empty()) {
        if (!runAll(db, {
                "ALTER TABLE orders ADD COLUMN placed_at DATETIME(3) NULL",
                "UPDATE orders SET placed_at = created_at WHERE placed_at IS NULL",
                "ALTER TABLE orders MODIFY placed_at DATETIME(3) NOT NULL"}, error)) return false;
    }
    if (columnType(db, "orders", "updated_at") == "timestamp") {
        if (!db.execute("ALTER TABLE orders MODIFY updated_at DATETIME(3) NOT NULL "
                        "DEFAULT CURRENT_TIMESTAMP(3)", error)) return false;
    }
    if (columnType(db, "orders", "executed_value").empty()) {
        if (!runAll(db, {
                "ALTER TABLE orders ADD COLUMN executed_value DECIMAL(22,4) NOT NULL DEFAULT 0",
                "UPDATE orders o SET executed_value = (SELECT COALESCE(SUM(t.price * t.quantity), 0) "
                "FROM trades t WHERE t.buyer_order_id = o.id OR t.seller_order_id = o.id)"}, error)) return false;
    }
    if (columnType(db, "orders", "price") == "double") {
        if (!db.execute("ALTER TABLE orders MODIFY price DECIMAL(18,4) NOT NULL", error)) return false;
    }
    // Advanced order types: `type` was an ENUM('market','limit') and must now also hold
    // stop / stop_limit; the new columns default to the old behaviour (GTC, no trigger, user).
    if (columnType(db, "orders", "type") == "enum") {
        if (!db.execute("ALTER TABLE orders MODIFY type VARCHAR(16) NOT NULL", error)) return false;
    }
    if (columnType(db, "orders", "time_in_force").empty()) {
        if (!db.execute("ALTER TABLE orders ADD COLUMN time_in_force VARCHAR(8) NOT NULL DEFAULT 'GTC'", error)) return false;
    }
    if (columnType(db, "orders", "trigger_price").empty()) {
        if (!db.execute("ALTER TABLE orders ADD COLUMN trigger_price DECIMAL(18,4) NOT NULL DEFAULT 0", error)) return false;
    }
    if (columnType(db, "orders", "triggered").empty()) {
        if (!db.execute("ALTER TABLE orders ADD COLUMN triggered TINYINT(1) NOT NULL DEFAULT 0", error)) return false;
    }
    if (columnType(db, "orders", "take_profit").empty()) {
        if (!db.execute("ALTER TABLE orders ADD COLUMN take_profit DECIMAL(18,4) NOT NULL DEFAULT 0", error)) return false;
    }
    if (columnType(db, "orders", "stop_loss").empty()) {
        if (!db.execute("ALTER TABLE orders ADD COLUMN stop_loss DECIMAL(18,4) NOT NULL DEFAULT 0", error)) return false;
    }
    if (columnType(db, "orders", "source").empty()) {
        if (!db.execute("ALTER TABLE orders ADD COLUMN source VARCHAR(8) NOT NULL DEFAULT 'user'", error)) return false;
    }
    if (!indexExists(db, "orders", "idx_orders_placed")) {
        if (!db.execute("CREATE INDEX idx_orders_placed ON orders (placed_at)", error)) return false;
    }

    if (columnType(db, "trades", "executed_at").empty()) {
        if (!runAll(db, {
                "ALTER TABLE trades ADD COLUMN executed_at DATETIME(3) NULL",
                "UPDATE trades SET executed_at = created_at WHERE executed_at IS NULL",
                "ALTER TABLE trades MODIFY executed_at DATETIME(3) NOT NULL"}, error)) return false;
    }
    if (columnType(db, "trades", "taker_side").empty()) {
        // For legacy rows the later-arriving order of the pair was the taker.
        if (!runAll(db, {
                "ALTER TABLE trades ADD COLUMN taker_side VARCHAR(8) NOT NULL DEFAULT ''",
                "UPDATE trades t JOIN orders b ON b.id = t.buyer_order_id "
                "JOIN orders s ON s.id = t.seller_order_id "
                "SET t.taker_side = IF(b.seq > s.seq, 'buy', 'sell') WHERE t.taker_side = ''"}, error)) return false;
    }
    if (columnType(db, "trades", "price") == "double") {
        if (!db.execute("ALTER TABLE trades MODIFY price DECIMAL(18,4) NOT NULL", error)) return false;
    }
    if (!indexExists(db, "trades", "idx_trades_executed")) {
        if (!db.execute("CREATE INDEX idx_trades_executed ON trades (executed_at)", error)) return false;
    }
    if (columnType(db, "demo_account", "net_deposits").empty()) {
        // Backfill: deposits = cash + cost basis of open holdings - realized P&L.
        // This is exact for an account with no fees and no withdrawals.
        if (!runAll(db, {
                "ALTER TABLE demo_account ADD COLUMN net_deposits DECIMAL(18,4) NOT NULL DEFAULT 0",
                "UPDATE demo_account SET net_deposits = cash_balance "
                "+ (SELECT COALESCE(SUM(quantity * avg_price), 0) FROM holdings WHERE holdings.account_id = demo_account.id) "
                "- (SELECT COALESCE(SUM(realized_pnl), 0) FROM portfolio_transactions WHERE portfolio_transactions.account_id = demo_account.id)"}, error)) return false;
    }

    // portfolio_transactions.id was the PK but both buy/sell sides shared trade_id,
    // so a trade with both sides being user collided. Move uniqueness to (trade_id, side).
    if (!indexExists(db, "portfolio_transactions", "idx_portfolio_trade_id")) {
        if (!db.execute("CREATE INDEX idx_portfolio_trade_id ON portfolio_transactions (trade_id)", error)) return false;
    }
    if (indexExists(db, "portfolio_transactions", "trade_id")) {
        if (!db.execute("ALTER TABLE portfolio_transactions DROP INDEX trade_id", error)) return false;
    }
    if (!indexExists(db, "portfolio_transactions", "uq_portfolio_trade_side")) {
        if (!db.execute("ALTER TABLE portfolio_transactions ADD UNIQUE KEY uq_portfolio_trade_side (trade_id, side)", error)) return false;
    }
    return true;
}

}  // namespace database
