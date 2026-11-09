/**
 * End-to-end verification of the running backend (REST + WebSocket + MySQL).
 *
 * Usage:   node scripts/verify-backend.mjs
 * Env:     API_URL      default http://127.0.0.1:8081
 *          DB_CLI       optional shell command that runs SQL from stdin and prints
 *                       tab-separated rows, e.g.  "mysql -N -uroot stock_market"
 *                       (enables the direct database checks and the DB-failure test)
 * Needs:   Node 22+ (global WebSocket and fetch). It places real orders, so run
 *          it against a development database only.
 */
import { execSync } from 'node:child_process';

const API = process.env.API_URL || 'http://127.0.0.1:8081';
const DB_CLI = process.env.DB_CLI || '';
let failures = 0;

function check(name, condition, detail = '') {
    console.log(`${condition ? 'PASS' : 'FAIL'}  ${name}${condition || !detail ? '' : `  -> ${detail}`}`);
    if (!condition) failures += 1;
}

async function call(method, path, body) {
    const response = await fetch(`${API}/api${path}`, {
        method,
        headers: { 'Content-Type': 'application/json' },
        body: body ? JSON.stringify(body) : undefined,
    });
    const json = await response.json();
    return { status: response.status, ...json };
}

function sql(statement) {
    return execSync(DB_CLI, { input: statement, encoding: 'utf8' }).trim();
}

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

// ---- WebSocket collector (Scenario D) -----------------------------------
const events = [];
const wsUrl = API.replace(/^http/, 'ws') + '/ws';
const socket = new WebSocket(wsUrl);
await new Promise((resolve, reject) => {
    socket.onopen = resolve;
    socket.onerror = () => reject(new Error(`cannot open ${wsUrl}`));
});
socket.onmessage = (message) => events.push(JSON.parse(message.data));
await sleep(300);
check('WebSocket: hello event received on connect', events[0]?.type === 'hello');

// Unique symbol-side prices keep this run independent of earlier data.
const SYMBOL = 'NVDA';
const price = Number((1000 + Math.floor(Math.random() * 900) / 100).toFixed(2));

// ---- Scenario A: buy + compatible sell -----------------------------------
console.log('\nScenario A: buy and sell execution');
const before = Date.now();
const buy = await call('POST', '/orders', { symbol: SYMBOL, side: 'buy', type: 'limit', price, quantity: 10 });
check('buy order accepted (201)', buy.status === 201 && buy.data.status === 'pending', JSON.stringify(buy));
const sell = await call('POST', '/orders', { symbol: SYMBOL, side: 'sell', type: 'limit', price: price - 0.5, quantity: 10 });
check('compatible sell accepted and fully filled', sell.status === 201 && sell.data.status === 'filled');
check('one trade returned at the resting (buy) price', sell.data.trades.length === 1 && sell.data.trades[0].price === price);
const tradeId = sell.data.trades[0].id;
await sleep(300);
const buyAfter = await call('GET', `/orders/${buy.data.id}`);
const sellAfter = await call('GET', `/orders/${sell.data.id}`);
check('buy order is filled in the database', buyAfter.data.status === 'filled' && buyAfter.data.filled === 10);
check('sell order is filled in the database', sellAfter.data.status === 'filled' && sellAfter.data.filled === 10);
const trade = await call('GET', `/trades/${tradeId}`);
check('trade retrievable via /api/trades/<id>', trade.status === 200 && trade.data.buyerOrderId === buy.data.id && trade.data.sellerOrderId === sell.data.id);
if (DB_CLI) {
    const row = sql(`SELECT price, quantity, buyer_order_id, seller_order_id FROM trades WHERE id='${tradeId}';`).split('\t');
    check('trade row exists in MySQL with correct price/qty/order links',
        Number(row[0]) === price && Number(row[1]) === 10 && row[2] === buy.data.id && row[3] === sell.data.id, row.join('|'));
    const statuses = sql(`SELECT status FROM orders WHERE id IN ('${buy.data.id}','${sell.data.id}');`).split('\n');
    check('both order rows are filled in MySQL', statuses.length === 2 && statuses.every((s) => s === 'filled'));
}
const types = events.map((e) => e.type);
check('WebSocket published trade.executed, order.update and orderbook.update',
    types.includes('trade.executed') && types.includes('order.update') && types.includes('orderbook.update'));
