# Real-Time Stock Market Order Book Simulator

A **Real-Time Stock Market Order Book Simulator** built as a university **DSA** project in the **FinTech** domain.

The application simulates a stock exchange order book: traders submit orders, a matching engine matches bids and asks, and market data is pushed to clients in real time. It is designed to meaningfully exercise classic data-structure and algorithm concepts rather than just store data in a database.

---

## AI / Developer Development Rules

> **Before creating, modifying, deleting, refactoring, or restructuring any code, the AI/developer MUST read the current `README.md` first.**

1. Always read `README.md` before modifying the project.
2. Understand the current architecture before making changes.
3. Follow the documented project structure.
4. Do not create unnecessary files.
5. Do not duplicate existing functionality.
6. Do not introduce libraries without a genuine requirement.
7. Do not introduce unnecessary abstraction.
8. Keep implementations concise and readable.
9. If a task can be implemented cleanly in 5-8 lines, do not unnecessarily turn it into 50-100 lines.
10. Prefer simple, maintainable code over artificial complexity.
11. Preserve existing functionality when modifying code.
12. Update `README.md` whenever architecture, commands, dependencies, project structure, or important development rules change.
13. Keep documentation synchronized with the actual implementation.
14. Never silently change the project's architectural conventions.
15. If a proposed change conflicts with the README, explain the conflict before proceeding.

---

---

## Current State

The application is a working, integrated simulator: orders are matched by a C++ engine, every order and trade is stored in MySQL in one transaction, timestamps are UTC end to end, prices come from a labelled market-data service, and the React UI follows the backend through REST (initial load) and WebSocket (updates). A standalone Python utility (`market_data_ingestion/`) prepares official one-minute historical datasets, and the C++ `HistoricalDataStore` + `ReplayEngine` load and replay them through a virtual clock with REST controls and WebSocket events. Datasets are parsed in a background thread after the HTTP server is listening, one file at a time, with progress in `GET /api/market/status`; simulated prices are never generated. The previous Finnhub live provider has been removed. See `Documentation/Project_Documentation.html` (also DOCX and PDF) for the full description, bug list and verification record.

## Technology Stack

| Layer            | Technology                                                  |
| ---------------- | ----------------------------------------------------------- |
| **Frontend**     | React 19, JavaScript, Redux Toolkit, Vite, Tailwind CSS v4, lightweight-charts |
| **Backend**      | C++17, Crow 1.2.0, ASIO, CMake                              |
| **Database**     | MySQL / MariaDB (libmysqlclient / libmariadb)               |
| **Communication**| REST (JSON) and WebSocket                                   |
| **Historical data** | Python 3 ingestion utility (`market_data_ingestion/`) + C++ `HistoricalDataStore` / `ReplayEngine` |
| **DSA**          | Heap, BST, Queue, Hash table, binary search, lower/upper bound |

Not used: Docker, PostgreSQL, Redis, Kafka. No user accounts or authentication.

## Repository Layout

```text
backend/
  CMakeLists.txt
  config/instruments.json         instrument universe (symbol, name, sector, reference price, currency)
  data/historical/                downloaded 1-minute CSVs + manifest (gitignored)
  migrations/001_utc_timestamps.sql   reference copy of the automatic migration
  src/
    main.cpp, app/                Application bootstrap (connect, migrate, recover, serve)
    config/                       BACKEND_HOST / BACKEND_PORT
    matching/                     MatchingEngine (+ undo journal)
    orderbook/                    Order.hpp, OrderBook (BST price levels)
    database/                     config, connection (transactions), schema (+migrate), repositories/{order,trade}
    market/                       HistoricalDataStore + ReplayEngine + MarketData (historical replay only;
                                  in-memory 48-hour reference-price window)
    routes/                       health, orders (orders/trades/portfolio), market, replay
    websocket/                    WebSocketManager, WebSocketRoutes
    serialization/, util/         Json, TimeUtil (UTC), Sha256 (manifest verification)
    dsa/                          data-structures/{heap,bst,queue,hash-table},
                                  algorithms/searching/{binarySearch,lowerBound}.hpp
tests/                            local-fixture C++ suites: historical_data, replay_engine
frontend/src/
  app/                            App.jsx (routes), store
  components/{ui,layout}/         design system, Sidebar, TopBar, status bar, WebSocketConnector
  features/                       dashboard, markets, order-book, trading, portfolio, analytics,
                                  instrument-details, market-activity, watchlist, notifications,
                                  settings, market-data, realtime
  services/{api,websocket}/       REST client, WebSocket client (dedupe, re-sync, reconnect)
  dsa/{data-structures,algorithms}/   Heap, BST, Queue, HashTable, binarySearch
  utils/format.js                 null-safe currency / percent / date formatters
market_data_ingestion/            standalone Python ingestion utility (stdlib only)
  fetch_historical_data.py        CLI: --all, --symbol, --status
  config.json                     assets, providers, one-year window, output directory
  providers/                      binance.py (Vision archives), polygon.py (aggregates)
  utils/                          validation, CSV storage, manifest, UTC helpers
  tests/                          local-fixture unittest suite (no network)
scripts/verify-backend.mjs        end-to-end verification (needs Node 22+)
Documentation/                    Project_Documentation.{html,docx,pdf}, DSA_Implementation.html
```

