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

The application is a working, integrated simulator: orders are matched by a C++ engine, every order and trade is stored in MySQL in one transaction, timestamps are UTC end to end, prices come from a labelled market-data service, and the React UI follows the backend through REST (initial load) and WebSocket (updates). See `Documentation/Project_Documentation.html` (also DOCX and PDF) for the full description, bug list and verification record.

## Technology Stack

| Layer            | Technology                                                  |
| ---------------- | ----------------------------------------------------------- |
| **Frontend**     | React 19, JavaScript, Redux Toolkit, Vite, Tailwind CSS v4, lightweight-charts |
| **Backend**      | C++17, Crow 1.2.0, ASIO, CMake                              |
| **Database**     | MySQL / MariaDB (libmysqlclient / libmariadb)               |
| **Communication**| REST (JSON) and WebSocket                                   |
| **DSA**          | Heap, BST, Queue, Hash table, binary search                 |

Not used: Docker, PostgreSQL, Redis, Kafka. No user accounts or authentication.

## Repository Layout

```text
backend/
  CMakeLists.txt
  config/instruments.csv          instrument universe (symbol, name, sector, reference price)
  migrations/001_utc_timestamps.sql   reference copy of the automatic migration
  src/
    main.cpp, app/                Application bootstrap (connect, migrate, recover, serve)
    config/                       BACKEND_HOST / BACKEND_PORT
    matching/                     MatchingEngine (+ undo journal)
    orderbook/                    Order.hpp, OrderBook (BST price levels)
    database/                     config, connection (transactions), schema (+migrate), repositories/{order,trade}
    market/                       MarketData (live Finnhub or labelled simulation, 48-hour history + local persistence)
    routes/                       health, orders (orders/trades/portfolio), market
    websocket/                    WebSocketManager, WebSocketRoutes
    serialization/, util/         Json, TimeUtil (UTC), HttpClient (curl)
    dsa/                          data-structures/{heap,bst,queue,hash-table}, algorithms/searching/binarySearch.hpp
frontend/src/
  app/                            App.jsx (routes), store
  components/{ui,layout}/         design system, Sidebar, TopBar, status bar, WebSocketConnector
  features/                       dashboard, markets, order-book, trading, portfolio, analytics,
                                  instrument-details, market-activity, watchlist, notifications,
                                  settings, market-data, realtime
  services/{api,websocket}/       REST client, WebSocket client (dedupe, re-sync, reconnect)
  dsa/{data-structures,algorithms}/   Heap, BST, Queue, HashTable, binarySearch
  utils/format.js                 null-safe currency / percent / date formatters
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

`MARKET_DATA_MODE=auto|live|simulated`. With `FINNHUB_API_KEY` the backend polls Finnhub `/quote` (one symbol per tick, via `curl`); quotes are marked stale when either the poll or the provider's own quote time is old (for example outside market hours), never silently replaced. Without a key the deterministic simulation is used and every price display says **SIMULATED**. The live path was tested only against a local mock server.

`GET /api/market/history/:symbol?limit=` returns a rolling **48-hour** quote history at one-minute resolution (about 2,880 points per symbol), oldest first; the frontend requests up to 3,000 points and downsamples the chart to 720 rendered points. Simulated mode prefills the full window from the deterministic model, so the chart is useful immediately; live mode only contains observations actually received. Ticks inside the current minute update the last point instead of growing the series. The series is persisted to a local JSON file (default `backend/data/market_history.json`) every `MARKET_HISTORY_PERSIST_MS` and on shutdown, reloaded on start-up, and pruned by age and capacity. Files written in one mode are ignored when the backend starts in the other mode, so simulated and live history never mix. The frontend merges the REST history with WebSocket ticks.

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
| GET/POST | `/api/simulation/status`, `/start`, `/stop` | opt-in liquidity bots (orders labelled `source=bot`) |
| GET | `/api/portfolio`, `/api/portfolio/positions` | executed activity per instrument (no accounts) |
| GET | `/api/market/status`, `/quotes`, `/instruments`, `/price/:symbol`, `/history/:symbol?limit=` | market data with source labels and rolling 48-hour quote history |

WebSocket `/ws`: `{ type, eventId, timestamp, data }`; types `hello`, `market.price_update`, `order.update`, `trade.executed`, `orderbook.update`, `simulation.status`.

## Features beyond basic buy/sell

- **Order types**: market, limit, stop, stop-limit; **time in force** GTC / IOC / FOK.
- **Candlestick chart** (15 s, 1 m, 5 m, 1 h) from stored trades, and a **cumulative depth chart** on the Order Book page.
- **Price charts** powered by TradingView Lightweight Charts, fed by backend quote history (REST + WebSocket ticks).
- **Price alerts** on the Watchlist page (evaluated on every live price, saved in the browser, raise a notification).
- **Always-on market maker**: three bid and ask levels around each quote, labelled `source=bot`, so market orders execute and candles/trades appear without starting anything.
- **Liquidity bots** (Simulation page): opt-in extra random order flow on top of the market maker, orders labelled `bot`.
- **CSV export** of trades and order history.
- **.env loading**: the backend reads `.env` itself (real environment variables win), so `FINNHUB_API_KEY` is picked up however it is started. The frontend shows a retry/error panel instead of loading forever if the backend or provider is unavailable.
- **48-hour rolling history**: one-minute quote points per symbol, kept in memory and persisted to a local JSON file; simulated mode prefills the window, live mode keeps only received observations.
- **Frontend DSA**: BST depth aggregation, Queue-ordered WebSocket events during re-sync, and a Hash Table alert index, alongside the existing Heap rankings and binary-search selector.

## Database

MySQL / MariaDB. The backend creates the database and the `orders` and `trades` tables and migrates older schemas non-destructively on every start (new columns, `TIMESTAMP` to `DATETIME(3)`, `DOUBLE` to `DECIMAL(18,4)`). It refuses to start without a reachable database. Open user orders and id counters are restored on start-up; leftover `source=bot` quotes are marked cancelled because the market maker regenerates them around the current price.

## Setup and Commands

Prerequisites: Node.js 18+ (22+ for `scripts/verify-backend.mjs`), CMake 3.20+, a C++17 compiler, MySQL/MariaDB client dev library (`libmariadb-dev` or `libmysqlclient-dev`), `curl` (live market data only), and a running MySQL/MariaDB server with a user that may create the database.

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
| `DB_CLI="mysql -N -u<user> -p<pw> stock_market" node scripts/verify-backend.mjs` | end-to-end checks against a running backend (use a development database: it places real orders) |

### Environment Variables

See `.env.example` (names and safe defaults only). The backend reads real environment variables; `npm run dev:backend` loads `.env`.

| Variable | Default | Description |
| --- | --- | --- |
| `BACKEND_HOST` / `BACKEND_PORT` | `0.0.0.0` / `8081` | bind address / port (the Vite proxy targets 8081) |
| `FRONTEND_PORT` | `5173` | Vite port |
| `DB_HOST`, `DB_PORT`, `DB_NAME`, `DB_USER`, `DB_PASSWORD` | `127.0.0.1`, `3306`, `stock_market`, `root`, empty | database |
| `MARKET_DATA_MODE` | `auto` | `auto`, `live`, `simulated` |
| `FINNHUB_API_KEY`, `FINNHUB_BASE_URL` | empty, Finnhub v1 | live provider |
| `MARKET_POLL_INTERVAL_MS` | `1200` | quote tick |
| `MARKET_HISTORY_HOURS` | `48` | rolling history window (clamped 1–168) |
| `MARKET_HISTORY_FILE` | `backend/data/market_history.json` | local history persistence path |
| `MARKET_HISTORY_PERSIST_MS` | `60000` | how often a dirty history is written (min 5000) |
| `INSTRUMENTS_FILE` | `backend/config/instruments.csv` | instrument list |

## Frontend Pages

Dashboard `/`, Markets `/markets`, Order Book `/order-book`, Trade Desk `/trading`, Open Orders `/orders/open`, Trade History `/history/trades`, Instrument `/instrument/:symbol`, Market Activity `/activity`, Analytics `/analytics`, Portfolio `/portfolio`, Positions `/portfolio/positions`, Watchlist `/watchlist`, Notifications `/notifications`, Settings `/settings`, Simulation `/simulation`. Every page has loading, empty and error states; there is no mock data.

## Known Limitations

- No accounts, balances or holdings: Portfolio and Positions report executed activity per instrument.
- No take-profit or trailing-stop orders (stop and stop-limit are supported; they trigger on the market-data price).
- The always-on market maker and the optional liquidity bots are demonstration flow, always labelled BOT; price alerts are stored per browser.
- Live provider path untested against the real Finnhub service.
- The line chart shows the backend's rolling 48-hour quote history (prefilled from the deterministic model in simulated mode; only received observations in live mode) and renders at most 720 points after downsampling; candles come from trades stored in this simulator, not exchange history.

## Documentation and Code Conventions

Comments explain responsibility, behaviour and constraints, not syntax. C++: `/** ... */` Doxygen blocks. JavaScript: JSDoc. One React component per file (table primitives excepted). Keep `Documentation/` (HTML is the source; DOCX and PDF are generated from it with LibreOffice) and this README in sync with the code.