const orderUpdates = events.filter((e) => e.type === 'order.update' && [buy.data.id, sell.data.id].includes(e.data.id));
check('order.update published for BOTH sides of the trade', new Set(orderUpdates.map((e) => e.data.id)).size === 2);

// ---- Scenario E: timestamps ------------------------------------------------
console.log('\nScenario E: timestamps');
const placed = Date.parse(buy.data.placedAt);
check('placedAt is a valid ISO-8601 UTC string', /Z$/.test(buy.data.placedAt) && !Number.isNaN(placed), buy.data.placedAt);
check('placedAt is close to the real current time', placed >= before - 2000 && placed <= Date.now() + 2000);
check('order placement and trade execution times are distinct fields', Date.parse(trade.data.executedAt) >= placed);
check('API read-back equals the value returned at placement', buyAfter.data.placedAt === buy.data.placedAt);
if (DB_CLI) {
    const stored = sql(`SELECT DATE_FORMAT(placed_at, '%Y-%m-%dT%H:%i:%s.%fZ') FROM orders WHERE id='${buy.data.id}';`);
    check('MySQL placed_at equals the API value (UTC)', stored.slice(0, 23) === buy.data.placedAt.slice(0, 23), `${stored} vs ${buy.data.placedAt}`);
}

// ---- Partial fills, market orders, cancel, symbol isolation ----------------
console.log('\nPartial fills, market orders, cancellation');
const askPrice = Number((price + 50).toFixed(2));
const rest = await call('POST', '/orders', { symbol: SYMBOL, side: 'sell', type: 'limit', price: askPrice, quantity: 5 });
const bigBuy = await call('POST', '/orders', { symbol: SYMBOL, side: 'buy', type: 'limit', price: askPrice, quantity: 8 });
check('partially filled incoming limit order rests', bigBuy.data.status === 'partially_filled' && bigBuy.data.filled === 5 && bigBuy.data.remaining === 3);
const restAfter = await call('GET', `/orders/${rest.data.id}`);
check('resting order became filled', restAfter.data.status === 'filled');
const book = await call('GET', `/orderbook/${SYMBOL}`);
check('order book shows the remaining 3 as best bid', book.data.bids[0].price === askPrice && book.data.bids[0].quantity === 3);

const other = await call('POST', '/orders', { symbol: 'MSFT', side: 'sell', type: 'limit', price: 999, quantity: 1 });
const isolated = await call('POST', '/orders', { symbol: SYMBOL, side: 'sell', type: 'limit', price: askPrice, quantity: 3 });
check('orders in another symbol do not interfere with matching', isolated.data.status === 'filled' && isolated.data.filled === 3);
await call('DELETE', `/orders/${other.data.id}`);

const market = await call('POST', '/orders', { symbol: 'TSLA', side: 'buy', type: 'market', quantity: 5 });
check('market order with no liquidity is cancelled, not left open', market.status === 201 && market.data.status === 'cancelled' && market.data.filled === 0);

const cancelMe = await call('POST', '/orders', { symbol: 'AMZN', side: 'buy', type: 'limit', price: 1.23, quantity: 4 });
const cancelled = await call('DELETE', `/orders/${cancelMe.data.id}`);
check('open order can be cancelled', cancelled.status === 200 && cancelled.data.status === 'cancelled');
const cancelAgain = await call('DELETE', `/orders/${cancelMe.data.id}`);
check('cancelling twice is rejected (409)', cancelAgain.status === 409);
const missing = await call('GET', '/orders/ORD-999999999');
check('unknown order id returns 404', missing.status === 404);

console.log('\nValidation');
check('rejects unknown symbol', (await call('POST', '/orders', { symbol: 'NOPE', side: 'buy', type: 'limit', price: 1, quantity: 1 })).status === 400);
check('rejects fractional quantity', (await call('POST', '/orders', { symbol: 'AAPL', side: 'buy', type: 'limit', price: 1, quantity: 1.5 })).status === 400);
check('rejects limit order without price', (await call('POST', '/orders', { symbol: 'AAPL', side: 'buy', type: 'limit', quantity: 1 })).status === 400);
check('rejects string quantity', (await call('POST', '/orders', { symbol: 'AAPL', side: 'buy', type: 'limit', price: 1, quantity: '5' })).status === 400);