---

## C++ Conventions

### Namespace Usage

This project uses **custom C++ namespaces** to organize backend code by responsibility. Namespaces prevent naming conflicts and communicate where a symbol belongs.

The project currently uses these namespaces:

| Namespace   | Responsibility                              |
| ----------- | ------------------------------------------- |
| `config`    | Environment configuration                   |
| `app`       | Application bootstrap and server lifecycle  |
| `routes`    | HTTP routes (health, orders, market)        |
| `matching`  | Matching engine                             |
| `orderbook` | Order, Trade, OrderBook (BST price levels)  |
| `database`  | Connection, schema, repositories            |
| `market`    | Market-data service and instruments         |
| `websocket` | WebSocket manager and routes                |
| `serialization`, `util` | JSON mapping, UTC time, HTTP client |
| `dsa`       | Heap, BST, Queue, HashTable, binarySearch   |

### Accessing Namespaces

Symbols are accessed using the `::` scope operator:

```cpp
config::Config cfg;
app::Application app(cfg);
routes::HealthRoutes::registerRoutes(app_);
```

A namespace alias may be used when it improves clarity:

```cpp
namespace cfg = config;
cfg::Config myConfig;
```

However, prefer explicit namespace qualifiers in most cases because they improve readability.

### Namespace Rules

- Do **not** add `using namespace config;` or similar global imports throughout the project.
- Prefer `config::Config` over importing the entire namespace.
- Do **not** remove existing namespaces simply because they look unfamiliar.
- Use namespaces when they provide meaningful grouping and avoid naming collisions.

### Brace Formatting

The project uses **same-line opening braces** consistently for all C++ constructs:

```cpp
void startServer() {
    // ...
}

class Application {
public:
    void run() {
        // ...
    }
};

if (condition) {
    // ...
} else {
    // ...
}
```

The same style applies to functions, classes, namespaces, `if`, `else`, `for`, `while`, `switch`, and lambdas.

**Do NOT** use next-line braces:

```cpp
void startServer()
{
    // ...
}
```

### Colocated Headers and Implementations

Each backend component keeps its `.hpp` and `.cpp` files together in the same directory under `src/` (see Repository Layout). There is no separate `include/` directory.

---

## How It Works

1. `POST /api/orders` validates the order and gives it to the matching engine.
2. The engine matches with price-time priority (bid/ask heaps per symbol, FIFO arrival queue, hash table by id) and returns the changed orders and trades.
3. Inside **one DB transaction** the backend upserts the orders and inserts the trades. On failure it rolls back the transaction *and* the engine state and answers 503.
4. After commit it broadcasts `trade.executed`, `order.update` (every changed order) and `orderbook.update` over WebSocket; a trade also updates the quote and broadcasts `market.price_update`, so the last traded price is the displayed market price.
5. An **always-on market maker** keeps three labelled bid and ask levels around the current quote (`source=bot`). It refreshes them when they are consumed or the price moves far enough, and never crosses an existing order. This is what lets a market order execute in a simulator with no other users; the optional Simulation bots add extra random flow on top.
6. Advanced orders: `stop` / `stop_limit` orders wait in per-symbol stop heaps (keyed by trigger price) and are activated by `MatchingEngine::activateStop` when a market price reaches the trigger; `IOC` / `FOK` time-in-force is applied inside the engine. `trading/TradingService` is the single place that persists (one transaction) and then publishes.
7. The frontend loads a REST snapshot, then applies events (duplicates dropped by `eventId`, gaps trigger a re-sync, automatic reconnect).

