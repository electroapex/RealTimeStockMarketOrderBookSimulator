-- 001_utc_timestamps.sql
--
-- Reference copy of the migration the backend applies automatically on every
-- start-up (database::Schema::migrate). The backend checks the current column
-- state before each step, so it is safe to re-run. THIS FILE HAS NO SUCH
-- CHECKS: run it by hand at most once, and only on a database created by the
-- old version of the application (columns placed_at / executed_value /
-- executed_at / taker_side missing). Normally you do not need to run it at all.
--
-- Non-destructive: no table or row is dropped. Legacy values are converted,
-- not discarded.
--
-- Time strategy: every timestamp is stored in UTC as DATETIME(3). The backend
-- sets its session time zone to '+00:00' (SET time_zone='+00:00'), so run this
-- file in a session with the same setting, otherwise legacy TIMESTAMP values
-- are converted using the server's zone:
--     SET time_zone = '+00:00';

SET time_zone = '+00:00';

-- orders -------------------------------------------------------------------
ALTER TABLE orders ADD COLUMN placed_at DATETIME(3) NULL;
UPDATE orders SET placed_at = created_at WHERE placed_at IS NULL;   -- legacy: creation time
ALTER TABLE orders MODIFY placed_at DATETIME(3) NOT NULL;

ALTER TABLE orders MODIFY updated_at DATETIME(3) NOT NULL DEFAULT CURRENT_TIMESTAMP(3);

ALTER TABLE orders ADD COLUMN executed_value DECIMAL(22,4) NOT NULL DEFAULT 0;
UPDATE orders o SET executed_value = (
    SELECT COALESCE(SUM(t.price * t.quantity), 0) FROM trades t
    WHERE t.buyer_order_id = o.id OR t.seller_order_id = o.id);

ALTER TABLE orders MODIFY price DECIMAL(18,4) NOT NULL;              -- DOUBLE -> DECIMAL
CREATE INDEX idx_orders_placed ON orders (placed_at);

-- trades -------------------------------------------------------------------
ALTER TABLE trades ADD COLUMN executed_at DATETIME(3) NULL;
UPDATE trades SET executed_at = created_at WHERE executed_at IS NULL;
ALTER TABLE trades MODIFY executed_at DATETIME(3) NOT NULL;

-- For legacy rows the later-arriving order of the pair was the taker.
ALTER TABLE trades ADD COLUMN taker_side VARCHAR(8) NOT NULL DEFAULT '';
UPDATE trades t JOIN orders b ON b.id = t.buyer_order_id
                JOIN orders s ON s.id = t.seller_order_id
   SET t.taker_side = IF(b.seq > s.seq, 'buy', 'sell') WHERE t.taker_side = '';

ALTER TABLE trades MODIFY price DECIMAL(18,4) NOT NULL;              -- DOUBLE -> DECIMAL
CREATE INDEX idx_trades_executed ON trades (executed_at);