// ---- Database failure must not report success ------------------------------
if (DB_CLI) {
    console.log('\nDatabase failure handling');
    // A resting sell, then a crossing buy while the trades table is unavailable:
    // the insert of the trade fails, so the WHOLE operation must be undone.
    const restingSell = await call('POST', '/orders', { symbol: 'AAPL', side: 'sell', type: 'limit', price: 5, quantity: 2 });
    const bookBefore = JSON.stringify((await call('GET', '/orderbook/AAPL')).data);
    sql('RENAME TABLE trades TO trades_hidden;');
    let failed;
    try {
        failed = await call('POST', '/orders', { symbol: 'AAPL', side: 'buy', type: 'limit', price: 5, quantity: 1 });
    } finally {
        sql('RENAME TABLE trades_hidden TO trades;');
    }
    check('order is NOT reported as placed when the database write fails (503)', failed.status === 503 && failed.success === false);
    const bookAfter = JSON.stringify((await call('GET', '/orderbook/AAPL')).data);
    check('in-memory order book unchanged after the failed write', bookBefore === bookAfter);
    const sellAfterFailure = await call('GET', `/orders/${restingSell.data.id}`);
    check('resting order untouched in the database (still pending, 0 filled)',
        sellAfterFailure.data.status === 'pending' && sellAfterFailure.data.filled === 0);
    const retry = await call('POST', '/orders', { symbol: 'AAPL', side: 'buy', type: 'limit', price: 5, quantity: 1 });
    check('engine keeps working after the database recovers (trade executes)',
        retry.status === 201 && retry.data.status === 'filled' && retry.data.trades.length === 1);
    check('failed attempt consumed no order id (sequence restored)', Number(retry.data.id.slice(4)) === Number(restingSell.data.id.slice(4)) + 1);
    await call('DELETE', `/orders/${restingSell.data.id}`);
}

// ---- Scenario D: live market updates ----------------------------------------
console.log('\nScenario D: real-time market data');
const status = (await call('GET', '/market/status')).data;
check(`market data is labelled (mode=${status.mode}, provider=${status.provider})`, ['live', 'simulated'].includes(status.mode) && !!status.description);
if (status.mode === 'simulated') check('simulation is explicitly labelled as not real data', /SIMULATED/i.test(status.description));
const priceEvents = () => events.filter((e) => e.type === 'market.price_update');
const mark = priceEvents().length;
await sleep(3500);
const fresh = priceEvents().slice(mark);
check('price updates arrive over WebSocket without polling', fresh.length >= 3, `${fresh.length} events`);
check('price events carry source and quote time', fresh.every((e) => e.data.source && e.data.quoteTime));
const ids = events.map((e) => e.eventId).filter((n) => n > 0);
check('eventIds are strictly increasing (no duplicates)', ids.every((n, i) => i === 0 || n > ids[i - 1]));
const aapl = fresh.filter((e) => e.data.symbol === 'AAPL').map((e) => e.data.price);
if (status.mode === 'simulated') check('simulated AAPL price actually moves', new Set(aapl).size > 1, aapl.join(','));

// ---- Scenario F: time in force, stop orders, candles, bots ------------------
console.log('\nScenario F: advanced orders');
const AS = 'MSFT';
const cleanup = [];
const place = async (o) => { const r = await call('POST', '/orders', { symbol: AS, ...o }); if (r.data?.id) cleanup.push(r.data.id); return r; };
let r = await place({ side: 'buy', type: 'limit', price: 0.01, quantity: 3, timeInForce: 'IOC' });
check('IOC with no liquidity is cancelled, nothing filled, never rests', r.status === 201 && r.data.status === 'cancelled' && r.data.filled === 0 && r.data.timeInForce === 'IOC', JSON.stringify(r.data));
const ask = await place({ side: 'sell', type: 'limit', price: 0.02, quantity: 5 });
r = await place({ side: 'buy', type: 'limit', price: 0.02, quantity: 10, timeInForce: 'FOK' });
check('FOK that cannot fill completely trades nothing', r.data.status === 'cancelled' && r.data.filled === 0 && r.data.trades.length === 0, JSON.stringify(r.data));
const askNow = await call('GET', `/orders/${ask.data.id}`);
check('FOK left the resting order untouched', askNow.data.status === 'pending' && askNow.data.filled === 0);
r = await place({ side: 'buy', type: 'limit', price: 0.02, quantity: 8, timeInForce: 'IOC' });
check('IOC partial fill keeps the filled part and cancels the rest', r.data.filled === 5 && r.data.status === 'cancelled' && r.data.trades.length === 1, JSON.stringify(r.data));
await place({ side: 'sell', type: 'limit', price: 0.02, quantity: 4 });
r = await place({ side: 'buy', type: 'limit', price: 0.02, quantity: 4, timeInForce: 'FOK' });
check('FOK that can fill completely fills', r.data.status === 'filled' && r.data.filled === 4);