Timestamps: epoch ms in C++, `DATETIME(3)` UTC in MySQL, ISO-8601 `Z` in JSON, local time in the browser. `placedAt`, `updatedAt` and `executedAt` are separate.

## Data Structures

| Structure | Location | Used for |
| --- | --- | --- |
| Heap | `backend/src/dsa/data-structures/heap`, `frontend/src/dsa/data-structures/heap` | bid/ask priority and waiting stop orders (buy/sell stop heaps) in `MatchingEngine`; JS Heap ranks top five gainers, losers and most active in `marketSlice` |
| BST | `backend/src/dsa/data-structures/bst`, `frontend/src/dsa/data-structures/bst` | ordered price levels in `OrderBook`; JS BST aggregates duplicate depth levels and returns bids/asks in display order in `orderBookSlice` |
| Queue | `backend/src/dsa/data-structures/queue`, `frontend/src/dsa/data-structures/queue` | FIFO arrival of orders in `MatchingEngine`; JS Queue buffers WebSocket events while a REST re-sync is in flight in `socket.js` |
| Hash table | `backend/src/dsa/data-structures/hash-table`, `frontend/src/dsa/data-structures/hash-table` | order lookup by id in `MatchingEngine`; JS HashTable indexes price alerts by symbol in `alertsSlice`/`socket.js` |
| Binary search | `backend/src/dsa/algorithms/searching`, `frontend/src/dsa/algorithms/searching` | symbol validation (`MarketDataService::hasInstrument`), symbol lookup (`selectStockBySymbol`) |

Every custom structure is used in a real backend **and** frontend code path. The per-topic problem statements and file map are in `Documentation/DSA_Implementation.html`.

## Market Data

`MARKET_DATA_MODE=auto|historical`. The legacy values `live` and `simulated` are accepted and normalized to `auto` with a note. In `auto` mode the backend loads `backend/data/historical/` at start-up: if at least one valid dataset loads it runs in **historical** mode, otherwise it reports **unavailable** (`mode: "unavailable"`). Prices are never simulated at runtime, so a symbol with no usable dataset simply has no data.

### Historical mode
- `HistoricalDataStore` loads one `manifest.json` plus one `<datasetSymbol>_1m.json` per instrument. It validates the JSON structure, symbol/timeframe, timestamps (stored in minutes), numeric values and OHLC relationships, sorts/deduplicates duplicates (newest wins), verifies the manifest SHA-256 when present, and rejects anything invalid rather than treating it as market data.
- `ReplayEngine` replays the immutable store through a virtual clock. A candle whose open time is `T` is published only at its closing time `T + 60_000` — never earlier (no look-ahead). The multi-instrument merge keeps one cursor per instrument in a min-heap ordered by `(closeTime, symbol)`, so the full merge is `O(N log k)` and `stats.heapSize` is at most `k` (the instrument count), never the remaining candle count.
- `dsa::lowerBound` / `dsa::upperBound` provide half-open range lookups (the existing `binarySearch` contract is unchanged). Timeframes: `1m`, `5m`, `15m`, `30m`, `1h`, `4h`, `1d` (UTC-aligned buckets; `1d` is an UTC day, not an exchange session).
- Replay states: `stopped`, `playing`, `paused`, `completed`. Speeds exactly `1`, `2`, `5`, `10`, `30`, `60`. No dedicated replay thread: `MarketDataService::run()` drives `ReplayEngine::advance()` on every tick. The server **auto-starts** the replay when the datasets finish loading (`REPLAY_AUTOSTART=0` disables it) and starts at the first timestamp that has a candle for every loaded instrument, so crypto-only hours at the beginning of the timeline are skipped.
- Reference price vs last trade: `Quote.price` is the authoritative reference price (the latest closed historical candle). `recordTrade()` only updates `hasLastTrade`/`lastTradePrice`/`lastTradeTimeMs` — never the reference price, high/low/change or reference history.
- Historical price WebSocket events carry the virtual replay timestamp; trade/order events stay wall-clock.

### Simulated mode
Removed. No simulated prices are generated or served at runtime: `MARKET_DATA_MODE=simulated` is normalized to `auto` with a note, and the legacy deterministic price curve and its persisted history file are gone. A symbol without a dataset simply has no data.

Historical candle endpoint clips to `virtualTimeMs - 60_000` so no future candle leaks. Phase 4 frontend work now consumes this endpoint via `CandlestickChart` and drives replay via `ReplayControls`.

## Historical Data Ingestion

`market_data_ingestion/` is a standalone Python 3 utility (standard library only) that downloads official one-minute OHLCV history into `backend/data/historical/`. It is independent of the C++ backend at runtime; the replay engine that consumes these files is a later phase.

- **Crypto:** Binance Data Collection (`data.binance.vision`) monthly and daily 1 m Kline archives for `BTCUSDT` and `ETHUSDT`, with the published `.CHECKSUM` verified before an archive is parsed or cached.
- **Equities:** Polygon.io aggregates (`/v2/aggs/ticker/.../range/1/minute/...`) for `AAPL` and `GOOGL`. The other instruments from `backend/config/instruments.json` are already listed in `config.json` and can be enabled individually.
- **Output:** one file per asset, `backend/data/historical/<SYMBOL>_1m.json`, with `symbol`, `timeframe`, `metadata` and a `data` array of `{timestamp, open, high, low, close, volume}` (timestamp in UTC epoch minutes), ascending, validated and deduplicated. `manifest.json` records provider, dataset and instrument mapping, quote asset, interval, coverage, row count, SHA-256, license and the last successful update.
- **Window:** one calendar year, enforced per asset. Incremental runs start at the latest stored timestamp minus a five-minute overlap and request only what is missing; a failed provider call never overwrites an existing valid dataset.
- **Licensing:** provider terms are non-commercial and do not permit public redistribution. `backend/data/historical/` is gitignored; only the utility, configuration and documentation are committed.

```bash
export POLYGON_API_KEY=...                                  # shell environment only
python3 market_data_ingestion/fetch_historical_data.py --all
python3 market_data_ingestion/fetch_historical_data.py --symbol BTCUSDT
python3 market_data_ingestion/fetch_historical_data.py --status
```

The utility reads `POLYGON_API_KEY` from the process environment and does not read `.env`. See `market_data_ingestion/README.md` for the full CSV schema, validation rules and test commands.

## REST API

Envelope: `{ success, message, data }` or `{ success: false, error }`. Errors: 400 validation, 404 not found, 409 conflict, 503 database unavailable.

| Method | Route | Description |
| --- | --- | --- |
| GET | `/api/health` | backend, database, market-data mode, WebSocket clients |
| GET | `/api/orderbook/:symbol` (`/bids`, `/asks`) | depth, best bid/ask, spread, mid |
| GET | `/api/orders`, `/open`, `/completed`, `/:id` | orders |
| POST | `/api/orders` | place order (`symbol, side, type` = market/limit/stop/stop_limit, `quantity`; `price` for limit/stop_limit; `triggerPrice` for stop/stop_limit; `timeInForce` GTC/IOC/FOK) |
| DELETE | `/api/orders/:id` | cancel an open order |
| GET | `/api/trades` (`?symbol=`), `/api/trades/:id` | trades |
| GET | `/api/trades/candles?symbol=&interval=` | OHLCV candles from stored trades |
| GET | `/api/portfolio`, `/api/portfolio/positions` | executed activity per instrument |
| GET | `/api/portfolio/account?display=` | demo account snapshot: cash, holdings, `totalUnrealizedPnl`, `realizedPnl`, `netDeposits`, `totalPnl`, FX-stale flag |
| GET | `/api/portfolio/pnl-history?limit=` | realized-P&L events (sells only) with all-time summary: net, gross profit/loss, win rate, best/worst trade, avg win/loss, profit factor, plus a per-symbol breakdown |
| POST | `/api/portfolio/funds` | add virtual funds to the demo account (`{"amount": N}`) |
| GET | `/api/market/status`, `/quotes`, `/instruments`, `/price/:symbol`, `/history/:symbol?limit=` | market data with source labels and rolling 48-hour quote history |
| GET | `/api/market/history/:symbol?timeframe=&from=&to=&limit=` | historical candles aggregated to `timeframe` (1m/5m/15m/30m/1h/4h/1d), clipped to the current replay position; historical mode only |
| GET | `/api/replay/status` | replay state, virtual clock, DSA statistics |
| POST | `/api/replay/start` | start replay |
| POST | `/api/replay/pause` | pause replay |
| POST | `/api/replay/resume` | resume replay |
| POST | `/api/replay/stop` | stop replay (resets clock/stats) |
| POST | `/api/replay/restart` | restart replay from the first candle |
| POST | `/api/replay/speed` | set playback speed (`{"speed": N}`, N ∈ {1,2,5,10,30,60}) |
| POST | `/api/replay/seek` | seek to `timestampMs` (`{"timestampMs": N}`); positions at last candle whose close ≤ t |