console.log('  stop orders');
r = await place({ side: 'buy', type: 'stop', quantity: 1 });
check('stop without triggerPrice rejected (400)', r.status === 400);
r = await place({ side: 'buy', type: 'stop', triggerPrice: 5, quantity: 1, timeInForce: 'IOC' });
check('stop with IOC rejected (400)', r.status === 400);
const waiting = await place({ side: 'sell', type: 'stop', triggerPrice: 0.01, quantity: 2 });
check('sell stop below market waits (pending, not triggered)', waiting.status === 201 && waiting.data.status === 'pending' && waiting.data.triggered === false && waiting.data.triggerPrice === 0.01, JSON.stringify(waiting.data));
const bookWithStop = JSON.stringify((await call('GET', `/orderbook/${AS}`)).data);
check('waiting stop is not visible in the order book', !bookWithStop.includes(waiting.data.id));
const cancelStop = await call('DELETE', `/orders/${waiting.data.id}`);
check('waiting stop can be cancelled', cancelStop.status === 200 && cancelStop.data.status === 'cancelled');
await place({ side: 'sell', type: 'limit', price: 0.03, quantity: 3 });
const hit = await place({ side: 'buy', type: 'stop', triggerPrice: 0.01, quantity: 3 });
await sleep(300);
const hitNow = await call('GET', `/orders/${hit.data.id}`);
check('buy stop whose trigger is already reached activates and fills', hitNow.data.triggered === true && hitNow.data.status === 'filled', JSON.stringify(hitNow.data));
const stopLimit = await place({ side: 'buy', type: 'stop_limit', triggerPrice: 0.01, price: 0.015, quantity: 2 });
await sleep(300);
const slNow = await call('GET', `/orders/${stopLimit.data.id}`);
check('stop-limit activates and rests as a limit order when nothing crosses', slNow.data.triggered === true && slNow.data.status === 'pending', JSON.stringify(slNow.data));
const slBook = JSON.stringify((await call('GET', `/orderbook/${AS}/bids`)).data);
check('activated stop-limit now shows in the bid levels', slBook.includes('0.015'));

console.log('  candles');
const candles = await call('GET', `/trades/candles?symbol=${AS}&interval=60`);
check('candles endpoint returns OHLCV', candles.status === 200 && candles.data.candles.length > 0 && candles.data.candles.every((c) => c.high >= Math.max(c.open, c.close) && c.low <= Math.min(c.open, c.close) && c.volume > 0), JSON.stringify(candles.data).slice(0, 200));
check('candle interval validated', (await call('GET', `/trades/candles?symbol=${AS}&interval=1`)).status === 400);

console.log('  liquidity bots');
const simBefore = (await call('GET', '/simulation/status')).data;
check('bots are off by default', simBefore.running === false);
const simOn = await call('POST', '/simulation/start', { intervalMs: 300 });
check('bots start on request', simOn.data.running === true);
await sleep(2500);
await call('POST', '/simulation/stop');
const simOff = (await call('GET', '/simulation/status')).data;
check('bots stop on request and placed orders', simOff.running === false && simOff.ordersPlaced > 0, JSON.stringify(simOff));
const allOrders = (await call('GET', '/orders?limit=200')).data;
check('bot orders are labelled source=bot', allOrders.some((o) => o.source === 'bot') && allOrders.filter((o) => cleanup.includes(o.id)).every((o) => o.source === 'user'));
for (const id of cleanup) await call('DELETE', `/orders/${id}`);

socket.close();
console.log(failures === 0 ? '\nALL CHECKS PASSED' : `\n${failures} CHECK(S) FAILED`);
process.exit(failures === 0 ? 0 : 1);