WebSocket `/ws`: `{ type, eventId, timestamp, data }`; types `hello`, `market.price_update`, `order.update`, `trade.executed`, `orderbook.update`, `portfolio.update`, `notification.created`, `replay.started`, `replay.paused`, `replay.resumed`, `replay.stopped`, `replay.completed`, `replay.speed_changed`, `replay.position_updated`. Historical price events carry the virtual replay timestamp; trade/order events stay wall-clock. A new client receives an initial `replay.status` right after `hello`.

## Features beyond basic buy/sell

- **Order types**: market, limit, stop, stop-limit; **time in force** GTC / IOC / FOK.
- **Candlestick chart** (15 s, 1 m, 5 m, 1 h) from stored trades, and a **cumulative depth chart** on the Order Book page.
- **Price charts** powered by TradingView Lightweight Charts, fed by backend quote history (REST + WebSocket ticks).
- **Historical candlesticks**: `GET /api/market/history/:symbol?timeframe=` aggregates the one-minute store server-side; no CSV rewriting. The replay endpoint set drives virtual-time playback and publishes `replay.*` WebSocket events.
- **Live P&L**: the demo account tracks cash, holdings and both P&L figures. Cash and P&L are kept separate: only buys, sells and deposits change cash — unrealized/realized P&L never reduce it. Unrealized P&L is recomputed from the latest quote (the Trade Desk also scales it from each live price tick and lists every open position); realized P&L is booked by the backend when a sell closes or reduces a holding. A live **equity reconciliation** card bridges `net deposits → cash + holdings → total equity → unrealized + realized = total P&L`, so it is visible that P&L is already inside equity and is never counted twice. The **P&L history** tab in Prices & Portfolio lists each realized event with gross profit/loss, win rate and a running cumulative total.
- **Price alerts** on the Watchlist page (evaluated on every live price, saved in the browser, raise a notification).
- **Always-on market maker**: three bid and ask levels around each quote, labelled `source=bot`, so market orders execute and candles/trades appear without starting anything.
- **Liquidity bots** (Simulation page): opt-in extra random order flow on top of the market maker, orders labelled `bot`.
- **CSV export** of trades and order history.
- **.env loading**: the backend reads `.env` itself (real environment variables win). `FINNHUB_API_KEY`/`FINNHUB_BASE_URL` remain in `.env.example` but are ignored — Finnhub was removed. The frontend shows a retry/error panel instead of loading forever if the backend is unavailable.
- **48-hour rolling history**: one-minute reference-price points per symbol derived from the closed historical candles and kept in memory.
- **Frontend DSA**: BST depth aggregation, Queue-ordered WebSocket events during re-sync, and a Hash Table alert index, alongside the existing Heap rankings and binary-search selector.

## Database

MySQL / MariaDB. The backend creates the database and the `orders` and `trades` tables and migrates older schemas non-destructively on every start (new columns, `TIMESTAMP` to `DATETIME(3)`, `DOUBLE` to `DECIMAL(18,4)`). It refuses to start without a reachable database. Open user orders and id counters are restored on start-up; leftover `source=bot` quotes are marked cancelled because the market maker regenerates them around the current price. The demo account lives in `demo_account` (cash, `net_deposits`, currency), `holdings` (quantity, average price, optional TP/SL) and `portfolio_transactions` (each fill plus the `realized_pnl` booked on sells); notifications are persisted in `notifications`. `net_deposits` is backfilled as `cash + holdings cost basis − realized P&L`, then incremented by every add-funds call.

## Setup and Commands

Prerequisites: Node.js 18+ (22+ for `scripts/verify-backend.mjs`), CMake 3.20+, a C++17 compiler, MySQL/MariaDB client dev library (`libmariadb-dev` or `libmysqlclient-dev`), a running MySQL/MariaDB server with a user that may create the database, and Python 3.10+ (historical-data ingestion only). `curl` is no longer required (Finnhub removed).

```bash
cp .env.example .env                      # then set DB_USER / DB_PASSWORD
npm install && (cd frontend && npm install)
npm run build:backend                     # configure + build (downloads Crow/ASIO)
npm run dev                               # frontend :5173 + backend :8081 (loads .env)
```

| Command | Purpose |
| --- | --- |
| `npm run dev:backend` | backend only (exports `.env` first) |
| `npm run dev:frontend` | Vite dev server (proxies `/api` and `/ws` to :8081) |
| `npm run build` | build backend and frontend |
| `cd frontend && npm run lint` | lint (one known pre-existing `set-state-in-effect` warning in `Markets.jsx`) |
| `python3 market_data_ingestion/fetch_historical_data.py --all` | download/update official 1 m history into `backend/data/historical/` |
| `python3 market_data_ingestion/fetch_historical_data.py --status` | show local dataset coverage and manifest state |
| `DB_CLI="mysql -N -u<user> -p<pw> stock_market" node scripts/verify-backend.mjs` | end-to-end checks against a running backend (use a development database: it places real orders) |

### Environment Variables

See `.env.example` (names and safe defaults only). The backend reads real environment variables; `npm run dev:backend` loads `.env`.

| Variable | Default | Description |
| --- | --- | --- |
| `BACKEND_HOST` / `BACKEND_PORT` | `0.0.0.0` / `8081` | bind address / port (the Vite proxy targets 8081) |
| `FRONTEND_PORT` | `5173` | Vite port |
| `DB_HOST`, `DB_PORT`, `DB_NAME`, `DB_USER`, `DB_PASSWORD` | `127.0.0.1`, `3306`, `stock_market`, `root`, empty | database |
| `MARKET_DATA_MODE` | `auto` | `auto` or `historical` (legacy `live`/`simulated` → `auto` with a note) |
| `MARKET_HISTORICAL_DIR` | `backend/data/historical` | dataset root read at start-up |
| `REPLAY_INTERVAL_MS` | `200` | historical replay tick slice (clamped 50–5000) |
| `REPLAY_DEFAULT_SPEED` | `60` | replay start speed (1/2/5/10/30/60) |
| `REPLAY_AUTOSTART` | `1` | start replay automatically once the datasets are loaded (`0` disables) |
| `MAX_CANDLE_RESPONSE` | `5000` | maximum candles in one history response (clamped 1–20000) |
| `FINNHUB_API_KEY`, `FINNHUB_BASE_URL` | empty, Finnhub v1 | obsolete — Finnhub removed; left in `.env.example` but ignored |

`POLYGON_API_KEY` is used only by `market_data_ingestion/`. It is read from the shell environment, not from `.env`, and is never written to `config.json` or the manifest.

## Frontend Pages

Dashboard `/`, Markets `/markets`, Order Book `/order-book`, Trade Desk `/trading`, Open Orders `/orders/open`, Trade History `/history/trades`, Instrument `/instrument/:symbol`, Market Activity `/activity`, Analytics `/analytics`, Portfolio `/portfolio`, Positions `/portfolio/positions`, Watchlist `/watchlist`, Notifications `/notifications`, Settings `/settings`. Every page has loading, empty and error states; there is no mock data.

## Testing

Backend unit-style suites compile and run as standalone fixtures (no network, no server, no real dataset):

| Suite | Command |
| --- | --- |
| `historical_data` | `./tests/historical_data/run_tests.sh` |
| `replay_engine` | `./tests/replay_engine/run_tests.sh` |

Each script compiles with `g++ -std=c++17` against `backend/src/` plus the fetched Crow/ASIO headers and runs the fixture tests, writing JSON + HTML results under its `results/` directory.

## Known Limitations

- One global demo account only (no authentication or multi-user accounts); cash, holdings, unrealized P&L and realized P&L are simulation-level. Portfolio and Positions still report executed activity per instrument.
- No way to set take-profit or stop-loss from the UI (the backend stores TP/SL on holdings and auto-closes when either is reached, but the order form does not collect them); no trailing stops.
- The always-on market maker and the optional liquidity bots are demonstration flow, always labelled BOT; price alerts are stored per browser.
- Frontend compatibility: Phase 4 now consumes historical mode in the UI (candlestick chart, replay controls, market-data label).
- `.env.example` still lists stale `FINNHUB_*` variables; the file is intentionally untouched and those variables are ignored by the backend.
- Verification: `scripts/verify-backend.mjs` needs a running backend and cannot be exercised under the no-server restriction; HTTP routing and WebSocket delivery are covered by unit fixtures only, not by an end-to-end HTTP run.

## Documentation and Code Conventions

Comments explain responsibility, behaviour and constraints, not syntax. C++: `/** ... */` Doxygen blocks. JavaScript: JSDoc. One React component per file (table primitives excepted). Keep `Documentation/` (HTML is the source; DOCX and PDF are generated from it with LibreOffice) and this README in sync with the code.
